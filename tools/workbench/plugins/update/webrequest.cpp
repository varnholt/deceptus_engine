#include "webrequest.h"

#include <format>
#include <fstream>
#include <span>
#include <vector>

#ifdef _WIN32
#include <windows.h>

#include <winhttp.h>

#include <memory>
#endif

namespace
{
/// \brief takes one received chunk; returns false to end the transfer
using ChunkReceiver = std::function<bool(std::span<const char> chunk)>;

#ifdef _WIN32
constexpr auto user_agent = L"workbench";
constexpr auto json_accept_header = L"Accept: application/json";
constexpr DWORD http_status_ok = 200;

// the artifact is large; bigger chunks mean fewer calls without holding much memory
constexpr auto read_chunk_size = 64 * 1024;

// an error answer is a short json object; anything longer is not worth showing
constexpr auto maximum_error_answer_size = 4096u;

using InternetHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;

InternetHandle wrapHandle(HINTERNET handle)
{
   return {handle, &WinHttpCloseHandle};
}

/// \brief a request whose response headers have arrived; members close in reverse order, the request first
struct OpenRequest
{
   InternetHandle _session;
   InternetHandle _connection;
   InternetHandle _request;
};

std::wstring toWide(const std::string& text)
{
   if (text.empty())
   {
      return {};
   }

   const auto wide_length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
   std::wstring wide(static_cast<std::size_t>(wide_length), L'\0');
   MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), wide_length);
   return wide;
}

/// \brief winhttp's own text for its error codes, such as "The server name or address could not be resolved"
std::string describeWinHttpError(std::string_view action, DWORD error_code)
{
   wchar_t* message_buffer = nullptr;
   const auto message_length = FormatMessageW(
      FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_HMODULE | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
      GetModuleHandleW(L"winhttp.dll"),
      error_code,
      0,
      reinterpret_cast<wchar_t*>(&message_buffer),
      0,
      nullptr
   );

   std::wstring message(message_buffer, message_length);
   LocalFree(message_buffer);
   while (!message.empty() && ((message.back() == L'\n') || (message.back() == L'\r') || (message.back() == L'.')))
   {
      message.pop_back();
   }

   const auto utf8_length = WideCharToMultiByte(CP_UTF8, 0, message.data(), static_cast<int>(message.size()), nullptr, 0, nullptr, nullptr);
   std::string utf8_message(static_cast<std::size_t>(utf8_length), '\0');
   WideCharToMultiByte(CP_UTF8, 0, message.data(), static_cast<int>(message.size()), utf8_message.data(), utf8_length, nullptr, nullptr);

   return utf8_message.empty() ? std::format("{} failed with error {}", action, error_code)
                               : std::format("{} failed: {} (error {})", action, utf8_message, error_code);
}

std::uint64_t contentLength(HINTERNET request)
{
   std::uint64_t length = 0;
   DWORD size = sizeof(length);
   const auto has_length = WinHttpQueryHeaders(
      request,
      WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER64,
      WINHTTP_HEADER_NAME_BY_INDEX,
      &length,
      &size,
      WINHTTP_NO_HEADER_INDEX
   );
   return (has_length != FALSE) ? length : 0;
}

/// \brief the reason a json error answer gives, such as appveyor's `{"message": "Artifacts download limit exceeded."}`
/// \return the message, empty when the answer carries none
std::string readServerMessage(HINTERNET request)
{
   std::string body(maximum_error_answer_size, '\0');
   std::size_t body_size = 0;
   DWORD bytes_read = 0;
   while ((body_size < body.size()) &&
          (WinHttpReadData(request, body.data() + body_size, static_cast<DWORD>(body.size() - body_size), &bytes_read) != FALSE) &&
          (bytes_read > 0))
   {
      body_size += bytes_read;
   }
   body.resize(body_size);

   const auto answer = nlohmann::json::parse(body, nullptr, false);
   const auto message = answer.is_object() ? answer.find("message") : answer.end();
   return ((message != answer.end()) && message->is_string()) ? message->get<std::string>() : std::string{};
}

/// \brief opens a get request to the address and waits for the response headers
std::expected<OpenRequest, std::string> openRequest(const std::string& address, const wchar_t* extra_header)
{
   const auto wide_address = toWide(address);

   URL_COMPONENTS components{};
   components.dwStructSize = sizeof(components);
   components.dwHostNameLength = static_cast<DWORD>(-1);
   components.dwUrlPathLength = static_cast<DWORD>(-1);
   components.dwExtraInfoLength = static_cast<DWORD>(-1);
   if (WinHttpCrackUrl(wide_address.c_str(), 0, 0, &components) == FALSE)
   {
      return std::unexpected(std::format("{} is not a valid address", address));
   }

   const std::wstring host_name(components.lpszHostName, components.dwHostNameLength);
   const auto path = std::wstring(components.lpszUrlPath, components.dwUrlPathLength) +
                     std::wstring(components.lpszExtraInfo, components.dwExtraInfoLength);

   auto session =
      wrapHandle(WinHttpOpen(user_agent, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
   if (session == nullptr)
   {
      return std::unexpected(describeWinHttpError("WinHttpOpen", GetLastError()));
   }

   auto connection = wrapHandle(WinHttpConnect(session.get(), host_name.c_str(), components.nPort, 0));
   if (connection == nullptr)
   {
      return std::unexpected(describeWinHttpError("WinHttpConnect", GetLastError()));
   }

   const DWORD request_flags = (components.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
   auto request = wrapHandle(
      WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, request_flags)
   );
   if (request == nullptr)
   {
      return std::unexpected(describeWinHttpError("WinHttpOpenRequest", GetLastError()));
   }

   if (extra_header != nullptr)
   {
      WinHttpAddRequestHeaders(request.get(), extra_header, static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD);
   }

   // redirects, such as the artifact download's hand-over to the storage server, are followed by winhttp
   if (WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) == FALSE)
   {
      return std::unexpected(describeWinHttpError(std::format("Requesting {}", address), GetLastError()));
   }

   if (WinHttpReceiveResponse(request.get(), nullptr) == FALSE)
   {
      return std::unexpected(describeWinHttpError(std::format("Reading the answer to {}", address), GetLastError()));
   }

   DWORD status_code = 0;
   DWORD status_code_size = sizeof(status_code);
   WinHttpQueryHeaders(
      request.get(),
      WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
      WINHTTP_HEADER_NAME_BY_INDEX,
      &status_code,
      &status_code_size,
      WINHTTP_NO_HEADER_INDEX
   );
   if (status_code != http_status_ok)
   {
      const auto server_message = readServerMessage(request.get());
      return std::unexpected(
         server_message.empty() ? std::format("{} answered with http status {}", address, status_code)
                                : std::format("{} answered with http status {}: {}", address, status_code, server_message)
      );
   }

   return OpenRequest{std::move(session), std::move(connection), std::move(request)};
}

std::expected<void, std::string> transfer(
   const std::string& address,
   const wchar_t* extra_header,
   const ChunkReceiver& receive,
   const TransferProgress& progress,
   std::stop_token stop_token
)
{
   const auto open_request = openRequest(address, extra_header);
   if (!open_request.has_value())
   {
      return std::unexpected(open_request.error());
   }

   auto* const request = open_request->_request.get();
   const auto total_bytes = contentLength(request);
   std::uint64_t received_bytes = 0;
   std::vector<char> chunk(read_chunk_size);

   while (true)
   {
      if (stop_token.stop_requested())
      {
         return std::unexpected("the transfer was cancelled");
      }

      DWORD bytes_read = 0;
      if (WinHttpReadData(request, chunk.data(), static_cast<DWORD>(chunk.size()), &bytes_read) == FALSE)
      {
         return std::unexpected(describeWinHttpError(std::format("Downloading {}", address), GetLastError()));
      }

      if (bytes_read == 0)
      {
         return {};
      }

      if (!receive({chunk.data(), bytes_read}))
      {
         return std::unexpected("the received data could not be stored");
      }

      received_bytes += bytes_read;
      if (progress)
      {
         progress(received_bytes, total_bytes);
      }
   }
}
#else
std::expected<void, std::string> transfer(
   const std::string& /*address*/,
   const wchar_t* /*extra_header*/,
   const ChunkReceiver& /*receive*/,
   const TransferProgress& /*progress*/,
   std::stop_token /*stop_token*/
)
{
   return std::unexpected("downloading is only supported on windows");
}

constexpr const wchar_t* json_accept_header = nullptr;
#endif
}  // namespace

std::expected<nlohmann::json, std::string> downloadJson(const std::string& address, std::stop_token stop_token)
{
   std::string text;
   const auto result = transfer(
      address,
      json_accept_header,
      [&text](std::span<const char> chunk)
      {
         text.append(chunk.begin(), chunk.end());
         return true;
      },
      {},
      stop_token
   );

   if (!result.has_value())
   {
      return std::unexpected(result.error());
   }

   auto document = nlohmann::json::parse(text, nullptr, false);
   if (document.is_discarded())
   {
      return std::unexpected(std::format("{} did not answer with json", address));
   }

   return document;
}

std::expected<void, std::string> downloadFile(
   const std::string& address,
   const std::filesystem::path& file_path,
   const TransferProgress& progress,
   std::stop_token stop_token
)
{
   std::ofstream file(file_path, std::ios::binary);
   if (!file)
   {
      return std::unexpected(std::format("{} could not be created", file_path.string()));
   }

   return transfer(
      address,
      nullptr,
      [&file](std::span<const char> chunk)
      {
         file.write(chunk.data(), static_cast<std::streamsize>(chunk.size()));
         return file.good();
      },
      progress,
      stop_token
   );
}
