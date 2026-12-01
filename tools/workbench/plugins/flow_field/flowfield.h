#pragma once

#include <SFML/Graphics/Image.hpp>

#include <array>
#include <optional>
#include <string_view>

/// \brief the vector fields the dust effect can be driven by
enum class FlowFieldShape
{
   TowardsCentre,
   ClockwiseSwirl,
   InwardSpiral,
};

struct FlowFieldShapeName
{
   FlowFieldShape _shape;
   std::string_view _name;
};

constexpr std::array<FlowFieldShapeName, 3> flow_field_shape_names{{
   {FlowFieldShape::TowardsCentre, "gradient"},
   {FlowFieldShape::ClockwiseSwirl, "swirl"},
   {FlowFieldShape::InwardSpiral, "spiral"},
}};

[[nodiscard]] std::optional<FlowFieldShape> flowFieldShapeFromName(std::string_view name);

/// \brief encodes a unit vector field as an rgb image, x in red and y in green
///
/// each channel maps -1..1 to 0..255, truncated; blue stays 0. the square spans -1..1 on both axes,
/// so the field is centred whatever the size. `data/effects/flowfield_vortex.png` is the inward
/// spiral at 256 pixels.
[[nodiscard]] sf::Image generateFlowField(FlowFieldShape shape, unsigned int size);
