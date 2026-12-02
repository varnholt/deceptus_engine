#pragma once

#include <atomic>
#include <expected>
#include <functional>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "logline.h"

/// \brief what long running work tells whoever waits for it
///
/// a page hands one to work running on a background thread and polls it once per frame; the
/// command line hands one that prints, so the same work runs in both
class ProgressReport
{
public:
   virtual ~ProgressReport() = default;

   /// \brief a line for the output, such as "gameplay.mp4 (0.70 MB)"
   virtual void addLine(std::string text, LogLine::Level level = LogLine::Level::Information) = 0;

   /// \brief a new step started, such as "Downloading"; its fraction starts at zero
   virtual void beginStep(std::string step) = 0;

   /// \brief how far the current step is, from 0 to 1
   virtual void setFraction(float fraction) = 0;

   /// \brief for work that hands the stop request on, such as a download
   [[nodiscard]] virtual std::stop_token stopToken() const = 0;

   /// \return whether the work should end as soon as it can
   [[nodiscard]] bool isStopRequested() const;
};

/// \brief prints what the work reports, for the command line modes; the work is never asked to stop
///
/// lines that follow a step are indented below it; warnings and errors go to the error stream
class ConsoleProgressReport : public ProgressReport
{
public:
   void addLine(std::string text, LogLine::Level level = LogLine::Level::Information) override;
   void beginStep(std::string step) override;
   void setFraction(float fraction) override;
   [[nodiscard]] std::stop_token stopToken() const override;

private:
   bool _has_step = false;
};

/// \brief the step the work is in and how far it is
struct TaskProgress
{
   std::string _step;
   float _fraction = 0.0f;
};

/// \brief a summary of what work did, or why it failed, for work that has nothing else to hand back
using TaskSummary = std::expected<std::string, std::string>;

/// \brief the part of a BackgroundTask that does not depend on its result: what the work reports,
///        guarded for the page's thread and the work's thread
class TaskChannel final : public ProgressReport
{
public:
   void addLine(std::string text, LogLine::Level level = LogLine::Level::Information) override;
   void beginStep(std::string step) override;
   void setFraction(float fraction) override;
   [[nodiscard]] std::stop_token stopToken() const override;

   /// \brief marks the channel as running with its progress reset, on the page's thread before the work starts
   void prepareRun();

   /// \brief runs the work on the work's thread and marks the channel as finished afterwards
   void run(std::stop_token stop_token, const std::function<void()>& work);

   [[nodiscard]] bool isRunning() const;
   [[nodiscard]] TaskProgress progress() const;
   [[nodiscard]] std::vector<LogLine> takeLines();

private:
   mutable std::mutex _mutex;            //!< guards _pending_lines and _progress
   std::vector<LogLine> _pending_lines;  //!< reported but not yet taken
   TaskProgress _progress;
   std::stop_token _stop_token;  //!< only touched on the work's thread
   std::atomic<bool> _is_running{false};
};

/// \brief runs one piece of work on a thread of its own, so the workbench window stays responsive
///
/// the work reports through a ProgressReport whose lines and progress the page takes once per
/// frame, and hands back a Result the page takes once the work has ended. destroying the task
/// asks the work to stop and waits for it
template <typename Result>
class BackgroundTask
{
public:
   using Work = std::function<Result(ProgressReport& report)>;

   BackgroundTask() = default;
   BackgroundTask(const BackgroundTask&) = delete;
   BackgroundTask& operator=(const BackgroundTask&) = delete;

   /// \brief starts the work, unless work is still running
   void start(Work work)
   {
      if (isRunning())
      {
         return;
      }

      // the previous work has ended, its thread only has to return
      if (_thread.joinable())
      {
         _thread.join();
      }

      _result.reset();
      _channel.prepareRun();
      _thread = std::jthread([this, work = std::move(work)](std::stop_token stop_token)
                             { _channel.run(stop_token, [this, &work]() { _result = work(_channel); }); });
   }

   /// \brief asks the work to end; it ends at its next check
   void requestStop()
   {
      _thread.request_stop();
   }

   [[nodiscard]] bool isRunning() const
   {
      return _channel.isRunning();
   }

   [[nodiscard]] TaskProgress progress() const
   {
      return _channel.progress();
   }

   /// \brief moves the lines reported since the last call to the caller
   [[nodiscard]] std::vector<LogLine> takeLines()
   {
      return _channel.takeLines();
   }

   /// \brief what the work handed back, once, in the first call after it ended
   [[nodiscard]] std::optional<Result> takeResult()
   {
      // the work's thread writes the result before it marks the channel as finished, and only
      // then; the page reads it only afterwards, so the running flag orders both sides
      if (isRunning())
      {
         return std::nullopt;
      }

      return std::exchange(_result, std::nullopt);
   }

private:
   TaskChannel _channel;
   std::optional<Result> _result;

   // declared last, so it is stopped and joined before the members its work uses are destroyed
   std::jthread _thread;
};
