#pragma once

#include <filesystem>

/// \brief the executable of the running process, e.g. the workbench itself, so a copy or an update
///        can tell when it is about to replace the program that is doing it
[[nodiscard]] std::filesystem::path runningExecutable();
