#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <span>
#include <string>

#include "childprocess.h"

/// \brief the operating system's side of a ChildProcess, implemented once per system
///
/// childprocess.cpp reads the output and keeps the state; the functions here only start, read,
/// wait for and end the program, so the systems differ in nothing else

/// \brief the handles of a started program; defined by each system's implementation
struct NativeProcess;

/// \brief releases the handles of a program without ending it
struct NativeProcessDeleter
{
   void operator()(NativeProcess* process) const;
};

using NativeProcessPointer = std::unique_ptr<NativeProcess, NativeProcessDeleter>;

/// \brief how a program ended, as the system reports it
struct NativeExit
{
   std::uint32_t _exit_code = 0;
   bool _is_crash = false;  //!< ended by an unhandled exception or a signal rather than by returning
};

/// \brief starts the program with its standard output and error going into one pipe the workbench reads
/// \return the started program, otherwise why it could not be started
[[nodiscard]] std::expected<NativeProcessPointer, std::string> startNativeProcess(const ChildProcess::StartParameters& parameters);

/// \brief waits for output of the program
/// \return the number of bytes read into the buffer, zero once the program and every program it
///         started have closed the output
[[nodiscard]] std::size_t readNativeOutput(NativeProcess& process, std::span<char> buffer);

/// \brief waits until the program has ended
[[nodiscard]] NativeExit waitForNativeExit(NativeProcess& process);

/// \brief ends the program and every program it started, at once
void terminateNativeProcess(NativeProcess& process);

[[nodiscard]] std::uint32_t nativeProcessId(const NativeProcess& process);
