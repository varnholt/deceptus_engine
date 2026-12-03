#include "buildserver.h"

#include <format>

#include "json/json.hpp"

#include "webrequest.h"

namespace
{
constexpr auto release_address = "https://api.github.com/repos/varnholt/deceptus_engine/releases/tags/latest";

// the windows package, as .github/workflows/windows.yml names it
constexpr auto package_file_name = "deceptus-windows.zip";

// "2026-12-01T03:23:22Z": the date, then hours and minutes after the 't'
constexpr auto date_length = 10;
constexpr auto time_offset = 11;
constexpr auto hours_and_minutes_length = 5;

/// \brief the text of a field, empty when the field is missing or not text
std::string textField(const nlohmann::json& object, const char* key)
{
   const auto field = object.find(key);
   return ((field != object.end()) && field->is_string()) ? field->get<std::string>() : std::string{};
}

/// \brief the array in a field, null when the field is missing or not an array
const nlohmann::json* arrayField(const nlohmann::json& object, const char* key)
{
   if (!object.is_object())
   {
      return nullptr;
   }

   const auto field = object.find(key);
   return ((field != object.end()) && field->is_array()) ? &*field : nullptr;
}

BuildRelease readPackage(const nlohmann::json& asset)
{
   const auto size = asset.find("size");
   const auto label = textField(asset, "label");
   return BuildRelease{
      // a file uploaded by hand may have no label
      ._description = label.empty() ? std::string{package_file_name} : label,
      ._published_time = textField(asset, "updated_at"),
      ._file_name = package_file_name,
      ._download_address = textField(asset, "browser_download_url"),
      ._size = ((size != asset.end()) && size->is_number_unsigned()) ? size->get<std::uint64_t>() : 0,
   };
}
}  // namespace

std::expected<BuildRelease, std::string> findLatestRelease(std::stop_token stop_token)
{
   const auto release = downloadJson(release_address, stop_token);
   if (!release.has_value())
   {
      return std::unexpected(release.error());
   }

   const auto* assets = arrayField(*release, "assets");
   if (assets == nullptr)
   {
      return std::unexpected("the release lists no files");
   }

   for (const auto& asset : *assets)
   {
      if (asset.is_object() && (textField(asset, "name") == package_file_name))
      {
         return readPackage(asset);
      }
   }

   return std::unexpected(
      std::format("the latest release has no {} yet; try again once the windows build has passed", package_file_name)
   );
}

std::string formatBuildTime(const std::string& iso_time)
{
   if (iso_time.size() < (time_offset + hours_and_minutes_length))
   {
      return iso_time;
   }

   // the server reports every time in utc
   return std::format("{} {} UTC", iso_time.substr(0, date_length), iso_time.substr(time_offset, hours_and_minutes_length));
}
