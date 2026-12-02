#include "scriptreferencecheck.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <regex>
#include <set>

namespace
{
// the pseudo layer a script names to switch an image layer rather than an object
constexpr auto image_layer_group = "imagelayers";
constexpr auto dialogue_layer = "dialogues";
constexpr auto lua_comment_start = "--";

/// \brief the names a script can resolve against, by the layer they are in
struct MapNames
{
   std::map<std::string, std::set<std::string>> _object_names_by_layer;
   std::set<std::string> _image_layer_names;
   std::set<std::string> _object_names;  //!< of every layer
};

/// \brief the unresolved names found so far, each with the script lines that use it
struct ScriptScan
{
   void addLookup(bool is_resolved, std::string message, FindingLocation location)
   {
      _lookup_count++;
      if (!is_resolved)
      {
         _locations_by_message[std::move(message)].push_back(std::move(location));
      }
   }

   int _lookup_count = 0;
   std::map<std::string, std::vector<FindingLocation>> _locations_by_message;  //!< ordered, so the report reads alphabetically
};

MapNames collectMapNames(const XmlFile& map_file)
{
   MapNames names;
   for (const auto* object_group : findDescendants(*map_file._document, "objectgroup"))
   {
      auto& layer_names = names._object_names_by_layer[attributeText(*object_group, "name")];
      for (const auto* map_object : findDescendants(*object_group, "object"))
      {
         const auto object_name = attributeText(*map_object, "name");
         if (!object_name.empty())
         {
            layer_names.insert(object_name);
            names._object_names.insert(object_name);
         }
      }
   }

   for (const auto* image_layer : findDescendants(*map_file._document, "imagelayer"))
   {
      names._image_layer_names.insert(attributeText(*image_layer, "name"));
   }

   return names;
}

bool containsName(const std::map<std::string, std::set<std::string>>& names_by_layer, const std::string& layer, const std::string& name)
{
   const auto layer_names = names_by_layer.find(layer);
   return (layer_names != names_by_layer.end()) && layer_names->second.contains(name);
}

std::optional<std::string> readTextFile(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return std::nullopt;
   }

   return std::string{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// \brief the script with every comment removed and line breaks kept, so match offsets still
///        give line numbers; a commented-out call is not a reference
std::string removeComments(const std::string& script)
{
   std::string active_script;
   std::size_t line_start = 0;
   while (line_start <= script.size())
   {
      const auto line_end = std::min(script.find('\n', line_start), script.size());
      auto line = script.substr(line_start, line_end - line_start);

      const auto comment_position = line.find(lua_comment_start);
      if (comment_position != std::string::npos)
      {
         line.erase(comment_position);
      }

      if (!line.empty() && (line.back() == '\r'))
      {
         line.pop_back();
      }

      active_script += line;
      if (line_end < script.size())
      {
         active_script += '\n';
      }
      line_start = line_end + 1;
   }

   return active_script;
}

/// \brief where a match starts, with the script line it is on as the description
FindingLocation locateMatch(const std::filesystem::path& script_path, const std::string& active_script, std::ptrdiff_t match_position)
{
   const auto match_begin = active_script.begin() + match_position;
   const auto line_number = static_cast<int>(std::count(active_script.begin(), match_begin, '\n')) + 1;

   const auto line_start = active_script.rfind('\n', static_cast<std::size_t>(match_position));
   const auto text_start = (line_start == std::string::npos) ? 0 : (line_start + 1);
   const auto text_end = std::min(active_script.find('\n', static_cast<std::size_t>(match_position)), active_script.size());
   auto line_text = active_script.substr(text_start, text_end - text_start);

   const auto first_visible = line_text.find_first_not_of(" \t");
   line_text = (first_visible == std::string::npos) ? std::string{} : line_text.substr(first_visible);

   return {script_path, line_number, std::move(line_text)};
}

template <typename OnMatch>
void forEachMatch(const std::string& active_script, const std::regex& pattern, OnMatch on_match)
{
   for (auto match = std::sregex_iterator(active_script.begin(), active_script.end(), pattern); match != std::sregex_iterator(); ++match)
   {
      on_match(*match);
   }
}

void scanMechanismCalls(const std::string& active_script, const MapNames& names, const std::filesystem::path& script_path, ScriptScan& scan)
{
   static const std::regex pattern(R"re((setMechanism(?:Enabled|Visible))\(\s*"([^"]+)"\s*,\s*\w+\s*,\s*"([^"]+)"\s*\))re");

   forEachMatch(
      active_script,
      pattern,
      [&](const std::smatch& match)
      {
         const auto call = match.str(1);
         const auto name = match.str(2);
         const auto layer = match.str(3);
         const auto is_resolved = (layer == image_layer_group) ? names._image_layer_names.contains(name)
                                                               : containsName(names._object_names_by_layer, layer, name);

         scan.addLookup(
            is_resolved,
            std::format("{}(\"{}\", ..., \"{}\") -> no such object in layer \"{}\"", call, name, layer, layer),
            locateMatch(script_path, active_script, match.position(0))
         );
      }
   );
}

void scanDialogueCalls(const std::string& active_script, const MapNames& names, const std::filesystem::path& script_path, ScriptScan& scan)
{
   static const std::regex pattern(R"re(showDialogue\(\s*"([^"]+)"\s*\))re");

   forEachMatch(
      active_script,
      pattern,
      [&](const std::smatch& match)
      {
         const auto name = match.str(1);
         scan.addLookup(
            containsName(names._object_names_by_layer, dialogue_layer, name),
            std::format("showDialogue(\"{}\") -> no such object in layer \"{}\"", name, dialogue_layer),
            locateMatch(script_path, active_script, match.position(0))
         );
      }
   );
}

void scanEventDispatch(const std::string& active_script, const MapNames& names, const std::filesystem::path& script_path, ScriptScan& scan)
{
   static const std::regex pattern(R"re(object_id\s*==\s*"([^"]+)")re");

   forEachMatch(
      active_script,
      pattern,
      [&](const std::smatch& match)
      {
         const auto name = match.str(1);
         scan.addLookup(
            names._object_names.contains(name),
            std::format("object_id == \"{}\" -> no object with that name anywhere in the map", name),
            locateMatch(script_path, active_script, match.position(0))
         );
      }
   );
}
}  // namespace

LevelCheckResult checkScriptReferences(const XmlFile& map_file, const std::filesystem::path& script_path)
{
   LevelCheckResult result{._check = LevelCheck::ScriptReferences};

   const auto script = readTextFile(script_path);
   if (!script.has_value())
   {
      result._summary = "no name lookups";
      result._findings.push_back({"the level script cannot be read", {{script_path, 0, {}}}});
      return result;
   }

   const auto names = collectMapNames(map_file);
   const auto active_script = removeComments(*script);

   ScriptScan scan;
   scanMechanismCalls(active_script, names, script_path, scan);
   scanDialogueCalls(active_script, names, script_path, scan);
   scanEventDispatch(active_script, names, script_path, scan);

   result._summary = std::format("{} name lookups", scan._lookup_count);
   for (auto& [message, locations] : scan._locations_by_message)
   {
      result._findings.push_back({message, std::move(locations)});
   }

   return result;
}
