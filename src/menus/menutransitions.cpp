#include "menutransitions.h"

#include "framework/tools/assetsource.h"
#include "framework/tools/filewatcher.h"
#include "framework/tools/log.h"

#include "json/json.hpp"

#include <array>
#include <cstdint>
#include <map>

namespace
{

using json = nlohmann::json;

constexpr auto any_screen = "*";

const std::map<std::string, ScreenSwapStyle::Effect> effects{
   {"cut", ScreenSwapStyle::Effect::Cut},
   {"crossfade", ScreenSwapStyle::Effect::Crossfade},
   {"fade_through_color", ScreenSwapStyle::Effect::FadeThroughColor},
   {"slide", ScreenSwapStyle::Effect::Slide},
   {"wipe", ScreenSwapStyle::Effect::Wipe},
};

const std::map<std::string, ScreenSwapStyle::Direction> directions{
   {"left", ScreenSwapStyle::Direction::Left},
   {"right", ScreenSwapStyle::Direction::Right},
   {"up", ScreenSwapStyle::Direction::Up},
   {"down", ScreenSwapStyle::Direction::Down},
};

/// \brief reads "#rrggbb" or "#rrggbbaa".
std::optional<sf::Color> parseColor(const std::string& text)
{
   if ((text.size() != 7 && text.size() != 9) || (text[0] != '#'))
   {
      return std::nullopt;
   }

   const auto value = std::stoul(text.substr(1), nullptr, 16);
   if (text.size() == 7)
   {
      return sf::Color{static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)};
   }

   return sf::Color{
      static_cast<uint8_t>(value >> 24), static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)
   };
}

/// \brief returns base with every value the json object gives replaced; unknown names are reported and skipped.
ScreenSwapStyle readStyle(const json& object, const ScreenSwapStyle& base)
{
   auto style = base;

   if (object.count("effect") > 0)
   {
      const auto name = object.at("effect").get<std::string>();
      const auto it = effects.find(name);
      if (it != effects.end())
      {
         style._effect = it->second;
      }
      else
      {
         Log::Error() << "menu transitions: unknown effect '" << name << "'";
      }
   }

   if (object.count("duration_s") > 0)
   {
      style._duration_s = object.at("duration_s").get<float>();
   }

   if (object.count("easing") > 0)
   {
      const auto name = object.at("easing").get<std::string>();
      const auto curve = Easing::fromName(name);
      if (curve.has_value())
      {
         style._curve = curve.value();
      }
      else
      {
         Log::Error() << "menu transitions: unknown easing '" << name << "'";
      }
   }

   if (object.count("direction") > 0)
   {
      const auto name = object.at("direction").get<std::string>();
      const auto it = directions.find(name);
      if (it != directions.end())
      {
         style._direction = it->second;
      }
      else
      {
         Log::Error() << "menu transitions: unknown direction '" << name << "'";
      }
   }

   if (object.count("color") > 0)
   {
      const auto text = object.at("color").get<std::string>();
      const auto color = parseColor(text);
      if (color.has_value())
      {
         style._color = color.value();
      }
      else
      {
         Log::Error() << "menu transitions: color '" << text << "' is not #rrggbb or #rrggbbaa";
      }
   }

   return style;
}

}  // namespace

MenuTransitions::MenuTransitions() = default;

MenuTransitions::~MenuTransitions() = default;

void MenuTransitions::load(const std::filesystem::path& path)
{
   _path = path;
   _default = {};
   _rules.clear();

   const auto file_data = AssetSource::readFile(path);
   if (!file_data.has_value())
   {
      Log::Warning() << "menu transitions: " << path.string() << " not found, menu screens switch without transition";
      return;
   }

   try
   {
      const auto config = json::parse(*file_data);

      if (config.count("default") > 0)
      {
         _default = readStyle(config.at("default"), _default);
      }

      if (config.count("transitions") > 0)
      {
         for (const auto& entry : config.at("transitions"))
         {
            Rule rule;
            rule._from = entry.value("from", std::string{any_screen});
            rule._to = entry.value("to", std::string{any_screen});
            rule._style = readStyle(entry, _default);
            _rules.push_back(rule);
         }
      }
   }
   catch (const std::exception& exception)
   {
      Log::Error() << "menu transitions: " << path.string() << " could not be read: " << exception.what();
      _default = {};
      _rules.clear();
   }

#ifdef DEVELOPMENT_MODE
   _file_watcher = std::make_unique<FileWatcher>();
   _file_watcher->start(path, "menu transitions");
#endif
}

void MenuTransitions::reloadIfChanged()
{
   if (_file_watcher && _file_watcher->modified())
   {
      Log::Info() << "menu transitions: reloading " << _path.string();
      load(_path);
   }
}

ScreenSwapStyle MenuTransitions::find(const std::string& from, const std::string& to) const
{
   // the most specific rule wins: both screens named, then only the one that goes, then only the one that comes
   const std::array<std::pair<std::string, std::string>, 3> candidates{
      std::pair{from, to},
      std::pair{from, std::string{any_screen}},
      std::pair{std::string{any_screen}, to},
   };

   for (const auto& [candidate_from, candidate_to] : candidates)
   {
      for (const auto& rule : _rules)
      {
         if ((rule._from == candidate_from) && (rule._to == candidate_to))
         {
            return rule._style;
         }
      }
   }

   return _default;
}
