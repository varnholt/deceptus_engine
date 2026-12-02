#include "musicconversion.h"

#include <algorithm>
#include <format>
#include <span>

#include "decodedaudio.h"
#include "numberparsing.h"
#include "oggvorbisencoder.h"

namespace
{
// about a tenth of a second of 48 kHz stereo; small enough that progress and cancelling react at once
constexpr auto frames_per_chunk = 4096u;

// decoding and encoding take about as long, so each fills half of the progress
constexpr auto decoding_share_of_progress = 0.5f;

constexpr auto ogg_extension = ".ogg";
constexpr auto partial_file_suffix = ".part";

// targets outside this range are typing mistakes: -70 LUFS is the absolute gate, and music
// louder than -5 LUFS cannot keep its peaks below the ceiling
constexpr auto quietest_loudness_target_lufs = -40.0;
constexpr auto loudest_loudness_target_lufs = -5.0;

ConversionFailure toConversionFailure(const DecodingFailure& failure)
{
   return {
      ._message = failure._was_cancelled ? std::string{"The conversion was cancelled."} : failure._message,
      ._was_cancelled = failure._was_cancelled
   };
}

/// \brief the gain the request asks for, given what the input measured
LoudnessGain chooseGain(const GainChoice& gain_choice, const LoudnessMeasurement& measurement)
{
   if (const auto* target = std::get_if<LoudnessTarget>(&gain_choice))
   {
      // a sound without a measurable loudness keeps its level
      return normalizationGain(measurement, target->_lufs).value_or(LoudnessGain{});
   }

   if (const auto* fixed_gain = std::get_if<FixedGain>(&gain_choice))
   {
      return limitGainToPeakCeiling(fixed_gain->_decibels, measurement);
   }

   return {};
}

std::expected<void, ConversionFailure> encodeAll(
   const DecodedAudio& audio,
   const std::filesystem::path& output_path,
   float quality,
   std::stop_token stop_token,
   const ConversionProgress& report_progress
)
{
   auto encoder = OggVorbisEncoder::create(output_path, audio._channel_count, audio._sample_rate, quality);
   if (!encoder.has_value())
   {
      return std::unexpected(ConversionFailure{._message = encoder.error()});
   }

   const std::span samples{audio._samples};
   const auto chunk_sample_count = static_cast<std::size_t>(frames_per_chunk) * audio._channel_count;
   for (auto first_sample = std::size_t{0}; first_sample < samples.size(); first_sample += chunk_sample_count)
   {
      if (stop_token.stop_requested())
      {
         return std::unexpected(ConversionFailure{._message = "The conversion was cancelled.", ._was_cancelled = true});
      }

      const auto chunk = samples.subspan(first_sample, std::min(chunk_sample_count, samples.size() - first_sample));
      encoder->write(chunk);
      report_progress(static_cast<float>(first_sample + chunk.size()) / static_cast<float>(samples.size()));
   }

   if (!encoder->finish())
   {
      return std::unexpected(ConversionFailure{._message = "Could not write " + output_path.string()});
   }

   return {};
}

std::expected<ConvertedMusic, ConversionFailure> convertIntoFile(
   const MusicConversionRequest& request,
   const std::filesystem::path& written_path,
   std::stop_token stop_token,
   const ConversionProgress& report_progress
)
{
   auto audio = decodeAudioFile(
      request._input_path, stop_token, [&report_progress](float fraction) { report_progress(fraction * decoding_share_of_progress); }
   );
   if (!audio.has_value())
   {
      return std::unexpected(toConversionFailure(audio.error()));
   }

   const auto input_loudness = measureLoudness(audio->_samples, audio->_channel_count, audio->_sample_rate);
   const auto gain = chooseGain(request._gain, input_loudness);
   if (gain._decibels != 0.0)
   {
      applyGain(audio->_samples, gain._decibels);
   }

   const auto encoded = encodeAll(
      *audio,
      written_path,
      request._quality,
      stop_token,
      [&report_progress](float fraction) { report_progress(decoding_share_of_progress + (fraction * (1.0f - decoding_share_of_progress))); }
   );
   if (!encoded.has_value())
   {
      return std::unexpected(encoded.error());
   }

   return ConvertedMusic{
      ._frame_count = frameCount(*audio),
      ._sample_rate = audio->_sample_rate,
      ._channel_count = audio->_channel_count,
      ._input_loudness = input_loudness,
      ._applied_gain = gain,
   };
}

/// \brief copies the file about to be replaced, so a level change can be taken back
std::expected<void, ConversionFailure> backUp(const std::filesystem::path& path, const std::filesystem::path& backup_path)
{
   std::error_code error;
   if (backup_path.empty() || !std::filesystem::exists(path, error))
   {
      return {};
   }

   if (backup_path.has_parent_path())
   {
      std::filesystem::create_directories(backup_path.parent_path(), error);
   }

   std::filesystem::copy_file(path, backup_path, std::filesystem::copy_options::overwrite_existing, error);
   if (error)
   {
      return std::unexpected(ConversionFailure{._message = "Could not back up " + path.string() + " to " + backup_path.string()});
   }

   return {};
}
}  // namespace

std::expected<ConvertedMusic, ConversionFailure>
convertToOggVorbis(const MusicConversionRequest& request, std::stop_token stop_token, const ConversionProgress& report_progress)
{
   std::error_code error;
   if (request._output_path.has_parent_path())
   {
      std::filesystem::create_directories(request._output_path.parent_path(), error);
   }

   // the input is decoded completely before the rename, so converting a file onto itself works as well
   auto partial_path = request._output_path;
   partial_path += partial_file_suffix;
   auto converted = convertIntoFile(request, partial_path, stop_token, report_progress);
   if (converted.has_value())
   {
      const auto backed_up = backUp(request._output_path, request._backup_path);
      if (!backed_up.has_value())
      {
         converted = std::unexpected(backed_up.error());
      }
   }

   if (!converted.has_value())
   {
      std::filesystem::remove(partial_path, error);
      return converted;
   }

   std::filesystem::rename(partial_path, request._output_path, error);
   if (error)
   {
      std::filesystem::remove(partial_path, error);
      return std::unexpected(ConversionFailure{._message = "Could not replace " + request._output_path.string()});
   }

   converted->_file_size = std::filesystem::file_size(request._output_path, error);
   return converted;
}

std::filesystem::path defaultOutputPath(const std::filesystem::path& input_path, const std::filesystem::path& music_directory)
{
   if (music_directory.empty())
   {
      return std::filesystem::path{input_path}.replace_extension(ogg_extension);
   }

   return music_directory / input_path.stem().concat(ogg_extension);
}

double durationInSeconds(const ConvertedMusic& music)
{
   return (music._sample_rate > 0) ? (static_cast<double>(music._frame_count) / music._sample_rate) : 0.0;
}

double clampLoudnessTarget(double target_lufs)
{
   return std::clamp(target_lufs, quietest_loudness_target_lufs, loudest_loudness_target_lufs);
}

std::optional<double> loudnessTargetFromOption(const std::optional<std::string>& value)
{
   if (!value.has_value())
   {
      return default_loudness_target_lufs;
   }

   const auto target = parseNumber<double>(*value);
   if (!target.has_value() || (clampLoudnessTarget(*target) != *target))
   {
      return std::nullopt;
   }

   return target;
}

std::string describeLoudness(const LoudnessMeasurement& measurement)
{
   if (measurement._integrated_lufs.has_value())
   {
      return std::format("{:.1f} LUFS", *measurement._integrated_lufs);
   }

   return (measurement._block_count == 0) ? std::string{"too short"} : std::string{"silent"};
}

std::string describeSamplePeak(const LoudnessMeasurement& measurement)
{
   return measurement._sample_peak_dbfs.has_value() ? std::format("{:.1f} dBFS", *measurement._sample_peak_dbfs) : std::string{"silent"};
}

std::string describeGain(const LoudnessGain& gain)
{
   const auto description = std::format("gain {:+.1f} dB", gain._decibels);
   if (!gain._is_limited_by_peak)
   {
      return description;
   }

   return std::format("{}, reduced to keep the peak at {:.0f} dBFS", description, peak_ceiling_dbfs);
}
