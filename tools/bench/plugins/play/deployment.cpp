#include "deployment.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <vector>

#include "executablefile.h"
#include "toolname.h"

namespace
{
// a development build needs the sdl library next to it, and its symbols make a crash readable;
// a build folder also holds other programs' symbols, which the game does not need
constexpr auto library_extension = ".dll";
constexpr auto symbols_extension = ".pdb";

/// \brief whether a file next to the game executable belongs to the game: any library, but only the
///        game's own symbols
bool isGameCompanion(const std::filesystem::path& file, const std::filesystem::path& game_executable)
{
   const auto extension = file.extension();
   if (extension == library_extension)
   {
      return true;
   }

   return (extension == symbols_extension) && (file.stem() == game_executable.stem());
}

constexpr auto data_directory_name = "data";
constexpr auto configuration_directory_name = "config";

// files are compared in blocks of this size, enough for the small json files the game saves
constexpr auto comparison_block_size = 64 * 1024;

bool isCurrent(const std::filesystem::path& source, const std::filesystem::path& target)
{
   std::error_code error;
   if (!std::filesystem::exists(target, error))
   {
      return false;
   }

   return (std::filesystem::file_size(source, error) == std::filesystem::file_size(target, error)) &&
          (std::filesystem::last_write_time(source, error) == std::filesystem::last_write_time(target, error));
}

void copyFile(const std::filesystem::path& source, const std::filesystem::path& target, CopyReport& report)
{
   if (isCurrent(source, target))
   {
      report._unchanged_count++;
      return;
   }

   std::error_code error;
   std::filesystem::create_directories(target.parent_path(), error);
   std::filesystem::copy_file(source, target, std::filesystem::copy_options::overwrite_existing, error);
   if (error)
   {
      // a running game or tool keeps its executable locked
      report._messages.push_back(std::format("could not copy {}: {}", source.string(), error.message()));
      report._is_complete = false;
      return;
   }

   report._copied_count++;
}

// a running program cannot be overwritten, but it can be renamed; the next start uses the new copy
constexpr auto replaced_executable_extension = ".previous";

/// \brief copies the tool, moving a running copy at the target aside first
void copyTool(const std::filesystem::path& source, const std::filesystem::path& target, CopyReport& report)
{
   auto replaced_target = target;
   replaced_target += replaced_executable_extension;

   // a copy moved aside by an earlier deploy can go once that program has been closed
   std::error_code error;
   std::filesystem::remove(replaced_target, error);

   if (isCurrent(source, target))
   {
      report._unchanged_count++;
      return;
   }

   if (std::filesystem::exists(target, error))
   {
      std::filesystem::rename(target, replaced_target, error);
      if (error)
      {
         report._messages.push_back(std::format("could not move {} aside: {}", target.string(), error.message()));
         report._is_complete = false;
         return;
      }
   }

   copyFile(source, target, report);
}

bool haveSameContents(const std::filesystem::path& first, const std::filesystem::path& second)
{
   std::error_code error;
   if (std::filesystem::file_size(first, error) != std::filesystem::file_size(second, error))
   {
      return false;
   }

   std::ifstream first_file(first, std::ios::binary);
   std::ifstream second_file(second, std::ios::binary);
   // on the heap: the deploy runs on a background thread, whose stack is no place for two large blocks
   std::vector<char> first_block(comparison_block_size);
   std::vector<char> second_block(comparison_block_size);
   while (first_file && second_file)
   {
      first_file.read(first_block.data(), first_block.size());
      second_file.read(second_block.data(), second_block.size());
      if (
         (first_file.gcount() != second_file.gcount()) ||
         !std::equal(first_block.begin(), first_block.begin() + first_file.gcount(), second_block.begin())
      )
      {
         return false;
      }
   }

   return first_file.eof() && second_file.eof();
}

/// \brief whether the deploy folder's copy of a file was changed after the repository's, e.g. saved by the game
bool isNewerAndDifferent(const std::filesystem::path& repository_file, const std::filesystem::path& deployed_file)
{
   std::error_code error;
   if (!std::filesystem::exists(deployed_file, error))
   {
      return false;
   }

   const auto deployed_time = std::filesystem::last_write_time(deployed_file, error);
   const auto repository_time = std::filesystem::last_write_time(repository_file, error);
   if (error || (deployed_time <= repository_time))
   {
      return false;
   }

   return !haveSameContents(repository_file, deployed_file);
}

void copyDataFile(
   const std::filesystem::path& source,
   const std::filesystem::path& target,
   NewerFilePolicy newer_file_policy,
   CopyReport& report
)
{
   if ((newer_file_policy == NewerFilePolicy::Keep) && isNewerAndDifferent(source, target))
   {
      report._kept_files.push_back({._deployed_file = target, ._repository_file = source});
      report._messages.push_back(
         std::format("[w] kept the game's newer {}; copy it back to the repository or deploy with --overwrite", target.string())
      );
      return;
   }

   copyFile(source, target, report);
}

void copyDataTree(
   const std::filesystem::path& source_directory,
   const std::filesystem::path& target_directory,
   NewerFilePolicy newer_file_policy,
   CopyReport& report
)
{
   std::error_code error;
   for (const auto& entry : std::filesystem::recursive_directory_iterator(source_directory, error))
   {
      if (entry.is_regular_file())
      {
         copyDataFile(
            entry.path(), target_directory / std::filesystem::relative(entry.path(), source_directory), newer_file_policy, report
         );
      }
   }

   if (error)
   {
      report._messages.push_back(std::format("could not read {}: {}", source_directory.string(), error.message()));
      report._is_complete = false;
   }
}

void requireFile(const std::filesystem::path& file, CopyReport& report)
{
   if (!std::filesystem::is_regular_file(file))
   {
      report._messages.push_back(std::format("{} does not exist", file.string()));
      report._is_complete = false;
   }
}

std::string describeFolder(const std::filesystem::path& directory)
{
   // the summary is often the only line someone reads, so it names the folder in full
   return std::filesystem::absolute(directory).lexically_normal().string();
}

void addSummary(CopyReport& report, const std::string& destination)
{
   auto summary =
      std::format("{} files copied to {}, {} already current", report._copied_count, destination, report._unchanged_count);
   if (!report._kept_files.empty())
   {
      summary += std::format(", {} newer in the deploy folder kept", report._kept_files.size());
   }
   report._messages.push_back(summary);
}
}  // namespace

CopyReport deployGame(
   const std::filesystem::path& repository_directory,
   const std::filesystem::path& game_executable,
   const std::filesystem::path& deploy_directory,
   NewerFilePolicy newer_file_policy
)
{
   CopyReport report;
   requireFile(game_executable, report);
   if (!report._is_complete)
   {
      return report;
   }

   copyDataTree(repository_directory / data_directory_name, deploy_directory / data_directory_name, newer_file_policy, report);
   copyFile(game_executable, deploy_directory / game_executable.filename(), report);

   std::error_code error;
   for (const auto& entry : std::filesystem::directory_iterator(game_executable.parent_path(), error))
   {
      if (entry.is_regular_file() && isGameCompanion(entry.path(), game_executable))
      {
         copyFile(entry.path(), deploy_directory / entry.path().filename(), report);
      }
   }

   // the engine's build puts the tool next to the game, built from the same sources
   const auto built_tool = game_executable.parent_path() / executableFileName(tool_name);
   const auto deployed_tool = deploy_directory / built_tool.filename();
   if (std::filesystem::is_regular_file(built_tool))
   {
      // the deployed tool may be open, or may even be running this deploy; it is replaced either way
      copyTool(built_tool, deployed_tool, report);
   }
   else
   {
      // a game built with BUILD_DEVELOPER_TOOLS=OFF has no tool next to it; the game is deployed all the same
      report._messages.push_back(
         std::format("no {} next to the game, so the deploy folder's is left as it is", built_tool.filename().string())
      );
   }

   addSummary(report, describeFolder(deploy_directory));
   return report;
}

std::vector<NewerDeployedFile>
findNewerDeployedConfiguration(const std::filesystem::path& repository_directory, const std::filesystem::path& deploy_directory)
{
   const auto deployed_configuration = deploy_directory / data_directory_name / configuration_directory_name;
   const auto repository_configuration = repository_directory / data_directory_name / configuration_directory_name;

   std::vector<NewerDeployedFile> newer_files;
   std::error_code error;
   for (const auto& entry : std::filesystem::recursive_directory_iterator(deployed_configuration, error))
   {
      if (!entry.is_regular_file())
      {
         continue;
      }

      // a file only the game has, such as a new save, is not the repository's to take back
      const auto repository_file = repository_configuration / std::filesystem::relative(entry.path(), deployed_configuration);
      if (std::filesystem::is_regular_file(repository_file) && isNewerAndDifferent(repository_file, entry.path()))
      {
         newer_files.push_back({._deployed_file = entry.path(), ._repository_file = repository_file});
      }
   }

   return newer_files;
}

CopyReport copyBackToRepository(std::span<const NewerDeployedFile> files)
{
   CopyReport report;
   for (const auto& file : files)
   {
      // the copy keeps the deployed file's time, so the next deploy finds both copies current
      copyFile(file._deployed_file, file._repository_file, report);
   }

   addSummary(report, "the repository");
   return report;
}

CopyReport collectFiles(std::span<const std::filesystem::path> files, const std::filesystem::path& target_directory)
{
   CopyReport report;
   for (const auto& file : files)
   {
      requireFile(file, report);
   }

   if (!report._is_complete)
   {
      return report;
   }

   for (const auto& file : files)
   {
      copyFile(file, target_directory / file.filename(), report);
   }

   addSummary(report, describeFolder(target_directory));
   return report;
}
