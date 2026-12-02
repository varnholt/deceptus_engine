#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>

/// \brief Tiled where it is usually installed: on windows where its installers put Tiled.exe,
///        `%ProgramFiles%\Tiled` for all users and `%LOCALAPPDATA%\Programs\Tiled` for one; elsewhere
///        `tiled` on the PATH, and on macos also `/Applications/Tiled.app`
/// \return nothing when Tiled is in none of these places
[[nodiscard]] std::optional<std::filesystem::path> findInstalledTiled();

/// \brief opens a map in Tiled as a program of its own, which keeps running when the workbench is closed
///
/// Tiled's command line takes only files, so it cannot be told to select an object
/// \return why Tiled could not be started
[[nodiscard]] std::expected<void, std::string>
openInTiled(const std::filesystem::path& tiled_executable, const std::filesystem::path& map_file);
