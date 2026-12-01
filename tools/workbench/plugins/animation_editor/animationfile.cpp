#include "animationfile.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>
#include <sstream>

namespace
{
constexpr auto top_level_depth = 1;
constexpr auto animation_indent = "   ";
constexpr auto field_indent = "      ";

const std::string frame_size_key = "frame_size";
const std::string frame_offset_key = "frame_offset";
const std::string origin_key = "origin";
const std::string frame_durations_key = "frame_durations";
const std::string texture_key = "texture";
const std::string sprite_count_key = "sprite_count";

std::expected<std::string, std::string> readText(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return std::unexpected("unable to open " + path.string());
   }

   std::stringstream text;
   text << file.rdbuf();
   return text.str();
}

// nlohmann::json keeps object keys sorted, so the order of the animations in the file is
// recorded separately while parsing; the files group related animations by hand
std::vector<std::string> topLevelKeys(const std::string& text)
{
   std::vector<std::string> keys;
   const nlohmann::json::parser_callback_t record_top_level_keys =
      [&keys](int depth, nlohmann::json::parse_event_t event, nlohmann::json& parsed)
   {
      if ((event == nlohmann::json::parse_event_t::key) && (depth == top_level_depth))
      {
         keys.push_back(parsed.get<std::string>());
      }
      return true;
   };

   std::ignore = nlohmann::json::parse(text, record_top_level_keys);
   return keys;
}

AnimationDefinition readDefinition(const std::string& name, const nlohmann::json& entry)
{
   AnimationDefinition definition;
   definition._name = name;
   definition._frame_size = entry.at(frame_size_key).get<std::array<int32_t, 2>>();
   definition._frame_offset = entry.at(frame_offset_key).get<std::array<int32_t, 2>>();
   definition._origin = entry.at(origin_key).get<std::array<float, 2>>();
   definition._frame_durations_ms = entry.at(frame_durations_key).get<std::vector<int32_t>>();
   definition._texture_path = entry.at(texture_key).get<std::string>();
   definition._source = entry;
   return definition;
}

// the bundled json release predates json::contains
bool hasField(const nlohmann::json& entry, const std::string& key)
{
   return entry.count(key) > 0;
}

bool isAnimationEntry(const nlohmann::json& entry)
{
   return entry.is_object() && hasField(entry, frame_durations_key);
}

bool isAnimationDocument(const nlohmann::json& document)
{
   return document.is_object() && !document.empty() && std::ranges::all_of(document, isAnimationEntry);
}

// whole numbers are written without a fraction like most hand-written entries; other values
// take their shortest decimal spelling so 0.1f does not turn into 0.10000000149011612
nlohmann::json originComponent(float value)
{
   if (std::trunc(value) == value)
   {
      return static_cast<int64_t>(value);
   }

   return std::stod(std::format("{}", value));
}

// a value that reads back as the current one keeps its spelling, e.g. an origin of 36.0
template <typename Value>
void updateField(nlohmann::json& entry, const std::string& key, const Value& value, const nlohmann::json& replacement)
{
   if (hasField(entry, key) && (entry.at(key).get<Value>() == value))
   {
      return;
   }

   entry[key] = replacement;
}

nlohmann::json writeDefinition(const AnimationDefinition& definition)
{
   auto entry = definition._source;

   updateField(entry, frame_size_key, definition._frame_size, definition._frame_size);
   updateField(entry, frame_offset_key, definition._frame_offset, definition._frame_offset);
   updateField(
      entry,
      origin_key,
      definition._origin,
      nlohmann::json::array({originComponent(definition._origin[0]), originComponent(definition._origin[1])})
   );
   updateField(entry, frame_durations_key, definition._frame_durations_ms, definition._frame_durations_ms);
   updateField(entry, texture_key, definition._texture_path, definition._texture_path);

   // the engine counts frames by their durations; sprite_count is read by the lab scripts, so it
   // follows an edited frame count but an existing mismatch is left for whoever owns it
   const auto source_frame_count =
      hasField(definition._source, frame_durations_key) ? definition._source.at(frame_durations_key).size() : 0u;
   if (hasField(entry, sprite_count_key) && (definition._frame_durations_ms.size() != source_frame_count))
   {
      entry[sprite_count_key] = definition._frame_durations_ms.size();
   }

   return entry;
}

// arrays stay on one line as in the hand-written files
std::string formatValue(const nlohmann::json& value)
{
   if (!value.is_array())
   {
      return value.dump();
   }

   std::string text = "[";
   for (auto element = value.begin(); element != value.end(); ++element)
   {
      text += (element == value.begin()) ? "" : ", ";
      text += formatValue(*element);
   }
   return text + "]";
}

void formatEntry(std::string& text, const std::string& name, const nlohmann::json& entry)
{
   text += std::format("{}{}: {{\n", animation_indent, nlohmann::json(name).dump());

   for (auto field = entry.begin(); field != entry.end(); ++field)
   {
      const auto separator = (std::next(field) == entry.end()) ? "" : ",";
      text += std::format("{}{}: {}{}\n", field_indent, nlohmann::json(field.key()).dump(), formatValue(field.value()), separator);
   }

   text += animation_indent;
   text += "}";
}
}  // namespace

std::expected<AnimationFile, std::string> readAnimationFile(const std::filesystem::path& path)
{
   const auto text = readText(path);
   if (!text.has_value())
   {
      return std::unexpected(text.error());
   }

   AnimationFile animation_file{path, {}};
   std::string current_name;

   try
   {
      const auto document = nlohmann::json::parse(*text);
      if (!isAnimationDocument(document))
      {
         return std::unexpected(path.string() + " holds no animation definitions");
      }

      for (const auto& name : topLevelKeys(*text))
      {
         current_name = name;
         animation_file._animations.push_back(readDefinition(name, document.at(name)));
      }
   }
   catch (const nlohmann::json::exception& error)
   {
      const auto location = current_name.empty() ? path.string() : std::format("{}, animation '{}'", path.string(), current_name);
      return std::unexpected(std::format("unable to read {}: {}", location, error.what()));
   }

   return animation_file;
}

std::string serializeAnimationFile(const AnimationFile& animation_file)
{
   std::string text = "{\n";

   for (const auto& definition : animation_file._animations)
   {
      text += (&definition == &animation_file._animations.front()) ? "" : ",\n";
      formatEntry(text, definition._name, writeDefinition(definition));
   }

   text += "\n}\n";
   return text;
}

std::expected<void, std::string> writeAnimationFile(const AnimationFile& animation_file)
{
   const auto text = serializeAnimationFile(animation_file);

   std::ofstream file(animation_file._path, std::ios::binary);
   file << text;

   if (!file)
   {
      return std::unexpected("unable to write " + animation_file._path.string());
   }

   return {};
}

std::vector<std::filesystem::path> findAnimationFiles(const std::filesystem::path& data_directory)
{
   std::vector<std::filesystem::path> animation_files;
   std::error_code error;

   for (const auto& entry : std::filesystem::recursive_directory_iterator(data_directory, error))
   {
      if (!entry.is_regular_file() || (entry.path().extension() != ".json"))
      {
         continue;
      }

      const auto text = readText(entry.path());
      if (text.has_value() && isAnimationDocument(nlohmann::json::parse(*text, nullptr, false)))
      {
         animation_files.push_back(entry.path());
      }
   }

   std::ranges::sort(animation_files);
   return animation_files;
}
