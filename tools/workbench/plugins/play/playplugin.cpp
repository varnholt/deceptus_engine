#include "playplugin.h"

#include <algorithm>
#include <chrono>
#include <format>

#include "imgui.h"

#include "browser.h"
#include "directorysearch.h"
#include "icons.h"
#include "launchsetup.h"
#include "pathinput.h"
#include "sidebarlayout.h"
#include "textinput.h"
#include "theme.h"

namespace
{
constexpr auto default_window_width = 1280;
constexpr auto default_window_height = 720;

// the game refuses windows smaller than its 640x360 view
constexpr auto minimum_window_width = 640;
constexpr auto minimum_window_height = 360;

// a long session logs a lot; the oldest lines go once the log holds this many
constexpr auto maximum_log_lines = 20000u;

constexpr auto main_menu_label = "Main menu";
constexpr auto filter_width = 240.0f;

std::string levelLabel(const std::string& level_name)
{
   // "data/level-catacombs/level.json" reads best as its directory, "level-catacombs"
   const auto directory_name = std::filesystem::path(level_name).parent_path().filename().string();
   return directory_name.empty() ? level_name : directory_name;
}

ImVec4 textColour(GameLogLine::Level level)
{
   switch (level)
   {
      case GameLogLine::Level::Warning:
         return warningTextColour();
      case GameLogLine::Level::Error:
         return errorTextColour();
      case GameLogLine::Level::Information:
         break;
   }

   return ImGui::GetStyleColorVec4(ImGuiCol_Text);
}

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
      return StatusMessage::error(std::format("The {} build failed with exit code {}; the log shows why.", name, ending._exit_code));
   }

   return StatusMessage::success(std::format("The {} build is ready.", name));
}

bool isSuccess(const ChildProcess::Ending& ending)
{
   return !ending._was_stopped && !ending._is_crash && (ending._exit_code == 0);
}

void drawHint(const char* text)
{
   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextWrapped("%s", text);
   ImGui::PopStyleColor();
}

std::filesystem::path defaultRepositoryDirectory(const std::filesystem::path& data_directory)
{
   const auto repository_directory = data_directory.parent_path();
   return isRepositoryDirectory(repository_directory) ? repository_directory : std::filesystem::path{};
}
}  // namespace

PlayPlugin::PlayPlugin()
    : _data_directory(findDataDirectory().value_or(std::filesystem::absolute("data"))),
      _window_width(default_window_width),
      _window_height(default_window_height),
      _settings(loadPlaySettings())
{
   _level_names = readLevelNames(_data_directory);

   const auto game_executable = findGameExecutable(_data_directory);
   if (game_executable.has_value())
   {
      _game_executable = game_executable->string();
   }

   if (_settings._repository_directory.empty())
   {
      _settings._repository_directory = defaultRepositoryDirectory(_data_directory);
   }
   _repository_text = _settings._repository_directory.string();
   _emulator_executable_text = _settings._emulator_executable.string();
   _deploy_directory_text = _settings._deploy_directory.string();
}

std::string_view PlayPlugin::commandName() const
{
   return "play";
}

std::string_view PlayPlugin::title() const
{
   return "Play";
}

std::string_view PlayPlugin::category() const
{
   return "game setup";
}

std::string_view PlayPlugin::description() const
{
   return "Builds and starts the game on each platform and follows what it logs.";
}

char16_t PlayPlugin::icon() const
{
   return Icon::play;
}

void PlayPlugin::drawUi()
{
   collectOutput();
   drawSidebarLayout(default_sidebar_width, 0.0f, [this]() { drawSettings(); }, [this]() { drawLog(); });
}

void PlayPlugin::drawSettings()
{
   drawPlatformSection();
   drawGameSection();
   drawStartSection();
   drawWindowSection();
}

void PlayPlugin::drawPlatformSection()
{
   ImGui::SeparatorText("Platforms");

   const auto is_running = _commands.isRunning();
   const auto is_busy = is_running || _deployment.valid();
   const auto has_repository = isRepositoryDirectory(_settings._repository_directory);

   if (ImGui::BeginTable("platforms", 3, ImGuiTableFlags_SizingFixedFit))
   {
      ImGui::TableSetupColumn("platform", ImGuiTableColumnFlags_WidthStretch);
      for (const auto platform : all_platforms)
      {
         ImGui::PushID(static_cast<int>(platform));
         ImGui::TableNextRow();

         ImGui::TableNextColumn();
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(std::format("{}  {}", iconText(platformIcon(platform)), platformName(platform)).c_str());

         ImGui::TableNextColumn();
         ImGui::BeginDisabled(is_busy || !has_repository);
         if (iconButton(Icon::build, "Build"))
         {
            buildPlatform(platform);
         }
         ImGui::EndDisabled();

         ImGui::TableNextColumn();
         ImGui::BeginDisabled(is_busy);
         if (iconButton(Icon::play, "Start", ButtonRole::Primary))
         {
            startPlatform(platform);
         }
         ImGui::EndDisabled();

         ImGui::PopID();
      }
      ImGui::EndTable();
   }

   ImGui::BeginDisabled(!is_running);
   if (iconButton(Icon::stop, "Stop"))
   {
      _commands.stop();
   }
   ImGui::EndDisabled();

   drawStatusMessage(_status);

   drawRepositorySetting();
   drawEmulatorSetting();
}

void PlayPlugin::drawRepositorySetting()
{
   if (inputPath("Repository", _repository_text, {._purpose = FilePicker::Purpose::Folder}))
   {
      _settings._repository_directory = std::filesystem::path(_repository_text);
      if (isRepositoryDirectory(_settings._repository_directory))
      {
         savePlaySettings(_settings);
      }
   }

   if (!isRepositoryDirectory(_settings._repository_directory))
   {
      ImGui::PushStyleColor(ImGuiCol_Text, errorTextColour());
      ImGui::TextWrapped("Not the engine repository: it needs a CMakeLists.txt and a data directory.");
      ImGui::PopStyleColor();
   }
}

void PlayPlugin::drawEmulatorSetting()
{
   if (inputPath("Switch emulator", _emulator_executable_text, {._extension = ".exe"}))
   {
      _settings._emulator_executable = std::filesystem::path(_emulator_executable_text);
      savePlaySettings(_settings);
   }

   if (_emulator_executable_text.empty())
   {
      drawHint("Choose Ryujinx.exe to start the Switch build.");
   }
}

void PlayPlugin::drawGameSection()
{
   ImGui::SeparatorText("Windows Game");
   inputPath("Executable", _game_executable, {._extension = ".exe"});

   if (_game_executable.empty())
   {
      drawHint("No game next to the data directory. Build Windows or choose the game executable.");
   }

   drawDeploySetting();

   const auto is_busy = _commands.isRunning() || _deployment.valid();
   const auto has_repository = isRepositoryDirectory(_settings._repository_directory);

   ImGui::BeginDisabled(is_busy || !has_repository || _game_executable.empty() || _settings._deploy_directory.empty());
   if (iconButton(Icon::folder_sync, "Deploy"))
   {
      deployGame();
   }
   ImGui::EndDisabled();

   ImGui::SameLine();
   ImGui::BeginDisabled(is_busy || !has_repository);
   if (iconButton(Icon::package, "Package Release"))
   {
      packageRelease();
   }
   ImGui::EndDisabled();

   if (has_repository)
   {
      drawHint(
         std::format("Package Release builds the shipping game into {}.", windowsReleaseDirectory(_settings._repository_directory).string())
            .c_str()
      );
   }
}

void PlayPlugin::drawDeploySetting()
{
   if (inputPath("Deploy folder", _deploy_directory_text, {._purpose = FilePicker::Purpose::Folder}))
   {
      _settings._deploy_directory = std::filesystem::path(_deploy_directory_text);
      savePlaySettings(_settings);
   }
}

void PlayPlugin::deployGame()
{
   _log_lines.clear();
   addLogLine(std::format("> deploy {} and data to {}", _game_executable, _settings._deploy_directory.string()));
   _status = StatusMessage::information("Deploying...");

   // copying data is many files, so it runs in the background like a build
   _deployment = std::async(
      std::launch::async,
      [repository_directory = _settings._repository_directory,
       game_executable = std::filesystem::path(_game_executable),
       deploy_directory = _settings._deploy_directory]() { return ::deployGame(repository_directory, game_executable, deploy_directory); }
   );
}

void PlayPlugin::packageRelease()
{
   runCommands(Platform::Windows, Action::PackageRelease, windowsReleaseCommands(_settings._repository_directory));
}

void PlayPlugin::collectDeployment()
{
   if (!_deployment.valid() || (_deployment.wait_for(std::chrono::seconds(0)) != std::future_status::ready))
   {
      return;
   }

   const auto report = _deployment.get();
   reportCopy(report, "Deploy");

   // the deployed game runs with the deployed data, which is what a deploy is for
   if (report._is_complete)
   {
      _game_executable = (_settings._deploy_directory / std::filesystem::path(_game_executable).filename()).string();
   }
}

void PlayPlugin::reportCopy(const CopyReport& report, std::string_view action)
{
   for (const auto& message : report._messages)
   {
      addLogLine(message);
   }

   _status = report._is_complete ? StatusMessage::success(std::format("{} finished.", action))
                                 : StatusMessage::error(std::format("{} did not copy every file; the log shows which.", action));
}

void PlayPlugin::drawStartSection()
{
   ImGui::SeparatorText("Start");

   const auto has_level = (_selected_level_index >= 0) && (_selected_level_index < static_cast<int>(_level_names.size()));
   const auto selected_label = has_level ? levelLabel(_level_names[_selected_level_index]) : std::string{main_menu_label};

   if (ImGui::BeginCombo("Level", selected_label.c_str()))
   {
      if (ImGui::Selectable(main_menu_label, !has_level))
      {
         _selected_level_index = -1;
      }

      for (auto level_index = 0; level_index < static_cast<int>(_level_names.size()); level_index++)
      {
         ImGui::PushID(level_index);
         if (ImGui::Selectable(levelLabel(_level_names[level_index]).c_str(), level_index == _selected_level_index))
         {
            _selected_level_index = level_index;
         }
         ImGui::PopID();
      }
      ImGui::EndCombo();
   }

   ImGui::SameLine();
   if (iconOnlyButton("refresh levels", Icon::refresh, "Reload levels.json"))
   {
      _level_names = readLevelNames(_data_directory);
      _selected_level_index = -1;
   }

   ImGui::BeginDisabled(!has_level);
   ImGui::Checkbox("Start at checkpoint", &_is_checkpoint_set);
   ImGui::BeginDisabled(!_is_checkpoint_set);
   if (ImGui::InputInt("Checkpoint", &_checkpoint_index))
   {
      _checkpoint_index = std::max(_checkpoint_index, 0);
   }
   ImGui::EndDisabled();
   ImGui::EndDisabled();
}

void PlayPlugin::drawWindowSection()
{
   ImGui::SeparatorText("Window");
   ImGui::Checkbox("Windowed", &_is_windowed);
   ImGui::Checkbox("Window size", &_is_window_size_set);

   ImGui::BeginDisabled(!_is_window_size_set);
   if (ImGui::InputInt("Width", &_window_width))
   {
      _window_width = std::max(_window_width, minimum_window_width);
   }
   if (ImGui::InputInt("Height", &_window_height))
   {
      _window_height = std::max(_window_height, minimum_window_height);
   }
   ImGui::EndDisabled();

   drawHint("Level and window apply to the Windows and Linux game for this run only; the player's settings stay as they are.");
}

void PlayPlugin::drawLog()
{
   ImGui::SetNextItemWidth(filter_width);
   inputText("Filter", _log_filter);
   ImGui::SameLine();
   ImGui::Checkbox("Follow", &_is_following);
   ImGui::SameLine();
   if (iconButton(Icon::remove, "Clear"))
   {
      _log_lines.clear();
   }

   ImGui::BeginChild("game log", {0.0f, 0.0f}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
   if (_log_lines.empty())
   {
      drawEmptyState(Icon::play, "No Output Yet", "Build or start a platform; what it logs shows up here.");
   }

   ImGui::PushFont(workbenchFonts()._code);
   for (const auto& line : _log_lines)
   {
      if (!matchesFilter(line, _log_filter))
      {
         continue;
      }

      ImGui::PushStyleColor(ImGuiCol_Text, textColour(line._level));
      ImGui::TextUnformatted(line._text.c_str());
      ImGui::PopStyleColor();
   }
   ImGui::PopFont();

   // like tail -f: new lines keep the end in view, unless the log has been scrolled up to read
   // something; scrolling back down to the end follows again
   if (_is_following && (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()))
   {
      ImGui::SetScrollHereY(1.0f);
   }
   ImGui::EndChild();
}

void PlayPlugin::buildPlatform(Platform platform)
{
   runCommands(platform, Action::Build, buildCommands(platform, _settings._repository_directory));
}

void PlayPlugin::startPlatform(Platform platform)
{
   LaunchSetup launch_setup;
   if ((_selected_level_index >= 0) && (_selected_level_index < static_cast<int>(_level_names.size())))
   {
      launch_setup._level_name = _level_names[_selected_level_index];
      if (_is_checkpoint_set)
      {
         launch_setup._checkpoint_index = _checkpoint_index;
      }
   }

   if (_is_windowed)
   {
      launch_setup._fullscreen = false;
   }

   if (_is_window_size_set)
   {
      launch_setup._windowed_width = _window_width;
      launch_setup._windowed_height = _window_height;
   }

   const auto launch_configuration_file = writeLaunchConfigurationFile(launch_setup);
   if (!launch_configuration_file.has_value())
   {
      _status = StatusMessage::error(launch_configuration_file.error());
      return;
   }

   const auto command = startCommand(
      platform,
      {
         ._repository_directory = _settings._repository_directory,
         ._windows_executable = std::filesystem::path(_game_executable),
         ._emulator_executable = _settings._emulator_executable,
         ._launch_configuration_file = *launch_configuration_file,
      }
   );

   if (!command.has_value())
   {
      _status = StatusMessage::error(command.error());
      return;
   }

   _is_browser_opened = false;
   runCommands(platform, Action::Start, {*command});
}

void PlayPlugin::runCommands(Platform platform, Action action, std::vector<PlatformCommand> commands)
{
   _running_platform = platform;
   _running_action = action;
   _log_lines.clear();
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
         _status = StatusMessage::information("Building the shipping Windows game...");
         break;
   }
}

void PlayPlugin::collectOutput()
{
   collectDeployment();
   _commands.update();
   for (const auto& raw_line : _commands.takeOutputLines())
   {
      addLogLine(raw_line);

      // the server announces its address once it is about to listen, which is when the page can load
      const auto is_web_assembly_start = (_running_platform == Platform::WebAssembly) && (_running_action == Action::Start);
      if (is_web_assembly_start && !_is_browser_opened && (raw_line.find(webAssemblyAddress()) != std::string::npos))
      {
         openInBrowser(webAssemblyAddress());
         _is_browser_opened = true;
      }
   }

   const auto ending = _commands.takeEnding();
   if (ending.has_value())
   {
      finishCommands(*ending);
   }
}

void PlayPlugin::finishCommands(const CommandSequence::Ending& ending)
{
   if (!ending._start_error.empty())
   {
      _status =
         StatusMessage::error(std::format("Could not run a command for {}: {}", platformName(_running_platform), ending._start_error));
      return;
   }

   if (_running_action == Action::Start)
   {
      _status = describeGameEnding(_running_platform, ending._last_command);
      return;
   }

   _status = describeBuildEnding(_running_platform, ending._last_command);

   if (_running_action == Action::PackageRelease)
   {
      if (isSuccess(ending._last_command))
      {
         const auto release_directory = windowsReleaseDirectory(_settings._repository_directory);
         addLogLine(std::format("> collect the release in {}", release_directory.string()));
         reportCopy(collectFiles(windowsReleaseFiles(_settings._repository_directory), release_directory), "Package Release");
      }
      return;
   }

   // a fresh windows build is what the next windows start should run
   if ((_running_platform == Platform::Windows) && isSuccess(ending._last_command))
   {
      _game_executable = windowsBuildExecutable(_settings._repository_directory).string();
   }
}

void PlayPlugin::addLogLine(std::string_view raw_line)
{
   _log_lines.push_back(parseGameLogLine(raw_line));
   while (_log_lines.size() > maximum_log_lines)
   {
      _log_lines.pop_front();
   }
}
