#pragma once

#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

/// \brief what long running work tells whoever waits for it
///
/// the recording page hands one to work running on a background thread and polls it once per
/// frame; the command line hands one that prints, so the same work runs in both
class ProgressReport
{
public:
   virtual ~ProgressReport() = default;

   /// \brief a line for the log, such as "gameplay.mp4 (0.70 MB)"
   virtual void addLine(const std::string& line) = 0;

   /// \brief how far the current step is, from 0 to 1
   virtual void setFraction(float fraction) = 0;

   /// \return whether the work should end as soon as it can
   [[nodiscard]] virtual bool isStopRequested() const = 0;
};

/// \brief runs one piece of work on a thread of its own, so the workbench window stays responsive
///
/// the work reports through a ProgressReport whose lines and fraction the page takes once per frame.
/// destroying the task asks the work to stop and waits for it
class BackgroundTask
{
public:
   //! a summary of what was done, or why it failed
   using Result = std::expected<std::string, std::string>;
   using Work = std::function<Result(ProgressReport& report)>;

   BackgroundTask();

   BackgroundTask(const BackgroundTask&) = delete;
   BackgroundTask& operator=(const BackgroundTask&) = delete;

   /// \brief starts the work, unless work is still running
   void start(Work work);

   /// \brief asks the work to end; it ends at its next check
   void requestStop();

   [[nodiscard]] bool isRunning() const;

   /// \brief the fraction the work reported last, from 0 to 1
   [[nodiscard]] float fraction() const;

   /// \brief moves the lines reported since the last call to the caller
   [[nodiscard]] std::vector<std::string> takeLines();

   /// \brief how the work ended, once, in the first call after it ended
   [[nodiscard]] std::optional<Result> takeResult();

private:
   struct SharedState;
   std::shared_ptr<SharedState> _state;
   std::jthread _thread;  //!< asks the work to stop and joins it when the task is destroyed
};
