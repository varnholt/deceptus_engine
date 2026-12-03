#pragma once

#include <filesystem>
#include <string>

/// \brief the paths the play page keeps between sessions
struct PlaySettings
{
   std::filesystem::path _repository_directory;  //!< the engine repository the platforms are built from
   std::filesystem::path _emulator_executable;   //!< ryujinx, which runs the switch build
   std::filesystem::path _deploy_directory;      //!< the folder the native game is copied to and run from
   std::filesystem::path _tiled_executable;      //!< the map editor, empty for the one installed in its usual place
   std::string _steam_deck_host;                 //!< the steam deck's network name or address
   std::string _steam_deck_user = "deck";        //!< the user the tool logs in to the steam deck as
   std::string _steam_deck_password;             //!< empty to log in with an ssh key; kept as typed in the settings file
};

/// \brief the stored settings; a path that was never stored is empty
[[nodiscard]] PlaySettings loadPlaySettings();

/// \brief stores the settings; a failure only means the next session starts without them
void savePlaySettings(const PlaySettings& settings);
