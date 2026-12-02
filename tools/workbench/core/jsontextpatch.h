#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "orderedjson.h"

/// \brief edits a json file's text in place, so saving a few changed values leaves the rest of
///        the file byte for byte as its author wrote it
///
/// the game's config files are hand written: some put a space before the colon, some keep a
/// record on one line, some end with a blank line. a plain dump would rewrite all of that and bury
/// a one value change in a whole file diff.

/// \brief one difference between two json documents
///
/// a missing old value means the key was added, a missing new value that it was removed. arrays
/// that changed length are reported as one change of the whole array, because their elements
/// cannot be paired up.
struct JsonChange
{
   std::string _pointer;
   std::optional<OrderedJson> _old_value;
   std::optional<OrderedJson> _new_value;
};

/// \brief the layout conventions of a json text, used when values have to be written anew
struct JsonTextFormat
{
   std::string _indent_unit = "    ";
   std::string _newline = "\n";
   std::string _trailing;  //!< whatever follows the root value, such as a final newline
};

/// \brief the json pointer of a member of an object, with '~' and '/' escaped
[[nodiscard]] std::string childPointer(std::string_view parent_pointer, std::string_view key);

/// \brief the json pointer of an element of an array
[[nodiscard]] std::string childPointer(std::string_view parent_pointer, std::size_t index);

/// \brief the pointer of the object or array holding the value; "" for a member of the root
[[nodiscard]] std::string parentPointer(std::string_view pointer);

/// \brief the unescaped key or index of the last step of a pointer
[[nodiscard]] std::string lastPointerToken(std::string_view pointer);

/// \brief the value a pointer names, or null when any step of it is missing
/// \details the engine's json release has neither contains() for pointers nor parent_pointer()
[[nodiscard]] const OrderedJson* findJsonValue(const OrderedJson& root, std::string_view pointer);
[[nodiscard]] OrderedJson* findJsonValue(OrderedJson& root, std::string_view pointer);

/// \brief every difference from before to after, in document order
[[nodiscard]] std::vector<JsonChange> diffJson(const OrderedJson& before, const OrderedJson& after);

/// \brief a short one line rendering of a value for change summaries; "(missing)" for no value
[[nodiscard]] std::string describeJsonValue(const std::optional<OrderedJson>& value);

/// \brief the indentation, newline style and trailing text of a json text
[[nodiscard]] JsonTextFormat detectJsonTextFormat(std::string_view text);

/// \brief the whole value written in the given format, for files that cannot be patched
[[nodiscard]] std::string formatJsonText(const OrderedJson& value, const JsonTextFormat& format);

/// \brief the original text with only the changed values rewritten and added keys appended to
///        their objects
/// \return nothing when the edit cannot be expressed as such a patch (a removed key, an added key
///         in an empty object) or the patched text would not parse back to the edited value
[[nodiscard]] std::optional<std::string>
patchJsonText(std::string_view original_text, const OrderedJson& original, const OrderedJson& edited);
