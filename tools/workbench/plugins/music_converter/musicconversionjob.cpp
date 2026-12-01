#include "musicconversionjob.h"

#include <utility>

void MusicConversionJob::start(MusicConversionRequest request)
{
   if (_is_running)
   {
      return;
   }

   _is_running = true;
   _progress = 0.0f;
   {
      std::scoped_lock lock(_outcome_mutex);
      _outcome.reset();
   }

   _thread = std::jthread(
      [this, request = std::move(request)](std::stop_token stop_token)
      {
         auto outcome = convertToOggVorbis(request, stop_token, [this](float fraction) { _progress = fraction; });
         {
            std::scoped_lock lock(_outcome_mutex);
            _outcome = std::move(outcome);
         }
         _is_running = false;
      }
   );
}

void MusicConversionJob::cancel()
{
   _thread.request_stop();
}

bool MusicConversionJob::isRunning() const
{
   return _is_running;
}

float MusicConversionJob::progress() const
{
   return _progress;
}

std::optional<ConversionOutcome> MusicConversionJob::takeOutcome()
{
   std::scoped_lock lock(_outcome_mutex);
   return std::exchange(_outcome, std::nullopt);
}
