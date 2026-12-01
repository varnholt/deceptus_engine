#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <stop_token>
#include <string>

/// \brief files unpacked so far and the number of entries in the archive
using ExtractionProgress = std::function<void(std::size_t extracted_count, std::size_t total_count)>;

/// \brief unpacks every file of a zip archive into a directory, keeping the archive's folders
///
/// entries whose path would leave the target directory are refused, so a damaged or crafted
/// archive cannot write elsewhere on the disk
/// \return nothing on success, otherwise why unpacking stopped; a stop request ends it early
[[nodiscard]] std::expected<void, std::string> extractZip(
   const std::filesystem::path& zip_file,
   const std::filesystem::path& target_directory,
   const ExtractionProgress& progress,
   std::stop_token stop_token
);
