#pragma once

#include <cstdint>
#include <functional>
#include <mutex>

#include "game/player/inventoryitemdescriptionreader.h"

#include "json/json.hpp"

/// \brief manages collected inventory item keys, equipped slots, and inventory callbacks.
struct Inventory
{
   /// \brief creates an inventory and loads item descriptions from data files.
   Inventory();

   /// \brief copies items and slots but no callbacks; a callback stays with the inventory it was registered on.
   /// \param other inventory to copy from.
   Inventory(const Inventory& other);

   /// \brief replaces items and slots and keeps the callbacks registered on this inventory.
   ///
   /// Callbacks belong to the objects that registered them (level script, levers, item system link),
   /// which remove them by handle when they go away. Copying them along would let them outlive their
   /// owner: a save state backup restored after a level change would bring back the callbacks of a
   /// destroyed level script.
   ///
   /// \param other inventory to copy from.
   /// \return this inventory.
   Inventory& operator=(const Inventory& other);

   ///
   /// \brief Returns the inventory item descriptions, reading them on first use.
   ///
   /// Deliberately not read in the constructor. SaveState keeps its save slots in a static array, so
   /// every Inventory is constructed during static initialization - before main() has mounted romfs
   /// and changed into it. On the console the relative path therefore resolved against nothing, the
   /// descriptions came back empty, and the first item picked up had no icon to show for it.
   ///
   const std::vector<InventoryItemDescriptionReader::InventoryItemDescription>& getDescriptions() const;

   /// \brief adds an item key, auto-fills a free slot, and notifies updated/added callbacks.
   /// \param item item key to append to the inventory list.
   void add(const std::string&);

   /// \brief removes all matching item keys, clears matching slots, and notifies callbacks.
   /// \param item item key to remove from inventory and slots.
   void remove(const std::string&);

   /// \brief checks whether the inventory currently contains a specific item key.
   /// \param item_key item key to search for.
   /// \return true when item_key exists in _items.
   bool has(const std::string& item_key) const;

   /// \brief returns the serialized item key list.
   /// \return const reference to the internal _items vector.
   const std::vector<std::string>& getItems() const;

   /// \brief removes all items, clears equipped slots, and notifies removal and update callbacks.
   void clear();

   /// \brief removes all key-prefixed items and clears key entries from equipped slots.
   void resetKeys();

   /// \brief returns display names for all known item descriptions.
   /// \return vector containing _name values from loaded item descriptions.
   std::vector<std::string> readItemNames() const;

   /// \brief sets the selected item for a slot and enforces unique selection across both slots.
   /// \param slot inventory slot index.
   /// \param item item key to assign, or empty string to clear the slot.
   void selectItem(int32_t slot, const std::string& item);

   /// \brief places a newly acquired item into the first empty slot.
   /// \param item item key to equip automatically when a free slot exists.
   void autoPopulate(const std::string& item);

   /// \brief triggers use callbacks for the selected slot item and consumes configured items.
   /// \param slot slot index whose selected item should be used.
   void use(int32_t);

   using AddedCallback = std::function<void(const std::string&)>;
   using RemovedCallback = std::function<void(const std::string&)>;
   using UpdatedCallback = std::function<void()>;
   using UsedCallback = std::function<bool(const std::string&)>;

   /// \brief identifies one registered callback; returned on registration and needed for removal.
   struct CallbackHandle
   {
      uint64_t _id = 0;  //!< unique across all inventories, 0 is never handed out

      bool operator==(const CallbackHandle& other) const = default;
   };

   /// \brief registers a callback invoked after an item was added.
   /// \param callback callback receiving the added item key.
   /// \return handle to pass to removeAddedCallback.
   CallbackHandle addAddedCallback(const AddedCallback& callback);

   /// \brief registers a callback invoked after an item was removed.
   /// \param callback callback receiving the removed item key.
   /// \return handle to pass to removeRemovedCallback.
   CallbackHandle addRemovedCallback(const RemovedCallback& callback);

   /// \brief registers a callback invoked after items or slots changed.
   /// \param callback callback without arguments.
   /// \return handle to pass to removeUpdatedCallback.
   CallbackHandle addUpdatedCallback(const UpdatedCallback& callback);

   /// \brief registers a callback invoked when the item of a slot is used.
   /// \param callback callback receiving the used item key, returns true when it used the item.
   /// \return handle to pass to removeUsedCallback.
   CallbackHandle addUsedCallback(const UsedCallback& callback);

   /// \brief unregisters a previously registered added callback; unknown handles are ignored.
   /// \param handle handle returned by addAddedCallback.
   void removeAddedCallback(CallbackHandle handle);

   /// \brief unregisters a previously registered removed callback; unknown handles are ignored.
   /// \param handle handle returned by addRemovedCallback.
   void removeRemovedCallback(CallbackHandle handle);

   /// \brief unregisters a previously registered updated callback; unknown handles are ignored.
   /// \param handle handle returned by addUpdatedCallback.
   void removeUpdatedCallback(CallbackHandle handle);

   /// \brief unregisters a previously registered used callback; unknown handles are ignored.
   /// \param handle handle returned by addUsedCallback.
   void removeUsedCallback(CallbackHandle handle);

   // serialized data
   std::vector<std::string> _items;

   // selected slots
   std::array<std::string, 2> _slots;

   // additional inventory data
   mutable std::vector<InventoryItemDescriptionReader::InventoryItemDescription> _descriptions;  //!< see getDescriptions()

private:
   template <typename Callback>
   struct RegisteredCallback
   {
      CallbackHandle _handle;  //!< identity used for removal
      Callback _callback;      //!< function to invoke
   };

   template <typename Callback>
   using RegisteredCallbacks = std::vector<RegisteredCallback<Callback>>;

   template <typename Callback>
   CallbackHandle registerCallback(RegisteredCallbacks<Callback>& callbacks, const Callback& callback);

   template <typename Callback>
   void unregisterCallback(RegisteredCallbacks<Callback>& callbacks, CallbackHandle handle);

   template <typename Callback>
   std::vector<Callback> copyCallbacks(const RegisteredCallbacks<Callback>& callbacks) const;

   void notifyAdded(const std::string& item) const;
   void notifyRemoved(const std::string& item) const;
   void notifyUpdated() const;

   // level scripts register from the level loader thread while the main thread notifies, so every
   // access to the lists below goes through the mutex; callbacks run on a copy, outside the lock
   mutable std::mutex _callbacks_mutex;                      //!< guards the four callback lists
   RegisteredCallbacks<AddedCallback> _added_callbacks;      //!< invoked by add()
   RegisteredCallbacks<RemovedCallback> _removed_callbacks;  //!< invoked by remove(), clear() and resetKeys()
   RegisteredCallbacks<UpdatedCallback> _updated_callbacks;  //!< invoked after items or slots changed
   RegisteredCallbacks<UsedCallback> _used_callbacks;        //!< invoked by use()
};

/// \brief serializes inventory items and slot assignments to json.
/// \param j json object receiving "items" and "slots".
/// \param d inventory source data.
void to_json(nlohmann::json& j, const Inventory& d);

/// \brief deserializes inventory items and slot assignments from json when fields are present.
/// \param j json object that may contain "items" and "slots".
/// \param d inventory target to populate.
void from_json(const nlohmann::json& j, Inventory& d);
