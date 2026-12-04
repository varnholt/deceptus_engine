#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

#include "configdocument.h"
#include "configeditor.h"
#include "gamesettingsdirectory.h"
#include "jsontextpatch.h"
#include "plugin.h"
#include "widgets.h"

class GameSession;
class OutputLog;

/// \brief where a listed configuration file lives
enum class ConfigLocation
{
   Repository,      //!< data/config, the defaults that ship with the game
   PlayerSettings,  //!< the settings folder the game reads and writes, seeded from data/config on first start
};

/// \brief one file in the page's list
struct ConfigListEntry
{
   const ConfigFileSchema* _schema = nullptr;
   ConfigLocation _location = ConfigLocation::Repository;
};

/// \brief edits every file in data/config except levels.json and menu_transitions.json, which have pages
///        of their own, and the player's copies of the files the game keeps in its settings folder
///
/// the rows come from schemas written down from doc/configuration, so a value outside its documented
/// range is shown at the row and blocks saving. saving rewrites only the changed values and shows them
/// first. camera.json and physics.json are also saved by the game's own editors into the folder it runs
/// from; when that copy differs, the page compares both and can take the game's values over.
class ConfigurationPlugin : public Plugin
{
public:
   ConfigurationPlugin(GameSession& session, OutputLog& output);

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;

   void drawUi() override;

private:
   void drawFileList();
   void drawBuildChoice();
   void drawEntry(std::size_t index);
   void drawEditor();
   void drawToolbar();
   void drawLayerHints();
   void drawDeployedDifferences();
   void drawSaveConfirmation();
   void drawResetConfirmation();

   void selectEntry(std::size_t index);
   void loadSelectedFile();
   void reloadWhenChangedOutside();
   void findDeployedDifferences();
   void saveDocument();
   void resetToDefaults();
   void useDeployedValues();

   [[nodiscard]] std::filesystem::path repositoryFile(const ConfigFileSchema& schema) const;
   [[nodiscard]] std::optional<std::filesystem::path> entryFile(const ConfigListEntry& entry) const;
   [[nodiscard]] std::filesystem::path deployedFile(const ConfigFileSchema& schema) const;
   [[nodiscard]] const ConfigListEntry& selectedEntry() const;

   GameSession& _session;
   OutputLog& _output;
   std::vector<ConfigListEntry> _entries;
   std::size_t _selected_index = 0;
   GameBuild _build = GameBuild::Development;

   std::unique_ptr<ConfigDocument> _document;
   ConfigEditor _editor;
   StatusMessage _status;

   /// \brief the frame the page was last drawn in, to notice it being shown again
   int _last_drawn_frame = 0;

   /// \brief how the game's saved copy in the deploy folder differs from the repository's file
   std::vector<JsonChange> _deployed_differences;

   bool _is_save_confirmation_requested = false;
   bool _is_reset_confirmation_requested = false;
};
