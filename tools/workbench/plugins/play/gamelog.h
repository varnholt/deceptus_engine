#pragma once

#include <string>
#include <string_view>

/// \brief one line the game wrote to its standard output or error
struct GameLogLine
{
   /// \brief the level of the engine's log marker at the start of the line
   enum class Level
   {
      Information,  //!< "[i]", and any line without a marker
      Warning,      //!< "[w]"
      Error,        //!< "[e]" and "[f]", fatal errors
   };

   std::string _text;  //!< the line without the terminal colour codes the engine wraps it in
   Level _level = Level::Information;
};

/// \brief reads one raw output line of the game
/// \details the engine writes "[<level letter>] <time> | <source>: <message>", wrapped in ansi colour
///          codes for warnings and errors; see src/framework/tools/log.cpp
[[nodiscard]] GameLogLine parseGameLogLine(std::string_view raw_line);

/// \brief whether a line contains the filter text, ignoring case; an empty filter matches every line
[[nodiscard]] bool matchesFilter(const GameLogLine& line, std::string_view filter);
