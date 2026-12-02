#include "runningexecutable.h"

#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

std::filesystem::path runningExecutable()
{
#ifdef _WIN32
   std::wstring file_name(MAX_PATH, L'\0');
   while (true)
   {
      const auto length = GetModuleFileNameW(nullptr, file_name.data(), static_cast<DWORD>(file_name.size()));
      if (length < file_name.size())
      {
         file_name.resize(length);
         return file_name;
      }

      // the path did not fit; windows paths can be longer than MAX_PATH
      file_name.resize(file_name.size() * 2);
   }
#else
   std::error_code error;
   return std::filesystem::read_symlink("/proc/self/exe", error);
#endif
}
