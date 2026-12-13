#include "launchconfiguration.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

#include "framework/tools/log.h"
#include "game/config/gameconfiguration.h"
#include "game/player/weaponsystem.h"
#include "game/state/savestate.h"
#include "game/weapons/weapon.h"
#include "game/weapons/weaponfactory.h"
#include "json/json.hpp"

#include <algorithm>
#include <unordered_map>

using json = nlohmann::json;

namespace
{
constexpr auto start_section = "start";
constexpr auto levels_section = "levels";
constexpr auto weapons_section = "weapons";

// a level may be given by its index in levels.json as well as by name, so both json types are accepted
std::optional<std::string> readLevelIdentifier(const json& start)
{
   const auto level_it = start.find("level");
   if (level_it == start.end())
   {
      return std::nullopt;
   }

   if (level_it->is_string())
   {
      return level_it->get<std::string>();
   }

   if (level_it->is_number_unsigned())
   {
      return std::to_string(level_it->get<uint32_t>());
   }

   Log::Error() << "launch configuration: 'level' must be a level name or an index into levels.json";
   return std::nullopt;
}

std::optional<int32_t> readCheckpointIndex(const json& start)
{
   const auto checkpoint_it = start.find("checkpoint");
   if (checkpoint_it == start.end())
   {
      return std::nullopt;
   }

   if (!checkpoint_it->is_number_integer())
   {
      Log::Error() << "launch configuration: 'checkpoint' must be a checkpoint index";
      return std::nullopt;
   }

   return checkpoint_it->get<int32_t>();
}
}  // namespace

std::optional<LaunchConfiguration> LaunchConfiguration::readFromEnvironment()
{
   const auto* filename = std::getenv(environment_variable_name);
   if ((filename == nullptr) || (*filename == '\0'))
   {
      return std::nullopt;
   }

   std::ifstream file(filename, std::ios::binary);
   if (!file)
   {
      Log::Error() << "launch configuration: cannot read " << filename;
      return std::nullopt;
   }

   std::stringstream contents;
   contents << file.rdbuf();

   Log::Info() << "launch configuration: " << filename;
   return parse(contents.str());
}

std::optional<LaunchConfiguration> LaunchConfiguration::parse(const std::string& contents)
{
   const auto root = json::parse(contents, nullptr, false);
   if (root.is_discarded() || !root.is_object())
   {
      Log::Error() << "launch configuration: not a json object";
      return std::nullopt;
   }

   LaunchConfiguration launch_configuration;
   launch_configuration._contents = contents;

   const auto levels_it = root.find(levels_section);
   if ((levels_it != root.end()) && levels_it->is_string())
   {
      launch_configuration._levels_file = levels_it->get<std::string>();
   }

   const auto weapons_it = root.find(weapons_section);
   if ((weapons_it != root.end()) && weapons_it->is_array())
   {
      for (const auto& weapon : *weapons_it)
      {
         if (weapon.is_string())
         {
            launch_configuration._weapons.push_back(weapon.get<std::string>());
         }
      }
   }

   const auto start_it = root.find(start_section);
   if ((start_it != root.end()) && start_it->is_object())
   {
      const auto level_identifier = readLevelIdentifier(*start_it);
      if (level_identifier.has_value())
      {
         launch_configuration._level_start = LevelStart{level_identifier.value(), readCheckpointIndex(*start_it)};
      }
   }

   return launch_configuration;
}

void LaunchConfiguration::applyGameConfigurationOverrides() const
{
   GameConfiguration::getInstance().applySessionOverrides(_contents);
}

void LaunchConfiguration::applyStartingWeapons() const
{
   static const std::unordered_map<std::string, WeaponType> weapon_types = {
      {"bow", WeaponType::Bow}, {"gun", WeaponType::Gun}, {"sword", WeaponType::Sword}, {"harpoon", WeaponType::Harpoon}
   };

   auto& player_info = SaveState::getPlayerInfo();
   auto& weapon_system = player_info._weapons;
   auto& inventory = player_info._inventory;

   // the launch configuration owns what the player carries. the engine's own starting
   // sword must not stay in the first slot when a level set names a weapon of its own,
   // and starting the game again may not add the same weapon twice
   weapon_system._weapons.clear();
   weapon_system._selected.reset();
   inventory.clear();

   auto slot = int32_t{0};

   for (const auto& weapon_name : _weapons)
   {
      const auto weapon_type = weapon_types.find(weapon_name);
      if (weapon_type == weapon_types.end())
      {
         Log::Error() << "launch configuration: unknown weapon '" << weapon_name << "'";
         continue;
      }

      auto weapon = WeaponFactory::create(weapon_type->second);
      weapon_system._weapons.push_back(weapon);
      weapon_system._selected = weapon;

      // the slot buttons attack with whatever fills an inventory slot, so the weapon has to
      // sit in a slot as well. the first named weapon goes to the first slot, which the
      // first slot button uses
      inventory.add(weapon_name);
      if (slot < static_cast<int32_t>(inventory._slots.size()))
      {
         inventory.selectItem(slot, weapon_name);
      }
      slot++;

      Log::Info() << "launch configuration: player starts with '" << weapon_name << "'";
   }
}
