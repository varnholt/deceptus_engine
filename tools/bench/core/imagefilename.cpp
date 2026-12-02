#include "imagefilename.h"

std::string fileBaseName(const std::filesystem::path& path)
{
   const auto file_name = path.filename().string();
   return file_name.substr(0, file_name.find('.'));
}

std::string fileSuffix(const std::filesystem::path& path)
{
   const auto file_name = path.filename().string();
   const auto dot_position = file_name.rfind('.');

   if (dot_position == std::string::npos)
   {
      return {};
   }

   return file_name.substr(dot_position + 1);
}
