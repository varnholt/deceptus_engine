#pragma once

#include <array>
#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "levelcheckresult.h"

/// \brief the checks a level sync from the artists' repository can break, in report order
constexpr std::array all_level_checks{
   LevelCheck::DuplicateObjectNames,
   LevelCheck::ScriptReferences,
   LevelCheck::FileReferences,
   LevelCheck::PropertyNames
};

/// \brief the files of one level the checks read
struct LevelFiles
{
   std::filesystem::path _map_file;
   std::filesystem::path _script_file;     //!< empty when the level has no script, which leaves nothing to resolve
   std::filesystem::path _game_directory;  //!< holds `data`; the map's property paths are relative to it
};

/// \brief the check's name on the command line, e.g. `duplicate_names`
[[nodiscard]] std::string_view levelCheckName(LevelCheck check);

/// \brief the check's heading on the page
[[nodiscard]] std::string_view levelCheckTitle(LevelCheck check);

/// \return the check with that command line name, nothing for an unknown name
[[nodiscard]] std::optional<LevelCheck> findLevelCheck(std::string_view name);

/// \brief the script the engine runs with a map: `level.lua` next to it
/// \return the script, or an empty path when there is none
[[nodiscard]] std::filesystem::path findLevelScript(const std::filesystem::path& map_file);

/// \brief the files of a level listed in levels.json, read from its level description
/// \param level_description e.g. `data/level-catacombs/level.json`, relative to the game directory
/// \return the level's files, or a message saying why the description cannot be used
[[nodiscard]] std::expected<LevelFiles, std::string>
readLevelFiles(const std::filesystem::path& level_description, const std::filesystem::path& game_directory);

/// \brief runs the checks on one level; a map that cannot be read fails every check
[[nodiscard]] std::vector<LevelCheckResult> runLevelChecks(const LevelFiles& level_files, std::span<const LevelCheck> checks);
