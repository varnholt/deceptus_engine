#pragma once

#include <filesystem>
#include <string>

#include "backgroundtask.h"
#include "musicconversion.h"
#include "widgets.h"
#include "workbenchplugin.h"

/// \brief converts mp3, wav, flac or ogg files into the ogg vorbis music the game plays
///
/// decoding and encoding are linked into the workbench, so no ffmpeg or other program is needed
class MusicConverterPlugin : public WorkbenchPlugin
{
public:
   MusicConverterPlugin();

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
   void drawConversion();
   void startConversion();
   void collectOutcome();

   std::filesystem::path _game_directory;  //!< the paths below are relative to it when they lie inside it
   std::string _input_path;
   std::string _output_path;  //!< set from the input whenever the input changes, then free to edit
   float _quality = default_music_quality;
   StatusMessage _status;
   BackgroundTask<ConversionOutcome> _conversion;  //!< decoding and encoding a song takes seconds, far longer than a frame
};
