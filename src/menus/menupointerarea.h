#pragma once

#include <cstdint>
#include <functional>

#include <SFML/Graphics.hpp>

/// \brief a part of a menu screen the mouse can point at, and what it does there.
struct MenuPointerArea
{
   sf::FloatRect _rect;                   //!< where the area is, in menu pixels
   std::function<void()> _highlight;      //!< the pointer is over it; may be empty
   std::function<void()> _choose;         //!< the left button was clicked on it; may be empty
   std::function<void(float)> _drag;      //!< the left button holds it, with the pointer's x in menu pixels; may be empty
   std::function<void(int32_t)> _scroll;  //!< the wheel turned over it by this many steps, positive is up; may be empty
};
