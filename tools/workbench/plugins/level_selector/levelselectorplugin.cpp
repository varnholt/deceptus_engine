#include "levelselectorplugin.h"

#include <format>

#include "directorysearch.h"
#include "imgui.h"

namespace
{
constexpr auto slot_column_offset = 200.0f;
constexpr auto slot_combo_width = 100.0f;

std::string slotLabel(const std::optional<int>& save_slot)
{
   return save_slot.has_value() ? std::to_string(*save_slot) : "n/a";
}

void drawSlotCombo(LevelEntry& level)
{
   const auto combo_id = "##" + level._directory.filename().string();
   if (!ImGui::BeginCombo(combo_id.c_str(), slotLabel(level._save_slot).c_str()))
   {
      return;
   }

   if (ImGui::Selectable("n/a", !level._save_slot.has_value()))
   {
      level._save_slot.reset();
   }

   for (auto slot = 1; slot <= save_slot_count; slot++)
   {
      if (ImGui::Selectable(slotLabel(slot).c_str(), level._save_slot == slot))
      {
         level._save_slot = slot;
      }
   }

   ImGui::EndCombo();
}
}  // namespace

LevelSelectorPlugin::LevelSelectorPlugin() : _data_directory(findDataDirectory().value_or(std::filesystem::absolute("data")))
{
   if (std::filesystem::is_directory(_data_directory))
   {
      _levels = findLevels(_data_directory);
   }
}

std::string_view LevelSelectorPlugin::commandName() const
{
   return "level_selector";
}

std::string_view LevelSelectorPlugin::title() const
{
   return "level selector";
}

void LevelSelectorPlugin::drawUi()
{
   if (!std::filesystem::is_directory(_data_directory))
   {
      ImGui::TextWrapped("no data directory at %s; start the workbench from the game directory", _data_directory.string().c_str());
      return;
   }

   ImGui::SeparatorText("assign levels to save slots");

   for (auto& level : _levels)
   {
      ImGui::TextUnformatted(level._directory.filename().string().c_str());
      ImGui::SameLine(slot_column_offset);
      ImGui::PushItemWidth(slot_combo_width);
      drawSlotCombo(level);
      ImGui::PopItemWidth();
   }

   ImGui::Separator();
   if (ImGui::Button("save configuration"))
   {
      writeLevelConfiguration(_levels, _data_directory);
      writeSaveState(_levels, _data_directory);
      _status = std::format("written levels.json and savestate.json in {}", (_data_directory / "config").string());
   }

   ImGui::TextWrapped("%s", _status.c_str());
}
