#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <stop_token>
#include <string>

//! the quality `ffmpeg -qscale:a 5` encodes at, about 160 kbit/s for stereo at 44.1 kHz
constexpr auto default_music_quality = 5.0f;

/// \brief which file becomes which ogg vorbis file, and how good it sounds
struct MusicConversionRequest
{
   std::filesystem::path _input_path;       //!< an mp3, wav, flac or ogg file
   std::filesystem::path _output_path;      //!< the ogg vorbis file written; an existing one is replaced
   float _quality = default_music_quality;  //!< on the scale of `oggenc -q` and `ffmpeg -qscale:a`
};

/// \brief what was written, for the summary after a conversion
struct ConvertedMusic
{
   std::uint64_t _frame_count = 0;  //!< samples per channel
   unsigned _sample_rate = 0;
   unsigned _channel_count = 0;
   std::uintmax_t _file_size = 0;  //!< of the written file, in bytes
};

/// \brief why a conversion wrote no file
struct ConversionFailure
{
   std::string _message;
   bool _was_cancelled = false;  //!< stopped on request rather than failed
};

//! the converted file, or why there is none
using ConversionOutcome = std::expected<ConvertedMusic, ConversionFailure>;

//! receives the share of the input converted so far, from 0 to 1
using ConversionProgress = std::function<void(float fraction)>;

/// \brief decodes an audio file and encodes it as ogg vorbis, the format the game plays music in
///
/// the file is written under a temporary name and renamed when complete, so a failed or
/// cancelled conversion leaves an existing output untouched. runs on the calling thread.
[[nodiscard]] ConversionOutcome
convertToOggVorbis(const MusicConversionRequest& request, std::stop_token stop_token, const ConversionProgress& report_progress);

/// \brief where a converted file goes unless another path is chosen
/// \param music_directory the game's music directory; when empty, the file goes next to its input
[[nodiscard]] std::filesystem::path
defaultOutputPath(const std::filesystem::path& input_path, const std::filesystem::path& music_directory);

/// \brief the play time of the converted music in seconds
[[nodiscard]] double durationInSeconds(const ConvertedMusic& music);
