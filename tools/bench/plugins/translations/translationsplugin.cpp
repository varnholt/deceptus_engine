#include "translationsplugin.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <iostream>

#include "imgui.h"

#include "commandline.h"
#include "directorysearch.h"
#include "icons.h"
#include "sidebarlayout.h"
#include "sourceextraction.h"
#include "textinput.h"
#include "theme.h"
#include "toolname.h"
#include "translationchecks.h"

namespace
{
constexpr auto locale_directory_name = "locale";
constexpr auto unsaved_changes_popup_name = "Unsaved Changes";
constexpr auto list_height_ratio = 0.5f;
constexpr auto entry_column_count = 3;  // state, source text, translation
constexpr auto state_column_width = 28.0f;
constexpr auto source_field_lines = 3.0f;
constexpr auto translation_field_lines = 5.0f;

// the longest source text the command line prints for a new or stale key
constexpr auto preview_length = 60u;

enum ExitCode
{
   exit_code_no_repository = 2,
   exit_code_unreadable_locale = 3,
   exit_code_unwritable_locale = 4,
};

bool containsCaseInsensitive(std::string_view text, std::string_view part)
{
   const auto lower = [](char character) { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); };
   return !std::ranges::search(text, part, {}, lower, lower).empty();
}

std::string preview(const std::string& text)
{
   return (text.size() > preview_length) ? (text.substr(0, preview_length) + "...") : text;
}

/// \brief the repository holding the sources the strings are extracted from, if the data
/// directory sits in one rather than in an installed game
std::optional<std::filesystem::path> findRepositoryRoot(const std::filesystem::path& data_directory)
{
   auto repository_root = data_directory.parent_path();
   if (!std::filesystem::is_directory(repository_root / "src"))
   {
      return std::nullopt;
   }
   return repository_root;
}

void requestGlyphsOf(const LocaleFile& locale_file)
{
   for (const auto& [key, value] : locale_file._content.items())
   {
      if (value.is_string())
      {
         requestGlyphs(key);
         requestGlyphs(value.get_ref<const std::string&>());
      }
   }
}

/// \brief a multi line field of the given number of text lines and the full width
ImVec2 fieldSize(float line_count)
{
   return {-1.0f, (ImGui::GetTextLineHeight() * line_count) + (ImGui::GetStyle().FramePadding.y * 2.0f)};
}
}  // namespace

std::string_view TranslationsPlugin::commandName() const
{
   return "extract_translations";
}

std::string_view TranslationsPlugin::title() const
{
   return "Translations";
}

std::string_view TranslationsPlugin::category() const
{
   return "localization";
}

std::string_view TranslationsPlugin::description() const
{
   return "Translates the game's texts into each language and collects new texts from the sources.";
}

char16_t TranslationsPlugin::icon() const
{
   return Icon::translate;
}

void TranslationsPlugin::drawUi()
{
   if (!_is_loaded)
   {
      _is_loaded = true;
      loadData();
   }

   if (!_data_directory.has_value())
   {
      drawEmptyState(Icon::translate, "No Data Directory", std::format("Start {} from the game directory or the repository.", tool_name));
      return;
   }

   drawSidebarLayout(default_sidebar_width, 0.0f, [this]() { drawSettings(); }, [this]() { drawEntries(); });
}

void TranslationsPlugin::loadData()
{
   _data_directory = findDataDirectory();
   if (!_data_directory.has_value())
   {
      return;
   }

   _locales.clear();
   for (const auto& locale : findLocales(*_data_directory / locale_directory_name))
   {
      const auto locale_file = readLocaleFile(localePath(locale));
      if (locale_file.has_value())
      {
         requestGlyphsOf(*locale_file);
      }
      _locales.push_back({locale, 0, 0});
   }

   scanSources();
   updateProgress();
   if (!_locales.empty())
   {
      openLocale(0);
   }
}

std::optional<ExtractionResult> TranslationsPlugin::scanSources()
{
   _origins.clear();
   _extracted_texts.clear();
   const auto repository_root = findRepositoryRoot(*_data_directory);
   _has_scanned_sources = repository_root.has_value();
   if (!_has_scanned_sources)
   {
      return std::nullopt;
   }

   auto extraction = extractSourceStrings(*repository_root);
   for (const auto& source_string : extraction._source_strings)
   {
      _extracted_texts.insert(source_string._text);
      _origins.emplace(source_string._text, source_string._origin);
   }
   return extraction;
}

void TranslationsPlugin::openLocale(int locale_index)
{
   const auto& locale = _locales[static_cast<size_t>(locale_index)]._locale;
   auto locale_file = readLocaleFile(localePath(locale));
   if (!locale_file.has_value())
   {
      _status = StatusMessage::error(locale_file.error());
      return;
   }

   // keep the selected source string when the same locale is reopened, e.g. after an update
   const auto previous_selection =
      ((locale_index == _locale_index) && (_selected_entry >= 0)) ? _entries[static_cast<size_t>(_selected_entry)] : std::string{};

   _locale_index = locale_index;
   _locale_file = std::move(*locale_file);
   _entries = translationKeys(_locale_file);
   _has_unsaved_changes = false;

   const auto previous_entry = std::ranges::find(_entries, previous_selection);
   selectEntry(
      (previous_entry != _entries.end()) ? static_cast<int>(std::distance(_entries.begin(), previous_entry)) : (_entries.empty() ? -1 : 0)
   );
   updateProgress();
}

void TranslationsPlugin::updateProgress()
{
   for (auto locale_index = 0u; locale_index < _locales.size(); locale_index++)
   {
      auto& progress = _locales[locale_index];
      if (static_cast<int>(locale_index) == _locale_index)
      {
         progress = measureProgress(progress._locale, _locale_file);
         continue;
      }

      const auto locale_file = readLocaleFile(localePath(progress._locale));
      if (locale_file.has_value())
      {
         progress = measureProgress(progress._locale, *locale_file);
      }
   }
}

TranslationsPlugin::LocaleProgress TranslationsPlugin::measureProgress(const std::string& locale, const LocaleFile& locale_file) const
{
   // like linguist, obsolete strings count neither as done nor as missing
   LocaleProgress progress{locale, 0, 0};
   for (const auto& [key, value] : locale_file._content.items())
   {
      if (!value.is_string() || (_has_scanned_sources && !_extracted_texts.contains(key)))
      {
         continue;
      }

      progress._total_count++;
      progress._translated_count += value.get_ref<const std::string&>().empty() ? 0 : 1;
   }
   return progress;
}

std::filesystem::path TranslationsPlugin::localePath(const std::string& locale) const
{
   return *_data_directory / locale_directory_name / (locale + ".json");
}

void TranslationsPlugin::save()
{
   const auto& locale = _locales[static_cast<size_t>(_locale_index)]._locale;
   if (!writeLocaleFile(localePath(locale), _locale_file))
   {
      _status = StatusMessage::error("Could not write " + localePath(locale).string());
      return;
   }

   _has_unsaved_changes = false;
   _status = StatusMessage::success(std::format("Saved {}.json", locale));
}

void TranslationsPlugin::updateFromSources()
{
   const auto extraction = scanSources();
   if (!extraction.has_value())
   {
      _status = StatusMessage::error("The sources were not found next to the data directory.");
      return;
   }

   auto added_count = 0u;
   for (const auto& progress : _locales)
   {
      auto locale_file = readLocaleFile(localePath(progress._locale));
      if (!locale_file.has_value())
      {
         _status = StatusMessage::error(locale_file.error());
         return;
      }

      added_count += static_cast<unsigned int>(mergeSourceStrings(*locale_file, extraction->_source_strings, false)._added_keys.size());
      if (!writeLocaleFile(localePath(progress._locale), *locale_file))
      {
         _status = StatusMessage::error("Could not write " + localePath(progress._locale).string());
         return;
      }
   }

   openLocale(_locale_index);
   _status = extraction->_warnings.empty()
                ? StatusMessage::success(std::format("Updated {} locale files, {} new strings in all", _locales.size(), added_count))
                : StatusMessage::error(extraction->_warnings.front());
}

void TranslationsPlugin::drawSettings()
{
   ImGui::SeparatorText("Locale");
   drawLocaleSelection();

   if (_locale_index >= 0)
   {
      const auto& progress = _locales[static_cast<size_t>(_locale_index)];
      const auto fraction =
         (progress._total_count > 0) ? (static_cast<float>(progress._translated_count) / static_cast<float>(progress._total_count)) : 1.0f;
      const auto label = std::format("{} / {} translated", progress._translated_count, progress._total_count);
      ImGui::ProgressBar(fraction, {-1.0f, 0.0f}, label.c_str());
   }

   ImGui::BeginDisabled(_locale_index < 0);
   const auto save_shortcut = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S);
   if ((iconButton(Icon::save, "Save", ButtonRole::Primary) || save_shortcut) && (_locale_index >= 0))
   {
      save();
   }
   ImGui::EndDisabled();
   ImGui::SameLine();
   if (_has_unsaved_changes)
   {
      ImGui::TextColored(warningTextColour(), "Unsaved changes");
   }
   else
   {
      ImGui::TextDisabled("Ctrl+S");
   }

   ImGui::SeparatorText("Sources");
   ImGui::BeginDisabled(_has_unsaved_changes || !findRepositoryRoot(*_data_directory).has_value());
   if (iconButton(Icon::folder_sync, "Update from Sources"))
   {
      updateFromSources();
   }
   ImGui::EndDisabled();
   ImGui::TextDisabled(
      _has_unsaved_changes ? "Save first; the update rewrites every locale file." : "Adds new strings of the sources to every locale file."
   );

   ImGui::SeparatorText("Filter");
   inputText("Text", _filter_text);
   ImGui::Checkbox("Untranslated only", &_shows_untranslated_only);

   drawStatusMessage(_status);
   drawUnsavedChangesPopup();
}

void TranslationsPlugin::drawLocaleSelection()
{
   const auto preview_text = (_locale_index >= 0) ? _locales[static_cast<size_t>(_locale_index)]._locale : std::string{"No locale files"};
   if (!ImGui::BeginCombo("Locale", preview_text.c_str()))
   {
      return;
   }

   for (auto locale_index = 0; locale_index < static_cast<int>(_locales.size()); locale_index++)
   {
      const auto& progress = _locales[static_cast<size_t>(locale_index)];
      const auto label = std::format("{}  ({} / {})", progress._locale, progress._translated_count, progress._total_count);
      if (ImGui::Selectable(label.c_str(), locale_index == _locale_index) && (locale_index != _locale_index))
      {
         if (_has_unsaved_changes)
         {
            _pending_locale_index = locale_index;
         }
         else
         {
            openLocale(locale_index);
         }
      }
   }
   ImGui::EndCombo();
}

void TranslationsPlugin::drawUnsavedChangesPopup()
{
   if (_pending_locale_index.has_value() && !ImGui::IsPopupOpen(unsaved_changes_popup_name))
   {
      ImGui::OpenPopup(unsaved_changes_popup_name);
   }

   if (!ImGui::BeginPopupModal(unsaved_changes_popup_name, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
   {
      return;
   }

   ImGui::TextUnformatted("The open locale has unsaved changes.");
   const auto close_popup = [this](bool opens_pending_locale)
   {
      if (opens_pending_locale)
      {
         openLocale(*_pending_locale_index);
      }
      _pending_locale_index.reset();
      ImGui::CloseCurrentPopup();
   };

   if (iconButton(Icon::save, "Save and Switch", ButtonRole::Primary))
   {
      save();
      close_popup(!_has_unsaved_changes);
   }
   ImGui::SameLine();
   if (iconButton(Icon::remove, "Discard Changes"))
   {
      close_popup(true);
   }
   ImGui::SameLine();
   if (iconButton(Icon::cancel, "Cancel"))
   {
      close_popup(false);
   }
   ImGui::EndPopup();
}

void TranslationsPlugin::drawEntries()
{
   if (_entries.empty())
   {
      drawEmptyState(Icon::translate, "No Strings", "Pick a locale, or press Update from Sources to collect the strings.");
      return;
   }

   const auto visible_entries = findVisibleEntries();
   handleShortcuts(visible_entries);

   if (ImGui::BeginChild("entry_list", {-1.0f, ImGui::GetContentRegionAvail().y * list_height_ratio}, ImGuiChildFlags_Borders))
   {
      drawEntryList(visible_entries);
   }
   ImGui::EndChild();

   drawNavigation(visible_entries);
   drawEntryEditor();
}

void TranslationsPlugin::drawEntryList(const std::vector<int>& visible_entries)
{
   constexpr auto table_flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV;
   if (!ImGui::BeginTable("entries", entry_column_count, table_flags))
   {
      return;
   }

   ImGui::TableSetupScrollFreeze(0, 1);
   ImGui::TableSetupColumn("##state", ImGuiTableColumnFlags_WidthFixed, state_column_width);
   ImGui::TableSetupColumn("Source text");
   ImGui::TableSetupColumn("Translation");
   ImGui::TableHeadersRow();

   const auto selected_row = std::ranges::find(visible_entries, _selected_entry);
   ImGuiListClipper clipper;
   clipper.Begin(static_cast<int>(visible_entries.size()));
   if (_scrolls_to_selection && (selected_row != visible_entries.end()))
   {
      clipper.IncludeItemByIndex(static_cast<int>(std::distance(visible_entries.begin(), selected_row)));
   }

   while (clipper.Step())
   {
      for (auto row = clipper.DisplayStart; row < clipper.DisplayEnd; row++)
      {
         const auto entry_index = visible_entries[static_cast<size_t>(row)];
         const auto& source_text = _entries[static_cast<size_t>(entry_index)];
         const auto& translation = translationOf(entry_index);
         const auto state = stateOf(entry_index);
         ImGui::TableNextRow();

         ImGui::TableNextColumn();
         ImGui::PushID(entry_index);
         const auto is_selected = (entry_index == _selected_entry);
         if (ImGui::Selectable("##entry", is_selected, ImGuiSelectableFlags_SpanAllColumns))
         {
            selectEntry(entry_index);
         }
         if (is_selected && _scrolls_to_selection)
         {
            ImGui::SetScrollHereY();
            _scrolls_to_selection = false;
         }
         ImGui::PopID();
         ImGui::SameLine();

         if (state == EntryState::Obsolete)
         {
            ImGui::TextDisabled("%s", iconText(Icon::history).c_str());
         }
         else if (state == EntryState::Untranslated)
         {
            ImGui::TextColored(warningTextColour(), "%s", iconText(Icon::pending).c_str());
         }
         else if (!checkTranslation(source_text, translation).empty())
         {
            ImGui::TextColored(warningTextColour(), "%s", iconText(Icon::warning).c_str());
         }
         else
         {
            ImGui::TextColored(successTextColour(), "%s", iconText(Icon::success).c_str());
         }

         ImGui::TableNextColumn();
         ImGui::TextUnformatted(source_text.c_str());
         ImGui::TableNextColumn();
         ImGui::TextUnformatted(translation.c_str());
      }
   }
   ImGui::EndTable();
}

void TranslationsPlugin::drawNavigation(const std::vector<int>& visible_entries)
{
   const auto selected_row = std::ranges::find(visible_entries, _selected_entry);
   const auto has_selection = (selected_row != visible_entries.end());

   ImGui::BeginDisabled(!has_selection || (selected_row == visible_entries.begin()));
   if (iconOnlyButton("previous_entry", Icon::previous, "Previous (Ctrl+Up)"))
   {
      selectEntry(*std::prev(selected_row));
      _scrolls_to_selection = true;
   }
   ImGui::EndDisabled();
   ImGui::SameLine();
   ImGui::BeginDisabled(!has_selection || (std::next(selected_row) == visible_entries.end()));
   if (iconOnlyButton("next_entry", Icon::next, "Next (Ctrl+Down)"))
   {
      selectEntry(*std::next(selected_row));
      _scrolls_to_selection = true;
   }
   ImGui::EndDisabled();
   ImGui::SameLine();
   if (iconButton(Icon::next, "Next Untranslated"))
   {
      selectNextUntranslated();
   }
   ImGui::SameLine();
   ImGui::TextDisabled("Ctrl+Enter. %zu of %zu strings shown.", visible_entries.size(), _entries.size());
}

void TranslationsPlugin::drawEntryEditor()
{
   if (_selected_entry < 0)
   {
      return;
   }

   const auto& source_text = _entries[static_cast<size_t>(_selected_entry)];
   ImGui::SeparatorText("Source Text");

   // an active text field keeps its own copy of the text, so each entry gets fields of its own
   ImGui::PushID(_selected_entry);
   inputTextMultiline("##source_text", _source_text_view, fieldSize(source_field_lines), ImGuiInputTextFlags_ReadOnly);

   const auto origin = _origins.find(source_text);
   if (origin != _origins.end())
   {
      ImGui::TextDisabled("From %s", origin->second.c_str());
   }
   else if (_has_scanned_sources)
   {
      ImGui::TextDisabled("Obsolete: the sources no longer contain this string.");
   }

   const auto& locale = _locales[static_cast<size_t>(_locale_index)]._locale;
   ImGui::SeparatorText(std::format("Translation ({})", locale).c_str());
   // like linguist, a newly selected string can be typed into right away
   if (_focuses_translation)
   {
      ImGui::SetKeyboardFocusHere();
      _focuses_translation = false;
   }

   if (inputTextMultiline("##translation", _translation_draft, fieldSize(translation_field_lines)))
   {
      setTranslation(_translation_draft);
   }
   ImGui::PopID();

   for (const auto& problem : checkTranslation(source_text, _translation_draft))
   {
      ImGui::TextColored(warningTextColour(), "%s %s", iconText(Icon::warning).c_str(), problem.c_str());
   }
}

void TranslationsPlugin::handleShortcuts(const std::vector<int>& visible_entries)
{
   // ctrl+enter leaves the translation field rather than adding a line break, like linguist's "done and next"
   if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Enter))
   {
      selectNextUntranslated();
      return;
   }

   const auto selected_row = std::ranges::find(visible_entries, _selected_entry);
   if (selected_row == visible_entries.end())
   {
      return;
   }

   if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_UpArrow) && (selected_row != visible_entries.begin()))
   {
      selectEntry(*std::prev(selected_row));
      _scrolls_to_selection = true;
   }
   else if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_DownArrow) && (std::next(selected_row) != visible_entries.end()))
   {
      selectEntry(*std::next(selected_row));
      _scrolls_to_selection = true;
   }
}

void TranslationsPlugin::selectEntry(int entry_index)
{
   _selected_entry = entry_index;
   if (entry_index < 0)
   {
      return;
   }

   _source_text_view = _entries[static_cast<size_t>(entry_index)];
   _translation_draft = translationOf(entry_index);
   _focuses_translation = true;
}

void TranslationsPlugin::setTranslation(const std::string& translation)
{
   _locale_file._content[_entries[static_cast<size_t>(_selected_entry)]] = translation;
   _has_unsaved_changes = true;
   requestGlyphs(translation);
   _locales[static_cast<size_t>(_locale_index)] = measureProgress(_locales[static_cast<size_t>(_locale_index)]._locale, _locale_file);
}

void TranslationsPlugin::selectNextUntranslated()
{
   // searched from the selection on and wrapping around, among the entries the filter shows
   const auto visible_entries = findVisibleEntries();
   if (visible_entries.empty())
   {
      return;
   }

   const auto selected_row = std::ranges::find(visible_entries, _selected_entry);
   const auto start_row =
      (selected_row == visible_entries.end()) ? 0u : static_cast<size_t>(std::distance(visible_entries.begin(), selected_row)) + 1;
   for (auto step = 0u; step < visible_entries.size(); step++)
   {
      const auto entry_index = visible_entries[(start_row + step) % visible_entries.size()];
      if ((stateOf(entry_index) == EntryState::Untranslated) && (entry_index != _selected_entry))
      {
         selectEntry(entry_index);
         _scrolls_to_selection = true;
         return;
      }
   }

   _status = StatusMessage::information("Every string shown is translated.");
}

std::vector<int> TranslationsPlugin::findVisibleEntries() const
{
   std::vector<int> visible_entries;
   for (auto entry_index = 0; entry_index < static_cast<int>(_entries.size()); entry_index++)
   {
      if (_shows_untranslated_only && (stateOf(entry_index) != EntryState::Untranslated) && (entry_index != _selected_entry))
      {
         continue;
      }

      const auto& source_text = _entries[static_cast<size_t>(entry_index)];
      if (!_filter_text.empty() && !containsCaseInsensitive(source_text, _filter_text) &&
          !containsCaseInsensitive(translationOf(entry_index), _filter_text))
      {
         continue;
      }

      visible_entries.push_back(entry_index);
   }
   return visible_entries;
}

const std::string& TranslationsPlugin::translationOf(int entry_index) const
{
   return _locale_file._content.at(_entries[static_cast<size_t>(entry_index)]).get_ref<const std::string&>();
}

TranslationsPlugin::EntryState TranslationsPlugin::stateOf(int entry_index) const
{
   if (_has_scanned_sources && !_extracted_texts.contains(_entries[static_cast<size_t>(entry_index)]))
   {
      return EntryState::Obsolete;
   }

   return translationOf(entry_index).empty() ? EntryState::Untranslated : EntryState::Translated;
}

int TranslationsPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto root_option = command_line.optionValue("root", "r");
   const auto data_directory = root_option.has_value() ? std::optional{std::filesystem::path{*root_option} / "data"} : findDataDirectory();
   const auto repository_root = data_directory.has_value() ? findRepositoryRoot(*data_directory) : std::nullopt;
   if (!repository_root.has_value())
   {
      std::cerr << "error: found no repository with src and data directories\n";
      return exit_code_no_repository;
   }

   const auto output_option = command_line.optionValue("output", "o");
   const auto locale_directory =
      output_option.has_value() ? std::filesystem::path{*output_option} : (*data_directory / locale_directory_name);
   const auto locale_option = command_line.optionValue("locale", "l");
   const auto locales = locale_option.has_value() ? std::vector{*locale_option} : findLocales(locale_directory);
   const auto drop_stale_keys = command_line.hasOption("prune", "p");

   const auto extraction = extractSourceStrings(*repository_root);
   for (const auto& warning : extraction._warnings)
   {
      std::cout << "warning: " << warning << "\n";
   }

   for (const auto& locale : locales)
   {
      const auto path = locale_directory / (locale + ".json");
      auto locale_file = std::filesystem::exists(path) ? readLocaleFile(path) : std::expected<LocaleFile, std::string>{createLocaleFile()};
      if (!locale_file.has_value())
      {
         std::cerr << "error: " << locale_file.error() << "\n";
         return exit_code_unreadable_locale;
      }

      const auto summary = mergeSourceStrings(*locale_file, extraction._source_strings, drop_stale_keys);
      std::filesystem::create_directories(locale_directory);
      if (!writeLocaleFile(path, *locale_file))
      {
         std::cerr << "error: could not write " << path.string() << "\n";
         return exit_code_unwritable_locale;
      }

      std::cout << "wrote " << locale_file->_content.size() << " strings to " << path.string() << "\n";
      if (!summary._added_keys.empty())
      {
         std::cout << "  " << summary._added_keys.size() << " new string(s) added:\n";
         for (const auto& key : summary._added_keys)
         {
            std::cout << "    " << preview(key) << "\n";
         }
      }

      if (!summary._stale_keys.empty())
      {
         std::cout << "  " << summary._stale_keys.size() << " string(s) " << (drop_stale_keys ? "dropped" : "no longer found, kept")
                   << ":\n";
         for (const auto& key : summary._stale_keys)
         {
            std::cout << "    " << preview(key) << "\n";
         }
      }
   }

   return exit_code_success;
}

void TranslationsPlugin::printUsage() const
{
   std::cout << "usage: " << tool_name
             << " extract_translations [--locale <name>] [--prune] [--root <repository>] [--output <directory>]\n"
                "\n"
                "collects every translatable string of the c++ and lua sources, the string tables, the\n"
                "tmx maps and the item, treasure and achievement files into data/locale/<locale>.json.\n"
                "existing translations are kept, new strings get an empty translation.\n"
                "\n"
                "  --locale, -l   only this locale; a missing file is created (default: every locale file)\n"
                "  --prune, -p    drop strings the sources no longer contain (default: keep and list them)\n"
                "  --root, -r     the repository root (default: found from the working directory)\n"
                "  --output, -o   the directory of the locale files (default: data/locale)\n";
}
