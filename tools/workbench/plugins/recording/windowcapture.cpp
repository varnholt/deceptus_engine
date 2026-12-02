#include "windowcapture.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <thread>
#include <utility>

#include <windows.h>

#include <d3d11.h>
#include <dwmapi.h>
#include <dxgi.h>

#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Foundation.Metadata.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.Graphics.DirectX.h>

namespace
{
namespace capture = winrt::Windows::Graphics::Capture;
namespace direct3d = winrt::Windows::Graphics::DirectX::Direct3D11;

// two buffers let the game present into one while the other is copied
constexpr auto frame_pool_buffer_count = 2;

// the desktop window manager delivers the first picture with the next composition, which is
// well within this unless the window is hidden
constexpr auto first_frame_timeout = std::chrono::seconds(2);
constexpr auto first_frame_poll_interval = std::chrono::milliseconds(5);

constexpr auto bytes_per_pixel = 4u;

/// \brief joins the multithreaded apartment for as long as it lives
///
/// the capture api's objects are free threaded, so the thread that uses them only needs some
/// apartment; this one is left again when the capture ends
class MultithreadedApartment
{
public:
   MultithreadedApartment()
   {
      winrt::init_apartment(winrt::apartment_type::multi_threaded);
   }

   ~MultithreadedApartment()
   {
      winrt::uninit_apartment();
   }

   MultithreadedApartment(const MultithreadedApartment&) = delete;
   MultithreadedApartment& operator=(const MultithreadedApartment&) = delete;
};

/// \brief the client area inside the captured surface
///
/// the capture holds the window as the desktop window manager draws it, which starts at the
/// extended frame bounds rather than at the window rectangle with its invisible resize border
std::expected<D3D11_BOX, std::string> clientAreaInSurface(HWND window, sf::Vector2u surface_size)
{
   RECT frame_bounds{};
   if (FAILED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &frame_bounds, sizeof(frame_bounds))))
   {
      return std::unexpected(std::string{"the game window's frame bounds are unknown"});
   }

   RECT client_rectangle{};
   POINT client_origin{0, 0};
   if ((GetClientRect(window, &client_rectangle) == FALSE) || (ClientToScreen(window, &client_origin) == FALSE))
   {
      return std::unexpected(std::string{"the game window's client area is unknown"});
   }

   const auto left = std::max(client_origin.x - frame_bounds.left, 0L);
   const auto top = std::max(client_origin.y - frame_bounds.top, 0L);
   const auto right = std::min(left + client_rectangle.right, static_cast<LONG>(surface_size.x));
   const auto bottom = std::min(top + client_rectangle.bottom, static_cast<LONG>(surface_size.y));
   if ((right <= left) || (bottom <= top))
   {
      return std::unexpected(std::string{"the game window has no visible client area; is it minimised?"});
   }

   return D3D11_BOX{
      .left = static_cast<UINT>(left),
      .top = static_cast<UINT>(top),
      .front = 0,
      .right = static_cast<UINT>(right),
      .bottom = static_cast<UINT>(bottom),
      .back = 1,
   };
}

sf::Vector2u boxSize(const D3D11_BOX& box)
{
   return {box.right - box.left, box.bottom - box.top};
}

std::string describe(const winrt::hresult_error& error)
{
   return std::format("{} (0x{:08X})", winrt::to_string(error.message()), static_cast<std::uint32_t>(error.code().value));
}

BOOL CALLBACK collectProcessWindow(HWND window, LPARAM parameter)
{
   auto& [process_id, found_window] = *reinterpret_cast<std::pair<DWORD, HWND>*>(parameter);

   DWORD window_process_id = 0;
   GetWindowThreadProcessId(window, &window_process_id);
   const auto is_top_level = (GetWindow(window, GW_OWNER) == nullptr);
   if ((window_process_id != process_id) || !is_top_level || (IsWindowVisible(window) == FALSE))
   {
      return TRUE;
   }

   found_window = window;
   return FALSE;
}
}  // namespace

struct WindowCapture::Implementation
{
   std::expected<void, std::string> start(HWND window);
   std::expected<capture::Direct3D11CaptureFrame, std::string> waitForFirstFrame();
   std::expected<void, std::string> createStagingTexture(const D3D11_BOX& client_area);
   std::expected<sf::Image, std::string> copyClientArea(const capture::Direct3D11CaptureFrame& frame);

   // the apartment is declared first so it is left only after every object below is released
   MultithreadedApartment _apartment;
   HWND _window = nullptr;
   winrt::com_ptr<ID3D11Device> _device;
   winrt::com_ptr<ID3D11DeviceContext> _context;
   capture::GraphicsCaptureItem _item{nullptr};
   capture::Direct3D11CaptureFramePool _frame_pool{nullptr};
   capture::GraphicsCaptureSession _session{nullptr};
   winrt::Windows::Graphics::SizeInt32 _surface_size{};
   winrt::com_ptr<ID3D11Texture2D> _staging_texture;  //!< client area sized, readable by the cpu
   sf::Vector2u _frame_size;
   sf::Image _last_frame;
};

std::expected<void, std::string> WindowCapture::Implementation::start(HWND window)
{
   _window = window;

   if (!capture::GraphicsCaptureSession::IsSupported())
   {
      return std::unexpected(std::string{"this windows version cannot capture windows"});
   }

   const auto device_result = D3D11CreateDevice(
      nullptr,
      D3D_DRIVER_TYPE_HARDWARE,
      nullptr,
      D3D11_CREATE_DEVICE_BGRA_SUPPORT,
      nullptr,
      0,
      D3D11_SDK_VERSION,
      _device.put(),
      nullptr,
      _context.put()
   );

   if (FAILED(device_result))
   {
      return std::unexpected(std::format("no direct3d 11 device (0x{:08X})", static_cast<std::uint32_t>(device_result)));
   }

   winrt::com_ptr<IInspectable> inspectable_device;
   winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(_device.as<IDXGIDevice>().get(), inspectable_device.put()));
   const auto capture_device = inspectable_device.as<direct3d::IDirect3DDevice>();

   const auto item_factory = winrt::get_activation_factory<capture::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
   winrt::check_hresult(item_factory->CreateForWindow(window, winrt::guid_of<capture::GraphicsCaptureItem>(), winrt::put_abi(_item)));

   _surface_size = _item.Size();
   _frame_pool = capture::Direct3D11CaptureFramePool::CreateFreeThreaded(
      capture_device, winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized, frame_pool_buffer_count, _surface_size
   );
   _session = _frame_pool.CreateCaptureSession(_item);

   // the mouse pointer is not part of the game; windows 10 versions before 2004 always draw it
   const auto can_hide_cursor = winrt::Windows::Foundation::Metadata::ApiInformation::IsPropertyPresent(
      winrt::name_of<capture::GraphicsCaptureSession>(), L"IsCursorCaptureEnabled"
   );
   if (can_hide_cursor)
   {
      _session.IsCursorCaptureEnabled(false);
   }

   _session.StartCapture();

   const auto first_frame = waitForFirstFrame();
   if (!first_frame.has_value())
   {
      return std::unexpected(first_frame.error());
   }

   const auto client_area =
      clientAreaInSurface(_window, {static_cast<unsigned>(_surface_size.Width), static_cast<unsigned>(_surface_size.Height)});
   if (!client_area.has_value())
   {
      return std::unexpected(client_area.error());
   }

   if (const auto created = createStagingTexture(*client_area); !created)
   {
      return created;
   }

   auto image = copyClientArea(*first_frame);
   if (!image.has_value())
   {
      return std::unexpected(image.error());
   }

   _last_frame = std::move(*image);
   return {};
}

std::expected<capture::Direct3D11CaptureFrame, std::string> WindowCapture::Implementation::waitForFirstFrame()
{
   const auto deadline = std::chrono::steady_clock::now() + first_frame_timeout;
   while (std::chrono::steady_clock::now() < deadline)
   {
      if (auto frame = _frame_pool.TryGetNextFrame())
      {
         return frame;
      }
      std::this_thread::sleep_for(first_frame_poll_interval);
   }

   return std::unexpected(std::string{"the game window showed no picture; is it minimised?"});
}

std::expected<void, std::string> WindowCapture::Implementation::createStagingTexture(const D3D11_BOX& client_area)
{
   _frame_size = boxSize(client_area);

   D3D11_TEXTURE2D_DESC description{};
   description.Width = _frame_size.x;
   description.Height = _frame_size.y;
   description.MipLevels = 1;
   description.ArraySize = 1;
   description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
   description.SampleDesc.Count = 1;
   description.Usage = D3D11_USAGE_STAGING;
   description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

   const auto result = _device->CreateTexture2D(&description, nullptr, _staging_texture.put());
   if (FAILED(result))
   {
      return std::unexpected(std::format("no texture to read the frames through (0x{:08X})", static_cast<std::uint32_t>(result)));
   }

   return {};
}

std::expected<sf::Image, std::string> WindowCapture::Implementation::copyClientArea(const capture::Direct3D11CaptureFrame& frame)
{
   const auto content_size = frame.ContentSize();
   if ((content_size.Width != _surface_size.Width) || (content_size.Height != _surface_size.Height))
   {
      return std::unexpected(std::string{"the game window changed its size during the recording"});
   }

   const auto client_area =
      clientAreaInSurface(_window, {static_cast<unsigned>(_surface_size.Width), static_cast<unsigned>(_surface_size.Height)});
   if (!client_area.has_value())
   {
      return std::unexpected(client_area.error());
   }

   if (boxSize(*client_area) != _frame_size)
   {
      return std::unexpected(std::string{"the game window changed its size during the recording"});
   }

   winrt::com_ptr<ID3D11Texture2D> surface_texture;
   const auto surface_access = frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
   winrt::check_hresult(surface_access->GetInterface(winrt::guid_of<ID3D11Texture2D>(), surface_texture.put_void()));

   _context->CopySubresourceRegion(_staging_texture.get(), 0, 0, 0, 0, surface_texture.get(), 0, &*client_area);

   D3D11_MAPPED_SUBRESOURCE mapped{};
   const auto map_result = _context->Map(_staging_texture.get(), 0, D3D11_MAP_READ, 0, &mapped);
   if (FAILED(map_result))
   {
      return std::unexpected(std::format("reading a frame failed (0x{:08X})", static_cast<std::uint32_t>(map_result)));
   }

   // the surface is bgra and its alpha is whatever the game left in its back buffer; the
   // recording keeps rgba with every pixel opaque
   sf::Image image(_frame_size);
   auto* const pixels = const_cast<std::uint8_t*>(image.getPixelsPtr());
   for (auto row = 0u; row < _frame_size.y; row++)
   {
      const auto* source = static_cast<const std::uint8_t*>(mapped.pData) + (static_cast<std::size_t>(row) * mapped.RowPitch);
      auto* destination = pixels + (static_cast<std::size_t>(row) * _frame_size.x * bytes_per_pixel);
      for (auto column = 0u; column < _frame_size.x; column++)
      {
         destination[0] = source[2];
         destination[1] = source[1];
         destination[2] = source[0];
         destination[3] = 0xFF;
         source += bytes_per_pixel;
         destination += bytes_per_pixel;
      }
   }

   _context->Unmap(_staging_texture.get(), 0);
   return image;
}

WindowCapture::WindowCapture(std::unique_ptr<Implementation> implementation) : _implementation(std::move(implementation))
{
}

WindowCapture::~WindowCapture()
{
   if ((_implementation != nullptr) && (_implementation->_session != nullptr))
   {
      _implementation->_session.Close();
      _implementation->_frame_pool.Close();
   }
}

std::expected<std::unique_ptr<WindowCapture>, std::string> WindowCapture::create(NativeWindowHandle window)
{
   // a dpi unaware thread is handed window coordinates scaled to 96 dpi, while the captured
   // surface is in physical pixels; at 125% the client area would be cut from the wrong place
   SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

   // the capture api delivers nothing for a minimised window
   if (IsIconic(window) != FALSE)
   {
      ShowWindow(window, SW_RESTORE);
   }

   try
   {
      auto implementation = std::make_unique<Implementation>();
      if (const auto started = implementation->start(window); !started)
      {
         return std::unexpected(started.error());
      }

      return std::unique_ptr<WindowCapture>(new WindowCapture(std::move(implementation)));
   }
   catch (const winrt::hresult_error& error)
   {
      return std::unexpected("the game window cannot be captured: " + describe(error));
   }
}

sf::Vector2u WindowCapture::frameSize() const
{
   return _implementation->_frame_size;
}

std::expected<sf::Image, std::string> WindowCapture::captureFrame()
{
   if (IsWindow(_implementation->_window) == FALSE)
   {
      return std::unexpected(std::string{"the game window was closed"});
   }

   try
   {
      // only the newest of the frames that arrived since the last call is kept
      capture::Direct3D11CaptureFrame newest_frame{nullptr};
      while (auto frame = _implementation->_frame_pool.TryGetNextFrame())
      {
         newest_frame = frame;
      }

      if (newest_frame != nullptr)
      {
         auto image = _implementation->copyClientArea(newest_frame);
         if (!image.has_value())
         {
            return std::unexpected(image.error());
         }
         _implementation->_last_frame = std::move(*image);
      }

      return _implementation->_last_frame;
   }
   catch (const winrt::hresult_error& error)
   {
      return std::unexpected("capturing a frame failed: " + describe(error));
   }
}

void bringToFront(NativeWindowHandle window)
{
   SetForegroundWindow(window);
}

std::optional<NativeWindowHandle> findProcessWindow(std::uint32_t process_id)
{
   std::pair<DWORD, HWND> search{process_id, nullptr};
   EnumWindows(collectProcessWindow, reinterpret_cast<LPARAM>(&search));
   if (search.second == nullptr)
   {
      return std::nullopt;
   }

   return search.second;
}
