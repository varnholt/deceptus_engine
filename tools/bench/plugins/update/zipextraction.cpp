#include "zipextraction.h"

#include <algorithm>
#include <format>
#include <string_view>

#include "miniz.h"

namespace
{
/// \brief a zip reader that is closed however extraction ends
class ZipReader
{
public:
   ZipReader() = default;

   ~ZipReader()
   {
      if (_is_open)
      {
         mz_zip_reader_end(&_archive);
      }
   }

   ZipReader(const ZipReader&) = delete;
   ZipReader& operator=(const ZipReader&) = delete;

   [[nodiscard]] bool open(const std::filesystem::path& zip_file)
   {
      // miniz takes utf-8 file names and opens them with the wide api on windows
      const auto file_name = zip_file.u8string();
      _is_open = (mz_zip_reader_init_file(&_archive, reinterpret_cast<const char*>(file_name.c_str()), 0) != MZ_FALSE);
      return _is_open;
   }

   [[nodiscard]] mz_zip_archive& archive()
   {
      return _archive;
   }

private:
   mz_zip_archive _archive{};
   bool _is_open = false;
};

std::string describeZipError(mz_zip_archive& archive)
{
   return mz_zip_get_error_string(mz_zip_get_last_error(&archive));
}

/// \brief the entry's path below the target directory, empty when it would lead outside of it
std::filesystem::path safeRelativePath(std::string_view entry_name)
{
   const std::filesystem::path relative_path{std::u8string_view{reinterpret_cast<const char8_t*>(entry_name.data()), entry_name.size()}};
   const auto leaves_target = relative_path.empty() || relative_path.has_root_name() || relative_path.has_root_directory() ||
                              std::ranges::any_of(relative_path, [](const std::filesystem::path& part) { return part == ".."; });
   return leaves_target ? std::filesystem::path{} : relative_path.lexically_normal();
}

std::expected<void, std::string> extractEntry(mz_zip_archive& archive, mz_uint entry_index, const std::filesystem::path& target_directory)
{
   mz_zip_archive_file_stat entry_stat{};
   if (mz_zip_reader_file_stat(&archive, entry_index, &entry_stat) == MZ_FALSE)
   {
      return std::unexpected(std::format("entry {} cannot be read: {}", entry_index, describeZipError(archive)));
   }

   const auto relative_path = safeRelativePath(entry_stat.m_filename);
   if (relative_path.empty())
   {
      return std::unexpected(std::format("the archive entry {} points outside the target directory", entry_stat.m_filename));
   }

   const auto target_path = target_directory / relative_path;
   std::error_code error;
   if (entry_stat.m_is_directory != MZ_FALSE)
   {
      std::filesystem::create_directories(target_path, error);
      return error ? std::unexpected(std::format("{} cannot be created: {}", target_path.string(), error.message()))
                   : std::expected<void, std::string>{};
   }

   std::filesystem::create_directories(target_path.parent_path(), error);
   if (error)
   {
      return std::unexpected(std::format("{} cannot be created: {}", target_path.parent_path().string(), error.message()));
   }

   const auto target_name = target_path.u8string();
   if (mz_zip_reader_extract_to_file(&archive, entry_index, reinterpret_cast<const char*>(target_name.c_str()), 0) == MZ_FALSE)
   {
      return std::unexpected(std::format("{} cannot be unpacked: {}", entry_stat.m_filename, describeZipError(archive)));
   }

   return {};
}
}  // namespace

std::expected<void, std::string> extractZip(
   const std::filesystem::path& zip_file,
   const std::filesystem::path& target_directory,
   const ExtractionProgress& progress,
   std::stop_token stop_token
)
{
   ZipReader reader;
   if (!reader.open(zip_file))
   {
      return std::unexpected(std::format("{} is not a readable zip archive: {}", zip_file.string(), describeZipError(reader.archive())));
   }

   auto& archive = reader.archive();
   const auto entry_count = mz_zip_reader_get_num_files(&archive);
   for (mz_uint entry_index = 0; entry_index < entry_count; entry_index++)
   {
      if (stop_token.stop_requested())
      {
         return std::unexpected("unpacking was cancelled");
      }

      const auto extracted = extractEntry(archive, entry_index, target_directory);
      if (!extracted.has_value())
      {
         return extracted;
      }

      if (progress)
      {
         progress(entry_index + 1, entry_count);
      }
   }

   return {};
}
