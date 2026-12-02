#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <string>

#include <SFML/Graphics/Image.hpp>

/// \brief writes an h.264 mp4 with the encoder media foundation brings with windows
///
/// the movie header ends up behind the media data; moveMovieHeaderToFront() puts it in front
class Mp4Encoder
{
public:
   struct Settings
   {
      sf::Vector2u _frame_size;  //!< both even, which the 4:2:0 subsampling of h.264 needs
      std::uint32_t _frames_per_second = 0;
      std::uint32_t _quality = 0;  //!< 1 to 100, the encoder's quality based rate control
   };

   /// \brief starts media foundation on the calling thread and creates the file
   [[nodiscard]] static std::expected<std::unique_ptr<Mp4Encoder>, std::string>
   create(const std::filesystem::path& path, const Settings& settings);

   ~Mp4Encoder();

   Mp4Encoder(const Mp4Encoder&) = delete;
   Mp4Encoder& operator=(const Mp4Encoder&) = delete;

   /// \brief encodes a frame of the size the encoder was created with
   [[nodiscard]] std::expected<void, std::string> addFrame(const sf::Image& frame);

   /// \brief encodes what is still buffered and completes the file
   [[nodiscard]] std::expected<void, std::string> finish();

private:
   struct Implementation;
   explicit Mp4Encoder(std::unique_ptr<Implementation> implementation);

   std::unique_ptr<Implementation> _implementation;
};
