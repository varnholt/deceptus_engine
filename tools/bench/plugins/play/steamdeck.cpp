#include "steamdeck.h"

#include <cstdlib>
#include <filesystem>
#include <format>
#include <string_view>
#include <vector>

#include "runningexecutable.h"
#include "steamdeckscripts.h"

namespace
{
// the linux package .github/workflows/publish.yml puts on the latest release
constexpr auto package_address = "https://github.com/varnholt/deceptus_engine/releases/latest/download/deceptus-linux.zip";
constexpr auto game_name = "Deceptus";
constexpr auto install_directory = "Games/Deceptus";  // relative to the deck user's home

// ssh hands the password prompt to the program in SSH_ASKPASS, here the tool itself, which finds the
// password in a variable ssh's environment passes on; "force" asks it even without a terminal or display
constexpr auto askpass_program_variable = "SSH_ASKPASS";
constexpr auto askpass_require_variable = "SSH_ASKPASS_REQUIRE";
constexpr auto askpass_require_value = "force";
constexpr auto askpass_password_variable = "SSH_ASKPASS_PASSWORD";

// exit codes of steamdeckinstall.sh, and ssh's own when it cannot connect or log in
constexpr std::uint32_t exit_code_game_running = 3;
constexpr std::uint32_t exit_code_build_too_new = 4;
constexpr std::uint32_t exit_code_library_missing = 5;
constexpr std::uint32_t exit_code_ssh_failed = 255;

constexpr std::string_view base64_alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// \brief the text in base64, which survives every layer of quoting between this tool and the deck's shell
std::string encodeBase64(std::string_view text)
{
   std::string encoded;
   encoded.reserve(((text.size() + 2) / 3) * 4);

   for (std::size_t offset = 0; offset < text.size(); offset += 3)
   {
      const auto remaining = text.size() - offset;
      const auto first = static_cast<std::uint8_t>(text[offset]);
      const auto second = (remaining > 1) ? static_cast<std::uint8_t>(text[offset + 1]) : std::uint8_t{0};
      const auto third = (remaining > 2) ? static_cast<std::uint8_t>(text[offset + 2]) : std::uint8_t{0};
      const auto group = (static_cast<std::uint32_t>(first) << 16) | (static_cast<std::uint32_t>(second) << 8) | third;

      encoded += base64_alphabet[(group >> 18) & 0x3f];
      encoded += base64_alphabet[(group >> 12) & 0x3f];
      encoded += (remaining > 1) ? base64_alphabet[(group >> 6) & 0x3f] : '=';
      encoded += (remaining > 2) ? base64_alphabet[group & 0x3f] : '=';
   }

   return encoded;
}

/// \brief a shell expression that gives the text back on the deck
std::string decodedOnDeck(std::string_view text)
{
   return std::format("\"$(echo {} | base64 -d)\"", encodeBase64(text));
}
}  // namespace

PlatformCommand steamDeckInstallCommand(const SteamDeckLogin& login, bool is_running_game_closed)
{
   // the script and its settings go into one command line; the deck's login shell runs it with bash
   const auto remote_command = std::format(
      "PACKAGE_ADDRESS='{}' INSTALL_DIRECTORY='{}' GAME_NAME='{}' CLOSE_RUNNING_GAME={} SHORTCUT_PROGRAM={} bash -c {}",
      package_address,
      install_directory,
      game_name,
      is_running_game_closed ? 1 : 0,
      decodedOnDeck(steam_shortcut_program),
      decodedOnDeck(steam_deck_install_script)
   );

   std::vector<std::string> arguments{
      // a deck that is asleep or off the network fails fast instead of after the system's timeout
      "-o",
      "ConnectTimeout=15",
      // the first connection trusts the deck's key and remembers it; a changed key still stops ssh
      "-o",
      "StrictHostKeyChecking=accept-new",
   };

   PlatformCommand command;
   if (login._password.empty())
   {
      // with a key nothing may ask for a password, which no one could answer
      arguments.insert(arguments.end(), {"-o", "BatchMode=yes"});
   }
   else
   {
      arguments.insert(
         arguments.end(), {"-o", "PreferredAuthentications=keyboard-interactive,password", "-o", "NumberOfPasswordPrompts=1"}
      );
      command._start._additional_environment = {
         {askpass_program_variable, runningExecutable().string()},
         {askpass_require_variable, askpass_require_value},
         {askpass_password_variable, login._password},
      };
   }

   arguments.push_back(std::format("{}@{}", login._user, login._host));
   arguments.push_back(remote_command);

   command._start._executable = "ssh";
   command._start._arguments = std::move(arguments);
   // ssh needs no folder of its own, but the process is started in one
   command._start._working_directory = std::filesystem::current_path();
   return command;
}

std::optional<std::string> describeSteamDeckExitCode(std::uint32_t exit_code)
{
   switch (exit_code)
   {
      case exit_code_game_running:
         return "the game is running on the Deck; close it, or let the install close it";
      case exit_code_build_too_new:
         return "the latest build needs a newer system than the Deck has; the installed game stays";
      case exit_code_library_missing:
         return "the latest build misses a library on the Deck; the installed game stays";
      case exit_code_ssh_failed:
         return "ssh could not reach the Deck or log in; check its address, user and password, and that ssh is enabled on it";
      default:
         return std::nullopt;
   }
}

std::optional<std::string> requestedSshPassword()
{
   const auto* require = std::getenv(askpass_require_variable);
   const auto* password = std::getenv(askpass_password_variable);
   if ((require == nullptr) || (password == nullptr))
   {
      return std::nullopt;
   }

   return std::string{password};
}
