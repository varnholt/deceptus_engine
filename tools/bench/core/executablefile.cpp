#include "executablefile.h"

#include <format>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>

#include <cstdlib>
#include <ranges>
#endif

namespace
{
#ifdef _WIN32
constexpr auto executable_extension = ".exe";
#else
constexpr auto executable_extension = "";
constexpr auto path_separator = ':';
#endif
}  // namespace

std::string executableFileName(std::string_view name)
{
   return std::string{name} + executable_extension;
}

std::vector<std::string> executableFileExtensions()
{
   return {executable_extension};
}

std::expected<std::filesystem::path, std::string> findExecutable(const std::filesystem::path& executable)
{
   if (executable.has_parent_path())
   {
      return executable;
   }

#ifdef _WIN32
   std::wstring found(MAX_PATH, L'\0');
   const auto length = SearchPathW(nullptr, executable.c_str(), L".exe", static_cast<DWORD>(found.size()), found.data(), nullptr);
   if ((length > 0) && (length < found.size()))
   {
      found.resize(length);
      return std::filesystem::path(found);
   }
#else
   const auto* path_variable = std::getenv("PATH");
   const std::string_view directories = (path_variable != nullptr) ? path_variable : "";
   for (const auto directory : std::views::split(directories, path_separator))
   {
      // an empty entry stands for the current directory
      const std::string_view directory_name(directory.begin(), directory.end());
      const auto candidate = (directory_name.empty() ? std::filesystem::path(".") : std::filesystem::path(directory_name)) / executable;

      std::error_code error;
      if (std::filesystem::is_regular_file(candidate, error) && (access(candidate.c_str(), X_OK) == 0))
      {
         return candidate;
      }
   }
#endif

   return std::unexpected(std::format("{} is not on the PATH", executable.string()));
}
