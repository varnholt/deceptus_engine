#pragma once

#include <filesystem>
#include <optional>

/// \brief which build of the game wrote the settings: development builds keep their own folder,
///        so testing never touches a player's settings or saves
enum class GameBuild
{
   Development,  //!< built with DEVELOPMENT_MODE, the default for desktop builds
   Release,
};

/// \brief the folder the game keeps its data in on windows, as GamePaths::getGameDataDir in
///        src/framework/tools/gamepaths.cpp resolves it
/// \param application_data the value of %APPDATA%, or nothing when it is not set
/// \param user_profile the value of %USERPROFILE%, used only without %APPDATA%
/// \details taking the environment as parameters lets tests point it at a scratch folder
[[nodiscard]] std::optional<std::filesystem::path> gameDataDirectory(
   GameBuild build,
   const std::optional<std::filesystem::path>& application_data,
   const std::optional<std::filesystem::path>& user_profile
);

/// \brief the folder game.json, controls.json and savestate.json are read from and written to,
///        `<game data dir>/settings`, for this process's environment; outside windows the game
///        data dir is `~/.local/share/<folder>`
/// \return nothing when neither %APPDATA% nor %USERPROFILE% is set, or $HOME outside windows
[[nodiscard]] std::optional<std::filesystem::path> gameSettingsDirectory(GameBuild build);
