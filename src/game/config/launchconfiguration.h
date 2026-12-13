#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/// \brief options a tool hands to one run of the game, read from a json file.
/// \details the file is named by the environment variable in environment_variable_name, which a tool
///          sets for the game process it starts. without that variable the game runs exactly as
///          before. the game only reads the file; it never writes or deletes it. keys it does not
///          know are ignored, so the file is the place for options added later. layout:
///          { "levels": "data/keen4/levels.json",
///            "start": { "level": "level-catacombs", "checkpoint": 3 },
///            "weapons": ["gun"],
///            "GameConfiguration": { "fullscreen": false, "windowed_width": 1600 } }
struct LaunchConfiguration
{
   //!< environment variable holding the path of the launch configuration file
   static constexpr auto environment_variable_name = "GAME_LAUNCH_CONFIGURATION";

   /// \brief a level to start in instead of showing the main menu.
   struct LevelStart
   {
      std::string _level_identifier;             //!< index into levels.json or part of a level description filename
      std::optional<int32_t> _checkpoint_index;  //!< checkpoint to spawn at, the level's own start when empty
   };

   std::optional<LevelStart> _level_start;  //!< level to start in, the main menu when empty
   std::optional<std::string> _levels_file;  //!< level list to use, the engine's own list when empty
   std::vector<std::string> _weapons;        //!< weapons the player owns from the first frame, the save file's when empty
   std::string _contents;                   //!< the file's json text, the GameConfiguration overrides are read from it

   /// \brief reads the launch configuration file named by the environment variable.
   /// \return the launch configuration, or nothing when the variable is not set or the file cannot be used.
   static std::optional<LaunchConfiguration> readFromEnvironment();

   /// \brief parses the json text of a launch configuration file.
   /// \param contents json text of the file.
   /// \return the launch configuration, or nothing when the text is not a json object.
   static std::optional<LaunchConfiguration> parse(const std::string& contents);

   /// \brief lays the file's GameConfiguration settings over the player's for this run only.
   void applyGameConfigurationOverrides() const;

   /// \brief gives the player the weapons named by the 'weapons' key and selects the last one.
   void applyStartingWeapons() const;
};
