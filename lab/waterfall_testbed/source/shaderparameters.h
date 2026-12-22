#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

/// \brief a constant at the top of a shader that can be tuned without typing
///
/// found in lines such as `const float fall_speed = 90.0;  // 0 .. 200 pixels per second`. the two
/// numbers around the dots are optional and limit the slider, the rest of the comment explains it.
struct ShaderParameter
{
   std::string _name;
   std::array<float, 4> _values{};    //!< only the first _component_count are used
   std::size_t _component_count = 1;  //!< 1 for float, 2 to 4 for vectors
   float _minimum = 0.0f;             //!< the slider has no limits when minimum and maximum are equal
   float _maximum = 0.0f;
   std::string _comment;             //!< text behind the constant
   std::size_t _value_position = 0;  //!< where the value starts in the shader text
   std::size_t _value_length = 0;
};

/// \brief finds the tunable constants of a shader; each name is reported once
[[nodiscard]] std::vector<ShaderParameter> findShaderParameters(const std::string& shader_text);

/// \brief writes a parameter's values into the text it was found in
[[nodiscard]] std::string replaceParameterValue(const std::string& shader_text, const ShaderParameter& parameter);
