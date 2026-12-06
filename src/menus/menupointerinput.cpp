#include "menupointerinput.h"

#include "game/config/gameconfiguration.h"
#include "game/ui/messagebox.h"
#include "menu.h"

namespace
{
// the build settings MENU_MOUSE_SUPPORT and MENU_TOUCH_SUPPORT turn this off where there is no mouse or
// touchscreen; the game still calls in, and the menus then behave as they did before either existed
#ifdef MENU_MOUSE_SUPPORT
constexpr auto is_mouse_supported = true;
#else
constexpr auto is_mouse_supported = false;
#endif

#ifdef MENU_TOUCH_SUPPORT
constexpr auto is_touch_supported = true;
#else
constexpr auto is_touch_supported = false;
#endif

// only the first finger on the screen clicks; a second one resting on the screen would otherwise
// click wherever it lies
constexpr auto clicking_finger = 0u;

/// \brief turns a position in the window into a position in menu pixels, which question boxes share.
/// \param window_position position in window pixels.
/// \return the position in menu pixels.
sf::Vector2f windowToMenuPosition(const sf::Vector2i& window_position)
{
   // undo the final placement of the image in the window, then the whole number scale it was drawn at
   const auto& config = GameConfiguration::getInstance();
   const auto placement = config.computeWindowImagePlacement();
   const auto view_scale = static_cast<float>(placement.texture_width) / static_cast<float>(config._view_width);

   return {
      (static_cast<float>(window_position.x) - placement.offset_x) / placement.scale_x / view_scale,
      (static_cast<float>(window_position.y) - placement.offset_y) / placement.scale_y / view_scale
   };
}
}  // namespace

bool MenuPointerInput::isPointerInUse() const
{
   // a question box the menus open still counts as the menu; dialogues in play stay with keys and gamepad
   return Menu::getInstance()->isVisible();
}

bool MenuPointerInput::processEvent(const sf::Event& event)
{
   return (is_mouse_supported && forwardMouseEvent(event)) || (is_touch_supported && forwardTouchEvent(event));
}

bool MenuPointerInput::forwardMouseEvent(const sf::Event& event)
{
   auto& menu = *Menu::getInstance();

   if (event.is<sf::Event::KeyPressed>())
   {
      // keys take over from the mouse, in a question box as in the menus; the key itself goes on
      menu.hidePointer();
      return false;
   }

   if (!isPointerInUse())
   {
      return false;
   }

   // with a question on top, the pointer moves but the menu behind it takes no clicks; the box does
   const auto menu_takes_clicks = !MessageBox::isActive();

   if (const auto* moved_event = event.getIf<sf::Event::MouseMoved>())
   {
      menu.mouseMoved(windowToMenuPosition(moved_event->position));
      return true;
   }

   if (const auto* pressed_event = event.getIf<sf::Event::MouseButtonPressed>())
   {
      const auto position = windowToMenuPosition(pressed_event->position);
      if (menu_takes_clicks)
      {
         menu.mouseButtonPressed(pressed_event->button, position);
      }
      else
      {
         MessageBox::mouseButtonPressed(pressed_event->button, position);
      }
      return true;
   }

   if (const auto* released_event = event.getIf<sf::Event::MouseButtonReleased>())
   {
      menu.mouseButtonReleased(released_event->button);
      return true;
   }

   if (const auto* scrolled_event = event.getIf<sf::Event::MouseWheelScrolled>())
   {
      if (menu_takes_clicks)
      {
         menu.mouseWheelScrolled(scrolled_event->delta, windowToMenuPosition(scrolled_event->position));
      }
      return true;
   }

   return false;
}

bool MenuPointerInput::forwardTouchEvent(const sf::Event& event)
{
   if (!isPointerInUse())
   {
      return false;
   }

   // the menu behind a question takes no taps, as it takes no clicks
   auto& menu = *Menu::getInstance();
   const auto menu_takes_taps = !MessageBox::isActive();

   if (const auto* began_event = event.getIf<sf::Event::TouchBegan>())
   {
      if (began_event->finger == clicking_finger)
      {
         const auto position = windowToMenuPosition(began_event->position);
         if (menu_takes_taps)
         {
            menu.mouseButtonPressed(sf::Mouse::Button::Left, position);
         }
         else
         {
            MessageBox::mouseButtonPressed(sf::Mouse::Button::Left, position);
         }
      }
   }
   else if (const auto* moved_event = event.getIf<sf::Event::TouchMoved>())
   {
      // a finger held on a slider drags it, as a held mouse button does
      if (moved_event->finger == clicking_finger)
      {
         menu.mouseMoved(windowToMenuPosition(moved_event->position));
      }
   }
   else if (const auto* ended_event = event.getIf<sf::Event::TouchEnded>())
   {
      if (ended_event->finger == clicking_finger)
      {
         menu.mouseButtonReleased(sf::Mouse::Button::Left);
      }
   }
   else
   {
      return false;
   }

   // the finger is the pointer; the sword the menus draw for the mouse would only hide under it
   menu.hidePointer();
   return true;
}

void MenuPointerInput::update(sf::RenderWindow& window)
{
   if constexpr (is_mouse_supported)
   {
      hideStalePointer();
      highlightQuestionButton();
      updateCursorVisibility(window);
   }
}

void MenuPointerInput::hideStalePointer()
{
   if (!isPointerInUse())
   {
      Menu::getInstance()->hidePointer();
   }
}

void MenuPointerInput::highlightQuestionButton()
{
   // only the menus' question boxes light up their buttons; dialogues in play look as they always did,
   // since outside the menus the pointer is hidden and has no position to hand on
   MessageBox::highlightButtonUnderPointer(Menu::getInstance()->getPointerPosition());
}

void MenuPointerInput::updateCursorVisibility(sf::RenderWindow& window)
{
   // the menus draw their own pointer; in play the cursor only shows in a window
   const auto visible = !isPointerInUse() && !GameConfiguration::getInstance()._fullscreen;
   if (_cursor_visible == visible)
   {
      return;
   }

   window.setMouseCursorVisible(visible);
   _cursor_visible = visible;
}

void MenuPointerInput::draw(sf::RenderTarget& target)
{
   if (is_mouse_supported && isPointerInUse())
   {
      Menu::getInstance()->drawPointer(target);
   }
}

void MenuPointerInput::resetCursorVisibility()
{
   _cursor_visible.reset();
}
