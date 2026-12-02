#include "levellist.h"

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <iterator>

#include "json/json.hpp"

namespace
{
nlohmann::json readJsonFile(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return {};
   }

   const std::string contents{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
   return nlohmann::json::parse(contents, nullptr, false);
}

std::filesystem::path pathFromUtf8(const std::string& text)
{
   return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

bool isSameFileName(const std::filesystem::path& first, const std::filesystem::path& second)
{
   // windows file names ignore case, and a map's name in levels.json need not match the disk's
   const auto lower = [](const std::filesystem::path& path)
   {
      auto name = path.filename().wstring();
      std::ranges::transform(name, name.begin(), [](wchar_t character) { return static_cast<wchar_t>(std::towlower(character)); });
      return name;
   };
   return lower(first) == lower(second);
}
}  // namespace

std::vector<std::string> readLevelNames(const std::filesystem::path& data_directory)
{
   const auto levels = readJsonFile(data_directory / "config" / "levels.json");
   if (!levels.is_array())
   {
      return {};
   }

   std::vector<std::string> level_names;
   for (const auto& level : levels)
   {
      const auto level_name_it = level.find("levelname");
      if ((level_name_it != level.end()) && level_name_it->is_string())
      {
         level_names.push_back(level_name_it->get<std::string>());
      }
   }

   return level_names;
}

std::string levelLabel(const std::string& level_name)
{
   // "data/level-catacombs/level.json" reads best as its directory, "level-catacombs"
   const auto directory_name = std::filesystem::path(level_name).parent_path().filename().string();
   return directory_name.empty() ? level_name : directory_name;
}

std::optional<std::filesystem::path> readLevelMap(const std::filesystem::path& data_directory, const std::string& level_name)
{
   // level names and the maps they name are relative to the game directory, which holds data
   const auto game_directory = data_directory.parent_path();
   const auto level = readJsonFile(game_directory / pathFromUtf8(level_name));
   if (!level.is_object())
   {
      return std::nullopt;
   }

   const auto map_it = level.find("filename");
   if ((map_it == level.end()) || !map_it->is_string())
   {
      return std::nullopt;
   }

   return game_directory / pathFromUtf8(map_it->get<std::string>());
}

std::optional<LevelOfMap> findLevelOfMap(const std::filesystem::path& data_directory, const std::filesystem::path& map_file)
{
   std::vector<std::string> levels_with_same_file_name;
   for (const auto& level_name : readLevelNames(data_directory))
   {
      const auto level_map = readLevelMap(data_directory, level_name);
      if (!level_map.has_value())
      {
         continue;
      }

      std::error_code error;
      if (std::filesystem::equivalent(*level_map, map_file, error))
      {
         return LevelOfMap{._level_name = level_name, ._is_same_file = true};
      }

      if (isSameFileName(*level_map, map_file))
      {
         levels_with_same_file_name.push_back(level_name);
      }
   }

   // two levels with a map of that name leave no way to tell which one is meant
   if (levels_with_same_file_name.size() != 1)
   {
      return std::nullopt;
   }

   return LevelOfMap{._level_name = levels_with_same_file_name.front(), ._is_same_file = false};
}
