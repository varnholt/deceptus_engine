#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <format>
#include <vector>

#include "detachedprocess.h"
#include "executablefile.h"
#include "nativeprocess.h"

struct NativeProcess
{
   HANDLE _process = nullptr;
   HANDLE _job = nullptr;  //!< holds the program and every program it starts, so terminating it ends them all
   HANDLE _output_read = nullptr;
};

namespace
{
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

std::string describeWindowsError(std::string_view action, DWORD error_code)
{
   return std::format("{} failed with windows error {}", action, error_code);
}

/// \brief one argument quoted so that CommandLineToArgvW and the c runtime read it back unchanged
std::wstring quoteArgument(const std::wstring& argument)
{
   const auto needs_quotes = argument.empty() || (argument.find_first_of(L" \t\n\v\"") != std::wstring::npos);
   if (!needs_quotes)
   {
      return argument;
   }

   // backslashes are literal unless they run into a quote, where each one has to be doubled
   std::wstring quoted = L"\"";
   std::size_t backslash_count = 0;
   for (const auto character : argument)
   {
      if (character == L'\\')
      {
         backslash_count++;
         continue;
      }

      const auto escaped_backslash_count = (character == L'"') ? ((backslash_count * 2) + 1) : backslash_count;
      quoted.append(escaped_backslash_count, L'\\');
      quoted.push_back(character);
      backslash_count = 0;
   }

   quoted.append(backslash_count * 2, L'\\');
   quoted.push_back(L'"');
   return quoted;
}

/// \brief the command line of the program, in a buffer of its own since CreateProcessW may write into it
std::vector<wchar_t> buildCommandLine(const std::filesystem::path& executable, const std::vector<std::string>& arguments)
{
   auto command_line = quoteArgument(executable.wstring());
   for (const auto& argument : arguments)
   {
      command_line += L" " + quoteArgument(toWide(argument));
   }

   std::vector<wchar_t> buffer(command_line.begin(), command_line.end());
   buffer.push_back(L'\0');
   return buffer;
}
}  // namespace

void NativeProcessDeleter::operator()(NativeProcess* process) const
{
   for (auto* handle : {process->_output_read, process->_process, process->_job})
   {
      if (handle != nullptr)
      {
         CloseHandle(handle);
      }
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
   auto command_line = buildCommandLine(*executable, parameters._arguments);

   // the program starts suspended so it is in the job before it can start programs of its own
   PROCESS_INFORMATION process_information{};
   const auto is_created = CreateProcessW(
      executable->c_str(),
      command_line.data(),
      nullptr,
      nullptr,
      TRUE,
      CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT | CREATE_SUSPENDED,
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

   // a program that cannot be put into a job still runs; terminating it then ends only the program itself
   HANDLE job = CreateJobObjectW(nullptr, nullptr);
   if ((job != nullptr) && (AssignProcessToJobObject(job, process_information.hProcess) == FALSE))
   {
      CloseHandle(job);
      job = nullptr;
   }

   ResumeThread(process_information.hThread);
   CloseHandle(process_information.hThread);

   return NativeProcessPointer(new NativeProcess{._process = process_information.hProcess, ._job = job, ._output_read = output_read});
}

std::size_t readNativeOutput(NativeProcess& process, std::span<char> buffer)
{
   // ReadFile fails with a broken pipe once the program and everything it started have closed the
   // write end, which is the end of the output
   DWORD bytes_read = 0;
   if (ReadFile(process._output_read, buffer.data(), static_cast<DWORD>(buffer.size()), &bytes_read, nullptr) == FALSE)
   {
      return 0;
   }

   return bytes_read;
}

NativeExit waitForNativeExit(NativeProcess& process)
{
   WaitForSingleObject(process._process, INFINITE);

   DWORD exit_code = 0;
   GetExitCodeProcess(process._process, &exit_code);
   return {._exit_code = exit_code, ._is_crash = ((exit_code & ntstatus_error_severity) == ntstatus_error_severity)};
}

void terminateNativeProcess(NativeProcess& process)
{
   if ((process._job == nullptr) || (TerminateJobObject(process._job, stopped_exit_code) == FALSE))
   {
      TerminateProcess(process._process, stopped_exit_code);
   }
}

std::uint32_t nativeProcessId(const NativeProcess& process)
{
   return static_cast<std::uint32_t>(GetProcessId(process._process));
}

std::expected<void, std::string> startDetachedProcess(
   const std::filesystem::path& executable,
   const std::vector<std::string>& arguments,
   const std::filesystem::path& working_directory
)
{
   auto command_line = buildCommandLine(executable, arguments);

   STARTUPINFOW startup_info{};
   startup_info.cb = sizeof(startup_info);
   PROCESS_INFORMATION process_information{};

   // no handles are inherited and nothing waits for it
   if (
      CreateProcessW(
         executable.c_str(),
         command_line.data(),
         nullptr,
         nullptr,
         FALSE,
         CREATE_NEW_PROCESS_GROUP,
         nullptr,
         working_directory.c_str(),
         &startup_info,
         &process_information
      ) == FALSE
   )
   {
      return std::unexpected(describeWindowsError(std::format("Starting {}", executable.string()), GetLastError()));
   }

   CloseHandle(process_information.hThread);
   CloseHandle(process_information.hProcess);
   return {};
}
