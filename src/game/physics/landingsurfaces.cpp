#include "landingsurfaces.h"

#include "framework/math/sfmlmath.h"
#include "game/constants.h"
#include "game/physics/worldquery.h"

#include "box2d/box2d.h"

#include <algorithm>

namespace
{

sf::Vector2f vecB2S(const b2Vec2& vector)
{
   return {vector.x * PPM, vector.y * PPM};
}

b2Vec2 vecS2B(const sf::Vector2f& vector)
{
   return {vector.x * MPP, vector.y * MPP};
}

std::vector<b2Body*> retrieveBodiesInArea(const std::shared_ptr<b2World>& world, const sf::FloatRect& area_px)
{
   b2AABB aabb;

   const auto l = area_px.position.x;
   const auto r = area_px.position.x + area_px.size.x;
   const auto t = area_px.position.y;
   const auto b = area_px.position.y + area_px.size.y;

   aabb.upperBound = vecS2B({std::max(l, r), std::max(b, t)});
   aabb.lowerBound = vecS2B({std::min(l, r), std::min(b, t)});

   return WorldQuery::queryBodies(world, aabb);
}

void addChainSurfaces(const b2Body* body, const b2ChainShape* chain, std::vector<LandingSurface>& surfaces)
{
   const auto offset = body->GetPosition();

   for (auto vertex_index = 0; vertex_index < chain->m_count - 1; vertex_index++)
   {
      auto v1_m = offset + chain->m_vertices[vertex_index];
      auto v2_m = offset + chain->m_vertices[vertex_index + 1];

      // the level's collision chains are wound clockwise, so a segment running to the right faces up
      const auto faces_up = (v2_m - v1_m).x >= 0.0f;

      // filter out lines where the normal is facing down
      if (faces_up)
      {
         // re-enable to debug colliding surfaces
         // b2Color red(1,0,0);
         // DebugDraw::drawLine(target, v1_m, v2_m, red);
         surfaces.push_back(LandingSurface{vecB2S(v1_m), vecB2S(v2_m)});
      }
   }
}

void addPolygonSurfaces(const b2Fixture* fixture, const b2PolygonShape* polygon, std::vector<LandingSurface>& surfaces)
{
   const auto* body = fixture->GetBody();

   // the top of a static box, e.g. a blocking rect; boxes that move are left out so it does not rain on crates
   if (body->GetType() != b2_staticBody)
   {
      return;
   }

   // a box the player walks through, e.g. a box collider that only stops moveable objects, is not ground either
   if ((fixture->GetFilterData().maskBits & CategoryFriendly) == 0)
   {
      return;
   }

   const auto& transform = body->GetTransform();

   for (auto vertex_index = 0; vertex_index < polygon->m_count; vertex_index++)
   {
      // y points down, so an edge whose normal points to negative y faces the sky
      if (b2Mul(transform.q, polygon->m_normals[vertex_index]).y >= 0.0f)
      {
         continue;
      }

      const auto v1_m = b2Mul(transform, polygon->m_vertices[vertex_index]);
      const auto v2_m = b2Mul(transform, polygon->m_vertices[(vertex_index + 1) % polygon->m_count]);
      surfaces.push_back(LandingSurface{vecB2S(v1_m), vecB2S(v2_m)});
   }
}

}  // namespace

std::vector<LandingSurface> LandingSurfaces::collect(const std::shared_ptr<b2World>& world, const sf::FloatRect& area_px)
{
   std::vector<LandingSurface> surfaces;

   for (auto* body : retrieveBodiesInArea(world, area_px))
   {
      for (auto* fixture = body->GetFixtureList(); fixture != nullptr; fixture = fixture->GetNext())
      {
         // sensors only detect overlaps, there is nothing to land on
         if (fixture->IsSensor())
         {
            continue;
         }

         auto* shape = fixture->GetShape();

         switch (shape->GetType())
         {
            case b2Shape::e_chain:
            {
               addChainSurfaces(body, dynamic_cast<b2ChainShape*>(shape), surfaces);
               break;
            }

            case b2Shape::e_polygon:
            {
               addPolygonSurfaces(fixture, dynamic_cast<b2PolygonShape*>(shape), surfaces);
               break;
            }

            default:
            {
               break;
            }
         }
      }
   }

   return surfaces;
}

std::optional<float>
LandingSurfaces::findLandingY(const std::vector<LandingSurface>& surfaces, const sf::Vector2f& from_px, const sf::Vector2f& to_px)
{
   std::optional<float> landing_y_px;

   for (const auto& surface : surfaces)
   {
      const auto intersection = SfmlMath::intersect(from_px, to_px, surface._p1_px, surface._p2_px);

      if (intersection.has_value() && (!landing_y_px.has_value() || (intersection->y < landing_y_px.value())))
      {
         landing_y_px = intersection->y;
      }
   }

   return landing_y_px;
}
