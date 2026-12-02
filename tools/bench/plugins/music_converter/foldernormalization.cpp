#include "foldernormalization.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <vector>

#include "audiobackup.h"
#include "audiofilemeasurement.h"

namespace
{
constexpr auto ogg_extension = ".ogg";

enum class FileOutcome
{
   Unchanged,
   Normalized,
   Failed,
};

std::vector<std::filesystem::path> oggFilesIn(const std::filesystem::path& folder)
{
   std::vector<std::filesystem::path> files;
   std::error_code error;
   for (const auto& entry : std::filesystem::directory_iterator(folder, error))
   {
      if (entry.is_regular_file(error) && (entry.path().extension() == ogg_extension))
      {
         files.push_back(entry.path());
      }
   }

   std::ranges::sort(files);
   return files;
}

FileOutcome normalizeFile(const std::filesystem::path& file_path, const FolderNormalizationRequest& request, ProgressReport& report)
{
   const auto name = file_path.filename().string();
   const auto before = measureAudioFile(file_path, report.stopToken());
   if (!before.has_value())
   {
      report.addLine(std::format("{}: {}", name, before.error()), LogLine::Level::Error);
      return FileOutcome::Failed;
   }

   const auto gain = normalizationGain(before->_loudness, request._target_lufs);
   if (!gain.has_value())
   {
      report.addLine(std::format("{}: {}, left as it is", name, describeLoudness(before->_loudness)));
      return FileOutcome::Unchanged;
   }

   const auto lu_off_target = *before->_loudness._integrated_lufs - request._target_lufs;
   if (std::abs(lu_off_target) <= normalization_tolerance_lu)
   {
      report.addLine(
         std::format("{}: {}, within {:.1f} LU of the target", name, describeLoudness(before->_loudness), normalization_tolerance_lu)
      );
      return FileOutcome::Unchanged;
   }

   if (std::abs(gain->_decibels) <= normalization_tolerance_lu)
   {
      report.addLine(std::format("{}: {}, as loud as the peak ceiling allows", name, describeLoudness(before->_loudness)));
      return FileOutcome::Unchanged;
   }

   const auto converted = convertToOggVorbis(
      {._input_path = file_path,
       ._output_path = file_path,
       ._quality = request._quality,
       ._gain = LoudnessTarget{._lufs = request._target_lufs},
       ._backup_path = backupPathFor(request._backup_directory, file_path)},
      report.stopToken(),
      [](float /*fraction*/) {}
   );
   if (!converted.has_value())
   {
      report.addLine(std::format("{}: {}", name, converted.error()._message), LogLine::Level::Error);
      return FileOutcome::Failed;
   }

   // measured from the written file, so the line reports what the game will play
   const auto after = measureAudioFile(file_path, report.stopToken());
   const auto after_description = after.has_value() ? describeLoudness(after->_loudness) : after.error();
   const auto peak_description = after.has_value() ? describeSamplePeak(after->_loudness) : std::string{"unknown"};
   report.addLine(
      std::format(
         "{}: {} -> {}, {}, peak {}",
         name,
         describeLoudness(before->_loudness),
         after_description,
         describeGain(converted->_applied_gain),
         peak_description
      ),
      converted->_applied_gain._is_limited_by_peak ? LogLine::Level::Warning : LogLine::Level::Information
   );
   return FileOutcome::Normalized;
}
}  // namespace

TaskSummary normalizeFolder(const FolderNormalizationRequest& request, ProgressReport& report)
{
   const auto files = oggFilesIn(request._folder);
   if (files.empty())
   {
      return std::unexpected(std::format("{} holds no ogg files.", request._folder.string()));
   }

   report.beginStep(std::format("Normalizing to {:.1f} LUFS", request._target_lufs));

   auto normalized_count = 0;
   auto failed_count = 0;
   for (auto file_index = std::size_t{0}; file_index < files.size(); file_index++)
   {
      if (report.isStopRequested())
      {
         return std::unexpected(std::format("Cancelled after {} normalized files.", normalized_count));
      }

      const auto outcome = normalizeFile(files[file_index], request, report);
      normalized_count += (outcome == FileOutcome::Normalized) ? 1 : 0;
      failed_count += (outcome == FileOutcome::Failed) ? 1 : 0;
      report.setFraction(static_cast<float>(file_index + 1) / static_cast<float>(files.size()));
   }

   if (failed_count > 0)
   {
      return std::unexpected(std::format("{} of {} files failed; {} were normalized.", failed_count, files.size(), normalized_count));
   }

   if (normalized_count == 0)
   {
      return std::format("All {} files were left as they are.", files.size());
   }

   return std::format(
      "Normalized {} of {} files to {:.1f} LUFS; the replaced files are in {}",
      normalized_count,
      files.size(),
      request._target_lufs,
      request._backup_directory.string()
   );
}
