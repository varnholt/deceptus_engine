#include "decodedaudio.h"

#include <algorithm>
#include <format>

#include <SFML/Audio/InputSoundFile.hpp>

namespace
{
// about a tenth of a second of 48 kHz stereo; small enough that progress and cancelling react at once
constexpr auto frames_per_chunk = 4096u;

// the loudness measure and the encoder know the weights and order of mono and stereo only
constexpr auto maximum_channel_count = 2u;
}  // namespace

std::expected<DecodedAudio, DecodingFailure>
decodeAudioFile(const std::filesystem::path& path, std::stop_token stop_token, const DecodingProgress& report_progress)
{
   sf::InputSoundFile input;
   if (!input.openFromFile(path))
   {
      return std::unexpected(DecodingFailure{._message = "Could not read " + path.string() + " as mp3, wav, flac or ogg."});
   }

   DecodedAudio audio{._channel_count = input.getChannelCount(), ._sample_rate = input.getSampleRate()};
   if ((audio._channel_count == 0) || (audio._channel_count > maximum_channel_count))
   {
      return std::unexpected(
         DecodingFailure{
            ._message = std::format("{} has {} channels; only mono and stereo are supported.", path.string(), audio._channel_count)
         }
      );
   }

   // every decoder knows the length up front; reading past it makes the wav decoder report an error
   const auto total_sample_count = input.getSampleCount();
   audio._samples.resize(static_cast<std::size_t>(total_sample_count));
   const auto chunk_sample_count = static_cast<std::uint64_t>(frames_per_chunk) * audio._channel_count;
   std::uint64_t read_sample_count = 0;

   while (read_sample_count < total_sample_count)
   {
      if (stop_token.stop_requested())
      {
         return std::unexpected(DecodingFailure{._message = "Cancelled.", ._was_cancelled = true});
      }

      const auto wanted_sample_count = std::min(chunk_sample_count, total_sample_count - read_sample_count);
      const auto got_sample_count = input.read(audio._samples.data() + read_sample_count, wanted_sample_count);

      // a truncated file ends before its announced length
      if (got_sample_count == 0)
      {
         break;
      }

      read_sample_count += got_sample_count;
      report_progress(static_cast<float>(read_sample_count) / static_cast<float>(total_sample_count));
   }

   audio._samples.resize(static_cast<std::size_t>(read_sample_count));
   return audio;
}

std::uint64_t frameCount(const DecodedAudio& audio)
{
   return (audio._channel_count > 0) ? (audio._samples.size() / audio._channel_count) : 0;
}

double durationInSeconds(const DecodedAudio& audio)
{
   return (audio._sample_rate > 0) ? (static_cast<double>(frameCount(audio)) / audio._sample_rate) : 0.0;
}
