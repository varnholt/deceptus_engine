#include "loudness.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <ranges>
#include <vector>

namespace
{
// the analogue prototypes of the k-weighting filters, from which libebur128 and ffmpeg derive
// the coefficients for any sample rate; at 48 kHz they give the coefficients tabled in BS.1770
constexpr auto shelf_frequency = 1681.974450955533;
constexpr auto shelf_gain_decibels = 3.999843853973347;
constexpr auto shelf_quality = 0.7071752369554196;
constexpr auto shelf_band_exponent = 0.4996667741545416;
constexpr auto high_pass_frequency = 38.13547087602444;
constexpr auto high_pass_quality = 0.5003270373238773;

// the gating of BS.1770-4: 400 ms blocks that start every 100 ms, so neighbours overlap by 75 %
constexpr auto steps_per_second = 10u;
constexpr auto steps_per_block = 4u;
constexpr auto absolute_gate_lufs = -70.0;
constexpr auto relative_gate_lu = -10.0;

// the offset that makes a full scale 997 Hz sine read -3.01 LUFS
constexpr auto loudness_offset = -0.691;

constexpr auto full_scale = 32768.0;
constexpr auto smallest_sample = -32768.0;
constexpr auto largest_sample = 32767.0;
constexpr auto decibels_per_power_decade = 10.0;
constexpr auto decibels_per_amplitude_decade = 20.0;

/// \brief one second order section in transposed direct form II, which keeps rounding noise low
struct Biquad
{
   double _b0 = 1.0;
   double _b1 = 0.0;
   double _b2 = 0.0;
   double _a1 = 0.0;
   double _a2 = 0.0;
   double _state_1 = 0.0;
   double _state_2 = 0.0;

   double filter(double input)
   {
      const auto output = (_b0 * input) + _state_1;
      _state_1 = (_b1 * input) - (_a1 * output) + _state_2;
      _state_2 = (_b2 * input) - (_a2 * output);
      return output;
   }
};

/// \brief the first stage: a high shelf of about +4 dB above 1.5 kHz, the acoustic effect of the head
Biquad createShelfFilter(unsigned sample_rate)
{
   const auto warped = std::tan(std::numbers::pi * shelf_frequency / sample_rate);
   const auto high_gain = std::pow(10.0, shelf_gain_decibels / decibels_per_amplitude_decade);
   const auto band_gain = std::pow(high_gain, shelf_band_exponent);
   const auto normalization = 1.0 + (warped / shelf_quality) + (warped * warped);

   return {
      ._b0 = (high_gain + (band_gain * warped / shelf_quality) + (warped * warped)) / normalization,
      ._b1 = 2.0 * ((warped * warped) - high_gain) / normalization,
      ._b2 = (high_gain - (band_gain * warped / shelf_quality) + (warped * warped)) / normalization,
      ._a1 = 2.0 * ((warped * warped) - 1.0) / normalization,
      ._a2 = (1.0 - (warped / shelf_quality) + (warped * warped)) / normalization,
   };
}

/// \brief the second stage: a high pass at about 38 Hz, since low rumble adds little to loudness
Biquad createHighPassFilter(unsigned sample_rate)
{
   const auto warped = std::tan(std::numbers::pi * high_pass_frequency / sample_rate);
   const auto normalization = 1.0 + (warped / high_pass_quality) + (warped * warped);

   return {
      ._b0 = 1.0,
      ._b1 = -2.0,
      ._b2 = 1.0,
      ._a1 = 2.0 * ((warped * warped) - 1.0) / normalization,
      ._a2 = (1.0 - (warped / high_pass_quality) + (warped * warped)) / normalization,
   };
}

std::size_t framesPerStep(unsigned sample_rate)
{
   return static_cast<std::size_t>(std::lround(static_cast<double>(sample_rate) / steps_per_second));
}

/// \brief the k-weighted squares of all channels summed per 100 ms step; complete steps only
std::vector<double> weightedEnergyPerStep(std::span<const std::int16_t> interleaved_samples, unsigned channel_count, unsigned sample_rate)
{
   const auto frames_per_step = framesPerStep(sample_rate);
   const auto frame_count = interleaved_samples.size() / channel_count;

   struct ChannelFilters
   {
      Biquad _shelf;
      Biquad _high_pass;
   };
   std::vector<ChannelFilters> filters(channel_count, {createShelfFilter(sample_rate), createHighPassFilter(sample_rate)});

   std::vector<double> step_energies;
   step_energies.reserve(frame_count / frames_per_step);

   auto step_energy = 0.0;
   auto frames_in_step = std::size_t{0};
   for (auto frame_index = std::size_t{0}; frame_index < frame_count; frame_index++)
   {
      for (auto channel_index = 0u; channel_index < channel_count; channel_index++)
      {
         const auto sample = interleaved_samples[(frame_index * channel_count) + channel_index] / full_scale;
         auto& channel_filters = filters[channel_index];
         const auto weighted = channel_filters._high_pass.filter(channel_filters._shelf.filter(sample));
         step_energy += weighted * weighted;
      }

      frames_in_step++;
      if (frames_in_step == frames_per_step)
      {
         step_energies.push_back(step_energy);
         step_energy = 0.0;
         frames_in_step = 0;
      }
   }

   return step_energies;
}

/// \brief the mean square of every 400 ms block, all channels summed with weight 1
std::vector<double> blockEnergies(const std::vector<double>& step_energies, unsigned sample_rate)
{
   const auto frames_per_block = static_cast<double>(framesPerStep(sample_rate) * steps_per_block);

   std::vector<double> block_energies;
   for (auto first_step = std::size_t{0}; (first_step + steps_per_block) <= step_energies.size(); first_step++)
   {
      const auto block_steps = std::span{step_energies}.subspan(first_step, steps_per_block);
      block_energies.push_back(std::ranges::fold_left(block_steps, 0.0, std::plus{}) / frames_per_block);
   }

   return block_energies;
}

double energyToLufs(double energy)
{
   return loudness_offset + (decibels_per_power_decade * std::log10(energy));
}

double lufsToEnergy(double lufs)
{
   return std::pow(10.0, (lufs - loudness_offset) / decibels_per_power_decade);
}

/// \brief the mean energy of the blocks above the threshold, or nothing when none is above it
std::optional<double> meanEnergyAbove(const std::vector<double>& block_energies, double threshold_energy)
{
   auto gated_blocks = block_energies | std::views::filter([threshold_energy](double energy) { return energy > threshold_energy; });
   const auto gated_block_count = std::ranges::distance(gated_blocks);
   if (gated_block_count == 0)
   {
      return std::nullopt;
   }

   return std::ranges::fold_left(gated_blocks, 0.0, std::plus{}) / static_cast<double>(gated_block_count);
}

std::optional<double> integratedLoudness(const std::vector<double>& block_energies)
{
   const auto absolutely_gated_energy = meanEnergyAbove(block_energies, lufsToEnergy(absolute_gate_lufs));
   if (!absolutely_gated_energy.has_value())
   {
      return std::nullopt;
   }

   const auto relative_threshold_energy =
      std::max(lufsToEnergy(absolute_gate_lufs), lufsToEnergy(energyToLufs(*absolutely_gated_energy) + relative_gate_lu));
   const auto gated_energy = meanEnergyAbove(block_energies, relative_threshold_energy);
   if (!gated_energy.has_value())
   {
      return std::nullopt;
   }

   return energyToLufs(*gated_energy);
}

std::optional<double> samplePeak(std::span<const std::int16_t> samples)
{
   const auto largest_magnitude = std::ranges::fold_left(
      samples, 0, [](int magnitude, std::int16_t sample) { return std::max(magnitude, std::abs(static_cast<int>(sample))); }
   );
   if (largest_magnitude == 0)
   {
      return std::nullopt;
   }

   return decibels_per_amplitude_decade * std::log10(largest_magnitude / full_scale);
}

double decibelsToAmplitude(double decibels)
{
   return std::pow(10.0, decibels / decibels_per_amplitude_decade);
}
}  // namespace

LoudnessMeasurement measureLoudness(std::span<const std::int16_t> interleaved_samples, unsigned channel_count, unsigned sample_rate)
{
   if ((channel_count == 0) || (sample_rate < steps_per_second))
   {
      return {};
   }

   const auto block_energies = blockEnergies(weightedEnergyPerStep(interleaved_samples, channel_count, sample_rate), sample_rate);
   return {
      ._integrated_lufs = integratedLoudness(block_energies),
      ._block_count = block_energies.size(),
      ._sample_peak_dbfs = samplePeak(interleaved_samples),
   };
}

LoudnessGain limitGainToPeakCeiling(double wanted_decibels, const LoudnessMeasurement& measurement)
{
   if (!measurement._sample_peak_dbfs.has_value())
   {
      return {._decibels = wanted_decibels};
   }

   // a file that already peaks above the ceiling is not made quieter for it: only a gain that
   // raises the level is limited, and at most down to no gain
   const auto largest_decibels = std::max(0.0, peak_ceiling_dbfs - *measurement._sample_peak_dbfs);
   if (wanted_decibels <= largest_decibels)
   {
      return {._decibels = wanted_decibels};
   }

   return {._decibels = largest_decibels, ._is_limited_by_peak = true};
}

std::optional<LoudnessGain> normalizationGain(const LoudnessMeasurement& measurement, double target_lufs)
{
   if (!measurement._integrated_lufs.has_value())
   {
      return std::nullopt;
   }

   return limitGainToPeakCeiling(target_lufs - *measurement._integrated_lufs, measurement);
}

void applyGain(std::span<std::int16_t> samples, double decibels)
{
   const auto amplitude = decibelsToAmplitude(decibels);
   for (auto& sample : samples)
   {
      sample = static_cast<std::int16_t>(std::clamp(std::round(sample * amplitude), smallest_sample, largest_sample));
   }
}
