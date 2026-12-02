#include "entryreplacement.h"

#include <chrono>
#include <format>
#include <ranges>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
constexpr auto backups_directory_name = "backups";

// a second update on the same day gets a backup directory of its own, "backup-20261201-2"
constexpr auto first_repeated_backup_number = 2;

/// \brief a path as windows shows it, entries of the update list carry forward slashes
std::string displayPath(const std::filesystem::path& path)
{
   return std::filesystem::path{path}.make_preferred().string();
}

/// \brief the system's reason without its closing full stop, so it fits into a sentence
std::string describeError(const std::error_code& error)
{
   auto message = error.message();
   const auto last_kept = message.find_last_not_of(". \r\n");
   message.erase((last_kept == std::string::npos) ? 0 : (last_kept + 1));
   return message;
}

/// \brief the renames done so far, so they can be undone in reverse order
class RenameJournal
{
public:
   [[nodiscard]] std::expected<void, std::string> rename(const std::filesystem::path& from, const std::filesystem::path& to)
   {
      std::error_code error;
      std::filesystem::create_directories(to.parent_path(), error);
      if (!error)
      {
         std::filesystem::rename(from, to, error);
      }

      if (error)
      {
         return std::unexpected(std::format("{} could not be moved to {}: {}", displayPath(from), displayPath(to), describeError(error)));
      }

      _renames.push_back({from, to});
      return {};
   }

   /// \return the renames that could not be undone, each on a line of its own
   [[nodiscard]] std::string undo()
   {
      std::string failures;
      for (const auto& [from, to] : std::views::reverse(_renames))
      {
         std::error_code error;
         std::filesystem::rename(to, from, error);
         if (error)
         {
            failures += std::format("\n{} could not be moved back to {}: {}", displayPath(to), displayPath(from), describeError(error));
         }
      }

      _renames.clear();
      return failures;
   }

private:
   struct Rename
   {
      std::filesystem::path _from;
      std::filesystem::path _to;
   };

   std::vector<Rename> _renames;
};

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

      file_name.resize(file_name.size() * 2);
   }
#else
   std::error_code error;
   return std::filesystem::read_symlink("/proc/self/exe", error);
#endif
}

bool isSameFile(const std::filesystem::path& left, const std::filesystem::path& right)
{
   std::error_code error;
   return std::filesystem::equivalent(left, right, error);
}

/// \brief a backup directory named after today's date that does not exist yet
std::filesystem::path newBackupDirectory(const std::filesystem::path& game_directory)
{
   const std::chrono::zoned_time local_now{std::chrono::current_zone(), std::chrono::system_clock::now()};
   const auto base_name = std::format("backup-{:%Y%m%d}", local_now);
   const auto backups_directory = game_directory / backups_directory_name;

   auto backup_directory = backups_directory / base_name;
   for (auto number = first_repeated_backup_number; std::filesystem::exists(backup_directory); number++)
   {
      backup_directory = backups_directory / std::format("{}-{}", base_name, number);
   }

   return backup_directory;
}

std::expected<void, std::string> moveEntries(
   const std::filesystem::path& build_directory,
   const std::filesystem::path& game_directory,
   const std::vector<std::filesystem::path>& entries,
   EntryReplacement& replacement,
   RenameJournal& journal
)
{
   const auto running_executable = runningExecutable();

   for (const auto& entry : entries)
   {
      const auto build_path = build_directory / entry;
      const auto installed_path = game_directory / entry;

      if (!std::filesystem::exists(build_path))
      {
         replacement._unchanged_entries.push_back(entry);
         continue;
      }

      if (std::filesystem::exists(installed_path))
      {
         replacement._has_replaced_running_executable |= isSameFile(installed_path, running_executable);

         const auto backed_up = journal.rename(installed_path, replacement._backup_directory / entry);
         if (!backed_up.has_value())
         {
            return backed_up;
         }
         replacement._replaced_entries.push_back(entry);
      }
      else
      {
         replacement._added_entries.push_back(entry);
      }

      const auto installed = journal.rename(build_path, installed_path);
      if (!installed.has_value())
      {
         return installed;
      }
   }

   return {};
}
}  // namespace

std::expected<EntryReplacement, std::string> replaceEntries(
   const std::filesystem::path& build_directory,
   const std::filesystem::path& game_directory,
   const std::vector<std::filesystem::path>& entries
)
{
   EntryReplacement replacement{._backup_directory = newBackupDirectory(game_directory)};
   RenameJournal journal;

   const auto moved = moveEntries(build_directory, game_directory, entries, replacement, journal);
   if (!moved.has_value())
   {
      const auto undo_failures = journal.undo();
      if (undo_failures.empty())
      {
         // only the empty directories the backup was being laid out in are left
         std::error_code error;
         std::filesystem::remove_all(replacement._backup_directory, error);
      }

      return std::unexpected(
         undo_failures.empty() ? std::format("{}; nothing was changed", moved.error())
                               : std::format("{}; undoing the update failed as well:{}", moved.error(), undo_failures)
      );
   }

   if (replacement._replaced_entries.empty())
   {
      replacement._backup_directory.clear();
   }

   return replacement;
}
