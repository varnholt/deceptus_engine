#pragma once

#include <cstddef>
#include <deque>
#include <string_view>

#include "logline.h"

/// \brief the output every page writes to: builds, the running game, deploys, updates and recordings
///
/// the workbench shows it in one panel at the bottom of the window, so what a task writes can be
/// followed from any page. a task starts a section with a heading line and then adds its lines
class OutputLog
{
public:
   /// \brief starts a task's output: the lines of the previous task are dropped and the heading comes first
   void beginSection(std::string_view heading);

   /// \brief adds one raw output line; its level comes from the engine's log marker or a compiler diagnostic
   void add(std::string_view raw_line);

   /// \brief adds a line whose level its writer already knows
   void add(std::string_view text, LogLine::Level level);

   /// \brief asks the panel to open, e.g. because a task failed
   void requestAttention();

   void clear();

   [[nodiscard]] const std::deque<LogLine>& lines() const;
   [[nodiscard]] std::size_t errorCount() const;
   [[nodiscard]] std::size_t warningCount() const;

   /// \return whether attention was requested since the last call
   [[nodiscard]] bool takeAttentionRequest();

private:
   void append(LogLine line);
   void countLine(const LogLine& line, bool is_added);

   std::deque<LogLine> _lines;
   std::size_t _error_count = 0;
   std::size_t _warning_count = 0;
   bool _is_attention_requested = false;
};
