#include "inventorybasedcontrols.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace
{
//! every item that turns the action button into an attack; the selected weapon decides what the attack does
constexpr std::array<std::string_view, 2> attack_items{"sword", "gun"};
}  // namespace

bool InventoryBasedControls::isSwordButtonPressed(const Inventory& inventory, bool x_button_pressed, bool y_button_pressed)
{
   const auto is_sword = [](const std::string& slot) { return slot == "sword"; };

   const auto pressed = (x_button_pressed && is_sword(inventory._slots[0])) || (y_button_pressed && is_sword(inventory._slots[1]));

   return pressed;
}

bool InventoryBasedControls::isAttackButtonPressed(const Inventory& inventory, bool x_button_pressed, bool y_button_pressed)
{
   const auto holds_attack_item = [&inventory](size_t slot_index)
   {
      const auto& slot = inventory._slots[slot_index];
      return std::ranges::any_of(attack_items, [&slot](const auto& item) { return slot == item; });
   };

   return (x_button_pressed && holds_attack_item(0)) || (y_button_pressed && holds_attack_item(1));
}
