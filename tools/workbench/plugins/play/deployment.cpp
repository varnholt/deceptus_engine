#include "deployment.h"

#include <format>

#include "runningexecutable.h"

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

constexpr auto workbench_executable = "tools/workbench/workbench.exe";
constexpr auto data_directory_name = "data";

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
      // a running game or workbench keeps its executable locked
      report._messages.push_back(std::format("could not copy {}: {}", source.string(), error.message()));
      report._is_complete = false;
      return;
   }

   report._copied_count++;
}

void copyTree(const std::filesystem::path& source_directory, const std::filesystem::path& target_directory, CopyReport& report)
{
   std::error_code error;
   for (const auto& entry : std::filesystem::recursive_directory_iterator(source_directory, error))
   {
      if (entry.is_regular_file())
      {
         copyFile(entry.path(), target_directory / std::filesystem::relative(entry.path(), source_directory), report);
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

void addSummary(CopyReport& report)
{
   report._messages.push_back(std::format("{} files copied, {} already current", report._copied_count, report._unchanged_count));
}
}  // namespace

CopyReport deployGame(
   const std::filesystem::path& repository_directory,
   const std::filesystem::path& game_executable,
   const std::filesystem::path& deploy_directory
)
{
   CopyReport report;
   requireFile(game_executable, report);
   if (!report._is_complete)
   {
      return report;
   }

   copyTree(repository_directory / data_directory_name, deploy_directory / data_directory_name, report);
   copyFile(game_executable, deploy_directory / game_executable.filename(), report);

   std::error_code error;
   for (const auto& entry : std::filesystem::directory_iterator(game_executable.parent_path(), error))
   {
      if (entry.is_regular_file() && isGameCompanion(entry.path(), game_executable))
      {
         copyFile(entry.path(), deploy_directory / entry.path().filename(), report);
      }
   }

   const auto workbench = repository_directory / workbench_executable;
   const auto deployed_workbench = deploy_directory / workbench.filename();
   std::error_code comparison_error;
   if (std::filesystem::equivalent(deployed_workbench, runningExecutable(), comparison_error))
   {
      // a deploy started by the deployed workbench itself, e.g. from an ide's build step, cannot
      // replace the running program; it is not an error, the game is deployed all the same
      report._messages.push_back(std::format("{} is running the deploy, so it is left as it is", deployed_workbench.string()));
   }
   else if (std::filesystem::is_regular_file(workbench))
   {
      copyFile(workbench, deployed_workbench, report);
   }

   addSummary(report);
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

   addSummary(report);
   return report;
}
