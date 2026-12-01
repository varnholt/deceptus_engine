#pragma once

#include <SFML/Graphics/Image.hpp>

#include <array>
#include <expected>
#include <string>
#include <string_view>

/// \brief a starting point for a flow field script
struct FlowFieldPreset
{
   std::string_view _name;
   std::string_view _script;
};

//! the fields the dust effect was first made with; `spiral` reproduces data/effects/flowfield_vortex.png
extern const std::array<FlowFieldPreset, 3> flow_field_presets;

/// \brief evaluates a lua flow field script into a texture the dust effect can be steered by
///
/// the script defines `flow(x, y)`, called for every pixel with x and y running from -1 to 1
/// across the texture, and returns the direction there as two numbers. the direction is
/// normalised and encoded with x in red and y in green, each mapping -1..1 to 0..255 truncated;
/// blue stays 0. the script runs with lua's base and math libraries only.
///
/// \return the texture, or the lua error message with its line number
[[nodiscard]] std::expected<sf::Image, std::string> generateFlowField(std::string_view script, unsigned int size);
