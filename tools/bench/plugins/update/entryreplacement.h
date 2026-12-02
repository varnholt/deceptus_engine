#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

/// \brief what replaceEntries() changed in the game directory
struct EntryReplacement
{
   std::filesystem::path _backup_directory;                //!< where the replaced entries went; empty when nothing was replaced
   std::vector<std::filesystem::path> _replaced_entries;   //!< installed before, now from the build
   std::vector<std::filesystem::path> _added_entries;      //!< new in the game directory
   std::vector<std::filesystem::path> _unchanged_entries;  //!< not in the build, so the installed version stays
   bool _has_replaced_running_executable = false;          //!< the running workbench is now the previous version
};

/// \brief swaps the listed entries of the game directory for those of an unpacked build
///
/// each installed entry moves into a new `backups/backup-<yyyymmdd>` directory, then the build's
/// entry moves into its place. both are renames on one disk, so the build directory has to be
/// inside the game directory; renames also work on running programs, which is how the game and the
/// workbench itself are replaced while they run. when a rename fails, for example because the game
/// holds a file open, every rename done so far is undone and the game directory is as before.
/// \param build_directory the unpacked build, laid out like the game directory
/// \param game_directory the installation to update
/// \param entries files and directories relative to both, see readUpdateList()
[[nodiscard]] std::expected<EntryReplacement, std::string> replaceEntries(
   const std::filesystem::path& build_directory,
   const std::filesystem::path& game_directory,
   const std::vector<std::filesystem::path>& entries
);
