#pragma once

#include <SFML/System/Time.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

/// \brief which frame of an animation is shown, advanced with the engine's timing rules
///
/// the frame durations are passed in on every call because they are edited while the
/// animation plays; a frame index beyond a shortened animation is pulled back to its last frame
class AnimationPlayback
{
public:
   /// \brief resumes playback; an animation that ran to its end starts over
   void play();

   void pause();

   /// \brief pauses and shows the first frame
   void stop();

   /// \brief pauses and shows the frame before the current one
   void showPreviousFrame();

   /// \brief pauses and shows the frame after the current one
   void showNextFrame(std::size_t frame_count);

   /// \brief moves time forward by one display frame
   /// \param elapsed time since the previous call
   /// \param frame_durations_ms the animation's frame durations
   /// \param looped true to start over after the last frame, false to stop there
   void advance(const sf::Time& elapsed, const std::vector<int32_t>& frame_durations_ms, bool looped);

   [[nodiscard]] std::size_t currentFrame() const;
   [[nodiscard]] bool isPlaying() const;

private:
   std::size_t _current_frame = 0;
   sf::Time _time_in_frame;  //!< time spent on the current frame
   bool _playing = true;
   bool _finished = false;  //!< ran past the last frame without looping
};
