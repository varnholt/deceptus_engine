#pragma once

#include <SFML/Graphics.hpp>

#include <memory>
#include <optional>
#include <vector>

class b2World;

/// \brief an upward facing segment of the level geometry, i.e. something a falling particle can land on.
struct LandingSurface
{
   sf::Vector2f _p1_px;  //!< first end point in pixels
   sf::Vector2f _p2_px;  //!< second end point in pixels
};

namespace LandingSurfaces
{

/// \brief collects the upward facing surfaces of the level geometry inside an area.
///
/// the level's collision chains count, and so do the tops of static boxes the player can stand on, such as
/// blocking rects. sensors, boxes that move and boxes the player passes through are left out.
/// \param world box2d world of the level.
/// \param area_px area to look for surfaces in, in pixels.
/// \return the upward facing segments, in pixels.
[[nodiscard]] std::vector<LandingSurface> collect(const std::shared_ptr<b2World>& world, const sf::FloatRect& area_px);

/// \brief finds where a falling path first touches one of the given surfaces.
/// \param surfaces surfaces to test against.
/// \param from_px point the path starts at, in pixels.
/// \param to_px point the path ends at, in pixels.
/// \return the y of the highest surface the path crosses, or std::nullopt when nothing is in the way.
[[nodiscard]] std::optional<float>
findLandingY(const std::vector<LandingSurface>& surfaces, const sf::Vector2f& from_px, const sf::Vector2f& to_px);

}  // namespace LandingSurfaces
