#include "childprocess.h"

#include <atomic>
#include <mutex>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <format>
#include <iterator>
#endif

/// \brief the state the output reader shares with the page that started the program
///
/// the reader thread holds its own reference, so the state outlives a ChildProcess that is destroyed
/// while the program still runs; the thread then simply ends when the program does
struct ChildProcessState
{
   std::mutex _mutex;                        //!< guards _pending_lines and _ending
   std::vector<std::string> _pending_lines;  //!< lines read but not yet taken
   std::optional<ChildProcess::Ending> _ending;
   std::atomic<bool> _is_running{false};
   std::atomic<bool> _was_stopped{false};

#ifdef _WIN32
   HANDLE _process = nullptr;
   HANDLE _output_read = nullptr;

   ~ChildProcessState()
   {
      if (_output_read != nullptr)
      {
         CloseHandle(_output_read);
      }

      if (_process != nullptr)
      {
         CloseHandle(_process);
      }
   }
#endif
};

struct ChildProcess::Implementation
{
   std::shared_ptr<ChildProcessState> _state;
};

#ifdef _WIN32
namespace
{
/// \brief splits text into complete lines, keeping an unfinished last line for the next chunk
void appendCompleteLines(std::string& unfinished_line, std::string_view chunk, std::vector<std::string>& lines)
{
   for (const auto character : chunk)
   {
      if (character == '\n')
      {
         // a program writing "\r\n" in text mode puts "\r\r\n" into the pipe
         while (!unfinished_line.empty() && (unfinished_line.back() == '\r'))
         {
            unfinished_line.pop_back();
         }
         lines.push_back(std::move(unfinished_line));
         unfinished_line.clear();
      }
      else
      {
         unfinished_line.push_back(character);
      }
   }
}

void handOver(ChildProcessState& state, std::vector<std::string>& lines)
{
   if (lines.empty())
   {
      return;
   }

   const std::scoped_lock lock(state._mutex);
   std::ranges::move(lines, std::back_inserter(state._pending_lines));
   lines.clear();
}

constexpr auto read_chunk_size = 4096;

// the exit code TerminateProcess gives a program ended with stop()
constexpr UINT stopped_exit_code = 1;

// an exit code with both top bits set is an ntstatus error, which is what an unhandled exception
// such as an access violation (0xc0000005) leaves behind
constexpr DWORD ntstatus_error_severity = 0xC0000000;

std::wstring toWide(const std::string& text)
{
   if (text.empty())
   {
      return {};
   }

   const auto wide_length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
   std::wstring wide(static_cast<std::size_t>(wide_length), L'\0');
   MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), wide_length);
   return wide;
}

bool hasVariableName(const std::wstring& entry, const std::wstring& name)
{
   // variable names are case insensitive on windows
   return (entry.size() > name.size()) && (entry[name.size()] == L'=') &&
          (CompareStringOrdinal(entry.c_str(), static_cast<int>(name.size()), name.c_str(), static_cast<int>(name.size()), TRUE) ==
           CSTR_EQUAL);
}

/// \brief the workbench's own environment with the additional variables set, as CreateProcess takes it
std::vector<wchar_t> buildEnvironmentBlock(const std::map<std::string, std::string>& additional_environment)
{
   std::vector<std::wstring> entries;

   auto* const environment_strings = GetEnvironmentStringsW();
   for (const auto* entry = environment_strings; *entry != L'\0'; entry += std::wcslen(entry) + 1)
   {
      entries.emplace_back(entry);
   }
   FreeEnvironmentStringsW(environment_strings);

   for (const auto& [name, value] : additional_environment)
   {
      const auto wide_name = toWide(name);
      std::erase_if(entries, [&wide_name](const std::wstring& entry) { return hasVariableName(entry, wide_name); });
      entries.push_back(wide_name + L"=" + toWide(value));
   }

   // CreateProcess documents the block as sorted by name, case insensitively
   std::ranges::sort(
      entries,
      [](const std::wstring& left, const std::wstring& right)
      { return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN; }
   );

   std::vector<wchar_t> block;
   for (const auto& entry : entries)
   {
      block.insert(block.end(), entry.begin(), entry.end());
      block.push_back(L'\0');
   }
   block.push_back(L'\0');
   return block;
}

void readOutputUntilEnd(const std::shared_ptr<ChildProcessState>& state)
{
   std::string unfinished_line;
   std::vector<std::string> lines;
   char chunk[read_chunk_size];
   DWORD bytes_read = 0;

   // ReadFile fails with a broken pipe once the program and everything it started have closed the
   // write end, which is the end of the output
   while ((ReadFile(state->_output_read, chunk, read_chunk_size, &bytes_read, nullptr) != FALSE) && (bytes_read > 0))
   {
      appendCompleteLines(unfinished_line, {chunk, bytes_read}, lines);
      handOver(*state, lines);
   }

   if (!unfinished_line.empty())
   {
      lines.push_back(std::move(unfinished_line));
      handOver(*state, lines);
   }

   WaitForSingleObject(state->_process, INFINITE);

   DWORD exit_code = 0;
   GetExitCodeProcess(state->_process, &exit_code);

   const auto was_stopped = state->_was_stopped.load();
   {
      const std::scoped_lock lock(state->_mutex);
      state->_ending = ChildProcess::Ending{
         ._exit_code = exit_code,
         ._is_crash = !was_stopped && ((exit_code & ntstatus_error_severity) == ntstatus_error_severity),
         ._was_stopped = was_stopped
      };
   }

   state->_is_running = false;
}

std::string describeWindowsError(std::string_view action, DWORD error_code)
{
   return std::format("{} failed with windows error {}", action, error_code);
}

/// \brief starts the program with its output going into the write end of a new pipe
std::expected<std::shared_ptr<ChildProcessState>, std::string> createProcess(const ChildProcess::StartParameters& parameters)
{
   SECURITY_ATTRIBUTES inheritable{.nLength = sizeof(SECURITY_ATTRIBUTES), .lpSecurityDescriptor = nullptr, .bInheritHandle = TRUE};

   HANDLE output_read = nullptr;
   HANDLE output_write = nullptr;
   if (CreatePipe(&output_read, &output_write, &inheritable, 0) == FALSE)
   {
      return std::unexpected(describeWindowsError("CreatePipe", GetLastError()));
   }

   // only the write end goes to the program; the read end stays with the workbench
   SetHandleInformation(output_read, HANDLE_FLAG_INHERIT, 0);

   // the handle list keeps the program from inheriting any other inheritable handle of the
   // workbench, such as the pipe of a game started earlier
   SIZE_T attribute_list_size = 0;
   InitializeProcThreadAttributeList(nullptr, 1, 0, &attribute_list_size);
   std::vector<std::byte> attribute_list_storage(attribute_list_size);
   auto* const attribute_list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attribute_list_storage.data());
   InitializeProcThreadAttributeList(attribute_list, 1, 0, &attribute_list_size);
   UpdateProcThreadAttribute(attribute_list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &output_write, sizeof(HANDLE), nullptr, nullptr);

   STARTUPINFOEXW startup_information{};
   startup_information.StartupInfo.cb = sizeof(STARTUPINFOEXW);
   startup_information.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
   startup_information.StartupInfo.hStdOutput = output_write;
   startup_information.StartupInfo.hStdError = output_write;
   startup_information.lpAttributeList = attribute_list;

   auto environment_block = buildEnvironmentBlock(parameters._additional_environment);

   // CreateProcessW may write into the command line, so it needs a buffer of its own
   const auto quoted_executable = L"\"" + parameters._executable.wstring() + L"\"";
   std::vector<wchar_t> command_line(quoted_executable.begin(), quoted_executable.end());
   command_line.push_back(L'\0');

   PROCESS_INFORMATION process_information{};
   const auto is_created = CreateProcessW(
      parameters._executable.c_str(),
      command_line.data(),
      nullptr,
      nullptr,
      TRUE,
      CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT,
      environment_block.data(),
      parameters._working_directory.c_str(),
      &startup_information.StartupInfo,
      &process_information
   );
   const auto creation_error_code = GetLastError();

   DeleteProcThreadAttributeList(attribute_list);

   // the program holds its own copy now; keeping this one open would keep the pipe from ever ending
   CloseHandle(output_write);

   if (is_created == FALSE)
   {
      CloseHandle(output_read);
      return std::unexpected(describeWindowsError("CreateProcess", creation_error_code));
   }

   CloseHandle(process_information.hThread);

   auto state = std::make_shared<ChildProcessState>();
   state->_process = process_information.hProcess;
   state->_output_read = output_read;
   state->_is_running = true;
   return state;
}
}  // namespace
#endif

ChildProcess::ChildProcess() : _implementation(std::make_unique<Implementation>())
{
}

ChildProcess::~ChildProcess() = default;

std::expected<void, std::string> ChildProcess::start(const StartParameters& parameters)
{
   if (isRunning())
   {
      return std::unexpected("the program is still running");
   }

#ifdef _WIN32
   auto state = createProcess(parameters);
   if (!state.has_value())
   {
      return std::unexpected(state.error());
   }

   _implementation->_state = *state;

   // the thread keeps the state alive on its own, so it is never joined: it ends with the program
   std::thread(readOutputUntilEnd, _implementation->_state).detach();
   return {};
#else
   static_cast<void>(parameters);
   return std::unexpected("starting a program is only supported on windows");
#endif
}

void ChildProcess::stop()
{
   if (!isRunning())
   {
      return;
   }

#ifdef _WIN32
   _implementation->_state->_was_stopped = true;
   TerminateProcess(_implementation->_state->_process, stopped_exit_code);
#endif
}

bool ChildProcess::isRunning() const
{
   return (_implementation->_state != nullptr) && _implementation->_state->_is_running;
}

std::vector<std::string> ChildProcess::takeOutputLines()
{
   if (_implementation->_state == nullptr)
   {
      return {};
   }

   const std::scoped_lock lock(_implementation->_state->_mutex);
   return std::exchange(_implementation->_state->_pending_lines, {});
}

std::optional<ChildProcess::Ending> ChildProcess::takeEnding()
{
   if (_implementation->_state == nullptr)
   {
      return std::nullopt;
   }

   const std::scoped_lock lock(_implementation->_state->_mutex);
   return std::exchange(_implementation->_state->_ending, std::nullopt);
}
