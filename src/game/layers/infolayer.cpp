#include "infolayer.h"

#include "framework/easings/easings.h"
#include "framework/image/psd.h"
#include "framework/tools/globalclock.h"
#include "framework/tools/localization.h"
#include "framework/tools/log.h"
#include "framework/tools/sfmlcompat.h"
#include "framework/tools/sfmlstring.h"
#include "game/animation/animationframedata.h"
#include "game/camera/camerapanorama.h"
#include "game/config/gameconfiguration.h"
#include "game/config/inputconfiguration.h"
#include "game/controller/gamecontrollerintegration.h"
#include "game/debug/console.h"
#include "game/io/texturepool.h"
#include "game/level/roomupdater.h"
#include "game/mechanisms/controllerkeymap.h"
#include "game/player/extratable.h"
#include "game/player/playerinfo.h"
#include "game/player/playerregistry.h"
#include "game/state/displaymode.h"
#include "game/state/gamestate.h"
#include "game/state/savestate.h"

#include <iostream>
#include <set>
#include <sstream>

namespace
{

//! white, and see-through enough to read the level behind it
const sf::Color demo_hint_color{255, 255, 255, 120};

//! the menus draw their titles at twice the font's native size
constexpr auto demo_hint_scale = 2.0f;

using HighResDuration = std::chrono::high_resolution_clock::duration;
HighResDuration getRandomDuration(const HighResDuration& min_duration, const HighResDuration& max_duration)
{
   const auto min_duration_count = min_duration.count();
   const auto max_duration_count = max_duration.count();

   const auto factor = 0.01f * (std::rand() % 100);
   const auto delta = max_duration_count - min_duration_count;

   const auto random_duration_count = min_duration_count + static_cast<HighResDuration::rep>(factor * delta);
   HighResDuration random_duration(random_duration_count);
   return random_duration;
}

constexpr auto heart_layer_count = 10;
constexpr auto heart_quarter_layer_count = heart_layer_count * 4;

constexpr auto frame_0_pos_x_px = 5;
constexpr auto frame_0_pos_y_px = 16;
constexpr auto frame_1_pos_x_px = 43;
constexpr auto frame_1_pos_y_px = 16;

// the ui icon atlas is a grid of PIXELS_PER_TILE sized cells, so the button icons are placed by their
// cell rather than by their visible pixels. a small icon draws its artwork at cell offset 5, 4, so the
// two positions below put those pixels exactly where the old fixed x/y badges of the psd used to sit,
// at the bottom right of each item frame
constexpr auto slot_button_0_pos_x_px = 23;
constexpr auto slot_button_0_pos_y_px = 41;
constexpr auto slot_button_1_pos_x_px = 62;
constexpr auto slot_button_1_pos_y_px = 41;

constexpr auto heart_pos_x_px = 81.0f;
constexpr auto heart_pos_y_px = 19.0f;
constexpr auto stamina_pos_x_px = 81.0f;
constexpr auto stamina_pos_y_px = 28.0f;
constexpr auto skull_pos_x_px = 32.0f;
constexpr auto skull_pos_y_px = 0.0f;
constexpr auto console_base_font_size_px = 7u;
}  // namespace

InfoLayer::InfoLayer()
{
   _font.load("data/game/font.png", "data/game/font.map");

   const auto player_health_layers = {
      "1",
      "2",
      "3",
      "4",
      "5",
      "6",
      "7",
      "8",
      "9",
      "10",
      "11",
      "12",
      "13",
      "14",
      "15",
      "16",
      "17",
      "18",
      "19",
      "20",
      "21",
      "22",
      "23",
      "24",
      "25",
      "26",
      "27",
      "28",
      "29",
      "30",
      "31",
      "32",
      "33",
      "34",
      "35",
      "36",
      "37",
      "38",
      "39",
      "40",
      "hp_slot_01",
      "hp_slot_02",
      "hp_slot_03",
      "hp_slot_04",
      "hp_slot_05",
      "hp_slot_06",
      "hp_slot_07",
      "hp_slot_08",
      "hp_slot_09",
      "hp_slot_10",
      "hp_slot_11",
      "hp_slot_12",
      "hp_slot_13",
      "hp_slot_03 #1",
      "energy_1",
      "energy_2",
      "energy_3",
      "energy_4",
      "energy_5",
      "energy_6",
      "character_window",
      "weapon_none_icon",
   };

   // load ingame psd
   PSD psd;
   psd.setColorFormat(PSD::ColorFormat::ABGR);
   psd.load("data/game/ingame_ui.psd");

   for (const auto& psd_layer : psd.getLayers())
   {
      // skip groups
      if (!psd_layer.isImageLayer())
      {
         continue;
      }

      auto layer = std::make_shared<Layer>();

      try
      {
         const auto texture_size = sf::Vector2u(psd_layer.getWidth(), psd_layer.getHeight());
#ifdef DECEPTUS_VRSFML
         auto texture_result = sf::Texture::create(texture_size);
         if (!texture_result)
         {
            throw std::runtime_error("failed to create texture");
         }
         auto texture = std::make_shared<sf::Texture>(std::move(*texture_result));
         texture->update(reinterpret_cast<const uint8_t*>(psd_layer.getImage().getData().data()));

         auto sprite = std::make_shared<sf::Sprite>();
         sprite->position = {static_cast<float>(psd_layer.getLeft()), static_cast<float>(psd_layer.getTop())};
         sprite->textureRect =
            sf::FloatRect{{0.0f, 0.0f}, {static_cast<float>(psd_layer.getWidth()), static_cast<float>(psd_layer.getHeight())}};
#else
         auto texture = std::make_shared<sf::Texture>(texture_size);
         texture->update(reinterpret_cast<const uint8_t*>(psd_layer.getImage().getData().data()));

         auto sprite = std::make_shared<sf::Sprite>(*texture);
         sprite->setPosition({static_cast<float>(psd_layer.getLeft()), static_cast<float>(psd_layer.getTop())});
#endif

         layer->_visible = psd_layer.isVisible();
         layer->_texture = texture;
         layer->_sprite = sprite;

         auto layer_data = std::make_shared<LayerData>(layer);
         layer_data->_pos = sfcompat::getPosition(*sprite);
         _layers[psd_layer.getName()] = layer_data;

         // store all player health related layers
         if (std::ranges::contains(player_health_layers, psd_layer.getName()))
         {
            _player_health_layers.push_back(layer_data);
         }
      }
      catch (...)
      {
         Log::Fatal() << "failed to create texture: " << psd_layer.getName();
      }
   }

   // init heart layers
   _heart_layers.reserve(heart_quarter_layer_count);
   for (auto i = 1u; i <= heart_quarter_layer_count; i++)
   {
      _heart_layers.push_back(_layers[std::format("{}", i)]->_layer);
   }

   _stamina_layers.reserve(6);
   for (auto i = 1u; i <= 6; i++)
   {
      _stamina_layers.push_back(_layers[std::format("energy_{}", i)]->_layer);
   }

   _character_window_layer = _layers["character_window"]->_layer;

   loadSlotButtonIcons();

   // load heart animation
   const auto heart_animation_interval_ms = sf::milliseconds(100);
   std::vector<sf::Time> heart_animation_interval_times;
   constexpr auto frame_count = 6 * 8 + 7;
   for (auto i = 0; i < frame_count; i++)
   {
      heart_animation_interval_times.push_back(heart_animation_interval_ms);
   }

   AnimationFrameData frames{
      TexturePool::getInstance().get("data/sprites/health.png"), {0, 0}, 24, 24, frame_count, 8, heart_animation_interval_times, 0
   };

   _heart_animation._frames = frames._frames;
   _heart_animation._color_texture = frames._texture;
   _heart_animation.setFrameTimes(frames._frame_times);
   sfcompat::setOrigin(_heart_animation, frames._origin);
   _heart_animation._reset_to_first_frame = false;

   // init min/max durations for randomized animations
   using namespace std::chrono_literals;
   _animation_heart_duration_range = {8s, 12s};
   _animation_stamina_duration_range = {8s, 12s};
   _animation_skull_blink_duration_range = {8s, 12s};

   _animation_pool.setGarbageCollectorEnabled(false);  // don't clear animations

   _animation_heart = _animation_pool.create("heart", heart_pos_x_px, heart_pos_y_px, false, false);
   _animation_stamina = _animation_pool.create("stamina", stamina_pos_x_px, stamina_pos_y_px, false, false);
   _animation_skull_blink = _animation_pool.create("skull_blink", skull_pos_x_px, skull_pos_y_px, false, false);
   _animation_hp_unlock_left = _animation_pool.create("hp_unlock_left", 0.0f, 0.0f, false, false);
   _animation_hp_unlock_right = _animation_pool.create("hp_unlock_right", 0.0f, 0.0f, false, false);

   const auto view_width_px = GameConfiguration::getInstance()._view_width;
   const auto view_height_px = GameConfiguration::getInstance()._view_height;
   _loading_anim._animation = _animation_pool.create("loading", view_width_px - 45 - 3, view_height_px - 45 - 3, false, false);
   _loading_anim._animation->_reset_to_first_frame = true;
   _loading_anim._animation->_looped = true;
   _loading_anim._animation->setAlpha(0);

   _animation_heart->_reset_to_first_frame = false;
   _animation_stamina->_reset_to_first_frame = false;
   _animation_skull_blink->_reset_to_first_frame = false;
   _animation_hp_unlock_left->_reset_to_first_frame = false;
   _animation_hp_unlock_right->_reset_to_first_frame = false;

   _event_replay_playing = _layers["icon_playing"]->_layer;
   _event_replay_recording = _layers["icon_recording"]->_layer;

   loadInventoryItems();
   updateHealthLayerOffsets();
}

void InfoLayer::loadInventoryItems()
{
   const auto& inventory = SaveState::getPlayerInfo()._inventory;
   const auto& inventory_item_descriptions = inventory.getDescriptions();
   _inventory_texture = TexturePool::getInstance().get("data/sprites/inventory_items.png");

   std::ranges::for_each(
      inventory_item_descriptions,
      [this](const auto& image)
      {
   // store sprites
#ifdef DECEPTUS_VRSFML
         std::unique_ptr<sf::Sprite> sprite = std::make_unique<sf::Sprite>();
         sprite->textureRect = sf::FloatRect{
            {static_cast<float>(image._x_px), static_cast<float>(image._y_px)},
            {static_cast<float>(image._width_px), static_cast<float>(image._height_px)}
         };
#else
         std::unique_ptr<sf::Sprite> sprite = std::make_unique<sf::Sprite>(*_inventory_texture);
         sprite->setTextureRect(sf::IntRect({image._x_px, image._y_px}, {image._width_px, image._height_px}));
#endif
         _sprites[image._name] = std::move(sprite);
      }
   );

#ifdef DECEPTUS_VRSFML
   auto inventory_item_1 = std::make_unique<sf::Sprite>();
   auto inventory_item_2 = std::make_unique<sf::Sprite>();
   inventory_item_1->textureRect = {};
   inventory_item_2->textureRect = {};
   inventory_item_1->position = {frame_0_pos_x_px, frame_0_pos_y_px};
   inventory_item_2->position = {frame_1_pos_x_px, frame_1_pos_y_px};
#else
   auto inventory_item_1 = std::make_unique<sf::Sprite>(*_inventory_texture);
   auto inventory_item_2 = std::make_unique<sf::Sprite>(*_inventory_texture);
   inventory_item_1->setTextureRect({});
   inventory_item_2->setTextureRect({});
   inventory_item_1->setPosition({frame_0_pos_x_px, frame_0_pos_y_px});
   inventory_item_2->setPosition({frame_1_pos_x_px, frame_1_pos_y_px});
#endif
   _inventory_sprites[0] = std::move(inventory_item_1);
   _inventory_sprites[1] = std::move(inventory_item_2);
}

void InfoLayer::loadSlotButtonIcons()
{
   _slot_button_texture = TexturePool::getInstance().get("data/game/ui_icons.png");

#ifdef DECEPTUS_VRSFML
   auto slot_button_0 = std::make_unique<sf::Sprite>();
   auto slot_button_1 = std::make_unique<sf::Sprite>();
   slot_button_0->textureRect = {};
   slot_button_1->textureRect = {};
   slot_button_0->position = {slot_button_0_pos_x_px, slot_button_0_pos_y_px};
   slot_button_1->position = {slot_button_1_pos_x_px, slot_button_1_pos_y_px};
#else
   auto slot_button_0 = std::make_unique<sf::Sprite>(*_slot_button_texture);
   auto slot_button_1 = std::make_unique<sf::Sprite>(*_slot_button_texture);
   slot_button_0->setTextureRect({});
   slot_button_1->setTextureRect({});
   slot_button_0->setPosition({slot_button_0_pos_x_px, slot_button_0_pos_y_px});
   slot_button_1->setPosition({slot_button_1_pos_x_px, slot_button_1_pos_y_px});
#endif

   _slot_button_sprites[0] = std::move(slot_button_0);
   _slot_button_sprites[1] = std::move(slot_button_1);
}

void InfoLayer::updateSlotButtonIcons()
{
   const auto& player = PlayerRegistry::getFirst();
   const auto controller_used = player && player->getControls()->isControllerUsedLast();

   constexpr std::array<KeyPressed, 2> slot_actions{KeyPressedSlot1, KeyPressedSlot2};
   const auto& input_configuration = InputConfiguration::getInstance();
   const auto icon_brand = ControllerKeyMap::brandForConnectedController();

   for (auto slot_index = 0u; slot_index < slot_actions.size(); slot_index++)
   {
      const auto action = slot_actions[slot_index];

      std::string icon_name;
      if (controller_used)
      {
         const auto button_it = input_configuration._action_to_controller_button.find(action);
         if (button_it != input_configuration._action_to_controller_button.cend())
         {
            icon_name = ControllerKeyMap::iconNameForControllerButton(button_it->second);
         }
      }
      else
      {
         const auto key_it = input_configuration._action_to_key.find(action);
         if (key_it != input_configuration._action_to_key.cend())
         {
            icon_name = ControllerKeyMap::iconNameForKeyboardKey(key_it->second);
         }
      }

      std::optional<std::pair<int32_t, int32_t>> icon_position;
      if (!icon_name.empty())
      {
         icon_position = ControllerKeyMap::getArrayPosition(icon_name, icon_brand, ControllerKeyMap::IconSize::Small);
      }

      if (!icon_position.has_value())
      {
         // the icon atlas covers the keys and buttons the game ships with, but a player is free to
         // bind a slot to something it has no artwork for, and a pad brand does not necessarily draw
         // every button either. that is a cosmetic gap, so the slot is drawn without a button hint
         // rather than with a wrong one
#ifdef DECEPTUS_VRSFML
         sfcompat::setTextureRect(*_slot_button_sprites[slot_index], sf::FloatRect{});
#else
         sfcompat::setTextureRect(*_slot_button_sprites[slot_index], sf::IntRect{});
#endif
         continue;
      }

#ifdef DECEPTUS_VRSFML
      const auto icon_rect = sf::FloatRect{
         {static_cast<float>(icon_position->first * PIXELS_PER_TILE), static_cast<float>(icon_position->second * PIXELS_PER_TILE)},
         {static_cast<float>(PIXELS_PER_TILE), static_cast<float>(PIXELS_PER_TILE)}
      };
#else
      const auto icon_rect =
         sf::IntRect{{icon_position->first * PIXELS_PER_TILE, icon_position->second * PIXELS_PER_TILE}, {PIXELS_PER_TILE, PIXELS_PER_TILE}};
#endif

      sfcompat::setTextureRect(*_slot_button_sprites[slot_index], icon_rect);
   }
}

void InfoLayer::updateInventoryItems()
{
   const auto& inventory = SaveState::getPlayerInfo()._inventory;
   for (auto i = 0u; i < inventory._slots.size(); i++)
   {
      const auto slot = inventory._slots[i];

      if (slot.empty())
      {
         continue;
      }

      // find rather than operator[], which would insert a null sprite for an unknown slot and leave
      // the table quietly growing a broken entry every frame
      const auto sprite_it = _sprites.find(slot);

      if (sprite_it == _sprites.end() || sprite_it->second == nullptr)
      {
         // a missing icon is a cosmetic problem, so the item is drawn without one rather than taken
         // as a reason to end the process. warned once per slot, because this runs every frame
         static std::set<std::string> warned_slots;
         if (warned_slots.insert(slot).second)
         {
            Log::Error() << "no item description for '" << slot << "', it will have no icon. please edit inventory_items.json";
         }

         continue;
      }

      sfcompat::setTextureRect(*_inventory_sprites[i], sfcompat::getTextureRect(*sprite_it->second));
   }
}

void InfoLayer::updateHealthLayerOffsets()
{
   // loading
   // -> move in health bar
   // not loading
   // -> move out health bar
   // if game state 'not running' detected
   // -> reset
   const auto now = GlobalClock::getInstance().getElapsedTime();
   constexpr auto duration_show_s = 1.0f;
   constexpr auto duration_hide_s = 1.0f;

   if (GameState::getInstance().getMode() == ExecutionMode::NotRunning)
   {
      _hide_time_health.reset();
      _player_health_x_offset = x_offset_hidden;

      // a pending slide-in must be deferred here, not dropped: wasm loads levels synchronously
      // inside the update loop, so setLoading(false) can land in a frame where the queued
      // 'running' mode has not been synced yet. re-stamping keeps the effect at its first frame
      // (fully hidden) until the game actually runs.
      if (_show_time_health.has_value())
      {
         _show_time_health = now;
      }
   }

   // when an effect runs out its offset is snapped to the final value rather than left wherever the
   // last evaluated frame happened to put it. a single long frame (a fullscreen transition, a level
   // load) can step the normalized time straight past 1.0, which used to leave the hud parked a few
   // pixels short of its target for good, since nothing touches the offset afterwards.
   if (_hide_time_health.has_value())
   {
      // evaluate hide time
      const auto time_diff_s = (now - _hide_time_health.value()).asSeconds();
      const auto time_diff_norm = time_diff_s / duration_hide_s;
      if (time_diff_norm <= 1.0f)
      {
         const auto time_diff_norm_clamped = std::clamp(time_diff_norm, 0.0f, 1.0f);
         const auto time_diff_eased = Easings::easeInQuad<float>(time_diff_norm_clamped);
         _player_health_x_offset = std::min(_player_health_x_offset, time_diff_eased * x_offset_hidden);
      }
      else
      {
         _player_health_x_offset = x_offset_hidden;
         _hide_time_health.reset();
      }
   }
   else if (_show_time_health.has_value())
   {
      // evaluate show time
      const auto time_diff_s = (now - _show_time_health.value()).asSeconds();
      const auto time_diff_norm = time_diff_s / duration_show_s;
      if (time_diff_norm <= 1.0f)
      {
         const auto time_diff_norm_clamped = std::clamp(time_diff_norm, 0.0f, 1.0f);
         const auto time_diff_eased = Easings::easeOutCubic<float>(time_diff_norm_clamped);
         _player_health_x_offset = (1.0f - time_diff_eased) * x_offset_hidden;
      }
      else
      {
         _player_health_x_offset = 0.0f;
         _show_time_health.reset();
      }
   }

   std::ranges::for_each(
      _player_health_layers,
      [this](const std::shared_ptr<LayerData>& layer_data)
      {
         auto layer = layer_data->_layer;
         sfcompat::setPosition(*layer->_sprite, {layer_data->_pos.x + _player_health_x_offset, layer_data->_pos.y});
      }
   );

   sfcompat::setPosition(*_animation_heart, {heart_pos_x_px + _player_health_x_offset, heart_pos_y_px});
   sfcompat::setPosition(*_animation_stamina, {stamina_pos_x_px + _player_health_x_offset, stamina_pos_y_px});
   sfcompat::setPosition(*_animation_skull_blink, {skull_pos_x_px + _player_health_x_offset, skull_pos_y_px});
   sfcompat::setPosition(*_animation_hp_unlock_left, {_player_health_x_offset, 0.0f});
   sfcompat::setPosition(*_animation_hp_unlock_right, {_player_health_x_offset, 0.0f});

   sfcompat::setPosition(*_inventory_sprites[0], {frame_0_pos_x_px + _player_health_x_offset, frame_0_pos_y_px});
   sfcompat::setPosition(*_inventory_sprites[1], {frame_1_pos_x_px + _player_health_x_offset, frame_1_pos_y_px});

   sfcompat::setPosition(*_slot_button_sprites[0], {slot_button_0_pos_x_px + _player_health_x_offset, slot_button_0_pos_y_px});
   sfcompat::setPosition(*_slot_button_sprites[1], {slot_button_1_pos_x_px + _player_health_x_offset, slot_button_1_pos_y_px});
}

void InfoLayer::drawHealth(sf::RenderTarget& window, sf::RenderStates states)
{
   if (!GameConfiguration::getInstance()._hud_show_status_panel)
   {
      return;
   }

   const auto& extra_table = SaveState::getPlayerInfo()._extra_table;
   const auto heart_quarters = extra_table._health._health;

   _character_window_layer->draw(window, states);

   const auto stamina = static_cast<int32_t>(extra_table._health._stamina * 6.0f);
   for (auto i = 0; i < stamina; i++)
   {
      _stamina_layers[i]->draw(window, states);
   }

   for (auto i = 0; i < heart_quarters; i++)
   {
      _heart_layers[i]->draw(window, states);
   }

   drawInventoryItem(window, states);

   if (_animation_duration_heart < _next_animation_duration_heart)
   {
      _animation_heart->draw(window, states);
   }

   if (_animation_duration_stamina < _next_animation_duration_stamina)
   {
      _animation_stamina->draw(window, states);
   }

   if (_animation_duration_skull_blink < _next_animation_duration_skull_blink)
   {
      _animation_skull_blink->draw(window, states);
   }
}

void InfoLayer::drawCameraPanorama(sf::RenderTarget& window, sf::RenderStates states)
{
   if (CameraPanorama::getInstance().isKeyboardLookActive())
   {
      auto layer_cpan_up = _layers["cpan_up"]->_layer;
      auto layer_cpan_down = _layers["cpan_down"]->_layer;
      auto layer_cpan_left = _layers["cpan_left"]->_layer;
      auto layer_cpan_right = _layers["cpan_right"]->_layer;

      layer_cpan_up->draw(window, states);
      layer_cpan_down->draw(window, states);
      layer_cpan_left->draw(window, states);
      layer_cpan_right->draw(window, states);
   }
}

void InfoLayer::drawLoading(sf::RenderTarget& window, sf::RenderStates states)
{
   // we don't need the autosave icon for now
   // auto layer_autosave = _layers["autosave"]->_layer;
   // if (layer_autosave->_visible)
   // {
   //    layer_autosave->draw(window, states);
   // }

   _loading_anim.draw(window, states);
}

void InfoLayer::LoadingAnimation::show()
{
   _fade_state = LoadingFadeState::FadeIn;
   _animation->seekToStart();
   _animation->play();
   _show_time = GlobalClock::getInstance().getElapsedTime();
   _hide_time.reset();
}

void InfoLayer::LoadingAnimation::hide()
{
   _hide_pending = true;
}

void InfoLayer::LoadingAnimation::update(const sf::Time& delta_time)
{
   // workflow
   // 1) show_time becomes valid
   // 2) fade in
   // 3) animation keeps updated with alpha = 255
   // 4) hide_time becomes valid
   // 5) fade out
   // 6) alpha becomes 0
   // 7) stop animation
   //
   // hide_time can become valid while still fading in,
   // i.e. wait for fade in to finish before fading out

   // nothing to do if both start and stop time are invalid
   if (!_show_time.has_value() && !_hide_time.has_value() && !_hide_pending)
   {
      return;
   }

   static sf::Time show_duration = sf::seconds(2.0f);
   static sf::Time hide_duration = sf::seconds(2.0f);
   constexpr auto alpha_change_rate = 1.0f;
   const auto now = GlobalClock::getInstance().getElapsedTime();

   // consume pending hide on the main thread to avoid data races on _hide_time/_show_time
   if (_hide_pending.exchange(false) && _fade_state != LoadingFadeState::None)
   {
      _hide_time = now - sf::seconds((1.0f - _alpha) * hide_duration.asSeconds());
      _show_time.reset();
      _fade_state = LoadingFadeState::Keep;
   }

   auto alpha = _alpha;

   if (_show_time.has_value() && _fade_state == LoadingFadeState::FadeIn)  // fade in
   {
      alpha = std::min(1.0f, (now - _show_time.value()).asSeconds() / show_duration.asSeconds());

      if (alpha > 1.0f - std::numeric_limits<float>::epsilon())
      {
         _fade_state = LoadingFadeState::Keep;
      }
   }
   else if (_hide_time.has_value() && (_fade_state == LoadingFadeState::Keep || _fade_state == LoadingFadeState::FadeIn))  // fade out
   {
      alpha = 1.0f - std::max(0.0f, (now - _hide_time.value()).asSeconds() / hide_duration.asSeconds());
   }

   const auto alpha_byte = static_cast<uint8_t>(alpha * 255.0f);
   const auto current_alpha_byte = static_cast<uint8_t>(this->_alpha * 255.0f);

   // hide complete, we're done.
   if (alpha <= 0.0f && _hide_time.has_value())
   {
      _animation->stop();
      _hide_time.reset();
      _show_time.reset();
      _fade_state = LoadingFadeState::None;
   }

   if (alpha_byte != current_alpha_byte)
   {
      _alpha = alpha;
      _animation->setAlpha(alpha_byte);
   }

   _animation->update(delta_time);
}

void InfoLayer::LoadingAnimation::draw(sf::RenderTarget& window, sf::RenderStates states)
{
   if (_fade_state == LoadingFadeState::None)
   {
      return;
   }
   _animation->setVisible(true);
   _animation->draw(window, states);
}

void InfoLayer::drawEventReplay(sf::RenderStates states, sf::RenderTarget& window)
{
   if (_event_replay_recording->_visible)
   {
      _event_replay_recording->draw(window, states);
   }

   if (_event_replay_playing->_visible)
   {
      _event_replay_playing->draw(window, states);
   }
}

void InfoLayer::draw(sf::RenderTarget& window, sf::RenderStates states)
{
   if (!DisplayMode::getInstance().isSet(Display::InfoLayer))
   {
      return;
   }

   const auto w = GameConfiguration::getInstance()._view_width;
   const auto h = GameConfiguration::getInstance()._view_height;
#ifdef DECEPTUS_VRSFML
   const sf::View view = sf::View::fromRect(sf::FloatRect{{0.0f, 0.0f}, {static_cast<float>(w), static_cast<float>(h)}});
   states.view = view;
#else
   const sf::View view(sf::FloatRect({0.0f, 0.0f}, {static_cast<float>(w), static_cast<float>(h)}));
   window.setView(view);
#endif

   drawCameraPanorama(window, states);
   drawHealth(window, states);
   drawEventReplay(states, window);
   drawLoading(window, states);
   drawDemoHint(window, states);
}

void InfoLayer::drawDemoHint(sf::RenderTarget& window, sf::RenderStates states)
{
   if (!DisplayMode::getInstance().isSet(Display::Demo))
   {
      return;
   }

   // a demo ends on any input, and which input that is depends on what the player has in their hands
   const auto& hint_text = GameControllerIntegration::getInstance().isControllerConnected() ? sftr("Press any button to return to menu")
                                                                                            : sftr("Press any key to return to menu");

#ifdef DECEPTUS_VRSFML
   sf::Text hint(getFont(), sf::Text::Data{});
#else
   sf::Text hint(getFont());
#endif

   // the menu titles are drawn at the font's native size and scaled up from there rather than
   // rendered at a larger size, which is what keeps the glyph pixels square
   hint.setCharacterSize(getFontNativeCharacterSize());
   hint.setString(hint_text);
   hint.setFillColor(demo_hint_color);
   sfcompat::setScale(hint, {demo_hint_scale, demo_hint_scale});

   const auto bounds = hint.getLocalBounds();
   const auto view_width_px = static_cast<float>(GameConfiguration::getInstance()._view_width);
   const auto view_height_px = static_cast<float>(GameConfiguration::getInstance()._view_height);

   sfcompat::setPosition(
      hint,
      {std::round((view_width_px - bounds.size.x * demo_hint_scale) * 0.5f),
       std::round((view_height_px - bounds.size.y * demo_hint_scale) * 0.5f)}
   );

   window.draw(hint, states);
}

void InfoLayer::drawDebugInfo(sf::RenderTarget& window)
{
   auto w = GameConfiguration::getInstance()._view_width;
   auto h = GameConfiguration::getInstance()._view_height;

#ifdef DECEPTUS_VRSFML
   const sf::View view = sf::View::fromRect(sf::FloatRect{{0.0f, 0.0f}, {static_cast<float>(w), static_cast<float>(h)}});
#else
   sf::View view(sf::FloatRect({0.0f, 0.0f}, {static_cast<float>(w), static_cast<float>(h)}));
   window.setView(view);
#endif

   std::stringstream stream_tl;
   std::stringstream stream_px;
   std::stringstream room_name;
   auto pos = PlayerRegistry::getFirst()->getPixelPositionFloat();

   stream_tl << "player tl: " << static_cast<int>(pos.x / PIXELS_PER_TILE) << ", " << static_cast<int>(pos.y / PIXELS_PER_TILE);
   stream_px << "player px: " << static_cast<int>(pos.x) << ", " << static_cast<int>(pos.y);
   room_name << "room: " << RoomUpdater::getCurrentRoomName();

   _font.draw(window, _font.getCoords(stream_tl.str()), 500, 5);
   _font.draw(window, _font.getCoords(stream_px.str()), 500, 20);
   _font.draw(window, _font.getCoords(room_name.str()), 498, 35);
}

void InfoLayer::drawConsole(sf::RenderTarget& window, sf::RenderStates states)
{
   const auto view_width_px = GameConfiguration::getInstance()._view_width;
   const auto view_height_px = GameConfiguration::getInstance()._view_height;
   const auto& console = Console::getInstance();
   const auto& command = console.getCommand();
   const auto& commands = console.getLog();
   const auto console_base_width_px = static_cast<int32_t>(window.getSize().x);
   const auto console_base_height_px = static_cast<int32_t>(window.getSize().y);
   const auto scale_factor = console_base_width_px / view_width_px;
   const auto line_spacing_px = static_cast<int32_t>(console_base_font_size_px) * scale_factor;
   const auto offset_x_px = 8 * scale_factor;
   const auto offset_y_px = console_base_height_px - 24 * scale_factor;

#ifdef DECEPTUS_VRSFML
   const sf::View view =
      sf::View::fromRect(sf::FloatRect{{0.0f, 0.0f}, {static_cast<float>(view_width_px), static_cast<float>(view_height_px)}});

   const auto& layer_health = _layers["console"]->_layer;
   layer_health->draw(window, sf::RenderStates{.view = view});

   const sf::View view_screen = sf::View::fromRect(
      sf::FloatRect{{0.0f, 0.0f}, {static_cast<float>(console_base_width_px), static_cast<float>(console_base_height_px)}}
   );

   sf::Text console_text(*_console_font, sf::Text::Data{});
   console_text.setCharacterSize(console_base_font_size_px * scale_factor);
#else
   sf::View view(sf::FloatRect({0.0f, 0.0f}, {static_cast<float>(view_width_px), static_cast<float>(view_height_px)}));
   window.setView(view);

   const auto& layer_health = _layers["console"]->_layer;
   layer_health->draw(window, states);

   sf::View view_screen(sf::FloatRect({0.0f, 0.0f}, {static_cast<float>(console_base_width_px), static_cast<float>(console_base_height_px)})
   );
   window.setView(view_screen);

   sf::Text console_text(*_console_font);
   console_text.setCharacterSize(console_base_font_size_px * scale_factor);
#endif

   // draw command history
   auto line_index = 0;
   for (auto it = commands.crbegin(); it != commands.crend(); ++it)
   {
#ifdef DECEPTUS_VRSFML
      console_text.setString(it->c_str());
#else
      console_text.setString(*it);
#endif
      console_text.setFillColor(sf::Color::White);
#ifdef DECEPTUS_VRSFML
      console_text.position = {static_cast<float>(offset_x_px), static_cast<float>(offset_y_px - ((line_index + 1) * line_spacing_px))};
      window.draw(console_text, sf::RenderStates{.view = view_screen});
#else
      console_text.setPosition({static_cast<float>(offset_x_px), static_cast<float>(offset_y_px - ((line_index + 1) * line_spacing_px))});
      window.draw(console_text);
#endif
      line_index++;
   }

#ifdef DECEPTUS_VRSFML
   console_text.setString(command.c_str());
#else
   console_text.setString(command);
#endif
   console_text.setFillColor(sf::Color::White);
   sfcompat::setPosition(console_text, {static_cast<float>(offset_x_px), static_cast<float>(console_base_height_px - 14 * scale_factor)});
   window.draw(console_text);

   // draw cursor
   const auto elapsed = GlobalClock::getInstance().getElapsedTime();
   if (static_cast<int32_t>(elapsed.asSeconds()) % 2 == 0)
   {
      const auto cursor_position = console_text.findCharacterPos(command.size());
      console_text.setString("_");
#ifdef DECEPTUS_VRSFML
      console_text.position = cursor_position;
      window.draw(console_text, sf::RenderStates{.view = view_screen});
#else
      console_text.setPosition(cursor_position);
      window.draw(console_text);
#endif
   }

   // draw console help
   const auto help_x_px = console_base_width_px / 2;
   const auto indent_px = console_base_width_px / 40;
   // two lines of margin so the last one stays inside the console frame rather than on its border
   const auto help_line_capacity = static_cast<size_t>(std::max(0, offset_y_px / line_spacing_px - 2));
   const auto help_lines = console.help().getVisibleLines(command, help_line_capacity);

   line_index = 0;
   for (const auto& help_line : help_lines)
   {
      auto text_x_px = help_x_px;
      auto color = sf::Color::White;

      switch (help_line._kind)
      {
         case Console::Help::HelpLine::Kind::Topic:
         {
            color = sf::Color::Green;
            break;
         }
         case Console::Help::HelpLine::Kind::Command:
         {
            text_x_px += indent_px;
            break;
         }
         case Console::Help::HelpLine::Kind::Example:
         {
            text_x_px += indent_px * 2;
            color = sf::Color::Red;
            break;
         }
         case Console::Help::HelpLine::Kind::Hint:
         {
            color = sf::Color{128, 128, 128};
            break;
         }
      }

#ifdef DECEPTUS_VRSFML
      console_text.setString(help_line._text.c_str());
#else
      console_text.setString(help_line._text);
#endif
      console_text.setFillColor(color);
      sfcompat::setPosition(console_text, {static_cast<float>(text_x_px), static_cast<float>((++line_index) * line_spacing_px)});
#ifdef DECEPTUS_VRSFML
      window.draw(console_text, sf::RenderStates{.view = view_screen});
#else
      window.draw(console_text);
#endif
   }
}

void InfoLayer::setLoading(bool loading)
{
   if (loading)
   {
      _hide_time_health = GlobalClock::getInstance().getElapsedTime();
      _loading_anim.show();  // loading started -> show icon
   }
   else
   {
      _show_time_health = GlobalClock::getInstance().getElapsedTime();
      _loading_anim.hide();  // no longer loading -> hide icon
   }

   _loading = loading;
}

void InfoLayer::updateEventReplayIcons()
{
   // a demo is replayed input as well, but it is put in front of the player as if it were a game
   const auto demo_active = DisplayMode::getInstance().isSet(Display::Demo);

   _event_replay_recording->_visible = DisplayMode::getInstance().isSet(Display::ReplayRecording) && !demo_active;
   _event_replay_playing->_visible = DisplayMode::getInstance().isSet(Display::ReplayPlaying) && !demo_active;
}

void InfoLayer::update(const sf::Time& delta_time)
{
   _loading_anim.update(delta_time);
   updateHealthLayerOffsets();
   updateInventoryItems();
   updateSlotButtonIcons();
   updateAnimations(delta_time);
   updateEventReplayIcons();

   if (_heart_animation._paused)
   {
      return;
   }

   _heart_animation.update(delta_time);
}

void InfoLayer::updateAnimations(const sf::Time& dt)
{
   if (!_next_animation_duration_heart.has_value())
   {
      _next_animation_duration_heart = getRandomDuration(_animation_heart_duration_range[0], _animation_heart_duration_range[1]);
   }

   if (!_next_animation_duration_stamina.has_value())
   {
      _next_animation_duration_stamina = getRandomDuration(_animation_stamina_duration_range[0], _animation_stamina_duration_range[1]);
   }

   if (!_next_animation_duration_skull_blink.has_value())
   {
      _next_animation_duration_skull_blink =
         getRandomDuration(_animation_skull_blink_duration_range[0], _animation_skull_blink_duration_range[1]);
   }

   if (_animation_duration_heart > _next_animation_duration_heart)
   {
      _animation_duration_heart = HighResDuration::zero();
      _animation_heart->seekToStart();
      _animation_heart->play();
   }
   else
   {
      _animation_heart->update(dt);
   }

   if (_animation_duration_stamina > _next_animation_duration_stamina)
   {
      _animation_duration_stamina = HighResDuration::zero();
      _animation_stamina->seekToStart();
      _animation_stamina->play();
   }
   else
   {
      _animation_stamina->update(dt);
   }

   if (_animation_duration_skull_blink > _next_animation_duration_skull_blink)
   {
      _animation_duration_skull_blink = HighResDuration::zero();
      _animation_skull_blink->seekToStart();
      _animation_skull_blink->play();
   }
   else
   {
      _animation_skull_blink->update(dt);
   }

   if (_animation_heart->_finished)
   {
      _next_animation_duration_heart.reset();
   }

   if (_animation_stamina->_finished)
   {
      _next_animation_duration_stamina.reset();
   }

   if (_animation_skull_blink->_finished)
   {
      _next_animation_duration_skull_blink.reset();
   }

   const auto elapsed_micros = dt.asMicroseconds();
   HighResDuration elapsed_duration = std::chrono::microseconds(elapsed_micros);

   _animation_duration_heart += elapsed_duration;
   _animation_duration_stamina += elapsed_duration;
   _animation_duration_skull_blink += elapsed_duration;
}

void InfoLayer::drawHeartAnimation(sf::RenderTarget& window, sf::RenderStates states)
{
   _heart_animation.draw(window, states);
}

void InfoLayer::drawInventoryItem(sf::RenderTarget& window, sf::RenderStates states)
{
   const auto& inventory = SaveState::getPlayerInfo()._inventory;

   for (auto i = 0u; i < inventory._slots.size(); i++)
   {
      const auto slot = inventory._slots[i];

      if (slot.empty())
      {
         continue;
      }

#ifdef DECEPTUS_VRSFML
      // vrsfml sprites carry no texture and the view travels in the render states
      auto item_states = states;
      item_states.texture = _inventory_texture.get();
      window.draw(*_inventory_sprites[i], item_states);

      auto slot_button_states = states;
      slot_button_states.texture = _slot_button_texture.get();
      window.draw(*_slot_button_sprites[i], slot_button_states);
#else
      window.draw(*_inventory_sprites[i]);
      window.draw(*_slot_button_sprites[i]);
#endif
   }
}
