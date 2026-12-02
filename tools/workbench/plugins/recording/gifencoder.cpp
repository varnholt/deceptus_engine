#include "gifencoder.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#pragma warning(push, 0)
#include "gif.h"
#pragma warning(pop)

namespace
{
constexpr auto bytes_per_pixel = 4u;

// gif-h ignores alpha, a pixel is the same when red, green and blue are
constexpr auto colour_byte_count = 3u;

/// \brief writes what GifBegin() writes: the gif89a header, a two entry dummy global palette and
///        the netscape extension that loops the animation forever
///
/// GifBegin() opens its file through a narrow path, which cannot name every path windows can;
/// the file is opened here through the wide path instead and handed to gif-h's writer
void writeHeader(std::FILE* file, sf::Vector2u frame_size)
{
   constexpr unsigned char global_palette_flags = 0xF0;  // an unsorted global palette of two entries
   constexpr unsigned char extension_introducer = 0x21;
   constexpr unsigned char application_extension_label = 0xFF;
   constexpr auto application_name = "NETSCAPE2.0";
   constexpr unsigned char application_name_length = 11;
   constexpr unsigned char loop_data_length = 3;
   constexpr unsigned char netscape_sub_block_id = 1;

   std::fputs("GIF89a", file);
   std::fputc(static_cast<int>(frame_size.x & 0xFF), file);
   std::fputc(static_cast<int>((frame_size.x >> 8) & 0xFF), file);
   std::fputc(static_cast<int>(frame_size.y & 0xFF), file);
   std::fputc(static_cast<int>((frame_size.y >> 8) & 0xFF), file);
   std::fputc(global_palette_flags, file);
   std::fputc(0, file);  // background colour
   std::fputc(0, file);  // square pixels

   // the dummy global palette, two black entries
   for (auto byte_index = 0u; byte_index < (2 * colour_byte_count); byte_index++)
   {
      std::fputc(0, file);
   }

   std::fputc(extension_introducer, file);
   std::fputc(application_extension_label, file);
   std::fputc(application_name_length, file);
   std::fputs(application_name, file);
   std::fputc(loop_data_length, file);
   std::fputc(netscape_sub_block_id, file);
   std::fputc(0, file);  // loop count, low byte, 0 loops forever
   std::fputc(0, file);  // loop count, high byte
   std::fputc(0, file);  // block terminator
}
}  // namespace

struct GifEncoder::Implementation
{
   Settings _settings;
   GifWriter _writer{};
   std::vector<std::uint8_t> _previous_frame;  //!< the source pixels of the previous frame
   std::vector<std::uint8_t> _prepared_frame;  //!< the frame as it is handed to gif-h
   bool _is_first_frame = true;
};

GifEncoder::GifEncoder(std::unique_ptr<Implementation> implementation) : _implementation(std::move(implementation))
{
}

GifEncoder::~GifEncoder()
{
   static_cast<void>(finish());
}

std::expected<std::unique_ptr<GifEncoder>, std::string> GifEncoder::create(const std::filesystem::path& path, const Settings& settings)
{
   auto implementation = std::make_unique<Implementation>();
   implementation->_settings = settings;

   auto& writer = implementation->_writer;
   if (_wfopen_s(&writer.f, path.c_str(), L"wb") != 0)
   {
      return std::unexpected("Could not create " + path.string());
   }

   const auto frame_byte_count = static_cast<std::size_t>(settings._frame_size.x) * settings._frame_size.y * bytes_per_pixel;
   writer.firstFrame = true;
   writer.oldImage = static_cast<std::uint8_t*>(std::malloc(frame_byte_count));
   writeHeader(writer.f, settings._frame_size);

   implementation->_previous_frame.resize(frame_byte_count);
   implementation->_prepared_frame.resize(frame_byte_count);
   return std::unique_ptr<GifEncoder>(new GifEncoder(std::move(implementation)));
}

void GifEncoder::addFrame(const sf::Image& frame)
{
   auto& state = *_implementation;
   const auto* pixels = frame.getPixelsPtr();
   std::memcpy(state._prepared_frame.data(), pixels, state._prepared_frame.size());

   // gif-h compares a frame with the previous frame as it was written, after quantisation, so a
   // pixel whose colour is not exactly in the palette would be written again in every frame.
   // giving every pixel that did not change in the source its previously written colour makes
   // gif-h see it as unchanged and leave it transparent, and keeps it out of the next palette
   if (!state._is_first_frame)
   {
      for (std::size_t offset = 0; offset < state._prepared_frame.size(); offset += bytes_per_pixel)
      {
         if (std::memcmp(pixels + offset, state._previous_frame.data() + offset, colour_byte_count) == 0)
         {
            std::memcpy(state._prepared_frame.data() + offset, state._writer.oldImage + offset, colour_byte_count);
         }
      }
   }

   std::memcpy(state._previous_frame.data(), pixels, state._previous_frame.size());
   state._is_first_frame = false;

   GifWriteFrame(
      &state._writer,
      state._prepared_frame.data(),
      state._settings._frame_size.x,
      state._settings._frame_size.y,
      state._settings._frame_duration_centiseconds,
      state._settings._palette_bit_depth
   );
}

std::expected<void, std::string> GifEncoder::finish()
{
   auto& writer = _implementation->_writer;
   if (writer.f == nullptr)
   {
      return {};
   }

   const auto is_written = (std::ferror(writer.f) == 0);
   const auto is_closed = GifEnd(&writer);
   if (!is_written || !is_closed)
   {
      return std::unexpected(std::string{"writing the gif failed; is the disk full?"});
   }

   return {};
}
