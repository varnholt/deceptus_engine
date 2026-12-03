#include "playsettings.h"

#include <fstream>

#include "json/json.hpp"

#include "settingsdirectory.h"

namespace
{
constexpr auto repository_directory_key = "repository_directory";
constexpr auto emulator_executable_key = "emulator_executable";
constexpr auto deploy_directory_key = "deploy_directory";
constexpr auto tiled_executable_key = "tiled_executable";
constexpr auto steam_deck_host_key = "steam_deck_host";
constexpr auto steam_deck_user_key = "steam_deck_user";
constexpr auto steam_deck_password_key = "steam_deck_password";
constexpr auto json_indentation = 3;

std::filesystem::path settingsFilePath()
{
   return settingsDirectory() / "play.json";
}

std::filesystem::path readPath(const nlohmann::json& settings, const char* key)
{
   const auto value = settings.find(key);
   if ((value == settings.end()) || !value->is_string())
   {
      return {};
   }

   return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(value->get_ref<const std::string&>().c_str())));
}

std::string readText(const nlohmann::json& settings, const char* key, const std::string& fallback)
{
   const auto value = settings.find(key);
   return ((value != settings.end()) && value->is_string()) ? value->get<std::string>() : fallback;
}

std::string writePath(const std::filesystem::path& path)
{
   const auto utf8 = path.u8string();
   return {utf8.begin(), utf8.end()};
}
}  // namespace

PlaySettings loadPlaySettings()
{
   std::ifstream file(settingsFilePath());
   const auto settings = nlohmann::json::parse(file, nullptr, false);
   if (!settings.is_object())
   {
      return {};
   }

   const PlaySettings defaults;
   return {
      ._repository_directory = readPath(settings, repository_directory_key),
      ._emulator_executable = readPath(settings, emulator_executable_key),
      ._deploy_directory = readPath(settings, deploy_directory_key),
      ._tiled_executable = readPath(settings, tiled_executable_key),
      ._steam_deck_host = readText(settings, steam_deck_host_key, defaults._steam_deck_host),
      ._steam_deck_user = readText(settings, steam_deck_user_key, defaults._steam_deck_user),
      ._steam_deck_password = readText(settings, steam_deck_password_key, defaults._steam_deck_password),
   };
}

void savePlaySettings(const PlaySettings& settings)
{
   const auto path = settingsFilePath();

   std::error_code ignored_error;
   std::filesystem::create_directories(path.parent_path(), ignored_error);

   const nlohmann::json stored{
      {repository_directory_key, writePath(settings._repository_directory)},
      {emulator_executable_key, writePath(settings._emulator_executable)},
      {deploy_directory_key, writePath(settings._deploy_directory)},
      {tiled_executable_key, writePath(settings._tiled_executable)},
      {steam_deck_host_key, settings._steam_deck_host},
      {steam_deck_user_key, settings._steam_deck_user},
      {steam_deck_password_key, settings._steam_deck_password},
   };

   std::ofstream file(path, std::ios::trunc);
   file << stored.dump(json_indentation);
}
