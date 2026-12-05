#include "waterdrip.h"

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tools/sfmlcompat.h"
#include "game/audio/audio.h"
#include "game/constants.h"
#include "game/io/texturepool.h"
#include "game/io/valuereader.h"
#include "game/level/levelregistry.h"
#include "game/mechanisms/gamemechanismdeserializerconstants.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"

#include <algorithm>
#include <array>

/*

   water drip texture, cells of 24 x 24 px

   +-----+-----+-----+-----+-----+
   |  0  |  1  |  2  |  3  |  F  |   row 0: drop growing on the ceiling (0..3), falling drop (F)
   +-----+-----+-----+-----+-----+
   |  0  |  1  |  2  |  3  |  4  |   row 1: splash
   +-----+-----+-----+-----+-----+

   the forming frames hang from the top centre of their cell; the falling drop and the splash frames stand on the
   bottom centre of theirs, so the falling drop's lower end and the splash's base are the drop's position

*/

namespace
{
constexpr auto cell_size_px = 24;
constexpr auto forming_frame_count = 4;
constexpr auto falling_frame_column = forming_frame_count;
constexpr auto splash_frame_count = 5;
constexpr auto drop_row = 0;
constexpr auto splash_row = 1;
constexpr auto splash_frame_time_s = 0.06f;

// a floor that lies exactly on the rectangle's bottom edge would be missed by a fall path ending there
constexpr auto fall_path_margin_px = static_cast<float>(PIXELS_PER_TILE);

constexpr auto default_texture_path = "data/sprites/water_drip.png";

// the splash is a quiet sound, so it fades out well before the edge of a typical room
constexpr auto sound_radius_far_px = 12.0f * PIXELS_PER_TILE;
constexpr auto sound_radius_near_px = 2.0f * PIXELS_PER_TILE;

sf::IntRect frameRect(int32_t column, int32_t row)
{
   return sf::IntRect{{column * cell_size_px, row * cell_size_px}, {cell_size_px, cell_size_px}};
}

static constexpr std::array water_drip_properties{
   PropertyInfo{.name = "enabled", .type = "bool", .default_value = true},
   PropertyInfo{.name = "z", .type = "int", .default_value = int32_t{16}},
   PropertyInfo{.name = "drop_count", .type = "int", .default_value = int32_t{1}},
   PropertyInfo{.name = "interval_min_s", .type = "float", .default_value = 1.0f},
   PropertyInfo{.name = "interval_max_s", .type = "float", .default_value = 3.0f},
   PropertyInfo{.name = "form_time_s", .type = "float", .default_value = 3.0f},
   PropertyInfo{.name = "fall_speed_px_per_s", .type = "float", .default_value = 400.0f},
   PropertyInfo{.name = "randomize_range_px", .type = "int", .default_value = int32_t{0}},
   PropertyInfo{.name = "randomize_offset_px", .type = "int", .default_value = int32_t{0}},
   PropertyInfo{.name = "texture", .type = "string", .default_value = ""},
   PropertyInfo{.name = "sound", .type = "string", .default_value = ""},
   PropertyInfo{.name = "sound_volume", .type = "float", .default_value = 1.0f},
};

static constexpr MechanismSchema water_drip_schema{
   .type_name = "WaterDrip",
   .layer_name = "water_drips",
   .default_width = 24,
   .default_height = 192,
   .properties = water_drip_properties,
};

const auto registered_water_drip = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(water_drip_schema);
   registry.mapGroupToLayer(std::string{water_drip_schema.type_name}, std::string{layer_name_water_drips});

   const auto add_water_drip = [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
   {
      auto mechanism = WaterDrip::deserialize(parent, data);
      mechanisms[std::string{layer_name_water_drips}]->push_back(mechanism);
   };

   registry.registerLayerName(std::string{layer_name_water_drips}, add_water_drip);
   registry.registerObjectGroup(std::string{water_drip_schema.type_name}, add_water_drip);
   return true;
}();
}  // namespace

WaterDrip::WaterDrip(GameNode* parent) : GameNode(parent)
{
   setClassName(typeid(WaterDrip).name());
}

std::string_view WaterDrip::objectName() const
{
   return "WaterDrip";
}

void WaterDrip::draw(sf::RenderTarget& target, sf::RenderTarget& normal)
{
   draw(target, normal, {});
}

void WaterDrip::draw(sf::RenderTarget& target, sf::RenderTarget& /*normal*/, const sf::RenderStates& states)
{
   if (!_enabled)
   {
      return;
   }

   const auto half_cell_px = static_cast<float>(cell_size_px) / 2.0f;
   const auto cell_px = static_cast<float>(cell_size_px);

   for (const auto& drop : _drops)
   {
      switch (drop._phase)
      {
         case Phase::Waiting:
         {
            break;
         }
         case Phase::Forming:
         {
            const auto progress = drop._phase_elapsed_s / _settings._form_time_s;
            const auto frame = std::min(forming_frame_count - 1, static_cast<int32_t>(progress * forming_frame_count));
            sfcompat::drawTextureRegion(
               target,
               *_texture,
               frameRect(frame, drop_row),
               drop._pos_px - sf::Vector2f{half_cell_px, 0.0f},
               {1.0f, 1.0f},
               sf::Color::White,
               states
            );
            break;
         }
         case Phase::Falling:
         {
            sfcompat::drawTextureRegion(
               target,
               *_texture,
               frameRect(falling_frame_column, drop_row),
               drop._pos_px - sf::Vector2f{half_cell_px, cell_px},
               {1.0f, 1.0f},
               sf::Color::White,
               states
            );
            break;
         }
      }
   }

   for (const auto& splash : _splashes)
   {
      const auto frame = std::min(splash_frame_count - 1, static_cast<int32_t>(splash._age_s / splash_frame_time_s));
      sfcompat::drawTextureRegion(
         target,
         *_texture,
         frameRect(frame, splash_row),
         splash._pos_px - sf::Vector2f{half_cell_px, cell_px},
         {1.0f, 1.0f},
         sf::Color::White,
         states
      );
   }
}

void WaterDrip::update(const sf::Time& dt)
{
   if (!_enabled)
   {
      return;
   }

   // the level's physics do not exist yet while the level is deserialized, so the surfaces are read on first use;
   // only static geometry counts as ground, so reading them once is enough
   if (!_surfaces_collected)
   {
      _surfaces = LandingSurfaces::collect(LevelRegistry::getCurrent()->getWorld(), _rect);
      _surfaces_collected = true;
   }

   const auto dt_s = dt.asSeconds();

   for (auto& drop : _drops)
   {
      updateDrop(drop, dt_s);
   }

   for (auto& splash : _splashes)
   {
      splash._age_s += dt_s;
   }

   std::erase_if(_splashes, [](const auto& splash) { return splash._age_s >= (splash_frame_count * splash_frame_time_s); });
}

void WaterDrip::updateDrop(Drop& drop, float dt_s)
{
   drop._phase_elapsed_s += dt_s;

   switch (drop._phase)
   {
      case Phase::Waiting:
      {
         if (drop._phase_elapsed_s >= drop._wait_s)
         {
            drop._phase = Phase::Forming;
            drop._phase_elapsed_s = 0.0f;
         }
         break;
      }
      case Phase::Forming:
      {
         if (drop._phase_elapsed_s >= _settings._form_time_s)
         {
            const auto fall_path_end_px = sf::Vector2f{drop._pos_px.x, _rect.position.y + _rect.size.y + fall_path_margin_px};
            drop._landing_y_px = LandingSurfaces::findLandingY(_surfaces, drop._pos_px, fall_path_end_px);
            drop._phase = Phase::Falling;
            drop._phase_elapsed_s = 0.0f;
         }
         break;
      }
      case Phase::Falling:
      {
         drop._pos_px.y += _settings._fall_speed_px_per_s * dt_s;

         if (drop._landing_y_px.has_value())
         {
            const auto splash_y_px = drop._landing_y_px.value() + drop._landing_offset_px;
            if (drop._pos_px.y >= splash_y_px)
            {
               _splashes.push_back(Splash{{drop._pos_px.x, splash_y_px}});
               playSplashSound();
               restart(drop);
            }
         }
         else if (drop._pos_px.y >= (_rect.position.y + _rect.size.y))
         {
            restart(drop);
         }
         break;
      }
   }
}

void WaterDrip::restart(Drop& drop)
{
   drop._phase = Phase::Waiting;
   drop._phase_elapsed_s = 0.0f;
   drop._wait_s = randomBetween(_settings._interval_min_s, _settings._interval_max_s);
   drop._pos_px = {randomBetween(_rect.position.x, _rect.position.x + _rect.size.x), _rect.position.y};
   drop._landing_y_px.reset();

   const auto randomize_range_px = static_cast<float>(_settings._randomize_range_px.value_or(0));
   drop._landing_offset_px = randomBetween(0.0f, randomize_range_px) + static_cast<float>(_settings._randomize_offset_px.value_or(0));
}

float WaterDrip::randomBetween(float min, float max)
{
   if (max <= min)
   {
      return min;
   }

   std::uniform_real_distribution<float> distribution{min, max};
   return distribution(_random_engine);
}

void WaterDrip::playSplashSound()
{
   if (_settings._sound.empty() || !isAudioEnabled())
   {
      return;
   }

   Audio::getInstance().playSample({_settings._sound, _audio_update_data._volume});
}

std::optional<sf::FloatRect> WaterDrip::getBoundingBoxPx()
{
   return _rect;
}

std::shared_ptr<WaterDrip> WaterDrip::deserialize(GameNode* parent, const GameDeserializeData& data)
{
   auto water_drip = std::make_shared<WaterDrip>(parent);
   water_drip->setObjectId(data._tmx_object->_name);

   water_drip->_rect =
      sf::FloatRect{{data._tmx_object->_x_px, data._tmx_object->_y_px}, {data._tmx_object->_width_px, data._tmx_object->_height_px}};

   auto& settings = water_drip->_settings;
   auto z = static_cast<int32_t>(ZDepth::ForegroundMin);

   if (data._tmx_object->_properties)
   {
      const auto& map = data._tmx_object->_properties->_map;

      water_drip->setEnabled(ValueReader::readValue<bool>("enabled", map).value_or(true));
      z = ValueReader::readValue<int32_t>("z", map).value_or(z);
      settings._drop_count = ValueReader::readValue<int32_t>("drop_count", map).value_or(settings._drop_count);
      settings._interval_min_s = ValueReader::readValue<float>("interval_min_s", map).value_or(settings._interval_min_s);
      settings._interval_max_s = ValueReader::readValue<float>("interval_max_s", map).value_or(settings._interval_max_s);
      settings._form_time_s = ValueReader::readValue<float>("form_time_s", map).value_or(settings._form_time_s);
      settings._fall_speed_px_per_s = ValueReader::readValue<float>("fall_speed_px_per_s", map).value_or(settings._fall_speed_px_per_s);
      settings._randomize_range_px = ValueReader::readValue<int32_t>("randomize_range_px", map);
      settings._randomize_offset_px = ValueReader::readValue<int32_t>("randomize_offset_px", map);
      settings._texture_path = ValueReader::readValue<std::string>("texture", map).value_or("");
      settings._sound = ValueReader::readValue<std::string>("sound", map).value_or("");
      settings._sound_volume = ValueReader::readValue<float>("sound_volume", map).value_or(settings._sound_volume);
   }

   water_drip->setZ(z);

   if (settings._texture_path.empty())
   {
      settings._texture_path = default_texture_path;
   }

   water_drip->_texture = TexturePool::getInstance().get(settings._texture_path);

   if (!settings._sound.empty())
   {
      Audio::getInstance().addSample(settings._sound);
      water_drip->_has_audio = true;
      water_drip->_audio_update_data._range = AudioRange{sound_radius_far_px, 0.0f, sound_radius_near_px, settings._sound_volume};
   }

   water_drip->_drops.resize(static_cast<size_t>(std::max(settings._drop_count, 0)));
   for (auto& drop : water_drip->_drops)
   {
      water_drip->restart(drop);
   }

   water_drip->addChunks(water_drip->_rect);

   return water_drip;
}
