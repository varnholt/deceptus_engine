#include "musicconversion.h"

#include <algorithm>
#include <span>
#include <vector>

#include <SFML/Audio/InputSoundFile.hpp>

#include "oggvorbisencoder.h"

namespace
{
// about a tenth of a second of 48 kHz stereo; small enough that progress and cancelling react at once
constexpr auto frames_per_chunk = 4096u;

constexpr auto ogg_extension = ".ogg";
constexpr auto partial_file_suffix = ".part";

std::expected<ConvertedMusic, ConversionFailure> encodeAll(
   sf::InputSoundFile& input,
   const std::filesystem::path& output_path,
   float quality,
   std::stop_token stop_token,
   const ConversionProgress& report_progress
)
{
   const auto channel_count = input.getChannelCount();
   const auto sample_rate = input.getSampleRate();

   auto encoder = OggVorbisEncoder::create(output_path, channel_count, sample_rate, quality);
   if (!encoder.has_value())
   {
      return std::unexpected(ConversionFailure{._message = encoder.error()});
   }

   // every decoder knows the length up front; reading past it makes the wav decoder report an error
   const auto total_sample_count = input.getSampleCount();
   std::vector<std::int16_t> samples(static_cast<std::size_t>(frames_per_chunk) * channel_count);
   std::uint64_t read_sample_count = 0;

   while (read_sample_count < total_sample_count)
   {
      if (stop_token.stop_requested())
      {
         return std::unexpected(ConversionFailure{._message = "The conversion was cancelled.", ._was_cancelled = true});
      }

      const auto wanted_sample_count = std::min<std::uint64_t>(samples.size(), total_sample_count - read_sample_count);
      const auto chunk_sample_count = input.read(samples.data(), wanted_sample_count);

      // a truncated file ends before its announced length
      if (chunk_sample_count == 0)
      {
         break;
      }

      encoder->write(std::span{samples}.first(static_cast<std::size_t>(chunk_sample_count)));
      read_sample_count += chunk_sample_count;
      report_progress(static_cast<float>(read_sample_count) / static_cast<float>(total_sample_count));
   }

   if (!encoder->finish())
   {
      return std::unexpected(ConversionFailure{._message = "Could not write " + output_path.string()});
   }

   return ConvertedMusic{._frame_count = read_sample_count / channel_count, ._sample_rate = sample_rate, ._channel_count = channel_count};
}

std::expected<ConvertedMusic, ConversionFailure> convertIntoFile(
   const MusicConversionRequest& request,
   const std::filesystem::path& written_path,
   std::stop_token stop_token,
   const ConversionProgress& report_progress
)
{
   sf::InputSoundFile input;
   if (!input.openFromFile(request._input_path))
   {
      return std::unexpected(
         ConversionFailure{._message = "Could not read " + request._input_path.string() + " as mp3, wav, flac or ogg."}
      );
   }

   return encodeAll(input, written_path, request._quality, stop_token, report_progress);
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

   // the input is closed before the rename, so converting a file onto itself works as well
   auto partial_path = request._output_path;
   partial_path += partial_file_suffix;
   auto converted = convertIntoFile(request, partial_path, stop_token, report_progress);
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
