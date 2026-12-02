#include "launchsetup.h"

#include <fstream>

#include "json/json.hpp"

#include "executablefile.h"
#include "nativebuild.h"

namespace
{
constexpr auto launch_configuration_file_name = "workbench_launch_configuration.json";
constexpr auto json_indentation = 3;
}  // namespace

std::string serializeLaunchSetup(const LaunchSetup& launch_setup)
{
   auto launch_configuration = nlohmann::json::object();

   if (launch_setup._level_name.has_value())
   {
      // the whole levels.json entry is given rather than a short name: the game matches the name as a
      // part of the entries, and the whole entry can only match itself
      auto& start = launch_configuration["start"];
      start["level"] = *launch_setup._level_name;
      if (launch_setup._checkpoint_index.has_value())
      {
         start["checkpoint"] = *launch_setup._checkpoint_index;
      }
   }

   auto game_configuration = nlohmann::json::object();
   if (launch_setup._fullscreen.has_value())
   {
      game_configuration["fullscreen"] = *launch_setup._fullscreen;
   }

   if (launch_setup._windowed_width.has_value())
   {
      game_configuration["windowed_width"] = *launch_setup._windowed_width;
   }

   if (launch_setup._windowed_height.has_value())
   {
      game_configuration["windowed_height"] = *launch_setup._windowed_height;
   }

   if (launch_setup._splash_screen.has_value())
   {
      game_configuration["splash_screen"] = *launch_setup._splash_screen;
   }

   if (!game_configuration.empty())
   {
      launch_configuration["GameConfiguration"] = game_configuration;
   }

   return launch_configuration.dump(json_indentation);
}

std::expected<std::filesystem::path, std::string> writeLaunchConfigurationFile(const LaunchSetup& launch_setup)
{
   std::error_code error;
   const auto temporary_directory = std::filesystem::temp_directory_path(error);
   if (error)
   {
      return std::unexpected("No temporary directory: " + error.message());
   }

   const auto path = temporary_directory / launch_configuration_file_name;
   std::ofstream file(path, std::ios::binary | std::ios::trunc);
   file << serializeLaunchSetup(launch_setup);
   if (!file)
   {
      return std::unexpected("Could not write " + path.string());
   }

   return path;
}

std::optional<std::filesystem::path> findGameExecutable(const std::filesystem::path& data_directory)
{
   const auto executable = data_directory.parent_path() / executableFileName(game_target_name);
   if (!std::filesystem::is_regular_file(executable))
   {
      return std::nullopt;
   }

   return executable;
}
