#include "levels.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <ostream>
#include <sstream>

#include "framework/tools/assetsource.h"
#include "framework/tools/log.h"

using json = nlohmann::json;

namespace
{
std::vector<LevelItem> _levels;
std::string _config_file{"data/config/levels.json"};

void deserialize(const std::string& data)
{
   try
   {
      json config = json::parse(data);
      _levels = config.get<std::vector<LevelItem>>();
   }
   catch (const std::exception& e)
   {
      Log::Error() << e.what();
   }
}

void deserializeFromFile(const std::string& filename)
{
   deserialize(AssetSource::readFile(filename).value_or(std::string{}));
}

}  // namespace

void Levels::setConfigFile(const std::string& filename)
{
   _config_file = filename;
   _levels.clear();
}

LevelItem Levels::readLevelItem(int32_t index)
{
   if (_levels.empty())
   {
      deserializeFromFile(_config_file);
   }

   if (index < _levels.size())
   {
      return _levels[index];
   }

   return {};
}

std::vector<LevelItem> Levels::readLevelItems()
{
   if (_levels.empty())
   {
      deserializeFromFile(_config_file);
   }

   return _levels;
}

std::optional<int32_t> Levels::findLevelIndex(const std::string& level_identifier)
{
   const auto level_items = readLevelItems();

   const auto lowercase = [](std::string text)
   {
      std::ranges::transform(text, text.begin(), [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
      return text;
   };

   // an all-digit identifier is an index into levels.json, anything else is matched against the
   // level description filenames so that "level load graveyard" works without the full path
   const auto is_index = !level_identifier.empty() &&
                         std::ranges::all_of(level_identifier, [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; });

   if (is_index)
   {
      const auto index = std::atoi(level_identifier.c_str());
      if ((index >= 0) && (index < static_cast<int32_t>(level_items.size())))
      {
         return index;
      }

      return std::nullopt;
   }

   const auto needle = lowercase(level_identifier);
   for (auto index = 0; index < static_cast<int32_t>(level_items.size()); index++)
   {
      if (lowercase(level_items[index]._level_name).find(needle) != std::string::npos)
      {
         return index;
      }
   }

   return std::nullopt;
}

void from_json(const json& j, LevelItem& item)
{
   item._level_name = j.at("levelname").get<std::string>();
}
