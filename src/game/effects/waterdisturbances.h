#pragma once

#include <SFML/System/Vector2.hpp>

/// \brief passes on where something touched the ground hard enough to stir up water lying there.
///
/// whatever falls or walks reports the spot without knowing whether there is water, and water surfaces listen and
/// pick the reports that hit them. nothing is stored, so reports cost next to nothing where there is no water.
class WaterDisturbances
{
public:
   struct Disturbance
   {
      sf::Vector2f _pos_px;
      float _strength = 1.0f;  //!< 1 is a rain drop
   };

   /// \brief receives every report for as long as it exists.
   class Listener
   {
   public:
      Listener();
      virtual ~Listener();
      Listener(const Listener&) = delete;
      Listener& operator=(const Listener&) = delete;

      /// \brief called for each report, wherever it is.
      /// \param disturbance where something touched the ground, and how hard.
      virtual void onWaterDisturbance(const Disturbance& disturbance) = 0;
   };

   /// \brief reports that something touched the ground.
   /// \param disturbance where it did, in pixels, and how hard.
   static void report(const Disturbance& disturbance);
};
