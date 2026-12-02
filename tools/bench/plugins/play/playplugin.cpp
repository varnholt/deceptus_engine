#include "playplugin.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <iostream>
#include <thread>

#include "imgui.h"

#include "commandline.h"
#include "executablefile.h"
#include "icons.h"
#include "levellist.h"
#include "nativebuild.h"
#include "numberparsing.h"
#include "theme.h"
#include "toolname.h"
#include "widgets.h"

namespace
{
// the game refuses windows smaller than its 640x360 view
constexpr auto minimum_window_width = 640;
constexpr auto minimum_window_height = 360;

constexpr auto page_width = 520.0f;

// the game could not be started at all, as opposed to the game's own exit codes
constexpr auto exit_code_game_not_started = 3;

// how often the command line looks for the game's output; it only prints, so a few frames are fine
constexpr auto output_poll_interval = std::chrono::milliseconds(50);

std::filesystem::path pathFromUtf8(const std::string& text)
{
   return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

/// \brief prints what the game writes and keeps how it ended, for a start from the command line
class ConsoleGameObserver : public GameObserver
{
public:
   void onOutputLine(std::string_view raw_line) override
   {
      std::cout << raw_line << "\n";
   }

   void onGameEnded(const CommandSequence::Ending& ending) override
   {
      _ending = ending;
   }

   [[nodiscard]] const std::optional<CommandSequence::Ending>& ending() const
   {
      return _ending;
   }

private:
   std::optional<CommandSequence::Ending> _ending;
};
}  // namespace

PlayPlugin::PlayPlugin(GameSession& session) : _session(session)
{
}

std::string_view PlayPlugin::commandName() const
{
   return "play";
}

std::string_view PlayPlugin::title() const
{
   return "Run Setup";
}

std::string_view PlayPlugin::category() const
{
   return "run";
}

std::string_view PlayPlugin::description() const
{
   return "How the toolbar's Play starts the game, and every platform to build or start.";
}

char16_t PlayPlugin::icon() const
{
   return Icon::play;
}

void PlayPlugin::drawUi()
{
   ImGui::BeginChild("run setup", {page_width, 0.0f});
   drawPlatformSection();
   drawLevelSection();
   drawWindowSection();
   ImGui::EndChild();
}

void PlayPlugin::drawPlatformSection()
{
   ImGui::SeparatorText("Platforms");

   const auto is_busy = _session.isBusy();

   if (ImGui::BeginTable("platforms", 3, ImGuiTableFlags_SizingFixedFit))
   {
      ImGui::TableSetupColumn("platform", ImGuiTableColumnFlags_WidthStretch);
      for (const auto platform : availablePlatforms())
      {
         ImGui::PushID(static_cast<int>(platform));
         ImGui::TableNextRow();

         ImGui::TableNextColumn();
         ImGui::AlignTextToFramePadding();
         ImGui::TextUnformatted(std::format("{}  {}", iconText(platformIcon(platform)), platformName(platform)).c_str());

         ImGui::TableNextColumn();
         ImGui::BeginDisabled(is_busy || !_session.hasRepository());
         if (iconButton(Icon::build, "Build"))
         {
            _session.build(platform);
         }
         ImGui::EndDisabled();

         ImGui::TableNextColumn();
         ImGui::BeginDisabled(is_busy);
         if (iconButton(Icon::play, "Start", ButtonRole::Primary))
         {
            _session.start(platform);
         }
         ImGui::EndDisabled();

         ImGui::PopID();
      }
      ImGui::EndTable();
   }

   if (!_session.hasRepository())
   {
      drawHint("Set the engine repository in Settings to build.");
   }

   drawHint(
      std::format("The {0} game is the executable set in Settings, or the last {0} build or deploy.", platformName(nativePlatform()))
   );
}

void PlayPlugin::drawLevelSection()
{
   ImGui::SeparatorText("Level");
   drawHint("The level and checkpoint to start in are chosen in the toolbar.");
   if (iconButton(Icon::refresh, "Reload levels.json"))
   {
      _session.reloadLevelNames();
   }
}

void PlayPlugin::drawWindowSection()
{
   auto& choices = _session.launchChoices();

   ImGui::SeparatorText("Window");
   ImGui::Checkbox("Windowed", &choices._is_windowed);
   ImGui::Checkbox("Window size", &choices._is_window_size_set);

   ImGui::BeginDisabled(!choices._is_window_size_set);
   if (ImGui::InputInt("Width", &choices._window_width))
   {
      choices._window_width = std::max(choices._window_width, minimum_window_width);
   }
   if (ImGui::InputInt("Height", &choices._window_height))
   {
      choices._window_height = std::max(choices._window_height, minimum_window_height);
   }
   ImGui::EndDisabled();

   ImGui::Checkbox("Skip the splash screen", &choices._is_splash_screen_skipped);

   drawHint("These apply to the desktop game for this run only; the player's settings stay as they are.");
}

int PlayPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto map_argument = command_line.optionValue("map", "m");
   if (!map_argument.has_value())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   const auto map_file = std::filesystem::absolute(pathFromUtf8(*map_argument));
   const auto level = findLevelOfMap(_session.dataDirectory(), map_file);
   if (!level.has_value())
   {
      std::cerr << std::format(
         "[!] no level in {} plays {}\n", (_session.dataDirectory() / "config" / "levels.json").string(), map_file.string()
      );
      return exit_code_bad_arguments;
   }

   auto launch_setup = _session.launchSetup();
   launch_setup._level_name = level->_level_name;
   launch_setup._checkpoint_index.reset();
   if (const auto checkpoint = command_line.optionValue("checkpoint", "c"); checkpoint.has_value())
   {
      const auto checkpoint_index = parseNumber<int32_t>(*checkpoint);
      if (!checkpoint_index.has_value() || (*checkpoint_index < 0))
      {
         std::cerr << std::format("[!] the checkpoint {} is not a number from 0 on\n", *checkpoint);
         return exit_code_bad_arguments;
      }
      launch_setup._checkpoint_index = *checkpoint_index;
   }

   _session.gameExecutable() = commandLineGameExecutable(command_line).string();

   std::cout << std::format("level: {}\n", level->_level_name);
   if (!level->_is_same_file)
   {
      std::cout << "the map is another copy of the level's map; the game plays its own copy\n";
   }
   std::cout << std::format("game: {}\n", _session.gameExecutable());

   if (command_line.hasOption("dry-run", "n"))
   {
      std::cout << std::format("launch configuration:\n{}\n", serializeLaunchSetup(launch_setup));
      return exit_code_success;
   }

   return runGame(launch_setup);
}

std::filesystem::path PlayPlugin::commandLineGameExecutable(const CommandLine& command_line)
{
   if (const auto executable = command_line.optionValue("executable", "e"); executable.has_value())
   {
      return pathFromUtf8(*executable);
   }

   // the game next to the data directory the tool found, as in the window
   if (!_session.gameExecutable().empty())
   {
      return _session.gameExecutable();
   }

   // the window remembers the last build or deploy only while it runs; without it the deployed game is
   // the one that is played, and a build in the repository the last resort
   const auto deployed_game = _session.settings()._deploy_directory / executableFileName(game_target_name);
   if (!_session.settings()._deploy_directory.empty() && std::filesystem::is_regular_file(deployed_game))
   {
      return deployed_game;
   }

   return nativeBuildExecutable(_session.settings()._repository_directory);
}

int PlayPlugin::runGame(const LaunchSetup& launch_setup)
{
   ConsoleGameObserver observer;
   if (const auto started = _session.startObserved(nativePlatform(), launch_setup, observer); !started)
   {
      std::cerr << std::format("[!] could not start the game: {}\n", started.error());
      return exit_code_game_not_started;
   }

   while (!observer.ending().has_value())
   {
      std::this_thread::sleep_for(output_poll_interval);
      _session.update();
   }

   const auto& ending = *observer.ending();
   if (!ending._start_error.empty())
   {
      std::cerr << std::format("[!] could not start the game: {}\n", ending._start_error);
      return exit_code_game_not_started;
   }

   return static_cast<int>(ending._last_command._exit_code);
}

void PlayPlugin::printUsage() const
{
   std::cout << "usage: " << tool_name
             << " play --map=<map.tmx> [--checkpoint=<index>] [--executable=<game>] [--dry-run]\n"
                "\n"
                "starts the native game in the level of data/config/levels.json that plays the map, like the\n"
                "toolbar's play, prints what the game writes and exits with the game's exit code. a map in\n"
                "another checkout, such as the artists' repository, starts the level whose map has its file\n"
                "name. the game is the one next to the data directory, else the one in the deploy folder set\n"
                "in settings, else the repository's native build. --dry-run prints the level and the launch\n"
                "configuration without starting the game. exit code 1 when no level plays the map, 3 when the\n"
                "game could not be started.\n";
}
