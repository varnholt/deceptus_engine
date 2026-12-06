#include "menupointerinput.h"

#include "game/config/gameconfiguration.h"
#include "game/ui/messagebox.h"
#include "menu.h"

namespace
{
// the build setting MENU_MOUSE_SUPPORT turns all of this off where there is no mouse; the game still
// calls in, and the menus then behave as they did before mouse support existed
#ifdef MENU_MOUSE_SUPPORT
constexpr auto is_mouse_supported = true;
#else
constexpr auto is_mouse_supported = false;
#endif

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
   return Menu::getInstance()->isVisible() || MessageBox::isActive();
}

bool MenuPointerInput::processEvent(const sf::Event& event)
{
   return is_mouse_supported && forwardMouseEvent(event);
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
   // only the menus' question boxes light up their buttons; dialogues in play look as they always did
   const auto& menu = Menu::getInstance();
   MessageBox::highlightButtonUnderPointer(menu->isVisible() ? menu->getPointerPosition() : std::nullopt);
}

void MenuPointerInput::updateCursorVisibility(sf::RenderWindow& window)
{
   // menus and question boxes draw their own pointer; in play the cursor only shows in a window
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
