#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <stop_token>
#include <string>
#include <vector>

/// \brief a whole sound file decoded into memory
///
/// measuring loudness needs every sample before the gain can be chosen, so normalizing decodes the
/// file completely first; a song of four minutes takes about 40 MB
struct DecodedAudio
{
   std::vector<std::int16_t> _samples;  //!< one per channel for each frame in turn
   unsigned _channel_count = 0;
   unsigned _sample_rate = 0;
};

/// \brief why a file was not decoded
struct DecodingFailure
{
   std::string _message;
   bool _was_cancelled = false;  //!< stopped on request rather than failed
};

//! receives the share of the file decoded so far, from 0 to 1
using DecodingProgress = std::function<void(float fraction)>;

/// \brief decodes an mp3, wav, flac or ogg file, the formats sfml's audio module reads
[[nodiscard]] std::expected<DecodedAudio, DecodingFailure>
decodeAudioFile(const std::filesystem::path& path, std::stop_token stop_token, const DecodingProgress& report_progress);

/// \brief samples per channel
[[nodiscard]] std::uint64_t frameCount(const DecodedAudio& audio);

/// \brief the play time in seconds
[[nodiscard]] double durationInSeconds(const DecodedAudio& audio);
