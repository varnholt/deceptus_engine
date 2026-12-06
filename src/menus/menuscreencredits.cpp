#include "menuscreencredits.h"

#include "framework/tools/sfmlstring.h"
#include "menu.h"
#include "menuaudio.h"

MenuScreenCredits::MenuScreenCredits()
{
   setFilename("data/menus/credits.psd");

#ifdef DECEPTUS_VRSFML
   _text_code = std::make_unique<sf::Text>(_font, sf::Text::Data{});
#else
   _text_code = std::make_unique<sf::Text>(_font);
#endif
   _text_code->setFont(_font);
   _text_code->setString(sftr("Code: Matthias Varnholt"));
   _text_code->setCharacterSize(12);
#ifdef DECEPTUS_VRSFML
   _text_code->position = {220.0f, 155.0f};
#else
   _text_code->setPosition({220.0f, 155.0f});
#endif
   _text_code->setFillColor(sf::Color{232, 219, 243});

#ifdef DECEPTUS_VRSFML
   _text_artwork = std::make_unique<sf::Text>(_font, sf::Text::Data{});
#else
   _text_artwork = std::make_unique<sf::Text>(_font);
#endif
   _text_artwork->setFont(_font);
   _text_artwork->setString(sftr("Artwork: dstar"));
   _text_artwork->setCharacterSize(12);
#ifdef DECEPTUS_VRSFML
   _text_artwork->position = {220.0f, 177.0f};
#else
   _text_artwork->setPosition({220.0f, 177.0f});
#endif
   _text_artwork->setFillColor(sf::Color{232, 219, 243});

#ifdef DECEPTUS_VRSFML
   _text_back_button = std::make_unique<sf::Text>(_font, sf::Text::Data{});
#else
   _text_back_button = std::make_unique<sf::Text>(_font);
#endif
   _text_back_button->setCharacterSize(12);
   _text_back_button->setFillColor(color_label_normal);
}

void MenuScreenCredits::draw(sf::RenderTarget& window, sf::RenderStates states)
{
   MenuScreen::draw(window, states);
   window.draw(*_text_code, states);
   window.draw(*_text_artwork, states);

   if (!_text_back_button)
   {
      return;
   }
   window.draw(*_text_back_button, states);
}

void MenuScreenCredits::loadingFinished()
{
   updateLayers();
}

void MenuScreenCredits::updateLayers()
{
   _layers["back_xbox_0"]->_visible = isControllerUsed();
   _layers["back_xbox_1"]->_visible = false;

   _layers["back_pc_0"]->_visible = !isControllerUsed();
   _layers["back_pc_1"]->_visible = false;

   if (!_text_back_button)
   {
      return;
   }
   const auto& back_layer = isControllerUsed() ? _layers["back_xbox_0"] : _layers["back_pc_0"];
   _text_back_button->setString(sftr("Back"));
   placeTextRightOf(*_text_back_button, back_layer->_sprite->getGlobalBounds());
}

void MenuScreenCredits::up()
{
   MenuAudio::play(MenuAudio::SoundEffect::ItemNavigate);
}

void MenuScreenCredits::down()
{
   MenuAudio::play(MenuAudio::SoundEffect::ItemNavigate);
}

void MenuScreenCredits::select()
{
   MenuAudio::play(MenuAudio::SoundEffect::ItemSelect);
}

void MenuScreenCredits::back()
{
   Menu::getInstance()->show(Menu::MenuType::Options);
   MenuAudio::play(MenuAudio::SoundEffect::MenuBack);
}

void MenuScreenCredits::keyboardKeyPressed(sf::Keyboard::Key key)
{
   if (key == sf::Keyboard::Key::Up)
   {
      up();
   }

   else if (key == sf::Keyboard::Key::Down)
   {
      down();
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

std::vector<MenuScreen::PointerArea> MenuScreenCredits::pointerAreas()
{
   if (!_text_back_button)
   {
      return {};
   }

   // the button image and its label to the right of it
   return {{._rect = buttonPointerRect("back", *_text_back_button), ._choose = [this]() { back(); }}};
}

/*
data/menus/credits.psd
    bg_tmp

*/
