#include "menuscreenaudio.h"

#include "framework/tools/localization.h"
#include "framework/tools/sfmlcompat.h"
#include "framework/tools/sfmlstring.h"
#include "game/audio/audio.h"
#include "game/audio/musicplayer.h"
#include "game/config/gameconfiguration.h"
#include "menu.h"
#include "menuaudio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>
#include <utility>

#define STEP_SIZE 10

MenuScreenAudio::MenuScreenAudio()
{
   setFilename("data/menus/audio.psd");
}

void MenuScreenAudio::up()
{
   auto next = static_cast<int32_t>(_selection);
   next--;
   if (next < 0)
   {
      next = static_cast<int32_t>(Selection::Count) - 1;
   }

   _selection = static_cast<Selection>(next);
   updateLayers();

   MenuAudio::play(MenuAudio::SoundEffect::ItemNavigate);
}

void MenuScreenAudio::down()
{
   auto next = static_cast<int32_t>(_selection);
   next++;
   if (next == static_cast<int32_t>(Selection::Count))
   {
      next = 0;
   }

   _selection = static_cast<Selection>(next);
   updateLayers();

   MenuAudio::play(MenuAudio::SoundEffect::ItemNavigate);
}

void MenuScreenAudio::select()
{
   MenuAudio::play(MenuAudio::SoundEffect::ItemSelect);
}

void MenuScreenAudio::back()
{
   Menu::getInstance()->show(Menu::MenuType::Options);
   MenuAudio::play(MenuAudio::SoundEffect::MenuBack);
}

void MenuScreenAudio::set(int32_t x)
{
   switch (_selection)
   {
      case Selection::Master:
      {
         GameConfiguration::getInstance()._audio_volume_master += x;
         break;
      }
      case Selection::Music:
      {
         GameConfiguration::getInstance()._audio_volume_music += x;
         break;
      }
      case Selection::SFX:
      {
         GameConfiguration::getInstance()._audio_volume_sfx += x;
         break;
      }
      case Selection::Count:
      {
         break;
      }
   }

   if (GameConfiguration::getInstance()._audio_volume_master > 100)
   {
      GameConfiguration::getInstance()._audio_volume_master = 100;
   }

   if (GameConfiguration::getInstance()._audio_volume_master < 0)
   {
      GameConfiguration::getInstance()._audio_volume_master = 0;
   }

   if (GameConfiguration::getInstance()._audio_volume_music > 100)
   {
      GameConfiguration::getInstance()._audio_volume_music = 100;
   }

   if (GameConfiguration::getInstance()._audio_volume_music < 0)
   {
      GameConfiguration::getInstance()._audio_volume_music = 0;
   }

   if (GameConfiguration::getInstance()._audio_volume_sfx > 100)
   {
      GameConfiguration::getInstance()._audio_volume_sfx = 100;
   }

   if (GameConfiguration::getInstance()._audio_volume_sfx < 0)
   {
      GameConfiguration::getInstance()._audio_volume_sfx = 0;
   }

   GameConfiguration::getInstance().serializeToFile();

   // update the volume of active threads
   Audio::getInstance().adjustActiveSampleVolume();
   MusicPlayer::getInstance().adjustActiveMusicVolume();

   updateLayers();

   MenuAudio::play(MenuAudio::SoundEffect::ItemTick);
}

void MenuScreenAudio::setDefaults()
{
   GameConfiguration::resetAudioDefaults();
   updateLayers();

   MenuAudio::play(MenuAudio::SoundEffect::Apply);
}

void MenuScreenAudio::highlight(Selection selection)
{
   if (_selection == selection)
   {
      return;
   }

   _selection = selection;
   updateLayers();

   MenuAudio::play(MenuAudio::SoundEffect::ItemNavigate);
}

int32_t MenuScreenAudio::selectedVolume() const
{
   const auto& config = GameConfiguration::getInstance();
   switch (_selection)
   {
      case Selection::Master:
      {
         return config._audio_volume_master;
      }
      case Selection::Music:
      {
         return config._audio_volume_music;
      }
      case Selection::SFX:
      {
         return config._audio_volume_sfx;
      }
      case Selection::Count:
      {
         break;
      }
   }

   return 0;
}

sf::FloatRect MenuScreenAudio::sliderRect(const std::shared_ptr<Layer>& slider_layer) const
{
   // the handle's origin moves it from 50 pixels left of its layer position at volume 0 to 50 pixels
   // right of it at volume 100, see updateLayers()
   constexpr auto half_travel_px = 50.0f;

   const auto position = sfcompat::getPosition(*slider_layer->_sprite);
   const auto handle_size = slider_layer->_sprite->getLocalBounds().size;
   return {{position.x - half_travel_px, position.y}, {2.0f * half_travel_px + handle_size.x, handle_size.y}};
}

void MenuScreenAudio::dragSlider(const std::shared_ptr<Layer>& slider_layer, float pointer_x)
{
   const auto rect = sliderRect(slider_layer);
   const auto handle_width = slider_layer->_sprite->getLocalBounds().size.x;

   // the handle's center follows the pointer
   const auto volume = pointer_x - rect.position.x - (handle_width / 2.0f);
   const auto stepped_volume = std::clamp(static_cast<int32_t>(std::lround(volume / STEP_SIZE)) * STEP_SIZE, 0, 100);

   const auto change = stepped_volume - selectedVolume();
   if (change != 0)
   {
      set(change);
   }
}

std::vector<MenuScreen::PointerArea> MenuScreenAudio::pointerAreas()
{
   std::vector<PointerArea> areas;

   const std::array<std::pair<Selection, std::string>, 3> rows{
      {{Selection::Master, "master_h_0"}, {Selection::Music, "mscVolume_h_0"}, {Selection::SFX, "sfxVolume_h_0"}}
   };

   for (const auto& [selection, slider_layer_name] : rows)
   {
      const auto label_rect = rowRect(_row_label_base_rect, static_cast<int32_t>(selection));
      const auto row_top = label_rect.position.y - (_row_stride - label_rect.size.y) / 2.0f;

      // the handle sits above the bar, so the slider takes the row's full height to cover both
      const auto slider_layer = _layers[slider_layer_name];
      auto slider_rect = sliderRect(slider_layer);
      slider_rect.position.y = row_top;
      slider_rect.size.y = _row_stride;

      const auto highlight_row = [this, selection]() { highlight(selection); };
      const auto nudge = [this](int32_t steps) { set(steps * STEP_SIZE); };

      // the slider first, so the pointer on it drags; the rest of the row only selects it
      areas.push_back(
         {._rect = slider_rect,
          ._highlight = highlight_row,
          ._drag = [this, slider_layer](float pointer_x) { dragSlider(slider_layer, pointer_x); },
          ._scroll = nudge}
      );

      const auto row_right = slider_rect.position.x + slider_rect.size.x;
      areas.push_back(
         {._rect = {{label_rect.position.x, row_top}, {row_right - label_rect.position.x, _row_stride}},
          ._highlight = highlight_row,
          ._scroll = nudge}
      );
   }

   const auto button_area = [](const std::shared_ptr<Layer>& button_layer, const sf::Text& label)
   {
      const auto button_rect = button_layer->_sprite->getGlobalBounds();
      const auto label_rect = label.getGlobalBounds();
      const auto right = label_rect.position.x + label_rect.size.x;
      return sf::FloatRect{button_rect.position, {right - button_rect.position.x, button_rect.size.y}};
   };

   if (_text_back_button && _text_defaults_button)
   {
      const auto& back_layer = isControllerUsed() ? _layers["back_xbox_0"] : _layers["back_pc_0"];
      const auto& defaults_layer = isControllerUsed() ? _layers["defaults_xbox_0"] : _layers["defaults_pc_0"];
      areas.push_back({._rect = button_area(back_layer, *_text_back_button), ._choose = [this]() { back(); }});
      areas.push_back({._rect = button_area(defaults_layer, *_text_defaults_button), ._choose = [this]() { setDefaults(); }});
   }

   return areas;
}

void MenuScreenAudio::keyboardKeyPressed(sf::Keyboard::Key key)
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

   else if (key == sf::Keyboard::Key::Left)
   {
      set(-STEP_SIZE);
   }

   else if (key == sf::Keyboard::Key::Right)
   {
      set(STEP_SIZE);
   }

   else if (key == sf::Keyboard::Key::Escape)
   {
      back();
   }

   else if (key == sf::Keyboard::Key::D)
   {
      setDefaults();
   }
}

void MenuScreenAudio::loadingFinished()
{
   setTitle("header", "Audio", 41);
   setCaption("audio_window-main", "Audio", sf::Color{127, 171, 253});

   for (auto index = 0; index < 11; index++)
   {
      const auto master_value_layer = std::format("master_value_{}", index);
      const auto music_value_layer = std::format("mscVolume_value_{}", index);
      const auto sfx_value_layer = std::format("sfxVolume_value_{}", index);

      _volume_layers_master.push_back(_layers[master_value_layer]);
      _volume_layers_music.push_back(_layers[music_value_layer]);
      _volume_layers_sfx.push_back(_layers[sfx_value_layer]);
   }

   _row_label_base_rect = _layers["master_text_0"]->_sprite->getGlobalBounds();
   _row_help_base_rect = _layers["master_help"]->_sprite->getGlobalBounds();
   _row_stride = _layers["mscVolume_text_0"]->_sprite->getGlobalBounds().position.y - _row_label_base_rect.position.y;

   for (const auto& layer_name :
        {"master_text_0",
         "master_text_1",
         "master_help",
         "mscVolume_text_0",
         "mscVolume_text_1",
         "mscVolume_help",
         "sfxVolume_text_0",
         "sfxVolume_text_1",
         "sfxVolume_help"})
   {
      _layers[layer_name]->_visible = false;
   }

   auto make_label = [this]() -> std::unique_ptr<sf::Text>
   {
#ifdef DECEPTUS_VRSFML
      auto text = std::make_unique<sf::Text>(_font, sf::Text::Data{});
#else
      auto text = std::make_unique<sf::Text>(_font);
#endif
      text->setFont(_font);
      text->setCharacterSize(12);
      return text;
   };

   _master_label = make_label();
   _master_help_text = make_label();
   _master_help_text->setFillColor(color_help_text);

   _music_label = make_label();
   _music_help_text = make_label();
   _music_help_text->setFillColor(color_help_text);

   _sfx_label = make_label();
   _sfx_help_text = make_label();
   _sfx_help_text->setFillColor(color_help_text);

   _text_back_button = make_label();
   _text_back_button->setFillColor(color_label_normal);
   _text_defaults_button = make_label();
   _text_defaults_button->setFillColor(color_label_normal);

   updateLayers();
}

void MenuScreenAudio::showEvent()
{
   updateLayers();
}

void MenuScreenAudio::updateLayers()
{
   const auto master_selected = _selection == Selection::Master;
   const auto sfx_selected = _selection == Selection::SFX;
   const auto music_selected = _selection == Selection::Music;

   _layers["defaults_xbox_0"]->_visible = isControllerUsed();
   _layers["defaults_xbox_1"]->_visible = false;
   _layers["back_xbox_0"]->_visible = isControllerUsed();
   _layers["back_xbox_1"]->_visible = false;

   _layers["defaults_pc_0"]->_visible = !isControllerUsed();
   _layers["defaults_pc_1"]->_visible = false;
   _layers["back_pc_0"]->_visible = !isControllerUsed();
   _layers["back_pc_1"]->_visible = false;

   _layers["sfxVolume_body_0"]->_visible = !sfx_selected;
   _layers["sfxVolume_body_1"]->_visible = sfx_selected;
   _layers["sfxVolume_highlight"]->_visible = sfx_selected;
   _layers["sfxVolume_arrows"]->_visible = sfx_selected;
   _layers["sfxVolume_h_0"]->_visible = !sfx_selected;
   _layers["sfxVolume_h_1"]->_visible = sfx_selected;

   _layers["mscVolume_body_0"]->_visible = !music_selected;
   _layers["mscVolume_body_1"]->_visible = music_selected;
   _layers["mscVolume_highlight"]->_visible = music_selected;
   _layers["mscVolume_arrows"]->_visible = music_selected;
   _layers["mscVolume_h_0"]->_visible = !music_selected;
   _layers["mscVolume_h_1"]->_visible = music_selected;

   _layers["master_body_1"]->_visible = master_selected;
   _layers["master_highlight"]->_visible = master_selected;
   _layers["master_arrows"]->_visible = master_selected;
   _layers["master_h_0"]->_visible = !master_selected;
   _layers["master_h_1"]->_visible = master_selected;

   const auto master_volume = GameConfiguration::getInstance()._audio_volume_master;
   const auto sfx_volume = GameConfiguration::getInstance()._audio_volume_sfx;
   const auto music_volume = GameConfiguration::getInstance()._audio_volume_music;

   const auto master_volume_layer_index = static_cast<int32_t>(master_volume / 10);
   const auto sfx_volume_layer_index = static_cast<int32_t>(sfx_volume / 10);
   const auto music_volume_layer_index = static_cast<int32_t>(music_volume / 10);

   for (auto index = 0; index < 11; index++)
   {
      _volume_layers_master[index]->_visible = (index == master_volume_layer_index);
      _volume_layers_sfx[index]->_visible = (index == sfx_volume_layer_index);
      _volume_layers_music[index]->_visible = (index == music_volume_layer_index);
   }

#ifdef DECEPTUS_VRSFML
   _layers["master_h_0"]->_sprite->origin = {50.0f - master_volume, 0.0f};
   _layers["sfxVolume_h_0"]->_sprite->origin = {50.0f - sfx_volume, 0.0f};
   _layers["mscVolume_h_0"]->_sprite->origin = {50.0f - music_volume, 0.0f};

   _layers["master_h_1"]->_sprite->origin = {50.0f - master_volume, 0.0f};
   _layers["sfxVolume_h_1"]->_sprite->origin = {50.0f - sfx_volume, 0.0f};
   _layers["mscVolume_h_1"]->_sprite->origin = {50.0f - music_volume, 0.0f};
#else
   _layers["master_h_0"]->_sprite->setOrigin({50.0f - master_volume, 0.0f});
   _layers["sfxVolume_h_0"]->_sprite->setOrigin({50.0f - sfx_volume, 0.0f});
   _layers["mscVolume_h_0"]->_sprite->setOrigin({50.0f - music_volume, 0.0f});

   _layers["master_h_1"]->_sprite->setOrigin({50.0f - master_volume, 0.0f});
   _layers["sfxVolume_h_1"]->_sprite->setOrigin({50.0f - sfx_volume, 0.0f});
   _layers["mscVolume_h_1"]->_sprite->setOrigin({50.0f - music_volume, 0.0f});
#endif

   if (!_master_label)
   {
      return;
   }

   _master_label->setString(sftr("Master Volume"));
   _master_label->setFillColor(master_selected ? color_label_selected : color_label_normal);
   placeTextLeft(*_master_label, rowRect(_row_label_base_rect, 0));

   _master_help_text->setString(sftr("Adjust the Master Volume"));

   placeTextCentered(*_master_help_text, _row_help_base_rect);

   _music_label->setString(sftr("Music Volume"));
   _music_label->setFillColor(music_selected ? color_label_selected : color_label_normal);
   placeTextLeft(*_music_label, rowRect(_row_label_base_rect, 1));

   _music_help_text->setString(sftr("Adjust the Music Volume"));

   placeTextCentered(*_music_help_text, _row_help_base_rect);

   _sfx_label->setString(sftr("Sound FX Volume"));
   _sfx_label->setFillColor(sfx_selected ? color_label_selected : color_label_normal);
   placeTextLeft(*_sfx_label, rowRect(_row_label_base_rect, 2));

   _sfx_help_text->setString(sftr("Adjust the Sound FX Volume"));

   placeTextCentered(*_sfx_help_text, _row_help_base_rect);

   const auto& back_layer = isControllerUsed() ? _layers["back_xbox_0"] : _layers["back_pc_0"];
   _text_back_button->setString(sftr("Back"));
   placeTextRightOf(*_text_back_button, back_layer->_sprite->getGlobalBounds());

   const auto& defaults_layer = isControllerUsed() ? _layers["defaults_xbox_0"] : _layers["defaults_pc_0"];
   _text_defaults_button->setString(sftr("Defaults"));
   placeTextRightOf(*_text_defaults_button, defaults_layer->_sprite->getGlobalBounds());
}

void MenuScreenAudio::draw(sf::RenderTarget& window, sf::RenderStates states)
{
   MenuScreen::draw(window, states);

   if (!_master_label)
   {
      return;
   }

   window.draw(*_master_label, states);
   if (_selection == Selection::Master)
   {
      window.draw(*_master_help_text, states);
   }

   window.draw(*_music_label, states);
   if (_selection == Selection::Music)
   {
      window.draw(*_music_help_text, states);
   }

   window.draw(*_sfx_label, states);
   if (_selection == Selection::SFX)
   {
      window.draw(*_sfx_help_text, states);
   }

   window.draw(*_text_back_button, states);
   window.draw(*_text_defaults_button, states);
}

/*
data/menus/audio.psd
    bg_temp
    audio-window-bg
    audio_window-main
    main_body_0
    header
*/
