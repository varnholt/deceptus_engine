#include "easing.h"

#include <algorithm>
#include <map>

namespace Easing
{

float apply(Curve curve, float progress)
{
   const auto t = std::clamp(progress, 0.0f, 1.0f);

   switch (curve)
   {
      case Curve::Linear:
         return t;
      case Curve::EaseIn:
         return t * t;
      case Curve::EaseOut:
         return 1.0f - (1.0f - t) * (1.0f - t);
      case Curve::EaseInOut:
         return (t < 0.5f) ? (2.0f * t * t) : (1.0f - 2.0f * (1.0f - t) * (1.0f - t));
   }

   return t;
}

std::optional<Curve> fromName(const std::string& name)
{
   static const std::map<std::string, Curve> curves{
      {"linear", Curve::Linear},
      {"ease_in", Curve::EaseIn},
      {"ease_out", Curve::EaseOut},
      {"ease_in_out", Curve::EaseInOut},
   };

   const auto it = curves.find(name);
   if (it == curves.end())
   {
      return std::nullopt;
   }

   return it->second;
}

}  // namespace Easing
