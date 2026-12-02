#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

//! the file next to the game naming what an update replaces
constexpr auto update_list_file_name = "update_list.json";

/// \brief reads the files and directories an update replaces, `{"entries": ["game.exe", "data/sprites", ...]}`
///
/// the list names only what the build owns: level files that artists change in their game
/// directory are left out on purpose, so an update never overwrites their work.
/// entries are relative to the game directory; a directory is replaced as a whole, so entries
/// inside another entry are dropped.
/// \return the entries with forward slashes and sorted, otherwise why the file could not be read
[[nodiscard]] std::expected<std::vector<std::filesystem::path>, std::string> readUpdateList(const std::filesystem::path& list_file);
