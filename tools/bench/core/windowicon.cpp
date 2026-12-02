#include "windowicon.h"

#ifdef _WIN32
#include <windows.h>

#include "applicationicon.h"

namespace
{
/// \brief loads the size of the icon the system draws in one place, so windows picks the matching image of
///        the .ico instead of scaling another one
HICON loadIcon(int width_metric, int height_metric)
{
   // the icon is shared and owned by the module, so it never has to be destroyed
   return static_cast<HICON>(LoadImageW(
      GetModuleHandleW(nullptr),
      MAKEINTRESOURCEW(APPLICATION_ICON_RESOURCE),
      IMAGE_ICON,
      GetSystemMetrics(width_metric),
      GetSystemMetrics(height_metric),
      LR_DEFAULTCOLOR | LR_SHARED
   ));
}
}  // namespace
#else
#include <SFML/Graphics/Image.hpp>

#include "applicationiconpng.h"
#endif

void applyApplicationIcon(sf::Window& window)
{
#ifdef _WIN32
   // sfml's setIcon would give both places one scaled picture, which blurs the 16 pixel title bar icon
   const auto window_handle = window.getNativeHandle();
   const auto big_icon = loadIcon(SM_CXICON, SM_CYICON);
   const auto small_icon = loadIcon(SM_CXSMICON, SM_CYSMICON);
   if (big_icon != nullptr)
   {
      SendMessageW(window_handle, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(big_icon));
   }

   if (small_icon != nullptr)
   {
      SendMessageW(window_handle, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(small_icon));
   }
#else
   sf::Image icon;
   if (icon.loadFromMemory(application_icon_png.data(), application_icon_png.size()))
   {
      window.setIcon(icon.getSize(), icon.getPixelsPtr());
   }
#endif
}
