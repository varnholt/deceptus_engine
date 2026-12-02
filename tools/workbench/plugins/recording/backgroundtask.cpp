#include "backgroundtask.h"

#include <atomic>
#include <mutex>
#include <utility>

/// \brief what the work thread and the page share
struct BackgroundTask::SharedState : public ProgressReport
{
   void addLine(const std::string& line) override
   {
      const std::scoped_lock lock(_mutex);
      _pending_lines.push_back(line);
   }

   void setFraction(float fraction) override
   {
      _fraction = fraction;
   }

   bool isStopRequested() const override
   {
      return _stop_token.stop_requested();
   }

   std::mutex _mutex;                        //!< guards _pending_lines and _result
   std::vector<std::string> _pending_lines;  //!< lines reported but not yet taken
   std::optional<Result> _result;
   std::atomic<float> _fraction{0.0f};
   std::atomic<bool> _is_running{false};
   std::stop_token _stop_token;
};

BackgroundTask::BackgroundTask() : _state(std::make_shared<SharedState>())
{
}

void BackgroundTask::start(Work work)
{
   if (isRunning())
   {
      return;
   }

   if (_thread.joinable())
   {
      _thread.join();
   }

   _state->_fraction = 0.0f;
   _state->_is_running = true;
   _thread = std::jthread(
      [state = _state, work = std::move(work)](std::stop_token stop_token)
      {
         state->_stop_token = stop_token;
         auto result = work(*state);
         {
            const std::scoped_lock lock(state->_mutex);
            state->_result = std::move(result);
         }
         state->_is_running = false;
      }
   );
}

void BackgroundTask::requestStop()
{
   _thread.request_stop();
}

bool BackgroundTask::isRunning() const
{
   return _state->_is_running;
}

float BackgroundTask::fraction() const
{
   return _state->_fraction;
}

std::vector<std::string> BackgroundTask::takeLines()
{
   const std::scoped_lock lock(_state->_mutex);
   return std::exchange(_state->_pending_lines, {});
}

std::optional<BackgroundTask::Result> BackgroundTask::takeResult()
{
   const std::scoped_lock lock(_state->_mutex);
   return std::exchange(_state->_result, std::nullopt);
}
