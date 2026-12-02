#pragma once

#include <filesystem>

/// \brief the directory every audio backup is kept below, `audio_backups` in the workbench's settings directory
[[nodiscard]] std::filesystem::path audioBackupsDirectory();

/// \brief a new directory for the files one level change replaces: `<audioBackupsDirectory()>/<yyyymmdd-hhmmss>`
///
/// the backups stay out of the game's `data` directory, so they are neither deployed, packed into
/// a release nor committed by accident. the directory is created when the first file is copied
[[nodiscard]] std::filesystem::path newAudioBackupDirectory();

/// \brief where the backup of a sound file goes: below its directory's name, e.g.
///        `music/menu.ogg`, so music and sounds with the same file name do not collide
[[nodiscard]] std::filesystem::path backupPathFor(const std::filesystem::path& backup_directory, const std::filesystem::path& file_path);
