#include "oggvorbisencoder.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <random>

#include <vorbis/vorbisenc.h>

namespace
{
// libvorbisenc takes quality from -0.1 to 1.0, a tenth of the scale oggenc and ffmpeg show
constexpr auto vorbis_quality_scale = 10.0f;

// 16 bit samples map onto -1 to 1 by the magnitude of their most negative value
constexpr auto sample_scale = 32768.0f;

// libvorbis copes badly with very large analysis buffers, so samples go in slices of this many frames
constexpr auto frames_per_slice = 4096;

constexpr auto maximum_channel_count = 2u;
}  // namespace

struct OggVorbisEncoder::State
{
   ~State()
   {
      if (_is_analysis_initialised)
      {
         vorbis_block_clear(&_block);
         vorbis_dsp_clear(&_dsp);
      }
      vorbis_info_clear(&_info);
      ogg_stream_clear(&_stream);
   }

   std::ofstream _file;
   ogg_stream_state _stream{};
   vorbis_info _info{};
   vorbis_dsp_state _dsp{};
   vorbis_block _block{};
   bool _is_analysis_initialised = false;
   unsigned _channel_count = 0;
};

OggVorbisEncoder::OggVorbisEncoder(std::unique_ptr<State> state) : _state(std::move(state))
{
}

OggVorbisEncoder::OggVorbisEncoder(OggVorbisEncoder&&) noexcept = default;
OggVorbisEncoder& OggVorbisEncoder::operator=(OggVorbisEncoder&&) noexcept = default;
OggVorbisEncoder::~OggVorbisEncoder() = default;

std::expected<OggVorbisEncoder, std::string>
OggVorbisEncoder::create(const std::filesystem::path& path, unsigned channel_count, unsigned sample_rate, float quality)
{
   if ((channel_count == 0) || (channel_count > maximum_channel_count))
   {
      return std::unexpected(std::format("The input has {} channels; only mono and stereo are converted.", channel_count));
   }

   auto state = std::make_unique<State>();
   state->_channel_count = channel_count;

   // every logical ogg stream carries a serial number; a random one keeps chained files apart
   std::random_device random_device;
   ogg_stream_init(&state->_stream, static_cast<int>(random_device() >> 1u));
   vorbis_info_init(&state->_info);

   const auto clamped_quality = std::clamp(quality, minimum_vorbis_quality, maximum_vorbis_quality);
   if (
      vorbis_encode_init_vbr(
         &state->_info, static_cast<long>(channel_count), static_cast<long>(sample_rate), clamped_quality / vorbis_quality_scale
      ) != 0
   )
   {
      return std::unexpected(std::format("Vorbis cannot encode {} channels at {} Hz.", channel_count, sample_rate));
   }

   vorbis_analysis_init(&state->_dsp, &state->_info);
   vorbis_block_init(&state->_dsp, &state->_block);
   state->_is_analysis_initialised = true;

   state->_file.open(path, std::ios::binary | std::ios::trunc);
   if (!state->_file)
   {
      return std::unexpected("Could not write " + path.string());
   }

   vorbis_comment comment;
   vorbis_comment_init(&comment);
   ogg_packet identification_header;
   ogg_packet comment_header;
   ogg_packet codebook_header;
   vorbis_analysis_headerout(&state->_dsp, &comment, &identification_header, &comment_header, &codebook_header);
   vorbis_comment_clear(&comment);

   ogg_stream_packetin(&state->_stream, &identification_header);
   ogg_stream_packetin(&state->_stream, &comment_header);
   ogg_stream_packetin(&state->_stream, &codebook_header);

   OggVorbisEncoder encoder{std::move(state)};

   // the audio data has to start on a page of its own
   encoder.writePages(true);
   return encoder;
}

void OggVorbisEncoder::write(std::span<const std::int16_t> interleaved_samples)
{
   const auto channel_count = _state->_channel_count;
   auto remaining_frames = interleaved_samples.size() / channel_count;
   auto next_sample = interleaved_samples.begin();

   while (remaining_frames > 0)
   {
      const auto slice_frames = std::min<std::size_t>(remaining_frames, frames_per_slice);
      float** channel_buffers = vorbis_analysis_buffer(&_state->_dsp, static_cast<int>(slice_frames));

      for (auto frame = 0u; frame < slice_frames; frame++)
      {
         for (auto channel = 0u; channel < channel_count; channel++)
         {
            channel_buffers[channel][frame] = static_cast<float>(*next_sample) / sample_scale;
            ++next_sample;
         }
      }

      vorbis_analysis_wrote(&_state->_dsp, static_cast<int>(slice_frames));
      encodePendingBlocks();
      remaining_frames -= slice_frames;
   }
}

bool OggVorbisEncoder::finish()
{
   // writing no samples tells vorbis the stream ends here
   vorbis_analysis_wrote(&_state->_dsp, 0);
   encodePendingBlocks();

   _state->_file.close();
   return !_state->_file.fail();
}

void OggVorbisEncoder::encodePendingBlocks()
{
   while (vorbis_analysis_blockout(&_state->_dsp, &_state->_block) == 1)
   {
      vorbis_analysis(&_state->_block, nullptr);
      vorbis_bitrate_addblock(&_state->_block);

      ogg_packet packet;
      while (vorbis_bitrate_flushpacket(&_state->_dsp, &packet) == 1)
      {
         ogg_stream_packetin(&_state->_stream, &packet);
         writePages(packet.e_o_s != 0);
      }
   }
}

void OggVorbisEncoder::writePages(bool should_flush)
{
   // ogg fills pages to about 4 kb on its own; only the headers and the end force a page out early
   ogg_page page;
   const auto next_page = [this, should_flush, &page]()
   { return should_flush ? ogg_stream_flush(&_state->_stream, &page) : ogg_stream_pageout(&_state->_stream, &page); };

   while (next_page() != 0)
   {
      _state->_file.write(reinterpret_cast<const char*>(page.header), page.header_len);
      _state->_file.write(reinterpret_cast<const char*>(page.body), page.body_len);
   }
}
