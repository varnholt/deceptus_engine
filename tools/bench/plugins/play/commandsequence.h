#pragma once

#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "childprocess.h"
#include "platformcommands.h"

/// \brief runs commands one after another, stopping at the first that fails, and gathers their output
///
/// a page polls it once per frame with update(), which starts the next command once the previous
/// one has ended successfully. each command's line goes into the output ahead of what it writes.
class CommandSequence
{
public:
   /// \brief how the sequence ended
   struct Ending
   {
      ChildProcess::Ending _last_command;  //!< the command that ended the sequence
      std::string _start_error;            //!< why a command could not be started, empty when all could
      std::string _failure_reason;         //!< what the last command's failure means, when the command says so
   };

   /// \brief starts the first command, unless a sequence is still running
   void start(std::vector<PlatformCommand> commands);

   /// \brief ends the running command and drops the ones after it; a docker container it runs is removed
   void stop();

   /// \brief collects the running command's output and starts the next command when it has ended
   void update();

   [[nodiscard]] bool isRunning() const;

   /// \return the process id of the running command, e.g. to find the window of the game it started
   [[nodiscard]] std::optional<std::uint32_t> processId() const;

   /// \brief moves the lines gathered since the last call to the caller
   [[nodiscard]] std::vector<std::string> takeOutputLines();

   /// \brief how the last sequence ended, once, in the first call after it ended
   [[nodiscard]] std::optional<Ending> takeEnding();

private:
   void startNextCommand();
   void finish(Ending ending);

   std::deque<PlatformCommand> _pending_commands;
   std::optional<std::string> _running_container_name;
   std::string _running_failure_reason;
   bool _is_running = false;
   ChildProcess _process;
   ChildProcess _container_removal;  //!< runs "docker rm" for a stopped command
   std::vector<std::string> _output_lines;
   std::optional<Ending> _ending;
};
