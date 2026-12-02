#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <variant>

#include "loudness.h"

//! the quality `ffmpeg -qscale:a 5` encodes at, about 160 kbit/s for stereo at 44.1 kHz
constexpr auto default_music_quality = 5.0f;

/// \brief brings the file to an integrated loudness, as far as the peak ceiling allows
struct LoudnessTarget
{
   double _lufs = default_loudness_target_lufs;
};

/// \brief changes the level by a fixed amount, as far as the peak ceiling allows
struct FixedGain
{
   double _decibels = 0.0;
};

//! how the level changes before encoding: not at all, to a loudness, or by a gain
using GainChoice = std::variant<std::monostate, LoudnessTarget, FixedGain>;

/// \brief which file becomes which ogg vorbis file, how good it sounds and how loud
struct MusicConversionRequest
{
   std::filesystem::path _input_path;       //!< an mp3, wav, flac or ogg file
   std::filesystem::path _output_path;      //!< the ogg vorbis file written; an existing one is replaced
   float _quality = default_music_quality;  //!< on the scale of `oggenc -q` and `ffmpeg -qscale:a`
   GainChoice _gain;                        //!< applied to the samples before they are encoded
   std::filesystem::path _backup_path;      //!< when set, an existing output is copied here before it is replaced
};

/// \brief what was written, for the summary after a conversion
struct ConvertedMusic
{
   std::uint64_t _frame_count = 0;  //!< samples per channel
   unsigned _sample_rate = 0;
   unsigned _channel_count = 0;
   std::uintmax_t _file_size = 0;        //!< of the written file, in bytes
   LoudnessMeasurement _input_loudness;  //!< of the input, before any gain
   LoudnessGain _applied_gain;           //!< zero when no gain was asked for or the loudness could not be measured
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

/// \brief decodes an audio file, applies the chosen gain and encodes it as ogg vorbis, the format
///        the game plays music in
///
/// the file is written under a temporary name and renamed when complete, so a failed or
/// cancelled conversion leaves an existing output untouched, and converting a file onto itself
/// works. runs on the calling thread.
[[nodiscard]] ConversionOutcome
convertToOggVorbis(const MusicConversionRequest& request, std::stop_token stop_token, const ConversionProgress& report_progress);

/// \brief where a converted file goes unless another path is chosen
/// \param music_directory the game's music directory; when empty, the file goes next to its input
[[nodiscard]] std::filesystem::path
defaultOutputPath(const std::filesystem::path& input_path, const std::filesystem::path& music_directory);

/// \brief the play time of the converted music in seconds
[[nodiscard]] double durationInSeconds(const ConvertedMusic& music);

/// \brief a loudness target within the range a target can sensibly have
[[nodiscard]] double clampLoudnessTarget(double target_lufs);

/// \brief the target of a command line option that may be given without a value, such as `--normalize`
/// \return the default target for an option without value, nothing for a value that is not a sensible target
[[nodiscard]] std::optional<double> loudnessTargetFromOption(const std::optional<std::string>& value);

/// \brief "-15.7 LUFS", or why there is no loudness: "too short" below one 400 ms block, "silent"
///        when no block passed the gates
[[nodiscard]] std::string describeLoudness(const LoudnessMeasurement& measurement);

/// \brief "-0.3 dBFS", or "silent"
[[nodiscard]] std::string describeSamplePeak(const LoudnessMeasurement& measurement);

/// \brief "gain +2.4 dB", saying so when the peak ceiling made the gain smaller than wanted
[[nodiscard]] std::string describeGain(const LoudnessGain& gain);
