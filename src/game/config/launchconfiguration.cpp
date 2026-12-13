#include "launchconfiguration.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

#include "framework/tools/log.h"
#include "game/config/gameconfiguration.h"
#include "json/json.hpp"

using json = nlohmann::json;

namespace
{
constexpr auto start_section = "start";
constexpr auto levels_section = "levels";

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
