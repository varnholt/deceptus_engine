#include "mp4encoder.h"

#include <format>

#include <windows.h>

#include <codecapi.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace
{
constexpr auto bytes_per_pixel = 4u;

// media foundation counts time in units of 100 nanoseconds
constexpr std::int64_t time_units_per_second = 10'000'000;

// the output type needs an average bit rate even when the rate control is quality based, which
// then treats it as a hint; this is generous for game footage at full resolution
constexpr auto average_bits_per_pixel = 0.15;

/// \brief starts com and media foundation for the calling thread and stops them again
class MediaFoundationScope
{
public:
   MediaFoundationScope()
   {
      // a thread that already joined another apartment keeps it; com then needs no uninitialise
      const auto com_result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
      _is_com_initialised = SUCCEEDED(com_result);
      _startup_result = MFStartup(MF_VERSION, MFSTARTUP_LITE);
   }

   ~MediaFoundationScope()
   {
      if (SUCCEEDED(_startup_result))
      {
         MFShutdown();
      }

      if (_is_com_initialised)
      {
         CoUninitialize();
      }
   }

   MediaFoundationScope(const MediaFoundationScope&) = delete;
   MediaFoundationScope& operator=(const MediaFoundationScope&) = delete;

   [[nodiscard]] HRESULT startupResult() const
   {
      return _startup_result;
   }

private:
   bool _is_com_initialised = false;
   HRESULT _startup_result = E_FAIL;
};

std::string describeFailure(std::string_view action, HRESULT result)
{
   return std::format("{} failed (0x{:08X})", action, static_cast<std::uint32_t>(result));
}

/// \brief sets the attributes both media types share: video, size, frame rate, square progressive pixels
HRESULT describeVideo(IMFMediaType* media_type, const Mp4Encoder::Settings& settings, const GUID& subtype)
{
   auto result = media_type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
   if (SUCCEEDED(result))
   {
      result = media_type->SetGUID(MF_MT_SUBTYPE, subtype);
   }
   if (SUCCEEDED(result))
   {
      result = media_type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
   }
   if (SUCCEEDED(result))
   {
      result = MFSetAttributeSize(media_type, MF_MT_FRAME_SIZE, settings._frame_size.x, settings._frame_size.y);
   }
   if (SUCCEEDED(result))
   {
      result = MFSetAttributeRatio(media_type, MF_MT_FRAME_RATE, settings._frames_per_second, 1);
   }
   if (SUCCEEDED(result))
   {
      result = MFSetAttributeRatio(media_type, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
   }
   return result;
}

std::int64_t frameTime(std::int64_t frame_index, std::uint32_t frames_per_second)
{
   return (frame_index * time_units_per_second) / frames_per_second;
}
}  // namespace

struct Mp4Encoder::Implementation
{
   std::expected<void, std::string> open(const std::filesystem::path& path);

   // declared first, so media foundation is shut down only after the writer below is released
   MediaFoundationScope _media_foundation;
   Settings _settings;
   ComPtr<IMFSinkWriter> _writer;
   DWORD _stream_index = 0;
   std::int64_t _frame_index = 0;
   bool _is_finished = false;
};

std::expected<void, std::string> Mp4Encoder::Implementation::open(const std::filesystem::path& path)
{
   if (FAILED(_media_foundation.startupResult()))
   {
      return std::unexpected(describeFailure("starting media foundation", _media_foundation.startupResult()));
   }

   auto result = MFCreateSinkWriterFromURL(path.c_str(), nullptr, nullptr, &_writer);
   if (FAILED(result))
   {
      return std::unexpected(describeFailure("creating " + path.string(), result));
   }

   const auto average_bit_rate = static_cast<UINT32>(
      static_cast<double>(_settings._frame_size.x) * _settings._frame_size.y * _settings._frames_per_second * average_bits_per_pixel
   );

   ComPtr<IMFMediaType> output_type;
   result = MFCreateMediaType(&output_type);
   if (SUCCEEDED(result))
   {
      result = describeVideo(output_type.Get(), _settings, MFVideoFormat_H264);
   }
   if (SUCCEEDED(result))
   {
      result = output_type->SetUINT32(MF_MT_AVG_BITRATE, average_bit_rate);
   }
   if (SUCCEEDED(result))
   {
      result = output_type->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
   }
   if (SUCCEEDED(result))
   {
      result = _writer->AddStream(output_type.Get(), &_stream_index);
   }
   if (FAILED(result))
   {
      return std::unexpected(describeFailure("setting up the h.264 stream", result));
   }

   // rgb32 is bottom up unless its stride is positive; frames are handed over top down
   ComPtr<IMFMediaType> input_type;
   result = MFCreateMediaType(&input_type);
   if (SUCCEEDED(result))
   {
      result = describeVideo(input_type.Get(), _settings, MFVideoFormat_RGB32);
   }
   if (SUCCEEDED(result))
   {
      result = input_type->SetUINT32(MF_MT_DEFAULT_STRIDE, _settings._frame_size.x * bytes_per_pixel);
   }

   // quality based rate control is what ffmpeg's crf is for x264: the bits go where the picture needs them
   ComPtr<IMFAttributes> encoder_parameters;
   if (SUCCEEDED(result))
   {
      result = MFCreateAttributes(&encoder_parameters, 2);
   }
   if (SUCCEEDED(result))
   {
      result = encoder_parameters->SetUINT32(CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_Quality);
   }
   if (SUCCEEDED(result))
   {
      result = encoder_parameters->SetUINT32(CODECAPI_AVEncCommonQuality, _settings._quality);
   }
   if (SUCCEEDED(result))
   {
      result = _writer->SetInputMediaType(_stream_index, input_type.Get(), encoder_parameters.Get());
   }
   if (FAILED(result))
   {
      return std::unexpected(describeFailure("setting up the h.264 encoder", result));
   }

   result = _writer->BeginWriting();
   if (FAILED(result))
   {
      return std::unexpected(describeFailure("starting the mp4", result));
   }

   return {};
}

Mp4Encoder::Mp4Encoder(std::unique_ptr<Implementation> implementation) : _implementation(std::move(implementation))
{
}

Mp4Encoder::~Mp4Encoder()
{
   static_cast<void>(finish());
}

std::expected<std::unique_ptr<Mp4Encoder>, std::string> Mp4Encoder::create(const std::filesystem::path& path, const Settings& settings)
{
   auto implementation = std::make_unique<Implementation>();
   implementation->_settings = settings;
   if (const auto opened = implementation->open(path); !opened)
   {
      return std::unexpected(opened.error());
   }

   return std::unique_ptr<Mp4Encoder>(new Mp4Encoder(std::move(implementation)));
}

std::expected<void, std::string> Mp4Encoder::addFrame(const sf::Image& frame)
{
   auto& state = *_implementation;
   const auto byte_count = static_cast<DWORD>(state._settings._frame_size.x * state._settings._frame_size.y * bytes_per_pixel);

   ComPtr<IMFMediaBuffer> buffer;
   auto result = MFCreateMemoryBuffer(byte_count, &buffer);
   if (FAILED(result))
   {
      return std::unexpected(describeFailure("allocating a frame", result));
   }

   BYTE* buffer_bytes = nullptr;
   result = buffer->Lock(&buffer_bytes, nullptr, nullptr);
   if (FAILED(result))
   {
      return std::unexpected(describeFailure("allocating a frame", result));
   }

   // rgb32 is blue, green, red and an unused byte in memory
   const auto* pixels = frame.getPixelsPtr();
   for (DWORD offset = 0; offset < byte_count; offset += bytes_per_pixel)
   {
      buffer_bytes[offset + 0] = pixels[offset + 2];
      buffer_bytes[offset + 1] = pixels[offset + 1];
      buffer_bytes[offset + 2] = pixels[offset + 0];
      buffer_bytes[offset + 3] = 0;
   }

   buffer->Unlock();
   buffer->SetCurrentLength(byte_count);

   const auto start_time = frameTime(state._frame_index, state._settings._frames_per_second);
   const auto end_time = frameTime(state._frame_index + 1, state._settings._frames_per_second);

   ComPtr<IMFSample> sample;
   result = MFCreateSample(&sample);
   if (SUCCEEDED(result))
   {
      result = sample->AddBuffer(buffer.Get());
   }
   if (SUCCEEDED(result))
   {
      result = sample->SetSampleTime(start_time);
   }
   if (SUCCEEDED(result))
   {
      result = sample->SetSampleDuration(end_time - start_time);
   }
   if (SUCCEEDED(result))
   {
      result = state._writer->WriteSample(state._stream_index, sample.Get());
   }
   if (FAILED(result))
   {
      return std::unexpected(describeFailure(std::format("encoding frame {}", state._frame_index), result));
   }

   state._frame_index++;
   return {};
}

std::expected<void, std::string> Mp4Encoder::finish()
{
   auto& state = *_implementation;
   if (state._is_finished || (state._writer == nullptr))
   {
      return {};
   }

   state._is_finished = true;
   const auto result = state._writer->Finalize();
   state._writer.Reset();
   if (FAILED(result))
   {
      return std::unexpected(describeFailure("completing the mp4", result));
   }

   return {};
}
