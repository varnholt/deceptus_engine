#include "buildserver.h"

#include <format>

#include "json/json.hpp"

#include "webrequest.h"

namespace
{
constexpr auto api_address = "https://ci.appveyor.com/api";
constexpr auto project_path = "projects/varnholt/deceptus-engine";
constexpr auto release_branch = "master";

// cancelled and pull request builds pile up between two pushes; this reaches back far enough to
// find the last successful pushed build after a busy day
constexpr auto history_build_count = 100;

constexpr auto successful_status = "success";
constexpr auto zip_extension = ".zip";

// "2026-12-01T03:23:22.38+00:00": the date, then hours and minutes after the 't'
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

std::string firstLine(const std::string& text)
{
   return text.substr(0, text.find('\n'));
}

/// \brief builds of a pull request carry its number, builds of a pushed commit carry none
bool isPushedBuild(const nlohmann::json& build)
{
   const auto pull_request = build.find("pullRequestId");
   return (pull_request == build.end()) || pull_request->is_null() ||
          (pull_request->is_string() && pull_request->get<std::string>().empty());
}

std::string findNewestSuccessfulVersion(const nlohmann::json& history)
{
   const auto* builds = arrayField(history, "builds");
   if (builds == nullptr)
   {
      return {};
   }

   // the history lists the newest build first
   for (const auto& build : *builds)
   {
      if (build.is_object() && (textField(build, "status") == successful_status) && isPushedBuild(build))
      {
         return textField(build, "version");
      }
   }

   return {};
}

std::expected<BuildRelease, std::string> readRelease(const nlohmann::json& answer)
{
   const auto build = answer.find("build");
   if ((build == answer.end()) || !build->is_object())
   {
      return std::unexpected("the build server sent no build details");
   }

   const auto* jobs = arrayField(*build, "jobs");
   if ((jobs == nullptr) || jobs->empty() || !jobs->front().is_object())
   {
      return std::unexpected("the build has no job");
   }

   return BuildRelease{
      ._version = textField(*build, "version"),
      ._finished_time = textField(*build, "finished"),
      ._commit_message = firstLine(textField(*build, "message")),
      ._job_id = textField(jobs->front(), "jobId"),
   };
}
}  // namespace

std::expected<BuildRelease, std::string> findLatestRelease(std::stop_token stop_token)
{
   const auto history = downloadJson(
      std::format("{}/{}/history?recordsNumber={}&branch={}", api_address, project_path, history_build_count, release_branch), stop_token
   );
   if (!history.has_value())
   {
      return std::unexpected(history.error());
   }

   const auto version = findNewestSuccessfulVersion(*history);
   if (version.empty())
   {
      return std::unexpected(
         std::format("none of the last {} builds of {} succeeded; try again once a build has passed", history_build_count, release_branch)
      );
   }

   const auto build = downloadJson(std::format("{}/{}/build/{}", api_address, project_path, version), stop_token);
   if (!build.has_value())
   {
      return std::unexpected(build.error());
   }

   return readRelease(*build);
}

std::expected<BuildArtifact, std::string> findZipArtifact(const std::string& job_id, std::stop_token stop_token)
{
   const auto artifacts = downloadJson(std::format("{}/buildjobs/{}/artifacts", api_address, job_id), stop_token);
   if (!artifacts.has_value())
   {
      return std::unexpected(artifacts.error());
   }

   if (!artifacts->is_array())
   {
      return std::unexpected("the build server sent no artifact list");
   }

   for (const auto& artifact : *artifacts)
   {
      const auto file_name = artifact.is_object() ? textField(artifact, "fileName") : std::string{};
      if (file_name.ends_with(zip_extension))
      {
         const auto size = artifact.find("size");
         return BuildArtifact{
            ._file_name = file_name,
            ._size = ((size != artifact.end()) && size->is_number_unsigned()) ? size->get<std::uint64_t>() : 0,
         };
      }
   }

   return std::unexpected(std::format("build job {} has no zip artifact", job_id));
}

std::string artifactAddress(const std::string& job_id, const std::string& file_name)
{
   return std::format("{}/buildjobs/{}/artifacts/{}", api_address, job_id, file_name);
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
