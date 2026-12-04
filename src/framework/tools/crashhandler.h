#pragma once

/// \brief writes a minidump and a stack trace into the log when the process dies from a crash.
namespace CrashHandler
{

/// \brief installs the unhandled exception filter, crash signal handlers and the terminate handler.
/// \details on windows an access violation that reaches the top of the stack normally kills the
///          process silently, leaving nothing to inspect unless a debugger happened to be attached.
///          this writes a minidump to <appdata>/deceptus/crashdumps so a crash that only reproduces
///          without a debugger can still be analysed afterwards.
///          on windows, linux and macos the crashing thread's stack is also written into the log,
///          and the log is flushed so the lines queued before the crash are not lost. uncaught c++
///          exceptions are logged with their message. a no-op on the web and the switch.
void install();

}  // namespace CrashHandler
