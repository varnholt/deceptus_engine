#pragma once

#include "json/json.hpp"

#include <array>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

/// \brief one animation of an animation file, as the engine's AnimationSettings reads it
///
/// the frames are laid out side by side in the texture: frame n starts at
/// `frame_offset + (n * frame_size.x, 0)`, and there are as many frames as frame durations
struct AnimationDefinition
{
   std::string _name;
   std::array<int32_t, 2> _frame_size{};
   std::array<int32_t, 2> _frame_offset{};
   std::array<float, 2> _origin{};
   std::vector<int32_t> _frame_durations_ms;
   std::string _texture_path;  //!< relative to the game directory, e.g. data/sprites/player.png
   nlohmann::json _source;     //!< the entry as read; keeps fields the engine ignores and the spelling of unchanged values
};

/// \brief an animation json file such as data/sprites/animations.json, in file order
struct AnimationFile
{
   std::filesystem::path _path;
   std::vector<AnimationDefinition> _animations;
};

/// \brief reads an animation file
/// \return the file, or a message saying why it could not be read
[[nodiscard]] std::expected<AnimationFile, std::string> readAnimationFile(const std::filesystem::path& path);

/// \brief the json text written for an animation file
///
/// animations keep their order, fields the engine does not read (such as `sprite_count`) are kept,
/// and values that were not edited keep their original spelling, so a save only shows real edits
/// in a diff. `sprite_count` follows the number of frames when that changed.
[[nodiscard]] std::string serializeAnimationFile(const AnimationFile& animation_file);

/// \brief writes an animation file to its path
/// \return nothing on success, otherwise why it could not be written
[[nodiscard]] std::expected<void, std::string> writeAnimationFile(const AnimationFile& animation_file);

/// \brief every json file below the data directory that holds animation definitions, sorted
[[nodiscard]] std::vector<std::filesystem::path> findAnimationFiles(const std::filesystem::path& data_directory);
