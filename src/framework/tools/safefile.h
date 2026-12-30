#pragma once

#include <filesystem>
#include <optional>
#include <string>

///
/// \brief Replaces files so that an interrupted write never leaves a half written one behind.
///
namespace SafeFile
{
///
/// \brief Returns where the previous version of a file is kept.
/// \param path File path.
/// \return The path with ".bak" appended.
///
std::filesystem::path getBackupPath(const std::filesystem::path& path);

///
/// \brief Reads a whole file.
/// \param path File path.
/// \return The file's contents, or nothing when it cannot be read.
///
std::optional<std::string> read(const std::filesystem::path& path);

///
/// \brief Writes the contents to a temporary file next to the target and then moves it over the target.
/// \param path File to replace; it stays as it is when writing fails.
/// \param contents New contents.
/// \return True when the target holds the new contents.
///
bool replace(const std::filesystem::path& path, const std::string& contents);

}  // namespace SafeFile
