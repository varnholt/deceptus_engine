#include "waterdisturbances.h"

#include <utility>

void WaterDisturbances::report(const Disturbance& disturbance)
{
   _reported.push_back(disturbance);
}

void WaterDisturbances::advance()
{
   std::swap(_current, _reported);
   _reported.clear();
}

const std::vector<WaterDisturbances::Disturbance>& WaterDisturbances::getCurrent() const
{
   return _current;
}
