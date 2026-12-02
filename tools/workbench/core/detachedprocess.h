#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

/// \brief starts a program that belongs to the user rather than to the workbench, such as Tiled or a browser
///
/// nothing reads its output or waits for it, and it keeps running when the workbench is closed
/// \param arguments utf-8, quoted for the program as needed
/// \return nothing on success, otherwise why the program could not be started
[[nodiscard]] std::expected<void, std::string> startDetachedProcess(
   const std::filesystem::path& executable,
   const std::vector<std::string>& arguments,
   const std::filesystem::path& working_directory
);
