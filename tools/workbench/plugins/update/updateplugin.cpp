#include "updateplugin.h"

#include <format>
#include <iostream>

#include "imgui.h"

#include "commandline.h"
#include "gameupdate.h"
#include "icons.h"
#include "pathinput.h"
#include "theme.h"
#include "updatelist.h"

namespace
{
// the log of one update is a few dozen lines; this only guards against an endless stream
constexpr auto page_width = 560.0f;

constexpr auto progress_bar_width = -FLT_MIN;  // the full width of the column

enum ExitCode
{
   exit_code_update_failed = 2,
};

/// \brief why a directory cannot be updated, nothing when it can
std::optional<std::string> findDirectoryProblem(const std::filesystem::path& directory)
{
   if (directory.empty())
   {
      return "Choose the game directory, the one holding the game and its data directory.";
   }

   if (!std::filesystem::is_directory(directory))
   {
      return "This directory does not exist.";
   }

   // a checkout's game files are tracked sources, not an installation to overwrite
   if (std::filesystem::exists(directory / ".git"))
   {
      return "This is a source checkout; an update would overwrite files git tracks. Choose a game directory unpacked from a release.";
   }

   return std::nullopt;
}

std::string summarizeUpdateList(const std::filesystem::path& directory)
{
   const auto list_file = directory / update_list_file_name;
   if (!std::filesystem::exists(list_file))
   {
      return std::format("No {} here yet; the update installs what the build's own list names.", update_list_file_name);
   }

   const auto entries = readUpdateList(list_file);
   if (!entries.has_value())
   {
      return entries.error();
   }

   return std::format(
      "{} names {} files and directories to replace; everything else stays as it is.", update_list_file_name, entries->size()
   );
}

StatusMessage toStatusMessage(const UpdateOutcome& outcome)
{
   switch (outcome._kind)
   {
      case UpdateOutcome::Kind::Success:
         return StatusMessage::success(outcome._text);
      case UpdateOutcome::Kind::Cancelled:
         return StatusMessage::information(outcome._text);
      case UpdateOutcome::Kind::Failure:
         break;
   }

   return StatusMessage::error(outcome._text);
}

void drawHint(const std::string& text)
{
   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextWrapped("%s", text.c_str());
   ImGui::PopStyleColor();
}

UpdateOutcome checkLatestRelease(ProgressReport& report)
{
   report.beginStep("Finding the latest build");

   const auto release = findLatestRelease(report.stopToken());
   if (!release.has_value())
   {
      return {UpdateOutcome::Kind::Failure, std::format("The latest build could not be found: {}", release.error())};
   }

   return {UpdateOutcome::Kind::Success, std::format("The latest build is {}.", release->_version), *release};
}

UpdateOutcome updateToLatestRelease(const std::filesystem::path& game_directory, ProgressReport& report)
{
   const auto game_update = updateGameDirectory(game_directory, report);
   if (!game_update.has_value())
   {
      if (report.isStopRequested())
      {
         return {UpdateOutcome::Kind::Cancelled, "The update was cancelled; nothing was changed."};
      }

      report.addLine(game_update.error(), LogLine::Level::Error);
      return {UpdateOutcome::Kind::Failure, std::format("The update failed: {}", game_update.error())};
   }

   const auto restart_hint =
      game_update->_replacement._has_replaced_running_executable ? " Restart the workbench to use its new version." : "";
   return {
      UpdateOutcome::Kind::Success,
      std::format("Updated to build {}.{}", game_update->_release._version, restart_hint),
      game_update->_release,
   };
}
}  // namespace

UpdatePlugin::UpdatePlugin(OutputLog& output) : _output(output), _game_directory_text(gameDirectory().string())
{
   inspectGameDirectory();
}

std::string_view UpdatePlugin::commandName() const
{
   return "update";
}

std::string_view UpdatePlugin::title() const
{
   return "Update";
}

std::string_view UpdatePlugin::category() const
{
   return "ship";
}

std::string_view UpdatePlugin::description() const
{
   return "Updates the game directory to the latest build, keeping levels you changed and a backup of everything it replaces.";
}

char16_t UpdatePlugin::icon() const
{
   return Icon::download;
}

void UpdatePlugin::drawUi()
{
   if (!_is_release_check_started)
   {
      _is_release_check_started = true;
      _task.start(checkLatestRelease);
   }

   collectTaskOutput();
   ImGui::BeginChild("update", {page_width, 0.0f});
   drawGameDirectorySection();
   drawLatestBuildSection();
   drawUpdateSection();
   ImGui::EndChild();
}

void UpdatePlugin::drawGameDirectorySection()
{
   ImGui::SeparatorText("Game Directory");

   ImGui::BeginDisabled(_task.isRunning());
   if (inputPath("Directory", _game_directory_text, {._purpose = FilePicker::Purpose::Folder}))
   {
      inspectGameDirectory();
   }
   ImGui::EndDisabled();

   if (_directory_problem.has_value())
   {
      ImGui::PushStyleColor(ImGuiCol_Text, errorTextColour());
      ImGui::TextWrapped("%s", _directory_problem->c_str());
      ImGui::PopStyleColor();
      return;
   }

   drawHint(_update_list_summary);
}

void UpdatePlugin::drawLatestBuildSection()
{
   ImGui::SeparatorText("Latest Build");

   if (_latest_release.has_value())
   {
      ImGui::Text("Version %s", _latest_release->_version.c_str());
      ImGui::Text("Built %s", formatBuildTime(_latest_release->_finished_time).c_str());
      drawHint(_latest_release->_commit_message);
   }
   else
   {
      drawHint(_task.isRunning() ? "Asking the build server..." : "Not known yet.");
   }

   ImGui::BeginDisabled(_task.isRunning());
   if (iconButton(Icon::refresh, "Check Again"))
   {
      _task.start(checkLatestRelease);
   }
   ImGui::EndDisabled();
}

void UpdatePlugin::drawUpdateSection()
{
   ImGui::SeparatorText("Update");

   const auto is_running = _task.isRunning();
   ImGui::BeginDisabled(is_running || _directory_problem.has_value());
   if (iconButton(Icon::download, "Update", ButtonRole::Primary))
   {
      _output.beginSection(std::format("update {}", _game_directory_text));
      _status = StatusMessage::information("Updating...");
      _task.start([game_directory = std::filesystem::path(_game_directory_text)](ProgressReport& report)
                  { return updateToLatestRelease(game_directory, report); });
   }
   ImGui::EndDisabled();

   ImGui::SameLine();
   ImGui::BeginDisabled(!is_running);
   if (iconButton(Icon::cancel, "Cancel"))
   {
      _task.requestStop();
   }
   ImGui::EndDisabled();

   if (is_running)
   {
      const auto progress = _task.progress();
      ImGui::ProgressBar(progress._fraction, {progress_bar_width, 0.0f}, progress._step.c_str());
   }

   drawStatusMessage(_status);
   drawHint("The replaced files and directories are kept in backups\\backup-<date> in the game directory.");
}

void UpdatePlugin::collectTaskOutput()
{
   for (const auto& line : _task.takeLines())
   {
      _output.add(line._text, line._level);
   }

   const auto outcome = _task.takeResult();
   if (outcome.has_value())
   {
      if (outcome->_release.has_value())
      {
         _latest_release = outcome->_release;
      }

      _status = toStatusMessage(*outcome);
      if (_status._kind == StatusMessage::Kind::Error)
      {
         _output.requestAttention();
      }

      // the update replaced the list, so what it says may have changed
      inspectGameDirectory();
   }
}

void UpdatePlugin::inspectGameDirectory()
{
   const std::filesystem::path game_directory{_game_directory_text};
   _directory_problem = findDirectoryProblem(game_directory);
   _update_list_summary = _directory_problem.has_value() ? std::string{} : summarizeUpdateList(game_directory);
}

int UpdatePlugin::runCommandLine(const CommandLine& command_line)
{
   const auto directory_option = command_line.optionValue("directory", "d");
   const auto game_directory = directory_option.has_value() ? std::filesystem::path{*directory_option} : gameDirectory();

   const auto problem = findDirectoryProblem(game_directory);
   if (problem.has_value())
   {
      std::cerr << "[!] " << *problem << " (" << game_directory.string() << ")\n";
      return exit_code_bad_arguments;
   }

   ConsoleProgressReport report;
   const auto game_update = updateGameDirectory(game_directory, report);
   if (!game_update.has_value())
   {
      std::cerr << "[!] the update failed: " << game_update.error() << "\n";
      return exit_code_update_failed;
   }

   std::cout << "updated " << game_directory.string() << " to build " << game_update->_release._version << "\n";
   return exit_code_success;
}

void UpdatePlugin::printUsage() const
{
   std::cout << "usage: workbench update [--directory=<game directory>]\n"
                "\n"
                "downloads the latest successful build of the main branch and replaces the files and\n"
                "directories update_list.json names. everything replaced moves to backups/backup-<date>\n"
                "first; levels and other files the list leaves out stay as they are.\n"
                "\n"
                "options:\n"
                "  -d, --directory <dir>   the game directory to update\n"
                "                          (default: the one holding data, searched from the current directory up)\n";
}
