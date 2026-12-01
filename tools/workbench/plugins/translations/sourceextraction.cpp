#include "sourceextraction.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <ranges>
#include <string_view>
#include <unordered_set>

#include "tinyxml2.h"
#include "utf8.h"

namespace
{
/// \brief a call whose arguments carry a source string, and which of its string literals it is
///
/// counting literals rather than arguments means arguments that are not literals do not have to
/// be counted; a negative index counts from the last literal
struct SourceTextCall
{
   std::string_view _function_name;
   int _literal_index = 0;
};

constexpr std::array source_text_calls{
   SourceTextCall{"tr", 0},              // tr("Quit")
   SourceTextCall{"sftr", 0},            // sftr("Quit")
   SourceTextCall{"setTitle", 1},        // setTitle("header", "Options", 41), the first literal is a layer name
   SourceTextCall{"setCaption", 1},      // setCaption("audio_window-main", "Audio", colour)
   SourceTextCall{"updateRowLabel", -1}  // updateRowLabel(_layers["resume_0"], _layers["resume_1"], "Resume")
};

// the source text of a MenuLabel::Label or an InGameMenuLabels::FooterHint, written as a designated
// initializer. only read in files that include one of the label headers, since other types have a
// _text member of their own that has nothing to do with translations
constexpr std::string_view label_text_field = "._text";
constexpr std::array<std::string_view, 2> label_headers{"menulabel.h", "ingamemenulabels.h"};

/// \brief a table whose entries are translated one at a time rather than written as tr() literals;
/// every entry has to be a source string
struct StringTable
{
   std::string_view _name;
   std::string_view _relative_path;
};

constexpr std::array string_tables{
   StringTable{"text_speed_strings", "src/menus/menuscreengame.cpp"},
   StringTable{"language_display_keys", "src/menus/menuscreengame.cpp"},
   StringTable{"tab_names", "src/game/ingamemenu/ingamemenulabels.cpp"},
   StringTable{"navigation_labels", "src/game/ingamemenu/ingamemenuarchives.cpp"},
   StringTable{"statistics_left_column", "src/game/ingamemenu/ingamemenuarchives.cpp"},
   StringTable{"statistics_right_column", "src/game/ingamemenu/ingamemenuarchives.cpp"},
};

/// \brief a json file whose entries carry source text, and the fields that hold it
struct JsonSource
{
   std::string_view _relative_path;
   std::array<std::string_view, 2> _fields;
};

constexpr std::array json_sources{
   JsonSource{"data/sprites/inventory_items.json", {"title", "description"}},
   JsonSource{"data/config/treasures.json", {"name", "description"}},
   JsonSource{"data/config/achievements.json", {"name", "description"}},
};

// each extension is collected over the whole tree before the next one, which decides the order
// of the strings in the locale files
constexpr std::array<std::string_view, 3> source_file_extensions{".cpp", ".h", ".lua"};
constexpr std::string_view map_file_extension = ".tmx";
constexpr std::string_view interaction_help_property = "text";
constexpr std::string_view interaction_help_property_prefix = "text_";
constexpr auto dialogue_property_length = 2u;

constexpr auto continuation_byte_mask = 0xC0u;
constexpr auto continuation_byte_marker = 0x80u;
constexpr auto first_non_ascii_byte = 0x80u;

/// \brief a source text and the offset it starts at, for the origin's line number
struct FoundLiteral
{
   std::string _text;
   size_t _offset = 0;
};

/// \brief a text file with its line starts, so an offset can be turned into a line number
class SourceText
{
public:
   explicit SourceText(std::string text) : _text(std::move(text))
   {
      _line_starts.push_back(0);
      for (auto offset = 0u; offset < _text.size(); offset++)
      {
         if (_text[offset] == '\n')
         {
            _line_starts.push_back(offset + 1);
         }
      }
   }

   [[nodiscard]] const std::string& text() const
   {
      return _text;
   }

   [[nodiscard]] size_t lineNumber(size_t offset) const
   {
      return static_cast<size_t>(std::distance(_line_starts.begin(), std::ranges::upper_bound(_line_starts, offset)));
   }

private:
   std::string _text;
   std::vector<size_t> _line_starts;  //!< the offset of every line's first character
};

/// \brief collects source strings in the order found, keeping the first origin of each
class SourceStringCollector
{
public:
   void add(const std::string& text, const std::string& origin)
   {
      // the game drops trailing spaces before it looks a string up, so a key keeping them would never be found
      const auto key = text.substr(0, text.find_last_not_of(' ') + 1);
      if (key.empty() || _known_texts.contains(key))
      {
         return;
      }

      _known_texts.insert(key);
      _result._source_strings.push_back({key, origin});
   }

   void warn(std::string message)
   {
      _result._warnings.push_back(std::move(message));
   }

   [[nodiscard]] ExtractionResult takeResult()
   {
      return std::move(_result);
   }

private:
   std::unordered_set<std::string> _known_texts;
   ExtractionResult _result;
};

std::optional<std::string> readFile(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return std::nullopt;
   }

   return std::string{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// \brief turns \r\n and lone \r into \n, as reading a file in text mode does
std::string normalizeLineEndings(const std::string& text)
{
   std::string normalized;
   normalized.reserve(text.size());
   for (auto offset = 0u; offset < text.size(); offset++)
   {
      if (text[offset] != '\r')
      {
         normalized += text[offset];
         continue;
      }

      normalized += '\n';
      if (((offset + 1) < text.size()) && (text[offset + 1] == '\n'))
      {
         offset++;
      }
   }
   return normalized;
}

std::string relativeOrigin(const std::filesystem::path& path, const std::filesystem::path& repository_root)
{
   return path.lexically_relative(repository_root).generic_string();
}

std::string originWithLine(const std::string& relative_path, size_t line_number)
{
   return std::format("{}:{}", relative_path, line_number);
}

/// \brief reads the string literal that starts at position
///
/// \" is the only escape that changes the source text; every other one is left as written, which
/// is what the translation table holds
/// \return the text between the quotes and the offset just past the closing quote, or nothing when
///         position is not a quote or the literal is never closed
std::optional<std::pair<std::string, size_t>> readStringLiteral(const std::string& text, size_t position)
{
   if ((position >= text.size()) || (text[position] != '"'))
   {
      return std::nullopt;
   }

   std::string literal;
   auto offset = position + 1;
   while (offset < text.size())
   {
      const auto character = text[offset];
      if ((character == '\\') && ((offset + 1) < text.size()))
      {
         const auto escaped = text[offset + 1];
         if (escaped == '"')
         {
            literal += '"';
         }
         else
         {
            literal += character;
            literal += escaped;
         }
         offset += 2;
         continue;
      }

      if (character == '"')
      {
         return std::pair{literal, offset + 1};
      }

      literal += character;
      offset++;
   }

   return std::nullopt;
}

/// \brief tells whether position starts a name rather than continuing a longer one, so a search for
/// `tr(` skips `sftr(` and `substr(`
bool startsWord(const std::string& text, size_t position)
{
   if (position == 0)
   {
      return true;
   }

   // a byte of a multi-byte character counts as a letter, most of those characters are letters
   const auto previous = static_cast<unsigned char>(text[position - 1]);
   return (previous < first_non_ascii_byte) && (std::isalnum(previous) == 0) && (previous != '_');
}

/// \brief the string literals of one call, with the offset of the call
struct CallLiterals
{
   std::vector<std::string> _literals;
   size_t _offset = 0;
};

/// \brief the string literals of every call to function_name, in the order they appear in it
///
/// only literals that are arguments of the call itself count. a literal inside a nested call is an
/// argument of that one, which is what tells tr("Quit") apart from tr(entry.at("name").get())
std::vector<CallLiterals> findCallLiterals(const std::string& text, std::string_view function_name)
{
   const auto opening = std::string{function_name} + "(";
   std::vector<CallLiterals> calls;
   size_t search_from = 0;
   while (true)
   {
      const auto call_start = text.find(opening, search_from);
      if (call_start == std::string::npos)
      {
         return calls;
      }

      search_from = call_start + opening.size();
      if (!startsWord(text, call_start))
      {
         continue;
      }

      CallLiterals call{{}, call_start};
      auto offset = search_from;
      auto open_parentheses = 1;
      while ((offset < text.size()) && (open_parentheses > 0))
      {
         const auto character = text[offset];
         if (character == '"')
         {
            const auto literal = readStringLiteral(text, offset);
            if (!literal.has_value())
            {
               break;
            }

            if (open_parentheses == 1)
            {
               call._literals.push_back(literal->first);
            }
            offset = literal->second;
            continue;
         }

         if (character == '(')
         {
            open_parentheses++;
         }
         else if (character == ')')
         {
            open_parentheses--;
         }
         else if (character == ';')
         {
            // the statement ended before the call did, so this was not a call after all
            break;
         }
         offset++;
      }

      calls.push_back(std::move(call));
      search_from = offset;
   }
}

/// \brief the literal at index, counting from the end when index is negative; nothing when the
/// call holds fewer literals, which is how a call written with a variable reports itself
std::optional<std::string> literalAt(const std::vector<std::string>& literals, int index)
{
   const auto literal_count = static_cast<int>(literals.size());
   const auto resolved_index = (index < 0) ? (index + literal_count) : index;
   if ((resolved_index < 0) || (resolved_index >= literal_count))
   {
      return std::nullopt;
   }

   return literals[static_cast<size_t>(resolved_index)];
}

/// \brief the string literals assigned to a designated initializer such as `._text = "Close"`
std::vector<FoundLiteral> findFieldLiterals(const std::string& text, std::string_view field_name)
{
   std::vector<FoundLiteral> literals;
   size_t search_from = 0;
   while (true)
   {
      const auto field_start = text.find(field_name, search_from);
      if (field_start == std::string::npos)
      {
         return literals;
      }

      search_from = field_start + field_name.size();
      auto offset = text.find_first_not_of(" \t", search_from);
      if ((offset == std::string::npos) || (text[offset] != '='))
      {
         continue;
      }

      offset = text.find_first_not_of(" \t\n", offset + 1);
      if (offset == std::string::npos)
      {
         continue;
      }

      const auto literal = readStringLiteral(text, offset);
      if (literal.has_value())
      {
         literals.push_back({literal->first, offset});
         search_from = literal->second;
      }
   }
}

/// \brief the string literals inside the braces that follow table_name; nothing when there is no
/// such table
std::optional<std::vector<FoundLiteral>> findTableLiterals(const std::string& text, std::string_view table_name)
{
   const auto name_start = text.find(table_name);
   if (name_start == std::string::npos)
   {
      return std::nullopt;
   }

   const auto brace_start = text.find('{', name_start);
   if (brace_start == std::string::npos)
   {
      return std::nullopt;
   }

   std::vector<FoundLiteral> literals;
   auto offset = brace_start + 1;
   auto open_braces = 1;
   while ((offset < text.size()) && (open_braces > 0))
   {
      const auto character = text[offset];
      if (character == '"')
      {
         const auto literal = readStringLiteral(text, offset);
         if (!literal.has_value())
         {
            break;
         }

         literals.push_back({literal->first, offset});
         offset = literal->second;
         continue;
      }

      if (character == '{')
      {
         open_braces++;
      }
      else if (character == '}')
      {
         open_braces--;
      }
      offset++;
   }
   return literals;
}

/// \brief the characters python's str.strip() removes
bool isUnicodeWhitespace(char32_t code_point)
{
   constexpr std::array<std::pair<char32_t, char32_t>, 9> whitespace_ranges{{
      {0x09, 0x0D},
      {0x1C, 0x20},
      {0x85, 0x85},
      {0xA0, 0xA0},
      {0x1680, 0x1680},
      {0x2000, 0x200A},
      {0x2028, 0x2029},
      {0x202F, 0x202F},
      {0x205F, 0x205F},
   }};
   constexpr char32_t ideographic_space = 0x3000;

   return (code_point == ideographic_space) ||
          std::ranges::any_of(
             whitespace_ranges, [code_point](const auto& range) { return (code_point >= range.first) && (code_point <= range.second); }
          );
}

/// \brief removes leading and trailing white space, unicode white space included
std::string stripWhitespace(std::string_view text)
{
   size_t begin = 0;
   while (begin < text.size())
   {
      const auto code_point = decodeUtf8CodePoint(text, begin);
      if (!isUnicodeWhitespace(code_point._value))
      {
         break;
      }
      begin += code_point._length;
   }

   auto end = text.size();
   while (end > begin)
   {
      auto last_start = end - 1;
      while ((last_start > begin) && ((static_cast<unsigned char>(text[last_start]) & continuation_byte_mask) == continuation_byte_marker))
      {
         last_start--;
      }

      if (!isUnicodeWhitespace(decodeUtf8CodePoint(text, last_start)._value))
      {
         break;
      }
      end = last_start;
   }

   return std::string{text.substr(begin, end - begin)};
}

/// \brief whether a tmx property holds one line of a dialogue, read from the names 00, 01, 02, ...
bool isDialogueItem(std::string_view property_name)
{
   return (property_name.size() == dialogue_property_length) &&
          std::ranges::all_of(property_name, [](char character) { return std::isdigit(static_cast<unsigned char>(character)) != 0; });
}

/// \brief whether a tmx property holds the word next to a button icon, read from `text` and from
/// `text_0`, `text_1` and so on
bool isInteractionHelpText(std::string_view property_name)
{
   if (property_name == interaction_help_property)
   {
      return true;
   }

   if (!property_name.starts_with(interaction_help_property_prefix))
   {
      return false;
   }

   const auto suffix = property_name.substr(interaction_help_property_prefix.size());
   return !suffix.empty() &&
          std::ranges::all_of(suffix, [](char character) { return std::isdigit(static_cast<unsigned char>(character)) != 0; });
}

std::string lowercase(std::string text)
{
   std::ranges::transform(
      text, text.begin(), [](char character) { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); }
   );
   return text;
}

/// \brief the files below root with the extension, in the order the python extractor visited them:
/// compared path component by path component, ignoring case
std::vector<std::filesystem::path> findFiles(const std::filesystem::path& root, std::string_view extension)
{
   std::vector<std::pair<std::vector<std::string>, std::filesystem::path>> files;
   std::error_code error;
   for (auto iterator = std::filesystem::recursive_directory_iterator(root, error);
        iterator != std::filesystem::recursive_directory_iterator();
        iterator.increment(error))
   {
      if (error)
      {
         break;
      }

      const auto& path = iterator->path();
      if (!iterator->is_regular_file() || (lowercase(path.extension().string()) != extension))
      {
         continue;
      }

      std::vector<std::string> sort_key;
      for (const auto& component : path.lexically_relative(root))
      {
         sort_key.push_back(lowercase(component.string()));
      }
      files.emplace_back(std::move(sort_key), path);
   }

   std::ranges::sort(files, {}, &decltype(files)::value_type::first);
   return files | std::views::values | std::ranges::to<std::vector>();
}

void extractFromSourceFile(const SourceText& source, const std::string& relative_path, SourceStringCollector& collector)
{
   const auto& text = source.text();
   for (const auto& call : source_text_calls)
   {
      for (const auto& found_call : findCallLiterals(text, call._function_name))
      {
         const auto literal = literalAt(found_call._literals, call._literal_index);
         if (literal.has_value())
         {
            collector.add(*literal, originWithLine(relative_path, source.lineNumber(found_call._offset)));
         }
      }
   }

   if (std::ranges::any_of(label_headers, [&text](std::string_view header) { return text.contains(header); }))
   {
      for (const auto& literal : findFieldLiterals(text, label_text_field))
      {
         collector.add(literal._text, originWithLine(relative_path, source.lineNumber(literal._offset)));
      }
   }
}

void extractFromSourceFiles(
   const std::filesystem::path& root,
   const std::filesystem::path& repository_root,
   SourceStringCollector& collector
)
{
   for (const auto extension : source_file_extensions)
   {
      for (const auto& path : findFiles(root, extension))
      {
         const auto text = readFile(path);
         if (!text.has_value())
         {
            continue;
         }

         extractFromSourceFile(SourceText{normalizeLineEndings(*text)}, relativeOrigin(path, repository_root), collector);
      }
   }
}

void extractFromStringTables(const std::filesystem::path& repository_root, SourceStringCollector& collector)
{
   for (const auto& table : string_tables)
   {
      const auto relative_path = std::string{table._relative_path};
      const auto text = readFile(repository_root / relative_path);
      if (!text.has_value())
      {
         collector.warn(std::format("{} is gone, {} is no longer extracted", relative_path, table._name));
         continue;
      }

      const SourceText source{normalizeLineEndings(*text)};
      const auto literals = findTableLiterals(source.text(), table._name);
      if (!literals.has_value())
      {
         collector.warn(std::format("no table named {} in {}", table._name, relative_path));
         continue;
      }

      for (const auto& literal : *literals)
      {
         collector.add(literal._text, originWithLine(relative_path, source.lineNumber(literal._offset)));
      }
   }
}

/// \brief the dialogue lines and button hints of all maps; the object type is not checked, since a
/// property named like either is a source string wherever it sits
void extractFromMapFiles(const std::filesystem::path& root, const std::filesystem::path& repository_root, SourceStringCollector& collector)
{
   for (const auto& path : findFiles(root, map_file_extension))
   {
      const auto relative_path = relativeOrigin(path, repository_root);
      tinyxml2::XMLDocument document;
      if (document.LoadFile(path.string().c_str()) != tinyxml2::XML_SUCCESS)
      {
         collector.warn(std::format("could not parse {}: {}", relative_path, document.ErrorName()));
         continue;
      }

      // objects sit in object groups, and in groups of those, so the whole tree is walked in document order
      std::vector<const tinyxml2::XMLElement*> pending{document.RootElement()};
      while (!pending.empty())
      {
         const auto* element = pending.back();
         pending.pop_back();

         std::vector<const tinyxml2::XMLElement*> children;
         for (const auto* child = element->FirstChildElement(); child != nullptr; child = child->NextSiblingElement())
         {
            children.push_back(child);
         }
         pending.insert(pending.end(), children.rbegin(), children.rend());

         const auto* properties = (std::string_view{element->Name()} == "object") ? element->FirstChildElement("properties") : nullptr;
         if (properties == nullptr)
         {
            continue;
         }

         for (const auto* property = properties->FirstChildElement("property"); property != nullptr;
              property = property->NextSiblingElement("property"))
         {
            const std::string_view name{property->Attribute("name") != nullptr ? property->Attribute("name") : ""};
            if (!isDialogueItem(name) && !isInteractionHelpText(name))
            {
               continue;
            }

            const auto* value = property->Attribute("value");
            collector.add(
               stripWhitespace((value != nullptr) ? value : ""), originWithLine(relative_path, static_cast<size_t>(property->GetLineNum()))
            );
         }
      }
   }
}

/// \brief the names and descriptions of items, treasures and achievements
void extractFromJsonFiles(const std::filesystem::path& repository_root, SourceStringCollector& collector)
{
   for (const auto& source : json_sources)
   {
      const auto relative_path = std::string{source._relative_path};
      const auto text = readFile(repository_root / relative_path);
      if (!text.has_value())
      {
         continue;
      }

      OrderedJson document;
      try
      {
         document = OrderedJson::parse(*text);
      }
      catch (const nlohmann::json::exception& exception)
      {
         collector.warn(std::format("could not load {}: {}", relative_path, exception.what()));
         continue;
      }

      if (!document.is_object() && !document.is_array())
      {
         continue;
      }

      for (const auto& entry : document)
      {
         if (!entry.is_object())
         {
            continue;
         }

         for (const auto field : source._fields)
         {
            const auto value = entry.find(std::string{field});
            if ((value != entry.end()) && value->is_string())
            {
               collector.add(stripWhitespace(value->get<std::string>()), relative_path);
            }
         }
      }
   }
}
}  // namespace

ExtractionResult extractSourceStrings(const std::filesystem::path& repository_root)
{
   SourceStringCollector collector;
   extractFromSourceFiles(repository_root / "src", repository_root, collector);
   extractFromSourceFiles(repository_root / "data", repository_root, collector);
   extractFromStringTables(repository_root, collector);
   extractFromMapFiles(repository_root / "data", repository_root, collector);
   extractFromJsonFiles(repository_root, collector);
   return collector.takeResult();
}

MergeSummary mergeSourceStrings(LocaleFile& locale_file, const std::vector<SourceString>& source_strings, bool drop_stale_keys)
{
   const auto& existing = locale_file._content;
   MergeSummary summary;

   // sections such as the line break rules of a script are objects, not translations, and stay first
   auto merged = OrderedJson::object();
   for (const auto& [key, value] : existing.items())
   {
      if (!value.is_string())
      {
         merged[key] = value;
      }
   }

   const auto is_translation = [&existing](const std::string& key)
   {
      const auto found = existing.find(key);
      return (found != existing.end()) && found->is_string();
   };

   std::unordered_set<std::string> source_texts;
   for (const auto& source_string : source_strings)
   {
      source_texts.insert(source_string._text);
      if (is_translation(source_string._text))
      {
         merged[source_string._text] = existing.at(source_string._text);
      }
      else
      {
         merged[source_string._text] = "";
         summary._added_keys.push_back(source_string._text);
      }
   }

   for (const auto& [key, value] : existing.items())
   {
      if (!value.is_string() || source_texts.contains(key))
      {
         continue;
      }

      summary._stale_keys.push_back(key);
      if (!drop_stale_keys)
      {
         merged[key] = value;
      }
   }

   locale_file._content = std::move(merged);
   return summary;
}
