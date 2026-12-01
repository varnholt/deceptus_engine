#include "updatelist.h"

#include <algorithm>
#include <format>
#include <fstream>

#include "json/json.hpp"

namespace
{
constexpr auto white_space = " \t\r\n";

/// \brief "./data\\sprites/" as "data/sprites"
std::string normalizeEntry(const std::string& entry)
{
   auto normalized = entry;
   std::ranges::replace(normalized, '\\', '/');

   const auto first = normalized.find_first_not_of(white_space);
   const auto last = normalized.find_last_not_of(white_space);
   normalized = (first == std::string::npos) ? std::string{} : normalized.substr(first, (last - first) + 1);

   while (normalized.starts_with("./"))
   {
      normalized.erase(0, 2);
   }

   while (normalized.ends_with('/'))
   {
      normalized.pop_back();
   }

   return normalized;
}

/// \brief an entry must stay inside the game directory, or an update could replace any file on the disk
bool staysInside(const std::filesystem::path& entry)
{
   return !entry.empty() && entry.is_relative() && !entry.has_root_name() &&
          std::ranges::none_of(entry, [](const std::filesystem::path& part) { return part == ".."; });
}

bool isInside(const std::filesystem::path& entry, const std::filesystem::path& directory)
{
   const auto [directory_end, entry_position] = std::ranges::mismatch(directory, entry);
   return (directory_end == directory.end()) && (entry_position != entry.end());
}
}  // namespace

std::expected<std::vector<std::filesystem::path>, std::string> readUpdateList(const std::filesystem::path& list_file)
{
   std::ifstream file(list_file);
   if (!file)
   {
      return std::unexpected(std::format("{} could not be opened", list_file.string()));
   }

   const auto document = nlohmann::json::parse(file, nullptr, false);
   if (document.is_discarded())
   {
      return std::unexpected(std::format("{} is not valid json", list_file.string()));
   }

   const auto entries_field = document.is_object() ? document.find("entries") : document.end();
   if ((entries_field == document.end()) || !entries_field->is_array())
   {
      return std::unexpected(std::format("{} has no \"entries\" list", list_file.string()));
   }

   std::vector<std::filesystem::path> entries;
   for (const auto& entry : *entries_field)
   {
      if (!entry.is_string())
      {
         continue;
      }

      const std::filesystem::path normalized{normalizeEntry(entry.get<std::string>())};
      if (!staysInside(normalized))
      {
         return std::unexpected(std::format("{} lists {}, which is not inside the game directory", list_file.string(), entry.dump()));
      }

      entries.push_back(normalized);
   }

   // sorted, a directory comes right before what lies inside it
   std::ranges::sort(entries);
   const auto [duplicates_begin, duplicates_end] = std::ranges::unique(entries);
   entries.erase(duplicates_begin, duplicates_end);

   std::vector<std::filesystem::path> outermost_entries;
   for (const auto& entry : entries)
   {
      if (outermost_entries.empty() || !isInside(entry, outermost_entries.back()))
      {
         outermost_entries.push_back(entry);
      }
   }

   return outermost_entries;
}
