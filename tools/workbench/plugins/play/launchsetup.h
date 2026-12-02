#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

//! the environment variable the game reads the path of its launch configuration from
constexpr auto launch_configuration_variable = "GAME_LAUNCH_CONFIGURATION";

/// \brief what the game is asked to do in one run, written as its launch configuration
///
/// the layout is the one doc/launch_configuration.md describes: a "start" object, and a
/// "GameConfiguration" object laid over the player's settings for this run only
struct LaunchSetup
{
   std::optional<std::string> _level_name;    //!< levels.json entry to start in, the main menu when empty
   std::optional<int32_t> _checkpoint_index;  //!< checkpoint to spawn at, the level's start when empty
   std::optional<bool> _fullscreen;           //!< overrides the player's fullscreen setting when set
   std::optional<int32_t> _windowed_width;    //!< overrides the player's window width when set
   std::optional<int32_t> _windowed_height;   //!< overrides the player's window height when set
   std::optional<bool> _splash_screen;        //!< overrides whether the game shows its splash screen when set
};

/// \brief the level names listed in `config/levels.json`, e.g. `data/level-catacombs/level.json`
[[nodiscard]] std::vector<std::string> readLevelNames(const std::filesystem::path& data_directory);

/// \brief the json text of the launch configuration
[[nodiscard]] std::string serializeLaunchSetup(const LaunchSetup& launch_setup);

/// \brief writes the launch configuration to a file in the temporary directory
/// \return the file written, or why it could not be written
[[nodiscard]] std::expected<std::filesystem::path, std::string> writeLaunchConfigurationFile(const LaunchSetup& launch_setup);

/// \brief the game executable in the game directory, which holds the data directory
[[nodiscard]] std::optional<std::filesystem::path> findGameExecutable(const std::filesystem::path& data_directory);
