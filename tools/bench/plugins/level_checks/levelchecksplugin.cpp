#include "levelchecksplugin.h"

#include <algorithm>
#include <expected>
#include <format>
#include <iostream>
#include <iterator>
#include <optional>
#include <ranges>

#include "imgui.h"

#include "commandline.h"
#include "directorysearch.h"
#include "icons.h"
#include "levellist.h"
#include "pathinput.h"
#include "theme.h"
#include "toolname.h"
#include "xmlfile.h"

namespace
{
constexpr auto level_combo_width = 320.0f;
constexpr auto check_separator = ',';
constexpr auto map_extension = ".tmx";

enum ExitCode
{
   exit_code_check_failed = 2,
};

/// \brief what a result line says after the check's name, e.g. "3 findings in 61 name lookups"
std::string describeResult(const LevelCheckResult& result)
{
   if (result.hasPassed())
   {
      return std::format("passed, {}", result._summary);
   }

   return std::format("{} finding{} in {}", result._findings.size(), (result._findings.size() == 1) ? "" : "s", result._summary);
}

std::string describeLocation(const FindingLocation& location, const std::filesystem::path& game_directory)
{
   auto text = displayPath(location._file, game_directory);
   if (location._line > 0)
   {
      text += std::format(":{}", location._line);
   }

   if (!location._description.empty())
   {
      text += "  " + location._description;
   }

   return text;
}

void printResults(
   const std::filesystem::path& map_file,
   const std::vector<LevelCheckResult>& results,
   const std::filesystem::path& game_directory
)
{
   std::cout << displayPath(map_file, game_directory) << "\n";
   for (const auto& result : results)
   {
      std::cout << "  " << levelCheckName(result._check) << ": " << describeResult(result) << "\n";
      for (const auto& finding : result._findings)
      {
         std::cout << "      " << finding._message << "\n";
         for (const auto& location : finding._locations)
         {
            std::cout << "          " << describeLocation(location, game_directory) << "\n";
         }
      }
   }
   std::cout << "\n";
}

/// \return the checks the comma separated names ask for, all of them without names, nothing for an unknown name
std::optional<std::vector<LevelCheck>> parseCheckNames(const std::optional<std::string>& names)
{
   if (!names.has_value())
   {
      return std::vector<LevelCheck>{all_level_checks.begin(), all_level_checks.end()};
   }

   std::vector<LevelCheck> checks;
   for (const auto name : std::views::split(*names, check_separator))
   {
      const auto check = findLevelCheck(std::string_view{name.begin(), name.end()});
      if (!check.has_value())
      {
         std::cerr << "[!] unknown check '" << std::string_view{name.begin(), name.end()} << "'" << std::endl;
         return std::nullopt;
      }
      checks.push_back(*check);
   }

   return checks;
}

/// \brief the levels named on the command line: level descriptions (.json) or maps (.tmx)
std::expected<std::vector<LevelFiles>, std::string>
collectLevelFiles(const CommandLine& command_line, const std::filesystem::path& game_directory)
{
   std::vector<std::filesystem::path> arguments;
   std::ranges::transform(
      command_line.positionalArguments(),
      std::back_inserter(arguments),
      [](const auto& argument) { return std::filesystem::absolute(argument); }
   );

   // without arguments every level the game lists is checked, so ci can run the command as it is
   if (arguments.empty())
   {
      std::ranges::transform(readLevelNames(game_directory / "data"), std::back_inserter(arguments), pathFromUtf8);
      if (arguments.empty())
      {
         return std::unexpected("no levels listed in data/config/levels.json");
      }
   }

   const auto script_option = command_line.optionValue("script", "s");
   const auto map_count = std::ranges::count_if(arguments, [](const auto& argument) { return argument.extension() == ".tmx"; });
   if (script_option.has_value() && (map_count != 1))
   {
      return std::unexpected("--script needs exactly one map file");
   }

   std::vector<LevelFiles> levels;
   for (const auto& argument : arguments)
   {
      if (argument.extension() == ".tmx")
      {
         const auto script_file = script_option.has_value() ? std::filesystem::absolute(*script_option) : findLevelScript(argument);
         levels.push_back({argument, script_file, game_directory});
         continue;
      }

      const auto level_files = readLevelFiles(argument, game_directory);
      if (!level_files.has_value())
      {
         return std::unexpected(level_files.error());
      }
      levels.push_back(*level_files);
   }

   return levels;
}
}  // namespace

LevelChecksPlugin::LevelChecksPlugin(GameSession& session) : _session(session), _game_directory(gameDirectory())
{
   _level_names = readLevelNames(_game_directory / "data");
}

std::string_view LevelChecksPlugin::commandName() const
{
   return "check_level";
}

std::string_view LevelChecksPlugin::title() const
{
   return "Level Checks";
}

std::string_view LevelChecksPlugin::category() const
{
   return "levels";
}

std::string_view LevelChecksPlugin::description() const
{
   return "Finds what a level sync broke: object names used twice, script references the map lacks, missing files.";
}

char16_t LevelChecksPlugin::icon() const
{
   return Icon::checklist;
}

void LevelChecksPlugin::drawUi()
{
   ImGui::SeparatorText("Level");
   drawLevelSelection();

   if (iconButton(Icon::play, "Run Checks", ButtonRole::Primary))
   {
      runChecks();
   }
   drawStatusMessage(_status);

   ImGui::SeparatorText("Findings");
   drawResults();
}

void LevelChecksPlugin::drawLevelSelection()
{
   if (ImGui::RadioButton("Level from levels.json", _level_source == LevelSource::LevelList))
   {
      _level_source = LevelSource::LevelList;
   }
   ImGui::SameLine();
   if (ImGui::RadioButton("Map and script files", _level_source == LevelSource::MapFiles))
   {
      _level_source = LevelSource::MapFiles;
   }

   if (_level_source == LevelSource::LevelList)
   {
      drawLevelList();
      return;
   }

   drawMapFileInputs();
}

void LevelChecksPlugin::drawLevelList()
{
   const auto has_level = (_selected_level_index >= 0) && (_selected_level_index < static_cast<int>(_level_names.size()));
   const auto selected_label = has_level ? levelLabel(_level_names[_selected_level_index]) : std::string{"no levels in levels.json"};

   ImGui::PushItemWidth(level_combo_width);
   if (ImGui::BeginCombo("Level", selected_label.c_str()))
   {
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
   ImGui::PopItemWidth();

   ImGui::SameLine();
   if (iconOnlyButton("refresh levels", Icon::refresh, "Reload levels.json"))
   {
      _level_names = readLevelNames(_game_directory / "data");
      _selected_level_index = 0;
   }
}

void LevelChecksPlugin::drawMapFileInputs()
{
   inputPath("Map file", _map_path, {._extensions = {".tmx"}});
   inputPath("Level script", _script_path, {._extensions = {".lua"}});

   drawHint("Leave the level script empty to use the level.lua next to the map, as the game does.");
}

void LevelChecksPlugin::drawResults() const
{
   if (_results.empty())
   {
      drawEmptyState(Icon::checklist, "No Checks Run", "Pick a level and press Run Checks.");
      return;
   }

   const auto has_tiled = _session.tiledExecutable().has_value();

   ImGui::BeginChild("results");
   for (const auto& result : _results)
   {
      ImGui::PushID(static_cast<int>(result._check));

      const auto label = std::format(
         "{}  {}: {}###check",
         iconText(result.hasPassed() ? Icon::success : Icon::error),
         levelCheckTitle(result._check),
         describeResult(result)
      );
      ImGui::PushStyleColor(ImGuiCol_Text, result.hasPassed() ? successTextColour() : errorTextColour());
      const auto is_open =
         ImGui::CollapsingHeader(label.c_str(), result.hasPassed() ? ImGuiTreeNodeFlags_None : ImGuiTreeNodeFlags_DefaultOpen);
      ImGui::PopStyleColor();

      if (is_open)
      {
         for (const auto& finding : result._findings)
         {
            if (ImGui::TreeNodeEx(finding._message.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
            {
               for (const auto& location : finding._locations)
               {
                  drawOpenInTiledButton(finding, location, has_tiled);
                  ImGui::TextUnformatted(describeLocation(location, _game_directory).c_str());
               }
               ImGui::TreePop();
            }
         }
      }

      ImGui::PopID();
   }
   ImGui::EndChild();
}

void LevelChecksPlugin::runChecks()
{
   _results.clear();

   std::expected<LevelFiles, std::string> level_files = std::unexpected(std::string{"Pick a level or a map file first."});
   if (_level_source == LevelSource::MapFiles)
   {
      if (!_map_path.empty())
      {
         const std::filesystem::path map_file = _map_path;
         const auto script_file = _script_path.empty() ? findLevelScript(map_file) : std::filesystem::path{_script_path};
         level_files = LevelFiles{map_file, script_file, _game_directory};
      }
   }
   else if ((_selected_level_index >= 0) && (_selected_level_index < static_cast<int>(_level_names.size())))
   {
      level_files = readLevelFiles(pathFromUtf8(_level_names[_selected_level_index]), _game_directory);
   }

   if (!level_files.has_value())
   {
      _status = StatusMessage::error(level_files.error());
      return;
   }

   _results = runLevelChecks(*level_files, all_level_checks);

   const auto failed_count = std::ranges::count_if(_results, [](const auto& result) { return !result.hasPassed(); });
   _status =
      (failed_count == 0)
         ? StatusMessage::success(std::format("All checks passed for {}.", displayPath(level_files->_map_file, _game_directory)))
         : StatusMessage::error(
              std::format(
                 "{} of {} checks failed for {}.", failed_count, _results.size(), displayPath(level_files->_map_file, _game_directory)
              )
           );
}

int LevelChecksPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto data_directory = findDataDirectory();
   if (!data_directory.has_value())
   {
      std::cerr << "[!] data directory not found; run " << tool_name << " from the game or repository directory" << std::endl;
      return exit_code_bad_arguments;
   }

   const auto checks = parseCheckNames(command_line.optionValue("checks", "c"));
   if (!checks.has_value())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   const auto game_directory = std::filesystem::absolute(data_directory->parent_path());
   const auto levels = collectLevelFiles(command_line, game_directory);
   if (!levels.has_value())
   {
      std::cerr << "[!] " << levels.error() << std::endl;
      return exit_code_bad_arguments;
   }

   auto all_passed = true;
   for (const auto& level_files : *levels)
   {
      const auto results = runLevelChecks(level_files, *checks);
      printResults(level_files._map_file, results, game_directory);
      all_passed = all_passed && std::ranges::all_of(results, &LevelCheckResult::hasPassed);
   }

   std::cout << (all_passed ? "all checks passed" : "checks failed") << std::endl;
   return all_passed ? exit_code_success : exit_code_check_failed;
}

void LevelChecksPlugin::printUsage() const
{
   std::cout << "usage: " << tool_name
             << " check_level [<level.json | map.tmx>...] [--script=<level.lua>] [--checks=<names>]\n"
                "\n"
                "checks levels for what a sync from the artists' repository can break and exits with 2\n"
                "when a check finds something. without arguments, every level in data/config/levels.json\n"
                "is checked. a level description (level.json) names its map; a map is checked with the\n"
                "level.lua next to it.\n"
                "\n"
                "checks:\n"
                "  duplicate_names         object names used by more than one object of the map\n"
                "  script_references       names the level script resolves that the map lacks\n"
                "  file_references         files the map refers to that do not exist\n"
                "  property_names          object properties that neither the engine nor the enemy's script reads\n"
                "\n"
                "options:\n"
                "  -s, --script <file>     the level script for a single map, instead of the level.lua next to it\n"
                "  -c, --checks <names>    comma separated checks to run (default: all)\n";
}

void LevelChecksPlugin::drawOpenInTiledButton(const LevelCheckFinding& finding, const FindingLocation& location, bool has_tiled) const
{
   if (location._file.extension() != map_extension)
   {
      return;
   }

   // tiled opens files only, it cannot be told to select an object, so the tooltip names what to look for
   const auto tooltip =
      has_tiled
         ? std::format("Open {} in Tiled; look for {} ({})", location._file.filename().string(), location._description, finding._message)
         : std::string{"Tiled was not found; set it in Settings"};

   ImGui::PushID(&location);
   ImGui::BeginDisabled(!has_tiled);
   if (iconOnlyButton("open in tiled", Icon::open, tooltip))
   {
      _session.openInTiled(location._file);
   }
   ImGui::EndDisabled();
   ImGui::PopID();
   ImGui::SameLine();
}
