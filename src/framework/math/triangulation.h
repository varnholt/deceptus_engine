#pragma once

#include <SFML/System/Vector2.hpp>

#include <vector>

namespace Triangulation
{

/// \brief cuts an outline into triangles by clipping one ear after another.
/// \param outline corner points in either winding, without holes or edges that cross each other.
/// \return three points per triangle, empty when the outline has fewer than three points.
[[nodiscard]] std::vector<sf::Vector2f> triangulate(std::vector<sf::Vector2f> outline);

}  // namespace Triangulation
