#include "fatalerror.h"

#include <iostream>

#include "framework/tools/log.h"

#ifdef _WIN32
#include <windows.h>
#endif

void showFatalError(const std::string& message)
{
   Log::Error() << message;
   Log::flush();
   std::cerr << message << std::endl;

#ifdef _WIN32
   const auto wide_length = MultiByteToWideChar(CP_UTF8, 0, message.c_str(), -1, nullptr, 0);
   std::wstring wide_message(static_cast<size_t>(wide_length), L'\0');
   MultiByteToWideChar(CP_UTF8, 0, message.c_str(), -1, wide_message.data(), wide_length);
   MessageBoxW(nullptr, wide_message.c_str(), L"Cannot start the game", MB_OK | MB_ICONERROR);
#endif
}
