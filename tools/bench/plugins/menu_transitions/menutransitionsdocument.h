#pragma once

#include "orderedjson.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/// \brief the values of one transition; a missing value is not written, so the game takes it from
///        the default (or, in the default itself, from its built-in cut)
struct TransitionStyle
{
   std::optional<std::string> _effect;                 //!< cut, crossfade, fade_through_color, slide or wipe
   std::optional<float> _duration_s;                   //!< length in seconds
   std::optional<std::string> _easing;                 //!< linear, ease_in, ease_out or ease_in_out
   std::optional<std::string> _direction;              //!< left, right, up or down, for slide and wipe
   std::optional<std::string> _color;                  //!< #rrggbb or #rrggbbaa, for fade_through_color
   OrderedJson _other_values = OrderedJson::object();  //!< keys the editor does not know, written back unchanged
};

/// \brief one entry of the transitions list: the pair of screens it applies to and what it changes
struct TransitionRule
{
   std::string _from = "*";           //!< the screen that goes, or "*" for any
   std::string _to = "*";             //!< the screen that comes, or "*" for any
   TransitionStyle _style;            //!< the values this rule changes
   bool _follows_blank_line = false;  //!< the file has an empty line before the rule, grouping it with the next ones
};

/// \brief data/config/menu_transitions.json, see doc/menu_transitions.md
///
/// the file is hand written with one rule per line and empty lines between groups of rules; saving
/// writes it back in that layout, so an unchanged document saves to the same text.
class MenuTransitionsDocument
{
public:
   /// \brief reads a transitions file
   /// \return an error message, or nothing on success; the document is unchanged on failure
   [[nodiscard]] std::optional<std::string> load(const std::filesystem::path& path);

   /// \brief writes the document to the file it was loaded from
   /// \return an error message, or nothing on success
   [[nodiscard]] std::optional<std::string> save();

   /// \brief the file text of the document, in the layout of the loaded file
   [[nodiscard]] std::string toText() const;

   std::filesystem::path _path;         //!< the file the document was loaded from
   TransitionStyle _default;            //!< used for every switch no rule matches
   std::vector<TransitionRule> _rules;  //!< the rules in file order
   bool _is_modified = false;           //!< true when there are unsaved changes

private:
   std::string _indent_unit = "   ";  //!< one level of indentation of the loaded file
   std::string _newline = "\n";       //!< the line ending of the loaded file
   std::string _trailing = "\n";      //!< what follows the closing brace of the loaded file
};
