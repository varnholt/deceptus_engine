#include "gamerecorder.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <thread>
#include <utility>

#include "masterfile.h"
#include "windowcapture.h"

namespace
{
// the line src/game/game.cpp logs once a level is ready to play
constexpr auto level_loaded_marker = "level loading finished";

// starting the game, reading its data and loading a level takes a few seconds; far longer means
// the level was not found or the game is stuck in a dialog
constexpr auto level_load_timeout = std::chrono::seconds(60);

constexpr auto bytes_per_megabyte = 1024.0 * 1024.0;

constexpr auto capture_frame_interval = std::chrono::duration<double>(1.0 / GameRecorder::capture_frames_per_second);

std::chrono::steady_clock::duration toDuration(double seconds)
{
   return std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(seconds));
}

/// \brief captures the window into a master for the given number of frames, in real time
///
/// a tick that comes too late, because the system was busy, repeats the newest picture for the
/// ticks it missed, so the master keeps the game's real timing
TaskSummary
captureMaster(NativeWindowHandle window, std::uint32_t frame_count, const std::filesystem::path& master_path, ProgressReport& report)
{
   auto capture = WindowCapture::create(window);
   if (!capture.has_value())
   {
      return std::unexpected(capture.error());
   }

   const auto frame_size = (*capture)->frameSize();
   auto writer = MasterWriter::create(master_path, frame_size.x, frame_size.y, GameRecorder::capture_frames_per_second);
   if (!writer.has_value())
   {
      return std::unexpected(writer.error());
   }

   report.addLine(std::format("capturing the client area, {}x{}, for {} frames", frame_size.x, frame_size.y, frame_count));

   const auto start_time = std::chrono::steady_clock::now();
   auto added_frame_count = 0u;
   auto repeated_frame_count = 0u;
   std::optional<std::string> capture_error;

   while ((added_frame_count < frame_count) && !report.isStopRequested())
   {
      const auto tick_time =
         start_time + std::chrono::duration_cast<std::chrono::steady_clock::duration>(added_frame_count * capture_frame_interval);
      std::this_thread::sleep_until(tick_time);

      auto frame = (*capture)->captureFrame();
      if (!frame.has_value())
      {
         capture_error = frame.error();
         break;
      }

      const auto due_frame_count = static_cast<std::uint32_t>((std::chrono::steady_clock::now() - start_time) / capture_frame_interval) + 1;
      const auto copy_count = std::clamp(due_frame_count - added_frame_count, 1u, frame_count - added_frame_count);
      for (auto copy_index = 1u; copy_index < copy_count; copy_index++)
      {
         (*writer)->addFrame(*frame);
      }
      (*writer)->addFrame(std::move(*frame));

      added_frame_count += copy_count;
      repeated_frame_count += copy_count - 1;
      report.setFraction(static_cast<float>(added_frame_count) / static_cast<float>(frame_count));
   }

   report.addLine(std::format("writing the master, {} frames still compressing", (*writer)->pendingFrameCount()));
   const auto written_frame_count = (*writer)->finish();
   if (!written_frame_count.has_value())
   {
      return std::unexpected(written_frame_count.error());
   }

   if (capture_error.has_value())
   {
      return std::unexpected(*capture_error);
   }

   if (report.isStopRequested())
   {
      return std::unexpected(std::format("stopped; the master holds the {} frames captured so far", *written_frame_count));
   }

   if (repeated_frame_count > 0)
   {
      report.addLine(
         std::format("warning: the capture fell behind, {} frames repeat the one before", repeated_frame_count), LogLine::Level::Warning
      );
   }

   std::error_code error;
   const auto master_size = std::filesystem::file_size(master_path, error);
   return std::format(
      "Recorded {} frames into {} ({:.0f} MB).",
      *written_frame_count,
      master_path.string(),
      static_cast<double>(master_size) / bytes_per_megabyte
   );
}
}  // namespace

GameRecorder::GameRecorder(GameSession& session) : _session(session)
{
}

GameRecorder::~GameRecorder()
{
   _session.removeObserver(*this);
}

std::expected<void, std::string> GameRecorder::start(const RecordingSettings& settings)
{
   if (_phase != Phase::Idle)
   {
      return std::unexpected(std::string{"a recording is in progress"});
   }

   if (const auto started = _session.startObserved(Platform::Windows, settings._launch_setup, *this); !started)
   {
      return std::unexpected(started.error());
   }

   _settings = settings;
   _phase = Phase::WaitingForLevel;
   _is_game_running = true;
   _deadline = std::chrono::steady_clock::now() + level_load_timeout;
   _result.reset();
   return {};
}

void GameRecorder::stop()
{
   _capture.requestStop();
   stopGame();
}

void GameRecorder::update()
{
   switch (_phase)
   {
      case Phase::Idle:
         break;
      case Phase::WaitingForLevel:
         if (std::chrono::steady_clock::now() > _deadline)
         {
            stopGame();
            finish(std::unexpected(std::string{"the level did not finish loading within a minute"}));
         }
         break;
      case Phase::Settling:
         if (std::chrono::steady_clock::now() > _deadline)
         {
            startCapture();
         }
         break;
      case Phase::Capturing:
         if (auto result = _capture.takeResult(); result.has_value())
         {
            if (_settings._is_game_closed_afterwards)
            {
               stopGame();
            }
            finish(std::move(*result));
         }
         break;
   }
}

GameRecorder::Phase GameRecorder::phase() const
{
   return _phase;
}

float GameRecorder::captureFraction() const
{
   return (_phase == Phase::Capturing) ? _capture.progress()._fraction : 0.0f;
}

std::vector<LogLine> GameRecorder::takeLines()
{
   return _capture.takeLines();
}

std::optional<TaskSummary> GameRecorder::takeResult()
{
   return std::exchange(_result, std::nullopt);
}

void GameRecorder::onOutputLine(std::string_view raw_line)
{
   if ((_phase == Phase::WaitingForLevel) && raw_line.contains(level_loaded_marker))
   {
      _phase = Phase::Settling;
      _deadline = std::chrono::steady_clock::now() + toDuration(_settings._settle_seconds);
   }
}

void GameRecorder::onGameEnded(const CommandSequence::Ending& ending)
{
   _is_game_running = false;

   // stopped from the toolbar while capturing: the master keeps the frames captured so far
   if (_phase == Phase::Capturing)
   {
      _capture.requestStop();
      return;
   }

   // the game ending on its own is only a failure while it is still needed
   const auto is_game_needed = (_phase == Phase::WaitingForLevel) || (_phase == Phase::Settling);
   if (!is_game_needed)
   {
      return;
   }

   if (!ending._start_error.empty())
   {
      finish(std::unexpected(std::format("the game could not be started: {}", ending._start_error)));
      return;
   }

   if (ending._last_command._was_stopped)
   {
      finish(std::unexpected(std::string{"stopped before the recording started"}));
      return;
   }

   finish(std::unexpected(std::format("the game ended before the recording started (exit code {})", ending._last_command._exit_code)));
}

void GameRecorder::startCapture()
{
   const auto process_id = _session.gameProcessId();
   const auto window = process_id.has_value() ? findProcessWindow(*process_id) : std::nullopt;
   if (!window.has_value())
   {
      stopGame();
      finish(std::unexpected(std::string{"the game has no window to record"}));
      return;
   }

   // the player plays during the recording, so the game gets the keyboard
   bringToFront(*window);

   const auto frame_count = static_cast<std::uint32_t>(std::lround(_settings._duration_seconds * capture_frames_per_second));
   _phase = Phase::Capturing;
   _capture.start([window = *window, frame_count, master_path = _settings._master_path](ProgressReport& report)
                  { return captureMaster(window, frame_count, master_path, report); });
}

void GameRecorder::stopGame()
{
   // once the recorder's game has ended, the session may already run something else
   if (_is_game_running)
   {
      _session.stop();
   }
}

void GameRecorder::finish(TaskSummary result)
{
   _phase = Phase::Idle;
   _result = std::move(result);
}
