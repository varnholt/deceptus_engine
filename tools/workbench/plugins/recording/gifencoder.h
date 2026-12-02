#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <string>

#include <SFML/Graphics/Image.hpp>

/// \brief writes an animated gif frame by frame, built on gif-h
///
/// every frame gets a palette of its own, chosen by median cut from the pixels that changed since
/// the previous frame, and pixels that did not change are written as transparent, which costs
/// next to nothing after compression. that is what ffmpeg's palettegen stats_mode=diff and
/// paletteuse diff_mode=rectangle do for the old tool. there is no dither: dither changes every
/// pixel of every frame and so defeats the compression.
class GifEncoder
{
public:
   struct Settings
   {
      sf::Vector2u _frame_size;
      std::uint32_t _frame_duration_centiseconds = 0;  //!< gif stores durations in hundredths of a second
      std::int32_t _palette_bit_depth = 8;             //!< 2^bits palette entries, one of them the transparent one
   };

   /// \brief creates the file and writes the gif header
   [[nodiscard]] static std::expected<std::unique_ptr<GifEncoder>, std::string>
   create(const std::filesystem::path& path, const Settings& settings);

   ~GifEncoder();

   GifEncoder(const GifEncoder&) = delete;
   GifEncoder& operator=(const GifEncoder&) = delete;

   /// \brief adds a frame of the size the encoder was created with
   void addFrame(const sf::Image& frame);

   /// \brief writes the end of the gif and closes the file
   /// \return nothing on success, otherwise why the file could not be written
   [[nodiscard]] std::expected<void, std::string> finish();

private:
   struct Implementation;
   explicit GifEncoder(std::unique_ptr<Implementation> implementation);

   std::unique_ptr<Implementation> _implementation;
};
