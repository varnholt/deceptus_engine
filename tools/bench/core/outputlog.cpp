#include "outputlog.h"

#include <string>
#include <utility>

namespace
{
// a long session logs a lot; the oldest lines go once the log holds this many
constexpr auto maximum_line_count = 20000u;

constexpr auto heading_marker = "> ";
}  // namespace

void OutputLog::beginSection(std::string_view heading)
{
   clear();
   add(std::string{heading_marker} + std::string{heading});
}

void OutputLog::add(std::string_view raw_line)
{
   append(parseLogLine(raw_line));
}

void OutputLog::add(std::string_view text, LogLine::Level level)
{
   append({std::string{text}, level});
}

void OutputLog::append(LogLine line)
{
   _lines.push_back(std::move(line));
   countLine(_lines.back(), true);

   while (_lines.size() > maximum_line_count)
   {
      countLine(_lines.front(), false);
      _lines.pop_front();
   }
}

void OutputLog::requestAttention()
{
   _is_attention_requested = true;
}

void OutputLog::clear()
{
   _lines.clear();
   _error_count = 0;
   _warning_count = 0;
}

const std::deque<LogLine>& OutputLog::lines() const
{
   return _lines;
}

std::size_t OutputLog::errorCount() const
{
   return _error_count;
}

std::size_t OutputLog::warningCount() const
{
   return _warning_count;
}

bool OutputLog::takeAttentionRequest()
{
   const auto is_requested = _is_attention_requested;
   _is_attention_requested = false;
   return is_requested;
}

void OutputLog::countLine(const LogLine& line, bool is_added)
{
   auto* const count = (line._level == LogLine::Level::Error)     ? &_error_count
                       : (line._level == LogLine::Level::Warning) ? &_warning_count
                                                                  : nullptr;
   if (count == nullptr)
   {
      return;
   }

   if (is_added)
   {
      (*count)++;
   }
   else
   {
      (*count)--;
   }
}
