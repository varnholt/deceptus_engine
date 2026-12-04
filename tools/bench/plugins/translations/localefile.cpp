#include "localefile.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>

namespace
{
constexpr auto indent_width = 2;
constexpr auto locale_file_extension = ".json";
constexpr auto windows_line_ending = "\r\n";
constexpr auto unix_line_ending = "\n";
constexpr auto first_printable_character = 0x20;

// the python extractor wrote its files in text mode, which ends lines with \r\n on windows
#ifdef _WIN32
constexpr auto new_file_line_ending = windows_line_ending;
#else
constexpr auto new_file_line_ending = unix_line_ending;
#endif

// python's json.dumps escapes quotes, backslashes and control characters and nothing else when
// ensure_ascii is off; control characters without a short form become a lowercase \u escape
void appendQuoted(std::string& output, const std::string& text)
{
   output += '"';
   for (const auto character : text)
   {
      switch (character)
      {
         case '"':
            output += "\\\"";
            break;
         case '\\':
            output += "\\\\";
            break;
         case '\n':
            output += "\\n";
            break;
         case '\r':
            output += "\\r";
            break;
         case '\t':
            output += "\\t";
            break;
         case '\b':
            output += "\\b";
            break;
         case '\f':
            output += "\\f";
            break;
         default:
            if (static_cast<unsigned char>(character) < first_printable_character)
            {
               output += std::format("\\u{:04x}", static_cast<unsigned char>(character));
            }
            else
            {
               output += character;
            }
            break;
      }
   }
   output += '"';
}

void appendValue(std::string& output, const OrderedJson& value, int depth, const std::string& line_ending)
{
   const auto indentation = [&line_ending](int level) { return line_ending + std::string(static_cast<size_t>(level * indent_width), ' '); };

   if (value.is_object())
   {
      if (value.empty())
      {
         output += "{}";
         return;
      }

      output += '{';
      auto is_first = true;
      for (const auto& [key, item] : value.items())
      {
         output += is_first ? "" : ",";
         is_first = false;
         output += indentation(depth + 1);
         appendQuoted(output, key);
         output += ": ";
         appendValue(output, item, depth + 1, line_ending);
      }
      output += indentation(depth) + "}";
      return;
   }

   if (value.is_array())
   {
      if (value.empty())
      {
         output += "[]";
         return;
      }

      output += '[';
      auto is_first = true;
      for (const auto& item : value)
      {
         output += is_first ? "" : ",";
         is_first = false;
         output += indentation(depth + 1);
         appendValue(output, item, depth + 1, line_ending);
      }
      output += indentation(depth) + "]";
      return;
   }

   if (value.is_string())
   {
      appendQuoted(output, value.get<std::string>());
      return;
   }

   // numbers, booleans and null are spelled the same way by both json libraries
   output += value.dump();
}

// the game appends strings it finds missing at the end of the file; saving here puts them in place,
// so the files stay in one order no matter who added a string
OrderedJson sortedByKey(const OrderedJson& object)
{
   std::vector<std::string> keys;
   for (const auto& [key, value] : object.items())
   {
      keys.push_back(key);
   }
   std::ranges::sort(keys);

   auto sorted = OrderedJson::object();
   for (const auto& key : keys)
   {
      sorted[key] = object.at(key);
   }
   return sorted;
}
}  // namespace

std::expected<LocaleFile, std::string> readLocaleFile(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return std::unexpected("Could not read " + path.string());
   }

   const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

   LocaleFile locale_file;
   locale_file._line_ending = text.contains(windows_line_ending) ? windows_line_ending : unix_line_ending;
   try
   {
      locale_file._content = OrderedJson::parse(text);
   }
   catch (const nlohmann::json::exception& exception)
   {
      return std::unexpected(std::format("Could not parse {}: {}", path.string(), exception.what()));
   }

   if (!locale_file._content.is_object())
   {
      return std::unexpected(path.string() + " does not hold a json object");
   }

   return locale_file;
}

LocaleFile createLocaleFile()
{
   return {OrderedJson::object(), new_file_line_ending};
}

std::string formatLocaleFile(const LocaleFile& locale_file)
{
   std::string output;
   appendValue(output, sortedByKey(locale_file._content), 0, locale_file._line_ending);
   output += locale_file._line_ending;
   return output;
}

bool writeLocaleFile(const std::filesystem::path& path, const LocaleFile& locale_file)
{
   std::ofstream file(path, std::ios::binary);
   file << formatLocaleFile(locale_file);
   return static_cast<bool>(file);
}

std::vector<std::string> translationKeys(const LocaleFile& locale_file)
{
   std::vector<std::string> keys;
   for (const auto& [key, value] : locale_file._content.items())
   {
      if (value.is_string())
      {
         keys.push_back(key);
      }
   }
   return keys;
}

std::vector<std::string> findLocales(const std::filesystem::path& locale_directory)
{
   std::vector<std::string> locales;
   std::error_code error;
   for (const auto& entry : std::filesystem::directory_iterator(locale_directory, error))
   {
      if (entry.is_regular_file() && (entry.path().extension() == locale_file_extension))
      {
         locales.push_back(entry.path().stem().string());
      }
   }
   std::ranges::sort(locales);
   return locales;
}
