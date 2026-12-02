#include "runningexecutable.h"

#include <string>

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>

#include <cstdint>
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
#elif defined(__APPLE__)
   // the first call reports the size the path needs
   std::uint32_t size = 0;
   _NSGetExecutablePath(nullptr, &size);
   std::string file_name(size, '\0');
   if (_NSGetExecutablePath(file_name.data(), &size) != 0)
   {
      return {};
   }

   // the path is the one the program was started with and may lead through symbolic links
   file_name.resize(file_name.find('\0'));
   std::error_code error;
   return std::filesystem::weakly_canonical(file_name, error);
#else
   std::error_code error;
   return std::filesystem::read_symlink("/proc/self/exe", error);
#endif
}
