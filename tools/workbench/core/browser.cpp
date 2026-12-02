#include "browser.h"

#ifdef _WIN32
#include <windows.h>

#include <shellapi.h>

#include <string>
#else
#include <filesystem>
#include <string>

#include "detachedprocess.h"

namespace
{
#ifdef __APPLE__
constexpr auto opener_program = "open";
#else
// the freedesktop.org tool that hands an address to the desktop's default browser
constexpr auto opener_program = "xdg-open";
#endif
}  // namespace
#endif

void openInBrowser(std::string_view address)
{
#ifdef _WIN32
   // an address is plain ascii, so widening it byte by byte is exact
   const std::wstring wide_address(address.begin(), address.end());
   ShellExecuteW(nullptr, L"open", wide_address.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
   // a browser that does not open is noticed by the user; there is nothing better to do about it
   static_cast<void>(startDetachedProcess(opener_program, {std::string{address}}, std::filesystem::current_path()));
#endif
}
