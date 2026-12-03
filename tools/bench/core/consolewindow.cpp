#include "consolewindow.h"

#ifdef _WIN32
#include <windows.h>

#include <array>

void closeOwnConsole()
{
   // a console of the tool's own has only the tool attached; a terminal's has the shell too
   std::array<DWORD, 2> attached_process_ids{};
   const auto attached_count = GetConsoleProcessList(attached_process_ids.data(), static_cast<DWORD>(attached_process_ids.size()));
   if (attached_count != 1)
   {
      return;
   }

   ShowWindow(GetConsoleWindow(), SW_HIDE);
   FreeConsole();
}
#else
void closeOwnConsole()
{
}
#endif
