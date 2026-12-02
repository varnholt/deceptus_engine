#include "backgroundtask.h"

#include <iostream>

namespace
{
constexpr auto step_line_indent = "  ";
}

bool ProgressReport::isStopRequested() const
{
   return stopToken().stop_requested();
}

void ConsoleProgressReport::addLine(std::string text, LogLine::Level level)
{
   auto& stream = (level == LogLine::Level::Information) ? std::cout : std::cerr;
   stream << (_has_step ? step_line_indent : "") << text << std::endl;
}

void ConsoleProgressReport::beginStep(std::string step)
{
   _has_step = true;
   std::cout << step << "..." << std::endl;
}

void ConsoleProgressReport::setFraction(float /*fraction*/)
{
   // a console shows the lines; a fraction would only scroll them away
}

std::stop_token ConsoleProgressReport::stopToken() const
{
   return {};
}

void TaskChannel::addLine(std::string text, LogLine::Level level)
{
   const std::scoped_lock lock(_mutex);
   _pending_lines.push_back({std::move(text), level});
}

void TaskChannel::beginStep(std::string step)
{
   const std::scoped_lock lock(_mutex);
   _progress = {std::move(step), 0.0f};
}

void TaskChannel::setFraction(float fraction)
{
   const std::scoped_lock lock(_mutex);
   _progress._fraction = fraction;
}

std::stop_token TaskChannel::stopToken() const
{
   return _stop_token;
}

void TaskChannel::prepareRun()
{
   {
      const std::scoped_lock lock(_mutex);
      _progress = {};
   }
   _is_running = true;
}

void TaskChannel::run(std::stop_token stop_token, const std::function<void()>& work)
{
   _stop_token = std::move(stop_token);
   work();
   _is_running = false;
}

bool TaskChannel::isRunning() const
{
   return _is_running;
}

TaskProgress TaskChannel::progress() const
{
   const std::scoped_lock lock(_mutex);
   return _progress;
}

std::vector<LogLine> TaskChannel::takeLines()
{
   const std::scoped_lock lock(_mutex);
   return std::exchange(_pending_lines, {});
}
