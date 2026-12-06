#include "menu.h"

#include "framework/joystick/gamecontroller.h"
#include "game/config/gameconfiguration.h"
#include "game/controller/gamecontrollerintegration.h"
#include "game/state/displaymode.h"
#include "game/ui/messagebox.h"

#include "menuaudio.h"
#include "menuscreenachievements.h"
#include "menuscreenaudio.h"
#include "menuscreencontrols.h"
#include "menuscreencredits.h"
#include "menuscreenfileselect.h"
#include "menuscreengame.h"
#include "menuscreenmain.h"
#include "menuscreennameselect.h"
#include "menuscreenoptions.h"
#include "menuscreenpause.h"
#include "menuscreenvideo.h"

#include <iostream>

namespace
{

constexpr auto transitions_path = "data/config/menu_transitions.json";

/// \brief the name a screen has in the transitions file.
std::string screenName(Menu::MenuType type)
{
   switch (type)
   {
      case Menu::MenuType::None:
         return "none";
      case Menu::MenuType::FileSelect:
         return "file_select";
      case Menu::MenuType::NameSelect:
         return "name_select";
      case Menu::MenuType::Main:
         return "main";
      case Menu::MenuType::Options:
         return "options";
      case Menu::MenuType::Controls:
         return "controls";
      case Menu::MenuType::Video:
         return "video";
      case Menu::MenuType::Audio:
         return "audio";
      case Menu::MenuType::Game:
         return "game";
      case Menu::MenuType::Achievements:
         return "achievements";
      case Menu::MenuType::Credits:
         return "credits";
      case Menu::MenuType::Pause:
         return "pause";
   }

   return "none";
}

/// \brief a function that draws a screen, or nothing for no menu.
ScreenSwapTransition::DrawScreen drawFunction(const std::shared_ptr<MenuScreen>& screen)
{
   if (!screen)
   {
      return nullptr;
   }

   return [screen](sf::RenderTarget& target, sf::RenderStates states) { screen->draw(target, states); };
}

/// \brief sets up a view in menu pixels, whatever the size of the image the menu is drawn into.
void applyMenuView([[maybe_unused]] sf::RenderTarget& target, [[maybe_unused]] sf::RenderStates& states)
{
   const auto& game_config = GameConfiguration::getInstance();
   const sf::FloatRect menu_rect{
      {0.0f, 0.0f}, {static_cast<float>(game_config._view_width), static_cast<float>(game_config._view_height)}
   };

#ifdef DECEPTUS_VRSFML
   // pass the ortho view through render states for the VRSFML per-draw-call view API
   states.view = sf::View::fromRect(menu_rect);
#else
   target.setView(sf::View(menu_rect));
#endif
}

}  // namespace

std::shared_ptr<Menu> Menu::__instance;

Menu::Menu()
    : _menu_main(std::make_shared<MenuScreenMain>()),
      _menu_file_select(std::make_shared<MenuScreenFileSelect>()),
      _menu_name_select(std::make_shared<MenuScreenNameSelect>()),
      _menu_options(std::make_shared<MenuScreenOptions>()),
      _menu_audio(std::make_shared<MenuScreenAudio>()),
      _menu_video(std::make_shared<MenuScreenVideo>()),
      _menu_controls(std::make_shared<MenuScreenControls>()),
      _menu_game(std::make_shared<MenuScreenGame>()),
      _menu_achievements(std::make_shared<MenuScreenAchievements>()),
      _menu_credits(std::make_shared<MenuScreenCredits>()),
      _menu_pause(std::make_shared<MenuScreenPause>())
{
   _menus.push_back(_menu_main);
   _menus.push_back(_menu_file_select);
   _menus.push_back(_menu_name_select);
   _menus.push_back(_menu_options);
   _menus.push_back(_menu_audio);
   _menus.push_back(_menu_video);
   _menus.push_back(_menu_controls);
   _menus.push_back(_menu_game);
   _menus.push_back(_menu_achievements);
   _menus.push_back(_menu_credits);
   _menus.push_back(_menu_pause);

   for (auto& screen : _menus)
   {
      screen->load();
   }

   MenuAudio::initialize();

   _transitions.load(transitions_path);
}

std::shared_ptr<Menu>& Menu::getInstance()
{
   if (!__instance)
   {
      __instance = std::make_shared<Menu>();
      __instance->initialize();
   }

   return __instance;
}

void Menu::draw(sf::RenderTarget& window, sf::RenderStates states)
{
   const auto& game_config = GameConfiguration::getInstance();

   const auto w = game_config._view_width;
   const auto h = game_config._view_height;

   applyMenuView(window, states);

   if (_screen_swap.isRunning())
   {
      _screen_swap.draw(window, states, {static_cast<uint32_t>(w), static_cast<uint32_t>(h)});
      return;
   }

   if (_current_menu)
   {
      _current_menu->draw(window, states);
   }
}

void Menu::update(const sf::Time& dt)
{
   _transitions.reloadIfChanged();
   _screen_swap.update(dt);

   if (!_current_menu)
   {
      return;
   }

   _current_menu->update(dt);
}

void Menu::startTransition(MenuType from_type, const std::shared_ptr<MenuScreen>& from_screen, MenuType to_type)
{
   const auto style = _transitions.find(screenName(from_type), screenName(to_type));
   _screen_swap.start(style, drawFunction(from_screen), drawFunction(_current_menu));
}

void Menu::show(Menu::MenuType menu)
{
   const auto from_type = _current_type;
   const auto from_screen = _current_menu;

   switch (menu)
   {
      case MenuType::None:
         _current_menu = nullptr;
         break;
      case MenuType::Main:
         _current_menu = _menu_main;
         break;
      case MenuType::Options:
         _current_menu = _menu_options;
         break;
      case MenuType::FileSelect:
         _current_menu = _menu_file_select;
         break;
      case MenuType::NameSelect:
         _current_menu = _menu_name_select;
         break;
      case MenuType::Controls:
         _current_menu = _menu_controls;
         break;
      case MenuType::Video:
         _current_menu = _menu_video;
         break;
      case MenuType::Audio:
         _current_menu = _menu_audio;
         break;
      case MenuType::Game:
         _current_menu = _menu_game;
         break;
      case MenuType::Achievements:
         _current_menu = _menu_achievements;
         break;
      case MenuType::Credits:
         _current_menu = _menu_credits;
         break;
      case MenuType::Pause:
         _current_menu = _menu_pause;
         break;
   }

   _previous_type = _current_type;
   _current_type = menu;

   if (_current_menu)
   {
      _current_menu->showEvent();
      DisplayMode::getInstance().enqueueSet(Display::MainMenu);
   }

   startTransition(from_type, from_screen, menu);

   _history.push_back(menu);
   while (_history.size() > 10)
   {
      _history.pop_front();
   }
}

void Menu::hide()
{
   const auto from_type = _current_type;
   const auto from_screen = _current_menu;

   if (_current_menu)
   {
      _current_menu->hideEvent();
   }

   DisplayMode::getInstance().enqueueUnset(Display::MainMenu);

   // the menu is gone at once for input and for isVisible(); only its picture leaves through the
   // transition to none, which also replaces a transition still running between two screens
   _current_menu = nullptr;
   _current_type = MenuType::None;
   startTransition(from_type, from_screen, MenuType::None);
}

bool Menu::isTakingInput() const
{
   // input half way through a transition would act on a screen the player can hardly see yet, and
   // while a question box is open only the box answers
   return (_current_menu != nullptr) && !_screen_swap.isRunning() && !MessageBox::isActive();
}

void Menu::keyboardKeyPressed(sf::Keyboard::Key key)
{
   // keys and the gamepad take over from the mouse
   _pointer.hide();

   if (!isTakingInput())
   {
      return;
   }

   _current_menu->keyboardKeyPressed(key);
}

void Menu::mouseMoved(const sf::Vector2f& position)
{
   _pointer.moveTo(position);

   if (!isTakingInput())
   {
      return;
   }

   _current_menu->mouseMoved(position);
}

void Menu::mouseButtonPressed(sf::Mouse::Button button, const sf::Vector2f& position)
{
   _pointer.moveTo(position);

   if (!isTakingInput())
   {
      return;
   }

   _current_menu->mouseButtonPressed(button, position);
}

void Menu::mouseButtonReleased(sf::Mouse::Button button)
{
   if (_current_menu == nullptr)
   {
      return;
   }

   _current_menu->mouseButtonReleased(button);
}

void Menu::mouseWheelScrolled(float delta, const sf::Vector2f& position)
{
   if (!isTakingInput())
   {
      return;
   }

   _current_menu->mouseWheelScrolled(delta, position);
}

#ifdef MENU_MOUSE_SUPPORT
void Menu::drawPointer(sf::RenderTarget& window)
{
   sf::RenderStates states;
   applyMenuView(window, states);
   _pointer.draw(window, states);
}

std::optional<sf::Vector2f> Menu::getPointerPosition() const
{
   if (!_pointer.isVisible())
   {
      return std::nullopt;
   }

   return _pointer.getPosition();
}

void Menu::hidePointer()
{
   _pointer.hide();
}
#endif

void Menu::keyboardKeyReleased(sf::Keyboard::Key key)
{
   if (_current_menu == nullptr)
   {
      return;
   }

   _current_menu->keyboardKeyReleased(key);
}

void Menu::controllerButtonX()
{
   _pointer.hide();

   if (!isTakingInput())
   {
      return;
   }

   _current_menu->controllerButtonX();
}

void Menu::controllerButtonY()
{
   _pointer.hide();

   if (!isTakingInput())
   {
      return;
   }

   _current_menu->controllerButtonY();
}

bool Menu::isVisible() const
{
   return (_current_type != MenuType::None);
}

Menu::MenuType Menu::getCurrentType() const
{
   return _current_type;
}

Menu::MenuType Menu::getPreviousType() const
{
   return _previous_type;
}

const std::deque<Menu::MenuType>& Menu::getHistory() const
{
   return _history;
}

const std::shared_ptr<MenuScreen>& Menu::getMenuScreen(Menu::MenuType type) const
{
   switch (type)
   {
      case MenuType::Main:
         return _menu_main;
      case MenuType::Options:
         return _menu_options;
      case MenuType::FileSelect:
         return _menu_file_select;
      case MenuType::NameSelect:
         return _menu_name_select;
      case MenuType::Controls:
         return _menu_controls;
      case MenuType::Video:
         return _menu_video;
      case MenuType::Audio:
         return _menu_audio;
      case MenuType::Game:
         return _menu_game;
      case MenuType::Achievements:
         return _menu_achievements;
      case MenuType::Credits:
         return _menu_credits;
      case MenuType::Pause:
         return _menu_pause;
      case MenuType::None:
         break;
   }

   return _menu_invalid;
}

void Menu::initialize()
{
#ifdef MENU_MOUSE_SUPPORT
   _pointer.initialize();
#endif

   auto& gci = GameControllerIntegration::getInstance();

   gci.addDeviceAddedCallback(
      [&](int32_t)
      {
         GameController::ThresholdCallback up;
         up._axis = SDL_GAMEPAD_AXIS_LEFTY;
         up._boundary = GameController::ThresholdCallback::Boundary::Lower;
         up._threshold = -0.3f;
         up._callback = [this]() { keyboardKeyPressed(sf::Keyboard::Key::Up); };
         gci.getController()->addAxisThresholdExceedCallback(up);

         GameController::ThresholdCallback down;
         down._axis = SDL_GAMEPAD_AXIS_LEFTY;
         down._callback = [this]() { keyboardKeyPressed(sf::Keyboard::Key::Down); };
         down._boundary = GameController::ThresholdCallback::Boundary::Upper;
         down._threshold = 0.3f;
         gci.getController()->addAxisThresholdExceedCallback(down);

         GameController::ThresholdCallback left;
         left._axis = SDL_GAMEPAD_AXIS_LEFTX;
         left._callback = [this]() { keyboardKeyPressed(sf::Keyboard::Key::Left); };
         left._boundary = GameController::ThresholdCallback::Boundary::Lower;
         left._threshold = -0.3f;
         gci.getController()->addAxisThresholdExceedCallback(left);

         GameController::ThresholdCallback right;
         right._axis = SDL_GAMEPAD_AXIS_LEFTX;
         right._boundary = GameController::ThresholdCallback::Boundary::Upper;
         right._threshold = 0.3f;
         right._callback = [this]() { keyboardKeyPressed(sf::Keyboard::Key::Right); };
         gci.getController()->addAxisThresholdExceedCallback(right);

         gci.getController()->addButtonPressedCallback(SDL_GAMEPAD_BUTTON_DPAD_UP, [this]() { keyboardKeyPressed(sf::Keyboard::Key::Up); });
         gci.getController()->addButtonPressedCallback(
            SDL_GAMEPAD_BUTTON_DPAD_DOWN, [this]() { keyboardKeyPressed(sf::Keyboard::Key::Down); }
         );
         gci.getController()->addButtonPressedCallback(
            SDL_GAMEPAD_BUTTON_DPAD_LEFT, [this]() { keyboardKeyPressed(sf::Keyboard::Key::Left); }
         );
         gci.getController()->addButtonPressedCallback(
            SDL_GAMEPAD_BUTTON_DPAD_RIGHT, [this]() { keyboardKeyPressed(sf::Keyboard::Key::Right); }
         );
         gci.getController()->addButtonPressedCallback(
            SDL_GAMEPAD_BUTTON_SOUTH, [this]() { keyboardKeyPressed(sf::Keyboard::Key::Enter); }
         );
         gci.getController()->addButtonPressedCallback(
            SDL_GAMEPAD_BUTTON_EAST, [this]() { keyboardKeyPressed(sf::Keyboard::Key::Escape); }
         );
         gci.getController()->addButtonPressedCallback(SDL_GAMEPAD_BUTTON_WEST, [this]() { controllerButtonX(); });
         gci.getController()->addButtonPressedCallback(SDL_GAMEPAD_BUTTON_NORTH, [this]() { controllerButtonY(); });
      }
   );
}
