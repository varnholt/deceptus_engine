#pragma once

#include "menutransitionsdocument.h"
#include "widgets.h"

#include <cstddef>
#include <optional>
#include <string>

/// \brief edits data/config/menu_transitions.json: the default transition and the rules for pairs of
///        menu screens, with a plot of the chosen easing curve
class MenuTransitionsPanel
{
public:
   /// \brief draws the editor, reading the file on the first call
   void draw();

private:
   void loadFile();
   void saveFile();
   void drawToolbar();
   void drawEntryList();
   void drawRuleButtons();
   void drawEntryEditor();
   void drawRuleEditor(TransitionRule& rule, std::size_t rule_index);
   void drawDiscardPopup();

   /// \brief draws the value fields of a style
   /// \param style the values that are edited
   /// \param inherited the values that apply where style gives none
   /// \param is_default the default shows every field; a rule hides direction and color when its effect does not use them
   void drawStyleEditor(TransitionStyle& style, const TransitionStyle& inherited, bool is_default);

   MenuTransitionsDocument _document;
   bool _has_tried_loading = false;            //!< the file is read when the page is first shown
   bool _is_file_found = false;                //!< the data directory and the file were found
   std::optional<std::size_t> _selected_rule;  //!< index into the document's rules; nothing selects the default
   bool _is_discard_requested = false;         //!< reload was pressed with unsaved changes, the popup asks first
   StatusMessage _status;                      //!< the outcome of the last load or save
};
