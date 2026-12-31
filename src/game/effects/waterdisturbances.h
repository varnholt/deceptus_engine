#pragma once

#include <SFML/System/Vector2.hpp>

#include <vector>

/// \brief collects where something touched the ground hard enough to stir up water lying there.
///
/// whatever falls or walks reports the spot without knowing whether there is water, and water surfaces pick up
/// the reports that hit them. a report is visible for exactly one simulation step, the one after it was made, so
/// it does not matter in which order the reporting and the reading side are updated.
class WaterDisturbances
{
public:
   struct Disturbance
   {
      sf::Vector2f _pos_px;
      float _strength = 1.0f;  //!< 1 is a rain drop
   };

   /// \brief reports that something touched the ground.
   /// \param disturbance where it did, in pixels, and how hard.
   void report(const Disturbance& disturbance);

   /// \brief makes the reports of the last simulation step visible and drops the ones before; called once per step.
   void advance();

   /// \brief returns the reports of the last simulation step.
   [[nodiscard]] const std::vector<Disturbance>& getCurrent() const;

private:
   std::vector<Disturbance> _reported;
   std::vector<Disturbance> _current;
};
