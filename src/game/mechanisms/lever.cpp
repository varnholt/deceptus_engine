#include "lever.h"

#include <array>
#include <ranges>

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxproperty.h"
#include "framework/tools/log.h"
#include "framework/tools/sfmlcompat.h"
#include "game/audio/audio.h"
#include "game/constants.h"
#include "game/io/texturepool.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"
#include "game/mechanisms/gamemechanismobserver.h"
#include "game/player/playerregistry.h"
#include "game/state/savestate.h"

namespace
{
static constexpr std::array lever_properties{
   PropertyInfo{.name = "enabled", .type = "bool", .default_value = false},
   PropertyInfo{.name = "serialized", .type = "bool", .default_value = false},
   PropertyInfo{.name = "handle_available", .type = "bool", .default_value = true},
   PropertyInfo{.name = "target_ids", .type = "string", .default_value = std::string_view{""}},
   PropertyInfo{.name = "z", .type = "int", .default_value = int32_t{20}},
};
static constexpr MechanismSchema lever_schema{
   .type_name = "Lever",
   .layer_name = "levers",
   .default_width = 72,
   .default_height = 72,
   .properties = lever_properties,
};
const auto registered_lever = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(lever_schema);

   registry.mapGroupToLayer("Lever", "levers");

   registry.registerObjectGroup(
      "Lever",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = std::make_shared<Lever>(parent);
         mechanism->setup(data);
         mechanisms["levers"]->push_back(mechanism);
      }
   );
   return true;
}();
}  // namespace

namespace
{
constexpr auto sprites_per_row = 11;
constexpr auto row_center = 6;
constexpr auto left_offset = (sprites_per_row - 1) * 3 * PIXELS_PER_TILE;
constexpr auto idle_animation_speed = 10.0f;
}  // namespace

void Lever::setup(const GameDeserializeData& data)
{
   if (data._tmx_object == nullptr)
   {
      return;
   }

   if (data._tmx_object->_properties)
   {
      const auto z_it = data._tmx_object->_properties->_map.find("z");
      if (z_it != data._tmx_object->_properties->_map.end())
      {
         const auto z_index = static_cast<uint32_t>(z_it->second->_value_int.value());
         setZ(z_index);
      }

      const auto enabled_it = data._tmx_object->_properties->_map.find("enabled");
      if (enabled_it != data._tmx_object->_properties->_map.end())
      {
         _enabled = enabled_it->second->_value_bool.value();
         _target_state = (_enabled ? State::Right : State::Left);

         // put the lever on the correct position
         if (_enabled)
         {
            _offset = sprites_per_row - 1;
         }
      }

      const auto serialized_it = data._tmx_object->_properties->_map.find("serialized");
      if (serialized_it != data._tmx_object->_properties->_map.end())
      {
         _serialized = serialized_it->second->_value_bool.value();
      }

      const auto target_id_it = data._tmx_object->_properties->_map.find("target_id");
      if (target_id_it != data._tmx_object->_properties->_map.end())
      {
         _target_ids.push_back(target_id_it->second->_value_string.value());
      }

      const auto target_ids_it = data._tmx_object->_properties->_map.find("target_ids");
      if (target_ids_it != data._tmx_object->_properties->_map.end())
      {
         std::string tmp;
         const auto id_string = target_ids_it->second->_value_string.value();
         std::stringstream string_stream(id_string);
         while (getline(string_stream, tmp, ';'))
         {
            _target_ids.push_back(tmp);
         }
      }

      // when handle_available is set to false in tmx, the lever starts without its handle and cannot be
      // toggled until the player uses a "handle" item from their inventory while standing at the lever.
      // upon insertion, a "handle_inserted" mechanism event is fired so the level script can react
      // (e.g. hiding "lever is missing" dialogues). the handle item is consumed on successful insertion.
      const auto handle_available_it = data._tmx_object->_properties->_map.find("handle_available");
      if (handle_available_it != data._tmx_object->_properties->_map.end())
      {
         _handle_available = handle_available_it->second->_value_bool.value();

         // accept handle from inventory
         if (!_handle_available)
         {
            const auto handle_callback = [this](const std::string& item)
            {
               if (_player_at_lever && !_handle_available && item == "handle")
               {
                  setHandleAvailable(true);
                  Audio::getInstance().playSample(Audio::PlayInfo{"mechanism_switch_lever_insert.ogg"});
                  GameMechanismObserver::onEvent(getObjectId(), "levers", "handle_inserted", std::string{"true"});
                  return true;
               }
               return false;
            };

            _handle_callback_handle = SaveState::getPlayerInfo()._inventory.addUsedCallback(handle_callback);
         }
      }
   }

   const auto x = data._tmx_object->_x_px;
   const auto y = data._tmx_object->_y_px;

   _rect.position.x = x;
   _rect.position.y = y;
   _rect.size.x = PIXELS_PER_TILE * 3;
   _rect.size.y = PIXELS_PER_TILE * 2;

   _texture = TexturePool::getInstance().get("data/sprites/levers.png");
#ifdef DECEPTUS_VRSFML
   _sprite = std::make_unique<sf::Sprite>();
#else
   _sprite = std::make_unique<sf::Sprite>(*_texture);
#endif
   sfcompat::setPosition(*_sprite, {x, y});
   // _texture = TexturePool::getInstance().get(data._base_path / "tilesets" / "levers.png");

   setObjectId(data._tmx_object->_name);

   updateSprite();

   addChunks(_rect);
}

void Lever::updateSprite()
{
   if (_reached && (_target_state == State::Right))
   {
#ifdef DECEPTUS_VRSFML
      _sprite->textureRect = {
         {static_cast<float>((static_cast<int32_t>(_idle_time_s * idle_animation_speed) % 6) * PIXELS_PER_TILE * 3),
          static_cast<float>(PIXELS_PER_TILE * 3 * 2)},
         {static_cast<float>(PIXELS_PER_TILE * 3), static_cast<float>(PIXELS_PER_TILE * 3)}
      };
#else
      _sprite->setTextureRect(
         {{(static_cast<int32_t>(_idle_time_s * idle_animation_speed) % 6) * PIXELS_PER_TILE * 3, PIXELS_PER_TILE * 3 * 2},
          {PIXELS_PER_TILE * 3, PIXELS_PER_TILE * 3}}
      );
#endif
   }
   else
   {
      const auto left = _dir == -1;

#ifdef DECEPTUS_VRSFML
      _sprite->textureRect = {
         {static_cast<float>(left ? (left_offset - _offset * 3 * PIXELS_PER_TILE) : (_offset * 3 * PIXELS_PER_TILE)),
          static_cast<float>(left ? (3 * PIXELS_PER_TILE) : 0)},
         {static_cast<float>(PIXELS_PER_TILE * 3), static_cast<float>(PIXELS_PER_TILE * 3)}
      };
#else
      _sprite->setTextureRect(
         {{left ? (left_offset - _offset * 3 * PIXELS_PER_TILE) : (_offset * 3 * PIXELS_PER_TILE), left ? (3 * PIXELS_PER_TILE) : 0},
          {PIXELS_PER_TILE * 3, PIXELS_PER_TILE * 3}}
      );
#endif
   }
}

const sf::FloatRect& Lever::getPixelRect() const
{
   return _rect;
}

Lever::Lever(GameNode* parent) : GameNode(parent)
{
   setClassName(typeid(Lever).name());
}

Lever::~Lever()
{
   SaveState::getPlayerInfo()._inventory.removeUsedCallback(_handle_callback_handle);
}

std::string_view Lever::objectName() const
{
   return "Lever";
}

void Lever::preload()
{
   Audio::getInstance().addSample("mechanism_switch_off.ogg");
   Audio::getInstance().addSample("mechanism_switch_on.ogg");
   Audio::getInstance().addSample("mechanism_switch_lever_insert.ogg");
}

void Lever::updateDirection()
{
   if (_target_state == State::Left)
   {
      _dir = -1;
   }
   else if (_target_state == State::Right)
   {
      _dir = 1;
   }
   else if (_target_state == State::Middle)
   {
      _dir = (_state_previous == State::Left) ? 1 : -1;
   };
}

void Lever::updateTargetPositionReached()
{
   if (_target_state == State::Left)
   {
      _reached = (_offset == 0);
   }
   else if (_target_state == State::Right)
   {
      _reached = (_offset == sprites_per_row - 1);
   }
   else if (_target_state == State::Middle)
   {
      _reached = (_offset == row_center);
   };
}

void Lever::setHandleAvailable(bool handle_available)
{
   _handle_available = handle_available;
}

void Lever::resolveTargets(const std::vector<std::shared_ptr<GameMechanism>>& mechanisms)
{
   for (const auto& target_id : _target_ids)
   {
      auto filtered_view = mechanisms | std::views::filter(
                                           [&target_id](const auto& mechanism)
                                           {
                                              auto* game_node = dynamic_cast<GameNode*>(mechanism.get());
                                              return (game_node && game_node->getObjectId() == target_id);
                                           }
                                        );

      for (const auto& mechanism : filtered_view)
      {
         addCallback([mechanism](int32_t state) { mechanism->setEnabled(state != -1); });
      }
   }

   updateReceivers();
}

void Lever::update(const sf::Time& dt)
{
   const auto& player_rect = PlayerRegistry::getFirst()->getPixelRectFloat();
   _player_at_lever = sfcompat::findIntersection(_rect, player_rect).has_value();

   if (!_handle_available)
   {
      constexpr auto no_handle_col = 10;
      constexpr auto no_handle_row = 2;
#ifdef DECEPTUS_VRSFML
      const auto rect = sf::FloatRect{
         {static_cast<float>(PIXELS_PER_TILE * 3 * no_handle_col), static_cast<float>(PIXELS_PER_TILE * 3 * no_handle_row)},
         {static_cast<float>(PIXELS_PER_TILE * 3), static_cast<float>(PIXELS_PER_TILE * 3)}
      };

      _sprite->textureRect = rect;
#else
      const auto rect = sf::IntRect{
         {PIXELS_PER_TILE * 3 * no_handle_col, PIXELS_PER_TILE * 3 * no_handle_row}, {PIXELS_PER_TILE * 3, PIXELS_PER_TILE * 3}
      };

      _sprite->setTextureRect(rect);
#endif
      return;
   }

   updateTargetPositionReached();
   updateDirection();

   if (!_reached)
   {
      _offset += _dir;
   }
   else
   {
      if (_reached_previous)
      {
         _idle_time_s += dt.asSeconds();
      }
      else
      {
         _idle_time_s = 0.0f;
      }
   }

   updateSprite();

   _reached_previous = _reached;

   if (PlayerRegistry::getFirst()->getControls()->isButtonBPressed() && _player_at_lever && _handle_available)
   {
      // block spamming
      using namespace std::chrono_literals;
      const auto now = std::chrono::high_resolution_clock::now();
      if (_last_toggle_time.has_value() && (now - _last_toggle_time.value()) < 1s)
      {
         return;
      }

      toggle();

      _last_toggle_time = now;
   }
}

void Lever::draw(sf::RenderTarget& color, sf::RenderTarget& normal)
{
#ifdef DECEPTUS_VRSFML
   draw(color, normal, {});
#else
   color.draw(*_sprite);
#endif
}

void Lever::draw(sf::RenderTarget& color, sf::RenderTarget& normal, const sf::RenderStates& states)
{
#ifdef DECEPTUS_VRSFML
   sf::RenderStates draw_states = states;
   draw_states.texture = _texture.get();
   color.draw(*_sprite, draw_states);
#else
   (void)states;
   draw(color, normal);
#endif
}

std::optional<sf::FloatRect> Lever::getBoundingBoxPx()
{
   return sf::FloatRect({_rect.position.x, _rect.position.y}, {_rect.size.x, _rect.size.y});
}

void Lever::setEnabled(bool enabled)
{
   if (enabled)
   {
      _target_state = State::Right;
      _state_previous = State::Left;
   }
   else
   {
      _target_state = State::Left;
      _state_previous = State::Right;
   }

   // during setup the callbacks are not connected yet, so it's safe to call setEnabled during setup
   updateReceivers();
}

bool Lever::isEnabled() const
{
   return (_target_state == State::Right);
}

bool Lever::isInteractionAvailable() const
{
   // isEnabled reports which way the lever points, so the prompt asks for the handle instead
   return _handle_available;
}

void Lever::updateReceivers()
{
   for (auto& cb : _callbacks)
   {
      cb(static_cast<int32_t>(_target_state));
   }
}

void Lever::toggle()
{
   if (_type == Type::TwoState)
   {
      switch (_target_state)
      {
         case State::Left:
            _target_state = State::Right;
            break;
         case State::Right:
            _target_state = State::Left;
            break;
         case State::Middle:
            break;
      }
   }

   else if (_type == Type::TriState)
   {
      switch (_target_state)
      {
         case State::Left:
         {
            _target_state = State::Middle;
            break;
         }
         case State::Middle:
         {
            if (_state_previous == State::Left)
            {
               _target_state = State::Right;
            }
            else
            {
               _target_state = State::Left;
            }
            break;
         }
         case State::Right:
         {
            _target_state = State::Middle;
            break;
         }
      }

      _state_previous = _target_state;
   }

   Audio::getInstance().playSample(
      _target_state == State::Left ? Audio::PlayInfo{"mechanism_switch_off.ogg"} : Audio::PlayInfo{"mechanism_switch_on.ogg"}
   );

   updateReceivers();

   GameMechanismObserver::onEvent(getObjectId(), "levers", "state", _target_state == State::Right ? std::string{"on"} : std::string{"off"});
}

std::optional<GameMechanismObserver::LuaVariant> Lever::getProperty(const std::string& property_name) const
{
   if (property_name == "handle_available")
   {
      return _handle_available;
   }
   return std::nullopt;
}

void Lever::addCallback(const Callback& callback)
{
   _callbacks.push_back(callback);
}

void Lever::serializeState(nlohmann::json& j)
{
   if (!_serialized)
   {
      return;
   }

   if (_object_id.empty())
   {
      Log::Warning() << "a lever has been configured to be serialized but it doesn't have any id";
      return;
   }

   j[_object_id] = {{"state", static_cast<int32_t>(_target_state)}, {"handle_available", _handle_available}};
}

void Lever::deserializeState(const nlohmann::json& j)
{
   _target_state = static_cast<State>(j.at("state").get<int32_t>());
   _enabled = (_target_state == State::Right);

   // save games written before the handle was part of the lever state keep the value from the tmx
   _handle_available = j.value("handle_available", _handle_available);

   updateReceivers();
}

#if defined(DEVELOPMENT_MODE) && !defined(DECEPTUS_VRSFML)
void Lever::configureInspectorProperties(MechanismPropertyBindings& properties)
{
   properties.bind("handle_available", _handle_available);
}
#endif
