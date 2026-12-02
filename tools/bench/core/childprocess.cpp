#include "childprocess.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <iterator>
#include <mutex>
#include <thread>
#include <utility>

#include "nativeprocess.h"

/// \brief the state the output reader shares with the page that started the program
///
/// the reader thread holds its own reference, so the state outlives a ChildProcess that is destroyed
/// while the program still runs; the thread then simply ends when the program does
struct ChildProcessState
{
   std::mutex _mutex;                        //!< guards _pending_lines and _ending
   std::vector<std::string> _pending_lines;  //!< lines read but not yet taken
   std::optional<ChildProcess::Ending> _ending;
   std::atomic<bool> _is_running{false};
   std::atomic<bool> _was_stopped{false};
   NativeProcessPointer _process;
};

struct ChildProcess::Implementation
{
   std::shared_ptr<ChildProcessState> _state;
};

namespace
{
constexpr auto read_chunk_size = 4096;

/// \brief splits text into complete lines, keeping an unfinished last line for the next chunk
void appendCompleteLines(std::string& unfinished_line, std::string_view chunk, std::vector<std::string>& lines)
{
   for (const auto character : chunk)
   {
      if (character == '\n')
      {
         // a program writing "\r\n" in text mode puts "\r\r\n" into the pipe
         while (!unfinished_line.empty() && (unfinished_line.back() == '\r'))
         {
            unfinished_line.pop_back();
         }
         lines.push_back(std::move(unfinished_line));
         unfinished_line.clear();
      }
      else
      {
         unfinished_line.push_back(character);
      }
   }
}

void handOver(ChildProcessState& state, std::vector<std::string>& lines)
{
   if (lines.empty())
   {
      return;
   }

   const std::scoped_lock lock(state._mutex);
   std::ranges::move(lines, std::back_inserter(state._pending_lines));
   lines.clear();
}

void readOutputUntilEnd(const std::shared_ptr<ChildProcessState>& state)
{
   std::string unfinished_line;
   std::vector<std::string> lines;
   std::array<char, read_chunk_size> chunk{};

   for (auto bytes_read = readNativeOutput(*state->_process, chunk); bytes_read > 0; bytes_read = readNativeOutput(*state->_process, chunk))
   {
      appendCompleteLines(unfinished_line, {chunk.data(), bytes_read}, lines);
      handOver(*state, lines);
   }

   if (!unfinished_line.empty())
   {
      lines.push_back(std::move(unfinished_line));
      handOver(*state, lines);
   }

   const auto exit = waitForNativeExit(*state->_process);
   const auto was_stopped = state->_was_stopped.load();
   {
      const std::scoped_lock lock(state->_mutex);
      state->_ending =
         ChildProcess::Ending{._exit_code = exit._exit_code, ._is_crash = !was_stopped && exit._is_crash, ._was_stopped = was_stopped};
   }

   state->_is_running = false;
}
}  // namespace

ChildProcess::ChildProcess() : _implementation(std::make_unique<Implementation>())
{
}

ChildProcess::~ChildProcess() = default;

std::expected<void, std::string> ChildProcess::start(const StartParameters& parameters)
{
   if (isRunning())
   {
      return std::unexpected("the program is still running");
   }

   auto process = startNativeProcess(parameters);
   if (!process.has_value())
   {
      return std::unexpected(process.error());
   }

   auto state = std::make_shared<ChildProcessState>();
   state->_process = std::move(*process);
   state->_is_running = true;
   _implementation->_state = state;

   // the thread keeps the state alive on its own, so it is never joined: it ends with the program
   std::thread(readOutputUntilEnd, std::move(state)).detach();
   return {};
}

void ChildProcess::stop()
{
   if (!isRunning())
   {
      return;
   }

   const auto& state = _implementation->_state;
   state->_was_stopped = true;
   terminateNativeProcess(*state->_process);
}

bool ChildProcess::isRunning() const
{
   return (_implementation->_state != nullptr) && _implementation->_state->_is_running;
}

std::optional<std::uint32_t> ChildProcess::processId() const
{
   if (!isRunning())
   {
      return std::nullopt;
   }

   return nativeProcessId(*_implementation->_state->_process);
}

std::vector<std::string> ChildProcess::takeOutputLines()
{
   if (_implementation->_state == nullptr)
   {
      return {};
   }

   const std::scoped_lock lock(_implementation->_state->_mutex);
   return std::exchange(_implementation->_state->_pending_lines, {});
}

std::optional<ChildProcess::Ending> ChildProcess::takeEnding()
{
   if (_implementation->_state == nullptr)
   {
      return std::nullopt;
   }

   const std::scoped_lock lock(_implementation->_state->_mutex);
   return std::exchange(_implementation->_state->_ending, std::nullopt);
}
