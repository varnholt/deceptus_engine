#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstring>
#include <format>
#include <map>
#include <thread>
#include <utility>
#include <vector>

#include "detachedprocess.h"
#include "executablefile.h"
#include "nativeprocess.h"

// the environment of the workbench, which posix declares but no header has to
extern char** environ;

struct NativeProcess
{
   pid_t _process_id = 0;  //!< also the id of the program's process group, which its own programs join
   int _output_read = -1;
};

namespace
{
constexpr auto pipe_read_end = 0;
constexpr auto pipe_write_end = 1;

std::string describeError(std::string_view action, int error_number)
{
   return std::format("{} failed: {}", action, std::strerror(error_number));
}

/// \brief strings and the null terminated array of pointers into them that the exec functions take
class ArgumentList
{
public:
   explicit ArgumentList(std::vector<std::string> strings) : _strings(std::move(strings))
   {
      for (auto& text : _strings)
      {
         _pointers.push_back(text.data());
      }
      _pointers.push_back(nullptr);
   }

   ArgumentList(const ArgumentList&) = delete;
   ArgumentList& operator=(const ArgumentList&) = delete;

   [[nodiscard]] char* const* data()
   {
      return _pointers.data();
   }

private:
   std::vector<std::string> _strings;
   std::vector<char*> _pointers;
};

std::vector<std::string> commandArguments(const std::filesystem::path& executable, const std::vector<std::string>& arguments)
{
   std::vector<std::string> command{executable.string()};
   command.insert(command.end(), arguments.begin(), arguments.end());
   return command;
}

bool hasVariableName(std::string_view entry, std::string_view name)
{
   return entry.starts_with(name) && (entry.size() > name.size()) && (entry[name.size()] == '=');
}

/// \brief the workbench's own environment with the additional variables set
std::vector<std::string> buildEnvironment(const std::map<std::string, std::string>& additional_environment)
{
   std::vector<std::string> entries;
   for (auto** entry = environ; *entry != nullptr; ++entry)
   {
      entries.emplace_back(*entry);
   }

   for (const auto& [name, value] : additional_environment)
   {
      std::erase_if(entries, [&name](const std::string& entry) { return hasVariableName(entry, name); });
      entries.push_back(name + "=" + value);
   }

   return entries;
}

/// \brief the options every started program gets: a process group of its own, led by the program,
///        and the working directory
class SpawnOptions
{
public:
   explicit SpawnOptions(const std::filesystem::path& working_directory)
   {
      posix_spawn_file_actions_init(&_file_actions);
      posix_spawnattr_init(&_attributes);
      posix_spawnattr_setflags(&_attributes, POSIX_SPAWN_SETPGROUP);
      posix_spawnattr_setpgroup(&_attributes, 0);

      if (!working_directory.empty())
      {
         posix_spawn_file_actions_addchdir_np(&_file_actions, working_directory.c_str());
      }
   }

   ~SpawnOptions()
   {
      posix_spawn_file_actions_destroy(&_file_actions);
      posix_spawnattr_destroy(&_attributes);
   }

   SpawnOptions(const SpawnOptions&) = delete;
   SpawnOptions& operator=(const SpawnOptions&) = delete;

   /// \brief sends the program's standard output and error into a pipe instead of the workbench's
   void redirectOutput(int output_write)
   {
      posix_spawn_file_actions_adddup2(&_file_actions, output_write, STDOUT_FILENO);
      posix_spawn_file_actions_adddup2(&_file_actions, output_write, STDERR_FILENO);
   }

   /// \return the process id of the started program, otherwise the error number
   [[nodiscard]] std::expected<pid_t, int> spawn(const std::filesystem::path& executable, ArgumentList& arguments, char* const* environment)
   {
      pid_t process_id = 0;
      const auto result = posix_spawn(&process_id, executable.c_str(), &_file_actions, &_attributes, arguments.data(), environment);
      if (result != 0)
      {
         return std::unexpected(result);
      }

      return process_id;
   }

private:
   posix_spawn_file_actions_t _file_actions{};
   posix_spawnattr_t _attributes{};
};

/// \brief a new pipe whose ends are not passed on to any program started later
std::expected<std::array<int, 2>, std::string> createPipe()
{
   std::array<int, 2> ends{};
   if (pipe(ends.data()) != 0)
   {
      return std::unexpected(describeError("pipe", errno));
   }

   // the program gets the write end as its standard output, which a duplicated descriptor keeps
   // open across exec; the originals must not reach this program or any started afterwards,
   // or the pipe would never be seen to end
   for (const auto end : ends)
   {
      fcntl(end, F_SETFD, FD_CLOEXEC);
   }

   return ends;
}
}  // namespace

void NativeProcessDeleter::operator()(NativeProcess* process) const
{
   if (process->_output_read >= 0)
   {
      close(process->_output_read);
   }

   delete process;
}

std::expected<NativeProcessPointer, std::string> startNativeProcess(const ChildProcess::StartParameters& parameters)
{
   const auto executable = findExecutable(parameters._executable);
   if (!executable.has_value())
   {
      return std::unexpected(executable.error());
   }

   const auto pipe_ends = createPipe();
   if (!pipe_ends.has_value())
   {
      return std::unexpected(pipe_ends.error());
   }

   const auto [output_read, output_write] = std::pair{(*pipe_ends)[pipe_read_end], (*pipe_ends)[pipe_write_end]};

   SpawnOptions options(parameters._working_directory);
   options.redirectOutput(output_write);

   ArgumentList arguments(commandArguments(*executable, parameters._arguments));
   ArgumentList environment(buildEnvironment(parameters._additional_environment));
   const auto process_id = options.spawn(*executable, arguments, environment.data());

   // the program holds its own copy now; keeping this one open would keep the pipe from ever ending
   close(output_write);

   if (!process_id.has_value())
   {
      close(output_read);
      return std::unexpected(describeError(std::format("Starting {}", executable->string()), process_id.error()));
   }

   return NativeProcessPointer(new NativeProcess{._process_id = *process_id, ._output_read = output_read});
}

std::size_t readNativeOutput(NativeProcess& process, std::span<char> buffer)
{
   while (true)
   {
      const auto bytes_read = read(process._output_read, buffer.data(), buffer.size());
      if (bytes_read >= 0)
      {
         return static_cast<std::size_t>(bytes_read);
      }

      if (errno != EINTR)
      {
         return 0;
      }
   }
}

NativeExit waitForNativeExit(NativeProcess& process)
{
   int status = 0;
   while ((waitpid(process._process_id, &status, 0) < 0) && (errno == EINTR))
   {
   }

   if (WIFSIGNALED(status))
   {
      return {._exit_code = static_cast<std::uint32_t>(WTERMSIG(status)), ._is_crash = true};
   }

   return {._exit_code = static_cast<std::uint32_t>(WEXITSTATUS(status)), ._is_crash = false};
}

void terminateNativeProcess(NativeProcess& process)
{
   // a negative id addresses the whole process group: the program and every program it started
   kill(-process._process_id, SIGKILL);
}

std::uint32_t nativeProcessId(const NativeProcess& process)
{
   return static_cast<std::uint32_t>(process._process_id);
}

std::expected<void, std::string> startDetachedProcess(
   const std::filesystem::path& executable,
   const std::vector<std::string>& arguments,
   const std::filesystem::path& working_directory
)
{
   const auto found_executable = findExecutable(executable);
   if (!found_executable.has_value())
   {
      return std::unexpected(found_executable.error());
   }

   SpawnOptions options(working_directory);
   ArgumentList argument_list(commandArguments(*found_executable, arguments));
   const auto process_id = options.spawn(*found_executable, argument_list, environ);
   if (!process_id.has_value())
   {
      return std::unexpected(describeError(std::format("Starting {}", found_executable->string()), process_id.error()));
   }

   // nothing else waits for the program, but its exit status has to be collected, or it would stay
   // behind as a zombie until the workbench ends
   std::thread([process_id = *process_id] { waitpid(process_id, nullptr, 0); }).detach();
   return {};
}
