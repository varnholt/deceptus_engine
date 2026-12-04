#include "crashhandler.h"

#if defined(_WIN32)
#define CRASH_HANDLER_WINDOWS
#elif (defined(__linux__) || defined(__APPLE__)) && !defined(__EMSCRIPTEN__) && !defined(__SWITCH__)
#define CRASH_HANDLER_POSIX
#endif

#if defined(CRASH_HANDLER_WINDOWS) || defined(CRASH_HANDLER_POSIX)

#include <exception>
#include <format>
#include <string>

#include "framework/tools/log.h"

namespace
{

constexpr int max_stack_frames = 64;

// the log thread writes in batches, so whatever was queued when the process died used to be lost
// together with the reason it died. flushing joins the thread and writes the rest to the file.
void logCrashAndFlush(const std::string& reason, const std::string& stack_trace)
{
   Log::error(std::format("crash: {}\n{}", reason, stack_trace));
   Log::flush();
}

std::string describeCurrentException()
{
   const auto exception = std::current_exception();
   if (!exception)
   {
      return "abort without an active exception";
   }

   try
   {
      std::rethrow_exception(exception);
   }
   catch (const std::exception& caught)
   {
      return std::format("uncaught exception: {}", caught.what());
   }
   catch (...)
   {
      return "uncaught exception of unknown type";
   }
}

}  // namespace

#endif

#if defined(CRASH_HANDLER_WINDOWS)

#include <windows.h>
// dbghelp.h has to come after windows.h
#include <dbghelp.h>

#include <csignal>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>

#include "framework/tools/gamepaths.h"

namespace
{

std::filesystem::path dumpPath()
{
   auto directory = GamePaths::getGameDataDir() / "crashdumps";
   std::error_code error;
   std::filesystem::create_directories(directory, error);

   const auto now = std::time(nullptr);
   std::tm local{};
   localtime_s(&local, &now);

   std::ostringstream filename;
   filename << std::put_time(&local, "%Y-%m-%d__%H-%M-%S") << ".dmp";
   return directory / filename.str();
}

void writeMiniDump(EXCEPTION_POINTERS* exception_pointers)
{
   const auto path = dumpPath();

   auto* file = CreateFileW(path.wstring().c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
   if (file == INVALID_HANDLE_VALUE)
   {
      return;
   }

   MINIDUMP_EXCEPTION_INFORMATION exception_info{};
   exception_info.ThreadId = GetCurrentThreadId();
   exception_info.ExceptionPointers = exception_pointers;
   exception_info.ClientPointers = FALSE;

   // MiniDumpWithThreadInfo and the memory ranges keep enough context to walk every thread's
   // stack afterwards, which is the point: these crashes only happen with no debugger attached.
   const auto type = static_cast<MINIDUMP_TYPE>(
      MiniDumpWithThreadInfo | MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithDataSegs | MiniDumpWithHandleData
   );

   // an uncaught c++ exception has no exception record, the dump then shows the terminate handler's stack
   auto* exception_info_or_none = (exception_pointers != nullptr) ? &exception_info : nullptr;
   MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, type, exception_info_or_none, nullptr, nullptr);
   CloseHandle(file);

   // the log thread is very likely gone by now, so report on stderr where it is still visible
   fwprintf(stderr, L"\ncrash dump written to %s\n", path.wstring().c_str());
   fflush(stderr);
}

std::string describeFrame(HANDLE process, DWORD64 address)
{
   std::string module_name = "?";
   DWORD64 module_base = 0;
   IMAGEHLP_MODULE64 module_info{};
   module_info.SizeOfStruct = sizeof(module_info);
   if (SymGetModuleInfo64(process, address, &module_info))
   {
      module_name = module_info.ModuleName;
      module_base = module_info.BaseOfImage;
   }

   // without the pdb next to the exe only module and offset are known; they are enough to look the
   // frame up later in the symbols kept with the release
   auto description = std::format("{}+0x{:x}", module_name, address - module_base);

   alignas(SYMBOL_INFO) char symbol_buffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME]{};
   auto* symbol = reinterpret_cast<SYMBOL_INFO*>(symbol_buffer);
   symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
   symbol->MaxNameLen = MAX_SYM_NAME;
   DWORD64 symbol_displacement = 0;
   if (SymFromAddr(process, address, &symbol_displacement, symbol))
   {
      description += std::format(" {}+0x{:x}", symbol->Name, symbol_displacement);
   }

   IMAGEHLP_LINE64 line{};
   line.SizeOfStruct = sizeof(line);
   DWORD line_displacement = 0;
   if (SymGetLineFromAddr64(process, address, &line_displacement, &line))
   {
      description += std::format(" ({}:{})", std::filesystem::path{line.FileName}.filename().string(), line.LineNumber);
   }

   return description;
}

std::string walkStack(const CONTEXT& crash_context)
{
   const auto process = GetCurrentProcess();
   const auto thread = GetCurrentThread();

   SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
   SymInitialize(process, nullptr, TRUE);

   // StackWalk64 moves the context from frame to frame, so it gets a copy
   auto context = crash_context;
   STACKFRAME64 frame{};
#if defined(_M_ARM64)
   constexpr DWORD machine = IMAGE_FILE_MACHINE_ARM64;
   frame.AddrPC.Offset = context.Pc;
   frame.AddrStack.Offset = context.Sp;
   frame.AddrFrame.Offset = context.Fp;
#else
   constexpr DWORD machine = IMAGE_FILE_MACHINE_AMD64;
   frame.AddrPC.Offset = context.Rip;
   frame.AddrStack.Offset = context.Rsp;
   frame.AddrFrame.Offset = context.Rbp;
#endif
   frame.AddrPC.Mode = AddrModeFlat;
   frame.AddrStack.Mode = AddrModeFlat;
   frame.AddrFrame.Mode = AddrModeFlat;

   std::string stack_trace;
   for (auto frame_index = 0; frame_index < max_stack_frames; frame_index++)
   {
      const auto has_frame =
         StackWalk64(machine, process, thread, &frame, &context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr);
      if ((!has_frame) || (frame.AddrPC.Offset == 0))
      {
         break;
      }

      stack_trace += std::format("   #{} {}\n", frame_index, describeFrame(process, frame.AddrPC.Offset));
   }

   SymCleanup(process);
   return stack_trace;
}

// the code msvc raises for every c++ throw ('msc' in its low bytes); a c++ exception nobody caught
// reaches the filter with it rather than going through std::terminate
constexpr DWORD msvc_cpp_exception_code = 0xe06d7363;

std::string_view exceptionName(DWORD code)
{
   switch (code)
   {
      case EXCEPTION_ACCESS_VIOLATION:
         return "access violation";
      case EXCEPTION_STACK_OVERFLOW:
         return "stack overflow";
      case EXCEPTION_INT_DIVIDE_BY_ZERO:
         return "division by zero";
      case EXCEPTION_ILLEGAL_INSTRUCTION:
         return "illegal instruction";
      case msvc_cpp_exception_code:
         return "uncaught c++ exception";
      default:
         return "exception";
   }
}

LONG WINAPI handleUnhandledException(EXCEPTION_POINTERS* exception_pointers)
{
   // the dump comes first: it is the most complete record and must not depend on the log still working
   writeMiniDump(exception_pointers);

   const auto* record = exception_pointers->ExceptionRecord;
   const auto reason = std::format(
      "{} 0x{:08x} at 0x{:x}",
      exceptionName(record->ExceptionCode),
      record->ExceptionCode,
      reinterpret_cast<std::uintptr_t>(record->ExceptionAddress)
   );
   logCrashAndFlush(reason, walkStack(*exception_pointers->ContextRecord));

   return EXCEPTION_EXECUTE_HANDLER;
}

// abort(), and with it a c++ exception that leaves a thread function, never reaches the unhandled
// exception filter. std::set_terminate would not do here: msvc keeps the terminate handler per
// thread, while the abort signal handler is the same for every thread.
void handleAbortSignal(int /*signal_number*/)
{
   writeMiniDump(nullptr);

   CONTEXT context{};
   RtlCaptureContext(&context);
   logCrashAndFlush(describeCurrentException(), walkStack(context));
}

}  // namespace

namespace CrashHandler
{

void install()
{
   SetUnhandledExceptionFilter(handleUnhandledException);
   std::signal(SIGABRT, handleAbortSignal);
}

}  // namespace CrashHandler

#elif defined(CRASH_HANDLER_POSIX)

#include <array>
#include <csignal>
#include <cstdlib>
#include <cstring>

#include <execinfo.h>

namespace
{

constexpr std::array crash_signals{SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT};

// backtrace_symbols gives module and offset, e.g. "deceptus(+0x1a2b3)", which addr2line or atos turn
// into file and line with the binary of the same build
std::string captureStackTrace()
{
   std::array<void*, max_stack_frames> addresses{};
   const auto frame_count = backtrace(addresses.data(), static_cast<int>(addresses.size()));
   auto* symbols = backtrace_symbols(addresses.data(), frame_count);

   std::string stack_trace;
   for (auto frame_index = 0; frame_index < frame_count; frame_index++)
   {
      stack_trace += std::format("   #{} {}\n", frame_index, (symbols != nullptr) ? symbols[frame_index] : "?");
   }

   std::free(symbols);
   return stack_trace;
}

void restoreDefaultSignalHandlers()
{
   for (const auto crash_signal : crash_signals)
   {
      std::signal(crash_signal, SIG_DFL);
   }
}

// logging and allocating are not async-signal-safe. the process is lost at this point anyway, and a
// trace that makes it to the file most of the time is worth more than none.
void handleCrashSignal(int signal_number)
{
   // defaults first, so a second fault in here, or the raise below, ends the process instead of coming back
   restoreDefaultSignalHandlers();
   logCrashAndFlush(std::format("signal {} ({})", signal_number, strsignal(signal_number)), captureStackTrace());
   std::raise(signal_number);
}

void handleTerminate()
{
   // the abort below would otherwise log the same stack a second time through the SIGABRT handler
   restoreDefaultSignalHandlers();
   logCrashAndFlush(describeCurrentException(), captureStackTrace());
   std::abort();
}

}  // namespace

namespace CrashHandler
{

void install()
{
   for (const auto crash_signal : crash_signals)
   {
      std::signal(crash_signal, handleCrashSignal);
   }
   std::set_terminate(handleTerminate);
}

}  // namespace CrashHandler

#else

namespace CrashHandler
{
void install()
{
}
}  // namespace CrashHandler

#endif
