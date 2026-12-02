#include "cutscenedocument.h"

#include <fstream>
#include <optional>
#include <utility>

#include "json/json.hpp"

namespace
{
constexpr auto json_indentation = 3;

// the engine's json copy predates json::contains()
bool hasKey(const nlohmann::json& json_entry, const char* key)
{
   return json_entry.count(key) > 0;
}

std::string readString(const nlohmann::json& json_entry, const char* key, const std::string& default_value)
{
   return hasKey(json_entry, key) ? json_entry.at(key).get<std::string>() : default_value;
}

float readFloat(const nlohmann::json& json_entry, const char* key, float default_value)
{
   return hasKey(json_entry, key) ? json_entry.at(key).get<float>() : default_value;
}

int32_t readInteger(const nlohmann::json& json_entry, const char* key, int32_t default_value)
{
   return hasKey(json_entry, key) ? json_entry.at(key).get<int32_t>() : default_value;
}

bool readBool(const nlohmann::json& json_entry, const char* key, bool default_value)
{
   return hasKey(json_entry, key) ? json_entry.at(key).get<bool>() : default_value;
}

/// \brief reads one entry; fields the entry does not have keep the CutsceneEntry defaults
/// \return the entry, or nothing when it has no action
std::optional<CutsceneEntry> readEntry(const nlohmann::json& json_entry)
{
   CutsceneEntry entry;

   if (hasKey(json_entry, "at"))
   {
      entry._trigger_type = TriggerType::At;
      entry._at_time = json_entry.at("at").get<float>();
   }
   else if (hasKey(json_entry, "on"))
   {
      entry._trigger_type = TriggerType::On;
      entry._on_event = json_entry.at("on").get<std::string>();
      entry._delay = readFloat(json_entry, "delay", entry._delay);
   }

   if (!hasKey(json_entry, "action"))
   {
      return std::nullopt;
   }

   entry._action_type = stringToActionType(json_entry.at("action").get<std::string>());

   entry._x = readFloat(json_entry, "x", entry._x);
   entry._y = readFloat(json_entry, "y", entry._y);
   entry._name = readString(json_entry, "name", entry._name);
   entry._animation = readString(json_entry, "animation", entry._animation);
   entry._animation_file = readString(json_entry, "animation_file", entry._animation_file);
   entry._looped = readBool(json_entry, "looped", entry._looped);
   entry._visible = readBool(json_entry, "visible", entry._visible);
   entry._speed = readFloat(json_entry, "speed", entry._speed);
   entry._event = readString(json_entry, "event", entry._event);
   entry._factor = readFloat(json_entry, "factor", entry._factor);
   entry._duration_s = readFloat(json_entry, "duration_s", entry._duration_s);
   entry._easing = readString(json_entry, "easing", entry._easing);
   entry._file = readString(json_entry, "file", entry._file);
   entry._transition = readString(json_entry, "transition", entry._transition);
   entry._duration_ms = readInteger(json_entry, "duration_ms", entry._duration_ms);
   entry._post_action = readString(json_entry, "post_action", entry._post_action);
   entry._id = readString(json_entry, "id", entry._id);

   return entry;
}

nlohmann::json writeEntry(const CutsceneEntry& entry)
{
   nlohmann::json json_entry;

   if (entry._trigger_type == TriggerType::At)
   {
      json_entry["at"] = entry._at_time;
   }
   else
   {
      json_entry["on"] = entry._on_event;
      if (entry._delay > 0.0f)
      {
         json_entry["delay"] = entry._delay;
      }
   }

   json_entry["action"] = actionTypeToString(entry._action_type);

   switch (entry._action_type)
   {
      case ActionType::SetCameraPosition:
      {
         json_entry["x"] = entry._x;
         json_entry["y"] = entry._y;
         break;
      }
      case ActionType::MoveCamera:
      {
         json_entry["x"] = entry._x;
         json_entry["y"] = entry._y;
         json_entry["duration_s"] = entry._duration_s;
         json_entry["easing"] = entry._easing;
         if (!entry._event.empty())
         {
            json_entry["event"] = entry._event;
         }
         break;
      }
      case ActionType::SetZoom:
      {
         json_entry["factor"] = entry._factor;
         break;
      }
      case ActionType::PlayMusic:
      {
         json_entry["file"] = entry._file;
         json_entry["transition"] = entry._transition;
         json_entry["duration_ms"] = entry._duration_ms;
         json_entry["post_action"] = entry._post_action;
         break;
      }
      case ActionType::PlaySound:
      {
         json_entry["id"] = entry._id;
         break;
      }
      case ActionType::CreateSprite:
      {
         json_entry["name"] = entry._name;
         json_entry["animation_file"] = entry._animation_file;
         json_entry["animation"] = entry._animation;
         json_entry["x"] = entry._x;
         json_entry["y"] = entry._y;
         json_entry["looped"] = entry._looped;
         break;
      }
      case ActionType::DestroySprite:
      {
         json_entry["name"] = entry._name;
         break;
      }
      case ActionType::SetSpriteAnimation:
      {
         json_entry["name"] = entry._name;
         json_entry["animation"] = entry._animation;
         json_entry["looped"] = entry._looped;
         break;
      }
      case ActionType::SetSpriteVisible:
      {
         json_entry["name"] = entry._name;
         json_entry["visible"] = entry._visible;
         break;
      }
      case ActionType::MoveSprite:
      {
         json_entry["name"] = entry._name;
         json_entry["x"] = entry._x;
         json_entry["y"] = entry._y;
         json_entry["speed"] = entry._speed;
         if (!entry._event.empty())
         {
            json_entry["event"] = entry._event;
         }
         break;
      }
      case ActionType::FadeIn:
      case ActionType::FadeOut:
      {
         json_entry["speed"] = entry._speed;
         break;
      }
      case ActionType::ShowDialogue:
      {
         json_entry["id"] = entry._id;
         break;
      }
      case ActionType::SetPlayerVisible:
      case ActionType::SetInfoLayerVisible:
      {
         json_entry["visible"] = entry._visible;
         break;
      }
      case ActionType::UnlockCamera:
      case ActionType::NextLevel:
      {
         break;
      }
   }

   return json_entry;
}
}  // namespace

bool CutsceneDocument::load(const std::string& path)
{
   std::ifstream input_file(path);
   if (!input_file.is_open())
   {
      return false;
   }

   // the entries are read into a separate list so a file that fails halfway, e.g. with a
   // string where a number belongs, leaves the open document untouched
   std::vector<CutsceneEntry> entries;
   try
   {
      nlohmann::json json_data;
      input_file >> json_data;

      for (const auto& json_entry : json_data)
      {
         if (const auto entry = readEntry(json_entry))
         {
            entries.push_back(*entry);
         }
      }
   }
   catch (const nlohmann::json::exception&)
   {
      return false;
   }

   _entries = std::move(entries);
   _filepath = path;
   _modified = false;
   return true;
}

bool CutsceneDocument::save(const std::string& path) const
{
   nlohmann::json json_array = nlohmann::json::array();

   for (const auto& entry : _entries)
   {
      json_array.push_back(writeEntry(entry));
   }

   std::ofstream out_file(path);
   if (!out_file.is_open())
   {
      return false;
   }
   out_file << json_array.dump(json_indentation);
   return true;
}

void CutsceneDocument::reset()
{
   _entries.clear();
   _filepath.clear();
   _modified = false;
}
