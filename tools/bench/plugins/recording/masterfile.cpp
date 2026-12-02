#include "masterfile.h"

#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <thread>
#include <vector>

#include <windows.h>

#include <compressapi.h>

namespace
{
constexpr std::array<char, 8> master_magic{'W', 'B', 'M', 'A', 'S', 'T', 'E', 'R'};
constexpr std::uint32_t master_version = 1;
constexpr auto bytes_per_pixel = 4u;

// magic, version, width, height, frames per second, frame count
constexpr auto header_size = sizeof(master_magic) + (5 * sizeof(std::uint32_t));
constexpr auto frame_count_offset = header_size - sizeof(std::uint32_t);

// the capture thread and the writer thread need cores of their own
constexpr auto threads_kept_free = 2u;
constexpr auto minimum_compression_threads = 2u;

// xpress stores incompressible data with a little framing on top; this much room is always enough
// for the first attempt, and Compress() names the size it needs if it was not
constexpr auto compression_headroom_bytes = 64u * 1024u;

using Bytes = std::vector<std::uint8_t>;

/// \brief owns a compressor or decompressor of the windows compression api
template <typename Handle, BOOL(WINAPI* close)(Handle)>
class CompressionHandle
{
public:
   explicit CompressionHandle(Handle handle) : _handle(handle)
   {
   }

   ~CompressionHandle()
   {
      if (_handle != nullptr)
      {
         close(_handle);
      }
   }

   CompressionHandle(const CompressionHandle&) = delete;
   CompressionHandle& operator=(const CompressionHandle&) = delete;

   [[nodiscard]] Handle get() const
   {
      return _handle;
   }

private:
   Handle _handle;
};

using Compressor = CompressionHandle<COMPRESSOR_HANDLE, CloseCompressor>;
using Decompressor = CompressionHandle<DECOMPRESSOR_HANDLE, CloseDecompressor>;

std::optional<COMPRESSOR_HANDLE> createCompressor()
{
   COMPRESSOR_HANDLE handle = nullptr;
   if (CreateCompressor(COMPRESS_ALGORITHM_XPRESS, nullptr, &handle) == FALSE)
   {
      return std::nullopt;
   }

   return handle;
}

std::optional<DECOMPRESSOR_HANDLE> createDecompressor()
{
   DECOMPRESSOR_HANDLE handle = nullptr;
   if (CreateDecompressor(COMPRESS_ALGORITHM_XPRESS, nullptr, &handle) == FALSE)
   {
      return std::nullopt;
   }

   return handle;
}

std::size_t frameByteCount(const MasterHeader& header)
{
   return static_cast<std::size_t>(header._width) * header._height * bytes_per_pixel;
}

/// \brief the exclusive or of two frames of equal size; xor-ing the result with one gives the other
void combineFrames(std::span<const std::uint8_t> frame, std::span<const std::uint8_t> previous_frame, std::span<std::uint8_t> difference)
{
   std::ranges::transform(
      frame,
      previous_frame,
      difference.begin(),
      [](std::uint8_t value, std::uint8_t previous_value) { return static_cast<std::uint8_t>(value ^ previous_value); }
   );
}

std::expected<Bytes, std::string> compress(COMPRESSOR_HANDLE compressor, std::span<const std::uint8_t> data)
{
   Bytes compressed(data.size() + compression_headroom_bytes);
   SIZE_T compressed_size = 0;
   if (Compress(compressor, data.data(), data.size(), compressed.data(), compressed.size(), &compressed_size) == FALSE)
   {
      if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
      {
         return std::unexpected(std::format("compressing a frame failed with windows error {}", GetLastError()));
      }

      compressed.resize(compressed_size);
      if (Compress(compressor, data.data(), data.size(), compressed.data(), compressed.size(), &compressed_size) == FALSE)
      {
         return std::unexpected(std::format("compressing a frame failed with windows error {}", GetLastError()));
      }
   }

   compressed.resize(compressed_size);
   return compressed;
}

void writeUnsigned(std::ostream& stream, std::uint32_t value)
{
   const std::array<char, 4> bytes{
      static_cast<char>(value & 0xFF),
      static_cast<char>((value >> 8) & 0xFF),
      static_cast<char>((value >> 16) & 0xFF),
      static_cast<char>((value >> 24) & 0xFF),
   };
   stream.write(bytes.data(), bytes.size());
}

std::optional<std::uint32_t> readUnsigned(std::istream& stream)
{
   std::array<unsigned char, 4> bytes{};
   if (!stream.read(reinterpret_cast<char*>(bytes.data()), bytes.size()))
   {
      return std::nullopt;
   }

   return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8) |
          (static_cast<std::uint32_t>(bytes[2]) << 16) | (static_cast<std::uint32_t>(bytes[3]) << 24);
}

std::uint32_t compressionThreadCount()
{
   const auto core_count = std::thread::hardware_concurrency();
   return std::max(minimum_compression_threads, (core_count > threads_kept_free) ? (core_count - threads_kept_free) : 0u);
}
}  // namespace

/// \brief the queue between the capture thread, the compression threads and the writer thread
struct MasterWriter::Implementation
{
   struct QueuedFrame
   {
      std::uint32_t _index = 0;
      std::shared_ptr<const sf::Image> _frame;
      std::shared_ptr<const sf::Image> _previous_frame;  //!< null for the first frame
   };

   void compressFrames()
   {
      const auto handle = createCompressor();
      if (!handle.has_value())
      {
         failWith(std::format("no xpress compressor, windows error {}", GetLastError()));
         return;
      }

      const Compressor compressor(*handle);
      Bytes difference(frameByteCount(_header));

      while (true)
      {
         QueuedFrame queued_frame;
         {
            std::unique_lock lock(_mutex);
            _queue_changed.wait(lock, [this]() { return !_queued_frames.empty() || _is_finishing; });
            if (_queued_frames.empty())
            {
               return;
            }

            queued_frame = std::move(_queued_frames.front());
            _queued_frames.pop_front();
         }

         const std::span<const std::uint8_t> pixels{queued_frame._frame->getPixelsPtr(), difference.size()};
         if (queued_frame._previous_frame != nullptr)
         {
            combineFrames(pixels, {queued_frame._previous_frame->getPixelsPtr(), difference.size()}, difference);
         }
         else
         {
            std::ranges::copy(pixels, difference.begin());
         }

         auto compressed = compress(compressor.get(), difference);
         {
            const std::scoped_lock lock(_mutex);
            if (!compressed.has_value())
            {
               _error = compressed.error();
            }
            else
            {
               _compressed_frames.emplace(queued_frame._index, std::move(*compressed));
            }
         }
         _queue_changed.notify_all();
      }
   }

   void writeFramesInOrder()
   {
      while (true)
      {
         Bytes compressed;
         {
            std::unique_lock lock(_mutex);
            _queue_changed.wait(
               lock,
               [this]()
               {
                  const auto is_next_ready = _compressed_frames.contains(_written_frame_count);
                  const auto is_everything_written = _is_finishing && (_written_frame_count == _added_frame_count);
                  return is_next_ready || is_everything_written || _error.has_value();
               }
            );

            if (!_compressed_frames.contains(_written_frame_count))
            {
               return;
            }

            compressed = std::move(_compressed_frames.extract(_written_frame_count).mapped());
         }

         writeUnsigned(_file, static_cast<std::uint32_t>(compressed.size()));
         _file.write(reinterpret_cast<const char*>(compressed.data()), static_cast<std::streamsize>(compressed.size()));

         {
            const std::scoped_lock lock(_mutex);
            if (!_file)
            {
               _error = "writing the master failed; is the disk full?";
            }
            _written_frame_count++;
         }
         _queue_changed.notify_all();
      }
   }

   void failWith(std::string error)
   {
      {
         const std::scoped_lock lock(_mutex);
         _error = std::move(error);
      }
      _queue_changed.notify_all();
   }

   MasterHeader _header;
   std::ofstream _file;

   mutable std::mutex _mutex;  //!< guards everything below
   std::condition_variable _queue_changed;
   std::deque<QueuedFrame> _queued_frames;
   std::map<std::uint32_t, Bytes> _compressed_frames;  //!< compressed but not yet written, by frame index
   std::shared_ptr<const sf::Image> _last_added_frame;
   std::uint32_t _added_frame_count = 0;
   std::uint32_t _written_frame_count = 0;
   bool _is_finishing = false;
   std::optional<std::string> _error;

   std::vector<std::thread> _compression_threads;
   std::thread _writer_thread;
};

MasterWriter::MasterWriter(std::unique_ptr<Implementation> implementation) : _implementation(std::move(implementation))
{
}

MasterWriter::~MasterWriter()
{
   if (_implementation->_writer_thread.joinable())
   {
      static_cast<void>(finish());
   }
}

std::expected<std::unique_ptr<MasterWriter>, std::string>
MasterWriter::create(const std::filesystem::path& path, std::uint32_t width, std::uint32_t height, std::uint32_t frames_per_second)
{
   auto implementation = std::make_unique<Implementation>();
   implementation->_header = {._width = width, ._height = height, ._frames_per_second = frames_per_second};

   std::error_code ignored_error;
   std::filesystem::create_directories(path.parent_path(), ignored_error);

   implementation->_file.open(path, std::ios::binary | std::ios::trunc);
   if (!implementation->_file)
   {
      return std::unexpected("Could not create " + path.string());
   }

   implementation->_file.write(master_magic.data(), master_magic.size());
   writeUnsigned(implementation->_file, master_version);
   writeUnsigned(implementation->_file, width);
   writeUnsigned(implementation->_file, height);
   writeUnsigned(implementation->_file, frames_per_second);
   writeUnsigned(implementation->_file, 0);

   auto* const state = implementation.get();
   for (auto thread_index = 0u; thread_index < compressionThreadCount(); thread_index++)
   {
      state->_compression_threads.emplace_back([state]() { state->compressFrames(); });
   }
   state->_writer_thread = std::thread([state]() { state->writeFramesInOrder(); });

   return std::unique_ptr<MasterWriter>(new MasterWriter(std::move(implementation)));
}

void MasterWriter::addFrame(sf::Image frame)
{
   auto shared_frame = std::make_shared<const sf::Image>(std::move(frame));
   {
      const std::scoped_lock lock(_implementation->_mutex);
      _implementation->_queued_frames.push_back(
         {._index = _implementation->_added_frame_count, ._frame = shared_frame, ._previous_frame = _implementation->_last_added_frame}
      );
      _implementation->_last_added_frame = std::move(shared_frame);
      _implementation->_added_frame_count++;
   }
   _implementation->_queue_changed.notify_all();
}

std::size_t MasterWriter::pendingFrameCount() const
{
   const std::scoped_lock lock(_implementation->_mutex);
   return _implementation->_added_frame_count - _implementation->_written_frame_count;
}

std::expected<std::uint32_t, std::string> MasterWriter::finish()
{
   {
      const std::scoped_lock lock(_implementation->_mutex);
      _implementation->_is_finishing = true;
      _implementation->_last_added_frame.reset();
   }
   _implementation->_queue_changed.notify_all();

   for (auto& thread : _implementation->_compression_threads)
   {
      thread.join();
   }
   _implementation->_compression_threads.clear();

   // the compressors are done, so the writer either gets every frame or has stopped at an error
   _implementation->_queue_changed.notify_all();
   _implementation->_writer_thread.join();

   if (_implementation->_error.has_value())
   {
      return std::unexpected(*_implementation->_error);
   }

   auto& file = _implementation->_file;
   file.seekp(static_cast<std::streamoff>(frame_count_offset));
   writeUnsigned(file, _implementation->_written_frame_count);
   file.close();
   if (!file)
   {
      return std::unexpected(std::string{"writing the master failed while completing it"});
   }

   return _implementation->_written_frame_count;
}

struct MasterReader::Implementation
{
   MasterHeader _header;
   std::ifstream _file;
   std::optional<Decompressor> _decompressor;
   Bytes _compressed;
   Bytes _difference;
   Bytes _previous_frame;
   std::uint32_t _next_frame_index = 0;
};

MasterReader::MasterReader(std::unique_ptr<Implementation> implementation) : _implementation(std::move(implementation))
{
}

MasterReader::~MasterReader() = default;

std::expected<std::unique_ptr<MasterReader>, std::string> MasterReader::open(const std::filesystem::path& path)
{
   auto implementation = std::make_unique<Implementation>();
   implementation->_file.open(path, std::ios::binary);
   if (!implementation->_file)
   {
      return std::unexpected("Could not open " + path.string());
   }

   std::array<char, master_magic.size()> magic{};
   implementation->_file.read(magic.data(), magic.size());
   const auto version = readUnsigned(implementation->_file);
   if ((magic != master_magic) || (version != master_version))
   {
      return std::unexpected(path.string() + " is not a recording master");
   }

   const auto width = readUnsigned(implementation->_file);
   const auto height = readUnsigned(implementation->_file);
   const auto frames_per_second = readUnsigned(implementation->_file);
   const auto frame_count = readUnsigned(implementation->_file);
   if (!frame_count.has_value() || (*width == 0) || (*height == 0) || (*frames_per_second == 0))
   {
      return std::unexpected(path.string() + " has a damaged header");
   }

   implementation->_header = {._width = *width, ._height = *height, ._frames_per_second = *frames_per_second, ._frame_count = *frame_count};

   const auto decompressor = createDecompressor();
   if (!decompressor.has_value())
   {
      return std::unexpected(std::format("no xpress decompressor, windows error {}", GetLastError()));
   }

   implementation->_decompressor.emplace(*decompressor);
   implementation->_difference.resize(frameByteCount(implementation->_header));
   implementation->_previous_frame.resize(frameByteCount(implementation->_header));
   return std::unique_ptr<MasterReader>(new MasterReader(std::move(implementation)));
}

const MasterHeader& MasterReader::header() const
{
   return _implementation->_header;
}

std::uint32_t MasterReader::nextFrameIndex() const
{
   return _implementation->_next_frame_index;
}

std::expected<sf::Image, std::string> MasterReader::readFrame()
{
   auto& state = *_implementation;
   if (state._next_frame_index >= state._header._frame_count)
   {
      return std::unexpected(std::string{"the master has no more frames"});
   }

   const auto compressed_size = readUnsigned(state._file);
   if (!compressed_size.has_value())
   {
      return std::unexpected(std::format("the master ends early, at frame {}", state._next_frame_index));
   }

   state._compressed.resize(*compressed_size);
   if (!state._file.read(reinterpret_cast<char*>(state._compressed.data()), static_cast<std::streamsize>(state._compressed.size())))
   {
      return std::unexpected(std::format("the master ends early, at frame {}", state._next_frame_index));
   }

   SIZE_T decompressed_size = 0;
   const auto is_decompressed = Decompress(
      state._decompressor->get(),
      state._compressed.data(),
      state._compressed.size(),
      state._difference.data(),
      state._difference.size(),
      &decompressed_size
   );

   if ((is_decompressed == FALSE) || (decompressed_size != state._difference.size()))
   {
      return std::unexpected(std::format("frame {} of the master is damaged", state._next_frame_index));
   }

   // the first frame is stored as it is, which is its exclusive or with the all zero frame before it
   combineFrames(state._difference, state._previous_frame, state._previous_frame);
   state._next_frame_index++;

   return sf::Image({state._header._width, state._header._height}, state._previous_frame.data());
}
