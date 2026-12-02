#include "releaseplugin.h"

#include <format>
#include <iostream>

#include "imgui.h"

#include "commandline.h"
#include "icons.h"
#include "toolname.h"
#include "widgets.h"

namespace
{
constexpr auto page_width = 560.0f;

constexpr auto deploy_action = "deploy";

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
   return "Deploys the game to the folder it is run from, or packages the shipping game.";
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

int ReleasePlugin::runCommandLine(const CommandLine& command_line)
{
   const auto& actions = command_line.positionalArguments();
   if ((actions.size() != 1) || (actions.front() != deploy_action))
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   return deployFromCommandLine(command_line);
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
                "kept files do not change the exit code.\n";
}
