#pragma once

#include <deque>
#include <filesystem>
#include <string>
#include <vector>

#include "childprocess.h"
#include "filepicker.h"
#include "gamelog.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief starts the game in a chosen level with chosen window settings and shows its log
///
/// the choices reach the game as its launch configuration, a json file named by an environment
/// variable that is set for the game process only; the player's own settings stay untouched
class PlayPlugin : public WorkbenchPlugin
{
public:
   PlayPlugin();

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;

private:
   void drawSettings();
   void drawGameSection();
   void drawStartSection();
   void drawWindowSection();
   void drawLog();
   void startGame();
   void collectOutput();
   void addLogLine(std::string_view raw_line);

   std::filesystem::path _data_directory;
   std::filesystem::path _game_executable;  //!< empty until found next to the data directory or picked
   FilePicker _executable_picker{".exe"};
   std::vector<std::string> _level_names;  //!< entries of levels.json
   int _selected_level_index = -1;         //!< index into _level_names, the main menu when negative
   bool _is_checkpoint_set = false;
   int _checkpoint_index = 0;
   bool _is_windowed = true;  //!< starts the game in a window whatever the player chose
   bool _is_window_size_set = false;
   int _window_width = 0;
   int _window_height = 0;

   ChildProcess _game;
   std::deque<GameLogLine> _log_lines;
   std::string _log_filter;
   bool _is_auto_scrolling = true;
   StatusMessage _status;
};
