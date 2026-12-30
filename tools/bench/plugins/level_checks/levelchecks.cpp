#include "levelchecks.h"

#include <algorithm>
#include <fstream>
#include <iterator>

#include "json/json.hpp"

#include "duplicatenamecheck.h"
#include "filereferencecheck.h"
#include "propertynamecheck.h"
#include "scriptreferencecheck.h"
#include "xmlfile.h"

namespace
{
constexpr auto level_script_name = "level.lua";
constexpr auto map_file_key = "filename";

LevelCheckResult runCheck(LevelCheck check, const XmlFile& map_file, const LevelFiles& level_files)
{
   switch (check)
   {
      case LevelCheck::DuplicateObjectNames:
         return checkDuplicateObjectNames(map_file);
      case LevelCheck::ScriptReferences:
         if (level_files._script_file.empty())
         {
            return {._check = check, ._summary = "no level script"};
         }
         return checkScriptReferences(map_file, level_files._script_file);
      case LevelCheck::PropertyNames:
         return checkPropertyNames(map_file, level_files._game_directory);
      case LevelCheck::FileReferences:
         break;
   }

   return checkFileReferences(map_file, level_files._game_directory);
}
}  // namespace

std::string_view levelCheckName(LevelCheck check)
{
   switch (check)
   {
      case LevelCheck::DuplicateObjectNames:
         return "duplicate_names";
      case LevelCheck::ScriptReferences:
         return "script_references";
      case LevelCheck::PropertyNames:
         return "property_names";
      case LevelCheck::FileReferences:
         break;
   }

   return "file_references";
}

std::string_view levelCheckTitle(LevelCheck check)
{
   switch (check)
   {
      case LevelCheck::DuplicateObjectNames:
         return "Duplicate Object Names";
      case LevelCheck::ScriptReferences:
         return "Script References";
      case LevelCheck::PropertyNames:
         return "Property Names";
      case LevelCheck::FileReferences:
         break;
   }

   return "File References";
}

std::optional<LevelCheck> findLevelCheck(std::string_view name)
{
   const auto check = std::ranges::find(all_level_checks, name, levelCheckName);
   return (check != all_level_checks.end()) ? std::optional{*check} : std::nullopt;
}

std::filesystem::path findLevelScript(const std::filesystem::path& map_file)
{
   const auto script_file = map_file.parent_path() / level_script_name;
   std::error_code error;
   return std::filesystem::is_regular_file(script_file, error) ? script_file : std::filesystem::path{};
}

std::expected<LevelFiles, std::string>
readLevelFiles(const std::filesystem::path& level_description, const std::filesystem::path& game_directory)
{
   const auto description_path = game_directory / level_description;
   std::ifstream file(description_path, std::ios::binary);
   if (!file)
   {
      return std::unexpected(utf8FromPath(description_path) + " cannot be opened");
   }

   const std::string contents{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
   const auto description = nlohmann::json::parse(contents, nullptr, false);
   const auto map_file_it = description.is_object() ? description.find(map_file_key) : description.end();
   if (!description.is_object() || (map_file_it == description.end()) || !map_file_it->is_string())
   {
      return std::unexpected(utf8FromPath(description_path) + " names no map file");
   }

   // the engine reads the map relative to the game directory and the script from the map's directory
   const auto map_file = game_directory / pathFromUtf8(map_file_it->get<std::string>());
   return LevelFiles{map_file, findLevelScript(map_file), game_directory};
}

std::vector<LevelCheckResult> runLevelChecks(const LevelFiles& level_files, std::span<const LevelCheck> checks)
{
   std::vector<LevelCheckResult> results;
   const auto map_file = loadXmlFile(level_files._map_file);

   for (const auto check : checks)
   {
      if (!map_file.has_value())
      {
         results.push_back({check, "map not read", {{map_file.error(), {{level_files._map_file, 0, {}}}}}});
         continue;
      }

      results.push_back(runCheck(check, *map_file, level_files));
   }

   return results;
}
