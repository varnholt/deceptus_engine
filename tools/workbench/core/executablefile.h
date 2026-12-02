#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

/// \brief the file name of a program on this system: the name with `.exe` on windows, the bare name elsewhere
[[nodiscard]] std::string executableFileName(std::string_view name);

/// \brief the extensions a file picker lists programs by: `.exe` on windows, files without an extension elsewhere
[[nodiscard]] std::vector<std::string> executableFileExtensions();

/// \brief the executable itself when it is a path, otherwise the program of that name on the PATH
/// \return the program, otherwise why it was not found
[[nodiscard]] std::expected<std::filesystem::path, std::string> findExecutable(const std::filesystem::path& executable);
