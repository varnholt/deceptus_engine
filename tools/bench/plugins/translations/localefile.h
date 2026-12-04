#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

#include "orderedjson.h"

/// \brief one `data/locale/<locale>.json` file as the game reads it
///
/// the source text is the key and the translation its value, like the ts files of qt's lupdate;
/// an empty value falls back to the source text at runtime. values that are not strings, such as
/// `@font` or `@line_break`, are sections for other readers and are kept untouched.
struct LocaleFile
{
   OrderedJson _content = OrderedJson::object();  //!< keys in file order
   std::string _line_ending;                      //!< what the file used, written back the same way
};

/// \brief reads a locale file; a missing file is an error, an empty object is a valid file
[[nodiscard]] std::expected<LocaleFile, std::string> readLocaleFile(const std::filesystem::path& path);

/// \brief an empty locale file, written with the line ending a new file gets on this system
[[nodiscard]] LocaleFile createLocaleFile();

/// \brief the file's text in the format of the former python extractor: two space indent,
/// non-ascii characters unescaped, a final line break, keys sorted by their bytes
[[nodiscard]] std::string formatLocaleFile(const LocaleFile& locale_file);

/// \brief writes formatLocaleFile() to path
/// \return false when the file could not be written
[[nodiscard]] bool writeLocaleFile(const std::filesystem::path& path, const LocaleFile& locale_file);

/// \brief the keys whose values are translations, in file order
[[nodiscard]] std::vector<std::string> translationKeys(const LocaleFile& locale_file);

/// \brief the locale names (file names without `.json`) of the locale files in a directory, sorted
[[nodiscard]] std::vector<std::string> findLocales(const std::filesystem::path& locale_directory);
