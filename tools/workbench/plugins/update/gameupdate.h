#pragma once

#include <expected>
#include <filesystem>
#include <stop_token>
#include <string>
#include <string_view>

#include "buildserver.h"
#include "entryreplacement.h"

/// \brief one line of what an update did
struct UpdateLogLine
{
   enum class Level
   {
      Information,
      Warning,
      Error,
   };

   std::string _text;
   Level _level = Level::Information;
};

/// \brief told what an update does while it runs, on the thread running it
class UpdateObserver
{
public:
   virtual ~UpdateObserver() = default;

   //! a new step started, such as "Downloading"; its progress starts at zero
   virtual void beginStep(std::string_view step) = 0;

   //! how far the current step is, from 0 to 1
   virtual void setStepProgress(float fraction) = 0;

   virtual void log(UpdateLogLine line) = 0;
};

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
/// \return what was installed, otherwise why the update stopped, with the game directory unchanged
[[nodiscard]] std::expected<GameUpdate, std::string>
updateGameDirectory(const std::filesystem::path& game_directory, UpdateObserver& observer, std::stop_token stop_token);
