#pragma once

#include <SFML/System/Time.hpp>
#include <SFML/System/Vector2.hpp>

#include <cstddef>
#include <vector>

/// \brief the rings running outwards on one water surface. it only knows where they are and how old they are.
class WaterRipples
{
public:
   static constexpr std::size_t max_count = 48;  //!< same as in reflection_water.frag
   static constexpr float duration_s = 0.7f;     //!< same as in reflection_water.frag

   struct Ripple
   {
      sf::Vector2f _pos_px;
      float _strength = 1.0f;
      float _age_s = 0.0f;
   };

   /// \brief starts a ring. when there are too many, the oldest and therefore faintest one makes room.
   /// \param pos_px center of the ring in pixels.
   /// \param strength how far it bends the reflection and how fast it grows, 1 is a rain drop.
   void add(const sf::Vector2f& pos_px, float strength);

   /// \brief ages the rings and removes the ones that have faded out.
   /// \param dt elapsed time.
   void update(const sf::Time& dt);

   /// \brief returns the visible rings, oldest first.
   [[nodiscard]] const std::vector<Ripple>& getRipples() const;

private:
   std::vector<Ripple> _ripples;
};
