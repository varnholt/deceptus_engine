#pragma once

#include <cstddef>
#include <map>
#include <string>

#include "configdocument.h"
#include "settingsrows.h"

/// \brief draws any configuration file as rows driven by its schema
///
/// plain fields become rows grouped like doc/configuration groups them, record lists become a list
/// with add, remove and reorder plus the rows of the selected record, and keys the schema does not
/// know are listed read-only at the end. a tailored view of a file (icons, previews) belongs in its
/// own class that the page picks by file name before falling back to this one; the record list part
/// is a separate function for that reason, so such a view can still reuse the plain rows.
class ConfigEditor
{
public:
   /// \brief draws the rows of the document, writing edits into it
   void draw(ConfigDocument& document);

   /// \brief forgets selections and half-typed json text, e.g. after the document was reloaded
   void reset();

private:
   void drawFields(ConfigDocument& document, const std::vector<ConfigProblem>& problems);
   void drawRecordList(ConfigDocument& document, const ConfigRecordList& list, const std::vector<ConfigProblem>& problems);
   void drawRecordButtons(ConfigDocument& document, const ConfigRecordList& list, std::size_t& selected_index);
   void drawUndocumentedKeys(const ConfigDocument& document);

   /// \brief one row for the field at the key, picked by the field's type
   void drawField(ConfigDocument& document, const ConfigField& field, const std::string& key, const std::vector<ConfigProblem>& problems);
   void drawJsonTextField(ConfigDocument& document, const ConfigField& field, const std::string& key, const SettingsRowInfo& info);

   SettingsRows _rows;

   /// \brief the selected record per record list, by the list's key
   std::map<std::string, std::size_t> _selected_records;

   /// \brief json text being typed into a row that is not valid json yet, by key; kept so a half
   ///        typed value is not replaced by the stored one every frame
   std::map<std::string, std::string> _json_texts;
};
