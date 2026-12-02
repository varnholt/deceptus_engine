#pragma once

#include <algorithm>
#include <functional>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "json/json.hpp"

/// \brief a map that keeps its keys in insertion order, as the object type of nlohmann json
///
/// the engine's json release predates nlohmann's own ordered_json. locale and configuration files
/// are diffed and reviewed, so their keys have to stay in the order they were written rather than
/// be sorted.
/// lookups are linear, which is fine for a few hundred keys.
template <class Key, class Value, class IgnoredCompare = std::less<Key>, class Allocator = std::allocator<std::pair<const Key, Value>>>
class OrderedMap : public std::vector<std::pair<const Key, Value>, Allocator>
{
public:
   using key_type = Key;
   using mapped_type = Value;
   using Container = std::vector<std::pair<const Key, Value>, Allocator>;
   using typename Container::const_iterator;
   using typename Container::iterator;
   using typename Container::size_type;
   using typename Container::value_type;

   OrderedMap() = default;

   template <class InputIterator>
   OrderedMap(InputIterator first, InputIterator last) : Container(first, last)
   {
   }

   OrderedMap(std::initializer_list<value_type> values) : Container(values)
   {
   }

   std::pair<iterator, bool> emplace(const key_type& key, Value&& value)
   {
      const auto existing = find(key);
      if (existing != this->end())
      {
         return {existing, false};
      }

      Container::emplace_back(key, std::move(value));
      return {std::prev(this->end()), true};
   }

   template <class... Arguments>
   std::pair<iterator, bool> emplace(Arguments&&... arguments)
   {
      value_type entry(std::forward<Arguments>(arguments)...);
      const auto existing = find(entry.first);
      if (existing != this->end())
      {
         return {existing, false};
      }

      Container::push_back(std::move(entry));
      return {std::prev(this->end()), true};
   }

   std::pair<iterator, bool> insert(const value_type& entry)
   {
      return emplace(entry.first, Value{entry.second});
   }

   template <class InputIterator>
   void insert(InputIterator first, InputIterator last)
   {
      for (auto entry = first; entry != last; ++entry)
      {
         insert(*entry);
      }
   }

   Value& operator[](const key_type& key)
   {
      return emplace(key, Value{}).first->second;
   }

   Value& at(const key_type& key)
   {
      const auto entry = find(key);
      if (entry == this->end())
      {
         throw std::out_of_range("key not found");
      }
      return entry->second;
   }

   const Value& at(const key_type& key) const
   {
      const auto entry = find(key);
      if (entry == this->end())
      {
         throw std::out_of_range("key not found");
      }
      return entry->second;
   }

   iterator find(const key_type& key)
   {
      return std::ranges::find(*this, key, &value_type::first);
   }

   const_iterator find(const key_type& key) const
   {
      return std::ranges::find(*this, key, &value_type::first);
   }

   size_type count(const key_type& key) const
   {
      return (find(key) == this->end()) ? 0 : 1;
   }

   size_type erase(const key_type& key)
   {
      const auto entry = find(key);
      if (entry == this->end())
      {
         return 0;
      }

      erase(entry);
      return 1;
   }

   // the keys are const, so entries cannot be moved down by assignment; each one after the erased
   // range is rebuilt in place instead
   iterator erase(iterator first, iterator last)
   {
      const auto first_index = std::distance(this->begin(), first);
      const auto erased_count = std::distance(first, last);
      for (auto entry = first; std::next(entry, erased_count) != this->end(); ++entry)
      {
         auto& moved_entry = *std::next(entry, erased_count);
         std::destroy_at(std::addressof(*entry));
         std::construct_at(std::addressof(*entry), std::move(moved_entry));
      }
      Container::resize(this->size() - static_cast<size_type>(erased_count));
      return std::next(this->begin(), first_index);
   }

   iterator erase(iterator position)
   {
      return erase(position, std::next(position));
   }
};

/// \brief json whose objects keep their keys in file order
using OrderedJson = nlohmann::basic_json<OrderedMap>;
