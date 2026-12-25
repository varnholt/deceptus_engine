#include "dialogue.h"

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxproperty.h"
#include "framework/tmxparser/tmxtools.h"
#include "framework/tools/localization.h"
#include "framework/tools/log.h"
#include "framework/tools/sfmlcompat.h"
#include "framework/tools/timer.h"
#include "game/io/valuereader.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"
#include "game/mechanisms/gamemechanismobserver.h"
#include "game/player/playerregistry.h"
#include "game/state/displaymode.h"
#include "game/state/gamestate.h"
#include "game/state/savestate.h"
#include "game/ui/messagebox.h"

#include <algorithm>
#include <array>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace
{

static constexpr std::array dialogue_properties{
   PropertyInfo{.name = "00", .type = "string", .default_value = std::string_view{""}},
   PropertyInfo{.name = "00_x_px", .type = "int", .default_value = int32_t{0}},
   PropertyInfo{.name = "00_y_px", .type = "int", .default_value = int32_t{0}},
   PropertyInfo{.name = "00_text_color", .type = "color", .default_value = std::string_view{"#ffffffff"}},
   PropertyInfo{.name = "00_background_color", .type = "color", .default_value = std::string_view{"#000000ff"}},
   PropertyInfo{.name = "00_avatar", .type = "string", .default_value = std::string_view{""}},
   PropertyInfo{.name = "00_avatar_side", .type = "string", .default_value = std::string_view{"left"}},
   PropertyInfo{.name = "00_avatar_offset_x_px", .type = "int", .default_value = int32_t{0}},
   PropertyInfo{.name = "00_avatar_offset_y_px", .type = "int", .default_value = int32_t{0}},
   PropertyInfo{.name = "00_speaker_name", .type = "string", .default_value = std::string_view{""}},
   PropertyInfo{.name = "00_speaker_name_color", .type = "color", .default_value = std::string_view{"#ffffffff"}},
   PropertyInfo{.name = "00_speaker_plate_color", .type = "color", .default_value = std::string_view{"#ff626262"}},
};

static constexpr MechanismSchema dialogue_schema{
   .type_name = "Dialogue",
   .layer_name = "dialogues",
   .default_width = 96,
   .default_height = 48,
   .properties = dialogue_properties,
};

const auto registered_dialogue = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(dialogue_schema);

   registry.mapGroupToLayer("Dialogue", "dialogues");

   registry.registerLayerName(
      "dialogues",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = Dialogue::deserialize(parent, data);
         mechanisms["dialogues"]->push_back(mechanism);
      }
   );

   registry.registerObjectGroup(
      "Dialogue",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = Dialogue::deserialize(parent, data);
         mechanisms["dialogues"]->push_back(mechanism);
      }
   );
   return true;
}();
}  // namespace

Dialogue::Dialogue(GameNode* parent) : GameNode(parent)
{
   setClassName(typeid(Dialogue).name());
   setZ(1);  // bogus z
}

std::string_view Dialogue::objectName() const
{
   return "Dialogue";
}

std::shared_ptr<Dialogue> Dialogue::deserialize(GameNode* parent, const GameDeserializeData& data)
{
   auto dialogue = std::make_shared<Dialogue>(parent);
   dialogue->setObjectId(data._tmx_object->_name);

   auto properties = data._tmx_object->_properties;

   if (!properties)
   {
      Log::Error() << "dialogue object has no properties";
      return nullptr;
   }

   const auto map = data._tmx_object->_properties->_map;

   // parse dialogue items
   std::optional<sf::Vector2f> pos;
   std::optional<sf::Color> text_color;
   std::optional<sf::Color> background_color;
   std::optional<std::string> avatar_path;
   MessageBoxAvatarSide avatar_side = MessageBoxAvatarSide::Left;
   sf::Vector2f avatar_offset_px;
   std::string speaker_name;
   std::optional<sf::Color> speaker_name_color;
   std::optional<sf::Color> speaker_plate_color;
   constexpr auto message_box_count_max = 99;
   for (auto i = 0u; i < message_box_count_max; i++)
   {
      std::ostringstream oss;
      oss << std::setw(2) << std::setfill('0') << i;
      const auto item_id = oss.str();
      const auto& it_dialogue_items = properties->_map.find(item_id);

      // check if dialogue has an exact pixel position defined
      auto pos_x_it = map.find(item_id + "_x_px");
      auto pos_y_it = map.find(item_id + "_y_px");
      if (pos_x_it != map.end() && pos_y_it != map.end())
      {
         pos = {static_cast<float>(pos_x_it->second->_value_int.value()), static_cast<float>(pos_y_it->second->_value_int.value())};
      }

      // read text color
      auto text_color_it = map.find(item_id + "_text_color");
      if (text_color_it != map.end())
      {
         const auto rgba = TmxTools::color(text_color_it->second->_value_string.value());
         text_color = {rgba[0], rgba[1], rgba[2]};
      }

      // read background color
      auto background_color_it = map.find(item_id + "_background_color");
      if (background_color_it != map.end())
      {
         const auto rgba = TmxTools::color(background_color_it->second->_value_string.value());
         background_color = {rgba[0], rgba[1], rgba[2]};
      }

      // read avatar image and the side of the box it is overlaid on
      auto avatar_it = map.find(item_id + "_avatar");
      if (avatar_it != map.end())
      {
         const auto& avatar_value = avatar_it->second->_value_string.value();
         avatar_path = avatar_value.empty() ? std::nullopt : std::optional<std::string>{avatar_value};
      }

      auto avatar_side_it = map.find(item_id + "_avatar_side");
      if (avatar_side_it != map.end())
      {
         avatar_side =
            (avatar_side_it->second->_value_string.value() == "right") ? MessageBoxAvatarSide::Right : MessageBoxAvatarSide::Left;
      }

      auto avatar_offset_x_it = map.find(item_id + "_avatar_offset_x_px");
      if (avatar_offset_x_it != map.end())
      {
         avatar_offset_px.x = static_cast<float>(avatar_offset_x_it->second->_value_int.value());
      }

      auto avatar_offset_y_it = map.find(item_id + "_avatar_offset_y_px");
      if (avatar_offset_y_it != map.end())
      {
         avatar_offset_px.y = static_cast<float>(avatar_offset_y_it->second->_value_int.value());
      }

      // read speaker name and the colors of the name and its plate
      auto speaker_name_it = map.find(item_id + "_speaker_name");
      if (speaker_name_it != map.end())
      {
         speaker_name = speaker_name_it->second->_value_string.value();
      }

      auto speaker_name_color_it = map.find(item_id + "_speaker_name_color");
      if (speaker_name_color_it != map.end())
      {
         const auto rgba = TmxTools::color(speaker_name_color_it->second->_value_string.value());
         speaker_name_color = {rgba[0], rgba[1], rgba[2]};
      }

      auto speaker_plate_color_it = map.find(item_id + "_speaker_plate_color");
      if (speaker_plate_color_it != map.end())
      {
         const auto rgba = TmxTools::color(speaker_plate_color_it->second->_value_string.value());
         speaker_plate_color = {rgba[0], rgba[1], rgba[2]};
      }

      if (it_dialogue_items != properties->_map.end())
      {
         DialogueItem item;
         item._pos = pos;
         item._message = tr((*it_dialogue_items).second->_value_string.value());
         item._text_color = text_color.value_or(item._text_color);
         item._background_color = background_color.value_or(item._background_color);
         item._avatar_path = avatar_path;
         item._avatar_side = avatar_side;
         item._avatar_offset_px = avatar_offset_px;
         item._speaker_name = speaker_name;
         item._speaker_name_color = speaker_name_color;
         item._speaker_plate_color = speaker_plate_color;
         dialogue->_dialogue_items.push_back(item);
      }
   }

   // parse other properties
   const auto open_automatically_it = properties->_map.find("open_automatically");
   if (open_automatically_it != properties->_map.end())
   {
      dialogue->_button_required = !((*open_automatically_it).second->_value_bool.value());
      dialogue->_consumed_counter = 1;
   }

   dialogue->_observed = ValueReader::readValue<bool>("observed", map).value_or(false);
   dialogue->_enabled = ValueReader::readValue<bool>("enabled", properties->_map).value_or(dialogue->_enabled);
   dialogue->_pause_game = ValueReader::readValue<bool>("pause_game", properties->_map).value_or(true);
   dialogue->_open_on_intersect = ValueReader::readValue<bool>("open_on_intersect", properties->_map).value_or(true);
   const auto show_delay = ValueReader::readValue<int32_t>("show_delay_ms", properties->_map);
   if (show_delay.has_value())
   {
      dialogue->_show_delay_ms = std::chrono::milliseconds{show_delay.value()};
   }

   dialogue->_rect_px =
      sf::FloatRect{{data._tmx_object->_x_px, data._tmx_object->_y_px}, {data._tmx_object->_width_px, data._tmx_object->_height_px}};

   dialogue->addChunks(dialogue->_rect_px);

   return dialogue;
}

void Dialogue::update(const sf::Time& /*dt*/)
{
   if (!_enabled)
   {
      return;
   }

   // prevent 'pause visible' vs. 'dialogue visible' if both
   // are activated in the same frame.
   if (GameState::getInstance().getMode() == ExecutionMode::Paused || GameState::getInstance().getQueuedMode() == ExecutionMode::Paused)
   {
      return;
   }

   // don't open dialogues when camera panorama is active
   const auto& display_mode = DisplayMode::getInstance();
   if (display_mode.isSet(Display::CameraPanorama))
   {
      return;
   }

   // check whether up button is pressed
   // actually there could be a number of 'message box activation buttons' here but for
   // now it might be sufficient to just check for the up button
   if (_button_required && !PlayerRegistry::getFirst()->getControls()->isMovingUp(0.7f))
   {
      return;
   }

   if (_consumed_counter.has_value() && _consumed_counter == 0)
   {
      return;
   }

   const auto& player_rect = PlayerRegistry::getFirst()->getPixelRectFloat();
   if (_open_on_intersect && sfcompat::findIntersection(player_rect, _rect_px).has_value())
   {
      // message boxes might already be marked as inactive, however
      // they might still be fading out. the display mode 'modal', however
      // is only removed when the messagebox is actually fully destroyed.
      // thinking about this a little more, maybe the 'active' flag can actually
      // be removed entirely.
      if (!isActive() && !display_mode.isSet(Display::Modal))
      {
         setActive(true);

         if (_show_delay_ms.has_value())
         {
            Timer::add(_show_delay_ms.value(), [this]() { showNext(); }, Timer::Type::Singleshot, Timer::Scope::UpdateIngame);
         }
         else
         {
            showNext();
         }
      }

      if (_consumed_counter.has_value())
      {
         (*_consumed_counter)--;
      }
   }
   else
   {
      setActive(false);
   }
}

std::optional<sf::FloatRect> Dialogue::getBoundingBoxPx()
{
   return _rect_px;
}

bool Dialogue::isActive() const
{
   return _active;
}

void Dialogue::setActive(bool active)
{
   _active = active;
}

void Dialogue::replace(std::string& str, const std::string& what, const std::string& with)
{
   auto index = str.find(what, 0);
   while (index != std::string::npos)
   {
      str.replace(index, what.size(), with);
      index = str.find(what, 0);
   }
}

void Dialogue::replaceTags(std::string& str)
{
   replace(str, "<player>", SaveState::getPlayerInfo()._name);
   replace(str, "<br>", "\n");
}

void Dialogue::setItems(std::vector<DialogueItem> items)
{
   _dialogue_items = std::move(items);
}

void Dialogue::showNext()
{
   if (_index == _dialogue_items.size())
   {
      _index = 0;

      // when done, mark the dialogue as inactive so it can be reactivated on button press
      setActive(false);

      // un-pause game if configured to be paused
      if (_pause_game)
      {
         GameState::getInstance().enqueueResume();
      }

      if (_observed)
      {
         GameMechanismObserver::onEvent(getObjectId(), "dialogues", "state", "hide");
      }

      GameMechanismObserver::onEvent(getObjectId(), "dialogues", "dismissed", true);

      return;
   }

   if (_index == 0)
   {
      // pause game if configured
      if (_pause_game)
      {
         GameState::getInstance().enqueuePause();
      }
   }

   const auto item = _dialogue_items.at(_index);
   auto message_text = item._message;

   replaceTags(message_text);

   auto speaker_name = item._speaker_name;
   replaceTags(speaker_name);

   MessageBox::info(
      message_text,
      [this](MessageBox::Button /*b*/) { showNext(); },
      MessageBox::LayoutProperties{
         item._location,
         item._pos,
         item._background_color,
         item._text_color,
         item._animate_text,
         item._animate_text_speed,
         false,
         (_index == 0),                           // the first item has a show animation
         (_index == _dialogue_items.size() - 1),  // the last item has a hide animation
         _index < _dialogue_items.size() - 1,     // whether to show 'show next' arrow
         item._avatar_path,
         item._avatar_side,
         item._avatar_offset_px,
         speaker_name,
         item._speaker_name_color,
         item._speaker_plate_color
      }
   );

   _index++;
}
