#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "localefile.h"
#include "sourceextraction.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief translates the game's locale files, modelled on qt linguist, and brings them up to date
/// with the source strings like qt's lupdate
///
/// the page lists the source strings of one locale with their state, edits the translation of the
/// selected one and checks it like linguist does. the command line updates the locale files from
/// the sources without a window.
class TranslationsPlugin : public WorkbenchPlugin
{
public:
   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;
   [[nodiscard]] int runCommandLine(const CommandLine& command_line) override;
   void printUsage() const override;

private:
   enum class EntryState
   {
      Untranslated,
      Translated,
      Obsolete,  //!< the sources no longer contain the string
   };

   /// \brief how far a locale is translated, for the locale list
   struct LocaleProgress
   {
      std::string _locale;
      int _translated_count = 0;
      int _total_count = 0;
   };

   void loadData();
   /// \brief reads the sources for the origins and the obsolete entries
   /// \return the extraction, nothing when the data directory is not in a repository
   std::optional<ExtractionResult> scanSources();
   void openLocale(int locale_index);
   void updateProgress();
   void save();
   void updateFromSources();

   void drawSettings();
   void drawLocaleSelection();
   void drawUnsavedChangesPopup();
   void drawEntries();
   void drawEntryList(const std::vector<int>& visible_entries);
   void drawEntryEditor();
   void drawNavigation(const std::vector<int>& visible_entries);
   void handleShortcuts(const std::vector<int>& visible_entries);

   void selectEntry(int entry_index);
   void setTranslation(const std::string& translation);
   void selectNextUntranslated();

   [[nodiscard]] std::vector<int> findVisibleEntries() const;
   [[nodiscard]] const std::string& translationOf(int entry_index) const;
   [[nodiscard]] EntryState stateOf(int entry_index) const;
   [[nodiscard]] LocaleProgress measureProgress(const std::string& locale, const LocaleFile& locale_file) const;
   [[nodiscard]] std::filesystem::path localePath(const std::string& locale) const;

   bool _is_loaded = false;                                //!< the data directory was searched, on the first draw
   std::optional<std::filesystem::path> _data_directory;   //!< the game's data directory, if found
   std::vector<LocaleProgress> _locales;                   //!< every locale file, sorted by name
   int _locale_index = -1;                                 //!< the open locale; -1 when none is open
   std::optional<int> _pending_locale_index;               //!< the locale to open once unsaved changes are handled
   LocaleFile _locale_file;                                //!< the open locale with the edits made so far
   std::vector<std::string> _entries;                      //!< the source strings of the open locale, in file order
   std::unordered_map<std::string, std::string> _origins;  //!< where each extracted source string comes from
   std::unordered_set<std::string> _extracted_texts;       //!< every source string the sources contain
   bool _has_scanned_sources = false;                      //!< the sources were found and read, so obsolete entries are known
   int _selected_entry = -1;                               //!< index into _entries; -1 when nothing is selected
   std::string _translation_draft;                         //!< the editor's text for the selected entry
   std::string _source_text_view;                          //!< the selected source text, for its read-only field
   std::string _filter_text;                               //!< shows only entries containing it in source or translation
   bool _shows_untranslated_only = false;                  //!< hides translated and obsolete entries
   bool _focuses_translation = false;                      //!< the translation field takes the keyboard focus on the next draw
   bool _scrolls_to_selection = false;                     //!< the list scrolls to the selection on the next draw
   bool _has_unsaved_changes = false;                      //!< the open locale was edited since it was loaded or saved
   StatusMessage _status;
};
