#pragma once

#include "cutscenedocument.h"
#include "filepicker.h"
#include "widgets.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

/// \brief ImGui editor for cutscene JSON files.
///        renders a two-panel layout: an entry list on the left and a field
///        editor on the right, with a timeline below. all file I/O goes through CutsceneDocument.
class CutsceneEditorPanel
{
public:
   /// \brief renders the full editor UI for one frame into the current window; call once per ImGui frame.
   void draw();

private:
   // -- panels --

   /// \brief handles ctrl+n, ctrl+o, ctrl+s and ctrl+shift+s while no text field has focus.
   void handleShortcuts();

   /// \brief renders the File menu bar including the current filepath display.
   void drawMenuBar();

   /// \brief renders the scrollable entry list and add/remove/reorder buttons.
   void drawEntryList();

   /// \brief renders the trigger, action-type, and field sections for the selected entry.
   void drawEntryEditor();

   /// \brief renders a horizontal time axis showing all At entries as clickable markers.
   void drawTimeline();

   /// \brief renders only the action-specific field widgets for the given entry.
   /// \param entry the entry whose fields are being edited; modified in place.
   void drawActionFields(CutsceneEntry& entry);

   /// \brief renders the modal that picks a JSON file to open.
   void drawOpenPopup();

   /// \brief renders the modal that picks the path to save to, asking before overwriting a file.
   void drawSaveAsPopup();

   // -- file I/O --

   /// \brief clears the document and the selection.
   void newDocument();

   /// \brief loads the given JSON file and clears the selection.
   void openFile(const std::filesystem::path& path);

   /// \brief saves to _document._filepath, or asks for a path when no path is set.
   void saveFile();

   /// \brief asks for a path to save the document to.
   void requestSaveAs();

   /// \brief writes the document to the given path and makes it the document's path.
   void saveFileAs(const std::filesystem::path& path);

   /// \brief writes the document to its path and clears the modified flag on success.
   void writeDocument();

   // -- state --

   CutsceneDocument _document;                                        //!< currently open cutscene document
   int32_t _selected_entry_index = -1;                                //!< index into _document._entries, -1 when nothing is selected
   FilePicker _open_file_picker{".json"};                             //!< lists the JSON files that can be opened
   FilePicker _save_file_picker{".json", FilePicker::Purpose::Save};  //!< picks the path a document is saved to
   bool _is_open_requested = false;                                   //!< the open modal is shown in the next frame
   bool _is_save_as_requested = false;                                //!< the save modal is shown in the next frame
   std::optional<std::filesystem::path> _file_to_overwrite;           //!< existing file the save modal asks about
   StatusMessage _status;                                             //!< outcome of the last failed load or save, empty otherwise
};
