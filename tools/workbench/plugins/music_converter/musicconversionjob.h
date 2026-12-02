#pragma once

#include <atomic>
#include <expected>
#include <mutex>
#include <optional>
#include <thread>

#include "musicconversion.h"

using ConversionOutcome = std::expected<ConvertedMusic, ConversionFailure>;

/// \brief runs one music conversion at a time on a background thread
///
/// decoding and encoding a song takes seconds, far longer than a frame, so the page starts the
/// conversion here and polls progress() and takeOutcome() once per frame instead of waiting.
/// destroying the job cancels a running conversion and waits for its thread to end.
class MusicConversionJob
{
public:
   /// \brief starts converting; does nothing while a conversion is running
   void start(MusicConversionRequest request);

   /// \brief asks a running conversion to stop; its outcome then reports the cancellation
   void cancel();

   [[nodiscard]] bool isRunning() const;

   //! the share of the input converted so far, from 0 to 1
   [[nodiscard]] float progress() const;

   /// \brief hands over the outcome of the finished conversion, once
   [[nodiscard]] std::optional<ConversionOutcome> takeOutcome();

private:
   std::atomic<bool> _is_running{false};
   std::atomic<float> _progress{0.0f};
   std::mutex _outcome_mutex;
   std::optional<ConversionOutcome> _outcome;  //!< guarded by _outcome_mutex

   // declared last so it is joined before the members its thread writes are destroyed
   std::jthread _thread;
};
