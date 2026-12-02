#pragma once

#include <expected>
#include <filesystem>
#include <string>

#include "backgroundtask.h"
#include "buildserver.h"
#include "entryreplacement.h"

/// \brief what a successful update installed
struct GameUpdate
{
   BuildRelease _release;
   EntryReplacement _replacement;
};

/// \brief replaces the game files in a game directory with those of the latest build
///
/// finds the newest successful build, downloads its zip into a work directory inside the game
/// directory, unpacks it there and swaps in the entries of the update list, the game directory's
/// own `update_list.json`, or the build's when the game directory has none. replaced entries go
/// to a backup directory (see replaceEntries()). the work directory is removed afterwards.
/// a stop request cancels the download or unpacking; installing, once started, runs to its end.
/// \param report receives the steps, their progress and what was replaced, and carries the stop request
/// \return what was installed, otherwise why the update stopped, with the game directory unchanged
[[nodiscard]] std::expected<GameUpdate, std::string>
updateGameDirectory(const std::filesystem::path& game_directory, ProgressReport& report);
