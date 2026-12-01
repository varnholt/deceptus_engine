#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "localefile.h"

/// \brief a translatable string found in the game's sources
struct SourceString
{
   std::string _text;    //!< the source text, the key of the locale files
   std::string _origin;  //!< where it was found first, e.g. `src/menus/menuscreengame.cpp:42`
};

/// \brief everything extractSourceStrings() found
struct ExtractionResult
{
   std::vector<SourceString> _source_strings;  //!< unique source texts in the order they were found
   std::vector<std::string> _warnings;         //!< sources that were expected but missing or unreadable
};

/// \brief collects every translatable string of the game, like qt's lupdate
///
/// reads the literals of tr() and the other calls that carry source text in the c++ and lua files
/// of `src` and `data`, the string tables translated entry by entry, the dialogue and button hint
/// properties of the tmx maps and the names and descriptions of items, treasures and
/// achievements. trailing spaces are dropped, since the game drops them before it looks a
/// string up.
///
/// \param repository_root the directory holding `src` and `data`
[[nodiscard]] ExtractionResult extractSourceStrings(const std::filesystem::path& repository_root);

/// \brief what mergeSourceStrings() changed
struct MergeSummary
{
   std::vector<std::string> _added_keys;  //!< source strings the file did not have yet
   std::vector<std::string> _stale_keys;  //!< keys the extraction no longer finds
};

/// \brief brings a locale file up to date with the extracted source strings
///
/// sections come first, then every source string in extraction order with its existing
/// translation or an empty one. stale keys are usually reworded lines but can also be a gap in
/// the extraction, so they are kept at the end unless dropped explicitly.
MergeSummary mergeSourceStrings(LocaleFile& locale_file, const std::vector<SourceString>& source_strings, bool drop_stale_keys);
