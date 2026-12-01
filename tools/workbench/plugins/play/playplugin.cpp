#include "playplugin.h"

#include <algorithm>
#include <format>

#include "imgui.h"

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

StatusMessage describeEnding(const ChildProcess::Ending& ending)
{
   if (ending._was_stopped)
   {
      return StatusMessage::information("The game was stopped.");
   }

   if (ending._is_crash)
   {
      return StatusMessage::error(std::format("The game crashed with exception code 0x{:08X}.", ending._exit_code));
   }

   if (ending._exit_code != 0)
   {
      return StatusMessage::error(std::format("The game ended with exit code {}.", ending._exit_code));
   }

   return StatusMessage::success("The game ended normally.");
}
}  // namespace

PlayPlugin::PlayPlugin()
    : _data_directory(findDataDirectory().value_or(std::filesystem::absolute("data"))),
      _window_width(default_window_width),
      _window_height(default_window_height)
{
   _level_names = readLevelNames(_data_directory);

   const auto game_executable = findGameExecutable(_data_directory);
   if (game_executable.has_value())
   {
      _game_executable = *game_executable;
      _executable_picker.showFile(*game_executable);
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
   return "Starts the game in a chosen level and window and shows what it logs.";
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
   drawGameSection();
   drawStartSection();
   drawWindowSection();

   ImGui::Separator();
   const auto is_running = _game.isRunning();

   ImGui::BeginDisabled(is_running || _game_executable.empty());
   if (iconButton(Icon::play, "Play", ButtonRole::Primary))
   {
      startGame();
   }
   ImGui::EndDisabled();

   ImGui::SameLine();
   ImGui::BeginDisabled(!is_running);
   if (iconButton(Icon::stop, "Stop"))
   {
      _game.stop();
   }
   ImGui::EndDisabled();

   drawStatusMessage(_status);
}

void PlayPlugin::drawGameSection()
{
   ImGui::SeparatorText("Game");

   if (_game_executable.empty())
   {
      ImGui::TextWrapped("No game next to %s. Pick the game executable.", _data_directory.string().c_str());
   }
   else
   {
      ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
      ImGui::TextWrapped("%s", _game_executable.string().c_str());
      ImGui::PopStyleColor();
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

   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextWrapped("These apply to this run only; the player's settings stay as they are.");
   ImGui::PopStyleColor();
}

void PlayPlugin::drawLog()
{
   ImGui::SetNextItemWidth(filter_width);
   inputText("Filter", _log_filter);
   ImGui::SameLine();
   ImGui::Checkbox("Auto-scroll", &_is_auto_scrolling);
   ImGui::SameLine();
   if (iconButton(Icon::remove, "Clear"))
   {
      _log_lines.clear();
   }

   ImGui::BeginChild("game log", {0.0f, 0.0f}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
   if (_log_lines.empty())
   {
      drawEmptyState(Icon::play, "No Output Yet", "Press Play to start the game; what it logs shows up here.");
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

   if (_is_auto_scrolling)
   {
      ImGui::SetScrollHereY(1.0f);
   }
   ImGui::EndChild();
}

void PlayPlugin::startGame()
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

   const auto started = _game.start({
      ._executable = _game_executable,
      ._working_directory = _game_executable.parent_path(),
      ._additional_environment = {{launch_configuration_variable, launch_configuration_file->string()}},
   });

   if (!started.has_value())
   {
      _status = StatusMessage::error("Could not start the game: " + started.error());
      return;
   }

   _log_lines.clear();
   _status = StatusMessage::information("Running with " + launch_configuration_file->string());
}

void PlayPlugin::collectOutput()
{
   for (const auto& raw_line : _game.takeOutputLines())
   {
      addLogLine(raw_line);
   }

   const auto ending = _game.takeEnding();
   if (ending.has_value())
   {
      _status = describeEnding(*ending);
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
