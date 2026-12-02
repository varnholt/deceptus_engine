#include "audiobackup.h"

#include <array>
#include <chrono>
#include <ctime>
#include <string>

#include "settingsdirectory.h"

namespace
{
constexpr auto audio_backups_directory = "audio_backups";

// room for "YYYYMMDD-HHMMSS" and the terminating zero
constexpr auto timestamp_buffer_size = 16;

/// \brief the local time as YYYYMMDD-HHMMSS
/// \details through the c library rather than std::chrono::zoned_time, which the libc++ of
///          apple's toolchain does not offer
std::string localTimestamp()
{
   const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
   std::tm local_time{};
#ifdef _WIN32
   localtime_s(&local_time, &now);
#else
   localtime_r(&now, &local_time);
#endif
   std::array<char, timestamp_buffer_size> timestamp{};
   const auto length = std::strftime(timestamp.data(), timestamp.size(), "%Y%m%d-%H%M%S", &local_time);
   return std::string(timestamp.data(), length);
}
}  // namespace

std::filesystem::path audioBackupsDirectory()
{
   return settingsDirectory() / audio_backups_directory;
}

std::filesystem::path newAudioBackupDirectory()
{
   return audioBackupsDirectory() / localTimestamp();
}

std::filesystem::path backupPathFor(const std::filesystem::path& backup_directory, const std::filesystem::path& file_path)
{
   return backup_directory / file_path.parent_path().filename() / file_path.filename();
}
