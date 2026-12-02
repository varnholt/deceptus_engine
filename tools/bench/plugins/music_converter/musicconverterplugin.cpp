#include "musicconverterplugin.h"

#include <algorithm>
#include <format>
#include <iostream>
#include <optional>
#include <vector>

#include "imgui.h"

#include "audiobackup.h"
#include "commandline.h"
#include "foldernormalization.h"
#include "icons.h"
#include "numberparsing.h"
#include "oggvorbisencoder.h"
#include "pathinput.h"
#include "toolname.h"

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

constexpr auto loudness_target_step = 0.5;
constexpr auto loudness_target_fast_step = 1.0;

constexpr auto progress_bar_width = -1.0f;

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

/// \brief "input -9.8 LUFS, peak -0.1 dBFS, gain -6.2 dB", or the input's loudness alone without normalization
std::string describeLevel(const ConvertedMusic& music, bool is_normalizing)
{
   const auto input_level =
      std::format("input {}, peak {}", describeLoudness(music._input_loudness), describeSamplePeak(music._input_loudness));
   if (!is_normalizing)
   {
      return input_level;
   }

   if (!music._input_loudness._integrated_lufs.has_value())
   {
      return input_level + ", not normalized";
   }

   return std::format("{}, {}", input_level, describeGain(music._applied_gain));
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

std::filesystem::path gameMusicDirectory()
{
   const auto game_directory = gameDirectory();
   return game_directory.empty() ? std::filesystem::path{} : (game_directory / game_music_directory).lexically_normal();
}

int convertFromCommandLine(const CommandLine& command_line, float quality)
{
   const auto& positional_arguments = command_line.positionalArguments();
   const auto is_normalizing = command_line.hasOption("normalize", "n");
   const auto target_lufs = loudnessTargetFromOption(command_line.optionValue("normalize", "n"));
   if (positional_arguments.empty() || (positional_arguments.size() > maximum_positional_argument_count) || !target_lufs.has_value())
   {
      return exit_code_bad_arguments;
   }

   const std::filesystem::path input_path = positional_arguments.front();
   const auto chosen_output_path = (positional_arguments.size() == maximum_positional_argument_count)
                                      ? std::filesystem::path{positional_arguments.back()}
                                      : defaultOutputPath(input_path, gameMusicDirectory());

   // the game directory and data/music meet with mixed separators otherwise
   const auto output_path = chosen_output_path.lexically_normal();
   const auto gain = is_normalizing ? GainChoice{LoudnessTarget{._lufs = *target_lufs}} : GainChoice{};

   std::cout << "[x] converting " << input_path.string() << " to " << output_path.string() << " at quality " << quality;
   if (is_normalizing)
   {
      std::cout << std::format(", normalized to {:.1f} LUFS", *target_lufs);
   }
   std::cout << std::endl;

   const auto converted = convertToOggVorbis(
      {._input_path = input_path, ._output_path = output_path, ._quality = quality, ._gain = gain}, {}, [](float /*fraction*/) {}
   );
   if (!converted.has_value())
   {
      std::cerr << "[!] " << converted.error()._message << std::endl;
      return exit_code_conversion_failed;
   }

   std::cout << "[x] wrote " << output_path.string() << ": " << describeConvertedMusic(*converted) << "; "
             << describeLevel(*converted, is_normalizing) << std::endl;
   return exit_code_success;
}

int normalizeFolderFromCommandLine(const CommandLine& command_line, float quality)
{
   const auto folder_option = command_line.optionValue("normalize-folder", "");
   const auto folder = folder_option.has_value() ? std::filesystem::path{*folder_option} : gameMusicDirectory();
   const auto target_lufs = loudnessTargetFromOption(command_line.optionValue("target", "t"));
   if (folder.empty() || !command_line.positionalArguments().empty() || !target_lufs.has_value())
   {
      return exit_code_bad_arguments;
   }

   ConsoleProgressReport report;
   const auto summary = normalizeFolder(
      {._folder = folder, ._target_lufs = *target_lufs, ._quality = quality, ._backup_directory = newAudioBackupDirectory()}, report
   );
   if (!summary.has_value())
   {
      std::cerr << "[!] " << summary.error() << std::endl;
      return exit_code_conversion_failed;
   }

   std::cout << "[x] " << *summary << std::endl;
   return exit_code_success;
}
}  // namespace

MusicConverterPlugin::MusicConverterPlugin(OutputLog& output)
    : _output(output), _game_directory(gameDirectory()), _normalization_folder(game_music_directory)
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
   return "Converts an mp3, wav, flac or ogg file into the Ogg Vorbis music the game plays, and brings music to one loudness.";
}

char16_t MusicConverterPlugin::icon() const
{
   return Icon::music;
}

void MusicConverterPlugin::drawUi()
{
   collectOutcome();
   collectFolderNormalization();

   ImGui::SeparatorText("Input");
   drawInput();

   ImGui::SeparatorText("Output");
   drawOutput();

   ImGui::SeparatorText("Loudness");
   drawLoudness();

   ImGui::SeparatorText("Conversion");
   drawConversion();

   ImGui::SeparatorText("Normalize Folder");
   drawFolderNormalization();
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

   drawHint("5 is what ffmpeg -qscale:a 5 encodes at, about 160 kbit/s for stereo music. Higher sounds better and makes larger files.");
}

void MusicConverterPlugin::drawLoudness()
{
   ImGui::Checkbox("Normalize loudness", &_is_normalizing);

   if (ImGui::InputDouble("Target (LUFS)", &_target_lufs, loudness_target_step, loudness_target_fast_step, "%.1f"))
   {
      _target_lufs = clampLoudnessTarget(_target_lufs);
   }

   drawHint(
      std::format(
         "The integrated loudness after EBU R128. The gain never lifts the sample peak above {:.0f} dBFS, so a quiet song with loud "
         "peaks may stay below the target; the output says so. Normalize Folder uses the same target and quality.",
         peak_ceiling_dbfs
      )
   );
}

void MusicConverterPlugin::drawConversion()
{
   if (_conversion.isRunning())
   {
      ImGui::ProgressBar(_conversion.progress()._fraction, {progress_bar_width, 0.0f});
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

void MusicConverterPlugin::drawFolderNormalization()
{
   inputPath("Folder", _normalization_folder, {._purpose = FilePicker::Purpose::Folder, ._relative_to = _game_directory});

   if (_folder_normalization.isRunning())
   {
      ImGui::ProgressBar(_folder_normalization.progress()._fraction, {progress_bar_width, 0.0f});
      if (iconButton(Icon::cancel, "Cancel##folder"))
      {
         _folder_normalization.requestStop();
      }
      return;
   }

   ImGui::BeginDisabled(_normalization_folder.empty() || _conversion.isRunning());
   if (iconButton(Icon::refresh, "Normalize Folder"))
   {
      startFolderNormalization();
   }
   ImGui::EndDisabled();

   drawStatusMessage(_folder_status);
   drawHint(
      std::format(
         "Encodes every ogg file again whose loudness is more than {:.1f} LU off the target, in place. The replaced files are kept in "
         "{}. Each file's loudness before and after goes to the output.",
         normalization_tolerance_lu,
         (audioBackupsDirectory() / "<date-time>").string()
      )
   );
}

void MusicConverterPlugin::startConversion()
{
   // an absolute path stays as it is when joined, a relative one is a data path in the game directory
   const MusicConversionRequest request{
      ._input_path = _game_directory / _input_path,
      ._output_path = _game_directory / _output_path,
      ._quality = _quality,
      ._gain = _is_normalizing ? GainChoice{LoudnessTarget{._lufs = _target_lufs}} : GainChoice{},
   };
   _conversion.start(
      [request](ProgressReport& report)
      { return convertToOggVorbis(request, report.stopToken(), [&report](float fraction) { report.setFraction(fraction); }); }
   );
   _status = {};
}

void MusicConverterPlugin::startFolderNormalization()
{
   const FolderNormalizationRequest request{
      ._folder = _game_directory / _normalization_folder,
      ._target_lufs = _target_lufs,
      ._quality = _quality,
      ._backup_directory = newAudioBackupDirectory(),
   };
   _output.beginSection(std::format("normalize {} to {:.1f} LUFS", _normalization_folder, _target_lufs));
   _folder_normalization.start([request](ProgressReport& report) { return normalizeFolder(request, report); });
   _folder_status = StatusMessage::information("Normalizing...");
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
      const auto& music = outcome->value();
      const auto summary = std::format("Wrote {}: {}", _output_path, describeConvertedMusic(music));
      const auto level = describeLevel(music, _is_normalizing);
      _status = StatusMessage::success(std::format("{}; {}", summary, level));

      _output.beginSection(std::format("convert_music {}", _input_path));
      _output.add(summary, LogLine::Level::Information);
      _output.add(level, music._applied_gain._is_limited_by_peak ? LogLine::Level::Warning : LogLine::Level::Information);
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

void MusicConverterPlugin::collectFolderNormalization()
{
   for (const auto& line : _folder_normalization.takeLines())
   {
      _output.add(line._text, line._level);
   }

   const auto summary = _folder_normalization.takeResult();
   if (!summary.has_value())
   {
      return;
   }

   if (summary->has_value())
   {
      _folder_status = StatusMessage::success(summary->value());
      _output.add(summary->value(), LogLine::Level::Information);
      return;
   }

   _folder_status = StatusMessage::error(summary->error());
   _output.add(summary->error(), LogLine::Level::Error);
   _output.requestAttention();
}

int MusicConverterPlugin::runCommandLine(const CommandLine& command_line)
{
   const auto quality_text = command_line.optionValue("quality", "q");
   const auto quality = quality_text.has_value() ? parseQuality(*quality_text) : std::optional{default_music_quality};
   if (!quality.has_value())
   {
      printUsage();
      return exit_code_bad_arguments;
   }

   const auto exit_code = command_line.hasOption("normalize-folder", "") ? normalizeFolderFromCommandLine(command_line, *quality)
                                                                         : convertFromCommandLine(command_line, *quality);
   if (exit_code == exit_code_bad_arguments)
   {
      printUsage();
   }

   return exit_code;
}

void MusicConverterPlugin::printUsage() const
{
   std::cout << std::format(
      "usage: {} convert_music <input> [<output.ogg>] [--quality=<-1 to 10>] [--normalize[=<lufs>]]\n"
      "       {} convert_music --normalize-folder [<folder>] [--target=<lufs>] [--quality=<-1 to 10>]\n"
      "\n"
      "converts an mp3, wav, flac or ogg file into ogg vorbis, the format the game plays music in.\n"
      "an existing output file is replaced.\n"
      "\n"
      "options:\n"
      "  <output.ogg>               file to write\n"
      "                             (default: data/music/<input name>.ogg, the data directory searched from\n"
      "                             the current directory up; next to the input when there is none)\n"
      "  -q, --quality <value>      vorbis quality on the scale of oggenc -q and ffmpeg -qscale:a\n"
      "                             (default: {}, about 160 kbit/s for stereo)\n"
      "  -n, --normalize[=<lufs>]   brings the music to this integrated loudness (default: {}), as far as\n"
      "                             the sample peak stays at or below {} dBFS. a target is written with '=';\n"
      "                             without one, put --normalize after the files\n"
      "  --normalize-folder [<folder>]\n"
      "                             encodes every ogg file of the folder again that is more than {} LU off\n"
      "                             the target, in place (default folder: {}); replaced files are\n"
      "                             kept in {}\n"
      "  -t, --target=<lufs>        the target of --normalize-folder (default: {})\n",
      tool_name,
      tool_name,
      default_music_quality,
      default_loudness_target_lufs,
      peak_ceiling_dbfs,
      normalization_tolerance_lu,
      game_music_directory,
      (audioBackupsDirectory() / "<date-time>").string(),
      default_loudness_target_lufs
   );
}
