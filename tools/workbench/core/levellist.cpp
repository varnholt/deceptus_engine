#include "levellist.h"

#include <fstream>
#include <iterator>

#include "json/json.hpp"

std::vector<std::string> readLevelNames(const std::filesystem::path& data_directory)
{
   std::ifstream file(data_directory / "config" / "levels.json", std::ios::binary);
   if (!file)
   {
      return {};
   }

   const std::string contents{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
   const auto levels = nlohmann::json::parse(contents, nullptr, false);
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
