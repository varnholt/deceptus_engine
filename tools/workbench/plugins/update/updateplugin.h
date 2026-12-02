#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "gameupdate.h"
#include "outputlog.h"
#include "updatejob.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief updates a game directory to the latest build of the build server
///
/// the workbench ships in the game's release zip, so by default the page updates the
/// installation it sits in. only what `update_list.json` names is replaced, the workbench
/// itself included; artists' level files are left alone, and everything replaced is kept in
/// `backups/`.
class UpdatePlugin : public WorkbenchPlugin
{
public:
   explicit UpdatePlugin(OutputLog& output);

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;
   [[nodiscard]] int runCommandLine(const CommandLine& command_line) override;
   void printUsage() const override;

private:
   void drawGameDirectorySection();
   void drawLatestBuildSection();
   void drawUpdateSection();
   void collectJobOutput();
   void inspectGameDirectory();

   OutputLog& _output;                             //!< where the update writes what it downloads and replaces
   std::string _game_directory_text;               //!< the game directory as typed or picked
   std::optional<std::string> _directory_problem;  //!< why the game directory cannot be updated
   std::string _update_list_summary;               //!< what the game directory's update list says

   UpdateJob _job;
   bool _is_release_check_started = false;  //!< the latest build is looked up once the page is first shown

   StatusMessage _status;
};
