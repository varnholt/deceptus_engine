#pragma once

#include <atomic>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "buildserver.h"
#include "gameupdate.h"

/// \brief looks for the latest build or runs an update on a background thread
///
/// the network, unpacking and installing take minutes; the page polls this object once per frame
/// for log lines, progress and the outcome, so the window stays responsive meanwhile.
/// destroying it cancels a running download and waits for the thread to end.
class UpdateJob
{
public:
   /// \brief how the last task ended
   struct Outcome
   {
      enum class Kind
      {
         Success,
         Failure,
         Cancelled,
      };

      Kind _kind = Kind::Success;
      std::string _text;
   };

   /// \brief the step the running task is in and how far it is
   struct Progress
   {
      std::string _step;
      float _fraction = 0.0f;
   };

   UpdateJob() = default;
   UpdateJob(const UpdateJob&) = delete;
   UpdateJob& operator=(const UpdateJob&) = delete;

   /// \brief asks the build server for the latest build, unless a task is running
   void startReleaseCheck();

   /// \brief updates the game directory to the latest build, unless a task is running
   void startUpdate(const std::filesystem::path& game_directory);

   /// \brief ends a running download or unpacking early; installing is never interrupted
   void cancel();

   [[nodiscard]] bool isRunning() const;
   [[nodiscard]] Progress progress() const;

   //! the newest build the last task found
   [[nodiscard]] std::optional<BuildRelease> latestRelease() const;

   /// \brief moves the log lines written since the last call to the caller
   [[nodiscard]] std::vector<UpdateLogLine> takeLogLines();

   /// \brief how the last task ended, once, in the first call after it ended
   [[nodiscard]] std::optional<Outcome> takeOutcome();

private:
   class ThreadObserver;

   void checkRelease(std::stop_token stop_token);
   void update(const std::filesystem::path& game_directory, std::stop_token stop_token);
   void finish(Outcome outcome);

   mutable std::mutex _mutex;  //!< guards every member below except _is_running and _thread
   std::vector<UpdateLogLine> _pending_lines;
   Progress _progress;
   std::optional<BuildRelease> _latest_release;
   std::optional<Outcome> _outcome;

   std::atomic<bool> _is_running{false};

   // declared last, so it is stopped and joined before the members it uses are destroyed
   std::jthread _thread;
};
