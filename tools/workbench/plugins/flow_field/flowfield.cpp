#include "flowfield.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace
{
// keeps the centre, where the field vanishes, from dividing by zero
constexpr auto magnitude_epsilon = 1e-8;
constexpr auto channel_maximum = 255.0;

struct Vector
{
   double _x = 0.0;
   double _y = 0.0;
};

/// positions are evaluated in double precision, as numpy did, so the truncation to 8 bits lands
/// on the same values as in the textures that were generated with the python script
Vector evaluateField(FlowFieldShape shape, double x, double y)
{
   const Vector towards_centre{-x, -y};
   const Vector clockwise_swirl{y, -x};

   switch (shape)
   {
      case FlowFieldShape::TowardsCentre:
      {
         return towards_centre;
      }
      case FlowFieldShape::ClockwiseSwirl:
      {
         return clockwise_swirl;
      }
      case FlowFieldShape::InwardSpiral:
      {
         return {towards_centre._x + clockwise_swirl._x, towards_centre._y + clockwise_swirl._y};
      }
   }

   return {};
}

std::uint8_t encodeComponent(double component)
{
   return static_cast<std::uint8_t>((component + 1.0) / 2.0 * channel_maximum);
}

double gridCoordinate(unsigned int index, unsigned int size)
{
   if (size < 2)
   {
      return -1.0;
   }

   return -1.0 + (2.0 * static_cast<double>(index) / static_cast<double>(size - 1));
}
}  // namespace

std::optional<FlowFieldShape> flowFieldShapeFromName(std::string_view name)
{
   const auto entry = std::ranges::find(flow_field_shape_names, name, &FlowFieldShapeName::_name);
   if (entry == flow_field_shape_names.end())
   {
      return std::nullopt;
   }

   return entry->_shape;
}

sf::Image generateFlowField(FlowFieldShape shape, unsigned int size)
{
   sf::Image field({size, size}, sf::Color::Black);

   for (auto row = 0u; row < size; row++)
   {
      for (auto column = 0u; column < size; column++)
      {
         const auto vector = evaluateField(shape, gridCoordinate(column, size), gridCoordinate(row, size));
         const auto magnitude = std::sqrt((vector._x * vector._x) + (vector._y * vector._y)) + magnitude_epsilon;

         field.setPixel({column, row}, sf::Color(encodeComponent(vector._x / magnitude), encodeComponent(vector._y / magnitude), 0));
      }
   }

   return field;
}
