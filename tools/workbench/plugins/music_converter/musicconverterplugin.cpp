#include "musicconverterplugin.h"

#include <format>
#include <iostream>
#include <optional>
#include <vector>

#include "imgui.h"

#include "commandline.h"
#include "icons.h"
#include "numberparsing.h"
#include "oggvorbisencoder.h"
#include "pathinput.h"
#include "theme.h"

namespace
{
// the formats sfml's audio module decodes
const std::vector<std::string> input_extensions{".mp3", ".wav", ".flac", ".ogg"};

// relative to the game directory; the game looks for its music there
constexpr auto game_music_directory = "data/music";
constexpr auto bits_per_byte = 8.0;
constexpr auto bits_per_kilobit = 1000.0;
constexpr auto seconds_per_minute = 60;

// the input, optionally followed by the output
constexpr auto maximum_positional_argument_count = 2u;

enum ExitCode
{
   exit_code_conversion_failed = 2,
};

std::string describeChannels(unsigned channel_count)
{
   return (channel_count == 1) ? std::string{"mono"} : std::string{"stereo"};
}

std::string describeDuration(double seconds)
{
   const auto whole_seconds = static_cast<int>(seconds);
   return std::format("{}:{:02}", whole_seconds / seconds_per_minute, whole_seconds % seconds_per_minute);
}

/// \brief "3:12, 44100 Hz stereo, 160 kbit/s": what an artist checks after converting
std::string describeConvertedMusic(const ConvertedMusic& music)
{
   const auto seconds = durationInSeconds(music);
   const auto kilobits_per_second =
      (seconds > 0.0) ? ((static_cast<double>(music._file_size) * bits_per_byte) / bits_per_kilobit / seconds) : 0.0;

   return std::format(
      "{}, {} Hz {}, {:.0f} kbit/s",
      describeDuration(seconds),
      music._sample_rate,
      describeChannels(music._channel_count),
      kilobits_per_second
   );
}

std::optional<float> parseQuality(const std::string& text)
{
   const auto quality = parseNumber<float>(text);
   if (!quality.has_value() || (*quality < minimum_vorbis_quality) || (*quality > maximum_vorbis_quality))
   {
      return std::nullopt;
   }

   return quality;
}
}  // namespace

MusicConverterPlugin::MusicConverterPlugin() : _game_directory(gameDirectory())
{
}

std::string_view MusicConverterPlugin::commandName() const
{
   return "convert_music";
}

std::string_view MusicConverterPlugin::title() const
{
   return "Music Converter";
}

std::string_view MusicConverterPlugin::category() const
{
   return "audio";
}

std::string_view MusicConverterPlugin::description() const
{
   return "Converts an mp3, wav, flac or ogg file into the Ogg Vorbis music the game plays.";
}

char16_t MusicConverterPlugin::icon() const
{
   return Icon::music;
}

void MusicConverterPlugin::drawUi()
{
   collectOutcome();

   ImGui::SeparatorText("Input");
   drawInput();

   ImGui::SeparatorText("Output");
   drawOutput();

   ImGui::SeparatorText("Conversion");
   drawConversion();
}

void MusicConverterPlugin::drawInput()
{
   if (!inputPath("File", _input_path, {._extensions = input_extensions, ._relative_to = _game_directory}))
   {
      return;
   }

   // the field holds data paths relative to the game directory
   const auto music_directory = _game_directory.empty() ? std::filesystem::path{} : std::filesystem::path{game_music_directory};
   _output_path = defaultOutputPath(_input_path, music_directory).generic_string();
}

void MusicConverterPlugin::drawOutput()
{
   inputPath("File", _output_path, {._extensions = {".ogg"}, ._purpose = FilePicker::Purpose::Save, ._relative_to = _game_directory});
   ImGui::SliderFloat("Quality", &_quality, minimum_vorbis_quality, maximum_vorbis_quality, "%.1f");

   ImGui::PushStyleColor(ImGuiCol_Text, dimTextColour());
   ImGui::TextWrapped(
      "5 is what ffmpeg -qscale:a 5 encodes at, about 160 kbit/s for stereo music. Higher sounds better and makes larger files."
   );
   ImGui::PopStyleColor();
}

void MusicConverterPlugin::drawConversion()
{
   if (_conversion.isRunning())
   {
      ImGui::ProgressBar(_conversion.progress()._fraction, {-1.0f, 0.0f});
      if (iconButton(Icon::cancel, "Cancel"))
      {
         _conversion.requestStop();
      }
      return;
   }

   ImGui::BeginDisabled(_input_path.empty() || _output_path.empty());
   if (iconButton(Icon::music, "Convert", ButtonRole::Primary))
   {
      startConversion();
   }
   ImGui::EndDisabled();

   drawStatusMessage(_status);
}

void MusicConverterPlugin::startConversion()
{
   // an absolute path stays as it is when joined, a relative one is a data path in the game directory
   const MusicConversionRequest request{
      ._input_path = _game_directory / _input_path, ._output_path = _game_directory / _output_path, ._quality = _quality
   };
   _conversion.start(
      [request](ProgressReport& report)
      { return convertToOggVorbis(request, report.stopToken(), [&report](float fraction) { report.setFraction(fraction); }); }
   );
   _status = {};
}

void MusicConverterPlugin::collectOutcome()
{
   const auto outcome = _conversion.takeResult();
   if (!outcome.has_value())
   {
      return;
   }

   if (outcome->has_value())
   {
      _status = StatusMessage::success(std::format("Wrote {}: {}", _output_path, describeConvertedMusic(outcome->value())));
   }
   else if (outcome->error()._was_cancelled)
   {
      _status = StatusMessage::information(outcome->error()._message);
   }
   else
   {
      _status = StatusMessage::error(outcome->error()._message);
   }
}

int MusicConverterPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto& positional_arguments = command_line.positionalArguments();
   const auto quality_text = command_line.optionValue("quality", "q");
   const auto quality = quality_text.has_value() ? parseQuality(*quality_text) : std::optional{default_music_quality};
   if (positional_arguments.empty() || (positional_arguments.size() > maximum_positional_argument_count) || !quality.has_value())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   const std::filesystem::path input_path = positional_arguments.front();
   const auto game_directory = gameDirectory();
   const auto music_directory = game_directory.empty() ? std::filesystem::path{} : (game_directory / game_music_directory);
   const auto chosen_output_path = (positional_arguments.size() == maximum_positional_argument_count)
                                      ? std::filesystem::path{positional_arguments.back()}
                                      : defaultOutputPath(input_path, music_directory);

   // the game directory and data/music meet with mixed separators otherwise
   const auto output_path = chosen_output_path.lexically_normal();

   std::cout << "[x] converting " << input_path.string() << " to " << output_path.string() << " at quality " << *quality << std::endl;

   const auto converted =
      convertToOggVorbis({._input_path = input_path, ._output_path = output_path, ._quality = *quality}, {}, [](float /*fraction*/) {});
   if (!converted.has_value())
   {
      std::cerr << "[!] " << converted.error()._message << std::endl;
      return exit_code_conversion_failed;
   }

   std::cout << "[x] wrote " << output_path.string() << ": " << describeConvertedMusic(*converted) << std::endl;
   return exit_code_success;
}

void MusicConverterPlugin::printUsage() const
{
   std::cout << "usage: workbench convert_music <input> [<output.ogg>] [--quality=<-1 to 10>]\n"
                "\n"
                "converts an mp3, wav, flac or ogg file into ogg vorbis, the format the game plays music in.\n"
                "an existing output file is replaced.\n"
                "\n"
                "options:\n"
                "  <output.ogg>            file to write\n"
                "                          (default: data/music/<input name>.ogg, the data directory searched from\n"
                "                          the current directory up; next to the input when there is none)\n"
                "  -q, --quality <value>   vorbis quality on the scale of oggenc -q and ffmpeg -qscale:a\n"
                "                          (default: 5, about 160 kbit/s for stereo)\n";
}
