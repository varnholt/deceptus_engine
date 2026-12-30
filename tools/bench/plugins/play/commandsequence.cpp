#include "commandsequence.h"

#include <iterator>
#include <utility>

namespace
{
std::string describeCommand(const ChildProcess::StartParameters& start)
{
   auto description = "> " + start._executable.string();
   for (const auto& argument : start._arguments)
   {
      description += " " + argument;
   }
   return description;
}

void appendLines(std::vector<std::string>& lines, std::vector<std::string> new_lines)
{
   lines.insert(lines.end(), std::make_move_iterator(new_lines.begin()), std::make_move_iterator(new_lines.end()));
}
}  // namespace

void CommandSequence::start(std::vector<PlatformCommand> commands)
{
   if (_is_running)
   {
      return;
   }

   _pending_commands.assign(std::make_move_iterator(commands.begin()), std::make_move_iterator(commands.end()));
   _ending.reset();
   _is_running = true;
   startNextCommand();
}

void CommandSequence::stop()
{
   if (!_is_running)
   {
      return;
   }

   _pending_commands.clear();
   _process.stop();

   // ending the docker client leaves its container running, so the container is removed as well
   if (_running_container_name.has_value() && !_container_removal.isRunning())
   {
      static_cast<void>(_container_removal.start(removeContainerCommand(*_running_container_name)._start));
   }
}

void CommandSequence::update()
{
   appendLines(_output_lines, _process.takeOutputLines());
   appendLines(_output_lines, _container_removal.takeOutputLines());
   static_cast<void>(_container_removal.takeEnding());

   const auto ending = _process.takeEnding();
   if (!ending.has_value())
   {
      return;
   }

   _running_container_name.reset();
   if (ending->isSuccess() && !_pending_commands.empty())
   {
      startNextCommand();
      return;
   }

   finish(
      {._last_command = *ending, ._failure_reason = (ending->isSuccess() || ending->_was_stopped) ? std::string{} : _running_failure_reason}
   );
}

bool CommandSequence::isRunning() const
{
   return _is_running;
}

std::optional<std::uint32_t> CommandSequence::processId() const
{
   return _process.processId();
}

std::vector<std::string> CommandSequence::takeOutputLines()
{
   return std::exchange(_output_lines, {});
}

std::optional<CommandSequence::Ending> CommandSequence::takeEnding()
{
   return std::exchange(_ending, std::nullopt);
}

void CommandSequence::startNextCommand()
{
   auto command = std::move(_pending_commands.front());
   _pending_commands.pop_front();

   _output_lines.push_back(describeCommand(command._start));
   const auto started = _process.start(command._start);
   if (!started.has_value())
   {
      _pending_commands.clear();
      finish({._start_error = started.error()});
      return;
   }

   _running_container_name = std::move(command._container_name);
   _running_failure_reason = std::move(command._failure_reason);
}

void CommandSequence::finish(Ending ending)
{
   _ending = std::move(ending);
   _is_running = false;
}
