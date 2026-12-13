#include "hudtext.h"

#include "framework/tmxparser/tmxobject.h"
#include "framework/tmxparser/tmxproperties.h"
#include "framework/tmxparser/tmxproperty.h"
#include "framework/tmxparser/tmxtools.h"
#include "framework/tools/assetsource.h"
#include "framework/tools/log.h"
#include "framework/tools/sfmlcompat.h"
#include "game/config/gameconfiguration.h"
#include "game/io/valuereader.h"
#include "game/mechanisms/gamemechanismdeserializerregistry.h"
#include "game/state/savestate.h"
#include "game/weapons/gun.h"

#include <array>
#include <string>

namespace
{
static constexpr auto default_hud_format = std::string_view{"SCORE {score}  LIVES {lives}"};
static constexpr auto default_hud_font = std::string_view{"data/fonts/3x5px.ttf"};

static constexpr std::array hud_text_properties{
   PropertyInfo{.name = "format", .type = "string", .default_value = default_hud_format},
   PropertyInfo{.name = "font", .type = "string", .default_value = default_hud_font},
   PropertyInfo{.name = "font_size", .type = "int", .default_value = int32_t{24}},
   PropertyInfo{.name = "font_color", .type = "color", .default_value = std::string_view{"#ffffffff"}},
   PropertyInfo{.name = "z", .type = "int", .default_value = int32_t{100}},
   PropertyInfo{.name = "align", .type = "string", .default_value = std::string_view{"left"}},
};
static constexpr MechanismSchema hud_text_schema{
   .type_name = "HudText",
   .layer_name = "hud_texts",
   .default_width = 192,
   .default_height = 24,
   .properties = hud_text_properties,
};
const auto registered_hud_text = []
{
   auto& registry = GameMechanismDeserializerRegistry::instance();
   registry.registerSchema(hud_text_schema);

   registry.registerLayerName(
      "hud_texts",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = HudText::deserialize(parent, data);
         if (mechanism)
         {
            mechanisms["hud_texts"]->push_back(mechanism);
         }
      }
   );

   registry.registerObjectGroup(
      "HudText",
      [](GameNode* parent, const GameDeserializeData& data, auto& mechanisms)
      {
         auto mechanism = HudText::deserialize(parent, data);
         if (mechanism)
         {
            mechanisms["hud_texts"]->push_back(mechanism);
         }
      }
   );
   return true;
}();

/// \brief replaces every occurrence of a placeholder in a string.
/// \param text string to replace in.
/// \param what placeholder to look for.
/// \param with replacement text.
void replaceAll(std::string& text, const std::string& what, const std::string& with)
{
   auto index = text.find(what, 0);
   while (index != std::string::npos)
   {
      text.replace(index, what.size(), with);
      index = text.find(what, index + with.size());
   }
}
}  // namespace

HudText::HudText(GameNode* parent) : GameNode(parent)
{
   setClassName(typeid(HudText).name());
   setZ(100);
}

std::string_view HudText::objectName() const
{
   return "HudText";
}

void HudText::update(const sf::Time& /*dt*/)
{
   updateText();
}

std::string HudText::formatText() const
{
   const auto& player_info = SaveState::getPlayerInfo();

   auto text = _format;
   replaceAll(text, "{score}", std::to_string(player_info._stats._points));
   replaceAll(text, "{lives}", std::to_string(player_info._extra_table._health._life_count));
   replaceAll(text, "{health}", std::to_string(player_info._extra_table._health._health));

   // the selected weapon may be one without ammo, or none at all
   auto ammo = std::string{"-"};
   if (const auto gun = std::dynamic_pointer_cast<Gun>(player_info._weapons._selected); gun && gun->getAmmo() >= 0)
   {
      ammo = std::to_string(gun->getAmmo());
   }
   replaceAll(text, "{ammo}", ammo);

   return text;
}

void HudText::updateText()
{
   if (!_text)
   {
      return;
   }

   const auto formatted = formatText();
   if (formatted == _displayed)
   {
      return;
   }

   _displayed = formatted;
#ifdef DECEPTUS_VRSFML
   _text->setString(_displayed.c_str());
#else
   _text->setString(_displayed);
#endif
   updatePosition();
}

void HudText::updatePosition()
{
   if (!_text)
   {
      return;
   }

   auto position = _position;
   const auto text_width = _text->getLocalBounds().size.x;
   if (_align == "right")
   {
      position.x -= text_width;
   }
   else if (_align == "center")
   {
      position.x -= text_width * 0.5f;
   }

   sfcompat::setPosition(*_text, position);
}

std::shared_ptr<HudText> HudText::deserialize(GameNode* parent, const GameDeserializeData& data)
{
   if (data._tmx_object == nullptr)
   {
      return nullptr;
   }

   auto instance = std::make_shared<HudText>(parent);
   instance->setObjectId(data._tmx_object->_name);
   instance->_position = {data._tmx_object->_x_px, data._tmx_object->_y_px};

   auto format = std::string(default_hud_format);
   auto font_path = std::string(default_hud_font);
   auto font_size = int32_t{24};
   auto color = sf::Color::White;

   if (data._tmx_object->_properties)
   {
      const auto& map = data._tmx_object->_properties->_map;

      format = ValueReader::readValue<std::string>("format", map).value_or(format);
      font_path = ValueReader::readValue<std::string>("font", map).value_or(font_path);
      font_size = ValueReader::readValue<int32_t>("font_size", map).value_or(font_size);
      instance->setZ(ValueReader::readValue<int32_t>("z", map).value_or(instance->getZ()));
      instance->_align = ValueReader::readValue<std::string>("align", map).value_or("left");

      const auto color_string = ValueReader::readValue<std::string>("font_color", map).value_or("#ffffffff");
      const auto rgba = TmxTools::color(color_string);
      color = sf::Color(rgba[0], rgba[1], rgba[2], rgba[3]);
   }

   instance->_format = format;

#ifdef DECEPTUS_VRSFML
   auto font = sf::Font::openFromFile(font_path);
   if (!font.hasValue())
   {
      Log::Error() << "hud text '" << instance->getObjectId() << "' failed to load font " << font_path;
      return nullptr;
   }

   instance->_font = std::move(*font);
#else
   instance->_font_data = AssetSource::readFile(font_path).value_or(std::string{});
   if (!instance->_font.openFromMemory(instance->_font_data.data(), instance->_font_data.size()))
   {
      Log::Error() << "hud text '" << instance->getObjectId() << "' failed to load font " << font_path;
      return nullptr;
   }
#endif

   instance->_displayed = instance->formatText();

#ifdef DECEPTUS_VRSFML
   instance->_font->getTexture().setSmooth(false);
   instance->_text = std::make_unique<sf::Text>(*instance->_font, sf::Text::Data{});
   instance->_text->position = instance->_position;
   instance->_text->setString(instance->_displayed.c_str());
#else
   instance->_font.setSmooth(false);
   instance->_text = std::make_unique<sf::Text>(instance->_font);
   instance->_text->setPosition(instance->_position);
   instance->_text->setString(instance->_displayed);
#endif

   instance->_text->setCharacterSize(font_size);
   instance->_text->setFillColor(color);

   instance->updatePosition();

   return instance;
}

std::optional<sf::FloatRect> HudText::getBoundingBoxPx()
{
   return std::nullopt;
}

void HudText::draw(sf::RenderTarget& target, sf::RenderTarget& normal)
{
#ifdef DECEPTUS_VRSFML
   draw(target, normal, {});
#else
   if (!_text)
   {
      return;
   }

   const auto previous_view = target.getView();
   const sf::View ortho(sf::FloatRect(
      {0.0f, 0.0f},
      {static_cast<float>(GameConfiguration::getInstance()._view_width),
       static_cast<float>(GameConfiguration::getInstance()._view_height)}
   ));

   target.setView(ortho);
   target.draw(*_text);
   target.setView(previous_view);
#endif
}

void HudText::draw(sf::RenderTarget& target, sf::RenderTarget& normal, const sf::RenderStates& states)
{
#ifdef DECEPTUS_VRSFML
   (void)states;
   if (!_text)
   {
      return;
   }

   const auto ortho = sf::View::fromRect(sf::FloatRect{
      {0.0f, 0.0f},
      {static_cast<float>(GameConfiguration::getInstance()._view_width),
       static_cast<float>(GameConfiguration::getInstance()._view_height)}
   });

   target.draw(*_text, sf::RenderStates{.view = ortho});
#else
   (void)states;
   draw(target, normal);
#endif
}
