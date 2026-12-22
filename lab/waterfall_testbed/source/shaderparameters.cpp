#include "shaderparameters.h"

#include <algorithm>
#include <format>
#include <ranges>
#include <regex>

namespace
{
const std::string number_pattern = R"([-+]?\d*\.?\d+)";

std::string formatNumber(float number)
{
   auto text = std::format("{:.4f}", number);
   const auto last_digit = text.find_last_not_of('0');
   const auto keeps_one_decimal = (text[last_digit] == '.') ? 2 : 1;
   text.resize(last_digit + keeps_one_decimal);
   return text;
}

void readRange(ShaderParameter& parameter)
{
   static const std::regex range_expression("(" + number_pattern + R"()\s*\.\.\s*()" + number_pattern + ")");
   std::smatch match;
   if (std::regex_search(parameter._comment, match, range_expression))
   {
      parameter._minimum = std::stof(match[1].str());
      parameter._maximum = std::stof(match[2].str());
   }
}
}  // namespace

std::vector<ShaderParameter> findShaderParameters(const std::string& shader_text)
{
   static const std::regex constant_expression(R"(const (float|vec[234]) (\w+) = ([^;\n]+);[ \t]*(?://[ \t]*([^\n]*))?)");
   static const std::regex value_expression("(?:vec[234]\\()?\\s*(" + number_pattern + "(?:\\s*,\\s*" + number_pattern + ")*)\\s*\\)?");
   static const std::regex number_expression(number_pattern);

   std::vector<ShaderParameter> parameters;
   for (std::sregex_iterator match(shader_text.begin(), shader_text.end(), constant_expression); match != std::sregex_iterator{}; ++match)
   {
      const auto type = (*match)[1].str();
      const auto value = (*match)[3].str();

      ShaderParameter parameter;
      parameter._name = (*match)[2].str();
      parameter._component_count = (type == "float") ? 1 : static_cast<std::size_t>(type.back() - '0');
      parameter._comment = (*match)[4].str();
      parameter._value_position = static_cast<std::size_t>(match->position(3));
      parameter._value_length = value.size();

      std::smatch value_match;
      const auto is_known = std::ranges::contains(parameters, parameter._name, &ShaderParameter::_name);
      if (is_known || !std::regex_match(value, value_match, value_expression))
      {
         continue;
      }

      const auto numbers = value_match[1].str();
      const std::vector<std::smatch> components(
         std::sregex_iterator(numbers.begin(), numbers.end(), number_expression), std::sregex_iterator{}
      );

      // `vec2(1.0)` sets every component to the same number
      if ((components.size() != 1) && (components.size() != parameter._component_count))
      {
         continue;
      }
      for (auto component_index = 0u; component_index < parameter._component_count; component_index++)
      {
         parameter._values[component_index] = std::stof(components[component_index % components.size()].str());
      }

      readRange(parameter);
      parameters.push_back(parameter);
   }

   return parameters;
}

std::string replaceParameterValue(const std::string& shader_text, const ShaderParameter& parameter)
{
   auto value = formatNumber(parameter._values.front());
   if (parameter._component_count > 1)
   {
      for (const auto component : parameter._values | std::views::take(parameter._component_count) | std::views::drop(1))
      {
         value += ", " + formatNumber(component);
      }
      value = std::format("vec{}({})", parameter._component_count, value);
   }

   auto text = shader_text;
   text.replace(parameter._value_position, parameter._value_length, value);
   return text;
}
