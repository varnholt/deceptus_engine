#include "inventoryconfig.h"

#include "game/player/inventory.h"
#include "game/player/itemsystem.h"
#include "game/state/savestate.h"

#include <algorithm>

InventoryConfig::InventoryConfig(const InventoryConfig& /*other*/)
{
}

InventoryConfig& InventoryConfig::operator=(const InventoryConfig& /*other*/)
{
   return *this;
}

void InventoryConfig::linkInventoryToItemSystem(Inventory& inventory, ItemSystem& item_system)
{
   // remove existing callbacks if they have targets (i.e., already registered)
   // handles that were never registered on this inventory are ignored
   inventory.removeAddedCallback(_added_callback_handle);
   inventory.removeRemovedCallback(_removed_callback_handle);
   inventory.removeUpdatedCallback(_updated_callback_handle);

   // create new callbacks - access via SaveState to survive PlayerInfo replacement
   const auto added_callback = [](const std::string& item_name) { SaveState::getPlayerInfo()._items.onInventoryItemAdded(item_name); };
   const auto removed_callback = [](const std::string& item_name) { SaveState::getPlayerInfo()._items.onInventoryItemRemoved(item_name); };
   const auto updated_callback = []() { SaveState::getPlayerInfo()._items.syncInventorySlots(SaveState::getPlayerInfo()._inventory._slots); };

   // register callbacks
   _added_callback_handle = inventory.addAddedCallback(added_callback);
   _removed_callback_handle = inventory.addRemovedCallback(removed_callback);
   _updated_callback_handle = inventory.addUpdatedCallback(updated_callback);

   // initial sync of items
   for (const auto& item_name : inventory._items)
   {
      item_system.onInventoryItemAdded(item_name);
   }

   item_system.syncInventorySlots(inventory._slots);
}
