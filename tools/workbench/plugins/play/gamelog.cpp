#include "gamelog.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace
{
constexpr auto escape_character = '\x1b';
constexpr auto control_sequence_introducer = '[';

// an ansi control sequence ends with a byte from '@' to '~'
constexpr auto control_sequence_final_first = '@';
constexpr auto control_sequence_final_last = '~';

// "[w] " and friends: the level letter sits between the brackets
constexpr auto marker_length = 3;
constexpr auto marker_letter_position = 1;

std::string removeColourCodes(std::string_view raw_line)
{
   std::string text;
   text.reserve(raw_line.size());

   for (std::size_t position = 0; position < raw_line.size(); position++)
   {
      const auto starts_sequence = (raw_line[position] == escape_character) && ((position + 1) < raw_line.size()) &&
                                   (raw_line[position + 1] == control_sequence_introducer);
      if (!starts_sequence)
      {
         text.push_back(raw_line[position]);
         continue;
      }

      position += 2;
      while ((position < raw_line.size()) &&
             ((raw_line[position] < control_sequence_final_first) || (raw_line[position] > control_sequence_final_last)))
      {
         position++;
      }
   }

   return text;
}

GameLogLine::Level readLevel(std::string_view text)
{
   if ((text.size() < marker_length) || (text.front() != '[') || (text[marker_length - 1] != ']'))
   {
      return GameLogLine::Level::Information;
   }

   switch (std::tolower(static_cast<unsigned char>(text[marker_letter_position])))
   {
      case 'w':
         return GameLogLine::Level::Warning;
      case 'e':
      case 'f':
         return GameLogLine::Level::Error;
      default:
         return GameLogLine::Level::Information;
   }
}

char toLower(char character)
{
   return static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
}
}  // namespace

GameLogLine parseGameLogLine(std::string_view raw_line)
{
   auto text = removeColourCodes(raw_line);
   const auto level = readLevel(text);
   return {std::move(text), level};
}

bool matchesFilter(const GameLogLine& line, std::string_view filter)
{
   if (filter.empty())
   {
      return true;
   }

   const auto match = std::ranges::search(line._text, filter, [](char left, char right) { return toLower(left) == toLower(right); });
   return !match.empty();
}
