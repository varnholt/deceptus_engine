#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "configschema.h"
#include "jsontextpatch.h"
#include "orderedjson.h"

/// \brief a value that breaks what doc/configuration says about its key
struct ConfigProblem
{
   std::string _key;  //!< absolute json pointer of the value
   std::string _text;
};

/// \brief one configuration file loaded for editing, checked against its schema
///
/// keys are absolute json pointers into the file, such as "/GameConfiguration/fullscreen" or, for
/// a field of a record list, "/surfaces/1/volume" (see recordFieldKey). a documented key that is
/// missing from the file reads as its default and is only written once it is set. keys the schema
/// does not know are kept as they are and reported by undocumentedKeys. saving rewrites only the
/// changed values, so an unchanged file stays byte for byte the same (see patchJsonText).
///
/// the path is given by the caller, so the page decides whether it edits the repository's copy,
/// the player's settings or a scratch copy in a test.
class ConfigDocument
{
public:
   ConfigDocument(const ConfigFileSchema& schema, std::filesystem::path path);

   [[nodiscard]] const ConfigFileSchema& schema() const;
   [[nodiscard]] const std::filesystem::path& path() const;

   /// \brief reads and parses the file, dropping any unsaved edit
   /// \return false when the file cannot be read or is not valid json; see errorText
   [[nodiscard]] bool load();
   [[nodiscard]] bool isLoaded() const;

   /// \brief the reason the last load or save failed, empty after a success
   [[nodiscard]] const std::string& errorText() const;

   /// \brief whether the file on disk was written by someone else since it was loaded or saved
   [[nodiscard]] bool hasChangedOnDisk() const;

   [[nodiscard]] const OrderedJson& json() const;
   [[nodiscard]] bool isPresent(std::string_view key) const;

   /// \brief the value in the file, or the field's default when the key is missing (null when the
   ///        field has no fixed default)
   [[nodiscard]] OrderedJson value(const ConfigField& field, std::string_view key) const;

   /// \brief writes the value, creating missing parent objects
   void setValue(std::string_view key, const OrderedJson& value);

   /// \brief removes the key, so the game falls back to its default
   void removeValue(std::string_view key);

   [[nodiscard]] std::size_t recordCount(const ConfigRecordList& list) const;
   [[nodiscard]] std::string recordKey(const ConfigRecordList& list, std::size_t index) const;
   [[nodiscard]] std::string recordFieldKey(const ConfigRecordList& list, std::size_t index, const ConfigField& field) const;

   /// \brief the text the record is listed under: its title field, or its position
   [[nodiscard]] std::string recordTitle(const ConfigRecordList& list, std::size_t index) const;

   /// \brief appends a record holding the required fields with their defaults or empty values
   void addRecord(const ConfigRecordList& list);
   void removeRecord(const ConfigRecordList& list, std::size_t index);
   void moveRecord(const ConfigRecordList& list, std::size_t from_index, std::size_t to_index);

   /// \brief keys in the file the schema does not document, as absolute json pointers
   [[nodiscard]] std::vector<std::string> undocumentedKeys() const;

   /// \brief documented keys missing from the file, which therefore use their defaults
   [[nodiscard]] std::vector<std::string> missingKeys() const;

   /// \brief values of the wrong type, outside the documented range or not among the choices,
   ///        and required keys that are missing
   [[nodiscard]] std::vector<ConfigProblem> problems() const;
   [[nodiscard]] bool isValid() const;

   /// \brief whether the edited values differ from the file as loaded or last saved
   [[nodiscard]] bool isModified() const;

   /// \brief what saving would change, for a summary shown before writing
   [[nodiscard]] std::vector<JsonChange> changes() const;

   /// \brief the text save would write
   [[nodiscard]] std::string serialized() const;

   /// \brief writes the edited values; does nothing when nothing changed
   [[nodiscard]] bool save();

private:
   void rememberSavedState(std::string text);

   const ConfigFileSchema* _schema = nullptr;
   std::filesystem::path _path;
   bool _is_loaded = false;
   std::string _error_text;
   std::string _saved_text;
   OrderedJson _saved_json;
   OrderedJson _json;
   std::optional<std::filesystem::file_time_type> _saved_write_time;
};

/// \brief the problem reported for a key, if any, for the inline text under a row
[[nodiscard]] const ConfigProblem* findConfigProblem(const std::vector<ConfigProblem>& problems, std::string_view key);
