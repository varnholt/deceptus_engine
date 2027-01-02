#pragma once

#include <SFML/Graphics.hpp>

/// \brief a rectangular basin whose water level can move between its top and its bottom.
/// \note the volume is the single source for the water level: swimming, waves and the underwater
///       distortion all read it, so they cannot drift apart.
class WaterVolume
{
public:
   /// \brief creates a basin.
   /// \param basin_px the basin in world pixels; its top is the highest possible water level.
   /// \param depth_px initial water depth, limited to the height of the basin.
   WaterVolume(const sf::FloatRect& basin_px, float depth_px);

   /// \brief returns the basin, independent of how much water is in it.
   const sf::FloatRect& getBasinPx() const;

   /// \brief returns the part of the basin that is filled with water.
   sf::FloatRect getWaterRectPx() const;

   /// \brief returns the water depth, measured from the bottom of the basin.
   float getDepthPx() const;

   /// \brief sets the water depth, limited to the height of the basin.
   void setDepthPx(float depth_px);

   /// \brief returns the world y coordinate of the water surface.
   float getSurfaceYPx() const;

   /// \brief returns the amount of water as an area in square pixels.
   float getAmountPx2() const;

   /// \brief returns how much more water fits in, as an area in square pixels.
   float getFreeAmountPx2() const;

   /// \brief adds water, or removes it when the amount is negative.
   void addAmountPx2(float amount_px2);

private:
   sf::FloatRect _basin_px;
   float _depth_px{0.0f};
};

/// \brief computes how much water flows through an open connection between two basins.
/// \param from first basin.
/// \param to second basin.
/// \param max_amount_px2 the most that fits through the connection in this step.
/// \return the amount to move from the first to the second basin, negative for the other direction.
///         it never exceeds what brings both surfaces to the same height.
float computeBalancingFlowPx2(const WaterVolume& from, const WaterVolume& to, float max_amount_px2);
