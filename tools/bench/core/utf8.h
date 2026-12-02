#pragma once

#include <cstddef>
#include <string_view>

/// \brief one character decoded from utf-8
struct Utf8CodePoint
{
   char32_t _value = 0;  //!< the code point; an invalid byte decodes to itself
   size_t _length = 1;   //!< the bytes it takes, at least one so decoding always advances
};

/// \brief decodes the character starting at offset, which must be inside the text
[[nodiscard]] Utf8CodePoint decodeUtf8CodePoint(std::string_view text, size_t offset);
