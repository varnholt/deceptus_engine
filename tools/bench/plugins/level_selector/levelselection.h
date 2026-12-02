#pragma once

#include <filesystem>
#include <optional>
#include <vector>

/// \brief a level found in the data directory and the save slot it was assigned to
struct LevelEntry
{
   std::filesystem::path _directory;
   std::filesystem::path _level_json_path;
   int _index = 0;                 //!< position in levels.json, which is what a save slot refers to
   std::optional<int> _save_slot;  //!< 1-based slot in savestate.json, if any
};

constexpr auto save_slot_count = 3;

/// \brief every `data/<level>/level.json`, skipping the directories that hold no levels
[[nodiscard]] std::vector<LevelEntry> findLevels(const std::filesystem::path& data_directory);

/// \brief writes `config/levels.json` listing every level, in the order given
void writeLevelConfiguration(const std::vector<LevelEntry>& levels, const std::filesystem::path& data_directory);

/// \brief writes `config/savestate.json` with one save per assigned slot, ordered by slot
void writeSaveState(const std::vector<LevelEntry>& levels, const std::filesystem::path& data_directory);
