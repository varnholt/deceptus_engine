#include "levelpatcherplugin.h"

#include <iostream>

#include "imgui.h"

#include "commandline.h"
#include "icons.h"
#include "patchfile.h"
#include "theme.h"
#include "widgets.h"

namespace
{
constexpr auto typed_directory_capacity = 1024;
constexpr auto patch_combo_width = 500.0f;

enum ExitCode
{
   exit_code_patch_failed = 2,
};
}  // namespace

LevelPatcherPlugin::LevelPatcherPlugin()
{
   changeLevelDirectory(findLevelDirectory().value_or(std::filesystem::current_path()));
}

std::string_view LevelPatcherPlugin::commandName() const
{
   return "apply_patch";
}

std::string_view LevelPatcherPlugin::title() const
{
   return "Level Patcher";
}

std::string_view LevelPatcherPlugin::category() const
{
   return "game setup";
}

std::string_view LevelPatcherPlugin::description() const
{
   return "Applies an artist's level patch, finding each change by its content.";
}

char16_t LevelPatcherPlugin::icon() const
{
   return Icon::merge;
}

void LevelPatcherPlugin::drawUi()
{
   ImGui::SeparatorText("Level Directory");
   drawDirectoryInput();

   ImGui::SeparatorText("Patch");
   drawPatchSelection();

   ImGui::SeparatorText("Log");
   drawLog();
}

void LevelPatcherPlugin::drawDirectoryInput()
{
   _typed_directory.resize(typed_directory_capacity);
   const auto entered =
      ImGui::InputText("Directory", _typed_directory.data(), _typed_directory.size(), ImGuiInputTextFlags_EnterReturnsTrue);
   _typed_directory.resize(_typed_directory.find('\0'));

   if (entered)
   {
      changeLevelDirectory(_typed_directory);
   }

   if (!std::filesystem::is_directory(_level_directory))
   {
      ImGui::TextWrapped("%s is not a directory. Type the level directory and press Enter.", _level_directory.string().c_str());
      return;
   }

   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextWrapped("Copy a .diff or .patch file into this directory, then refresh the list and apply it.");
   ImGui::PopStyleColor();
}

void LevelPatcherPlugin::drawPatchSelection()
{
   const auto has_patches = !_patch_files.empty();
   const auto selected_label =
      has_patches ? _patch_files[_selected_patch_index].filename().string() : std::string{"no .diff or .patch files found"};

   ImGui::PushItemWidth(patch_combo_width);
   if (ImGui::BeginCombo("##patch", selected_label.c_str()))
   {
      for (std::size_t patch_index = 0; patch_index < _patch_files.size(); patch_index++)
      {
         const auto patch_name = _patch_files[patch_index].filename().string();
         if (ImGui::Selectable(patch_name.c_str(), patch_index == _selected_patch_index))
         {
            _selected_patch_index = patch_index;
         }
      }
      ImGui::EndCombo();
   }
   ImGui::PopItemWidth();

   ImGui::SameLine();
   if (iconOnlyButton("refresh", Icon::refresh, "Refresh Patch List"))
   {
      refreshPatchList();
   }

   ImGui::BeginDisabled(!has_patches);
   if (iconButton(Icon::apply, "Apply Patch", ButtonRole::Primary))
   {
      applySelectedPatch();
   }
   ImGui::EndDisabled();
}

void LevelPatcherPlugin::drawLog()
{
   ImGui::BeginChild("log", {0.0f, 0.0f}, ImGuiChildFlags_Borders);
   for (const auto& line : _log_lines)
   {
      ImGui::TextUnformatted(line.c_str());
   }

   if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
   {
      ImGui::SetScrollHereY(1.0f);
   }
   ImGui::EndChild();
}

void LevelPatcherPlugin::changeLevelDirectory(const std::filesystem::path& directory)
{
   _level_directory = std::filesystem::absolute(directory).lexically_normal();
   _typed_directory = _level_directory.string();
   refreshPatchList();
}

void LevelPatcherPlugin::refreshPatchList()
{
   _patch_files = findPatchFiles(_level_directory);
   _selected_patch_index = 0;
}

void LevelPatcherPlugin::applySelectedPatch()
{
   if (_selected_patch_index >= _patch_files.size())
   {
      return;
   }

   const auto applied = applyPatchFile(
      _patch_files[_selected_patch_index], _level_directory, [this](const std::string& line) { _log_lines.push_back(line); }
   );

   // an applied patch moved away into applied_patches
   if (applied)
   {
      refreshPatchList();
   }
}

int LevelPatcherPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto& patch_paths = command_line.positionalArguments();
   if (patch_paths.empty())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   const auto target_directory = command_line.optionValue("target", "t");
   const auto level_directory =
      target_directory.has_value() ? std::optional<std::filesystem::path>{*target_directory} : findLevelDirectory();
   if (!level_directory.has_value() || !std::filesystem::is_directory(*level_directory))
   {
      std::cerr << "[!] level directory not found; pass it with --target" << std::endl;
      return exit_code_bad_arguments;
   }

   auto all_applied = true;
   for (const auto& patch_path : patch_paths)
   {
      all_applied = applyPatchFile(patch_path, *level_directory, [](const std::string& line) { std::cout << line << "\n"; }) && all_applied;
   }

   return all_applied ? exit_code_success : exit_code_patch_failed;
}

void LevelPatcherPlugin::printUsage() const
{
   std::cout << "usage: workbench apply_patch <patch file>... [--target=<level directory>]\n"
                "\n"
                "applies unified diffs (git diff, diff -u) to the files of a level directory. hunks are\n"
                "found by their content, not their line numbers. a patched file keeps its previous\n"
                "version as <file>.bak; a patch that applied completely moves into applied_patches/\n"
                "next to it.\n"
                "\n"
                "options:\n"
                "  -t, --target <dir>      directory holding the files to patch\n"
                "                          (default: data/level-catacombs, searched from the current directory up)\n";
}
