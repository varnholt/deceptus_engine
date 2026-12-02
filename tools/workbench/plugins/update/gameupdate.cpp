#include "gameupdate.h"

#include <format>

#include "updatelist.h"
#include "webrequest.h"
#include "zipextraction.h"

namespace
{
// inside the game directory, so installing is a rename on the same disk rather than a copy
constexpr auto work_directory_name = ".update";
constexpr auto build_directory_name = "build";

constexpr auto bytes_per_megabyte = 1024.0 * 1024.0;

/// \brief the work directory, emptied when created and removed however the update ends
class WorkDirectory
{
public:
   explicit WorkDirectory(const std::filesystem::path& game_directory) : _path(game_directory / work_directory_name)
   {
      std::error_code error;
      std::filesystem::remove_all(_path, error);
      std::filesystem::create_directories(_path, error);
   }

   ~WorkDirectory()
   {
      std::error_code error;
      std::filesystem::remove_all(_path, error);
   }

   WorkDirectory(const WorkDirectory&) = delete;
   WorkDirectory& operator=(const WorkDirectory&) = delete;

   [[nodiscard]] const std::filesystem::path& path() const
   {
      return _path;
   }

private:
   std::filesystem::path _path;
};

float fraction(std::uint64_t done, std::uint64_t total)
{
   return (total > 0) ? static_cast<float>(static_cast<double>(done) / static_cast<double>(total)) : 0.0f;
}

std::expected<std::vector<std::filesystem::path>, std::string>
readEntries(const std::filesystem::path& game_directory, const std::filesystem::path& build_directory, UpdateObserver& observer)
{
   const auto installed_list = game_directory / update_list_file_name;
   const auto list_file = std::filesystem::exists(installed_list) ? installed_list : (build_directory / update_list_file_name);
   observer.log({std::format("Reading the update list {}", list_file.string())});
   return readUpdateList(list_file);
}

void logReplacement(const EntryReplacement& replacement, UpdateObserver& observer)
{
   for (const auto& entry : replacement._replaced_entries)
   {
      observer.log({std::format("Replaced {}", entry.generic_string())});
   }

   for (const auto& entry : replacement._added_entries)
   {
      observer.log({std::format("Added {}", entry.generic_string())});
   }

   for (const auto& entry : replacement._unchanged_entries)
   {
      observer.log({std::format("The build has no {}; the installed one stays", entry.generic_string()), UpdateLogLine::Level::Warning});
   }

   if (!replacement._backup_directory.empty())
   {
      observer.log({std::format("The replaced files are in {}", replacement._backup_directory.string())});
   }
}

std::expected<std::filesystem::path, std::string> downloadArtifact(
   const BuildRelease& release,
   const std::filesystem::path& work_directory,
   UpdateObserver& observer,
   std::stop_token stop_token
)
{
   const auto artifact = findZipArtifact(release._job_id, stop_token);
   if (!artifact.has_value())
   {
      return std::unexpected(artifact.error());
   }

   observer.beginStep("Downloading");
   observer.log(
      {std::format("Downloading {} ({:.1f} MB)", artifact->_file_name, static_cast<double>(artifact->_size) / bytes_per_megabyte)}
   );

   const auto zip_file = work_directory / artifact->_file_name;
   const auto downloaded = downloadFile(
      artifactAddress(release._job_id, artifact->_file_name),
      zip_file,
      [&observer, &artifact](std::uint64_t received_bytes, std::uint64_t total_bytes)
      { observer.setStepProgress(fraction(received_bytes, (total_bytes > 0) ? total_bytes : artifact->_size)); },
      stop_token
   );

   if (!downloaded.has_value())
   {
      return std::unexpected(downloaded.error());
   }

   return zip_file;
}
}  // namespace

std::expected<GameUpdate, std::string>
updateGameDirectory(const std::filesystem::path& game_directory, UpdateObserver& observer, std::stop_token stop_token)
{
   observer.beginStep("Finding the latest build");
   const auto release = findLatestRelease(stop_token);
   if (!release.has_value())
   {
      return std::unexpected(release.error());
   }
   observer.log(
      {std::format("Latest build {} from {}: {}", release->_version, formatBuildTime(release->_finished_time), release->_commit_message)}
   );

   const WorkDirectory work_directory(game_directory);
   const auto zip_file = downloadArtifact(*release, work_directory.path(), observer, stop_token);
   if (!zip_file.has_value())
   {
      return std::unexpected(zip_file.error());
   }

   observer.beginStep("Unpacking");
   const auto build_directory = work_directory.path() / build_directory_name;
   const auto extracted = extractZip(
      *zip_file,
      build_directory,
      [&observer](std::size_t extracted_count, std::size_t total_count)
      { observer.setStepProgress(fraction(extracted_count, total_count)); },
      stop_token
   );
   if (!extracted.has_value())
   {
      return std::unexpected(extracted.error());
   }

   const auto entries = readEntries(game_directory, build_directory, observer);
   if (!entries.has_value())
   {
      return std::unexpected(entries.error());
   }

   if (stop_token.stop_requested())
   {
      return std::unexpected("the update was cancelled");
   }

   observer.beginStep("Installing");
   const auto replacement = replaceEntries(build_directory, game_directory, *entries);
   if (!replacement.has_value())
   {
      return std::unexpected(replacement.error());
   }

   observer.setStepProgress(1.0f);
   logReplacement(*replacement, observer);
   return GameUpdate{*release, *replacement};
}
