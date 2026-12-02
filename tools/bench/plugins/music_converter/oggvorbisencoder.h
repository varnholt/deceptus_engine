#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <span>
#include <string>

//! the quality scale of `oggenc -q` and `ffmpeg -qscale:a`, which people know vorbis quality by
constexpr auto minimum_vorbis_quality = -1.0f;
constexpr auto maximum_vorbis_quality = 10.0f;

/// \brief writes interleaved 16 bit samples into an ogg vorbis file at a chosen quality
///
/// sfml's own ogg writer fixes the vorbis quality at 0.4 and has no way to change it, so this
/// drives libvorbisenc directly; sfml's audio module builds and links that library anyway
class OggVorbisEncoder
{
public:
   /// \brief opens the file and writes the vorbis headers
   /// \param channel_count 1 or 2; vorbis orders surround channels differently from the decoders
   /// \param quality from minimum_vorbis_quality to maximum_vorbis_quality
   [[nodiscard]] static std::expected<OggVorbisEncoder, std::string>
   create(const std::filesystem::path& path, unsigned channel_count, unsigned sample_rate, float quality);

   OggVorbisEncoder(OggVorbisEncoder&&) noexcept;
   OggVorbisEncoder& operator=(OggVorbisEncoder&&) noexcept;
   ~OggVorbisEncoder();

   /// \brief encodes samples, one per channel for each frame in turn
   void write(std::span<const std::int16_t> interleaved_samples);

   /// \brief encodes what the encoder still holds, ends the stream and closes the file
   /// \return false when the file could not be written completely
   [[nodiscard]] bool finish();

private:
   struct State;

   explicit OggVorbisEncoder(std::unique_ptr<State> state);

   void encodePendingBlocks();
   /// \param should_flush also writes the last, partly filled page: after the headers and at the end
   void writePages(bool should_flush);

   // the vorbis states point into each other, so they live on the heap and never move
   std::unique_ptr<State> _state;
};
