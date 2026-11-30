#pragma once

#include "game/weapons/projectile.h"

/// \brief how a homing projectile flies: freely for a while, then hunting the player like a rocket for a while, then
///        straight on until it burns out.
struct ProjectileHoming
{
   float _free_flight_s = 0.0f;    //!< it is thrown and falls with its gravity this long after it was fired
   float _speed_m_s = 0.0f;        //!< then it flies at this speed, without gravity, towards the player
   float _turn_rate_rad_s = 0.0f;  //!< turning towards the player at most this fast
   float _hunt_s = 0.0f;           //!< it turns this long after its free flight, then flies straight on
   float _lifetime_s = 0.0f;       //!< it is gone this long after it was fired
};

/// \brief a projectile that steers itself towards the player after its free flight and burns out at its end.
class HomingProjectile : public Projectile
{
public:
   /// \brief creates a projectile that follows the given flight.
   /// \param homing free flight time, hunting speed, turn rate and lifetime.
   explicit HomingProjectile(const ProjectileHoming& homing);

protected:
   /// \brief turns the velocity towards the player at the homing speed, and burns the projectile out at its end.
   /// \param dt time since the last update.
   void updateFlight(const sf::Time& dt) override;

private:
   ProjectileHoming _homing;
};
