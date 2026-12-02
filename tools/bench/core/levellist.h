#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/// \brief the level names listed in `config/levels.json`, e.g. `data/level-catacombs/level.json`
[[nodiscard]] std::vector<std::string> readLevelNames(const std::filesystem::path& data_directory);

/// \brief how a level is shown in a list: its directory, e.g. `level-catacombs`
[[nodiscard]] std::string levelLabel(const std::string& level_name);

/// \brief the map a level plays, the `filename` of its level json, e.g. `data/level-catacombs/catacombs.tmx`
/// \return the map's path in the game directory, nothing when the level json names none
[[nodiscard]] std::optional<std::filesystem::path> readLevelMap(const std::filesystem::path& data_directory, const std::string& level_name);

/// \brief the levels.json entry that plays a map
struct LevelOfMap
{
   std::string _level_name;    //!< the levels.json entry, e.g. `data/level-catacombs/level.json`
   bool _is_same_file = true;  //!< false when only the file name matched, e.g. a map in the artists' repository
};

/// \brief finds the level that plays a map: the level whose map is this very file, or else the only
///        level whose map has the same file name
///
/// the file name fallback lets a map opened in another checkout, such as the artists' repository,
/// start the level the game has of it
[[nodiscard]] std::optional<LevelOfMap> findLevelOfMap(const std::filesystem::path& data_directory, const std::filesystem::path& map_file);
