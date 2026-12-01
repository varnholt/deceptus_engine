#include "playplugin.h"

#include <algorithm>
#include <format>

#include "imgui.h"

#include "browser.h"
#include "directorysearch.h"
#include "icons.h"
#include "launchsetup.h"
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
      _game_executable = *game_executable;
      _executable_picker.showFile(*game_executable);
   }

   if (_settings._repository_directory.empty())
   {
      _settings._repository_directory = defaultRepositoryDirectory(_data_directory);
   }
   _repository_text = _settings._repository_directory.string();

   if (!_settings._emulator_executable.empty())
   {
      _emulator_picker.showFile(_settings._emulator_executable);
   }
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
         ImGui::BeginDisabled(is_running || !has_repository);
         if (iconButton(Icon::build, "Build"))
         {
            buildPlatform(platform);
         }
         ImGui::EndDisabled();

         ImGui::TableNextColumn();
         ImGui::BeginDisabled(is_running);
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
   if (inputText("Repository", _repository_text))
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
   if (ImGui::CollapsingHeader("Switch Emulator"))
   {
      drawHint(
         _settings._emulator_executable.empty() ? "Pick Ryujinx.exe to start the Switch build."
                                                : _settings._emulator_executable.string().c_str()
      );
      if (const auto chosen_file = _emulator_picker.draw())
      {
         _settings._emulator_executable = *chosen_file;
         savePlaySettings(_settings);
      }
   }
}

void PlayPlugin::drawGameSection()
{
   ImGui::SeparatorText("Windows Game");

   if (_game_executable.empty())
   {
      ImGui::TextWrapped("No game next to %s. Build Windows or pick the game executable.", _data_directory.string().c_str());
   }
   else
   {
      drawHint(_game_executable.string().c_str());
   }

   if (ImGui::CollapsingHeader("Other Executable"))
   {
      if (const auto chosen_file = _executable_picker.draw())
      {
         _game_executable = *chosen_file;
      }
   }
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
         ._windows_executable = _game_executable,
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

   const auto verb = (action == Action::Build) ? "Building" : "Running";
   _status = StatusMessage::information(std::format("{} {}...", verb, platformName(platform)));
}

void PlayPlugin::collectOutput()
{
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

   // a fresh windows build is what the next windows start should run
   if ((_running_platform == Platform::Windows) && isSuccess(ending._last_command))
   {
      _game_executable = windowsBuildExecutable(_settings._repository_directory);
      _executable_picker.showFile(_game_executable);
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
