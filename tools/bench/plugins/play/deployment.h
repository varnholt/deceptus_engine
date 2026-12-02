#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

/// \brief a data file the game changed in the deploy folder, e.g. tuning it saved to `data/config/camera.json`
struct NewerDeployedFile
{
   std::filesystem::path _deployed_file;    //!< the game's copy in the deploy folder
   std::filesystem::path _repository_file;  //!< the repository's copy it would have been replaced with
};

/// \brief what a copy into a game folder did
struct CopyReport
{
   int _copied_count = 0;                       //!< files that were new or had changed
   int _unchanged_count = 0;                    //!< files left alone because the copy was already current
   std::vector<NewerDeployedFile> _kept_files;  //!< newer data files of the game's that a deploy left alone
   std::vector<std::string> _messages;          //!< one line per problem, and a summary line at the end
   bool _is_complete = true;                    //!< false when a file could not be copied
};

/// \brief what a deploy does with a data file the deploy folder has newer, and different, than the repository
enum class NewerFilePolicy
{
   Keep,       //!< the game saved it there, e.g. tuning, and replacing it would lose that work
   Overwrite,  //!< the repository's copy wins, as with any other changed file
};

/// \brief copies the game into the folder it is run from: the repository's `data`, the game
///        executable with the libraries and symbols next to it, and the tool the engine's build put
///        next to the game
/// \details only files that are missing or differ in size or time are copied, so a deploy after a
///          small data change is quick. the game saves tuning such as `data/config/camera.json`
///          relative to its working directory, i.e. into the deploy folder; with NewerFilePolicy::Keep
///          a data file there that is newer than the repository's and differs from it is kept and
///          reported instead of being overwritten
/// \param game_executable the built game, e.g. `build_windows/Release/deceptus.exe`
[[nodiscard]] CopyReport deployGame(
   const std::filesystem::path& repository_directory,
   const std::filesystem::path& game_executable,
   const std::filesystem::path& deploy_directory,
   NewerFilePolicy newer_file_policy
);

/// \brief the files of `data/config` in the deploy folder that are newer than the repository's and differ
///        from them, i.e. what the game saved there since the last deploy
[[nodiscard]] std::vector<NewerDeployedFile>
findNewerDeployedConfiguration(const std::filesystem::path& repository_directory, const std::filesystem::path& deploy_directory);

/// \brief copies the game's newer files from the deploy folder back into the repository, keeping their time,
///        so the next deploy finds both copies current
[[nodiscard]] CopyReport copyBackToRepository(std::span<const NewerDeployedFile> files);

/// \brief copies files into one folder, e.g. a shipping build's executable and data archive into the release folder
[[nodiscard]] CopyReport collectFiles(std::span<const std::filesystem::path> files, const std::filesystem::path& target_directory);
