#pragma once

#include <SFML/Graphics.hpp>

/// \brief stores a local hitbox rectangle and a translation offset.
struct Hitbox
{
   /// \brief creates a hitbox from a base rectangle and offset.
   /// \param rect rectangle in local pixel coordinates.
   /// \param offset translation applied when querying world-space bounds.
   Hitbox(const sf::FloatRect& rect, const sf::Vector2f& offset);

   /// \brief returns the rectangle translated by the stored offset.
   /// \return rectangle in pixel coordinates after adding _offset_px.
   sf::FloatRect getRectTranslated() const;

   /// \brief tells whether something striking a rectangle hits this hitbox.
   /// \param rect_px the striking rectangle in pixels.
   /// \return false for a disabled hitbox, else whether the two overlap.
   bool intersects(const sf::FloatRect& rect_px) const;

   sf::FloatRect _rect_px;
   sf::Vector2f _offset_px;
   bool _enabled = true;  //!< a disabled hitbox cannot be hit, e.g. a weak spot while it is covered
};
