#include "watervolume.h"

#include <algorithm>

WaterVolume::WaterVolume(const sf::FloatRect& basin_px, float depth_px) : _basin_px(basin_px)
{
   setDepthPx(depth_px);
}

const sf::FloatRect& WaterVolume::getBasinPx() const
{
   return _basin_px;
}

sf::FloatRect WaterVolume::getWaterRectPx() const
{
   return {{_basin_px.position.x, getSurfaceYPx()}, {_basin_px.size.x, _depth_px}};
}

float WaterVolume::getDepthPx() const
{
   return _depth_px;
}

void WaterVolume::setDepthPx(float depth_px)
{
   _depth_px = std::clamp(depth_px, 0.0f, _basin_px.size.y);
}

float WaterVolume::getSurfaceYPx() const
{
   return _basin_px.position.y + _basin_px.size.y - _depth_px;
}

float WaterVolume::getAmountPx2() const
{
   return _depth_px * _basin_px.size.x;
}

float WaterVolume::getFreeAmountPx2() const
{
   return (_basin_px.size.y - _depth_px) * _basin_px.size.x;
}

void WaterVolume::addAmountPx2(float amount_px2)
{
   if (_basin_px.size.x <= 0.0f)
   {
      return;
   }

   setDepthPx(_depth_px + amount_px2 / _basin_px.size.x);
}

float computeBalancingFlowPx2(const WaterVolume& from, const WaterVolume& to, float max_amount_px2)
{
   const auto from_width_px = from.getBasinPx().size.x;
   const auto to_width_px = to.getBasinPx().size.x;
   if ((from_width_px <= 0.0f) || (to_width_px <= 0.0f))
   {
      return 0.0f;
   }

   // y points down, so the higher surface has the smaller value
   const auto height_difference_px = to.getSurfaceYPx() - from.getSurfaceYPx();
   const auto balancing_amount_px2 = height_difference_px * (from_width_px * to_width_px) / (from_width_px + to_width_px);

   const auto& source = (balancing_amount_px2 >= 0.0f) ? from : to;
   const auto& target = (balancing_amount_px2 >= 0.0f) ? to : from;
   const auto limit_px2 = std::min({max_amount_px2, source.getAmountPx2(), target.getFreeAmountPx2()});

   return std::clamp(balancing_amount_px2, -limit_px2, limit_px2);
}
