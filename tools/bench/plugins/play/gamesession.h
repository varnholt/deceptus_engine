#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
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
   bool _is_splash_screen_skipped = true;  //!< a start from the tool is about the level, not the intro
};

/// \brief told what a game started with GameSession::startObserved() does, so a page can follow the
///        game the session runs instead of running one of its own
///
/// called on the page's thread from GameSession::update()
class GameObserver
{
public:
   virtual ~GameObserver() = default;

   /// \brief a line the game wrote, as it wrote it
   virtual void onOutputLine(std::string_view raw_line) = 0;

   /// \brief the game ended, was stopped or could not be started; the observer is not told anything afterwards
   virtual void onGameEnded(const CommandSequence::Ending& ending) = 0;
};

/// \brief the game as the whole tool sees it: the platform and level to run, the build or game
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
      PackageRelease,      //!< builds the shipping native game and collects it in the release folder
      InstallOnSteamDeck,  //!< installs the latest linux build on the steam deck and adds it to steam
   };

   explicit GameSession(OutputLog& output);

   /// \brief collects the output of what runs and finishes it when it has ended; called once per frame
   void update();

   [[nodiscard]] Platform selectedPlatform() const;
   void selectPlatform(Platform platform);

   /// \brief the game's data directory, found from where the tool was started; it holds levels.json
   [[nodiscard]] const std::filesystem::path& dataDirectory() const;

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

   /// \brief the map editor: the one set in Settings, else the one installed in its usual place
   [[nodiscard]] std::optional<std::filesystem::path> tiledExecutable() const;

   /// \brief opens a map in Tiled, which runs on its own rather than as the session's game; a failure shows in the status
   void openInTiled(const std::filesystem::path& map_file);

   /// \brief the map of the level selected in the toolbar, nothing for the main menu or a level json without a map
   [[nodiscard]] std::optional<std::filesystem::path> selectedLevelMap() const;

   void build(Platform platform);

   /// \brief starts the game with the launch setup the choices describe; a failure shows in the status
   void start(Platform platform);

   /// \brief starts the game with a launch setup of the caller's own, such as a recording's fixed
   ///        window, and tells the observer what the game does until it ends
   ///
   /// the game is the session's like any other: it shows as running and stop() ends it
   /// \return why the game could not be started
   [[nodiscard]] std::expected<void, std::string> startObserved(Platform platform, const LaunchSetup& launch_setup, GameObserver& observer);

   /// \brief stops telling the observer about the running game, e.g. because it is destroyed
   void removeObserver(const GameObserver& observer);

   void stop();
   void deploy(NewerFilePolicy newer_file_policy);
   void packageRelease();

   /// \brief installs the latest linux build on the steam deck the settings name
   /// \param is_running_game_closed whether a game running on the deck is closed; otherwise the install stops
   void installOnSteamDeck(bool is_running_game_closed);

   /// \brief data files the game saved in the deploy folder that are newer than the repository's: what the last
   ///        deploy kept, or what findNewerDeployedFiles() found
   [[nodiscard]] const std::vector<NewerDeployedFile>& newerDeployedFiles() const;

   /// \brief looks for files in the deploy folder's data/config that the game saved after the last deploy
   void findNewerDeployedFiles();

   /// \brief copies the newer deployed files into the repository's data, so they can be committed
   void copyNewerFilesToRepository();

   /// \brief whether a build or the game is running; stop() ends it
   [[nodiscard]] bool isRunning() const;

   /// \brief whether anything is running, a deploy included; nothing else can be started meanwhile
   [[nodiscard]] bool isBusy() const;

   /// \return the process id of the running game, nothing while a build or nothing runs
   [[nodiscard]] std::optional<std::uint32_t> gameProcessId() const;

   [[nodiscard]] Platform runningPlatform() const;
   [[nodiscard]] Action runningAction() const;
   [[nodiscard]] const StatusMessage& status() const;

private:
   [[nodiscard]] std::expected<void, std::string> startGame(Platform platform, const LaunchSetup& launch_setup);
   void runCommands(Platform platform, Action action, std::vector<PlatformCommand> commands);
   void collectDeployment();
   void reportCopy(const CopyReport& report, std::string_view action);
   void finishCommands(const CommandSequence::Ending& ending);
   void reportFailure(StatusMessage status);

   /// \brief reads levels.json and the map of every level, which the toolbar needs every frame
   void readLevels();

   OutputLog& _output;
   std::filesystem::path _data_directory;
   std::vector<std::string> _level_names;                          //!< entries of levels.json
   std::vector<std::optional<std::filesystem::path>> _level_maps;  //!< the map of each level, read with the names
   LaunchChoices _launch_choices;
   Platform _selected_platform = nativePlatform();

   PlaySettings _settings;
   std::optional<std::filesystem::path> _installed_tiled_executable;  //!< looked up once, the toolbar asks every frame
   std::string _game_executable;
   std::vector<NewerDeployedFile> _newer_deployed_files;  //!< the game's newer data files a deploy kept
   BackgroundTask<CopyReport> _deployment;                //!< copying data is many files, so it runs in the background like a build

   CommandSequence _commands;
   Platform _running_platform = nativePlatform();  //!< the platform of the last commands run
   Action _running_action = Action::Build;         //!< what the last commands run did
   bool _is_browser_opened = false;                //!< whether the served web assembly build has been opened yet
   StatusMessage _status;
   GameObserver* _observer = nullptr;  //!< told about the running game, when a page started it with startObserved()
};
