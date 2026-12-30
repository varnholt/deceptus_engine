#include "gamesession.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <utility>

#include "browser.h"
#include "directorysearch.h"
#include "levellist.h"
#include "steamdeck.h"
#include "tiledlauncher.h"

namespace
{
StatusMessage describeGameEnding(Platform platform, const ChildProcess::Ending& ending)
{
   const auto name = platformName(platform);
   if (ending._was_stopped)
   {
      return StatusMessage::information(std::format("{} was stopped.", name));
   }

   if (ending._is_crash)
   {
      return StatusMessage::error(std::format("{} crashed with exception code 0x{:08X}.", name, ending._exit_code));
   }

   if (ending._exit_code != 0)
   {
      return StatusMessage::error(std::format("{} ended with exit code {}.", name, ending._exit_code));
   }

   return StatusMessage::success(std::format("{} ended normally.", name));
}

StatusMessage describeBuildEnding(Platform platform, const ChildProcess::Ending& ending)
{
   const auto name = platformName(platform);
   if (ending._was_stopped)
   {
      return StatusMessage::information(std::format("The {} build was stopped.", name));
   }

   if (ending._exit_code != 0)
   {
      return StatusMessage::error(std::format("The {} build failed with exit code {}; the output shows why.", name, ending._exit_code));
   }

   return StatusMessage::success(std::format("The {} build is ready.", name));
}

StatusMessage describeSteamDeckEnding(const ChildProcess::Ending& ending)
{
   if (ending._was_stopped)
   {
      return StatusMessage::information("The Steam Deck install was stopped.");
   }

   if (ending._exit_code != 0)
   {
      const auto reason = describeSteamDeckExitCode(ending._exit_code);
      return StatusMessage::error(
         reason.has_value() ? std::format("The Steam Deck install failed: {}.", *reason)
                            : std::format("The Steam Deck install failed with exit code {}; the output shows why.", ending._exit_code)
      );
   }

   return StatusMessage::success("The game is installed on the Steam Deck and in its Steam library.");
}

StatusMessage describeEnding(GameSession::Action action, Platform platform, const ChildProcess::Ending& ending)
{
   switch (action)
   {
      case GameSession::Action::Start:
         return describeGameEnding(platform, ending);
      case GameSession::Action::InstallOnSteamDeck:
         return describeSteamDeckEnding(ending);
      case GameSession::Action::Build:
      case GameSession::Action::PackageRelease:
      case GameSession::Action::InstallBuildTools:
         break;
   }

   return describeBuildEnding(platform, ending);
}

std::filesystem::path defaultRepositoryDirectory(const std::filesystem::path& data_directory)
{
   const auto repository_directory = data_directory.parent_path();
   return isRepositoryDirectory(repository_directory) ? repository_directory : std::filesystem::path{};
}
}  // namespace

GameSession::GameSession(OutputLog& output)
    : _output(output),
      _data_directory(findDataDirectory().value_or(std::filesystem::absolute("data"))),
      _settings(loadPlaySettings()),
      _installed_tiled_executable(findInstalledTiled())
{
   readLevels();

   const auto game_executable = findGameExecutable(_data_directory);
   if (game_executable.has_value())
   {
      _game_executable = game_executable->string();
   }

   if (_settings._repository_directory.empty())
   {
      _settings._repository_directory = defaultRepositoryDirectory(_data_directory);
   }
}

void GameSession::update()
{
   collectDeployment();

   _commands.update();
   for (const auto& raw_line : _commands.takeOutputLines())
   {
      _output.add(raw_line);

      // the server announces its address once it is about to listen, which is when the page can load
      const auto is_web_assembly_start = (_running_platform == Platform::WebAssembly) && (_running_action == Action::Start);
      if (is_web_assembly_start && !_is_browser_opened && (raw_line.find(webAssemblyAddress()) != std::string::npos))
      {
         openInBrowser(webAssemblyAddress());
         _is_browser_opened = true;
      }

      if (_observer != nullptr)
      {
         _observer->onOutputLine(raw_line);
      }
   }

   const auto ending = _commands.takeEnding();
   if (!ending.has_value())
   {
      return;
   }

   finishCommands(*ending);
   if (auto* observer = std::exchange(_observer, nullptr); observer != nullptr)
   {
      observer->onGameEnded(*ending);
   }
}

Platform GameSession::selectedPlatform() const
{
   return _selected_platform;
}

void GameSession::selectPlatform(Platform platform)
{
   _selected_platform = platform;
}

const std::filesystem::path& GameSession::dataDirectory() const
{
   return _data_directory;
}

LaunchChoices& GameSession::launchChoices()
{
   return _launch_choices;
}

const std::vector<std::string>& GameSession::levelNames() const
{
   return _level_names;
}

void GameSession::reloadLevelNames()
{
   readLevels();
   _launch_choices._selected_level_index = -1;
}

LaunchSetup GameSession::launchSetup() const
{
   LaunchSetup launch_setup;
   const auto level_index = _launch_choices._selected_level_index;
   if ((level_index >= 0) && (level_index < static_cast<int>(_level_names.size())))
   {
      launch_setup._level_name = _level_names[level_index];
      if (_launch_choices._is_checkpoint_set)
      {
         launch_setup._checkpoint_index = _launch_choices._checkpoint_index;
      }
   }

   if (_launch_choices._is_windowed)
   {
      launch_setup._fullscreen = false;
   }

   if (_launch_choices._is_window_size_set)
   {
      launch_setup._windowed_width = _launch_choices._window_width;
      launch_setup._windowed_height = _launch_choices._window_height;
   }

   if (_launch_choices._is_splash_screen_skipped)
   {
      launch_setup._splash_screen = false;
   }

   return launch_setup;
}

PlaySettings& GameSession::settings()
{
   return _settings;
}

void GameSession::saveSettings() const
{
   savePlaySettings(_settings);
}

bool GameSession::hasRepository() const
{
   return isRepositoryDirectory(_settings._repository_directory);
}

std::string& GameSession::gameExecutable()
{
   return _game_executable;
}

std::optional<std::filesystem::path> GameSession::tiledExecutable() const
{
   if (!_settings._tiled_executable.empty())
   {
      std::error_code error;
      if (!std::filesystem::is_regular_file(_settings._tiled_executable, error))
      {
         return std::nullopt;
      }
      return _settings._tiled_executable;
   }

   return _installed_tiled_executable;
}

void GameSession::openInTiled(const std::filesystem::path& map_file)
{
   const auto tiled_executable = tiledExecutable();
   if (!tiled_executable.has_value())
   {
      reportFailure(StatusMessage::error("Tiled was not found; set it in Settings."));
      return;
   }

   if (const auto opened = ::openInTiled(*tiled_executable, map_file); !opened)
   {
      reportFailure(StatusMessage::error(opened.error()));
   }
}

std::optional<std::filesystem::path> GameSession::selectedLevelMap() const
{
   const auto level_index = _launch_choices._selected_level_index;
   if ((level_index < 0) || (level_index >= static_cast<int>(_level_names.size())))
   {
      return std::nullopt;
   }

   return _level_maps[level_index];
}

void GameSession::readLevels()
{
   _level_names = readLevelNames(_data_directory);
   _level_maps.clear();
   for (const auto& level_name : _level_names)
   {
      _level_maps.push_back(readLevelMap(_data_directory, level_name));
   }
}

void GameSession::build(Platform platform)
{
   runWithTools(
      platform,
      ToolPurpose::Build,
      [this, platform] { runCommands(platform, Action::Build, buildCommands(platform, _settings._repository_directory)); }
   );
}

const std::optional<BuildToolsOffer>& GameSession::buildToolsOffer() const
{
   return _build_tools_offer;
}

void GameSession::installBuildTools()
{
   if (!_build_tools_offer.has_value())
   {
      return;
   }

   _installing_tools = *std::exchange(_build_tools_offer, std::nullopt);
   std::vector<PlatformCommand> commands;
   std::ranges::transform(_installing_tools._tools, std::back_inserter(commands), &MissingBuildTool::_install_command);
   runCommands(_installing_tools._platform, Action::InstallBuildTools, std::move(commands));
}

void GameSession::declineBuildTools()
{
   _build_tools_offer.reset();
   _action_awaiting_tools = nullptr;
   _status = StatusMessage::information("Cancelled, because programs it needs are missing.");
}

void GameSession::runWithTools(Platform platform, ToolPurpose purpose, std::function<void()> run_action)
{
   if (isBusy())
   {
      return;
   }

   auto missing_tools = findMissingBuildTools(platform, purpose, _settings._repository_directory);
   if (missing_tools.empty())
   {
      run_action();
      return;
   }

   _build_tools_offer = BuildToolsOffer{._platform = platform, ._purpose = purpose, ._tools = std::move(missing_tools)};
   _action_awaiting_tools = std::move(run_action);
}

void GameSession::start(Platform platform)
{
   if (isBusy())
   {
      return;
   }

   // what is not built yet cannot be started with any tool, so that is reported before tools are offered
   if (const auto commands = prepareStart(platform, launchSetup()); !commands)
   {
      reportFailure(StatusMessage::error(commands.error()));
      return;
   }

   // the commands are made again here, since they name the tools where they are by then
   runWithTools(
      platform,
      ToolPurpose::Start,
      [this, platform]
      {
         auto commands = prepareStart(platform, launchSetup());
         if (!commands)
         {
            reportFailure(StatusMessage::error(commands.error()));
            return;
         }
         runStart(platform, std::move(*commands));
      }
   );
}

std::expected<void, std::string> GameSession::startObserved(Platform platform, const LaunchSetup& launch_setup, GameObserver& observer)
{
   if (isBusy())
   {
      return std::unexpected(std::string{"a build or the game is already running"});
   }

   auto commands = prepareStart(platform, launch_setup);
   if (!commands)
   {
      return std::unexpected(commands.error());
   }

   runStart(platform, std::move(*commands));
   _observer = &observer;
   return {};
}

void GameSession::removeObserver(const GameObserver& observer)
{
   if (_observer == &observer)
   {
      _observer = nullptr;
   }
}

std::expected<std::vector<PlatformCommand>, std::string> GameSession::prepareStart(Platform platform, const LaunchSetup& launch_setup) const
{
   const auto launch_configuration_file = writeLaunchConfigurationFile(launch_setup);
   if (!launch_configuration_file.has_value())
   {
      return std::unexpected(launch_configuration_file.error());
   }

   return startCommands(
      platform,
      {
         ._repository_directory = _settings._repository_directory,
         ._native_executable = std::filesystem::path(_game_executable),
         ._emulator_executable = _settings._emulator_executable,
         ._launch_configuration_file = *launch_configuration_file,
      }
   );
}

void GameSession::runStart(Platform platform, std::vector<PlatformCommand> commands)
{
   _is_browser_opened = false;
   runCommands(platform, Action::Start, std::move(commands));
}

void GameSession::stop()
{
   _commands.stop();
}

void GameSession::deploy(NewerFilePolicy newer_file_policy)
{
   _output.beginSection(std::format("deploy {} and data to {}", _game_executable, _settings._deploy_directory.string()));
   _status = StatusMessage::information("Deploying...");

   _deployment.start([repository_directory = _settings._repository_directory,
                      game_executable = std::filesystem::path(_game_executable),
                      deploy_directory = _settings._deploy_directory,
                      newer_file_policy](ProgressReport& /*report*/)
                     { return deployGame(repository_directory, game_executable, deploy_directory, newer_file_policy); });
}

const std::vector<NewerDeployedFile>& GameSession::newerDeployedFiles() const
{
   return _newer_deployed_files;
}

void GameSession::findNewerDeployedFiles()
{
   _newer_deployed_files = findNewerDeployedConfiguration(_settings._repository_directory, _settings._deploy_directory);
   _status = StatusMessage::information(
      std::format("{} newer files of the game's in {}.", _newer_deployed_files.size(), _settings._deploy_directory.string())
   );
}

void GameSession::copyNewerFilesToRepository()
{
   _output.beginSection(std::format("copy the game's newer files back to {}", _settings._repository_directory.string()));
   for (const auto& file : _newer_deployed_files)
   {
      _output.add(std::format("{} -> {}", file._deployed_file.string(), file._repository_file.string()));
   }

   const auto report = copyBackToRepository(_newer_deployed_files);
   reportCopy(report, "Copy back");
   if (report._is_complete)
   {
      _newer_deployed_files.clear();
   }
}

void GameSession::packageRelease()
{
   runWithTools(
      nativePlatform(),
      ToolPurpose::Build,
      [this] { runCommands(nativePlatform(), Action::PackageRelease, releaseBuildCommands(_settings._repository_directory)); }
   );
}

void GameSession::installOnSteamDeck(bool is_running_game_closed)
{
   const SteamDeckLogin login{
      ._host = _settings._steam_deck_host,
      ._user = _settings._steam_deck_user,
      ._password = _settings._steam_deck_password,
   };
   runCommands(Platform::Linux, Action::InstallOnSteamDeck, {steamDeckInstallCommand(login, is_running_game_closed)});
}

bool GameSession::isRunning() const
{
   return _commands.isRunning();
}

bool GameSession::isBusy() const
{
   return _commands.isRunning() || _deployment.isRunning();
}

std::optional<std::uint32_t> GameSession::gameProcessId() const
{
   const auto is_game_running = _commands.isRunning() && (_running_action == Action::Start);
   return is_game_running ? _commands.processId() : std::nullopt;
}

Platform GameSession::runningPlatform() const
{
   return _running_platform;
}

GameSession::Action GameSession::runningAction() const
{
   return _running_action;
}

const StatusMessage& GameSession::status() const
{
   return _status;
}

void GameSession::runCommands(Platform platform, Action action, std::vector<PlatformCommand> commands)
{
   if (isBusy())
   {
      return;
   }

   _running_platform = platform;
   _running_action = action;
   _output.clear();
   _commands.start(std::move(commands));

   switch (action)
   {
      case Action::Build:
         _status = StatusMessage::information(std::format("Building {}...", platformName(platform)));
         break;
      case Action::Start:
         _status = StatusMessage::information(std::format("Running {}...", platformName(platform)));
         break;
      case Action::PackageRelease:
         _status = StatusMessage::information(std::format("Building the shipping {} game...", platformName(platform)));
         break;
      case Action::InstallOnSteamDeck:
         _status = StatusMessage::information(std::format("Installing on the Steam Deck at {}...", _settings._steam_deck_host));
         break;
      case Action::InstallBuildTools:
         _status = StatusMessage::information(std::format("Installing what {} needs, this takes a while...", platformName(platform)));
         break;
   }
}

void GameSession::collectDeployment()
{
   const auto report = _deployment.takeResult();
   if (!report.has_value())
   {
      return;
   }

   _newer_deployed_files = report->_kept_files;
   reportCopy(*report, "Deploy");

   // the deployed game runs with the deployed data, which is what a deploy is for
   if (report->_is_complete)
   {
      _game_executable = (_settings._deploy_directory / std::filesystem::path(_game_executable).filename()).string();
   }
}

void GameSession::reportCopy(const CopyReport& report, std::string_view action)
{
   for (const auto& message : report._messages)
   {
      _output.add(message);
   }

   if (!report._is_complete)
   {
      reportFailure(StatusMessage::error(std::format("{} did not copy every file; the output shows which.", action)));
      return;
   }

   // kept files are not a failure, the game's tuning is safe, but they still wait to be copied back, so
   // the output with their warnings opens
   if (!report._kept_files.empty())
   {
      _output.requestAttention();
      _status = StatusMessage::information(
         std::format("{} finished and kept {} newer files of the game's; Release can copy them back.", action, report._kept_files.size())
      );
      return;
   }

   _status = StatusMessage::success(std::format("{} finished.", action));
}

void GameSession::finishBuildToolsInstall(const CommandSequence::Ending& ending)
{
   if (!ending._start_error.empty())
   {
      reportFailure(
         StatusMessage::error(std::format("Could not run winget, which Microsoft's App Installer provides: {}", ending._start_error))
      );
      return;
   }

   if (ending._last_command._was_stopped)
   {
      _status = StatusMessage::information("Stopped; an installer window that is still open has to be closed by hand.");
      return;
   }

   // an installer also reports a failure when it only wants windows restarted, so what counts is what is there now
   const auto& offer = _installing_tools;
   if (!findMissingBuildTools(offer._platform, offer._purpose, _settings._repository_directory).empty())
   {
      reportFailure(StatusMessage::error(std::format(
         "The programs were not installed completely (exit code 0x{:08X}); the output shows why.", ending._last_command._exit_code
      )));
      return;
   }

   const auto next_step = std::ranges::find_if(offer._tools, [](const auto& tool) { return !tool._next_step.empty(); });
   if (next_step != offer._tools.end())
   {
      _status = StatusMessage::success(std::format("{} is installed. {}, then try again.", next_step->_name, next_step->_next_step));
      return;
   }

   if (const auto action = std::exchange(_action_awaiting_tools, nullptr); action)
   {
      action();
   }
}

void GameSession::finishCommands(const CommandSequence::Ending& ending)
{
   if (_running_action == Action::InstallBuildTools)
   {
      finishBuildToolsInstall(ending);
      return;
   }

   if (!ending._start_error.empty())
   {
      reportFailure(
         StatusMessage::error(std::format("Could not run a command for {}: {}", platformName(_running_platform), ending._start_error))
      );
      return;
   }

   const auto is_success = ending._last_command.isSuccess();
   const auto status = ending._failure_reason.empty() ? describeEnding(_running_action, _running_platform, ending._last_command)
                                                      : StatusMessage::error(ending._failure_reason);
   if (is_success || ending._last_command._was_stopped)
   {
      _status = status;
   }
   else
   {
      reportFailure(status);
   }

   if (!is_success)
   {
      return;
   }

   if (_running_action == Action::PackageRelease)
   {
      const auto release_directory = releaseDirectory(_settings._repository_directory);
      _output.add(std::format("> collect the release in {}", release_directory.string()));
      reportCopy(collectFiles(releaseFiles(_settings._repository_directory), release_directory), "Package Release");
      return;
   }

   // a fresh native build is what the next native start should run
   if ((_running_action == Action::Build) && (_running_platform == nativePlatform()))
   {
      _game_executable = nativeBuildExecutable(_settings._repository_directory).string();
   }
}

void GameSession::reportFailure(StatusMessage status)
{
   _status = std::move(status);
   _output.requestAttention();
}
