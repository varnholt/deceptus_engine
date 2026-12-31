#include "waterdisturbances.h"

#include <vector>

namespace
{
std::vector<WaterDisturbances::Listener*>& getListeners()
{
   static std::vector<WaterDisturbances::Listener*> listeners;
   return listeners;
}
}  // namespace

WaterDisturbances::Listener::Listener()
{
   getListeners().push_back(this);
}

WaterDisturbances::Listener::~Listener()
{
   std::erase(getListeners(), this);
}

void WaterDisturbances::report(const Disturbance& disturbance)
{
   for (auto* listener : getListeners())
   {
      listener->onWaterDisturbance(disturbance);
   }
}
