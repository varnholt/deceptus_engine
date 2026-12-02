#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "backgroundtask.h"
#include "commandsequence.h"
#include "deployment.h"
#include "launchsetup.h"
#include "outputlog.h"
#include "platformcommands.h"
#include "playsettings.h"
#include "widgets.h"

/// \brief what the next start of the game is asked to do, chosen in the toolbar and on the run setup page
struct LaunchChoices
{
   int _selected_level_index = -1;  //!< index into the level names, the main menu when negative
   bool _is_checkpoint_set = false;
   int _checkpoint_index = 0;
   bool _is_windowed = true;  //!< starts the game in a window whatever the player chose
   bool _is_window_size_set = false;
   int _window_width = 1280;
   int _window_height = 720;
   bool _is_splash_screen_skipped = true;  //!< a start from the workbench is about the level, not the intro
};

/// \brief the game as the whole workbench sees it: the platform and level to run, the build or game
///        that is running, and the paths it needs
///
/// the toolbar, the run setup page, the release page and the recording page all work on this one
/// session, so a game started from any page can be stopped from any other. it writes everything
/// that runs into the output log
class GameSession
{
public:
   /// \brief what the running commands do
   enum class Action
   {
      Build,
      Start,
      PackageRelease,  //!< builds the shipping windows game and collects it in the release folder
   };

   explicit GameSession(OutputLog& output);

   /// \brief collects the output of what runs and finishes it when it has ended; called once per frame
   void update();

   [[nodiscard]] Platform selectedPlatform() const;
   void selectPlatform(Platform platform);

   [[nodiscard]] LaunchChoices& launchChoices();
   [[nodiscard]] const std::vector<std::string>& levelNames() const;
   void reloadLevelNames();

   /// \brief the launch configuration the choices describe
   [[nodiscard]] LaunchSetup launchSetup() const;

   [[nodiscard]] PlaySettings& settings();
   void saveSettings() const;
   [[nodiscard]] bool hasRepository() const;

   /// \brief the windows game: found next to the data directory, built, deployed, typed or picked
   [[nodiscard]] std::string& gameExecutable();

   void build(Platform platform);
   void start(Platform platform);
   void stop();
   void deploy();
   void packageRelease();

   /// \brief whether a build or the game is running; stop() ends it
   [[nodiscard]] bool isRunning() const;

   /// \brief whether anything is running, a deploy included; nothing else can be started meanwhile
   [[nodiscard]] bool isBusy() const;

   [[nodiscard]] Platform runningPlatform() const;
   [[nodiscard]] Action runningAction() const;
   [[nodiscard]] const StatusMessage& status() const;

private:
   void runCommands(Platform platform, Action action, std::vector<PlatformCommand> commands);
   void collectDeployment();
   void reportCopy(const CopyReport& report, std::string_view action);
   void finishCommands(const CommandSequence::Ending& ending);
   void reportFailure(StatusMessage status);

   OutputLog& _output;
   std::filesystem::path _data_directory;
   std::vector<std::string> _level_names;  //!< entries of levels.json
   LaunchChoices _launch_choices;
   Platform _selected_platform = Platform::Windows;

   PlaySettings _settings;
   std::string _game_executable;
   BackgroundTask<CopyReport> _deployment;  //!< copying data is many files, so it runs in the background like a build

   CommandSequence _commands;
   Platform _running_platform = Platform::Windows;  //!< the platform of the last commands run
   Action _running_action = Action::Build;          //!< what the last commands run did
   bool _is_browser_opened = false;                 //!< whether the served web assembly build has been opened yet
   StatusMessage _status;
};
