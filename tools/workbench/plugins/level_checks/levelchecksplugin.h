#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "levelchecks.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief runs the checks that catch a level sync from the artists' repository breaking the
/// engine side: duplicate object names, script references the map lacks, missing files
///
/// the checks live in levelchecks.h; this page only picks the level and shows the findings, and
/// the command line runs the same checks for every level, failing when one finds something
class LevelChecksPlugin : public WorkbenchPlugin
{
public:
   LevelChecksPlugin();

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;
   [[nodiscard]] int runCommandLine(const CommandLine& command_line) override;
   void printUsage() const override;

private:
   enum class LevelSource
   {
      LevelList,  //!< a level of levels.json
      MapFiles,   //!< a map and a script picked by hand, e.g. straight from the artists' repository
   };

   void drawLevelSelection();
   void drawLevelList();
   void drawMapFileInputs();
   void drawResults() const;
   void runChecks();

   std::filesystem::path _game_directory;
   std::vector<std::string> _level_names;  //!< entries of levels.json
   int _selected_level_index = 0;
   LevelSource _level_source = LevelSource::LevelList;
   std::string _map_path;
   std::string _script_path;  //!< empty for the level.lua next to the map
   std::vector<LevelCheckResult> _results;
   StatusMessage _status;
};
