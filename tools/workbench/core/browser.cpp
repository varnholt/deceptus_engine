#include "browser.h"

#ifdef _WIN32
#include <windows.h>

#include <shellapi.h>

#include <string>
#endif

void openInBrowser(std::string_view address)
{
#ifdef _WIN32
   // an address is plain ascii, so widening it byte by byte is exact
   const std::wstring wide_address(address.begin(), address.end());
   ShellExecuteW(nullptr, L"open", wide_address.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
   static_cast<void>(address);
#endif
}
