#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

//! the integrated loudness music is normalized to unless another target is chosen; streaming
//! services and most games play music at -14 to -16 LUFS, and -16 leaves headroom for the effects
constexpr auto default_loudness_target_lufs = -16.0;

//! the highest sample peak a gain may lead to; the decoder's reconstruction and the game's mixing
//! of effects on top go above the sample peak, so a decibel stays free
constexpr auto peak_ceiling_dbfs = -1.0;

/// \brief the loudness of a sound after ITU-R BS.1770-4 (the EBU R128 measure) and its sample peak
struct LoudnessMeasurement
{
   std::optional<double> _integrated_lufs;   //!< empty when no 400 ms block passed the gates
   std::size_t _block_count = 0;             //!< complete 400 ms blocks; 0 when the sound is shorter than one
   std::optional<double> _sample_peak_dbfs;  //!< the largest sample relative to full scale; empty for pure silence
};

/// \brief measures integrated loudness and sample peak of 16 bit samples
///
/// k-weighting (a high shelf for the head's effect, then a high pass) with coefficients derived for
/// the given sample rate, mean square over 400 ms blocks every 100 ms, an absolute gate at -70 LUFS
/// and a relative gate 10 LU below the loudness of the blocks above it. every channel has the
/// weight 1, which is the standard's weight for left and right; mono and stereo are supported.
/// \param interleaved_samples one sample per channel for each frame in turn
[[nodiscard]] LoudnessMeasurement
measureLoudness(std::span<const std::int16_t> interleaved_samples, unsigned channel_count, unsigned sample_rate);

/// \brief a gain to apply and whether the peak ceiling made it smaller than wanted
struct LoudnessGain
{
   double _decibels = 0.0;
   bool _is_limited_by_peak = false;  //!< the wanted gain would have pushed the sample peak above peak_ceiling_dbfs
};

/// \brief the wanted gain, reduced where it would lift the sample peak above peak_ceiling_dbfs
///
/// a sound that already peaks above the ceiling gets no positive gain at all, but is not made
/// quieter for the ceiling either: lowering the level is never limited
[[nodiscard]] LoudnessGain limitGainToPeakCeiling(double wanted_decibels, const LoudnessMeasurement& measurement);

/// \brief the gain that brings a measured sound to the target loudness, within the peak ceiling
/// \return empty when the sound has no integrated loudness, being too short or silent
[[nodiscard]] std::optional<LoudnessGain> normalizationGain(const LoudnessMeasurement& measurement, double target_lufs);

/// \brief scales samples by a gain in decibels, rounding to the nearest sample value and clamping at full scale
void applyGain(std::span<std::int16_t> samples, double decibels);
