#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

#include "audioreport.h"
#include "backgroundtask.h"
#include "outputlog.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief lists the loudness and peak of the game's music and sound effects and flags what stands out
///
/// it changes nothing by itself; a file's level changes only when its gain is set here
class AudioReportPlugin : public WorkbenchPlugin
{
public:
   explicit AudioReportPlugin(OutputLog& output);

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;
   [[nodiscard]] int runCommandLine(const CommandLine& command_line) override;
   void printUsage() const override;

private:
   void drawScanControls();
   void drawTable();
   void sortEntries(const ImGuiTableSortSpecs& sort_specs);
   void drawEntryRow(const ReportEntry& entry);
   void drawGainChange();
   void startScan();
   void startGainChange(const ReportEntry& entry);
   void collectScan();
   void collectGainChange();
   [[nodiscard]] const ReportEntry* selectedEntry() const;

   OutputLog& _output;
   std::filesystem::path _data_directory;  //!< empty when the workbench runs outside a game directory
   double _music_target_lufs;
   std::vector<ReportEntry> _entries;
   std::filesystem::path _selected_path;  //!< kept by path, since sorting moves the entries
   double _gain_decibels = 0.0;
   bool _has_scanned = false;     //!< the first scan starts when the page is first shown
   bool _is_sort_needed = false;  //!< a new scan arrived in name order and the table sorts it by its column
   StatusMessage _status;
   BackgroundTask<std::vector<ReportEntry>> _scan;  //!< decoding every sound of the game takes seconds
   BackgroundTask<std::expected<AudioFileMeasurement, std::string>> _gain_change;
   std::filesystem::path _gain_change_path;  //!< the file the running gain change works on
};
