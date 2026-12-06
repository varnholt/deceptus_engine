#include "menuscreennameselect.h"

#include "framework/tools/localization.h"
#include "framework/tools/platformuser.h"
#include "framework/tools/sfmlstring.h"
#include "game/state/gamestate.h"
#include "game/state/savestate.h"
#include "menu.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>

namespace
{
static const int32_t char_width = 19;
static const int32_t char_height = 24;
static const int32_t grid_columns = 13;  //!< letters per row of the grid
static const int32_t grid_rows = 5;      //!< rows of letters in the grid
static const size_t max_length = 11;
}  // namespace

MenuScreenNameSelect::MenuScreenNameSelect()
{
#ifdef DECEPTUS_VRSFML
   _text = std::make_unique<sf::Text>(_font, sf::Text::Data{});
#else
   _text = std::make_unique<sf::Text>(_font);
#endif
   _text->setFont(_font);
   _text->setCharacterSize(12);
   _text->setFillColor(sf::Color{232, 219, 243});

   setFilename("data/menus/nameselect.psd");

   _chars = {
      'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V',
      'W', 'X', 'Y', 'Z', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r',
      's', 't', 'u', 'v', 'w', 'x', 'y', 'z', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '!', '.', '-',
   };

#ifdef DECEPTUS_VRSFML
   _text_cancel_button = std::make_unique<sf::Text>(_font, sf::Text::Data{});
#else
   _text_cancel_button = std::make_unique<sf::Text>(_font);
#endif
   _text_cancel_button->setCharacterSize(12);
   _text_cancel_button->setFillColor(color_label_normal);
#ifdef DECEPTUS_VRSFML
   _text_delete_button = std::make_unique<sf::Text>(_font, sf::Text::Data{});
#else
   _text_delete_button = std::make_unique<sf::Text>(_font);
#endif
   _text_delete_button->setCharacterSize(12);
   _text_delete_button->setFillColor(color_label_normal);
#ifdef DECEPTUS_VRSFML
   _text_confirm_button = std::make_unique<sf::Text>(_font, sf::Text::Data{});
#else
   _text_confirm_button = std::make_unique<sf::Text>(_font);
#endif
   _text_confirm_button->setCharacterSize(12);
   _text_confirm_button->setFillColor(color_label_normal);
}

void MenuScreenNameSelect::up()
{
   _char_offset.y--;
   _char_offset.y = std::max(_char_offset.y, 0);
   updateLayers();
}

void MenuScreenNameSelect::down()
{
   _char_offset.y++;
   _char_offset.y = std::min(_char_offset.y, 4);
   updateLayers();
}

void MenuScreenNameSelect::left()
{
   _char_offset.x--;
   _char_offset.x = std::max(_char_offset.x, 0);
   updateLayers();
}

void MenuScreenNameSelect::right()
{
   _char_offset.x++;
   _char_offset.x = std::min(_char_offset.x, 12);
   updateLayers();
}

void MenuScreenNameSelect::select()
{
   if (_name.empty())
   {
      return;
   }

   Menu::getInstance()->hide();
   GameState::getInstance().enqueueResume();

   SaveState::getCurrent()._player_info._name = _name;

   // request level-reloading since we updated the save state
   SaveState::getCurrent()._load_level_requested = true;
}

void MenuScreenNameSelect::back()
{
   Menu::getInstance()->show(Menu::MenuType::FileSelect);
}

void MenuScreenNameSelect::updateText()
{
   // draw text
#ifdef DECEPTUS_VRSFML
   _text->setString(_name.c_str());
#else
   _text->setString(_name);
#endif
   const auto text_rect = _text->getLocalBounds();
   const auto x_offset_px = (_name_rect.size.x - text_rect.size.x) * 0.5f;
   const auto x_px = _name_rect.position.x + x_offset_px;
#ifdef DECEPTUS_VRSFML
   _text->position = {x_px, _name_rect.position.y};
#else
   _text->setPosition({x_px, _name_rect.position.y});
#endif
}

void MenuScreenNameSelect::chop()
{
   if (_name.empty())
   {
      return;
   }

   _name.pop_back();
   updateText();
   updateLayers();
}

void MenuScreenNameSelect::appendChar(char c)
{
   _name += c;
   updateText();
   updateLayers();
}

void MenuScreenNameSelect::keyboardKeyPressed(sf::Keyboard::Key key)
{
   _shift += static_cast<int32_t>(key == sf::Keyboard::Key::LShift);
   _shift += static_cast<int32_t>(key == sf::Keyboard::Key::RShift);

   if (key >= sf::Keyboard::Key::A && key <= sf::Keyboard::Key::Z)
   {
      if (_name.size() >= max_length)
      {
         return;
      }

      const auto c = _chars[static_cast<uint32_t>(key) + (_shift ? 0 : 26)];
      appendChar(c);
   }

   if (key == sf::Keyboard::Key::Delete || key == sf::Keyboard::Key::Backspace)
   {
      chop();
   }

   if (key == sf::Keyboard::Key::Up)
   {
      up();
   }

   else if (key == sf::Keyboard::Key::Down)
   {
      down();
   }

   if (key == sf::Keyboard::Key::Left)
   {
      left();
   }

   else if (key == sf::Keyboard::Key::Right)
   {
      right();
   }

   else if (key == sf::Keyboard::Key::Enter)
   {
      select();
   }

   else if (key == sf::Keyboard::Key::Escape)
   {
      back();
   }
}

void MenuScreenNameSelect::keyboardKeyReleased(sf::Keyboard::Key key)
{
   _shift -= static_cast<int32_t>(key == sf::Keyboard::Key::LShift);
   _shift -= static_cast<int32_t>(key == sf::Keyboard::Key::RShift);
}

void MenuScreenNameSelect::controllerButtonX()
{
   chop();
}

void MenuScreenNameSelect::controllerButtonY()
{
   char c = _chars[static_cast<size_t>(_char_offset.x + _char_offset.y * 13)];
   appendChar(c);
}

void MenuScreenNameSelect::highlight(const sf::Vector2i& cell)
{
   if (_char_offset == cell)
   {
      return;
   }

   _char_offset = cell;
   updateLayers();
}

std::vector<MenuScreen::PointerArea> MenuScreenNameSelect::pointerAreas()
{
   std::vector<PointerArea> areas;

   // the grid cells are laid out like the cursor positions in updateLayers()
   for (auto row = 0; row < grid_rows; ++row)
   {
      for (auto column = 0; column < grid_columns; ++column)
      {
         const sf::Vector2i cell{column, row};
         const sf::Vector2f cell_position{_char_origin.x + static_cast<float>(column * char_width), _char_origin.y + static_cast<float>(row * char_height)};

         areas.push_back(
            {._rect = {cell_position, {static_cast<float>(char_width), static_cast<float>(char_height)}},
             ._highlight = [this, cell]() { highlight(cell); },
             ._choose = [this]() { controllerButtonY(); }}
         );
      }
   }

   if (_text_cancel_button && _text_delete_button && _text_confirm_button)
   {
      areas.push_back({._rect = buttonPointerRect("cancel", *_text_cancel_button), ._choose = [this]() { back(); }});
      areas.push_back({._rect = buttonPointerRect("delete", *_text_delete_button), ._choose = [this]() { chop(); }});
      areas.push_back({._rect = buttonPointerRect("confirm", *_text_confirm_button), ._choose = [this]() { select(); }});
   }

   return areas;
}

std::string MenuScreenNameSelect::keepSupportedChars(std::string_view raw_name) const
{
   std::string supported_name;

   for (const auto raw_char : raw_name)
   {
      if (supported_name.size() == max_length)
      {
         break;
      }

      if (std::find(_chars.begin(), _chars.end(), raw_char) != _chars.end())
      {
         supported_name += raw_char;
      }
   }

   return supported_name;
}

void MenuScreenNameSelect::retrieveUsername()
{
   // the name is edited with the on-screen character grid, so the suggestion has to consist of
   // characters that grid can produce: anything else has no glyph in the menu font and could
   // not be typed back in after a delete
   _name = keepSupportedChars(PlatformUser::getUserName());

   if (!_name.empty())
   {
      _name[0] = static_cast<char>(std::toupper(_name[0]));
      updateText();
   }
}

void MenuScreenNameSelect::loadingFinished()
{
   setTitle("title", "New Game", 34);
   setCaption("Please enter your name", "Please enter your name", sf::Color{106, 105, 141});
   setCaption("name-error-msg", "The name must be between 2-12 characters long.", sf::Color{106, 105, 141});

   const auto cursor = _layers["cursor"];
#ifdef DECEPTUS_VRSFML
   _char_origin.x = cursor->_sprite->position.x;
   _char_origin.y = cursor->_sprite->position.y;
#else
   _char_origin.x = cursor->_sprite->getPosition().x;
   _char_origin.y = cursor->_sprite->getPosition().y;
#endif

   const auto player_name = _layers["players-name"];
#ifdef DECEPTUS_VRSFML
   _name_rect.position.x = player_name->_sprite->position.x;
   _name_rect.position.y = player_name->_sprite->position.y;
#else
   _name_rect.position.x = player_name->_sprite->getPosition().x;
   _name_rect.position.y = player_name->_sprite->getPosition().y;
#endif
   _name_rect.size.x = static_cast<float>(player_name->_texture->getSize().x);

   retrieveUsername();
   updateLayers();
}

void MenuScreenNameSelect::updateLayers()
{
   auto cursor = _layers["cursor"];
#ifdef DECEPTUS_VRSFML
   cursor->_sprite->position = {
      static_cast<float>(_char_origin.x + _char_offset.x * char_width), static_cast<float>(_char_origin.y + _char_offset.y * char_height)
   };
#else
   cursor->_sprite->setPosition(
      {static_cast<float>(_char_origin.x + _char_offset.x * char_width), static_cast<float>(_char_origin.y + _char_offset.y * char_height)}
   );
#endif

   _layers["players-name"]->_visible = false;
   _layers["temp_bg"]->_visible = true;
   _layers["title"]->_visible = true;
   _layers["window"]->_visible = true;

   _layers["name-error-msg"]->_visible = false;
   _layers["Please enter your name"]->_visible = true;

   _layers["delete_xbox_0"]->_visible = isControllerUsed();
   _layers["delete_xbox_1"]->_visible = false;
   _layers["delete_pc_0"]->_visible = !isControllerUsed();
   _layers["delete_pc_1"]->_visible = false;

   _layers["confirm_xbox_0"]->_visible = isControllerUsed();
   _layers["confirm_xbox_1"]->_visible = false;
   _layers["confirm_pc_0"]->_visible = !isControllerUsed();
   _layers["confirm_pc_1"]->_visible = false;

   _layers["cancel_xbox_0"]->_visible = isControllerUsed();
   _layers["cancel_xbox_1"]->_visible = false;
   _layers["cancel_pc_0"]->_visible = !isControllerUsed();
   _layers["cancel_pc_1"]->_visible = false;

   if (!_text_cancel_button)
   {
      return;
   }

   const auto& cancel_layer = isControllerUsed() ? _layers["cancel_xbox_0"] : _layers["cancel_pc_0"];
   _text_cancel_button->setString(sftr("Cancel"));
   placeTextRightOf(*_text_cancel_button, cancel_layer->_sprite->getGlobalBounds());

   const auto& delete_layer = isControllerUsed() ? _layers["delete_xbox_0"] : _layers["delete_pc_0"];
   _text_delete_button->setString(sftr("Delete"));
   placeTextRightOf(*_text_delete_button, delete_layer->_sprite->getGlobalBounds());

   const auto& confirm_layer = isControllerUsed() ? _layers["confirm_xbox_0"] : _layers["confirm_pc_0"];
   _text_confirm_button->setString(sftr("Confirm"));
   placeTextRightOf(*_text_confirm_button, confirm_layer->_sprite->getGlobalBounds());
}

void MenuScreenNameSelect::draw(sf::RenderTarget& window, sf::RenderStates states)
{
   MenuScreen::draw(window, states);
   window.draw(*_text, states);

   if (!_text_cancel_button)
   {
      return;
   }
   window.draw(*_text_cancel_button, states);
   window.draw(*_text_delete_button, states);
   window.draw(*_text_confirm_button, states);
}
