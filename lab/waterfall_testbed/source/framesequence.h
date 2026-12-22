#pragma once

#include "roomscene.h"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

/// \brief what to write when frames are rendered to files instead of a window
struct FrameSequenceSettings
{
   std::vector<std::filesystem::path> _shader_paths;  //!< drawn side by side in this order
   std::string _waterfall_id;                         //!< empty for the level's first waterfall
   sf::Vector2u _area_size{120, 168};                 //!< part of the level around the waterfall, in level pixels
   uint32_t _zoom = 4;                                //!< image pixels per level pixel
   uint32_t _frame_count = 1;
   float _frames_per_second = 60.0f;
   float _start_time_s = 5.0f;
   bool _top_animation_shown = true;  //!< draw the tiles the level lays over the top of each waterfall
   std::filesystem::path _output_directory;
};

/// \brief renders the waterfall with each shader and writes one png per frame, without opening a window
/// \return a message when a shader does not compile or an image cannot be written
[[nodiscard]] std::expected<void, std::string> writeFrameSequence(const RoomScene& scene, const FrameSequenceSettings& settings);
