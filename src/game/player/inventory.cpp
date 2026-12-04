#include "inventory.h"

#include "framework/tools/log.h"

#include <atomic>
#include <ranges>

using json = nlohmann::json;

namespace
{
// shared by all inventories so a handle never matches a callback another inventory registered
std::atomic<uint64_t> next_callback_handle_id{1};
}  // namespace

Inventory::Inventory() = default;

Inventory::Inventory(const Inventory& other)
    : _items(other._items), _slots(other._slots), _descriptions(other._descriptions)
{
   std::lock_guard<std::mutex> lock(other._callbacks_mutex);
   _added_callbacks = other._added_callbacks;
   _removed_callbacks = other._removed_callbacks;
   _updated_callbacks = other._updated_callbacks;
   _used_callbacks = other._used_callbacks;
}

Inventory& Inventory::operator=(const Inventory& other)
{
   if (this == &other)
   {
      return *this;
   }

   _items = other._items;
   _slots = other._slots;
   _descriptions = other._descriptions;

   std::scoped_lock lock(_callbacks_mutex, other._callbacks_mutex);
   _added_callbacks = other._added_callbacks;
   _removed_callbacks = other._removed_callbacks;
   _updated_callbacks = other._updated_callbacks;
   _used_callbacks = other._used_callbacks;

   return *this;
}

template <typename Callback>
Inventory::CallbackHandle Inventory::registerCallback(RegisteredCallbacks<Callback>& callbacks, const Callback& callback)
{
   const CallbackHandle handle{next_callback_handle_id++};
   std::lock_guard<std::mutex> lock(_callbacks_mutex);
   callbacks.push_back({handle, callback});
   return handle;
}

template <typename Callback>
void Inventory::unregisterCallback(RegisteredCallbacks<Callback>& callbacks, CallbackHandle handle)
{
   std::lock_guard<std::mutex> lock(_callbacks_mutex);
   std::erase_if(callbacks, [handle](const auto& registered_callback) { return registered_callback._handle == handle; });
}

template <typename Callback>
std::vector<Callback> Inventory::copyCallbacks(const RegisteredCallbacks<Callback>& callbacks) const
{
   std::lock_guard<std::mutex> lock(_callbacks_mutex);
   std::vector<Callback> callbacks_copy;
   callbacks_copy.reserve(callbacks.size());
   std::ranges::transform(
      callbacks, std::back_inserter(callbacks_copy), [](const auto& registered_callback) { return registered_callback._callback; }
   );
   return callbacks_copy;
}

void Inventory::notifyAdded(const std::string& item) const
{
   std::ranges::for_each(copyCallbacks(_added_callbacks), [&item](const auto& callback) { callback(item); });
}

void Inventory::notifyRemoved(const std::string& item) const
{
   std::ranges::for_each(copyCallbacks(_removed_callbacks), [&item](const auto& callback) { callback(item); });
}

void Inventory::notifyUpdated() const
{
   std::ranges::for_each(copyCallbacks(_updated_callbacks), [](const auto& callback) { callback(); });
}

const std::vector<InventoryItemDescriptionReader::InventoryItemDescription>& Inventory::getDescriptions() const
{
   if (_descriptions.empty())
   {
      _descriptions = InventoryItemDescriptionReader::readItemDescriptions();
   }

   return _descriptions;
}

void Inventory::add(const std::string& item)
{
   _items.push_back(item);

   // fill empty slots with new items
   autoPopulate(item);

   const auto updated_callbacks = copyCallbacks(_updated_callbacks);
   Log::Info() << updated_callbacks.size();

   std::ranges::for_each(updated_callbacks, [](const auto& callback) { callback(); });
   notifyAdded(item);
}

void Inventory::remove(const std::string& item)
{
   auto it = std::remove(_items.begin(), _items.end(), item);
   const auto removed_count = static_cast<size_t>(std::distance(it, _items.end()));
   _items.erase(it, _items.end());

   auto slot_cleared = false;

   // remove item from slots
   std::ranges::for_each(
      _slots,
      [item, &slot_cleared](auto& slot)
      {
         if (slot == item)
         {
            slot.clear();
            slot_cleared = true;
         }
      }
   );

   if (removed_count > 0 || slot_cleared)
   {
      notifyRemoved(item);
   }

   // notify callbacks
   notifyUpdated();
}

void Inventory::clear()
{
   const auto removed_items = _items;
   _items.clear();
   std::ranges::for_each(_slots, [](auto& slot) { slot.clear(); });

   std::ranges::for_each(removed_items, [this](const auto& item) { notifyRemoved(item); });

   // notify callbacks
   notifyUpdated();
}

const std::vector<std::string>& Inventory::getItems() const
{
   return _items;
}

void Inventory::resetKeys()
{
   std::vector<std::string> removed_keys;
   for (const auto& key : _items)
   {
      if (key.starts_with("key"))
      {
         removed_keys.push_back(key);
      }
   }

   _items.erase(std::remove_if(_items.begin(), _items.end(), [](const auto& key) -> bool { return key.starts_with("key"); }), _items.end());

   std::ranges::for_each(
      _slots,
      [](auto& slot)
      {
         if (slot.starts_with("key"))
         {
            slot.clear();
         }
      }
   );

   std::ranges::for_each(removed_keys, [this](const auto& item) { notifyRemoved(item); });

   notifyUpdated();
}

std::vector<std::string> Inventory::readItemNames() const
{
   std::vector<std::string> names;
   std::ranges::transform(
      getDescriptions(), std::back_inserter(names), [](const auto& description) -> std::string { return description._name; }
   );
   return names;
}

void Inventory::selectItem(int32_t slot, const std::string& item)
{
   if (slot < 0 || slot >= static_cast<int32_t>(_slots.size()))
   {
      return;
   }

   _slots[slot] = item;

   // ensure one item is only selected in one slot
   if (!item.empty())
   {
      const auto other_slot_index = 1 - slot;
      if (_slots[other_slot_index] == item)
      {
         _slots[other_slot_index].clear();
      }
   }

   notifyUpdated();
}

void Inventory::autoPopulate(const std::string& item)
{
   // add new items to free slots
   const auto& it = std::find_if(_slots.begin(), _slots.end(), [](const auto& slot) { return slot.empty(); });
   if (it != _slots.end())
   {
      *it = item;
   }
}

void Inventory::use(int32_t slot)
{
   const auto& item_name = _slots[slot];
   if (item_name.empty())
   {
      return;
   }

   std::ranges::for_each(
      copyCallbacks(_used_callbacks),
      [&item_name, this](const auto& cb)
      {
         // call use callback on the item
         if (cb(item_name))
         {
            // if the item has a 'consumed after use' property, remove it
            const auto& it = std::find_if(
               getDescriptions().begin(),
               getDescriptions().end(),
               [item_name](const auto& description) { return description._name == item_name; }
            );

            if (it != getDescriptions().end())
            {
               if (it->_properties.find("consumed_after_use") != it->_properties.end())
               {
                  remove(item_name);
               }
            }
         }
      }
   );
}

Inventory::CallbackHandle Inventory::addAddedCallback(const AddedCallback& callback)
{
   return registerCallback(_added_callbacks, callback);
}

Inventory::CallbackHandle Inventory::addRemovedCallback(const RemovedCallback& callback)
{
   return registerCallback(_removed_callbacks, callback);
}

Inventory::CallbackHandle Inventory::addUpdatedCallback(const UpdatedCallback& callback)
{
   return registerCallback(_updated_callbacks, callback);
}

Inventory::CallbackHandle Inventory::addUsedCallback(const UsedCallback& callback)
{
   return registerCallback(_used_callbacks, callback);
}

void Inventory::removeAddedCallback(CallbackHandle handle)
{
   unregisterCallback(_added_callbacks, handle);
}

void Inventory::removeRemovedCallback(CallbackHandle handle)
{
   unregisterCallback(_removed_callbacks, handle);
}

void Inventory::removeUpdatedCallback(CallbackHandle handle)
{
   unregisterCallback(_updated_callbacks, handle);
}

void Inventory::removeUsedCallback(CallbackHandle handle)
{
   unregisterCallback(_used_callbacks, handle);
}

bool Inventory::has(const std::string& item_key) const
{
   const auto it = std::find(_items.cbegin(), _items.cend(), item_key);
   return it != _items.end();
}

void to_json(nlohmann::json& j, const Inventory& d)
{
   j = json{{"items", d._items}, {"slots", d._slots}};
}

void from_json(const nlohmann::json& j, Inventory& d)
{
   if (j.find("items") != j.end())
   {
      d._items = j.at("items").get<std::vector<std::string>>();
      std::erase_if(d._items, [](const auto& item) { return item.empty(); });
   }

   if (j.find("slots") != j.end())
   {
      d._slots = j.at("slots").get<std::array<std::string, 2>>();
   }
}
