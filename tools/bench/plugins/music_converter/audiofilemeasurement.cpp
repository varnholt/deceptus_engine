#include "audiofilemeasurement.h"

#include "decodedaudio.h"

std::expected<AudioFileMeasurement, std::string> measureAudioFile(const std::filesystem::path& path, std::stop_token stop_token)
{
   const auto audio = decodeAudioFile(path, stop_token, [](float /*fraction*/) {});
   if (!audio.has_value())
   {
      return std::unexpected(audio.error()._message);
   }

   return AudioFileMeasurement{
      ._duration_seconds = durationInSeconds(*audio),
      ._loudness = measureLoudness(audio->_samples, audio->_channel_count, audio->_sample_rate),
   };
}
