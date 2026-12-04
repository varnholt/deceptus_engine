#include "configurationplugin.h"

#include <algorithm>
#include <array>
#include <format>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>

#include "deployment.h"
#include "gamesession.h"
#include "icons.h"
#include "imgui.h"
#include "outputlog.h"
#include "sidebarlayout.h"

namespace
{
constexpr std::array player_settings_files{"game.json", "controls.json", "savestate.json"};
constexpr std::array game_tuning_files{"camera.json", "physics.json"};
constexpr auto difference_table_height_in_lines = 10.0f;

/// \brief a file in data/config that another page edits, so this page leaves it out
struct FileWithOwnPage
{
   std::string_view _file_name;   //!< name in data/config
   std::string_view _page_title;  //!< title of the page that edits it
};

// levels.json has no schema and is the Level Selector's, so it never shows up here either
constexpr std::array files_with_own_page{
   FileWithOwnPage{._file_name = "menu_transitions.json", ._page_title = "Menu Transitions"},
};

bool isPlayerSettingsFile(const ConfigFileSchema& schema)
{
   return std::ranges::find(player_settings_files, schema._file_name) != player_settings_files.end();
}

bool hasOwnPage(const ConfigFileSchema& schema)
{
   return std::ranges::find(files_with_own_page, schema._file_name, &FileWithOwnPage::_file_name) != files_with_own_page.end();
}

bool isGameTuningFile(const ConfigFileSchema& schema)
{
   return std::ranges::find(game_tuning_files, schema._file_name) != game_tuning_files.end();
}

std::optional<OrderedJson> readJsonFile(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return std::nullopt;
   }

   auto json = OrderedJson::parse(file, nullptr, false);
   if (json.is_discarded())
   {
      return std::nullopt;
   }

   return json;
}

bool isSameFile(const std::filesystem::path& a, const std::filesystem::path& b)
{
   std::error_code error;
   return std::filesystem::equivalent(a, b, error);
}

std::string_view buildName(GameBuild build)
{
   return (build == GameBuild::Development) ? "development" : "release";
}
}  // namespace

ConfigurationPlugin::ConfigurationPlugin(GameSession& session, OutputLog& output) : _session(session), _output(output)
{
   // the player's copies first: they are what the game reads, the repository's only seed them
   for (const auto& schema : configFileSchemas())
   {
      if (isPlayerSettingsFile(schema))
      {
         _entries.push_back({._schema = &schema, ._location = ConfigLocation::PlayerSettings});
      }
   }

   for (const auto& schema : configFileSchemas())
   {
      if (hasOwnPage(schema))
      {
         continue;
      }

      _entries.push_back({._schema = &schema, ._location = ConfigLocation::Repository});
   }
}

std::string_view ConfigurationPlugin::commandName() const
{
   return "configuration";
}

std::string_view ConfigurationPlugin::title() const
{
   return "Configuration";
}

std::string_view ConfigurationPlugin::category() const
{
   return "configuration";
}

std::string_view ConfigurationPlugin::description() const
{
   return "Edits the files in data/config and the player's settings, checked against doc/configuration.";
}

char16_t ConfigurationPlugin::icon() const
{
   return Icon::settings;
}

void ConfigurationPlugin::drawUi()
{
   const auto frame = ImGui::GetFrameCount();
   const auto is_shown_again = (frame - _last_drawn_frame) > 1;
   _last_drawn_frame = frame;
   if (!_document)
   {
      loadSelectedFile();
   }
   else if (is_shown_again)
   {
      reloadWhenChangedOutside();
      findDeployedDifferences();
   }

   drawSidebarLayout(default_sidebar_width, 0.0f, [this] { drawFileList(); }, [this] { drawEditor(); });
   drawSaveConfirmation();
   drawResetConfirmation();
}

void ConfigurationPlugin::drawFileList()
{
   ImGui::SeparatorText("Your settings");
   drawBuildChoice();
   for (std::size_t index = 0; index < _entries.size(); index++)
   {
      if ((index > 0) && (_entries[index]._location != _entries[index - 1]._location))
      {
         ImGui::SeparatorText("Defaults in data/config");
      }

      drawEntry(index);
   }

   for (const auto& file : files_with_own_page)
   {
      drawHint(std::format("{} is edited on the {} page.", file._file_name, file._page_title));
   }
}

void ConfigurationPlugin::drawBuildChoice()
{
   auto build = _build;
   if (ImGui::RadioButton("Development build", build == GameBuild::Development))
   {
      build = GameBuild::Development;
   }

   ImGui::SameLine();
   if (ImGui::RadioButton("Release build", build == GameBuild::Release))
   {
      build = GameBuild::Release;
   }

   if (build == _build)
   {
      return;
   }

   _build = build;
   if (selectedEntry()._location == ConfigLocation::PlayerSettings)
   {
      loadSelectedFile();
   }
}

void ConfigurationPlugin::drawEntry(std::size_t index)
{
   const auto& entry = _entries[index];
   const auto is_selected = (index == _selected_index);
   const auto is_modified = (is_selected && _document && _document->isModified());
   const auto label = std::format("{}{}##{}", entry._schema->_file_name, is_modified ? " *" : "", index);
   if (ImGui::Selectable(label.c_str(), is_selected) && !is_selected)
   {
      selectEntry(index);
   }

   if (ImGui::IsItemHovered())
   {
      ImGui::SetTooltip("%s", entry._schema->_summary.c_str());
   }
}

void ConfigurationPlugin::selectEntry(std::size_t index)
{
   if (_document && _document->isModified())
   {
      _status = StatusMessage::error("Save or reload the file before opening another one.");
      return;
   }

   _selected_index = index;
   loadSelectedFile();
}

void ConfigurationPlugin::drawEditor()
{
   const auto& schema = *selectedEntry()._schema;
   ImGui::TextUnformatted(schema._title.c_str());
   drawHint(std::format("{} Reference: {}", schema._summary, schema._doc_page));
   if (_document)
   {
      ImGui::TextDisabled("%s", _document->path().string().c_str());
   }

   drawToolbar();
   drawStatusMessage(_status);
   drawLayerHints();
   drawDeployedDifferences();
   if (!_document || !_document->isLoaded())
   {
      return;
   }

   _editor.draw(*_document);
}

void ConfigurationPlugin::drawToolbar()
{
   const auto is_loaded = (_document && _document->isLoaded());
   const auto can_save = (is_loaded && _document->isModified() && _document->isValid());
   ImGui::BeginDisabled(!can_save);
   if (iconButton(Icon::save, "Save", ButtonRole::Primary))
   {
      _is_save_confirmation_requested = true;
   }

   ImGui::EndDisabled();
   ImGui::SameLine();
   if (iconButton(Icon::refresh, "Reload"))
   {
      loadSelectedFile();
   }

   if (_document && (selectedEntry()._location == ConfigLocation::PlayerSettings))
   {
      ImGui::SameLine();
      if (iconButton(Icon::reset, is_loaded ? "Reset to Defaults" : "Create from Defaults"))
      {
         _is_reset_confirmation_requested = is_loaded;
         if (!is_loaded)
         {
            resetToDefaults();
         }
      }
   }

   if (is_loaded && !_document->isValid())
   {
      drawStatusMessage(StatusMessage::error("Some values break doc/configuration; fix the marked rows to save."));
   }
}

void ConfigurationPlugin::drawLayerHints()
{
   const auto& entry = selectedEntry();
   if (entry._location == ConfigLocation::PlayerSettings)
   {
      drawHint(
         std::format(
            "The game reads this copy from its settings folder ({} build) and seeds it from data/config only when it is "
            "missing.",
            buildName(_build)
         )
      );
      if (_document && !_document->isLoaded())
      {
         drawHint("The game has not created it yet. Create it from the defaults, or start the game once.");
      }
   }
   else if (isPlayerSettingsFile(*entry._schema))
   {
      drawHint("These are the defaults a first start copies into the settings folder; the game reads your settings, listed above.");
   }

   if (entry._schema->_file_name == "game.json")
   {
      drawHint("Settings for a single run, such as the window or the start level, belong in Run Setup instead.");
   }
}

void ConfigurationPlugin::drawDeployedDifferences()
{
   if (_deployed_differences.empty())
   {
      return;
   }

   ImGui::SeparatorText("The game's saved tuning");
   drawHint(
      std::format(
         "The game's editor saved different values to {}. Highlighted rows differ from the repository.",
         deployedFile(*selectedEntry()._schema).string()
      )
   );
   const auto table_height = ImGui::GetTextLineHeightWithSpacing() * difference_table_height_in_lines;
   constexpr auto table_flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY;
   if (ImGui::BeginTable("deployed", 3, table_flags, ImVec2(0.0f, table_height)))
   {
      ImGui::TableSetupColumn("Key");
      ImGui::TableSetupColumn("Repository");
      ImGui::TableSetupColumn("Game");
      ImGui::TableHeadersRow();
      const auto colour = textColour(LogLine::Level::Warning);
      for (const auto& difference : _deployed_differences)
      {
         ImGui::TableNextRow();
         ImGui::TableNextColumn();
         ImGui::TextUnformatted(difference._pointer.c_str());
         ImGui::TableNextColumn();
         ImGui::TextUnformatted(describeJsonValue(difference._old_value).c_str());
         ImGui::TableNextColumn();
         ImGui::TextColored(colour, "%s", describeJsonValue(difference._new_value).c_str());
      }

      ImGui::EndTable();
   }

   const auto is_modified = (_document && _document->isModified());
   ImGui::BeginDisabled(is_modified);
   if (iconButton(Icon::download, "Use the Game's Values"))
   {
      useDeployedValues();
   }

   ImGui::EndDisabled();
   if (is_modified)
   {
      drawHint("Save or reload your own edits first.");
   }
}

void ConfigurationPlugin::drawSaveConfirmation()
{
   constexpr auto popup_id = "Save configuration";
   if (_is_save_confirmation_requested)
   {
      ImGui::OpenPopup(popup_id);
      _is_save_confirmation_requested = false;
   }

   if (!ImGui::BeginPopupModal(popup_id, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
   {
      return;
   }

   ImGui::TextUnformatted(std::format("Write these changes to {}?", _document->path().string()).c_str());
   for (const auto& change : _document->changes())
   {
      const auto line =
         std::format("{}: {} -> {}", change._pointer, describeJsonValue(change._old_value), describeJsonValue(change._new_value));
      ImGui::BulletText("%s", line.c_str());
   }

   if (iconButton(Icon::save, "Save", ButtonRole::Primary))
   {
      saveDocument();
      ImGui::CloseCurrentPopup();
   }

   ImGui::SameLine();
   if (iconButton(Icon::cancel, "Cancel"))
   {
      ImGui::CloseCurrentPopup();
   }

   ImGui::EndPopup();
}

void ConfigurationPlugin::drawResetConfirmation()
{
   constexpr auto popup_id = "Reset to defaults";
   if (_is_reset_confirmation_requested)
   {
      ImGui::OpenPopup(popup_id);
      _is_reset_confirmation_requested = false;
   }

   if (!ImGui::BeginPopupModal(popup_id, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
   {
      return;
   }

   const auto& schema = *selectedEntry()._schema;
   ImGui::TextUnformatted(
      std::format("Replace {} with data/config/{}? Your own values in it are lost.", _document->path().string(), schema._file_name).c_str()
   );
   if (iconButton(Icon::reset, "Reset", ButtonRole::Primary))
   {
      resetToDefaults();
      ImGui::CloseCurrentPopup();
   }

   ImGui::SameLine();
   if (iconButton(Icon::cancel, "Cancel"))
   {
      ImGui::CloseCurrentPopup();
   }

   ImGui::EndPopup();
}

void ConfigurationPlugin::loadSelectedFile()
{
   _editor.reset();
   _status = {};
   const auto& entry = selectedEntry();
   const auto path = entryFile(entry);
   if (!path.has_value())
   {
      _document.reset();
      _status = StatusMessage::error("Neither APPDATA nor USERPROFILE is set, so the game's settings folder is unknown.");
      return;
   }

   _document = std::make_unique<ConfigDocument>(*entry._schema, *path);
   if (!_document->load() && (entry._location == ConfigLocation::Repository))
   {
      _status = StatusMessage::error(_document->errorText());
   }

   findDeployedDifferences();
}

void ConfigurationPlugin::reloadWhenChangedOutside()
{
   if (!_document->hasChangedOnDisk())
   {
      return;
   }

   if (_document->isModified())
   {
      _status = StatusMessage::error("The file was changed by another program; reload to see it, which drops your edits.");
      return;
   }

   loadSelectedFile();
   _status = StatusMessage::information("Reloaded: the file was changed by another program.");
}

void ConfigurationPlugin::findDeployedDifferences()
{
   _deployed_differences.clear();
   const auto& entry = selectedEntry();
   if ((entry._location != ConfigLocation::Repository) || !isGameTuningFile(*entry._schema))
   {
      return;
   }

   const auto repository_file = repositoryFile(*entry._schema);
   const auto deployed_file = deployedFile(*entry._schema);
   if (_session.settings()._deploy_directory.empty() || isSameFile(repository_file, deployed_file))
   {
      return;
   }

   const auto repository_json = readJsonFile(repository_file);
   const auto deployed_json = readJsonFile(deployed_file);
   if (repository_json.has_value() && deployed_json.has_value())
   {
      _deployed_differences = diffJson(*repository_json, *deployed_json);
   }
}

void ConfigurationPlugin::saveDocument()
{
   const auto changes = _document->changes();
   _output.beginSection(std::format("save {}", _document->path().string()));
   for (const auto& change : changes)
   {
      _output.add(
         std::format("{}: {} -> {}", change._pointer, describeJsonValue(change._old_value), describeJsonValue(change._new_value)),
         LogLine::Level::Information
      );
   }

   if (!_document->save())
   {
      _output.add(_document->errorText(), LogLine::Level::Error);
      _status = StatusMessage::error(_document->errorText());
      return;
   }

   _status = StatusMessage::success(std::format("Saved {} change(s) to {}", changes.size(), _document->path().filename().string()));
   _output.add(_status._text, LogLine::Level::Information);
   findDeployedDifferences();
}

void ConfigurationPlugin::resetToDefaults()
{
   const auto& schema = *selectedEntry()._schema;
   const auto source = repositoryFile(schema);
   const auto target = _document->path();
   _output.beginSection(std::format("reset {} to defaults", target.string()));
   std::error_code error;
   std::filesystem::create_directories(target.parent_path(), error);
   std::filesystem::copy_file(source, target, std::filesystem::copy_options::overwrite_existing, error);
   if (error)
   {
      const auto text = std::format("Could not copy {} to {}: {}", source.string(), target.string(), error.message());
      _output.add(text, LogLine::Level::Error);
      _status = StatusMessage::error(text);
      return;
   }

   _output.add(std::format("{} -> {}", source.string(), target.string()), LogLine::Level::Information);
   loadSelectedFile();
   _status = StatusMessage::success("Copied the defaults from data/config.");
}

void ConfigurationPlugin::useDeployedValues()
{
   const auto& schema = *selectedEntry()._schema;
   const std::array files{NewerDeployedFile{._deployed_file = deployedFile(schema), ._repository_file = repositoryFile(schema)}};
   _output.beginSection(std::format("use the game's values for {}", schema._file_name));
   const auto report = copyBackToRepository(files);
   for (const auto& message : report._messages)
   {
      _output.add(message, report._is_complete ? LogLine::Level::Information : LogLine::Level::Error);
   }

   loadSelectedFile();
   _status = report._is_complete ? StatusMessage::success("Copied the game's values into the repository.")
                                 : StatusMessage::error("Could not copy the game's values; see the output.");
}

std::filesystem::path ConfigurationPlugin::repositoryFile(const ConfigFileSchema& schema) const
{
   return _session.dataDirectory() / "config" / schema._file_name;
}

std::optional<std::filesystem::path> ConfigurationPlugin::entryFile(const ConfigListEntry& entry) const
{
   if (entry._location == ConfigLocation::Repository)
   {
      return repositoryFile(*entry._schema);
   }

   const auto directory = gameSettingsDirectory(_build);
   if (!directory.has_value())
   {
      return std::nullopt;
   }

   return *directory / entry._schema->_file_name;
}

std::filesystem::path ConfigurationPlugin::deployedFile(const ConfigFileSchema& schema) const
{
   return _session.settings()._deploy_directory / "data" / "config" / schema._file_name;
}

const ConfigListEntry& ConfigurationPlugin::selectedEntry() const
{
   return _entries[_selected_index];
}
