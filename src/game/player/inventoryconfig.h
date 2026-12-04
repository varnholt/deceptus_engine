#pragma once

#include "player/inventory.h"

#include <functional>

struct Inventory;
struct ItemSystem;

/// \brief owns callback bindings that connect inventory events to the item system.
struct InventoryConfig
{
   InventoryConfig() = default;

   /// \brief starts without handles: copying an inventory does not copy its callbacks, so the copy is not linked.
   /// \param other config to copy from, its handles stay with its own inventory.
   InventoryConfig(const InventoryConfig& other);

   /// \brief keeps this config's handles: assigning an inventory keeps the callbacks registered on it.
   /// \param other config to copy from, its handles stay with its own inventory.
   /// \return this config.
   InventoryConfig& operator=(const InventoryConfig& other);

   // stored callbacks for removal before re-registering
   Inventory::CallbackHandle _added_callback_handle;    //!< handle of the registered 'item added' callback
   Inventory::CallbackHandle _removed_callback_handle;  //!< handle of the registered 'item removed' callback
   Inventory::CallbackHandle _updated_callback_handle;  //!< handle of the registered 'inventory updated' callback

   // link inventory to itemsystem by registering callbacks
   // call this after any inventory instance is created or replaced
   /// \brief rebinds inventory callbacks and synchronizes current inventory state into the item system.
   /// \param inventory inventory instance whose callbacks are registered and cleaned up.
   /// \param item_system item system that receives add, remove, and slot-sync notifications.
   void linkInventoryToItemSystem(Inventory& inventory, ItemSystem& item_system);
};
