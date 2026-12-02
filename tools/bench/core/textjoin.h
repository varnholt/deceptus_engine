#pragma once

#include <ranges>
#include <string>
#include <string_view>

/// \brief the texts of a range, one after another with the separator between them
/// \details std::views::join_with does this too, but macos' libc++ does not have it yet
template <std::ranges::input_range Texts>
std::string joinTexts(const Texts& texts, std::string_view separator)
{
   std::string joined;
   auto is_first = true;
   for (const auto& text : texts)
   {
      if (!is_first)
      {
         joined += separator;
      }
      joined += text;
      is_first = false;
   }
   return joined;
}
