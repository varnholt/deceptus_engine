#include "levelselection.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <string>
#include <string_view>

namespace
{
constexpr std::array<std::string_view, 2> directories_without_levels{"config", "sprites"};

std::string toForwardSlashes(std::string path)
{
   std::ranges::replace(path, '\\', '/');
   return path;
}

void writeSaveEntry(std::ofstream& file, const LevelEntry& level)
{
   file << "{\n";
   file << "   \"checkpoint\" : 0,\n";
   file << "   \"levelindex\" : " << level._index << ",\n";
   file << "   \"playerinfo\" : {\"name\" : \"" << level._directory.filename().string() << "\"}\n";
   file << "}";
}
}  // namespace

std::vector<LevelEntry> findLevels(const std::filesystem::path& data_directory)
{
   std::vector<LevelEntry> levels;

   for (const auto& candidate : std::filesystem::directory_iterator(data_directory))
   {
      const auto directory_name = candidate.path().filename().string();
      if (!candidate.is_directory() || std::ranges::find(directories_without_levels, directory_name) != directories_without_levels.end())
      {
         continue;
      }

      const auto level_json_path = candidate.path() / "level.json";
      if (std::filesystem::is_regular_file(level_json_path))
      {
         levels.push_back({candidate.path(), level_json_path, static_cast<int>(levels.size()), std::nullopt});
      }
   }

   return levels;
}

void writeLevelConfiguration(const std::vector<LevelEntry>& levels, const std::filesystem::path& data_directory)
{
   std::ofstream file(data_directory / "config" / "levels.json");
   file << "[\n";

   for (auto level_index = 0u; level_index < levels.size(); level_index++)
   {
      // levels.json names levels relative to the game's working directory, which holds data/
      const auto relative_path = levels[level_index]._level_json_path.lexically_relative(data_directory.parent_path());
      file << "   {\"levelname\" : \"" << toForwardSlashes(relative_path.string()) << "\"}";
      file << ((level_index + 1 < levels.size()) ? ",\n" : "\n");
   }

   file << "]";
}

void writeSaveState(const std::vector<LevelEntry>& levels, const std::filesystem::path& data_directory)
{
   std::ofstream file(data_directory / "config" / "savestate.json");
   file << "[\n";

   auto written_count = 0;
   for (auto slot = 1; slot <= save_slot_count; slot++)
   {
      const auto level = std::ranges::find(levels, std::optional<int>{slot}, &LevelEntry::_save_slot);
      if (level == levels.end())
      {
         continue;
      }

      file << ((written_count > 0) ? ",\n" : "");
      writeSaveEntry(file, *level);
      written_count++;
   }

   file << "\n]\n";
}
