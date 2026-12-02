#include "duplicatenamecheck.h"

#include <format>
#include <map>

namespace
{
constexpr auto unknown_value = "?";
constexpr auto unnamed_layer = "<unnamed layer>";
}  // namespace

LevelCheckResult checkDuplicateObjectNames(const XmlFile& map_file)
{
   // ordered by name, so the report reads alphabetically
   std::map<std::string, std::vector<FindingLocation>> locations_by_name;
   auto named_object_count = 0;

   for (const auto* object_group : findDescendants(*map_file._document, "objectgroup"))
   {
      const auto layer_name = attributeText(*object_group, "name", unnamed_layer);
      for (const auto* map_object : findDescendants(*object_group, "object"))
      {
         const auto object_name = attributeText(*map_object, "name");
         if (object_name.empty())
         {
            continue;
         }

         named_object_count++;
         locations_by_name[object_name].push_back(
            {map_file._path,
             map_object->GetLineNum(),
             std::format(
                "id {} layer \"{}\" @ ({}, {})",
                attributeText(*map_object, "id", unknown_value),
                layer_name,
                attributeText(*map_object, "x", unknown_value),
                attributeText(*map_object, "y", unknown_value)
             )}
         );
      }
   }

   LevelCheckResult result{._check = LevelCheck::DuplicateObjectNames, ._summary = std::format("{} named objects", named_object_count)};
   for (auto& [object_name, locations] : locations_by_name)
   {
      if (locations.size() > 1)
      {
         result._findings.push_back({std::format("\"{}\" used {} times", object_name, locations.size()), std::move(locations)});
      }
   }

   return result;
}
