#include "propertynamecheck.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <numeric>
#include <optional>
#include <ranges>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "enginenames.h"

namespace
{
constexpr auto enemy_script_directory = "data/scripts/enemies";
constexpr auto script_property = "script";

// a longer distance suggests names that have nothing to do with the mistyped one
constexpr auto maximum_typo_distance = size_t{2};
constexpr auto minimum_typo_length = size_t{5};

using Names = std::set<std::string, std::less<>>;

bool isDigit(char character)
{
   return std::isdigit(static_cast<unsigned char>(character)) != 0;
}

/// \return the name without the number it starts or ends with; the engine puts the number in at runtime
std::string_view withoutNumber(std::string_view name)
{
   const auto first = std::ranges::find_if_not(name, isDigit);
   if (first != name.begin())
   {
      return {first, name.end()};
   }

   while (!name.empty() && isDigit(name.back()))
   {
      name.remove_suffix(1);
   }
   return name;
}

bool isEngineName(std::string_view name)
{
   // the header is sorted by cmake, which need not be the order of string_view
   static const auto names = std::set<std::string_view>(engine_names.begin(), engine_names.end());
   const auto unnumbered_name = withoutNumber(name);
   return unnumbered_name.empty() || names.contains(name) || names.contains(unnumbered_name);
}

std::string readText(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// \brief adds every identifier of the script and of the scripts it requires
void collectScriptNames(
   const std::filesystem::path& script_file,
   const std::filesystem::path& game_directory,
   std::set<std::filesystem::path>& visited_files,
   Names& names
)
{
   if (!visited_files.insert(script_file).second)
   {
      return;
   }

   static const std::regex comment_pattern{"--[^\\n]*"};
   static const std::regex identifier_pattern{"[A-Za-z_][A-Za-z0-9_]*"};
   static const std::regex require_pattern{"require\\s*\\(?\\s*[\"']([^\"']+)[\"']"};

   const auto script = std::regex_replace(readText(script_file), comment_pattern, "");
   for (std::sregex_iterator match{script.begin(), script.end(), identifier_pattern}; match != std::sregex_iterator{}; ++match)
   {
      names.insert(match->str());
   }

   for (std::sregex_iterator match{script.begin(), script.end(), require_pattern}; match != std::sregex_iterator{}; ++match)
   {
      collectScriptNames(game_directory / pathFromUtf8((*match)[1].str() + ".lua"), game_directory, visited_files, names);
   }
}

std::string findScript(const tinyxml2::XMLNode& node)
{
   for (const auto* property : findDescendants(node, "property"))
   {
      if (attributeText(*property, "name") == script_property)
      {
         return attributeText(*property, "value");
      }
   }

   return {};
}

/// \return the enemy script of the object, which may come from the object's template
std::string findObjectScript(const tinyxml2::XMLElement& map_object, const std::filesystem::path& map_directory)
{
   const auto script = findScript(map_object);
   const auto template_file_name = attributeText(map_object, "template");
   if (!script.empty() || template_file_name.empty())
   {
      return script;
   }

   const auto template_file = loadXmlFile(map_directory / pathFromUtf8(template_file_name));
   return template_file.has_value() ? findScript(*template_file->_document) : std::string{};
}

/// \return how many characters have to be inserted, removed or replaced to turn one name into the other
size_t editDistance(std::string_view left, std::string_view right)
{
   std::vector<size_t> distances(right.size() + 1);
   std::iota(distances.begin(), distances.end(), size_t{0});

   for (auto left_index = size_t{0}; left_index < left.size(); left_index++)
   {
      auto diagonal = distances[0];
      distances[0] = left_index + 1;
      for (auto right_index = size_t{0}; right_index < right.size(); right_index++)
      {
         const auto replaced = diagonal + ((left[left_index] == right[right_index]) ? 0 : 1);
         diagonal = distances[right_index + 1];
         distances[right_index + 1] = std::min({replaced, diagonal + 1, distances[right_index] + 1});
      }
   }

   return distances.back();
}

std::optional<std::string> findSimilarName(std::string_view name, const Names& script_names)
{
   if (name.size() < minimum_typo_length)
   {
      return std::nullopt;
   }

   std::optional<std::string> similar_name;
   auto shortest_distance = maximum_typo_distance + 1;
   const auto compare = [&](std::string_view candidate)
   {
      const auto distance = editDistance(name, candidate);
      if (distance < shortest_distance)
      {
         shortest_distance = distance;
         similar_name = candidate;
      }
   };

   // a leading underscore marks a script's own variables, which are no properties
   std::ranges::for_each(script_names | std::views::filter([](const auto& candidate) { return candidate.front() != '_'; }), compare);
   std::ranges::for_each(engine_names, compare);
   return similar_name;
}
}  // namespace

LevelCheckResult checkPropertyNames(const XmlFile& map_file, const std::filesystem::path& game_directory)
{
   std::map<std::string, Names> names_by_script;
   std::map<std::pair<std::string, std::string>, LevelCheckFinding> unread_properties;
   auto property_count = 0;

   for (const auto* object_group : findDescendants(*map_file._document, "objectgroup"))
   {
      const auto layer = attributeText(*object_group, "name");
      for (const auto* map_object : findDescendants(*object_group, "object"))
      {
         const auto script = findObjectScript(*map_object, map_file._path.parent_path());
         const auto [script_names, is_new_script] = names_by_script.try_emplace(script);
         if (is_new_script && !script.empty())
         {
            std::set<std::filesystem::path> visited_files;
            const auto script_file = game_directory / enemy_script_directory / pathFromUtf8(script);
            collectScriptNames(script_file, game_directory, visited_files, script_names->second);
         }

         for (const auto* property : findDescendants(*map_object, "property"))
         {
            property_count++;
            const auto name = attributeText(*property, "name");
            if (isEngineName(name) || script_names->second.contains(name))
            {
               continue;
            }

            auto& finding = unread_properties[{name, script}];
            if (finding._locations.empty())
            {
               const auto similar_name = findSimilarName(withoutNumber(name), script_names->second);
               finding._message = std::format(
                  "\"{}\" is read by neither the engine{}{}",
                  name,
                  script.empty() ? " nor a script" : std::format(" nor {}", script),
                  similar_name.has_value() ? std::format(", did you mean \"{}\"?", *similar_name) : std::string{}
               );
            }
            finding._locations.push_back(
               {map_file._path,
                property->GetLineNum(),
                std::format("layer \"{}\" id {} name \"{}\"", layer, attributeText(*map_object, "id"), attributeText(*map_object, "name"))}
            );
         }
      }
   }

   LevelCheckResult result{._check = LevelCheck::PropertyNames, ._summary = std::format("{} object properties", property_count)};
   for (auto& [key, finding] : unread_properties)
   {
      result._findings.push_back(std::move(finding));
   }

   return result;
}
