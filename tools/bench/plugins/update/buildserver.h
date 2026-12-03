#pragma once

#include <cstdint>
#include <expected>
#include <stop_token>
#include <string>

/// \brief the newest build of the main branch, as the release tagged `latest` on github holds it
struct BuildRelease
{
   std::string _description;       //!< the file's label, e.g. "Windows, build 812, da7e198d, 2026-12-03 05:38 UTC"
   std::string _published_time;    //!< iso 8601 in utc, as the server reports it
   std::string _file_name;         //!< the zip the build packs the game into
   std::string _download_address;  //!< where the zip is downloaded from
   std::uint64_t _size = 0;        //!< in bytes
};

/// \brief the windows build on the release that every push to the main branch updates
///
/// each platform's ci replaces its own file on that release once a push has built, and labels it
/// with the build number, commit and time, so the label says which build gets installed
[[nodiscard]] std::expected<BuildRelease, std::string> findLatestRelease(std::stop_token stop_token);

/// \brief "2026-12-01T03:23:22Z" as "2026-12-01 03:23 UTC"
[[nodiscard]] std::string formatBuildTime(const std::string& iso_time);
