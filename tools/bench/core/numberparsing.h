#pragma once

#include <charconv>
#include <optional>
#include <string_view>

/// \brief reads a whole string as a number; trailing characters or an empty string are an error
template <typename Number>
[[nodiscard]] std::optional<Number> parseNumber(std::string_view text)
{
   auto value = Number{};
   const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);

   if (text.empty() || (error != std::errc{}) || (end != text.data() + text.size()))
   {
      return std::nullopt;
   }

   return value;
}
