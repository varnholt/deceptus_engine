#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string_view>

/// \brief finds the first of the candidate paths below the working directory or one of its parents
///
/// the workbench is started from the game directory, the repository root or somewhere inside
/// either, so every plugin that works on game data looks for it this way instead of assuming
/// the working directory
///
/// \param candidates relative directory paths, tried in order at each level
/// \return the first existing candidate, nearest level first
[[nodiscard]] std::optional<std::filesystem::path> findDirectoryUpwards(std::span<const std::string_view> candidates);

/// \brief the game's `data` directory, found as described above
[[nodiscard]] std::optional<std::filesystem::path> findDataDirectory();
