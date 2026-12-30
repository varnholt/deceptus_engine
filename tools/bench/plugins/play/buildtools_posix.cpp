#include "buildtools.h"

std::vector<MissingBuildTool>
findMissingBuildTools(Platform /*platform*/, ToolPurpose /*purpose*/, const std::filesystem::path& /*repository_directory*/)
{
   return {};
}

std::filesystem::path findBuildTool(std::string_view name, const std::filesystem::path& /*repository_directory*/)
{
   return std::filesystem::path{name};
}

std::map<std::string, std::string> buildToolsEnvironment(const std::filesystem::path& /*repository_directory*/)
{
   return {};
}

std::filesystem::path findCmake()
{
   return "cmake";
}
