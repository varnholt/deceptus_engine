#pragma once

#include <filesystem>
#include <string>

#include "backgroundtask.h"
#include "musicconversion.h"
#include "outputlog.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief converts mp3, wav, flac or ogg files into the ogg vorbis music the game plays, and
///        brings music to one loudness
///
/// decoding and encoding are linked into the workbench, so no ffmpeg or other program is needed
class MusicConverterPlugin : public WorkbenchPlugin
{
public:
   explicit MusicConverterPlugin(OutputLog& output);

   [[nodiscard]] std::string_view commandName() const override;
   [[nodiscard]] std::string_view title() const override;
   [[nodiscard]] std::string_view category() const override;
   [[nodiscard]] std::string_view description() const override;
   [[nodiscard]] char16_t icon() const override;
   void drawUi() override;
   [[nodiscard]] int runCommandLine(const CommandLine& command_line) override;
   void printUsage() const override;

private:
   void drawInput();
   void drawOutput();
   void drawLoudness();
   void drawConversion();
   void drawFolderNormalization();
   void startConversion();
   void startFolderNormalization();
   void collectOutcome();
   void collectFolderNormalization();

   OutputLog& _output;
   std::filesystem::path _game_directory;  //!< the paths below are relative to it when they lie inside it
   std::string _input_path;
   std::string _output_path;  //!< set from the input whenever the input changes, then free to edit
   float _quality = default_music_quality;
   bool _is_normalizing = false;  //!< whether a conversion brings the music to the target loudness
   double _target_lufs = default_loudness_target_lufs;
   std::string _normalization_folder;  //!< the folder normalize folder works on, data/music by default
   StatusMessage _status;
   StatusMessage _folder_status;
   BackgroundTask<ConversionOutcome> _conversion;  //!< decoding and encoding a song takes seconds, far longer than a frame
   BackgroundTask<TaskSummary> _folder_normalization;
};
