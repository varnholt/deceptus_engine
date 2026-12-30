#include "weather.h"

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxproperty.h"
#include "framework/tools/sfmlcompat.h"
#include "game/audio/audio.h"
#include "game/audio/soundrotation.h"
#include "game/io/valuereader.h"
#include "game/level/roomupdater.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"

#include <array>
#include "game/player/playerregistry.h"

#include <string>
#include <vector>

Weather::Weather(GameNode* parent) : GameNode(parent)
{
   setClassName(typeid(Weather).name());
}

std::string_view Weather::objectName() const
{
   return "Weather";
}

#ifdef DECEPTUS_VRSFML
void Weather::draw(sf::RenderTarget& target, sf::RenderTarget& normal)
{
   draw(target, normal, {});
}

void Weather::draw(sf::RenderTarget& target, sf::RenderTarget& normal, const sf::RenderStates& states)
{
   if (!_enabled)
   {
      return;
   }

   if (_wait_until_start_delay_elapsed)
   {
      return;
   }

   if (_limit_effect_to_room && !RoomUpdater::checkCurrentMatchesIds(getRoomIds()))
   {
      return;
   }

   const auto& player_rect = PlayerRegistry::getFirst()->getPixelRectFloat();
   const auto intersects = sf::findIntersection(_rect, player_rect).hasValue();
   if (intersects)
   {
      _overlay->draw(target, normal, states);
   }
}
#else
void Weather::draw(sf::RenderTarget& target, sf::RenderTarget& normal)
{
   if (!_enabled)
   {
      return;
   }

   if (_wait_until_start_delay_elapsed)
   {
      return;
   }

   if (_limit_effect_to_room && !RoomUpdater::checkCurrentMatchesIds(getRoomIds()))
   {
      return;
   }

   const auto& player_rect = PlayerRegistry::getFirst()->getPixelRectFloat();
   const auto intersects = _rect.findIntersection(player_rect).has_value();
   if (intersects)
   {
      _overlay->draw(target, normal);
   }
}

void Weather::draw(sf::RenderTarget& target, sf::RenderTarget& normal, const sf::RenderStates& /*states*/)
{
   draw(target, normal);
}
#endif

void Weather::updateWaitDelay(const sf::Time& dt, bool intersects)
{
   const auto draw_allowed = intersects && matchesRoom();

   // the first frame ever
   if (!_draw_allowed_in_previous_frame.has_value())
   {
      _draw_allowed_in_previous_frame = draw_allowed;

      // if we're already intersecting from the beginning, skip the delay
      if (draw_allowed)
      {
         _elapsed_since_intersect = _effect_start_delay.value_or(FloatSeconds(0));
      }
   }

   if (_effect_start_delay.has_value())
   {
      // reset elapsed time when intersection state changes
      if (draw_allowed && !_draw_allowed_in_previous_frame.value())
      {
         _elapsed_since_intersect = FloatSeconds(0);
      }
      else
      {
         _elapsed_since_intersect += FloatSeconds(dt.asSeconds());
      }

      _wait_until_start_delay_elapsed = _elapsed_since_intersect < _effect_start_delay.value();
   }

   _draw_allowed_in_previous_frame = draw_allowed;
}

bool Weather::matchesRoom() const
{
   if (!_limit_effect_to_room)
   {
      return true;
   }

   return RoomUpdater::checkCurrentMatchesIds(getRoomIds());
}

void Weather::update(const sf::Time& dt)
{
   if (!_enabled)
   {
      _active = false;
      if (_overlay)
      {
         _overlay->setAudioEnabled(false);
      }

      return;
   }

   const auto& player_rect = PlayerRegistry::getFirst()->getPixelRectFloat();
   const auto intersects = sfcompat::findIntersection(_rect, player_rect).has_value();
   updateWaitDelay(dt, intersects);

   _active = intersects && matchesRoom() && !_wait_until_start_delay_elapsed;

   // driven every frame rather than from the overlay itself: update() below only runs while active,
   // so the overlay would never see the transition back to inactive
   _overlay->setAudioEnabled(_active);

   if (_active)
   {
      _overlay->update(dt);
   }
}

std::optional<sf::FloatRect> Weather::getBoundingBoxPx()
{
   return _rect;
}

std::vector<RainOverlay::Landing> Weather::getRainLandings() const
{
   const auto rain = std::dynamic_pointer_cast<RainOverlay>(_overlay);
   return (_active && rain) ? rain->getLandings() : std::vector<RainOverlay::Landing>{};
}

void Weather::strikeThunder(const std::optional<std::string>& sample, const std::optional<float>& volume)
{
   auto thunderstorm = std::dynamic_pointer_cast<ThunderstormOverlay>(_overlay);
   if (!thunderstorm)
   {
      return;
   }

   thunderstorm->strike(sample, volume);
}

std::shared_ptr<Weather> Weather::deserialize(GameNode* parent, const GameDeserializeData& data)
{
   auto weather = std::make_shared<Weather>(parent);
   weather->setObjectId(data._tmx_object->_name);

   weather->_rect =
      sf::FloatRect{{data._tmx_object->_x_px, data._tmx_object->_y_px}, {data._tmx_object->_width_px, data._tmx_object->_height_px}};

   weather->setZ(static_cast<int32_t>(ZDepth::ForegroundMax));

   // generic settings
   if (data._tmx_object->_properties)
   {
      const auto& map = data._tmx_object->_properties->_map;
      const auto limit_effect_to_room_it = map.find("limit_effect_to_room");
      const auto effect_start_delay_s_it = map.find("effect_start_delay_s");
      const auto enabled = ValueReader::readValue<bool>("enabled", map).value_or(true);
      weather->setEnabled(enabled);

      if (limit_effect_to_room_it != map.end())
      {
         weather->_limit_effect_to_room = limit_effect_to_room_it->second->_value_bool.value();
      }

      if (effect_start_delay_s_it != map.end())
      {
         weather->_effect_start_delay = FloatSeconds(effect_start_delay_s_it->second->_value_float.value());
      }
   }

   // rain settings
   if (data._tmx_object->_name.rfind("rain", 0) == 0)
   {
      weather->_overlay = std::make_shared<RainOverlay>();

      if (data._tmx_object->_properties)
      {
         const auto& map = data._tmx_object->_properties->_map;
         const auto z_it = map.find("z");
         const auto collide_it = map.find("collide");
         const auto drop_count_it = map.find("drop_count");
         const auto fall_through_rate_it = map.find("fall_through_rate");

         if (z_it != map.end())
         {
            weather->setZ(z_it->second->_value_int.value());
         }

         RainOverlay::RainSettings settings;
         if (collide_it != map.end())
         {
            settings._collide = collide_it->second->_value_bool.value();
         }

         if (drop_count_it != map.end())
         {
            settings._drop_count = drop_count_it->second->_value_int.value();
         }

         if (fall_through_rate_it != map.end())
         {
            settings._fall_through_rate = fall_through_rate_it->second->_value_int.value();
         }

         const auto sound = ValueReader::readValue<std::string>("sound", map);
         if (sound.has_value())
         {
            settings._sound = sound.value();
            Audio::getInstance().addSample(settings._sound);
         }

         settings._sound_volume = ValueReader::readValue<float>("sound_volume", map).value_or(1.0f);
         settings._randomize_range_px = ValueReader::readValue<int32_t>("randomize_range_px", map);
         settings._randomize_offset_px = ValueReader::readValue<int32_t>("randomize_offset_px", map);

         std::dynamic_pointer_cast<RainOverlay>(weather->_overlay)->setSettings(settings);
      }
   }

   // thunderstorm settings
   if (data._tmx_object->_name.rfind("thunderstorm", 0) == 0)
   {
      weather->_overlay = std::make_shared<ThunderstormOverlay>();

      ThunderstormOverlay::ThunderstormSettings settings;

      if (data._tmx_object->_properties)
      {
         const auto& map = data._tmx_object->_properties->_map;
         const auto z_it = map.find("z");
         const auto thunderstorm_time_min_it = map.find("thunderstorm_time_s");
         const auto silence_time_it = map.find("silence_time_s");

         if (z_it != map.end())
         {
            weather->setZ(z_it->second->_value_int.value());
         }

         if (thunderstorm_time_min_it != map.end())
         {
            settings._thunderstorm_time_s = thunderstorm_time_min_it->second->_value_float.value();
         }

         if (silence_time_it != map.end())
         {
            settings._silence_time_s = silence_time_it->second->_value_float.value();
         }

         settings._thunder_delay_s = ValueReader::readValue<float>("thunder_delay_s", map).value_or(settings._thunder_delay_s);

         const auto sounds = ValueReader::readValue<std::string>("sounds", map);
         if (sounds.has_value())
         {
            settings._sounds = SoundList::parse(sounds.value());
            for (const auto& sound : settings._sounds)
            {
               Audio::getInstance().addSample(sound);
            }
         }

         settings._sound_volume = ValueReader::readValue<float>("sound_volume", map).value_or(1.0f);
      }

      const auto rect =
         sf::FloatRect{{data._tmx_object->_x_px, data._tmx_object->_y_px}, {data._tmx_object->_width_px, data._tmx_object->_height_px}};

      auto thunderstorm = std::dynamic_pointer_cast<ThunderstormOverlay>(weather->_overlay);
      thunderstorm->setRect(rect);
      thunderstorm->setSettings(settings);
   }

   return weather;
}

namespace
{
static constexpr std::array weather_properties{
   PropertyInfo{.name = "enabled", .type = "bool", .default_value = true},
   PropertyInfo{.name = "limit_effect_to_room", .type = "bool", .default_value = false},
   PropertyInfo{.name = "effect_start_delay_s", .type = "float", .default_value = 0.0f},
   PropertyInfo{.name = "sound_volume", .type = "float", .default_value = 1.0f},
   PropertyInfo{.name = "thunder_delay_s", .type = "float", .default_value = 0.0f},
   PropertyInfo{.name = "z", .type = "int", .default_value = int32_t{20}},
};
static constexpr MechanismSchema weather_schema{
   .type_name = "Weather",
   .layer_name = "weather",
   .default_width = 192,
   .default_height = 192,
   .properties = weather_properties,
};
const auto registered_weather = []
{
   GameMechanismDeserializerRegistry::instance().registerSchema(weather_schema);
   return true;
}();
}  // namespace
