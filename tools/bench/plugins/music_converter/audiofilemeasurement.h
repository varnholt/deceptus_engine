#pragma once

#include <expected>
#include <filesystem>
#include <stop_token>
#include <string>

#include "loudness.h"

/// \brief how long and how loud a sound file is
struct AudioFileMeasurement
{
   double _duration_seconds = 0.0;
   LoudnessMeasurement _loudness;
};

/// \brief decodes a sound file and measures its loudness and sample peak
/// \return the measurement, or why the file could not be read
[[nodiscard]] std::expected<AudioFileMeasurement, std::string>
measureAudioFile(const std::filesystem::path& path, std::stop_token stop_token);
