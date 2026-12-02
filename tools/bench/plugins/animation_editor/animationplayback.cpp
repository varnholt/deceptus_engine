#include "animationplayback.h"

#include <algorithm>

void AnimationPlayback::play()
{
   if (_finished)
   {
      stop();
   }

   _playing = true;
}

void AnimationPlayback::pause()
{
   _playing = false;
}

void AnimationPlayback::stop()
{
   _playing = false;
   _finished = false;
   _current_frame = 0;
   _time_in_frame = sf::Time::Zero;
}

void AnimationPlayback::showPreviousFrame()
{
   pause();
   _finished = false;
   _time_in_frame = sf::Time::Zero;

   if (_current_frame > 0)
   {
      _current_frame--;
   }
}

void AnimationPlayback::showNextFrame(std::size_t frame_count)
{
   pause();
   _finished = false;
   _time_in_frame = sf::Time::Zero;

   if (_current_frame + 1 < frame_count)
   {
      _current_frame++;
   }
}

void AnimationPlayback::advance(const sf::Time& elapsed, const std::vector<int32_t>& frame_durations_ms, bool looped)
{
   if (frame_durations_ms.empty())
   {
      _current_frame = 0;
      return;
   }

   _current_frame = std::min(_current_frame, frame_durations_ms.size() - 1);

   if (!_playing)
   {
      return;
   }

   // mirrors Animation::update: at most one frame per update, keeping the remainder
   const auto frame_time = sf::milliseconds(frame_durations_ms[_current_frame]);
   _time_in_frame += elapsed;

   if (_time_in_frame < frame_time)
   {
      return;
   }

   _time_in_frame = (frame_time > sf::Time::Zero) ? (_time_in_frame % frame_time) : _time_in_frame;

   if (_current_frame + 1 < frame_durations_ms.size())
   {
      _current_frame++;
   }
   else if (looped)
   {
      _current_frame = 0;
   }
   else
   {
      _playing = false;
      _finished = true;
   }
}

std::size_t AnimationPlayback::currentFrame() const
{
   return _current_frame;
}

bool AnimationPlayback::isPlaying() const
{
   return _playing;
}
