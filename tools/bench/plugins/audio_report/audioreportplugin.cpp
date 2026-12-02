#include "audioreportplugin.h"

#include <algorithm>
#include <format>
#include <iostream>
#include <limits>

#include "imgui.h"

#include "audiobackup.h"
#include "commandline.h"
#include "directorysearch.h"
#include "icons.h"
#include "musicconversion.h"
#include "toolname.h"

namespace
{
enum Column
{
   column_file,
   column_duration,
   column_loudness,
   column_peak,
   column_flags,
   column_count,
};

enum ExitCode
{
   exit_code_no_data_directory = 2,
};

constexpr auto file_column_width = 300.0f;
constexpr auto number_column_width = 90.0f;
constexpr auto progress_bar_width = -1.0f;

// gains beyond this are typing mistakes rather than level corrections
constexpr auto largest_gain_decibels = 40.0;
constexpr auto gain_step_decibels = 0.5;
constexpr auto gain_fast_step_decibels = 3.0;
constexpr auto target_step_lu = 0.5;
constexpr auto target_fast_step_lu = 1.0;

// the table leaves room below it for the selected file's gain controls
constexpr auto gain_section_line_count = 5.0f;

// the console table's column widths
constexpr auto console_file_width = 64;
constexpr auto console_number_width = 12;

std::string describeDuration(const ReportEntry& entry)
{
   return entry._measurement.has_value() ? std::format("{:.2f} s", entry._measurement->_duration_seconds) : std::string{};
}

std::string describeEntryLoudness(const ReportEntry& entry)
{
   return entry._measurement.has_value() ? describeLoudness(entry._measurement->_loudness) : std::string{"unreadable"};
}

std::string describeEntryPeak(const ReportEntry& entry)
{
   return entry._measurement.has_value() ? describeSamplePeak(entry._measurement->_loudness) : std::string{};
}

/// \brief the value a numeric column sorts by; files without one sort below every measured file
double sortValue(const ReportEntry& entry, int column)
{
   constexpr auto unmeasured = std::numeric_limits<double>::lowest();
   if (!entry._measurement.has_value())
   {
      return unmeasured;
   }

   const auto& measurement = *entry._measurement;
   switch (column)
   {
      case column_duration:
         return measurement._duration_seconds;
      case column_loudness:
         return measurement._loudness._integrated_lufs.value_or(unmeasured);
      case column_peak:
         return measurement._loudness._sample_peak_dbfs.value_or(unmeasured);
      default:
         return unmeasured;
   }
}

/// \brief whether the first entry comes before the second in an ascending sort by the column
bool isOrderedBefore(const ReportEntry& first, const ReportEntry& second, int column)
{
   switch (column)
   {
      case column_file:
         return first._name < second._name;
      case column_flags:
         return describeFlags(first._flags) < describeFlags(second._flags);
      default:
         return sortValue(first, column) < sortValue(second, column);
   }
}

void printReport(const std::vector<ReportEntry>& entries)
{
   std::cout << std::format(
      "{:<{}} {:>{}} {:>{}} {:>{}}  {}\n",
      "file",
      console_file_width,
      "duration",
      console_number_width,
      "loudness",
      console_number_width,
      "peak",
      console_number_width,
      "flags"
   );

   for (const auto& entry : entries)
   {
      std::cout << std::format(
         "{:<{}} {:>{}} {:>{}} {:>{}}  {}\n",
         entry._name,
         console_file_width,
         describeDuration(entry),
         console_number_width,
         describeEntryLoudness(entry),
         console_number_width,
         describeEntryPeak(entry),
         console_number_width,
         describeFlags(entry._flags)
      );
   }

   const auto flagged_count = std::ranges::count_if(entries, [](const auto& entry) { return hasFlags(entry._flags); });
   std::cout << std::format("\n{} files, {} flagged\n", entries.size(), flagged_count);
}
}  // namespace

AudioReportPlugin::AudioReportPlugin(OutputLog& output)
    : _output(output),
      _data_directory(findDataDirectory().value_or(std::filesystem::path{})),
      _music_target_lufs(default_loudness_target_lufs)
{
}

std::string_view AudioReportPlugin::commandName() const
{
   return "audio_report";
}

std::string_view AudioReportPlugin::title() const
{
   return "Audio Report";
}

std::string_view AudioReportPlugin::category() const
{
   return "audio";
}

std::string_view AudioReportPlugin::description() const
{
   return "Lists the loudness and peak of the game's music and sound effects and flags the files whose level stands out.";
}

char16_t AudioReportPlugin::icon() const
{
   return Icon::volume;
}

void AudioReportPlugin::drawUi()
{
   collectScan();
   collectGainChange();

   if (_data_directory.empty())
   {
      drawEmptyState(Icon::volume, "No data directory", std::format("Start {} from the game directory or the repository.", tool_name));
      return;
   }

   if (!_has_scanned)
   {
      startScan();
   }

   drawScanControls();
   drawTable();
   drawGainChange();
}

void AudioReportPlugin::drawScanControls()
{
   ImGui::BeginDisabled(_scan.isRunning() || _gain_change.isRunning());
   if (iconButton(Icon::refresh, "Scan Again"))
   {
      startScan();
   }
   ImGui::EndDisabled();

   ImGui::SameLine();
   ImGui::SetNextItemWidth(number_column_width * 2.0f);
   if (ImGui::InputDouble("Music target (LUFS)", &_music_target_lufs, target_step_lu, target_fast_step_lu, "%.1f"))
   {
      _music_target_lufs = clampLoudnessTarget(_music_target_lufs);
      flagEntries(_entries, _music_target_lufs);
   }

   if (_scan.isRunning())
   {
      const auto progress = _scan.progress();
      ImGui::ProgressBar(progress._fraction, {progress_bar_width, 0.0f}, progress._step.c_str());
   }

   drawHint(
      std::format(
         "Flags music more than {:.1f} LU off the target, effects whose peak reaches {:.1f} dBFS, and effects more than {:.0f} dB below "
         "the median of the other variants of their group (the name without trailing _<number>, _l and _r parts). Sounds shorter than "
         "400 ms have no integrated loudness.",
         music_target_tolerance_lu,
         full_scale_peak_dbfs,
         quiet_in_group_threshold_db
      )
   );
}

void AudioReportPlugin::drawTable()
{
   constexpr auto table_flags = ImGuiTableFlags_Sortable | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV |
                                ImGuiTableFlags_Resizable;
   const auto gain_section_height = gain_section_line_count * ImGui::GetFrameHeightWithSpacing();
   if (!ImGui::BeginTable("sounds", column_count, table_flags, {0.0f, -gain_section_height}))
   {
      return;
   }

   ImGui::TableSetupScrollFreeze(0, 1);
   ImGui::TableSetupColumn("File", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_DefaultSort, file_column_width, column_file);
   ImGui::TableSetupColumn("Duration", ImGuiTableColumnFlags_WidthFixed, number_column_width, column_duration);
   ImGui::TableSetupColumn("Loudness", ImGuiTableColumnFlags_WidthFixed, number_column_width, column_loudness);
   ImGui::TableSetupColumn("Peak", ImGuiTableColumnFlags_WidthFixed, number_column_width, column_peak);
   ImGui::TableSetupColumn("Flags", ImGuiTableColumnFlags_WidthStretch, 0.0f, column_flags);
   ImGui::TableHeadersRow();

   auto* sort_specs = ImGui::TableGetSortSpecs();
   if ((sort_specs != nullptr) && (sort_specs->SpecsDirty || _is_sort_needed))
   {
      sortEntries(*sort_specs);
      sort_specs->SpecsDirty = false;
      _is_sort_needed = false;
   }

   for (const auto& entry : _entries)
   {
      drawEntryRow(entry);
   }

   ImGui::EndTable();
}

void AudioReportPlugin::sortEntries(const ImGuiTableSortSpecs& sort_specs)
{
   if (sort_specs.SpecsCount == 0)
   {
      return;
   }

   const auto& column_spec = sort_specs.Specs[0];
   const auto column = static_cast<int>(column_spec.ColumnUserID);
   const auto is_ascending = (column_spec.SortDirection == ImGuiSortDirection_Ascending);
   std::ranges::stable_sort(
      _entries,
      [column, is_ascending](const ReportEntry& first, const ReportEntry& second)
      { return is_ascending ? isOrderedBefore(first, second, column) : isOrderedBefore(second, first, column); }
   );
}

void AudioReportPlugin::drawEntryRow(const ReportEntry& entry)
{
   ImGui::TableNextRow();

   ImGui::TableSetColumnIndex(column_file);
   const auto is_selected = (entry._path == _selected_path);
   if (ImGui::Selectable(entry._name.c_str(), is_selected, ImGuiSelectableFlags_SpanAllColumns))
   {
      _selected_path = entry._path;
   }

   ImGui::TableSetColumnIndex(column_duration);
   ImGui::TextUnformatted(describeDuration(entry).c_str());

   ImGui::TableSetColumnIndex(column_loudness);
   ImGui::TextUnformatted(describeEntryLoudness(entry).c_str());

   ImGui::TableSetColumnIndex(column_peak);
   ImGui::TextUnformatted(describeEntryPeak(entry).c_str());

   ImGui::TableSetColumnIndex(column_flags);
   if (!entry._measurement.has_value())
   {
      ImGui::TextColored(textColour(LogLine::Level::Error), "%s", entry._measurement.error().c_str());
   }
   else if (hasFlags(entry._flags))
   {
      ImGui::TextColored(textColour(LogLine::Level::Warning), "%s", describeFlags(entry._flags).c_str());
   }
}

void AudioReportPlugin::drawGainChange()
{
   ImGui::SeparatorText("Set Gain");

   const auto* entry = selectedEntry();
   if (entry == nullptr)
   {
      drawHint("Select a file to change its level.");
      drawStatusMessage(_status);
      return;
   }

   ImGui::TextUnformatted(entry->_name.c_str());
   ImGui::SetNextItemWidth(number_column_width * 2.0f);
   if (ImGui::InputDouble("Gain (dB)", &_gain_decibels, gain_step_decibels, gain_fast_step_decibels, "%.1f"))
   {
      _gain_decibels = std::clamp(_gain_decibels, -largest_gain_decibels, largest_gain_decibels);
   }

   ImGui::SameLine();
   ImGui::BeginDisabled(_scan.isRunning() || _gain_change.isRunning() || (_gain_decibels == 0.0) || !entry->_measurement.has_value());
   if (iconButton(Icon::apply, "Set Gain", ButtonRole::Primary))
   {
      startGainChange(*entry);
   }
   ImGui::EndDisabled();

   drawStatusMessage(_status);
   drawHint(
      std::format(
         "Encodes the file again at quality {:.0f} with the gain, never past a peak of {:.0f} dBFS. The replaced file is kept in "
         "{}.",
         default_music_quality,
         peak_ceiling_dbfs,
         (audioBackupsDirectory() / "<date-time>").string()
      )
   );
}

void AudioReportPlugin::startScan()
{
   _has_scanned = true;
   _output.beginSection(std::format("audio_report {}", _data_directory.string()));
   _scan.start([data_directory = _data_directory, target = _music_target_lufs](ProgressReport& report)
               { return scanSounds(data_directory, target, report); });
   _status = {};
}

void AudioReportPlugin::startGainChange(const ReportEntry& entry)
{
   const GainChange change{
      ._path = entry._path, ._decibels = _gain_decibels, ._quality = default_music_quality, ._backup_directory = newAudioBackupDirectory()
   };
   _gain_change_path = entry._path;
   _output.beginSection(std::format("set gain {:+.1f} dB on {}", _gain_decibels, entry._name));
   _gain_change.start([change](ProgressReport& report) { return changeGain(change, report); });
   _status = StatusMessage::information("Encoding...");
}

void AudioReportPlugin::collectScan()
{
   for (const auto& line : _scan.takeLines())
   {
      _output.add(line._text, line._level);
   }

   auto entries = _scan.takeResult();
   if (!entries.has_value())
   {
      return;
   }

   _entries = std::move(*entries);
   const auto flagged_count = std::ranges::count_if(_entries, [](const auto& entry) { return hasFlags(entry._flags); });
   _output.add(std::format("{} files measured, {} flagged", _entries.size(), flagged_count), LogLine::Level::Information);

   _is_sort_needed = true;
}

void AudioReportPlugin::collectGainChange()
{
   for (const auto& line : _gain_change.takeLines())
   {
      _output.add(line._text, line._level);
   }

   const auto measurement = _gain_change.takeResult();
   if (!measurement.has_value())
   {
      return;
   }

   if (!measurement->has_value())
   {
      _status = StatusMessage::error(measurement->error());
      _output.add(measurement->error(), LogLine::Level::Error);
      _output.requestAttention();
      return;
   }

   const auto entry = std::ranges::find(_entries, _gain_change_path, &ReportEntry::_path);
   if (entry != _entries.end())
   {
      entry->_measurement = measurement->value();
      flagEntries(_entries, _music_target_lufs);
      _status = StatusMessage::success(std::format("{} is now {}", entry->_name, describeEntryLoudness(*entry)));
   }

   _gain_decibels = 0.0;
}

const ReportEntry* AudioReportPlugin::selectedEntry() const
{
   const auto entry = std::ranges::find(_entries, _selected_path, &ReportEntry::_path);
   return (entry != _entries.end()) ? &*entry : nullptr;
}

int AudioReportPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto target_lufs = loudnessTargetFromOption(command_line.optionValue("target", "t"));
   if (!target_lufs.has_value() || !command_line.positionalArguments().empty())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   const auto data_directory = findDataDirectory();
   if (!data_directory.has_value())
   {
      std::cerr << "[!] no data directory found from the current directory up" << std::endl;
      return exit_code_no_data_directory;
   }

   ConsoleProgressReport report;
   const auto entries = scanSounds(*data_directory, *target_lufs, report);
   printReport(entries);
   return exit_code_success;
}

void AudioReportPlugin::printUsage() const
{
   std::cout << std::format(
      "usage: {} audio_report [--target=<lufs>]\n"
      "\n"
      "measures every ogg file in data/music and data/sounds (integrated loudness after EBU R128 and\n"
      "sample peak) and flags music more than {:.1f} LU off the target, effects peaking at {:.1f} dBFS or\n"
      "above, and effects more than {:.0f} dB below the other variants of their group. changes nothing.\n"
      "\n"
      "options:\n"
      "  -t, --target=<lufs>   the loudness music should have (default: {})\n",
      tool_name,
      music_target_tolerance_lu,
      full_scale_peak_dbfs,
      quiet_in_group_threshold_db,
      default_loudness_target_lufs
   );
}
