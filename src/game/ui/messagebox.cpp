#include "messagebox.h"

#include "framework/easings/easings.h"
#include "framework/image/layer.h"
#include "framework/image/psd.h"
#include "framework/joystick/gamecontroller.h"
#include "framework/tools/globalclock.h"
#include "framework/tools/localization.h"
#include "framework/tools/localizedtext.h"
#include "framework/tools/log.h"
#include "framework/tools/sfmlcompat.h"
#include "game/audio/audio.h"
#include "game/config/gameconfiguration.h"
#include "game/controller/gamecontrollerintegration.h"
#include "game/io/texturepool.h"
#include "game/state/displaymode.h"
#include "game/ui/menulabel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace
{
constexpr auto x_offset_left_px = 110.0f;
constexpr auto x_offset_center_px = 160.0f;
constexpr auto x_offset_right_px = 270.0f;
constexpr auto y_offset_top_px = 82.0f;
constexpr auto y_offset_middle_px = 149.0f;
constexpr auto y_offset_bottom_px = 216.0f;
constexpr auto text_margin_x_px = 8.0f;
constexpr auto textbox_width_px = 324.0f;
constexpr auto background_width_px = 318.0f;
constexpr auto text_character_size = 12;

// avatar art is authored to sit in the box's top corner the same way "adam" does in the source psd:
// poking a few pixels past the box's left and top edge rather than sitting fully inside or outside it
constexpr auto avatar_overhang_x_px = 6.0f;
constexpr auto avatar_overhang_y_px = 10.0f;
constexpr auto avatar_text_gap_px = 6.0f;

// the plate hangs below the box, inset from its outer edge. its top covers the box's drop shadow so that no gap shows
constexpr auto name_plate_texture_path = "data/avatars/name_plate.png";
constexpr auto name_plate_inset_x_px = 6.0f;
constexpr auto name_plate_offset_y_px = 75.0f;
constexpr auto name_plate_cap_width_px = 6;
constexpr auto name_plate_text_padding_px = 6;

// the plate image is brighter than it is meant to look, since tinting can only darken it. this tint gives the plain gray plate
constexpr auto name_plate_default_color = sf::Color{98, 98, 98};

/// \brief returns the color halfway between the given color and white.
/// \param color color to make paler.
/// \return the paler color.
sf::Color blendWithWhite(const sf::Color& color)
{
   const auto blend = [](uint8_t channel) { return static_cast<uint8_t>((channel + 255) / 2); };
   return {blend(color.r), blend(color.g), blend(color.b)};
}

static const auto animation_scale_time_show = sf::seconds(0.7f);
static const auto animation_fade_time_show = sf::seconds(0.7f);
static const auto animation_fade_time_hide = sf::seconds(0.5f);

std::unique_ptr<MessageBox> __active;
std::unique_ptr<MessageBox> __previous;

std::string replaceAll(std::string str, const std::string& from, const std::string& to)
{
   size_t start_pos = 0;
   while ((start_pos = str.find(from, start_pos)) != std::string::npos)
   {
      str.replace(start_pos, from.length(), to);
      start_pos += to.length();
   }
   return str;
}

sf::Vector2f pixelLocation(MessageBoxLocation location)
{
   sf::Vector2f pos;

   switch (location)
   {
      case MessageBoxLocation::TopLeft:
      case MessageBoxLocation::MiddleLeft:
      case MessageBoxLocation::BottomLeft:
      {
         pos.x = x_offset_left_px;
         break;
      }
      case MessageBoxLocation::TopCenter:
      case MessageBoxLocation::MiddleCenter:
      case MessageBoxLocation::BottomCenter:
      {
         pos.x = x_offset_center_px;
         break;
      }
      case MessageBoxLocation::TopRight:
      case MessageBoxLocation::MiddleRight:
      case MessageBoxLocation::BottomRight:
      {
         pos.x = x_offset_right_px;
         break;
      }
      case MessageBoxLocation::Invalid:
      {
         break;
      }
   }

   switch (location)
   {
      case MessageBoxLocation::TopLeft:
      case MessageBoxLocation::TopCenter:
      case MessageBoxLocation::TopRight:
      {
         pos.y = y_offset_top_px;
         break;
      }

      case MessageBoxLocation::MiddleLeft:
      case MessageBoxLocation::MiddleCenter:
      case MessageBoxLocation::MiddleRight:
      {
         pos.y = y_offset_middle_px;
         break;
      }

      case MessageBoxLocation::BottomLeft:
      case MessageBoxLocation::BottomCenter:
      case MessageBoxLocation::BottomRight:
      {
         pos.y = y_offset_bottom_px;
         break;
      }
      case MessageBoxLocation::Invalid:
      {
         break;
      }
   }

   return pos;
}

void close(MessageBox::Button button)
{
   auto callback = __active->_callback;

   if (__active->_properties._animate_hide_event)
   {
      __previous = std::move(__active);
      __previous->_closed = true;
      __previous->_hide_time = GlobalClock::getInstance().getElapsedTime();
   }
   else
   {
      __active.reset();
   }

   if (callback)
   {
      callback(button);
   }
}

/// \brief tells whether the pointer is over a shown layer of a dialog.
/// \param box dialog to look at.
/// \param layer_name name of the layer.
/// \param position pointer position in view pixels.
/// \return true when the layer shows and the position lies on it.
bool isLayerUnderPointer(MessageBox& box, const std::string& layer_name, const sf::Vector2f& position)
{
   const auto& layer = box._layers[layer_name];
   return layer && layer->_visible && layer->_sprite && layer->_sprite->getGlobalBounds().contains(position);
}

/// \brief finds the drawn yes or no button under the pointer.
/// \param box dialog to look at.
/// \param position pointer position in view pixels.
/// \return yes or no, or invalid when the pointer is on neither.
MessageBox::Button buttonUnderPointer(MessageBox& box, const sf::Vector2f& position)
{
   if (isLayerUnderPointer(box, "yes_pc_1", position) || isLayerUnderPointer(box, "yes_xbox_1", position))
   {
      return MessageBox::Button::Yes;
   }

   if (isLayerUnderPointer(box, "no_pc_1", position) || isLayerUnderPointer(box, "no_xbox_1", position))
   {
      return MessageBox::Button::No;
   }

   return MessageBox::Button::Invalid;
}

/// \brief finds the key a left click stands for: enter on yes, escape on no, enter anywhere on a box with only ok.
/// \param box dialog that was clicked.
/// \param position pointer position in view pixels.
/// \return the key to act on, or nothing when the click hit no button.
std::optional<sf::Keyboard::Key> keyForLeftClick(MessageBox& box, const sf::Vector2f& position)
{
   const auto button = buttonUnderPointer(box, position);
   if (button == MessageBox::Button::Yes)
   {
      return sf::Keyboard::Key::Enter;
   }

   if (button == MessageBox::Button::No)
   {
      return sf::Keyboard::Key::Escape;
   }

   // a box with only ok draws no button to aim at, so the whole box is the button
   const auto has_only_ok = (box._buttons == static_cast<int32_t>(MessageBox::Button::Ok));
   if (has_only_ok && isLayerUnderPointer(box, "window", position))
   {
      return sf::Keyboard::Key::Enter;
   }

   return std::nullopt;
}

void messageBox(
   MessageBox::Type type,
   const std::string& message,
   const MessageBox::MessageBoxCallback& callback,
   const MessageBox::LayoutProperties& properties,
   int32_t buttons
)
{
   if (properties._animate_show_event)
   {
      Audio::getInstance().playSample({"messagebox_open_01.ogg"});
   }

   __active = std::make_unique<MessageBox>(type, message, callback, properties, buttons);
}

}  // namespace

MessageBox::LayoutProperties MessageBox::__default_properties;

MessageBox::MessageBox(
   MessageBox::Type type,
   const std::string& message,
   const MessageBox::MessageBoxCallback& cb,
   const LayoutProperties& properties,
   int32_t buttons
)
    : _type(type), _callback(cb), _properties(properties), _buttons(buttons)
{
   initializeLayers();
   initializeAvatar();
   initializeNamePlate();
   initializeControllerCallbacks();
   _show_time = GlobalClock::getInstance().getElapsedTime();

   DisplayMode::getInstance().enqueueSet(Display::Modal);

   // text alignment
   const auto pos = pixelLocation(_properties._location) + _properties._pos.value_or(sf::Vector2f{0.0f, 0.0f}) +
                    sf::Vector2f{(properties._centered ? 0.0f : text_margin_x_px) + _avatar_text_offset_x_px, 0.0f};

   // the hand-placed breaks in the source text were measured against english. every other locale is
   // a different length -- japanese is roughly one glyph per english word -- so the lines have to be
   // laid out against the box the text actually goes into rather than against the english ones
   const auto text_width_px = background_width_px - 2.0f * text_margin_x_px - _avatar_reserved_width_px;
   const auto wrapped_message = LocalizedText::wrapRichTextToWidth(message, text_width_px, getFont(), text_character_size);

   const auto segments = RichTextParser::parseRichText(
      wrapped_message,
      getFont(),
      _properties._text_color,
      properties._centered ? RichTextParser::Alignment::Centered : RichTextParser::Alignment::Left,
      textbox_width_px,
      pos,
      text_character_size
   );

   _plain_text = RichTextParser::toString(segments);

   std::transform(
      segments.begin(),
      segments.end(),
      std::back_inserter(_segments),
      [](const RichTextParser::Segment& segment)
      {
#ifdef DECEPTUS_VRSFML
         return TextSegment{*segment.text, segment.text->getFillColor(), std::string(segment.text->getString().data())};
#else
         return TextSegment{*segment.text, segment.text->getFillColor(), segment.text->getString()};
#endif
      }
   );

   // can maybe be removed
   if (properties._animate_text)
   {
      for (auto& segment : _segments)
      {
         segment.text.setString("");
      }
   }

   // a box can be created after MessageBox::update has already run for this frame, so the initial
   // layout has to be the one that update would have given it
   if (_properties._animate_show_event)
   {
      showAnimation();
   }
   else
   {
      noAnimation();
   }
}

MessageBox::~MessageBox()
{
   auto& gci = GameControllerIntegration::getInstance();
   if (gci.isControllerConnected())
   {
      gci.getController()->removeButtonPressedCallback(SDL_GAMEPAD_BUTTON_SOUTH, _button_callback_a);
      gci.getController()->removeButtonPressedCallback(SDL_GAMEPAD_BUTTON_EAST, _button_callback_b);
   }

   DisplayMode::getInstance().enqueueUnset(Display::Modal);
}

void MessageBox::initializeLayers()
{
   static bool __psd_loaded = false;
   static PSD psd;

   if (!__psd_loaded)
   {
      __psd_loaded = true;
      psd.setColorFormat(PSD::ColorFormat::ABGR);
      psd.load("data/game/messagebox.psd");
   }

   // load layers
   for (const auto& layer : psd.getLayers())
   {
      // skip groups
      if (!layer.isImageLayer())
      {
         continue;
      }

      auto tmp = std::make_shared<Layer>();

      try
      {
#ifdef DECEPTUS_VRSFML
         auto texture = std::make_shared<sf::Texture>(
            std::move(*sf::Texture::create(sf::Vector2u{static_cast<uint32_t>(layer.getWidth()), static_cast<uint32_t>(layer.getHeight())}))
         );
         texture->update(reinterpret_cast<const uint8_t*>(layer.getImage().getData().data()));

         auto sprite = std::make_shared<sf::Sprite>();

         sprite->position = {static_cast<float>(layer.getLeft()), static_cast<float>(layer.getTop())};
         sprite->textureRect = sf::FloatRect{{0.0f, 0.0f}, {static_cast<float>(layer.getWidth()), static_cast<float>(layer.getHeight())}};
#else
         auto texture =
            std::make_shared<sf::Texture>(sf::Vector2u{static_cast<uint32_t>(layer.getWidth()), static_cast<uint32_t>(layer.getHeight())});
         texture->update(reinterpret_cast<const uint8_t*>(layer.getImage().getData().data()));

         auto sprite = std::make_shared<sf::Sprite>(*texture);

         sprite->setPosition({static_cast<float>(layer.getLeft()), static_cast<float>(layer.getTop())});
#endif

         tmp->_texture = texture;
         tmp->_sprite = sprite;
      }
      catch (...)
      {
         Log::Fatal() << "failed to create texture: " << layer.getName();
      }

      _layer_stack.push_back(tmp);
      _layers[layer.getName()] = tmp;
   }

   updateButtonLabels();

   _box_content_layers.push_back(_layers["yes_xbox_1"]);
   _box_content_layers.push_back(_layers["no_xbox_1"]);
   _box_content_layers.push_back(_layers["yes_pc_1"]);
   _box_content_layers.push_back(_layers["no_pc_1"]);
   _box_content_layers.push_back(_layers["next_page"]);

   // background layer is unused for now
   _layers["temp_bg"]->_visible = false;

   // initialize positions
#ifdef DECEPTUS_VRSFML
   _window_position_px = _layers["window"]->_sprite->position;
   _background_position_px = _layers["background"]->_sprite->position;
   _next_page_position_px = _layers["next_page"]->_sprite->position;
#else
   _window_position_px = _layers["window"]->_sprite->getPosition();
   _background_position_px = _layers["background"]->_sprite->getPosition();
   _next_page_position_px = _layers["next_page"]->_sprite->getPosition();
#endif
}

void MessageBox::initializeAvatar()
{
   if (!_properties._avatar_texture_path.has_value())
   {
      return;
   }

   auto texture = TexturePool::getInstance().get(_properties._avatar_texture_path.value());
   if (!texture)
   {
      return;
   }

   const auto avatar_size = texture->getSize();
   const auto avatar_width_px = static_cast<float>(avatar_size.x);
   const auto window_width_px = static_cast<float>(_layers["window"]->_texture->getSize().x);
   const auto offset_px = _properties._pos.value_or(sf::Vector2f{0.0f, 0.0f}) + _properties._avatar_offset_px;

   auto sprite = sfcompat::createSprite(*texture);

   if (_properties._avatar_side == MessageBoxAvatarSide::Left)
   {
      const auto avatar_position_px = _window_position_px + offset_px + sf::Vector2f{-avatar_overhang_x_px, -avatar_overhang_y_px};
      sfcompat::setPosition(*sprite, avatar_position_px);
   }
   else
   {
      const auto avatar_position_px =
         _window_position_px + offset_px + sf::Vector2f{window_width_px - avatar_width_px + avatar_overhang_x_px, -avatar_overhang_y_px};

      // mirror the artwork so the avatar faces the text when it sits on the right
      sfcompat::setScale(*sprite, {-1.0f, 1.0f});
      sfcompat::setPosition(*sprite, {avatar_position_px.x + avatar_width_px, avatar_position_px.y});
   }

   auto avatar_layer = std::make_shared<Layer>();
   avatar_layer->_texture = texture;
   avatar_layer->_sprite = sprite;

   // keep the avatar underneath the next page arrow, which it covers when it sits on the right
   _layers["avatar"] = avatar_layer;
   _layer_stack.insert(std::ranges::find(_layer_stack, _layers["next_page"]), avatar_layer);
   _box_content_layers.push_back(avatar_layer);

   // moving the avatar away from the box hands the freed width back to the text
   const auto outward_offset_px =
      (_properties._avatar_side == MessageBoxAvatarSide::Left) ? -_properties._avatar_offset_px.x : _properties._avatar_offset_px.x;
   const auto encroachment_px = std::max(0.0f, avatar_width_px - avatar_overhang_x_px - outward_offset_px);
   _avatar_reserved_width_px = encroachment_px + avatar_text_gap_px;
   _avatar_text_offset_x_px = (_properties._avatar_side == MessageBoxAvatarSide::Left) ? _avatar_reserved_width_px : 0.0f;
}

void MessageBox::initializeNamePlate()
{
   if (_properties._speaker_name.empty())
   {
      return;
   }

   const auto texture = TexturePool::getInstance().get(name_plate_texture_path);
   if (!texture)
   {
      return;
   }

   // the plate keeps the size it was drawn at until a name needs more room
   const auto plate_size = sf::Vector2i{static_cast<int32_t>(texture->getSize().x), static_cast<int32_t>(texture->getSize().y)};
   const auto text_width_px = MenuLabel::measureWidth(_properties._speaker_name, text_character_size);
   const auto size = sf::Vector2i{std::max(plate_size.x, text_width_px + 2 * name_plate_text_padding_px), plate_size.y};

   const auto window_width_px = static_cast<float>(_layers["window"]->_texture->getSize().x);
   const auto offset_x_px = (_properties._avatar_side == MessageBoxAvatarSide::Left)
                               ? name_plate_inset_x_px
                               : window_width_px - name_plate_inset_x_px - static_cast<float>(size.x);
   const auto position_px =
      _window_position_px + _properties._pos.value_or(sf::Vector2f{0.0f, 0.0f}) + sf::Vector2f{offset_x_px, name_plate_offset_y_px};

   const auto add_layer =
      [&](const std::shared_ptr<sf::Texture>& layer_texture, const sf::Vector2f& layer_position_px, const sf::Color& color)
   {
      auto layer = std::make_shared<Layer>();
      layer->_texture = layer_texture;
      layer->_sprite = sfcompat::createSprite(*layer_texture);
      sfcompat::setPosition(*layer->_sprite, layer_position_px);
      _layer_stack.push_back(layer);
      _name_plate_layers.push_back({layer, color});
      return layer;
   };

   const auto plate_layer = add_layer(texture, position_px, _properties._speaker_plate_color.value_or(name_plate_default_color));
   MenuLabel::compose(
      *plate_layer, size, MenuLabel::stretchedPlate(sf::IntRect{{0, 0}, plate_size}, 0, size.x, name_plate_cap_width_px), {}
   );

   // the name is drawn once in white and then shown three times: as its own shadow, in the speaker's color, and in a paler tone
   // that covers the upper half of the letters
   const auto name_color = _properties._speaker_name_color.value_or(_properties._text_color);
   const auto shadow_layer = add_layer(texture, position_px + sf::Vector2f{0.0f, 1.0f}, sf::Color::Black);
   MenuLabel::compose(
      *shadow_layer,
      size,
      {},
      {MenuLabel::Label{._text = _properties._speaker_name, ._box = sf::IntRect{{0, 0}, size}, ._character_size = text_character_size}}
   );

   add_layer(shadow_layer->_texture, position_px, name_color);

   // the letters are centered on the plate, so its middle row is theirs, too
   const auto upper_half_layer = add_layer(shadow_layer->_texture, position_px, blendWithWhite(name_color));
   const auto upper_half_height_px = (size.y + 1) / 2;
#ifdef DECEPTUS_VRSFML
   sfcompat::setTextureRect(
      *upper_half_layer->_sprite, sf::FloatRect{{0.0f, 0.0f}, {static_cast<float>(size.x), static_cast<float>(upper_half_height_px)}}
   );
#else
   sfcompat::setTextureRect(*upper_half_layer->_sprite, sf::IntRect{{0, 0}, {size.x, upper_half_height_px}});
#endif
}

void MessageBox::updateNamePlateColor(uint8_t alpha)
{
   for (const auto& [layer, layer_color] : _name_plate_layers)
   {
      auto color = layer_color;
      color.a = alpha;
      sfcompat::setColor(*layer->_sprite, color);
   }
}

void MessageBox::updateButtonLabels()
{
   // each button layer is a key or pad icon with a word next to it. the icon is kept and the word
   // comes from the translation table, which makes the layer as wide as the translation needs, so
   // the two buttons are placed again at the offsets from the box center that the artwork has
   struct ButtonLayout
   {
      std::string _layer_name;
      int32_t _icon_width_px;
      std::string _text;
      int32_t _center_offset_x_px;
   };

   constexpr auto icon_gap_px = 5;

   const std::vector<ButtonLayout> buttons{
      {._layer_name = "yes_xbox_1", ._icon_width_px = 20, ._text = "Yes", ._center_offset_x_px = 67},
      {._layer_name = "yes_pc_1", ._icon_width_px = 25, ._text = "Yes", ._center_offset_x_px = 67},
      {._layer_name = "no_xbox_1", ._icon_width_px = 19, ._text = "No", ._center_offset_x_px = -67},
      {._layer_name = "no_pc_1", ._icon_width_px = 21, ._text = "No", ._center_offset_x_px = -67},
   };

   for (const auto& button : buttons)
   {
      const auto& layer = _layers[button._layer_name];
      if (!layer || !layer->_texture || !layer->_sprite)
      {
         continue;
      }

      const auto layer_size = layer->_texture->getSize();
      const auto height_px = static_cast<int32_t>(layer_size.y);
      const auto text_width_px = MenuLabel::measureWidth(button._text, text_character_size);
      const auto width_px = button._icon_width_px + icon_gap_px + text_width_px;

      MenuLabel::compose(
         *layer,
         {width_px, height_px},
         {MenuLabel::KeptRegion{
            ._source = sf::IntRect{{0, 0}, {button._icon_width_px, height_px}},  //
            ._target = sf::Vector2i{0, 0}
         }},
         {MenuLabel::Label{
            ._text = button._text,
            ._box = sf::IntRect{{button._icon_width_px + icon_gap_px, 0}, {text_width_px, height_px}},
            ._align = MenuLabel::Align::Left,
            ._character_size = text_character_size,
            ._color = sf::Color{232, 219, 243}
         }}
      );

      const auto position = sfcompat::getPosition(*layer->_sprite);
      const auto box_center_x_px = static_cast<float>(GameConfiguration::getInstance()._view_width) / 2.0f;
      const auto x_px = box_center_x_px + static_cast<float>(button._center_offset_x_px) - static_cast<float>(width_px) / 2.0f;
      sfcompat::setPosition(*layer->_sprite, {static_cast<float>(static_cast<int32_t>(x_px)), position.y});
   }
}

bool MessageBox::keyboardKeyPressed(sf::Keyboard::Key key)
{
   if (!__active)
   {
      return false;
   }

   if (__active->_closed)
   {
      return false;
   }

   if (__active->_state != DisplayState::Visible && __active->_state != DisplayState::ShowAnimation)
   {
      return false;
   }

   MessageBox::Button button = MessageBox::Button::Invalid;

   // yay
   if (key == sf::Keyboard::Key::Enter)
   {
      Audio::getInstance().playSample({"messagebox_confirm.ogg"});

      if (__active->_buttons & static_cast<int32_t>(Button::Yes))
      {
         button = Button::Yes;
      }
      else if (__active->_buttons & static_cast<int32_t>(Button::Ok))
      {
         button = Button::Ok;
      }

      if (__active->_properties._animate_text)
      {
#ifdef DECEPTUS_VRSFML
         if (__active->_char_animate_index < __active->_plain_text.size())
#else
         if (__active->_char_animate_index < __active->_plain_text.getSize())
#endif
         {
            __active->_properties._animate_text = false;
            return true;
         }
      }
   }

   // nay
   if (key == sf::Keyboard::Key::Escape)
   {
      Audio::getInstance().playSample({"messagebox_cancel.ogg"});

      if (__active->_buttons & static_cast<int32_t>(Button::No))
      {
         button = Button::No;
      }
      else if (__active->_buttons & static_cast<int32_t>(Button::Cancel))
      {
         button = Button::Cancel;
      }
   }

   // call callback and close message box
   if (button != MessageBox::Button::Invalid)
   {
      close(button);
   }

   return true;
}

bool MessageBox::mouseButtonPressed(sf::Mouse::Button button, const sf::Vector2f& position)
{
   if (!__active)
   {
      return false;
   }

   if (button == sf::Mouse::Button::Right)
   {
      return keyboardKeyPressed(sf::Keyboard::Key::Escape);
   }

   if (button != sf::Mouse::Button::Left)
   {
      return true;
   }

   const auto key = keyForLeftClick(*__active, position);
   if (!key.has_value())
   {
      return true;
   }

   return keyboardKeyPressed(key.value());
}

void MessageBox::highlightButtonUnderPointer(const std::optional<sf::Vector2f>& pointer_position)
{
   if (!__active)
   {
      return;
   }

   __active->_highlighted_button =
      pointer_position.has_value() ? buttonUnderPointer(*__active, pointer_position.value()) : Button::Invalid;
}

bool MessageBox::isActive()
{
   return __active != nullptr;
}

void MessageBox::reset()
{
   __active.reset();
}

void MessageBox::initializeControllerCallbacks()
{
   auto& gci = GameControllerIntegration::getInstance();
   if (gci.isControllerConnected())
   {
      _button_callback_a = [this]() { _button_callback_key = sf::Keyboard::Key::Enter; };
      _button_callback_b = [this]() { _button_callback_key = sf::Keyboard::Key::Escape; };

      gci.getController()->addButtonPressedCallback(SDL_GAMEPAD_BUTTON_SOUTH, _button_callback_a);
      gci.getController()->addButtonPressedCallback(SDL_GAMEPAD_BUTTON_EAST, _button_callback_b);
   }
}

void MessageBox::drawLayers(sf::RenderTarget& window, const sf::RenderStates& states)
{
   for (auto& layer : _layer_stack)
   {
      if (layer->_visible)
      {
         layer->draw(window, states);
      }
   }
}

void MessageBox::drawText(sf::RenderTarget& window, const sf::RenderStates& states)
{
   updateTextAnimation();

   for (const auto& segment : _segments)
   {
      window.draw(segment.text, states);
   }
}

void MessageBox::draw(sf::RenderTarget& window, const sf::RenderStates& states)
{
   const auto messageboxes = {__active.get(), __previous.get()};
   const auto has_valid_ptr = std::ranges::any_of(messageboxes, [](const auto ptr) { return ptr != nullptr; });

   if (!has_valid_ptr)
   {
      return;
   }

   // set up an ortho view with screen dimensions
#ifdef DECEPTUS_VRSFML
   const sf::View pixel_ortho = sf::View::fromRect(sf::FloatRect(
      {0.0f, 0.0f},
      {static_cast<float>(GameConfiguration::getInstance()._view_width), static_cast<float>(GameConfiguration::getInstance()._view_height)}
   ));
   sf::RenderStates ortho_states = states;
   ortho_states.view = pixel_ortho;
#else
   sf::View pixel_ortho(sf::FloatRect(
      {0.0f, 0.0f},
      {static_cast<float>(GameConfiguration::getInstance()._view_width), static_cast<float>(GameConfiguration::getInstance()._view_height)}
   ));

   window.setView(pixel_ortho);
#endif

   for (auto messagebox : messageboxes)
   {
      if (messagebox)
      {
#ifdef DECEPTUS_VRSFML
         messagebox->drawLayers(window, ortho_states);
         messagebox->drawText(window, ortho_states);
#else
         messagebox->drawLayers(window, states);
         messagebox->drawText(window, states);
#endif
      }
   }
}

void MessageBox::updateTextAnimation()
{
   static const std::array<float, 5> text_speeds = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};

   auto x =
      (GlobalClock::getInstance().getElapsedTime().asSeconds() - _show_time.asSeconds() -
       (_properties._animate_show_event ? animation_scale_time_show.asSeconds() : 0.0f));

   x *= _properties._animate_text_speed;
   x *= text_speeds[GameConfiguration::getInstance()._text_speed];

   // if the thing is animated we want to wait for the animation_scale_time to pass
   // so x might go into negative for that duration.
   x = std::max(0.0f, x);

#ifdef DECEPTUS_VRSFML
   const auto to =
      !_properties._animate_text ? _plain_text.size() : std::min(static_cast<uint32_t>(x), static_cast<uint32_t>(_plain_text.size()));
#else
   const auto to =
      !_properties._animate_text ? _plain_text.getSize() : std::min(static_cast<uint32_t>(x), static_cast<uint32_t>(_plain_text.getSize()));
#endif

   int32_t accumulated_chars_from_segments = 0;
   if (_char_animate_index != to)
   {
      _char_animate_index = to;
      for (auto& segment : _segments)
      {
#ifdef DECEPTUS_VRSFML
         accumulated_chars_from_segments += static_cast<int32_t>(segment.plain_text.size());
         if (to < static_cast<uint32_t>(accumulated_chars_from_segments))
         {
            // draw only subset of segment
            const auto chars_to_draw = segment.plain_text.size() - (static_cast<uint32_t>(accumulated_chars_from_segments) - to);
            const auto subset = segment.plain_text.substr(0, chars_to_draw);
            segment.text.setString(subset.c_str());
            break;
         }

         segment.text.setString(segment.plain_text.c_str());
#else
         accumulated_chars_from_segments += static_cast<int32_t>(segment.plain_text.getSize());
         if (to < static_cast<uint32_t>(accumulated_chars_from_segments))
         {
            // draw only subset of segment
            const auto chars_to_draw = segment.plain_text.getSize() - (static_cast<uint32_t>(accumulated_chars_from_segments) - to);
            const auto subset = segment.plain_text.substring(0, chars_to_draw);
            segment.text.setString(subset);
            break;
         }

         segment.text.setString(segment.plain_text);
#endif
      }
   }
}

void MessageBox::update(const sf::Time& dt)
{
   if (__active)
   {
      // handle emulated keypress event in update call to make sure it's processed before the next render call
      if (__active->_button_callback_key.has_value())
      {
         const auto key = __active->_button_callback_key.value();
         __active->_button_callback_key.reset();
         __active->keyboardKeyPressed(key);
      }

      // keyboard press event might actually delete the active messagebox
      if (__active)
      {
         __active->_elapsed += dt;
         __active->updateBoxContentLayers();

         // default to visible until adjusted by either showAnimation or hideAnimation
         __active->_state = DisplayState::Visible;

         if (!__active->_closed)
         {
            if (__active->_properties._animate_show_event)
            {
               __active->showAnimation();
            }
            else
            {
               // the position and alpha must be updated regardless of show/hide events
               __active->noAnimation();
            }
         }
      }
   }

   if (__previous)
   {
      if (__previous->_properties._animate_hide_event && __previous->_closed)
      {
         __previous->hideAnimation();
      }

      if (__previous->_reset_instance)
      {
         __previous.reset();
      }
   }
}

void MessageBox::updateBoxContentLayers()
{
   const auto xbox = (GameControllerIntegration::getInstance().isControllerConnected());
   const auto buttons = __active->_buttons;

   // init button layers
   _layers["yes_xbox_1"]->_visible = xbox && (buttons & static_cast<int32_t>(MessageBox::Button::Yes));
   _layers["no_xbox_1"]->_visible = xbox && (buttons & static_cast<int32_t>(MessageBox::Button::No));
   _layers["yes_pc_1"]->_visible = !xbox && (buttons & static_cast<int32_t>(MessageBox::Button::Yes));
   _layers["no_pc_1"]->_visible = !xbox && (buttons & static_cast<int32_t>(MessageBox::Button::No));

   // next page arrow
   _layers["next_page"]->_visible = _properties._show_next;
}

void MessageBox::updateNextPageIcon()
{
   const auto offset_px = _properties._pos.value_or(sf::Vector2f{0.0f, 0.0f});

   constexpr auto animation_speed = 8.0f;
   constexpr auto animation_amplitude = 3.0f;

   auto next_page_layer = _layers["next_page"];
#ifdef DECEPTUS_VRSFML
   next_page_layer->_sprite->position =
      _next_page_position_px + offset_px + sf::Vector2f{0.0f, std::sin(_elapsed.asSeconds() * animation_speed) * animation_amplitude};
#else
   next_page_layer->_sprite->setPosition(
      _next_page_position_px + offset_px + sf::Vector2f{0.0f, std::sin(_elapsed.asSeconds() * animation_speed) * animation_amplitude}
   );
#endif
}

void MessageBox::noAnimation()
{
   auto background_color = _properties._background_color;
   auto window_layer = _layers["window"];
   auto background_layer = _layers["background"];

   const auto offset_px = _properties._pos.value_or(sf::Vector2f{0.0f, 0.0f});

#ifdef DECEPTUS_VRSFML
   window_layer->_sprite->color = sf::Color::White;
   window_layer->_sprite->scale = {1.0f, 1.0f};
   window_layer->_sprite->position = _window_position_px + offset_px;

   background_layer->_sprite->color = background_color;
   background_layer->_sprite->scale = {1.0f, 1.0f};
   background_layer->_sprite->position = _background_position_px + offset_px;
#else
   window_layer->_sprite->setColor(sf::Color::White);
   window_layer->_sprite->setScale({1.0f, 1.0f});
   window_layer->_sprite->setPosition(_window_position_px + offset_px);

   background_layer->_sprite->setColor(background_color);
   background_layer->_sprite->setScale({1.0f, 1.0f});
   background_layer->_sprite->setPosition(_background_position_px + offset_px);
#endif

   updateNextPageIcon();
   updateTextAndButtonColor(1.0f);

   // update state
   _state = MessageBox::DisplayState::Visible;
}

void MessageBox::updateTextAndButtonColor(float contents_alpha)
{
   const auto contents_alpha_scaled = contents_alpha * 255;
   const auto alpha = static_cast<uint8_t>(contents_alpha_scaled);
   const auto color = sf::Color{255, 255, 255, alpha};

   for (auto& segment : _segments)
   {
      auto text_color = segment.color;
      text_color.a = alpha;
      segment.text.setFillColor(text_color);
   }

   for (const auto& layer : _box_content_layers)
   {
#ifdef DECEPTUS_VRSFML
      layer->_sprite->color = color;
#else
      layer->_sprite->setColor(color);
#endif
   }

   updateNamePlateColor(alpha);

   // the button under the pointer stands out because the other one dims, as the artwork has no lit state
   if (_highlighted_button == Button::Invalid)
   {
      return;
   }

   constexpr auto unhighlighted_brightness = 0.55f;
   const auto dimmed_channel = static_cast<uint8_t>(255 * unhighlighted_brightness);
   const auto dimmed_color = sf::Color{dimmed_channel, dimmed_channel, dimmed_channel, alpha};
   const auto dimmed_layer_names = (_highlighted_button == Button::Yes) ? std::array<std::string, 2>{"no_pc_1", "no_xbox_1"}
                                                                        : std::array<std::string, 2>{"yes_pc_1", "yes_xbox_1"};
   for (const auto& layer_name : dimmed_layer_names)
   {
#ifdef DECEPTUS_VRSFML
      _layers[layer_name]->_sprite->color = dimmed_color;
#else
      _layers[layer_name]->_sprite->setColor(dimmed_color);
#endif
   }
}

void MessageBox::showAnimation()
{
   auto contents_alpha = 1.0f;
   const auto visible_time = GlobalClock::getInstance().getElapsedTime() - _show_time;

   auto background_color = _properties._background_color;

   auto window_layer = _layers["window"];
   auto background_layer = _layers["background"];

   const auto offset = _properties._pos.value_or(sf::Vector2f{0.0f, 0.0f});

   if (visible_time < animation_scale_time_show)  // zoom effect
   {
      contents_alpha = 0.0f;

      const auto t_normalized = visible_time.asSeconds() / animation_scale_time_show.asSeconds();
      const auto scale_x = Easings::easeOutBack<float>(t_normalized);
      const auto scale_y = scale_x;

      background_color.a = static_cast<uint8_t>(t_normalized * 255);

      const auto background_scale_offset = (background_width_px - background_width_px * scale_x) * 0.5f;
      const auto background_pos_x_px = _background_position_px.x + background_scale_offset + offset.x;
      const auto background_pos_y_px = _background_position_px.y + offset.y;

      const auto window_scale_offset = (textbox_width_px - textbox_width_px * scale_x) * 0.5f;
      const auto window_pos_x_px = _window_position_px.x + window_scale_offset + offset.x;
      const auto window_pos_y_px = _window_position_px.y + offset.y;
      const auto window_color = sf::Color{255, 255, 255, static_cast<uint8_t>(t_normalized * 255)};

#ifdef DECEPTUS_VRSFML
      window_layer->_sprite->color = window_color;
      window_layer->_sprite->scale = {scale_x, scale_y};
      window_layer->_sprite->position = {window_pos_x_px, window_pos_y_px};

      background_layer->_sprite->color = background_color;
      background_layer->_sprite->scale = {scale_x, scale_y};
      background_layer->_sprite->position = {background_pos_x_px, background_pos_y_px};
#else
      window_layer->_sprite->setColor(window_color);
      window_layer->_sprite->setScale({scale_x, scale_y});
      window_layer->_sprite->setPosition({window_pos_x_px, window_pos_y_px});

      background_layer->_sprite->setColor(background_color);
      background_layer->_sprite->setScale({scale_x, scale_y});
      background_layer->_sprite->setPosition({background_pos_x_px, background_pos_y_px});
#endif
   }
   else  // fade in
   {
#ifdef DECEPTUS_VRSFML
      window_layer->_sprite->color = sf::Color::White;
      window_layer->_sprite->scale = {1.0f, 1.0f};
      window_layer->_sprite->position = _window_position_px + offset;

      background_layer->_sprite->color = background_color;
      background_layer->_sprite->scale = {1.0f, 1.0f};
      background_layer->_sprite->position = _background_position_px + offset;
#else
      window_layer->_sprite->setColor(sf::Color::White);
      window_layer->_sprite->setScale({1.0f, 1.0f});
      window_layer->_sprite->setPosition(_window_position_px + offset);

      background_layer->_sprite->setColor(background_color);
      background_layer->_sprite->setScale({1.0f, 1.0f});
      background_layer->_sprite->setPosition(_background_position_px + offset);
#endif

      if (visible_time < animation_scale_time_show + animation_fade_time_show)
      {
         const auto t_normalized =
            (visible_time.asSeconds() - animation_scale_time_show.asSeconds()) / animation_fade_time_show.asSeconds();

         contents_alpha = t_normalized;
      }
   }

   updateNextPageIcon();
   updateTextAndButtonColor(contents_alpha);

   // update state
   _state = (contents_alpha * 255 < 255) ? MessageBox::DisplayState::ShowAnimation : MessageBox::DisplayState::Visible;
}

void MessageBox::hideAnimation()
{
   const auto elapsed_time = GlobalClock::getInstance().getElapsedTime() - __previous->_hide_time;

   const auto t_normalized = elapsed_time.asSeconds() / animation_fade_time_hide.asSeconds();
   const auto contents_alpha = 1.0f - t_normalized;
   const auto contents_alpha_scaled = static_cast<uint8_t>(contents_alpha * 255);

   if (contents_alpha < 0.0f)
   {
      _reset_instance = true;
   }
   else
   {
      const auto window_color = sf::Color{255, 255, 255, contents_alpha_scaled};
      auto background_color = _properties._background_color;
      background_color.a = contents_alpha_scaled;

#ifdef DECEPTUS_VRSFML
      _layers["window"]->_sprite->color = window_color;
      _layers["background"]->_sprite->color = background_color;
#else
      _layers["window"]->_sprite->setColor(window_color);
      _layers["background"]->_sprite->setColor(background_color);
#endif

      for (const auto& layer : _box_content_layers)
      {
#ifdef DECEPTUS_VRSFML
         layer->_sprite->color = window_color;
#else
         layer->_sprite->setColor(window_color);
#endif
      }

      updateNamePlateColor(contents_alpha_scaled);

      for (auto& segment : _segments)
      {
         auto text_color = segment.color;
         text_color.a = contents_alpha_scaled;
         segment.text.setFillColor(text_color);
      }
   }

   // update state
   _state = (contents_alpha_scaled > 0) ? MessageBox::DisplayState::HideAnimation : MessageBox::DisplayState::Hidden;
}

void MessageBox::info(const std::string& message, const MessageBoxCallback& callback, const LayoutProperties& properties, int32_t buttons)
{
   if (__active)
   {
      Log::Info() << "messagebox blocked" << std::endl;
      return;
   }

   messageBox(MessageBox::Type::Info, message, callback, properties, buttons);
}

void MessageBox::question(
   const std::string& message,
   const MessageBox::MessageBoxCallback& callback,
   const LayoutProperties& properties,
   int32_t buttons
)
{
   if (__active)
   {
      Log::Info() << "messagebox blocked" << std::endl;
      return;
   }

   messageBox(MessageBox::Type::Info, message, callback, properties, buttons);
}
