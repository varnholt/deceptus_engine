#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "backgroundtask.h"
#include "buildserver.h"
#include "outputlog.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief how a release check or an update ended
struct UpdateOutcome
{
   enum class Kind
   {
      Success,
      Failure,
      Cancelled,  //!< ended on request, the game directory unchanged
   };

   Kind _kind = Kind::Success;
   std::string _text;
   std::optional<BuildRelease> _release;  //!< the newest build the task found or installed
};

/// \brief updates a game directory to the latest build of the build server
///
/// the workbench ships in the game's release zip, so by default the page updates the
/// installation it sits in. only what `update_list.json` names is replaced, the workbench
/// itself included; artists' level files are left alone, and everything replaced is kept in
/// `backups/`. the network, unpacking and installing take minutes, so they run as a background task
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
   void collectTaskOutput();
   void inspectGameDirectory();

   OutputLog& _output;                             //!< where the update writes what it downloads and replaces
   std::string _game_directory_text;               //!< the game directory as typed or picked
   std::optional<std::string> _directory_problem;  //!< why the game directory cannot be updated
   std::string _update_list_summary;               //!< what the game directory's update list says

   BackgroundTask<UpdateOutcome> _task;          //!< looks for the latest build or runs an update
   std::optional<BuildRelease> _latest_release;  //!< the newest build the last task found
   bool _is_release_check_started = false;       //!< the latest build is looked up once the page is first shown

   StatusMessage _status;
};
