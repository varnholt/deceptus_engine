#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <string>

#include <SFML/Graphics/Image.hpp>

/// \brief the lossless gameplay recording every publishable asset is derived from
///
/// a master holds the exact pixels of the game's client area, one frame per capture tick. each
/// frame is stored as the exclusive or with the frame before it, compressed with the windows
/// compression api (xpress). where the picture holds still the difference is all zeros and costs
/// almost nothing; where the camera pans it is about as large as a compressed frame on its own.
///
/// the file is a header followed by the frames:
///
///    "WBMASTER"                                 8 bytes
///    version, width, height, frames per second  4 bytes each, little endian
///    frame count                                4 bytes, written when the recording ends
///    per frame: compressed size, then the compressed rgba difference
struct MasterHeader
{
   std::uint32_t _width = 0;
   std::uint32_t _height = 0;
   std::uint32_t _frames_per_second = 0;
   std::uint32_t _frame_count = 0;
};

/// \brief writes a master while frames are captured
///
/// compressing a full hd frame takes longer than a capture tick, so frames are compressed on
/// several worker threads and written in order by one more; addFrame() only queues the frame
class MasterWriter
{
public:
   /// \brief creates the file and writes its header
   [[nodiscard]] static std::expected<std::unique_ptr<MasterWriter>, std::string>
   create(const std::filesystem::path& path, std::uint32_t width, std::uint32_t height, std::uint32_t frames_per_second);

   ~MasterWriter();

   MasterWriter(const MasterWriter&) = delete;
   MasterWriter& operator=(const MasterWriter&) = delete;

   /// \brief queues a frame of the size the master was created with
   void addFrame(sf::Image frame);

   /// \brief how many queued frames are not written yet
   [[nodiscard]] std::size_t pendingFrameCount() const;

   /// \brief waits until every queued frame is written, then completes the header
   /// \return the number of frames written, or why the file could not be written
   [[nodiscard]] std::expected<std::uint32_t, std::string> finish();

private:
   struct Implementation;
   explicit MasterWriter(std::unique_ptr<Implementation> implementation);

   std::unique_ptr<Implementation> _implementation;
};

/// \brief reads a master frame by frame, from the first frame on
class MasterReader
{
public:
   [[nodiscard]] static std::expected<std::unique_ptr<MasterReader>, std::string> open(const std::filesystem::path& path);

   ~MasterReader();

   MasterReader(const MasterReader&) = delete;
   MasterReader& operator=(const MasterReader&) = delete;

   [[nodiscard]] const MasterHeader& header() const;

   /// \brief the index of the frame readFrame() returns next
   [[nodiscard]] std::uint32_t nextFrameIndex() const;

   /// \brief decodes the next frame; every frame depends on the one before, so there is no seeking
   [[nodiscard]] std::expected<sf::Image, std::string> readFrame();

private:
   struct Implementation;
   explicit MasterReader(std::unique_ptr<Implementation> implementation);

   std::unique_ptr<Implementation> _implementation;
};
