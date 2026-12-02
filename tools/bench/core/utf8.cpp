#include "utf8.h"

#include <array>

namespace
{
constexpr auto two_byte_lead = 0xC0u;
constexpr auto three_byte_lead = 0xE0u;
constexpr auto four_byte_lead = 0xF0u;
constexpr auto payload_bits = 6u;
constexpr auto payload_mask = 0x3Fu;

// the bits of the lead byte that belong to the code point, by sequence length
constexpr std::array<unsigned int, 5> lead_byte_masks{0x00u, 0x7Fu, 0x1Fu, 0x0Fu, 0x07u};
}  // namespace

Utf8CodePoint decodeUtf8CodePoint(std::string_view text, size_t offset)
{
   const auto lead = static_cast<unsigned char>(text[offset]);
   const auto length = (lead >= four_byte_lead) ? 4u : (lead >= three_byte_lead) ? 3u : (lead >= two_byte_lead) ? 2u : 1u;
   if ((offset + length) > text.size())
   {
      return {lead, 1};
   }

   auto value = static_cast<char32_t>(lead & lead_byte_masks[length]);
   for (auto index = 1u; index < length; index++)
   {
      value = (value << payload_bits) | (static_cast<unsigned char>(text[offset + index]) & payload_mask);
   }
   return {value, length};
}
