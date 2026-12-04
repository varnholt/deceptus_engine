#include "localization.h"

#include "framework/tools/assetsource.h"
#include "framework/tools/log.h"

#include "json/json.hpp"

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <format>
#include <fstream>
#include <sstream>
#include <vector>

namespace
{

constexpr auto windows_line_ending = "\r\n";
constexpr auto unix_line_ending = "\n";

// the bench sorts the locale files when it saves them. re-serializing the json here sorted them a
// second time, in a slightly different way, and turned every test run into a diff of the file, so
// the new keys go in as text before the closing brace and everything else stays as it was.
std::string appendEmptyTranslations(const std::string& file_text, const std::vector<std::string>& keys)
{
   const auto* line_ending = file_text.contains(windows_line_ending) ? windows_line_ending : unix_line_ending;

   std::string entries;
   for (const auto& key : keys)
   {
      entries += std::format("{}{}  {}: \"\"", entries.empty() ? "" : ",", line_ending, nlohmann::json(key).dump());
   }

   const auto closing_brace = file_text.rfind('}');
   if ((closing_brace == std::string::npos) || (closing_brace == 0))
   {
      return std::format("{{{}{}}}{}", entries, line_ending, line_ending);
   }

   // the new entries go right after the last one, ahead of the whitespace before the brace
   const auto last_content = file_text.find_last_not_of(" \t\r\n", closing_brace - 1);
   const auto is_empty_object = (last_content == std::string::npos) || (file_text[last_content] == '{');
   const auto insert_position = (last_content == std::string::npos) ? closing_brace : (last_content + 1);

   return file_text.substr(0, insert_position) + (is_empty_object ? "" : ",") + entries + line_ending + file_text.substr(closing_brace);
}

}  // namespace

Localization& Localization::getInstance()
{
   static Localization instance;
   return instance;
}

void Localization::load(const std::string& locale)
{
   _locale = locale;
   _locale_path = std::string{"data/locale/"} + locale + ".json";
   _translations.clear();
   _missing_keys.clear();

   const auto file_contents = AssetSource::readFile(_locale_path);
   if (!file_contents.has_value())
   {
      Log::Warning() << "localization: could not open " << _locale_path;
      return;
   }

   try
   {
      const auto json = nlohmann::json::parse(*file_contents);

      for (const auto& [key, value] : json.items())
      {
         // a locale file may also carry sections that are not translations, such as the line break
         // rules of its script. those are objects rather than strings and belong to whoever reads
         // them, so they are skipped here rather than breaking the whole table
         if (!value.is_string())
         {
            continue;
         }

         _translations[key] = value.get<std::string>();
      }

      // read after the table, so a locale that declares the section badly still gets its strings
      const auto font_section = json.find("@font");
      if (font_section != json.end())
      {
         _font_path = font_section->at("path").get<std::string>();
         _font_character_size = font_section->at("character_size").get<uint32_t>();
      }
   }
   catch (const std::exception& exception)
   {
      Log::Error() << "localization: failed to parse " << _locale_path << ": " << exception.what();
      return;
   }

   Log::Info() << "localization: loaded " << _translations.size() << " strings for locale '" << locale << "'";
}

const std::string& Localization::getLocale() const
{
   return _locale;
}

const std::string& Localization::getFontPath() const
{
   return _font_path;
}

uint32_t Localization::getFontNativeCharacterSize() const
{
   return _font_character_size;
}

std::string_view Localization::translate(std::string_view source_text) const
{
   const auto last_non_space = source_text.find_last_not_of(' ');
   if (last_non_space != std::string_view::npos)
   {
      source_text = source_text.substr(0, last_non_space + 1);
   }

   const auto found = _translations.find(std::string{source_text});
   if (found != _translations.end() && !found->second.empty())
   {
      return found->second;
   }

   // record untranslated strings so flushMissingKeys() can write them back
   if (!_locale_path.empty() && !source_text.empty())
   {
      const auto insert_result = _missing_keys.insert(std::string{source_text});
#ifdef DEVELOPMENT_MODE
      if (insert_result.second)
      {
         flushMissingKeys();
      }
#endif
   }

   return source_text;
}

void Localization::flushMissingKeys() const
{
   if (_locale_path.empty() || _missing_keys.empty())
   {
      return;
   }

   // load the current file so we preserve existing translations
   std::string file_text;
   {
      std::ifstream file_stream(_locale_path, std::ios::binary);
      if (file_stream.is_open())
      {
         file_text = std::string{std::istreambuf_iterator<char>(file_stream), std::istreambuf_iterator<char>()};
      }
   }

   nlohmann::json json_data = nlohmann::json::object();
   if (!file_text.empty())
   {
      try
      {
         json_data = nlohmann::json::parse(file_text);
      }
      catch (const std::exception&)
      {
         // writing into a file that does not parse, say one being edited, could break it further
         Log::Warning() << "localization: " << _locale_path << " does not parse, missing keys not written";
         return;
      }
   }

   std::vector<std::string> new_keys;
   for (const auto& key : _missing_keys)
   {
      if (json_data.count(key) == 0)
      {
         new_keys.push_back(key);
      }
   }

   if (new_keys.empty())
   {
      return;
   }

   // the set has no order of its own; sorted, the same keys always produce the same file
   std::ranges::sort(new_keys);

   std::ofstream out_stream(_locale_path, std::ios::binary);
   if (!out_stream.is_open())
   {
      Log::Warning() << "localization: could not write missing keys to " << _locale_path;
      return;
   }

   out_stream << appendEmptyTranslations(file_text, new_keys);
   Log::Info() << "localization: wrote " << new_keys.size() << " missing key(s) to " << _locale_path;
   _missing_keys.clear();
}

std::string tr(std::string_view source_text)
{
   return std::string{Localization::getInstance().translate(source_text)};
}

std::string getFontPath()
{
   return Localization::getInstance().getFontPath();
}

uint32_t getFontNativeCharacterSize()
{
   return Localization::getInstance().getFontNativeCharacterSize();
}

const sf::Font& getFont()
{
   // openFromMemory references the buffer rather than copying it, so it has to outlive the font;
   // declaring it before the font (and never touching it again) keeps both alive for the process.
   static std::string font_bytes;
   static sf::Font font = []
   {
#ifdef DECEPTUS_VRSFML
      sf::Font loaded_font = sf::Font::openFromFile(getFontPath()).value();

      // vrsfml holds a single glyph atlas of a fixed size that is never reallocated, so the filter
      // set on the texture here is the one it keeps. it also has no Font::setSmooth to set instead
      loaded_font.getTexture().setSmooth(false);
#else
      sf::Font loaded_font;
      font_bytes = AssetSource::readFile(getFontPath()).value_or(std::string{});
      loaded_font.openFromMemory(font_bytes.data(), font_bytes.size());

      // vanilla sfml keeps a glyph atlas per character size and grows it as glyphs are rasterized.
      // when an atlas outgrows itself the replacement takes its filter from the font's own flag, so
      // clearing the flag on the page texture only held until the first reallocation. japanese
      // reached that within moments -- it needs hundreds of large glyphs where latin needs a few
      // dozen small ones -- and the text turned blurry a moment after it appeared. setting the flag
      // on the font covers every page it has and every page it will make, at any character size
      loaded_font.setSmooth(false);
#endif

      return loaded_font;
   }();
   return font;
}
