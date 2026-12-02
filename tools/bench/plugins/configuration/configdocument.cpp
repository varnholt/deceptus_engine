#include "configdocument.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <fstream>
#include <ranges>
#include <sstream>
#include <system_error>

namespace
{

constexpr std::size_t short_hex_colour_length = 7;  // #rrggbb
constexpr std::size_t long_hex_colour_length = 9;   // #rrggbbaa

using JsonPointer = OrderedJson::json_pointer;

std::optional<std::string> readFile(const std::filesystem::path& path)
{
   std::ifstream stream(path, std::ios::binary);
   if (!stream)
   {
      return std::nullopt;
   }

   std::ostringstream content;
   content << stream.rdbuf();
   return content.str();
}

std::optional<std::filesystem::file_time_type> writeTimeOf(const std::filesystem::path& path)
{
   std::error_code error;
   const auto write_time = std::filesystem::last_write_time(path, error);
   if (error)
   {
      return std::nullopt;
   }
   return write_time;
}

std::string formatNumber(double value)
{
   return std::format("{:g}", value);
}

std::optional<std::string> checkRange(const ConfigField& field, double value)
{
   if (field._minimum.has_value())
   {
      const auto is_too_small = field._is_minimum_exclusive ? (value <= *field._minimum) : (value < *field._minimum);
      if (is_too_small)
      {
         return std::format("must be {} {}", field._is_minimum_exclusive ? "above" : "at least", formatNumber(*field._minimum));
      }
   }

   if (field._maximum.has_value())
   {
      const auto is_too_large = field._is_maximum_exclusive ? (value >= *field._maximum) : (value > *field._maximum);
      if (is_too_large)
      {
         return std::format("must be {} {}", field._is_maximum_exclusive ? "below" : "at most", formatNumber(*field._maximum));
      }
   }

   return std::nullopt;
}

bool isHexColour(const std::string& text)
{
   const auto has_valid_length = (text.size() == short_hex_colour_length) || (text.size() == long_hex_colour_length);
   if (!has_valid_length || (text.front() != '#'))
   {
      return false;
   }
   return std::ranges::all_of(text.substr(1), [](unsigned char character) { return std::isxdigit(character) != 0; });
}

bool isWholeNumber(const OrderedJson& value)
{
   return value.is_number_integer() || (value.is_number_float() && (std::trunc(value.get<double>()) == value.get<double>()));
}

std::optional<std::string> checkNumberArray(const ConfigField& field, const OrderedJson& value)
{
   if (!value.is_array() || (value.size() != field._count))
   {
      return std::format("must be an array of {} numbers", field._count);
   }

   for (const auto& element : value)
   {
      if (!element.is_number() || (field._is_integer_array && !isWholeNumber(element)))
      {
         return std::format("must hold {} only", field._is_integer_array ? "whole numbers" : "numbers");
      }

      if (auto range_problem = checkRange(field, element.get<double>()))
      {
         return std::format("every element {}", *range_problem);
      }
   }
   return std::nullopt;
}

/// \brief what is wrong with a value present in the file, if anything
std::optional<std::string> checkFieldValue(const ConfigField& field, const OrderedJson& value)
{
   switch (field._type)
   {
      case ConfigFieldType::Bool:
         return value.is_boolean() ? std::nullopt : std::optional<std::string>{"must be true or false"};
      case ConfigFieldType::Int:
         if (!value.is_number())
         {
            return "must be a whole number";
         }
         if (!isWholeNumber(value))
         {
            return "is not a whole number; the game cuts off the fraction";
         }
         return checkRange(field, value.get<double>());
      case ConfigFieldType::Float:
         return value.is_number() ? checkRange(field, value.get<double>()) : std::optional<std::string>{"must be a number"};
      case ConfigFieldType::String:
         return value.is_string() ? std::nullopt : std::optional<std::string>{"must be text"};
      case ConfigFieldType::Choice:
         if (!value.is_string() || !std::ranges::contains(field._choices, value.get<std::string>()))
         {
            return "is not one of the documented names";
         }
         return std::nullopt;
      case ConfigFieldType::HexColour:
         return (value.is_string() && isHexColour(value.get<std::string>())) ? std::nullopt
                                                                             : std::optional<std::string>{"must be #rrggbb or #rrggbbaa"};
      case ConfigFieldType::NumberArray:
         return checkNumberArray(field, value);
      case ConfigFieldType::StringArray:
         if (!value.is_array() || !std::ranges::all_of(value, [](const OrderedJson& element) { return element.is_string(); }))
         {
            return "must be an array of text";
         }
         return std::nullopt;
      case ConfigFieldType::Json:
         return std::nullopt;
   }
   return std::nullopt;
}

/// \brief the value a new record starts with for a required field without a default
OrderedJson emptyValueOf(const ConfigField& field)
{
   switch (field._type)
   {
      case ConfigFieldType::Bool:
         return false;
      case ConfigFieldType::Int:
      case ConfigFieldType::Float:
         return field._minimum.value_or(0.0);
      case ConfigFieldType::Choice:
         return field._choices.empty() ? std::string{} : field._choices.front();
      case ConfigFieldType::NumberArray:
         return OrderedJson(std::vector<double>(field._count, 0.0));
      case ConfigFieldType::StringArray:
         return OrderedJson::array();
      case ConfigFieldType::Json:
         return OrderedJson::object();
      case ConfigFieldType::String:
      case ConfigFieldType::HexColour:
         return std::string{};
   }
   return {};
}

bool isPresentIn(const OrderedJson& json, std::string_view key)
{
   return findJsonValue(json, key) != nullptr;
}

/// \brief the fields of one object level: the file's plain fields at its root, or a record list's
///        fields within one record
struct FieldScope
{
   const std::vector<ConfigField>* _fields = nullptr;
   const std::vector<ConfigRecordList>* _record_lists = nullptr;
};

bool isDocumentedParent(const FieldScope& scope, const std::string& relative_key)
{
   const auto prefix = relative_key + "/";
   const auto starts_a_key = [&prefix](const std::string& key) { return key.starts_with(prefix); };
   if (std::ranges::any_of(*scope._fields, starts_a_key, &ConfigField::_key))
   {
      return true;
   }
   return (scope._record_lists != nullptr) && std::ranges::any_of(*scope._record_lists, starts_a_key, &ConfigRecordList::_key);
}

void collectUndocumented(
   const OrderedJson& node,
   const std::string& base,
   const std::string& relative_key,
   const FieldScope& scope,
   std::vector<std::string>& keys
);

void collectUndocumentedRecords(
   const OrderedJson& array,
   const std::string& pointer,
   const ConfigRecordList& list,
   std::vector<std::string>& keys
)
{
   if (!array.is_array())
   {
      return;
   }

   const FieldScope record_scope{&list._fields, nullptr};
   for (std::size_t index = 0; index < array.size(); ++index)
   {
      collectUndocumented(array.at(index), childPointer(pointer, index), "", record_scope, keys);
   }
}

void collectUndocumented(
   const OrderedJson& node,
   const std::string& base,
   const std::string& relative_key,
   const FieldScope& scope,
   std::vector<std::string>& keys
)
{
   if (!node.is_object())
   {
      return;
   }

   for (const auto& [name, member] : node.items())
   {
      const auto member_key = childPointer(relative_key, name);
      if (std::ranges::contains(*scope._fields, member_key, &ConfigField::_key))
      {
         continue;
      }

      if (scope._record_lists != nullptr)
      {
         const auto list = std::ranges::find(*scope._record_lists, member_key, &ConfigRecordList::_key);
         if (list != scope._record_lists->end())
         {
            collectUndocumentedRecords(member, base + member_key, *list, keys);
            continue;
         }
      }

      if (isDocumentedParent(scope, member_key))
      {
         collectUndocumented(member, base, member_key, scope, keys);
         continue;
      }

      keys.push_back(base + member_key);
   }
}

}  // namespace

ConfigDocument::ConfigDocument(const ConfigFileSchema& schema, std::filesystem::path path) : _schema(&schema), _path(std::move(path))
{
}

const ConfigFileSchema& ConfigDocument::schema() const
{
   return *_schema;
}

const std::filesystem::path& ConfigDocument::path() const
{
   return _path;
}

bool ConfigDocument::load()
{
   _is_loaded = false;
   const auto text = readFile(_path);
   if (!text.has_value())
   {
      _error_text = std::format("cannot read {}", _path.string());
      return false;
   }

   auto parsed = OrderedJson::parse(*text, nullptr, false);
   if (parsed.is_discarded())
   {
      _error_text = std::format("{} is not valid json", _path.string());
      return false;
   }

   _json = parsed;
   _saved_json = std::move(parsed);
   rememberSavedState(*text);
   _is_loaded = true;
   _error_text.clear();
   return true;
}

bool ConfigDocument::isLoaded() const
{
   return _is_loaded;
}

const std::string& ConfigDocument::errorText() const
{
   return _error_text;
}

bool ConfigDocument::hasChangedOnDisk() const
{
   return writeTimeOf(_path) != _saved_write_time;
}

const OrderedJson& ConfigDocument::json() const
{
   return _json;
}

bool ConfigDocument::isPresent(std::string_view key) const
{
   return isPresentIn(_json, key);
}

OrderedJson ConfigDocument::value(const ConfigField& field, std::string_view key) const
{
   if (isPresent(key))
   {
      return *findJsonValue(_json, key);
   }
   return field._default;
}

void ConfigDocument::setValue(std::string_view key, const OrderedJson& value)
{
   _json[JsonPointer(std::string{key})] = value;
}

void ConfigDocument::removeValue(std::string_view key)
{
   auto* parent = findJsonValue(_json, parentPointer(key));
   if ((parent != nullptr) && parent->is_object())
   {
      parent->erase(lastPointerToken(key));
   }
}

std::size_t ConfigDocument::recordCount(const ConfigRecordList& list) const
{
   if (!isPresent(list._key))
   {
      return 0;
   }

   const auto& records = *findJsonValue(_json, list._key);
   return records.is_array() ? records.size() : 0;
}

std::string ConfigDocument::recordKey(const ConfigRecordList& list, std::size_t index) const
{
   return childPointer(list._key, index);
}

std::string ConfigDocument::recordFieldKey(const ConfigRecordList& list, std::size_t index, const ConfigField& field) const
{
   return recordKey(list, index) + field._key;
}

std::string ConfigDocument::recordTitle(const ConfigRecordList& list, std::size_t index) const
{
   const auto title_key = recordKey(list, index) + list._record_title_key;
   if (!list._record_title_key.empty() && isPresent(title_key))
   {
      const auto& title = *findJsonValue(_json, title_key);
      if (title.is_string() && !title.get<std::string>().empty())
      {
         return title.get<std::string>();
      }
   }
   return std::format("#{}", index + 1);
}

void ConfigDocument::addRecord(const ConfigRecordList& list)
{
   auto record = OrderedJson::object();
   for (const auto& field : list._fields)
   {
      if (field._is_required)
      {
         record[JsonPointer(field._key)] = field._default.is_null() ? emptyValueOf(field) : field._default;
      }
   }

   if (!isPresent(list._key) || !findJsonValue(_json, list._key)->is_array())
   {
      setValue(list._key, OrderedJson::array());
   }
   findJsonValue(_json, list._key)->push_back(std::move(record));
}

void ConfigDocument::removeRecord(const ConfigRecordList& list, std::size_t index)
{
   if (index >= recordCount(list))
   {
      return;
   }
   findJsonValue(_json, list._key)->erase(index);
}

void ConfigDocument::moveRecord(const ConfigRecordList& list, std::size_t from_index, std::size_t to_index)
{
   const auto count = recordCount(list);
   if ((from_index >= count) || (to_index >= count) || (from_index == to_index))
   {
      return;
   }

   auto& records = *findJsonValue(_json, list._key);
   auto record = records.at(from_index);
   records.erase(from_index);
   records.insert(records.begin() + static_cast<std::ptrdiff_t>(to_index), std::move(record));
}

std::vector<std::string> ConfigDocument::undocumentedKeys() const
{
   std::vector<std::string> keys;
   const auto root_list = std::ranges::find(_schema->_record_lists, std::string{}, &ConfigRecordList::_key);
   if (root_list != _schema->_record_lists.end())
   {
      collectUndocumentedRecords(_json, "", *root_list, keys);
      return keys;
   }

   collectUndocumented(_json, "", "", FieldScope{&_schema->_fields, &_schema->_record_lists}, keys);
   return keys;
}

std::vector<std::string> ConfigDocument::missingKeys() const
{
   std::vector<std::string> keys;
   for (const auto& field : _schema->_fields)
   {
      if (!isPresent(field._key))
      {
         keys.push_back(field._key);
      }
   }

   for (const auto& list : _schema->_record_lists)
   {
      for (std::size_t index = 0; index < recordCount(list); ++index)
      {
         for (const auto& field : list._fields)
         {
            const auto key = recordFieldKey(list, index, field);
            if (!isPresent(key))
            {
               keys.push_back(key);
            }
         }
      }
   }
   return keys;
}

std::vector<ConfigProblem> ConfigDocument::problems() const
{
   std::vector<ConfigProblem> found;
   const auto check = [this, &found](const ConfigField& field, const std::string& key)
   {
      if (!isPresent(key))
      {
         if (field._is_required)
         {
            found.push_back(ConfigProblem{key, "is required but missing"});
         }
         return;
      }

      if (auto problem = checkFieldValue(field, *findJsonValue(_json, key)))
      {
         found.push_back(ConfigProblem{key, std::move(*problem)});
      }
   };

   for (const auto& field : _schema->_fields)
   {
      check(field, field._key);
   }

   for (const auto& list : _schema->_record_lists)
   {
      if (isPresent(list._key) && !findJsonValue(_json, list._key)->is_array())
      {
         found.push_back(ConfigProblem{list._key, "must be an array"});
         continue;
      }

      for (std::size_t index = 0; index < recordCount(list); ++index)
      {
         for (const auto& field : list._fields)
         {
            check(field, recordFieldKey(list, index, field));
         }
      }
   }
   return found;
}

bool ConfigDocument::isValid() const
{
   return problems().empty();
}

bool ConfigDocument::isModified() const
{
   return _json != _saved_json;
}

std::vector<JsonChange> ConfigDocument::changes() const
{
   return diffJson(_saved_json, _json);
}

std::string ConfigDocument::serialized() const
{
   if (!isModified())
   {
      return _saved_text;
   }

   if (auto patched = patchJsonText(_saved_text, _saved_json, _json))
   {
      return std::move(*patched);
   }
   return formatJsonText(_json, detectJsonTextFormat(_saved_text));
}

bool ConfigDocument::save()
{
   if (!isModified())
   {
      return true;
   }

   auto text = serialized();
   {
      std::ofstream stream(_path, std::ios::binary | std::ios::trunc);
      stream << text;
      if (!stream)
      {
         _error_text = std::format("cannot write {}", _path.string());
         return false;
      }
   }

   _saved_json = _json;
   rememberSavedState(std::move(text));
   _error_text.clear();
   return true;
}

void ConfigDocument::rememberSavedState(std::string text)
{
   _saved_text = std::move(text);
   _saved_write_time = writeTimeOf(_path);
}

const ConfigProblem* findConfigProblem(const std::vector<ConfigProblem>& problems, std::string_view key)
{
   const auto problem = std::ranges::find(problems, key, &ConfigProblem::_key);
   return (problem == problems.end()) ? nullptr : &*problem;
}
