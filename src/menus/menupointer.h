#pragma once

#include <memory>

#include <SFML/Graphics.hpp>

/// \brief the pointer drawn over the menus while the player uses the mouse.
///
/// the pointer is pixel art drawn into the menu image, so it moves in whole menu pixels like the rest
/// of the menu. it shows once the mouse moves and hides again when a key or a gamepad button is used.
class MenuPointer
{
public:
   /// \brief loads the pointer image.
   void initialize();

   /// \brief moves the pointer and shows it.
   /// \param position position in menu pixels; the pointer's tip lands there.
   void moveTo(const sf::Vector2f& position);

   /// \brief hides the pointer until the mouse moves again.
   void hide();

   /// \brief reports whether the pointer is shown.
   /// \return true while the player uses the mouse.
   bool isVisible() const;

   /// \brief tells where the pointer's tip is.
   /// \return position in menu pixels.
   const sf::Vector2f& getPosition() const;

   /// \brief draws the pointer at its position when it is shown.
   /// \param target target to draw onto, set up with the menu's view.
   /// \param states render states, including the menu's view on vrsfml.
   void draw(sf::RenderTarget& target, const sf::RenderStates& states) const;

private:
   std::shared_ptr<sf::Texture> _texture;
   sf::Vector2f _position;
   bool _visible = false;
};
