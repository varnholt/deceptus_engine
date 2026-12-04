#include "menutransitionsdocument.h"

#include "jsontextpatch.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string_view>

namespace
{

constexpr auto default_key = "default";
constexpr auto transitions_key = "transitions";
constexpr auto from_key = "from";
constexpr auto to_key = "to";
constexpr auto effect_key = "effect";
constexpr auto duration_key = "duration_s";
constexpr auto easing_key = "easing";
constexpr auto direction_key = "direction";
constexpr auto color_key = "color";

//! a rule follows an empty line when at least two line breaks separate it from what comes before
constexpr auto line_breaks_around_empty_line = 2;

std::optional<std::string> readText(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return std::nullopt;
   }

   std::ostringstream text;
   text << file.rdbuf();
   return text.str();
}

/// \brief reads the values of a default or a rule; keys in skipped_keys are read by the caller
TransitionStyle readStyle(const OrderedJson& object, const std::vector<std::string_view>& skipped_keys)
{
   TransitionStyle style;
   for (const auto& [key, value] : object.items())
   {
      if (std::ranges::find(skipped_keys, key) != skipped_keys.end())
      {
         continue;
      }

      if (key == effect_key)
      {
         style._effect = value.get<std::string>();
      }
      else if (key == duration_key)
      {
         style._duration_s = value.get<float>();
      }
      else if (key == easing_key)
      {
         style._easing = value.get<std::string>();
      }
      else if (key == direction_key)
      {
         style._direction = value.get<std::string>();
      }
      else if (key == color_key)
      {
         style._color = value.get<std::string>();
      }
      else
      {
         style._other_values[key] = value;
      }
   }
   return style;
}

/// \brief for every element of the transitions array, whether an empty line comes before it
///
/// the json parser drops whitespace, so the grouping of the rules is read from the text itself.
std::vector<bool> findRulesFollowingBlankLines(std::string_view text)
{
   std::vector<bool> follows_blank_line;

   const auto key_position = text.find(std::format("\"{}\"", transitions_key));
   if (key_position == std::string_view::npos)
   {
      return follows_blank_line;
   }

   const auto array_begin = text.find('[', key_position);
   if (array_begin == std::string_view::npos)
   {
      return follows_blank_line;
   }

   auto nesting_depth = 0;
   auto is_in_string = false;
   auto is_escaped = false;
   auto line_breaks_since_element = 0;

   for (auto position = array_begin + 1; position < text.size(); ++position)
   {
      const auto character = text[position];

      if (is_in_string)
      {
         if (is_escaped)
         {
            is_escaped = false;
         }
         else if (character == '\\')
         {
            is_escaped = true;
         }
         else if (character == '"')
         {
            is_in_string = false;
         }
         continue;
      }

      if (character == '"')
      {
         is_in_string = true;
      }
      else if ((character == '{') || (character == '['))
      {
         if (nesting_depth == 0)
         {
            follows_blank_line.push_back(line_breaks_since_element >= line_breaks_around_empty_line);
         }
         ++nesting_depth;
      }
      else if ((character == '}') || (character == ']'))
      {
         if (nesting_depth == 0)
         {
            break;
         }
         --nesting_depth;
         line_breaks_since_element = 0;
      }
      else if ((character == '\n') && (nesting_depth == 0))
      {
         ++line_breaks_since_element;
      }
   }

   return follows_blank_line;
}

std::string formatMember(std::string_view key, const OrderedJson& value)
{
   return std::format("\"{}\": {}", key, value.dump());
}

/// \brief the members of a style in the order the hand written file uses
std::vector<std::string> formatStyleMembers(const TransitionStyle& style)
{
   std::vector<std::string> members;
   if (style._effect.has_value())
   {
      members.push_back(formatMember(effect_key, *style._effect));
   }
   if (style._direction.has_value())
   {
      members.push_back(formatMember(direction_key, *style._direction));
   }
   if (style._color.has_value())
   {
      members.push_back(formatMember(color_key, *style._color));
   }
   if (style._duration_s.has_value())
   {
      // the shortest text that reads back as the same float, so 0.3 stays 0.3
      members.push_back(std::format("\"{}\": {}", duration_key, *style._duration_s));
   }
   if (style._easing.has_value())
   {
      members.push_back(formatMember(easing_key, *style._easing));
   }
   for (const auto& [key, value] : style._other_values.items())
   {
      members.push_back(formatMember(key, value));
   }
   return members;
}

/// \brief an object on one line, as "{ "a": 1, "b": 2 }"
std::string formatObjectLine(const std::vector<std::string>& members)
{
   if (members.empty())
   {
      return "{}";
   }

   std::string line = "{ ";
   for (auto member = members.begin(); member != members.end(); ++member)
   {
      if (member != members.begin())
      {
         line += ", ";
      }
      line += *member;
   }
   return line + " }";
}

std::string formatRule(const TransitionRule& rule)
{
   std::vector<std::string> members{formatMember(from_key, rule._from), formatMember(to_key, rule._to)};
   std::ranges::move(formatStyleMembers(rule._style), std::back_inserter(members));
   return formatObjectLine(members);
}

}  // namespace

std::optional<std::string> MenuTransitionsDocument::load(const std::filesystem::path& path)
{
   const auto text = readText(path);
   if (!text.has_value())
   {
      return std::format("Could not read {}.", path.string());
   }

   TransitionStyle default_style;
   std::vector<TransitionRule> rules;

   try
   {
      const auto root = OrderedJson::parse(*text);

      if (root.count(default_key) > 0)
      {
         default_style = readStyle(root.at(default_key), {});
      }

      if (root.count(transitions_key) > 0)
      {
         const auto follows_blank_line = findRulesFollowingBlankLines(*text);
         for (const auto& entry : root.at(transitions_key))
         {
            TransitionRule rule;
            rule._from = entry.value(from_key, std::string{"*"});
            rule._to = entry.value(to_key, std::string{"*"});
            rule._style = readStyle(entry, {from_key, to_key});
            rule._follows_blank_line = (rules.size() < follows_blank_line.size()) && follows_blank_line[rules.size()];
            rules.push_back(std::move(rule));
         }
      }
   }
   catch (const std::exception& exception)
   {
      return std::format("Could not read {}: {}", path.string(), exception.what());
   }

   const auto format = detectJsonTextFormat(*text);
   _indent_unit = format._indent_unit;
   _newline = format._newline;
   _trailing = format._trailing;

   _path = path;
   _default = std::move(default_style);
   _rules = std::move(rules);
   _is_modified = false;
   return std::nullopt;
}

std::optional<std::string> MenuTransitionsDocument::save()
{
   std::ofstream file(_path, std::ios::binary);
   if (!file)
   {
      return std::format("Could not write {}.", _path.string());
   }

   file << toText();
   if (!file)
   {
      return std::format("Could not write {}.", _path.string());
   }

   _is_modified = false;
   return std::nullopt;
}

std::string MenuTransitionsDocument::toText() const
{
   const auto& indent = _indent_unit;
   const auto rule_indent = _indent_unit + _indent_unit;

   std::string text = "{" + _newline;
   text += std::format("{}\"{}\": {},{}", indent, default_key, formatObjectLine(formatStyleMembers(_default)), _newline);

   if (_rules.empty())
   {
      text += std::format("{}\"{}\": []{}", indent, transitions_key, _newline);
   }
   else
   {
      text += std::format("{}\"{}\": [{}", indent, transitions_key, _newline);
      for (auto rule = _rules.begin(); rule != _rules.end(); ++rule)
      {
         if (rule != _rules.begin())
         {
            text += "," + _newline;
         }
         if (rule->_follows_blank_line)
         {
            text += _newline;
         }
         text += rule_indent + formatRule(*rule);
      }
      text += _newline + indent + "]" + _newline;
   }

   return text + "}" + _trailing;
}
