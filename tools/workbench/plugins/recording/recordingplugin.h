#pragma once

#include <deque>
#include <filesystem>
#include <string>
#include <vector>

#include "backgroundtask.h"
#include "gamelog.h"
#include "gamerecorder.h"
#include "mediaderivation.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief records the game into a lossless master and derives the publishable media from it
///
/// recording starts the windows game in a chosen level and window, waits until the level has
/// loaded and captures the window's client area at 60 frames per second while the game is played.
/// the stills, the readme screenshot, the thumbnail, the mp4 and the gifs are then cut from that
/// master, which can be done again with other choices without playing again
class RecordingPlugin : public WorkbenchPlugin
{
public:
   RecordingPlugin();

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;
   [[nodiscard]] int runCommandLine(const CommandLine& command_line) override;
   void printUsage() const override;

private:
   void drawSettings();
   void drawGameSection();
   void drawRecordingSection();
   void drawMediaSection();
   void drawAssetSection();
   void drawLog();
   void startRecording();
   void startMediaDerivation();
   void collectProgress();
   void addLogLine(std::string_view line);
   [[nodiscard]] bool isBusy() const;

   std::filesystem::path _data_directory;
   std::filesystem::path _repository_directory;  //!< where the game runs and the readme assets are installed
   std::string _game_executable;
   std::vector<std::string> _level_names;  //!< entries of levels.json
   int _selected_level_index = -1;         //!< index into _level_names, the main menu when negative
   bool _is_checkpoint_set = false;
   int _checkpoint_index = 0;
   int _window_width = 0;
   int _window_height = 0;
   double _duration_seconds = 0.0;
   double _settle_seconds = 0.0;
   bool _is_game_closed_afterwards = true;
   std::string _output_directory;

   std::string _master_path;
   std::string _still_seconds_text;
   bool _is_hero_still_set = false;
   double _hero_still_seconds = 0.0;
   int _frame_rate_index = 0;  //!< index into valid_gif_frame_rates
   bool _is_start_set = false;
   double _start_seconds = 0.0;
   bool _is_duration_set = false;
   double _animation_duration_seconds = 0.0;
   bool _is_gif_width_set = false;
   int _gif_width = 0;
   MediaSettings _media_settings;  //!< the asset choices and budgets edited on the page
   bool _is_installed = false;     //!< copies the readme assets into doc/screenshots

   GameRecorder _recorder;
   BackgroundTask _derivation;
   std::deque<GameLogLine> _log_lines;
   StatusMessage _status;
};
