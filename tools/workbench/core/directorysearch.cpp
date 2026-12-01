#include "directorysearch.h"

#include <array>

namespace
{
// deep enough for any checkout layout, shallow enough to never wander far through a drive
constexpr auto maximum_parent_levels = 12;
}  // namespace

std::optional<std::filesystem::path> findDirectoryUpwards(std::span<const std::string_view> candidates)
{
   auto directory = std::filesystem::current_path();

   for (auto parent_level = 0; parent_level <= maximum_parent_levels; parent_level++)
   {
      for (const auto& candidate : candidates)
      {
         const auto candidate_path = directory / candidate;
         if (std::filesystem::is_directory(candidate_path))
         {
            return candidate_path.lexically_normal();
         }
      }

      if (!directory.has_parent_path() || (directory.parent_path() == directory))
      {
         break;
      }

      directory = directory.parent_path();
   }

   return std::nullopt;
}

std::optional<std::filesystem::path> findDataDirectory()
{
   static constexpr std::array<std::string_view, 1> data_directory_candidates{"data"};
   return findDirectoryUpwards(data_directory_candidates);
}
