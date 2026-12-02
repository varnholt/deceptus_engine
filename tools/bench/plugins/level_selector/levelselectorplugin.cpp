#include "levelselectorplugin.h"

#include <format>

#include "directorysearch.h"
#include "icons.h"
#include "imgui.h"
#include "theme.h"
#include "toolname.h"
#include "widgets.h"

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

   if (ImGui::Selectable("None", !level._save_slot.has_value()))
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
   return "Level Selector";
}

std::string_view LevelSelectorPlugin::category() const
{
   return "levels";
}

std::string_view LevelSelectorPlugin::description() const
{
   return "Chooses the levels the game offers and puts them into save slots to start anywhere.";
}

char16_t LevelSelectorPlugin::icon() const
{
   return Icon::flag;
}

void LevelSelectorPlugin::drawUi()
{
   if (!std::filesystem::is_directory(_data_directory))
   {
      ImGui::TextWrapped("No data directory at %s. Start %s from the game directory.", _data_directory.string().c_str(), tool_name);
      return;
   }

   ImGui::SeparatorText("Save Slots");

   for (auto& level : _levels)
   {
      ImGui::TextUnformatted(level._directory.filename().string().c_str());
      ImGui::SameLine(slot_column_offset);
      ImGui::PushItemWidth(slot_combo_width);
      drawSlotCombo(level);
      ImGui::PopItemWidth();
   }

   ImGui::Separator();
   if (iconButton(Icon::save, "Save Configuration", ButtonRole::Primary))
   {
      writeLevelConfiguration(_levels, _data_directory);
      writeSaveState(_levels, _data_directory);
      _status = StatusMessage::success(std::format("Saved levels.json and savestate.json in {}.", (_data_directory / "config").string()));
   }

   drawStatusMessage(_status);
}
