#include "patchfile.h"

#include <algorithm>
#include <array>
#include <format>
#include <string_view>

#include "fuzzypatch.h"

namespace
{
// the original tool walked up this far from its executable
constexpr auto maximum_parent_levels = 12;

constexpr std::array<std::string_view, 2> level_directory_candidates{"levels/catacombs", "data/level-catacombs"};
constexpr std::array<std::string_view, 2> patch_extensions{".diff", ".patch"};
constexpr std::string_view applied_patches_directory_name = "applied_patches";

std::optional<std::filesystem::path> findLevelDirectoryBelow(const std::filesystem::path& directory)
{
   for (const auto& candidate : level_directory_candidates)
   {
      const auto candidate_path = directory / candidate;
      if (std::filesystem::is_directory(candidate_path))
      {
         return candidate_path.lexically_normal();
      }
   }

   return std::nullopt;
}

bool isPatchFile(const std::filesystem::directory_entry& entry)
{
   const auto extension = entry.path().extension().string();
   return entry.is_regular_file() && (std::ranges::find(patch_extensions, extension) != patch_extensions.end());
}

std::string describeHunkResult(const HunkResult& result)
{
   switch (result._outcome)
   {
      case HunkResult::Outcome::Applied:
         return "applied";
      case HunkResult::Outcome::AlreadyApplied:
         return "already applied - skipped";
      case HunkResult::Outcome::Failed:
         break;
   }

   return "FAILED - " + result._failure_message;
}

// returns true when no hunk of the file failed
bool applyAndLogFilePatch(const FilePatch& file_patch, const std::filesystem::path& target_directory, const PatchLog& log)
{
   log(std::format("  File: {}", file_patch._filename));

   const auto report = applyFilePatch(target_directory, file_patch);
   auto hunk_number = 1;
   for (const auto& result : report._hunk_results)
   {
      log(std::format("    hunk {}: {}", hunk_number, describeHunkResult(result)));
      hunk_number++;
   }

   return std::ranges::none_of(report._hunk_results, [](const auto& result) { return result._outcome == HunkResult::Outcome::Failed; });
}

void moveToAppliedPatches(const std::filesystem::path& patch_path, const PatchLog& log)
{
   const auto patch_name = patch_path.filename().string();
   const auto applied_directory = patch_path.parent_path() / applied_patches_directory_name;

   // a failure here shows up in the rename below
   std::error_code create_error;
   std::filesystem::create_directories(applied_directory, create_error);

   std::error_code move_error;
   std::filesystem::rename(patch_path, applied_directory / patch_name, move_error);
   if (move_error)
   {
      log(std::format("Warning: could not move patch file: {}", move_error.message()));
      return;
   }

   log(std::format("Moved to {}/{}", applied_patches_directory_name, patch_name));
}
}  // namespace

std::optional<std::filesystem::path> findLevelDirectory()
{
   auto directory = std::filesystem::current_path();

   for (auto parent_level = 0; parent_level <= maximum_parent_levels; parent_level++)
   {
      if (const auto level_directory = findLevelDirectoryBelow(directory))
      {
         return level_directory;
      }

      if (!directory.has_parent_path() || (directory.parent_path() == directory))
      {
         break;
      }
      directory = directory.parent_path();
   }

   return std::nullopt;
}

std::vector<std::filesystem::path> findPatchFiles(const std::filesystem::path& directory)
{
   std::vector<std::filesystem::path> patch_files;
   std::error_code error;

   for (const auto& entry : std::filesystem::directory_iterator(directory, error))
   {
      if (isPatchFile(entry))
      {
         patch_files.push_back(entry.path());
      }
   }

   std::ranges::sort(patch_files);
   return patch_files;
}

bool applyPatchFile(const std::filesystem::path& patch_path, const std::filesystem::path& target_directory, const PatchLog& log)
{
   const auto patch_name = patch_path.filename().string();

   const auto diff_text = readUtf8File(patch_path);
   if (!diff_text.has_value())
   {
      log(std::format("Error reading '{}': {}", patch_name, diff_text.error()));
      return false;
   }

   const auto file_patches = parseDiff(*diff_text);
   if (file_patches.empty())
   {
      log(std::format("No hunks found in '{}'.", patch_name));
      return false;
   }

   log(std::format("--- Applying '{}' ---", patch_name));

   // every file is attempted even after one failed, as each file is written or left on its own
   auto all_succeeded = true;
   for (const auto& file_patch : file_patches)
   {
      all_succeeded = applyAndLogFilePatch(file_patch, target_directory, log) && all_succeeded;
   }

   if (!all_succeeded)
   {
      log("One or more hunks failed - files with a failed hunk were not modified. Check that the context lines still match.");
      log("");
      return false;
   }

   moveToAppliedPatches(patch_path, log);
   log("Done.");
   log("");
   return true;
}
