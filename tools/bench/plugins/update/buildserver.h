#pragma once

#include <cstdint>
#include <expected>
#include <stop_token>
#include <string>

/// \brief a finished build of the main branch on the build server (appveyor)
struct BuildRelease
{
   std::string _version;         //!< e.g. "1.0.3832"
   std::string _finished_time;   //!< iso 8601 in utc, as the server reports it
   std::string _commit_message;  //!< the first line of the commit message
   std::string _job_id;          //!< the build job that holds the artifacts
};

/// \brief the zip the build packs the game into
struct BuildArtifact
{
   std::string _file_name;
   std::uint64_t _size = 0;  //!< in bytes
};

/// \brief the newest build of the main branch that succeeded
///
/// the newest build is often still queued or was cancelled by a later push, and builds of pull
/// requests into the main branch are listed under it as well; neither is a release, so the
/// history is searched for the newest successful build of a pushed commit
[[nodiscard]] std::expected<BuildRelease, std::string> findLatestRelease(std::stop_token stop_token);

/// \brief the zip among the job's artifacts
[[nodiscard]] std::expected<BuildArtifact, std::string> findZipArtifact(const std::string& job_id, std::stop_token stop_token);

/// \brief where an artifact of a job is downloaded from
[[nodiscard]] std::string artifactAddress(const std::string& job_id, const std::string& file_name);

/// \brief "2026-12-01T03:23:22.38+00:00" as "2026-12-01 03:23 UTC"
[[nodiscard]] std::string formatBuildTime(const std::string& iso_time);
