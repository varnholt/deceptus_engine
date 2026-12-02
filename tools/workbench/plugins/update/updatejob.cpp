#include "updatejob.h"

#include <format>
#include <utility>

/// \brief hands what the update reports over to the page's thread
class UpdateJob::ThreadObserver : public UpdateObserver
{
public:
   explicit ThreadObserver(UpdateJob& job) : _job(job)
   {
   }

   void beginStep(std::string_view step) override
   {
      const std::scoped_lock lock(_job._mutex);
      _job._progress = {std::string{step}, 0.0f};
   }

   void setStepProgress(float fraction) override
   {
      const std::scoped_lock lock(_job._mutex);
      _job._progress._fraction = fraction;
   }

   void log(UpdateLogLine line) override
   {
      const std::scoped_lock lock(_job._mutex);
      _job._pending_lines.push_back(std::move(line));
   }

private:
   UpdateJob& _job;
};

void UpdateJob::startReleaseCheck()
{
   if (_is_running.exchange(true))
   {
      return;
   }

   // the previous thread has finished its task; assigning joins it
   _thread = std::jthread([this](std::stop_token stop_token) { checkRelease(stop_token); });
}

void UpdateJob::startUpdate(const std::filesystem::path& game_directory)
{
   if (_is_running.exchange(true))
   {
      return;
   }

   _thread = std::jthread([this, game_directory](std::stop_token stop_token) { update(game_directory, stop_token); });
}

void UpdateJob::cancel()
{
   _thread.request_stop();
}

bool UpdateJob::isRunning() const
{
   return _is_running;
}

UpdateJob::Progress UpdateJob::progress() const
{
   const std::scoped_lock lock(_mutex);
   return _progress;
}

std::optional<BuildRelease> UpdateJob::latestRelease() const
{
   const std::scoped_lock lock(_mutex);
   return _latest_release;
}

std::vector<UpdateLogLine> UpdateJob::takeLogLines()
{
   const std::scoped_lock lock(_mutex);
   return std::exchange(_pending_lines, {});
}

std::optional<UpdateJob::Outcome> UpdateJob::takeOutcome()
{
   const std::scoped_lock lock(_mutex);
   return std::exchange(_outcome, std::nullopt);
}

void UpdateJob::checkRelease(std::stop_token stop_token)
{
   ThreadObserver observer(*this);
   observer.beginStep("Finding the latest build");

   const auto release = findLatestRelease(stop_token);
   if (!release.has_value())
   {
      finish({Outcome::Kind::Failure, std::format("The latest build could not be found: {}", release.error())});
      return;
   }

   {
      const std::scoped_lock lock(_mutex);
      _latest_release = *release;
   }
   finish({Outcome::Kind::Success, std::format("The latest build is {}.", release->_version)});
}

void UpdateJob::update(const std::filesystem::path& game_directory, std::stop_token stop_token)
{
   ThreadObserver observer(*this);
   const auto game_update = updateGameDirectory(game_directory, observer, stop_token);
   if (!game_update.has_value())
   {
      if (stop_token.stop_requested())
      {
         finish({Outcome::Kind::Cancelled, "The update was cancelled; nothing was changed."});
         return;
      }

      observer.log({game_update.error(), UpdateLogLine::Level::Error});
      finish({Outcome::Kind::Failure, std::format("The update failed: {}", game_update.error())});
      return;
   }

   {
      const std::scoped_lock lock(_mutex);
      _latest_release = game_update->_release;
   }

   const auto restart_hint =
      game_update->_replacement._has_replaced_running_executable ? " Restart the workbench to use its new version." : "";
   finish({Outcome::Kind::Success, std::format("Updated to build {}.{}", game_update->_release._version, restart_hint)});
}

void UpdateJob::finish(Outcome outcome)
{
   {
      const std::scoped_lock lock(_mutex);
      _outcome = std::move(outcome);
   }
   _is_running = false;
}
