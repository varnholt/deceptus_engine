#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <stop_token>
#include <string>

#include "json/json.hpp"

/// \brief bytes received so far and the size the server announced, zero when it announced none
using TransferProgress = std::function<void(std::uint64_t received_bytes, std::uint64_t total_bytes)>;

/// \brief fetches a json document over https
///
/// requests go through the windows http stack (winhttp), which brings the system's certificate
/// store and proxy settings and needs no library of its own. only windows has it, so the update page
/// is built only there.
/// \return the parsed document, otherwise why it could not be fetched or parsed;
///         a stop request ends the transfer early and returns an error
[[nodiscard]] std::expected<nlohmann::json, std::string> downloadJson(const std::string& address, std::stop_token stop_token);

/// \brief fetches a file over https and writes it to disk, reporting progress per chunk
/// \return nothing on success, otherwise why the download failed; a partly written file is left behind
[[nodiscard]] std::expected<void, std::string> downloadFile(
   const std::string& address,
   const std::filesystem::path& file_path,
   const TransferProgress& progress,
   std::stop_token stop_token
);
