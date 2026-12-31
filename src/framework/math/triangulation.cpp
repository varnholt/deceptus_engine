#include "triangulation.h"

#include <algorithm>
#include <cstddef>
#include <ranges>

namespace
{
/// \brief twice the signed area of a triangle, positive when its points run in the direction the clipping expects
float signedArea(const sf::Vector2f& a, const sf::Vector2f& b, const sf::Vector2f& c)
{
   return ((b.x - a.x) * (c.y - a.y)) - ((b.y - a.y) * (c.x - a.x));
}

struct Corner
{
   sf::Vector2f _previous;
   sf::Vector2f _current;
   sf::Vector2f _next;
};

Corner cornerAt(const std::vector<sf::Vector2f>& outline, std::size_t index)
{
   const auto count = outline.size();
   return {outline[(index + count - 1) % count], outline[index], outline[(index + 1) % count]};
}

bool contains(const Corner& corner, const sf::Vector2f& point)
{
   return (signedArea(corner._previous, corner._current, point) >= 0.0f) && (signedArea(corner._current, corner._next, point) >= 0.0f) &&
          (signedArea(corner._next, corner._previous, point) >= 0.0f);
}

/// \brief an ear is a corner that points outwards and has no other point of the outline inside its triangle
bool isEar(const std::vector<sf::Vector2f>& outline, std::size_t index)
{
   const auto corner = cornerAt(outline, index);
   if (signedArea(corner._previous, corner._current, corner._next) <= 0.0f)
   {
      return false;
   }

   return std::ranges::none_of(
      outline,
      [&corner](const auto& point)
      {
         const auto is_own_point = (point == corner._previous) || (point == corner._current) || (point == corner._next);
         return !is_own_point && contains(corner, point);
      }
   );
}

void unifyWinding(std::vector<sf::Vector2f>& outline)
{
   auto area = 0.0f;
   for (auto index = std::size_t{0}; index < outline.size(); index++)
   {
      area += signedArea({}, outline[index], outline[(index + 1) % outline.size()]);
   }

   if (area < 0.0f)
   {
      std::ranges::reverse(outline);
   }
}
}  // namespace

std::vector<sf::Vector2f> Triangulation::triangulate(std::vector<sf::Vector2f> outline)
{
   unifyWinding(outline);

   std::vector<sf::Vector2f> triangles;
   while (outline.size() >= 3)
   {
      const auto indices = std::views::iota(std::size_t{0}, outline.size());
      const auto ear = std::ranges::find_if(indices, [&outline](auto index) { return isEar(outline, index); });

      // points on one line leave no ear behind; clipping any of them still brings the loop to its end
      const auto index = (ear != indices.end()) ? *ear : std::size_t{0};
      const auto corner = cornerAt(outline, index);
      triangles.insert(triangles.end(), {corner._previous, corner._current, corner._next});
      outline.erase(outline.begin() + static_cast<std::ptrdiff_t>(index));
   }
   return triangles;
}
