#include "updateplugin.h"

#include <format>
#include <iostream>

#include "imgui.h"

#include "commandline.h"
#include "icons.h"
#include "pathinput.h"
#include "sidebarlayout.h"
#include "theme.h"
#include "updatelist.h"

namespace
{
// the log of one update is a few dozen lines; this only guards against an endless stream
constexpr auto maximum_log_lines = 5000u;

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

ImVec4 textColour(UpdateLogLine::Level level)
{
   switch (level)
   {
      case UpdateLogLine::Level::Warning:
         return warningTextColour();
      case UpdateLogLine::Level::Error:
         return errorTextColour();
      case UpdateLogLine::Level::Information:
         break;
   }

   return ImGui::GetStyleColorVec4(ImGuiCol_Text);
}

StatusMessage toStatusMessage(const UpdateJob::Outcome& outcome)
{
   switch (outcome._kind)
   {
      case UpdateJob::Outcome::Kind::Success:
         return StatusMessage::success(outcome._text);
      case UpdateJob::Outcome::Kind::Cancelled:
         return StatusMessage::information(outcome._text);
      case UpdateJob::Outcome::Kind::Failure:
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

/// \brief prints what an update does on the console
class ConsoleObserver : public UpdateObserver
{
public:
   void beginStep(std::string_view step) override
   {
      std::cout << step << "...\n";
   }

   void setStepProgress(float /*fraction*/) override
   {
   }

   void log(UpdateLogLine line) override
   {
      auto& stream = (line._level == UpdateLogLine::Level::Information) ? std::cout : std::cerr;
      stream << "  " << line._text << "\n";
   }
};
}  // namespace

UpdatePlugin::UpdatePlugin() : _game_directory_text(gameDirectory().string())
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
   return "game setup";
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
      _job.startReleaseCheck();
   }

   collectJobOutput();
   drawSidebarLayout(default_sidebar_width, 0.0f, [this]() { drawSettings(); }, [this]() { drawLog(); });
}

void UpdatePlugin::drawSettings()
{
   drawGameDirectorySection();
   drawLatestBuildSection();
   drawUpdateSection();
}

void UpdatePlugin::drawGameDirectorySection()
{
   ImGui::SeparatorText("Game Directory");

   ImGui::BeginDisabled(_job.isRunning());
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

   const auto release = _job.latestRelease();
   if (release.has_value())
   {
      ImGui::Text("Version %s", release->_version.c_str());
      ImGui::Text("Built %s", formatBuildTime(release->_finished_time).c_str());
      drawHint(release->_commit_message);
   }
   else
   {
      drawHint(_job.isRunning() ? "Asking the build server..." : "Not known yet.");
   }

   ImGui::BeginDisabled(_job.isRunning());
   if (iconButton(Icon::refresh, "Check Again"))
   {
      _job.startReleaseCheck();
   }
   ImGui::EndDisabled();
}

void UpdatePlugin::drawUpdateSection()
{
   ImGui::SeparatorText("Update");

   const auto is_running = _job.isRunning();
   ImGui::BeginDisabled(is_running || _directory_problem.has_value());
   if (iconButton(Icon::download, "Update", ButtonRole::Primary))
   {
      _log_lines.clear();
      _status = StatusMessage::information("Updating...");
      _job.startUpdate(std::filesystem::path(_game_directory_text));
   }
   ImGui::EndDisabled();

   ImGui::SameLine();
   ImGui::BeginDisabled(!is_running);
   if (iconButton(Icon::cancel, "Cancel"))
   {
      _job.cancel();
   }
   ImGui::EndDisabled();

   if (is_running)
   {
      const auto progress = _job.progress();
      ImGui::ProgressBar(progress._fraction, {progress_bar_width, 0.0f}, progress._step.c_str());
   }

   drawStatusMessage(_status);
   drawHint("The replaced files and directories are kept in backups\\backup-<date> in the game directory.");
}

void UpdatePlugin::drawLog()
{
   ImGui::Checkbox("Follow", &_is_following);
   ImGui::SameLine();
   if (iconButton(Icon::remove, "Clear"))
   {
      _log_lines.clear();
   }

   ImGui::BeginChild("update log", {0.0f, 0.0f}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
   if (_log_lines.empty())
   {
      drawEmptyState(Icon::download, "Nothing Updated Yet", "Press Update; what it downloads and replaces shows up here.");
   }

   ImGui::PushFont(workbenchFonts()._code);
   for (const auto& line : _log_lines)
   {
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

void UpdatePlugin::collectJobOutput()
{
   for (auto& line : _job.takeLogLines())
   {
      addLogLine(std::move(line));
   }

   const auto outcome = _job.takeOutcome();
   if (outcome.has_value())
   {
      _status = toStatusMessage(*outcome);

      // the update replaced the list, so what it says may have changed
      inspectGameDirectory();
   }
}

void UpdatePlugin::addLogLine(UpdateLogLine line)
{
   _log_lines.push_back(std::move(line));
   while (_log_lines.size() > maximum_log_lines)
   {
      _log_lines.pop_front();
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

   ConsoleObserver observer;
   const auto game_update = updateGameDirectory(game_directory, observer, {});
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
