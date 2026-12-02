#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "orderedjson.h"

/// \brief what kind of json value a documented key holds, which decides the row that edits it
enum class ConfigFieldType
{
   Bool,
   Int,
   Float,
   String,
   Choice,       //!< a string out of a fixed list, edited with a combo box
   HexColour,    //!< a string such as "#rrggbb" or "#rrggbbaa"
   NumberArray,  //!< a fixed number of numbers, such as a size or an rgb triple
   StringArray,  //!< a list of strings of any length, such as sample file names
   Json,         //!< a nested value the schema does not break down further, edited as json text;
                 //!< its content is never reported as undocumented
};

/// \brief one documented key of a configuration file, written down from doc/configuration
///
/// the key is a json pointer relative to the object the field belongs to: the file's root for
/// plain fields, one record for the fields of a record list. ranges are inclusive unless marked
/// exclusive, because the docs state "> 0" as often as "0 to 1".
struct ConfigField
{
   std::string _key;
   ConfigFieldType _type = ConfigFieldType::Float;
   std::string _group;
   std::string _help;
   std::string _unit;

   /// \brief the value the game uses when the key is missing; null when the key is required or
   ///        the default is not a fixed value (such as the desktop width)
   OrderedJson _default;
   bool _is_required = false;

   /// \brief documented but not read by the game, so editing it has no effect
   bool _is_unused = false;

   std::optional<double> _minimum;
   std::optional<double> _maximum;
   bool _is_minimum_exclusive = false;
   bool _is_maximum_exclusive = false;

   /// \brief the range a slider spans; wider than the valid range is never needed, narrower is
   ///        common where the valid range is unbounded
   double _slider_minimum = 0.0;
   double _slider_maximum = 1.0;
   double _step = 0.0;

   std::vector<std::string> _choices;

   /// \brief the element count of a NumberArray
   std::size_t _count = 0;

   /// \brief whether a NumberArray holds integers
   bool _is_integer_array = false;
};

/// \brief an array of records that share one field list, such as the entries of treasures.json
///
/// lists are edited as tables with add, remove and reorder, so the schema names the field that
/// identifies a record in that table.
struct ConfigRecordList
{
   std::string _key;  //!< json pointer of the array, "" when the file's root is the array
   std::string _title;
   std::string _record_title_key;  //!< pointer into a record of the field shown as its name
   std::string _help;
   std::vector<ConfigField> _fields;
};

/// \brief everything the workbench knows about one file in data/config
struct ConfigFileSchema
{
   std::string _file_name;
   std::string _title;
   std::string _summary;
   std::string _doc_page;  //!< path below the repository, such as doc/configuration/camera.md
   std::vector<ConfigField> _fields;
   std::vector<ConfigRecordList> _record_lists;
};

/// \brief every configuration file the workbench edits, in the order the page lists them
[[nodiscard]] std::span<const ConfigFileSchema> configFileSchemas();

/// \brief the schema of a file in data/config by its file name, such as "camera.json"
[[nodiscard]] const ConfigFileSchema* findConfigFileSchema(std::string_view file_name);

/// \brief a field of the schema by its key, searching plain fields only
[[nodiscard]] const ConfigField* findConfigField(const ConfigFileSchema& schema, std::string_view key);
