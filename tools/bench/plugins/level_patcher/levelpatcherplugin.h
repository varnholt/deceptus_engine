#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "workbenchplugin.h"

/// \brief applies an artist's unified diff to level files, even after the level moved on
///
/// patches are picked from the level directory, `data/level-catacombs` by default; hunks are
/// found by their content rather than their line numbers (see fuzzypatch.h)
class LevelPatcherPlugin : public WorkbenchPlugin
{
public:
   LevelPatcherPlugin();

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;
   [[nodiscard]] int runCommandLine(const CommandLine& command_line) override;
   void printUsage() const override;

private:
   void drawDirectoryInput();
   void drawPatchSelection();
   void drawLog();
   void changeLevelDirectory(const std::filesystem::path& directory);
   void refreshPatchList();
   void applySelectedPatch();

   std::filesystem::path _level_directory;
   std::string _typed_directory;  //!< the directory field, applied whenever it names a directory
   std::vector<std::filesystem::path> _patch_files;
   std::size_t _selected_patch_index = 0;
   std::vector<std::string> _log_lines;
};
