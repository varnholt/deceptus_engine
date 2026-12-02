#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

/// \brief what a copy into a game folder did
struct CopyReport
{
   int _copied_count = 0;               //!< files that were new or had changed
   int _unchanged_count = 0;            //!< files left alone because the copy was already current
   std::vector<std::string> _messages;  //!< one line per problem, and a summary line at the end
   bool _is_complete = true;            //!< false when a file could not be copied
};

/// \brief copies the game into the folder it is run from: the repository's `data`, the game
///        executable with the libraries and symbols next to it, and the workbench
/// \details only files that are missing or differ in size or time are copied, so a deploy after a
///          small data change is quick
/// \param game_executable the built game, e.g. `build_windows/Release/deceptus.exe`
[[nodiscard]] CopyReport deployGame(
   const std::filesystem::path& repository_directory,
   const std::filesystem::path& game_executable,
   const std::filesystem::path& deploy_directory
);

/// \brief copies files into one folder, e.g. a shipping build's executable and data archive into the release folder
[[nodiscard]] CopyReport collectFiles(std::span<const std::filesystem::path> files, const std::filesystem::path& target_directory);
