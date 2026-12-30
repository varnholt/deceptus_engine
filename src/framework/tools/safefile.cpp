#include "safefile.h"

#include "framework/tools/log.h"

#include <fstream>
#include <iterator>
#include <system_error>

namespace
{
std::filesystem::path appendExtension(std::filesystem::path path, const char* extension)
{
   path += extension;
   return path;
}
}  // namespace

namespace SafeFile
{

std::filesystem::path getBackupPath(const std::filesystem::path& path)
{
   return appendExtension(path, ".bak");
}

std::optional<std::string> read(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return std::nullopt;
   }

   return std::string{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

bool replace(const std::filesystem::path& path, const std::string& contents)
{
   const auto temporary_path = appendExtension(path, ".tmp");

   std::ofstream file(temporary_path, std::ios::binary | std::ios::trunc);
   file << contents;
   file.close();
   if (!file)
   {
      Log::Error() << "could not write " << temporary_path.string();
      return false;
   }

   std::error_code error;
   std::filesystem::rename(temporary_path, path, error);

#ifdef __SWITCH__
   // the sd card's file system does not rename over an existing file
   if (error)
   {
      std::filesystem::remove(path, error);
      std::filesystem::rename(temporary_path, path, error);
   }
#endif

   if (error)
   {
      Log::Error() << "could not replace " << path.string() << ": " << error.message();
      return false;
   }

   return true;
}

}  // namespace SafeFile
