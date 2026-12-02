#include "audiobackup.h"

#include <chrono>
#include <format>

#include "settingsdirectory.h"

namespace
{
constexpr auto audio_backups_directory = "audio_backups";
}  // namespace

std::filesystem::path audioBackupsDirectory()
{
   return settingsDirectory() / audio_backups_directory;
}

std::filesystem::path newAudioBackupDirectory()
{
   const std::chrono::zoned_time local_now{
      std::chrono::current_zone(), std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now())
   };
   return audioBackupsDirectory() / std::format("{:%Y%m%d-%H%M%S}", local_now);
}

std::filesystem::path backupPathFor(const std::filesystem::path& backup_directory, const std::filesystem::path& file_path)
{
   return backup_directory / file_path.parent_path().filename() / file_path.filename();
}
