#pragma once

#include <chrono>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "backgroundtask.h"
#include "gamesession.h"
#include "launchsetup.h"

/// \brief what to record and where to keep it
struct RecordingSettings
{
   LaunchSetup _launch_setup;  //!< the level, checkpoint and window of the recorded run
   double _duration_seconds = 8.0;
   double _settle_seconds = 2.0;  //!< waited after the level has loaded, while the game fades in
   bool _is_game_closed_afterwards = true;
   std::filesystem::path _master_path;
};

/// \brief starts the game through the session, waits until its level has loaded and records its
///        window into a master
///
/// the game is the session's, so the toolbar shows it as running and its Stop ends it. the page
/// calls update() once per frame: it moves the recording on once the level has loaded and the
/// settle time has passed, then the capture runs on a thread of its own at 60 frames per second.
class GameRecorder : private GameObserver
{
public:
   /// \brief how far a recording has come
   enum class Phase
   {
      Idle,
      WaitingForLevel,  //!< the game is starting and loading its level
      Settling,         //!< the level has loaded, the capture starts after the settle time
      Capturing,
   };

   //! the rate the master is captured at, the game's own update rate
   static constexpr std::uint32_t capture_frames_per_second = 60;

   explicit GameRecorder(GameSession& session);
   ~GameRecorder() override;

   GameRecorder(const GameRecorder&) = delete;
   GameRecorder& operator=(const GameRecorder&) = delete;

   /// \brief starts the game, unless a recording is in progress or the session runs something
   [[nodiscard]] std::expected<void, std::string> start(const RecordingSettings& settings);

   /// \brief ends the recording and the game it started
   void stop();

   /// \brief moves the recording on to its next phase once its time has come
   void update();

   [[nodiscard]] Phase phase() const;

   /// \brief how much of the capture is done, from 0 to 1
   [[nodiscard]] float captureFraction() const;

   /// \brief moves the lines the capture wrote since the last call to the caller; the game's own
   ///        lines go to the output through the session
   [[nodiscard]] std::vector<LogLine> takeLines();

   /// \brief how the recording ended, once, in the first call after it ended
   [[nodiscard]] std::optional<TaskSummary> takeResult();

private:
   void onOutputLine(std::string_view raw_line) override;
   void onGameEnded(const CommandSequence::Ending& ending) override;

   void startCapture();
   void stopGame();
   void finish(TaskSummary result);

   GameSession& _session;
   RecordingSettings _settings;
   Phase _phase = Phase::Idle;
   bool _is_game_running = false;  //!< whether the session still runs the game this recorder started
   BackgroundTask<TaskSummary> _capture;
   std::chrono::steady_clock::time_point _deadline;  //!< of the current phase
   std::optional<TaskSummary> _result;
};
