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

bool containsIgnoringCase(std::string_view text, std::string_view part)
{
   const auto match = std::ranges::search(text, part, [](char left, char right) { return toLower(left) == toLower(right); });
   return !match.empty();
}

/// \brief the level of a compiler or linker diagnostic, which follows the source position:
///        "game.cpp(12): error C2065: ..." from msvc, "game.cpp:12:5: warning: ..." from gcc and clang
GameLogLine::Level readDiagnosticLevel(std::string_view text)
{
   if (containsIgnoringCase(text, ": error") || containsIgnoringCase(text, ": fatal error"))
   {
      return GameLogLine::Level::Error;
   }

   if (containsIgnoringCase(text, ": warning"))
   {
      return GameLogLine::Level::Warning;
   }

   return GameLogLine::Level::Information;
}
}  // namespace

GameLogLine parseGameLogLine(std::string_view raw_line)
{
   auto text = removeColourCodes(raw_line);
   const auto marker_level = readLevel(text);
   const auto level = (marker_level == GameLogLine::Level::Information) ? readDiagnosticLevel(text) : marker_level;
   return {std::move(text), level};
}

bool matchesFilter(const GameLogLine& line, std::string_view filter)
{
   if (filter.empty())
   {
      return true;
   }

   return containsIgnoringCase(line._text, filter);
}
