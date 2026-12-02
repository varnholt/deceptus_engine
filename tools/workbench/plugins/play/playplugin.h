#pragma once

#include <deque>
#include <filesystem>
#include <future>
#include <optional>
#include <string>
#include <vector>

#include "commandsequence.h"
#include "deployment.h"
#include "gamelog.h"
#include "platformcommands.h"
#include "playsettings.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief builds the game for a platform, starts it in a chosen level and window, and follows its log
///
/// every platform has a build and a start button of its own. the level and window choices reach the
/// windows and linux game as its launch configuration, a json file named by an environment variable
/// that is set for the game process only; the player's own settings stay untouched
class PlayPlugin : public WorkbenchPlugin
{
public:
   PlayPlugin();

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;

private:
   /// \brief what the running commands do for their platform
   enum class Action
   {
      Build,
      Start,
      PackageRelease,  //!< builds the shipping windows game and collects it in the release folder
   };

   void drawSettings();
   void drawPlatformSection();
   void drawRepositorySetting();
   void drawEmulatorSetting();
   void drawGameSection();
   void drawDeploySetting();
   void deployGame();
   void packageRelease();
   void collectDeployment();
   void reportCopy(const CopyReport& report, std::string_view action);
   void drawStartSection();
   void drawWindowSection();
   void drawLog();
   void buildPlatform(Platform platform);
   void startPlatform(Platform platform);
   void runCommands(Platform platform, Action action, std::vector<PlatformCommand> commands);
   void collectOutput();
   void finishCommands(const CommandSequence::Ending& ending);
   void addLogLine(std::string_view raw_line);

   std::filesystem::path _data_directory;
   std::string _game_executable;           //!< the windows game, found next to the data directory, built, typed or picked
   std::vector<std::string> _level_names;  //!< entries of levels.json
   int _selected_level_index = -1;         //!< index into _level_names, the main menu when negative
   bool _is_checkpoint_set = false;
   int _checkpoint_index = 0;
   bool _is_windowed = true;  //!< starts the game in a window whatever the player chose
   bool _is_window_size_set = false;
   int _window_width = 0;
   int _window_height = 0;

   PlaySettings _settings;
   std::string _repository_text;           //!< the repository directory as typed or picked
   std::string _emulator_executable_text;  //!< the emulator executable as typed or picked
   std::string _deploy_directory_text;     //!< the deploy folder as typed or picked
   std::future<CopyReport> _deployment;    //!< the copy running in the background, invalid when none is

   CommandSequence _commands;
   Platform _running_platform = Platform::Windows;  //!< the platform of the last commands run
   Action _running_action = Action::Build;          //!< what the last commands run did
   bool _is_browser_opened = false;                 //!< whether the served web assembly build has been opened yet

   std::deque<GameLogLine> _log_lines;
   std::string _log_filter;
   bool _is_following = true;  //!< keeps the newest line in view while the log is scrolled to its end, like tail -f
   StatusMessage _status;
};
