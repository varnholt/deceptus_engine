#include "savestate.h"

#include "framework/tools/log.h"
#include "framework/tools/safefile.h"
#include "game/demo/demomode.h"
#include "game/level/levelregistry.h"

#include <algorithm>
#include <expected>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <ranges>
#include <sstream>

using json = nlohmann::json;

namespace
{
std::expected<std::array<SaveState, 3>, std::string> parseSaveStates(const std::string& data)
{
   try
   {
      std::array<SaveState, 3> save_states;
      const auto save_states_json = json::parse(data);
      std::ranges::transform(
         save_states_json | std::views::take(save_states.size()),
         save_states.begin(),
         [](const json& save_state) { return save_state.get<SaveState>(); }
      );
      return save_states;
   }
   catch (const std::exception& exception)
   {
      return std::unexpected(exception.what());
   }
}

void replaceOrLog(const std::filesystem::path& path, const std::string& data)
{
   if (const auto replaced = SafeFile::replace(path, data); !replaced)
   {
      Log::Error() << replaced.error();
   }
}

// keeps the file being replaced as the backup. a damaged file must not push out a good backup.
void writeSaveFile(const std::string& filename, const std::string& data)
{
   if (const auto previous_data = SafeFile::read(filename); previous_data && parseSaveStates(*previous_data))
   {
      replaceOrLog(SafeFile::getBackupPath(filename), *previous_data);
   }

   replaceOrLog(filename, data);
   GamePaths::flushToPersistentStorage();
}
}  // namespace

std::array<SaveState, 3> SaveState::__save_states;
uint32_t SaveState::__slot = 0;

std::array<SaveState, 3>& SaveState::getSaveStates()
{
   return __save_states;
}

bool SaveState::allEmpty()
{
   return std::all_of(__save_states.begin(), __save_states.end(), [](const auto& s) { return s.isEmpty(); });
}

bool SaveState::isEmpty() const
{
   return _player_info._name.empty();
}

void SaveState::invalidate()
{
   _player_info = {};
   _progress = {};
   _level_index = {};
   _checkpoints = {};
   _level_state = {};
}

int32_t SaveState::getCheckpoint(const std::string& level_description_filename) const
{
   const auto& it = _checkpoints.find(level_description_filename);
   if (it == _checkpoints.end())
   {
      return -1;
   }

   return it->second;
}

void SaveState::setCheckpoint(const std::string& level_description_filename, int32_t checkpoint_index)
{
   _checkpoints[level_description_filename] = checkpoint_index;
}

int32_t SaveState::getCurrentLevelCheckpoint()
{
   const auto level = LevelRegistry::getCurrent();
   if (!level)
   {
      return -1;
   }

   return getCurrent().getCheckpoint(level->getDescriptionFilename());
}

void SaveState::setCurrentLevelCheckpoint(int32_t checkpoint_index)
{
   const auto level = LevelRegistry::getCurrent();
   if (!level)
   {
      return;
   }

   getCurrent().setCheckpoint(level->getDescriptionFilename(), checkpoint_index);
}

int32_t SaveState::computeProgress() const
{
   float progress = 0.0f;
   return static_cast<int32_t>(progress * 100);
}

SaveState& SaveState::getSaveState(uint32_t slot)
{
   return __save_states[slot];
}

PlayerInfo& SaveState::getPlayerInfo()
{
   return __save_states[__slot]._player_info;
}

SaveState& SaveState::getCurrent()
{
   return __save_states[__slot];
}

void SaveState::setCurrent(uint32_t slot)
{
   __slot = slot;
}

void SaveState::deserialize(const std::string& data)
{
   if (data.empty())
   {
      return;
   }

   try
   {
      json save_states = json::parse(data);
      const auto count = std::min(save_states.size(), __save_states.size());
      for (auto i = 0u; i < count; i++)
      {
         __save_states[i] = save_states[i].get<SaveState>();
      }
   }
   catch (const std::exception& e)
   {
      Log::Error() << e.what();
   }
}

void SaveState::deserializeFromFile(const std::string& filename)
{
   const auto data = SafeFile::read(filename).value_or(std::string{});

   if (const auto save_states = parseSaveStates(data); !save_states)
   {
      const auto backup_data = SafeFile::read(SafeFile::getBackupPath(filename));
      if (backup_data && parseSaveStates(*backup_data))
      {
         Log::Warning() << filename << " is damaged, loading its backup: " << save_states.error();
         deserialize(*backup_data);
         return;
      }
   }

   deserialize(data);
}

void SaveState::serializeToFile(const std::string& filename)
{
   // a demo runs in a throwaway slot that stands in for the player's own, so whatever it reaches
   // along the way stays out of the save file
   if (DemoMode::getInstance().isActive())
   {
      return;
   }

   Log::Info() << "saving " << filename;

   writeSaveFile(filename, serialize());
}

std::string SaveState::serialize()
{
   std::stringstream out;
   json arr(__save_states);
   out << std::setw(4) << arr << "\n\n";
   return out.str();
}

void to_json(nlohmann::json& j, const SaveState& data)
{
   j = json{
      {"levelindex", data._level_index},
      {"checkpoints", data._checkpoints},
      {"playerinfo", data._player_info},
      {"levelstate", data._level_state},
      {"progress", data._progress}
   };
}

void from_json(const nlohmann::json& j, SaveState& data)
{
   // loading an older save must not retain facts from the previously active slot
   data._progress = j.value("progress", ProgressionState{});
   if (j.find("levelindex") != j.end())
   {
      data._level_index = j.at("levelindex").get<int32_t>();
   }

   if (j.find("checkpoints") != j.end())
   {
      data._checkpoints = j.at("checkpoints").get<std::map<std::string, int32_t>>();
   }

   if (j.find("playerinfo") != j.end())
   {
      data._player_info = j.at("playerinfo").get<PlayerInfo>();
   }

   if (j.find("levelstate") != j.end())
   {
      data._level_state = j.at("levelstate");
   }
}

void SaveState::writePlayerStatsToFile(const std::string& filename) const
{
   if (DemoMode::getInstance().isActive())
   {
      return;
   }

   // open the file and read its current contents
   const auto data = SafeFile::read(filename);
   if (!data)
   {
      Log::Error() << "could not open file for reading: " + filename;
      return;
   }

   auto save_states_json = json::parse(*data, nullptr, false);
   if (save_states_json.is_discarded())
   {
      Log::Error() << "could not update the player stats, the save file is damaged: " + filename;
      return;
   }

   // update only the stats field in the current SaveState's playerinfo
   save_states_json[__slot]["playerinfo"]["stats"] = _player_info._stats;

   // write updated JSON back to file
   writeSaveFile(filename, save_states_json.dump(4));
}
