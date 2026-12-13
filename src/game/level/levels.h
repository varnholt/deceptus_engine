#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "json/json.hpp"

/// \brief entry describing a level selectable from the level list configuration.
struct LevelItem
{
   std::string _level_name;
};

/// \brief deserializes one level list entry from json.
/// \param j json object containing a "levelname" field.
/// \param item level item to populate.
void from_json(const nlohmann::json& j, LevelItem& item);

namespace Levels
{
/// \brief selects the level list file, instead of the engine's own data/config/levels.json.
/// \details a game that brings its own levels points the engine at its own list before the first
///          level is looked up, so level indices and names only ever mean that game's levels.
/// \param filename level list file, relative to the data folder.
void setConfigFile(const std::string& filename);

/// \brief returns one level entry by index, loading levels.json on first use.
/// \param index zero-based index into the cached level list.
/// \return requested level item, or a default-constructed item when out of range.
LevelItem readLevelItem(int32_t index);

/// \brief returns all level entries, loading and caching levels.json on first use.
/// \return copy of the cached level item list.
std::vector<LevelItem> readLevelItems();

/// \brief finds a level listed in levels.json by index or by name.
/// \details an all-digit identifier is an index into the list, anything else is matched case
///          insensitively as a substring of the level description filenames, so "graveyard" is
///          enough to find "data/level-graveyard/level.json". the first match wins.
/// \param level_identifier index into levels.json, or part of a level description filename.
/// \return index of the level in levels.json, or nothing when no level matches.
std::optional<int32_t> findLevelIndex(const std::string& level_identifier);
};  // namespace Levels
