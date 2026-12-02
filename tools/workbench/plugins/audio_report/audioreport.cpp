#include "audioreport.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <ranges>

#include "audiobackup.h"
#include "musicconversion.h"

namespace
{
constexpr auto ogg_extension = ".ogg";
constexpr auto name_separator = '_';

// the side of a sound recorded for each foot or hand, such as player_footstep_stone_l
constexpr std::string_view left_side_marker = "l";
constexpr std::string_view right_side_marker = "r";

struct SoundDirectory
{
   std::string_view _name;
   SoundKind _kind;
};

// relative to the data directory, where the game loads its music and its sound effects from
constexpr std::array sound_directories{
   SoundDirectory{"music", SoundKind::Music},
   SoundDirectory{"sounds", SoundKind::Effect},
};

bool isVariantOrSideMarker(std::string_view token)
{
   const auto is_number =
      !token.empty() && std::ranges::all_of(token, [](char character) { return std::isdigit(static_cast<unsigned char>(character)) != 0; });
   return is_number || (token == left_side_marker) || (token == right_side_marker);
}

std::vector<ReportEntry> listSoundFiles(const std::filesystem::path& data_directory)
{
   std::vector<ReportEntry> entries;
   for (const auto& directory : sound_directories)
   {
      std::error_code error;
      for (const auto& file : std::filesystem::directory_iterator(data_directory / directory._name, error))
      {
         if (!file.is_regular_file(error) || (file.path().extension() != ogg_extension))
         {
            continue;
         }

         entries.push_back({
            ._path = file.path(),
            ._name = std::format("{}/{}", directory._name, file.path().filename().string()),
            ._kind = directory._kind,
            ._group = (directory._kind == SoundKind::Effect) ? effectGroup(file.path().stem().string()) : std::string{},
         });
      }
   }

   std::ranges::sort(entries, {}, &ReportEntry::_name);
   return entries;
}

std::optional<double> integratedLoudness(const ReportEntry& entry)
{
   return entry._measurement.has_value() ? entry._measurement->_loudness._integrated_lufs : std::nullopt;
}

std::optional<double> median(std::vector<double> values)
{
   if (values.empty())
   {
      return std::nullopt;
   }

   std::ranges::sort(values);
   const auto middle = values.size() / 2;
   return ((values.size() % 2) == 1) ? values[middle] : ((values[middle - 1] + values[middle]) / 2.0);
}

/// \brief the median loudness of the other effects of the entry's group, which a single quiet
///        variant cannot pull down to itself
std::optional<double> loudnessOfOthersInGroup(const std::vector<ReportEntry>& entries, const ReportEntry& entry)
{
   std::vector<double> loudness_values;
   for (const auto& other : entries)
   {
      const auto other_loudness = integratedLoudness(other);
      if ((&other != &entry) && (other._kind == SoundKind::Effect) && (other._group == entry._group) && other_loudness.has_value())
      {
         loudness_values.push_back(*other_loudness);
      }
   }

   return median(std::move(loudness_values));
}

ReportFlags flagMusic(const ReportEntry& entry, double music_target_lufs)
{
   const auto loudness = integratedLoudness(entry);
   if (!loudness.has_value() || (std::abs(*loudness - music_target_lufs) <= music_target_tolerance_lu))
   {
      return {};
   }

   return {._lu_off_target = *loudness - music_target_lufs};
}

ReportFlags flagEffect(const std::vector<ReportEntry>& entries, const ReportEntry& entry)
{
   if (!entry._measurement.has_value())
   {
      return {};
   }

   const auto& peak = entry._measurement->_loudness._sample_peak_dbfs;
   ReportFlags flags{._is_peaking_at_full_scale = peak.has_value() && (*peak >= full_scale_peak_dbfs)};

   const auto loudness = integratedLoudness(entry);
   const auto group_loudness = loudnessOfOthersInGroup(entries, entry);
   if (loudness.has_value() && group_loudness.has_value() && ((*group_loudness - *loudness) > quiet_in_group_threshold_db))
   {
      flags._decibels_below_group = *group_loudness - *loudness;
   }

   return flags;
}
}  // namespace

std::string effectGroup(std::string_view file_stem)
{
   auto group = file_stem;
   while (true)
   {
      const auto separator_position = group.rfind(name_separator);
      if ((separator_position == std::string_view::npos) || !isVariantOrSideMarker(group.substr(separator_position + 1)))
      {
         break;
      }

      group = group.substr(0, separator_position);
   }

   return std::string{group.empty() ? file_stem : group};
}

std::vector<ReportEntry> scanSounds(const std::filesystem::path& data_directory, double music_target_lufs, ProgressReport& report)
{
   auto entries = listSoundFiles(data_directory);
   report.beginStep(std::format("Measuring {} files", entries.size()));

   for (auto entry_index = std::size_t{0}; entry_index < entries.size(); entry_index++)
   {
      if (report.isStopRequested())
      {
         entries.resize(entry_index);
         break;
      }

      auto& entry = entries[entry_index];
      entry._measurement = measureAudioFile(entry._path, report.stopToken());
      if (!entry._measurement.has_value())
      {
         report.addLine(std::format("{}: {}", entry._name, entry._measurement.error()), LogLine::Level::Error);
      }

      report.setFraction(static_cast<float>(entry_index + 1) / static_cast<float>(entries.size()));
   }

   flagEntries(entries, music_target_lufs);
   return entries;
}

void flagEntries(std::vector<ReportEntry>& entries, double music_target_lufs)
{
   for (auto& entry : entries)
   {
      entry._flags = (entry._kind == SoundKind::Music) ? flagMusic(entry, music_target_lufs) : flagEffect(entries, entry);
   }
}

std::string describeFlags(const ReportFlags& flags)
{
   std::vector<std::string> descriptions;
   if (flags._lu_off_target.has_value())
   {
      descriptions.push_back(
         std::format("{:.1f} LU {} the target", std::abs(*flags._lu_off_target), (*flags._lu_off_target > 0.0) ? "above" : "below")
      );
   }

   if (flags._is_peaking_at_full_scale)
   {
      descriptions.emplace_back("peaks at full scale");
   }

   if (flags._decibels_below_group.has_value())
   {
      descriptions.push_back(std::format("{:.1f} dB below its group", *flags._decibels_below_group));
   }

   return descriptions | std::views::join_with(std::string_view{"; "}) | std::ranges::to<std::string>();
}

bool hasFlags(const ReportFlags& flags)
{
   return flags._lu_off_target.has_value() || flags._is_peaking_at_full_scale || flags._decibels_below_group.has_value();
}

std::expected<AudioFileMeasurement, std::string> changeGain(const GainChange& change, ProgressReport& report)
{
   // encoding again without a gain would only cost quality
   const auto before = measureAudioFile(change._path, report.stopToken());
   if (!before.has_value())
   {
      return before;
   }

   if (limitGainToPeakCeiling(change._decibels, before->_loudness)._decibels == 0.0)
   {
      return std::unexpected(
         std::format(
            "{} peaks at {}; a gain would lift it above {:.0f} dBFS, so it was left as it is.",
            change._path.filename().string(),
            describeSamplePeak(before->_loudness),
            peak_ceiling_dbfs
         )
      );
   }

   const auto converted = convertToOggVorbis(
      {._input_path = change._path,
       ._output_path = change._path,
       ._quality = change._quality,
       ._gain = FixedGain{._decibels = change._decibels},
       ._backup_path = backupPathFor(change._backup_directory, change._path)},
      report.stopToken(),
      [&report](float fraction) { report.setFraction(fraction); }
   );
   if (!converted.has_value())
   {
      return std::unexpected(converted.error()._message);
   }

   const auto after = measureAudioFile(change._path, report.stopToken());
   if (!after.has_value())
   {
      return after;
   }

   report.addLine(
      std::format(
         "{}: {} -> {}, {}, peak {}",
         change._path.filename().string(),
         describeLoudness(converted->_input_loudness),
         describeLoudness(after->_loudness),
         describeGain(converted->_applied_gain),
         describeSamplePeak(after->_loudness)
      ),
      converted->_applied_gain._is_limited_by_peak ? LogLine::Level::Warning : LogLine::Level::Information
   );
   report.addLine(std::format("the replaced file is in {}", change._backup_directory.string()));
   return after;
}
