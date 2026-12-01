#pragma once

#include <filesystem>
#include <string>
#include <vector>

/// \brief the level names listed in `config/levels.json`, e.g. `data/level-catacombs/level.json`
[[nodiscard]] std::vector<std::string> readLevelNames(const std::filesystem::path& data_directory);

/// \brief how a level is shown in a list: its directory, e.g. `level-catacombs`
[[nodiscard]] std::string levelLabel(const std::string& level_name);
