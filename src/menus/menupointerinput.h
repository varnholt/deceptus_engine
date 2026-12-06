#pragma once

#include <optional>

#include <SFML/Graphics.hpp>

/// \brief lets the mouse, and taps on a touchscreen, drive the menus and their question boxes.
///
/// the game hands it every window event, calls it once a frame and lets it draw last. it turns window
/// positions into menu pixels, sends mouse events to the open question box or else to the menu, and
/// keeps the menu's own pointer and the system cursor in step with what is on screen. a tap counts as a
/// left click. built without MENU_MOUSE_SUPPORT and MENU_TOUCH_SUPPORT it does nothing, and the game
/// needs no switch of its own.
class MenuPointerInput
{
public:
   /// \brief hands a mouse event or a touch to the menu's open question box, else to the menu while one shows.
   /// \param event window event.
   /// \return true when the event was taken and nothing else should act on it.
   bool processEvent(const sf::Event& event);

   /// \brief brings the pointer, the question box buttons and the system cursor up to date; call once a frame.
   /// \param window window whose system cursor is shown or hidden.
   void update(sf::RenderWindow& window);

   /// \brief draws the pointer over the menus and their question boxes while it is in use.
   /// \param target render target the menus are drawn into.
   void draw(sf::RenderTarget& target);

   /// \brief forgets what the system cursor was set to; call after a new window was created.
   void resetCursorVisibility();

private:
   /// \brief does the work of processEvent where the mouse is supported.
   /// \param event window event.
   /// \return true when the event was taken and nothing else should act on it.
   bool forwardMouseEvent(const sf::Event& event);

   /// \brief does the work of processEvent for touches where the touchscreen is supported.
   /// \param event window event.
   /// \return true when the event was a touch and nothing else should act on it.
   bool forwardTouchEvent(const sf::Event& event);

   /// \brief tells whether the menu's pointer stands in for the mouse: while a menu shows, with or without its question box.
   /// \return true when the pointer is drawn and the system cursor hidden.
   bool isPointerInUse() const;

   /// \brief hides a pointer left over from the last menu, so it does not show up again with a box in play.
   void hideStalePointer();

   /// \brief lights up the yes or no button of a menu's question box under the pointer.
   void highlightQuestionButton();

   /// \brief hides the system cursor while the pointer is in use and in fullscreen.
   /// \param window window whose system cursor is shown or hidden.
   void updateCursorVisibility(sf::RenderWindow& window);

   std::optional<bool> _cursor_visible;  //!< what the window was last told; empty for a new window
};
