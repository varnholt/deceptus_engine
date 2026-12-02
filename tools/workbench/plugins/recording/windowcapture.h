#pragma once

#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>

#include <SFML/Graphics/Image.hpp>

struct HWND__;
using NativeWindowHandle = HWND__*;

/// \brief captures the client area of one window with windows.graphics.capture
///
/// the capture api reads the window's own surface from the desktop window manager, so another
/// window on top of the game, or the workbench itself, never ends up in the recording, and no
/// region of the screen has to be kept clear. the title bar and border are cut away, so a frame
/// is exactly the pixels the game drew.
///
/// create and use it on one thread: the thread is made per monitor dpi aware and joins the
/// multithreaded apartment, so window coordinates are physical pixels like the captured surface.
class WindowCapture
{
public:
   /// \brief starts capturing the window and waits for its first frame
   /// \return the capture, or why the window cannot be captured
   [[nodiscard]] static std::expected<std::unique_ptr<WindowCapture>, std::string> create(NativeWindowHandle window);

   ~WindowCapture();

   WindowCapture(const WindowCapture&) = delete;
   WindowCapture& operator=(const WindowCapture&) = delete;

   /// \brief the size of the client area when the capture started; every frame has this size
   [[nodiscard]] sf::Vector2u frameSize() const;

   /// \brief the newest picture of the client area
   ///
   /// the game presents at its own pace, so when it has not presented since the last call the
   /// previous picture is returned again; that keeps a recording at a steady frame rate
   /// \return the picture, or why there is none, e.g. because the window was closed or resized
   [[nodiscard]] std::expected<sf::Image, std::string> captureFrame();

private:
   struct Implementation;
   explicit WindowCapture(std::unique_ptr<Implementation> implementation);

   std::unique_ptr<Implementation> _implementation;
};

/// \brief makes the window the foreground window, so it receives the keyboard
void bringToFront(NativeWindowHandle window);

/// \brief the visible top level window of a process, once it has one
[[nodiscard]] std::optional<NativeWindowHandle> findProcessWindow(std::uint32_t process_id);
