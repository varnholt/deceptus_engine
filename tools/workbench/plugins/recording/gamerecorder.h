#pragma once

#include <chrono>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "backgroundtask.h"
#include "childprocess.h"
#include "launchsetup.h"

/// \brief what to record and where to keep it
struct RecordingSettings
{
   std::filesystem::path _game_executable;
   std::filesystem::path _repository_directory;  //!< where a game without data next to it runs
   LaunchSetup _launch_setup;                    //!< the level, checkpoint and window of the recorded run
   double _duration_seconds = 8.0;
   double _settle_seconds = 2.0;  //!< waited after the level has loaded, while the game fades in
   bool _is_game_closed_afterwards = true;
   std::filesystem::path _master_path;
};

/// \brief starts the game, waits until its level has loaded and records its window into a master
///
/// the page calls update() once per frame: it reads what the game logs, notices the level being
/// loaded and starts the capture, which runs on a thread of its own at 60 frames per second.
class GameRecorder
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

   /// \brief starts the game, unless a recording is in progress
   [[nodiscard]] std::expected<void, std::string> start(const RecordingSettings& settings);

   /// \brief ends the recording and the game
   void stop();

   /// \brief follows the game and moves the recording on to its next phase
   void update();

   [[nodiscard]] Phase phase() const;

   /// \brief how much of the capture is done, from 0 to 1
   [[nodiscard]] float captureFraction() const;

   /// \brief moves the lines the game and the capture wrote since the last call to the caller
   [[nodiscard]] std::vector<std::string> takeLines();

   /// \brief how the recording ended, once, in the first call after it ended
   [[nodiscard]] std::optional<BackgroundTask::Result> takeResult();

private:
   void followGame();
   void startCapture();
   void finish(BackgroundTask::Result result);

   RecordingSettings _settings;
   Phase _phase = Phase::Idle;
   ChildProcess _game;
   BackgroundTask _capture;
   std::chrono::steady_clock::time_point _deadline;  //!< of the current phase
   std::vector<std::string> _lines;
   std::optional<BackgroundTask::Result> _result;
};
