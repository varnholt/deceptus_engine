#include "jsontextpatch.h"

#include <algorithm>
#include <charconv>
#include <map>
#include <ranges>
#include <utility>

namespace
{

constexpr std::string_view whitespace = " \t\r\n";
constexpr std::size_t summary_length_limit = 60;
constexpr std::string_view summary_ellipsis = "...";

/// \brief where a value sits in the text, end exclusive
struct TextSpan
{
   std::size_t _begin = 0;
   std::size_t _end = 0;
};

/// \brief one replacement in the original text; an insertion has an empty span
struct TextEdit
{
   std::size_t _begin = 0;
   std::size_t _end = 0;
   std::string _text;
};

/// \brief records the span of every value by its json pointer
///
/// the text has already been parsed by nlohmann, so the scanner can trust its structure and only
/// has to find where each value starts and ends.
class SpanScanner
{
public:
   explicit SpanScanner(std::string_view text) : _text(text)
   {
   }

   [[nodiscard]] std::map<std::string, TextSpan> scan()
   {
      scanValue("");
      return std::move(_spans);
   }

private:
   void skipWhitespace()
   {
      while ((_position < _text.size()) && (whitespace.find(_text[_position]) != std::string_view::npos))
      {
         ++_position;
      }
   }

   /// \brief reads a string token and returns its content with the common escapes resolved
   std::string readString()
   {
      std::string content;
      ++_position;
      while ((_position < _text.size()) && (_text[_position] != '"'))
      {
         if ((_text[_position] == '\\') && ((_position + 1) < _text.size()))
         {
            ++_position;
         }
         content += _text[_position];
         ++_position;
      }
      ++_position;
      return content;
   }

   void scanValue(const std::string& pointer)
   {
      skipWhitespace();
      const auto begin = _position;
      const auto opening = _text[_position];
      if (opening == '{')
      {
         scanObject(pointer);
      }
      else if (opening == '[')
      {
         scanArray(pointer);
      }
      else if (opening == '"')
      {
         readString();
      }
      else
      {
         constexpr std::string_view literal_end = ",}] \t\r\n";
         while ((_position < _text.size()) && (literal_end.find(_text[_position]) == std::string_view::npos))
         {
            ++_position;
         }
      }

      _spans[pointer] = TextSpan{begin, _position};
   }

   void scanObject(const std::string& pointer)
   {
      ++_position;
      skipWhitespace();
      while ((_position < _text.size()) && (_text[_position] != '}'))
      {
         const auto key = readString();
         skipWhitespace();
         ++_position;  // the colon
         scanValue(childPointer(pointer, key));
         skipWhitespace();
         if (_text[_position] == ',')
         {
            ++_position;
            skipWhitespace();
         }
      }
      ++_position;
   }

   void scanArray(const std::string& pointer)
   {
      ++_position;
      skipWhitespace();
      std::size_t index = 0;
      while ((_position < _text.size()) && (_text[_position] != ']'))
      {
         scanValue(childPointer(pointer, index));
         ++index;
         skipWhitespace();
         if (_text[_position] == ',')
         {
            ++_position;
            skipWhitespace();
         }
      }
      ++_position;
   }

   std::string_view _text;
   std::size_t _position = 0;
   std::map<std::string, TextSpan> _spans;
};

void diffJsonInto(const OrderedJson& before, const OrderedJson& after, const std::string& pointer, std::vector<JsonChange>& changes)
{
   if (before == after)
   {
      return;
   }

   if (before.is_object() && after.is_object())
   {
      for (const auto& [key, value] : before.items())
      {
         const auto child = childPointer(pointer, key);
         if (after.count(key) > 0)
         {
            diffJsonInto(value, after.at(key), child, changes);
         }
         else
         {
            changes.push_back(JsonChange{child, value, std::nullopt});
         }
      }

      for (const auto& [key, value] : after.items())
      {
         if (before.count(key) == 0)
         {
            changes.push_back(JsonChange{childPointer(pointer, key), std::nullopt, value});
         }
      }
      return;
   }

   if (before.is_array() && after.is_array() && (before.size() == after.size()))
   {
      for (std::size_t index = 0; index < before.size(); ++index)
      {
         diffJsonInto(before.at(index), after.at(index), childPointer(pointer, index), changes);
      }
      return;
   }

   changes.push_back(JsonChange{pointer, before, after});
}

std::string unescapePointerToken(std::string_view token)
{
   std::string text;
   for (std::size_t index = 0; index < token.size(); ++index)
   {
      if ((token[index] == '~') && ((index + 1) < token.size()))
      {
         ++index;
         text += (token[index] == '1') ? '/' : '~';
      }
      else
      {
         text += token[index];
      }
   }
   return text;
}

/// \brief the whitespace a line starts with, for the line the given offset is on
std::string lineIndentAt(std::string_view text, std::size_t offset)
{
   const auto line_start = text.rfind('\n', (offset == 0) ? 0 : (offset - 1));
   const auto first = (line_start == std::string_view::npos) ? 0 : (line_start + 1);
   auto last = first;
   while ((last < text.size()) && ((text[last] == ' ') || (text[last] == '\t')))
   {
      ++last;
   }
   return std::string{text.substr(first, last - first)};
}

/// \brief a value on one line, in the spacing hand written one line records use
std::string formatOnOneLine(const OrderedJson& value)
{
   if (value.is_object())
   {
      if (value.empty())
      {
         return "{}";
      }

      std::string text = "{ ";
      auto is_first = true;
      for (const auto& [key, member] : value.items())
      {
         text += is_first ? "" : ", ";
         text += OrderedJson(key).dump() + ": " + formatOnOneLine(member);
         is_first = false;
      }
      return text + " }";
   }

   if (value.is_array())
   {
      std::string text = "[";
      auto is_first = true;
      for (const auto& element : value)
      {
         text += is_first ? "" : ", ";
         text += formatOnOneLine(element);
         is_first = false;
      }
      return text + "]";
   }

   return value.dump();
}

/// \brief a value written where another one was, keeping the old value's one or many line shape
std::string formatInPlace(const OrderedJson& value, bool is_multi_line, const std::string& line_indent, const JsonTextFormat& format)
{
   if (!is_multi_line || value.is_primitive() || value.empty())
   {
      return formatOnOneLine(value);
   }

   const auto indent_width = static_cast<int>(format._indent_unit.size());
   const auto indent_character = format._indent_unit.empty() ? ' ' : format._indent_unit.front();
   const auto dumped = value.dump(indent_width, indent_character);

   std::string text;
   for (const auto character : dumped)
   {
      if (character == '\n')
      {
         text += format._newline + line_indent;
      }
      else
      {
         text += character;
      }
   }
   return text;
}

/// \brief whether a non-empty array kept every element on a line of its own, like the rule list
///        of menu_transitions.json, a style worth keeping when records are added or removed
bool hasOneLineElements(
   const OrderedJson& array,
   const std::string& pointer,
   std::string_view text,
   const std::map<std::string, TextSpan>& spans
)
{
   if (!array.is_array() || array.empty())
   {
      return false;
   }

   for (std::size_t index = 0; index < array.size(); ++index)
   {
      const auto span = spans.at(childPointer(pointer, index));
      if (text.substr(span._begin, span._end - span._begin).find('\n') != std::string_view::npos)
      {
         return false;
      }
   }
   return true;
}

std::string formatArrayOfOneLiners(const OrderedJson& array, const std::string& line_indent, const JsonTextFormat& format)
{
   if (array.empty())
   {
      return "[]";
   }

   std::string text = "[";
   auto is_first = true;
   for (const auto& element : array)
   {
      text += is_first ? "" : ",";
      text += format._newline + line_indent + format._indent_unit + formatOnOneLine(element);
      is_first = false;
   }
   return text + format._newline + line_indent + "]";
}

std::optional<TextEdit>
editForChange(const JsonChange& change, std::string_view text, const std::map<std::string, TextSpan>& spans, const JsonTextFormat& format)
{
   if (!change._new_value.has_value())
   {
      return std::nullopt;
   }

   if (change._old_value.has_value())
   {
      const auto span = spans.at(change._pointer);
      const auto old_text = text.substr(span._begin, span._end - span._begin);
      const auto is_multi_line = (old_text.find('\n') != std::string_view::npos);
      const auto line_indent = lineIndentAt(text, span._begin);
      if (is_multi_line && change._new_value->is_array() && hasOneLineElements(*change._old_value, change._pointer, text, spans))
      {
         return TextEdit{span._begin, span._end, formatArrayOfOneLiners(*change._new_value, line_indent, format)};
      }
      return TextEdit{span._begin, span._end, formatInPlace(*change._new_value, is_multi_line, line_indent, format)};
   }

   const auto parent = spans.find(parentPointer(change._pointer));
   if ((parent == spans.end()) || (text[parent->second._begin] != '{'))
   {
      return std::nullopt;
   }

   const auto closing = parent->second._end - 1;
   const auto last_member_end = text.find_last_not_of(whitespace, closing - 1);
   if (text[last_member_end] == '{')
   {
      return std::nullopt;
   }

   const auto key_text = OrderedJson(lastPointerToken(change._pointer)).dump();
   const auto is_object_on_one_line =
      (text.substr(parent->second._begin, closing - parent->second._begin).find('\n') == std::string_view::npos);
   if (is_object_on_one_line)
   {
      return TextEdit{last_member_end + 1, last_member_end + 1, ", " + key_text + ": " + formatOnOneLine(*change._new_value)};
   }

   const auto member_indent = lineIndentAt(text, last_member_end);
   const auto value_text = formatInPlace(*change._new_value, true, member_indent, format);
   return TextEdit{last_member_end + 1, last_member_end + 1, "," + format._newline + member_indent + key_text + ": " + value_text};
}

}  // namespace

std::string childPointer(std::string_view parent_pointer, std::string_view key)
{
   std::string pointer{parent_pointer};
   pointer += '/';
   for (const auto character : key)
   {
      if (character == '~')
      {
         pointer += "~0";
      }
      else if (character == '/')
      {
         pointer += "~1";
      }
      else
      {
         pointer += character;
      }
   }
   return pointer;
}

std::string childPointer(std::string_view parent_pointer, std::size_t index)
{
   return std::string{parent_pointer} + "/" + std::to_string(index);
}

std::string parentPointer(std::string_view pointer)
{
   const auto last_separator = pointer.rfind('/');
   return (last_separator == std::string_view::npos) ? std::string{} : std::string{pointer.substr(0, last_separator)};
}

std::string lastPointerToken(std::string_view pointer)
{
   const auto last_separator = pointer.rfind('/');
   return (last_separator == std::string_view::npos) ? std::string{} : unescapePointerToken(pointer.substr(last_separator + 1));
}

const OrderedJson* findJsonValue(const OrderedJson& root, std::string_view pointer)
{
   const auto* node = &root;
   auto remaining = pointer;
   while (!remaining.empty())
   {
      remaining.remove_prefix(1);  // the separator
      const auto token_end = std::min(remaining.find('/'), remaining.size());
      const auto token = unescapePointerToken(remaining.substr(0, token_end));
      remaining.remove_prefix(token_end);

      if (node->is_object())
      {
         const auto member = node->find(token);
         if (member == node->end())
         {
            return nullptr;
         }
         node = &*member;
      }
      else if (node->is_array())
      {
         std::size_t index = 0;
         const auto [end, error] = std::from_chars(token.data(), token.data() + token.size(), index);
         if ((error != std::errc{}) || (end != (token.data() + token.size())) || (index >= node->size()))
         {
            return nullptr;
         }
         node = &(*node)[index];
      }
      else
      {
         return nullptr;
      }
   }
   return node;
}

OrderedJson* findJsonValue(OrderedJson& root, std::string_view pointer)
{
   return const_cast<OrderedJson*>(findJsonValue(std::as_const(root), pointer));
}

std::vector<JsonChange> diffJson(const OrderedJson& before, const OrderedJson& after)
{
   std::vector<JsonChange> changes;
   diffJsonInto(before, after, "", changes);
   return changes;
}

std::string describeJsonValue(const std::optional<OrderedJson>& value)
{
   if (!value.has_value())
   {
      return "(missing)";
   }

   auto text = formatOnOneLine(*value);
   if (text.size() > summary_length_limit)
   {
      text = text.substr(0, summary_length_limit - summary_ellipsis.size()) + std::string{summary_ellipsis};
   }
   return text;
}

JsonTextFormat detectJsonTextFormat(std::string_view text)
{
   JsonTextFormat format;
   format._newline = (text.find("\r\n") != std::string_view::npos) ? "\r\n" : "\n";

   const auto first_line_end = text.find('\n');
   if (first_line_end != std::string_view::npos)
   {
      const auto indent = lineIndentAt(text, first_line_end + 1);
      if (!indent.empty())
      {
         format._indent_unit = indent;
      }
   }

   const auto root_end = text.find_last_not_of(whitespace);
   format._trailing = (root_end == std::string_view::npos) ? std::string{} : std::string{text.substr(root_end + 1)};
   return format;
}

std::string formatJsonText(const OrderedJson& value, const JsonTextFormat& format)
{
   return formatInPlace(value, true, "", format) + format._trailing;
}

std::optional<std::string> patchJsonText(std::string_view original_text, const OrderedJson& original, const OrderedJson& edited)
{
   const auto spans = SpanScanner{original_text}.scan();
   const auto format = detectJsonTextFormat(original_text);

   // insertions at the same place have to land in diff order, so they are applied last first
   std::vector<TextEdit> edits;
   for (const auto& change : diffJson(original, edited) | std::views::reverse)
   {
      auto edit = editForChange(change, original_text, spans, format);
      if (!edit.has_value())
      {
         return std::nullopt;
      }
      edits.push_back(std::move(*edit));
   }

   std::ranges::stable_sort(edits, std::ranges::greater{}, &TextEdit::_begin);

   std::string text{original_text};
   for (const auto& edit : edits)
   {
      text.replace(edit._begin, edit._end - edit._begin, edit._text);
   }

   const auto reparsed = OrderedJson::parse(text, nullptr, false);
   if (reparsed.is_discarded() || (reparsed != edited))
   {
      return std::nullopt;
   }
   return text;
}
