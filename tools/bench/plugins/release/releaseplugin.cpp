#include "releaseplugin.h"

#include <chrono>
#include <format>
#include <iostream>
#include <thread>

#include "imgui.h"

#include "commandline.h"
#include "icons.h"
#include "steamdeck.h"
#include "textinput.h"
#include "toolname.h"
#include "widgets.h"

namespace
{
constexpr auto page_width = 560.0f;

constexpr auto deploy_action = "deploy";
constexpr auto steam_deck_action = "steamdeck";

// the command line waits for the steam deck install in steps this long
constexpr auto command_poll_interval = std::chrono::milliseconds(100);

// some files could not be copied, typically because the game or the tool is running
constexpr auto exit_code_incomplete_copy = 2;
}  // namespace

ReleasePlugin::ReleasePlugin(GameSession& session) : _session(session)
{
}

std::string_view ReleasePlugin::commandName() const
{
   return "release";
}

std::string_view ReleasePlugin::title() const
{
   return "Release";
}

std::string_view ReleasePlugin::category() const
{
   return "ship";
}

std::string_view ReleasePlugin::description() const
{
   return "Deploys the game to the folder it is run from, packages the shipping game, or installs it on a Steam Deck.";
}

char16_t ReleasePlugin::icon() const
{
   return Icon::package;
}

void ReleasePlugin::drawUi()
{
   ImGui::BeginChild("release", {page_width, 0.0f});
   drawDeploySection();
   drawCopyBackSection();
   drawPackageSection();
   drawSteamDeckSection();
   ImGui::Spacing();
   drawStatusMessage(_session.status());
   ImGui::EndChild();
}

void ReleasePlugin::drawDeploySection()
{
   ImGui::SeparatorText("Deploy");

   const auto& deploy_directory = _session.settings()._deploy_directory;
   drawHint(
      "Copies the repository's data and the game with the libraries, symbols and this tool its build put next to it "
      "into the deploy folder. Only missing or changed files are copied."
   );

   if (deploy_directory.empty())
   {
      drawHint("Set the deploy folder in Settings first.");
   }
   else
   {
      drawHint(std::format("{} to {}", _session.gameExecutable(), deploy_directory.string()));
   }

   const auto can_deploy =
      !_session.isBusy() && _session.hasRepository() && !_session.gameExecutable().empty() && !deploy_directory.empty();
   ImGui::Checkbox("Overwrite newer files", &_is_overwriting_newer);
   drawHint(
      "The game saves tuning such as data/config/camera.json into the deploy folder. A deploy keeps a data file that is "
      "newer there and differs from the repository's, unless this is on."
   );

   ImGui::BeginDisabled(!can_deploy);
   if (iconButton(Icon::folder_sync, "Deploy", ButtonRole::Primary))
   {
      _session.deploy(_is_overwriting_newer ? NewerFilePolicy::Overwrite : NewerFilePolicy::Keep);
   }
   ImGui::EndDisabled();
}

void ReleasePlugin::drawCopyBackSection()
{
   ImGui::SeparatorText("Copy Back to Repository");
   drawHint(
      "Data files the game saved in the deploy folder, newer than the repository's: what the last deploy kept, or what "
      "Find finds in the deploy folder's data/config. Copy them back to commit them."
   );

   const auto& settings = _session.settings();
   const auto can_find = !_session.isBusy() && _session.hasRepository() && !settings._deploy_directory.empty();
   ImGui::BeginDisabled(!can_find);
   if (iconButton(Icon::search, "Find"))
   {
      _session.findNewerDeployedFiles();
   }
   ImGui::EndDisabled();

   const auto& newer_files = _session.newerDeployedFiles();
   ImGui::SameLine();
   ImGui::BeginDisabled(_session.isBusy() || newer_files.empty());
   if (iconButton(Icon::download, "Copy Back to Repository"))
   {
      _session.copyNewerFilesToRepository();
   }
   ImGui::EndDisabled();

   for (const auto& file : newer_files)
   {
      ImGui::BulletText("%s", file._deployed_file.string().c_str());
      ImGui::SetItemTooltip("Copies to %s", file._repository_file.string().c_str());
   }
}

void ReleasePlugin::drawPackageSection()
{
   ImGui::SeparatorText("Package Release");

   if (!_session.hasRepository())
   {
      drawHint("Set the engine repository in Settings first.");
   }
   else
   {
      drawHint(
         std::format(
            "Builds the shipping game, without the development instrumentation and with its data packed into data.pak, "
            "and collects it in {}.",
            releaseDirectory(_session.settings()._repository_directory).string()
         )
      );
   }

   ImGui::BeginDisabled(_session.isBusy() || !_session.hasRepository());
   if (iconButton(Icon::package, "Package Release"))
   {
      _session.packageRelease();
   }
   ImGui::EndDisabled();
}

void ReleasePlugin::drawSteamDeckSection()
{
   ImGui::SeparatorText("Steam Deck");
   drawHint(
      "Installs the latest Linux build of the release on a Steam Deck, in ~/Games/Deceptus, and adds it to Steam's "
      "library with its artwork. The Deck downloads the build itself. It needs ssh: in Desktop Mode's Konsole, set a "
      "password with passwd, then run sudo systemctl enable --now sshd."
   );

   auto& settings = _session.settings();
   auto is_edited = inputText("Address", settings._steam_deck_host);
   is_edited |= inputText("User", settings._steam_deck_user);
   is_edited |= inputText("Password", settings._steam_deck_password, ImGuiInputTextFlags_Password);
   if (is_edited)
   {
      _session.saveSettings();
   }
   drawHint("Leave the password empty to log in with your ssh key. A password is kept in the tool's settings file.");

   ImGui::Checkbox("Close the game if it runs on the Deck", &_is_running_game_closed);
   drawHint("Steam closes and starts again once, when the game is first added to its library.");

   const auto can_install = !_session.isBusy() && !settings._steam_deck_host.empty() && !settings._steam_deck_user.empty();
   ImGui::BeginDisabled(!can_install);
   if (iconButton(Icon::game_controller, "Install on Steam Deck"))
   {
      _session.installOnSteamDeck(_is_running_game_closed);
   }
   ImGui::EndDisabled();
}

int ReleasePlugin::runCommandLine(const CommandLine& command_line)
{
   const auto& actions = command_line.positionalArguments();
   if (actions.size() != 1)
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   if (actions.front() == deploy_action)
   {
      return deployFromCommandLine(command_line);
   }

   if (actions.front() == steam_deck_action)
   {
      return installOnSteamDeckFromCommandLine(command_line);
   }

   printUsage();
   return exit_code_bad_arguments;
}

int ReleasePlugin::deployFromCommandLine(const CommandLine& command_line)
{
   const auto game_executable = command_line.optionValue("executable", "e");
   const auto deploy_directory = command_line.optionValue("to", "t");
   const auto& settings = _session.settings();

   // an ide's deploy step names its own build; the folder falls back to the one set on the page
   const auto target_directory = deploy_directory.has_value() ? std::filesystem::path(*deploy_directory) : settings._deploy_directory;
   if (!game_executable.has_value() || target_directory.empty())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   if (!_session.hasRepository())
   {
      std::cerr << "[!] the engine repository is not set; set it on the settings page or run from the repository\n";
      return exit_code_bad_arguments;
   }

   const auto newer_file_policy = command_line.hasOption("overwrite", "o") ? NewerFilePolicy::Overwrite : NewerFilePolicy::Keep;
   const auto report =
      deployGame(settings._repository_directory, std::filesystem::path(*game_executable), target_directory, newer_file_policy);
   for (const auto& message : report._messages)
   {
      std::cout << message << "\n";
   }

   // files the game saved and the deploy kept are not a failure, so an ide's build step goes on
   return report._is_complete ? exit_code_success : exit_code_incomplete_copy;
}

int ReleasePlugin::installOnSteamDeckFromCommandLine(const CommandLine& command_line)
{
   const auto& settings = _session.settings();
   if (settings._steam_deck_host.empty() || settings._steam_deck_user.empty())
   {
      std::cerr << "[!] the steam deck's address and user are not set; set them on the release page\n";
      return exit_code_bad_arguments;
   }

   const SteamDeckLogin login{
      ._host = settings._steam_deck_host,
      ._user = settings._steam_deck_user,
      ._password = settings._steam_deck_password,
   };

   ChildProcess process;
   const auto command = steamDeckInstallCommand(login, command_line.hasOption("close-game", "c"));
   if (const auto started = process.start(command._start); !started.has_value())
   {
      std::cerr << "[!] ssh could not be started: " << started.error() << "\n";
      return exit_code_bad_arguments;
   }

   while (true)
   {
      for (const auto& line : process.takeOutputLines())
      {
         std::cout << line << "\n";
      }

      if (const auto ending = process.takeEnding(); ending.has_value())
      {
         for (const auto& line : process.takeOutputLines())
         {
            std::cout << line << "\n";
         }

         if (const auto reason = describeSteamDeckExitCode(ending->_exit_code); reason.has_value())
         {
            std::cerr << "[!] " << *reason << "\n";
         }
         return static_cast<int>(ending->_exit_code);
      }

      std::this_thread::sleep_for(command_poll_interval);
   }
}

void ReleasePlugin::printUsage() const
{
   std::cout << "usage: " << tool_name
             << " release deploy --executable=<game executable> [--to=<deploy folder>] [--overwrite]\n"
                "\n"
                "copies the repository's data and the game with the libraries, symbols and this tool its build\n"
                "put next to it into the deploy folder; only missing or changed files are copied. without --to,\n"
                "the deploy folder set on the release page is used. a data file the game saved in the deploy\n"
                "folder, newer than the repository's and different, is kept with a warning unless --overwrite\n"
                "is given. exit code 2 when a file could not be copied, e.g. because the game is running;\n"
                "kept files do not change the exit code.\n"
                "\n"
             << "usage: " << tool_name
             << " release steamdeck [--close-game]\n"
                "\n"
                "installs the latest linux build of the release on the steam deck set on the release page and\n"
                "adds it to steam's library. --close-game closes the game if it runs on the deck; otherwise the\n"
                "install stops then. the exit code is ssh's: 255 when it cannot reach the deck or log in.\n";
}
