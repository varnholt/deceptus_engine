#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/// \brief a program started by the workbench, whose standard output and error are read line by line
///
/// the program gets the workbench's environment plus the variables it is started with, which
/// reach only this process. its output is read on a background thread and handed over to the
/// caller's thread through takeOutputLines(), so a page can poll it once per frame. stop() ends
/// the program together with every program it started.
class ChildProcess
{
public:
   /// \brief what to run and how
   struct StartParameters
   {
      std::filesystem::path _executable;                           //!< full path, or a bare name looked up on the PATH
      std::vector<std::string> _arguments;                         //!< utf-8, quoted for the program as needed
      std::filesystem::path _working_directory;                    //!< current directory of the program
      std::map<std::string, std::string> _additional_environment;  //!< variables set for this process only, utf-8
   };

   /// \brief how the program ended
   struct Ending
   {
      std::uint32_t _exit_code = 0;
      bool _is_crash = false;     //!< ended by an unhandled exception or a signal rather than by returning
      bool _was_stopped = false;  //!< ended by stop() rather than by itself

      /// \return whether the program ended by itself, returning zero
      [[nodiscard]] bool isSuccess() const
      {
         return !_was_stopped && !_is_crash && (_exit_code == 0);
      }
   };

   ChildProcess();

   /// \brief stops reading the output; a program still running is left running
   ~ChildProcess();

   ChildProcess(const ChildProcess&) = delete;
   ChildProcess& operator=(const ChildProcess&) = delete;

   /// \brief starts the program, unless one is still running
   /// \return nothing on success, otherwise why it could not be started
   [[nodiscard]] std::expected<void, std::string> start(const StartParameters& parameters);

   /// \brief ends the running program at once
   void stop();

   /// \return whether the program has been started and its output is still open
   [[nodiscard]] bool isRunning() const;

   /// \return the process id of the running program, e.g. to find its window
   [[nodiscard]] std::optional<std::uint32_t> processId() const;

   /// \brief moves the complete lines read since the last call to the caller
   [[nodiscard]] std::vector<std::string> takeOutputLines();

   /// \brief how the last program ended, once, in the first call after it ended
   [[nodiscard]] std::optional<Ending> takeEnding();

private:
   struct Implementation;
   std::unique_ptr<Implementation> _implementation;
};
