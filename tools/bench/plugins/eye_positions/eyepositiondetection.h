#pragma once

#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Rect.hpp>
#include <SFML/System/Vector2.hpp>

#include <expected>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// \brief where the player sprite data lives, all inside one sprites directory
struct SpriteDataPaths
{
   std::filesystem::path _texture;        //!< the player sprite sheet, player.png
   std::filesystem::path _animations;     //!< the cycle layout, animations.json
   std::filesystem::path _eye_positions;  //!< the file the head torch reads, eye_positions.json
};

/// \brief `sprites` in the game's data directory, see findDataDirectory()
[[nodiscard]] std::filesystem::path defaultSpritesDirectory();

[[nodiscard]] SpriteDataPaths spriteDataPaths(const std::filesystem::path& sprites_directory);

/// \brief one animation cycle as animations.json lays it out on the sprite sheet
struct AnimationCycle
{
   sf::Vector2i _frame_offset;
   sf::Vector2i _frame_size;
   int _sprite_count = 0;
   sf::Vector2f _origin;  //!< the point of the frame that sits on the player's position
};

using AnimationCycles = std::map<std::string, AnimationCycle>;

enum class FacingSide
{
   Left,
   Right,
};

/// \brief the direction a player cycle faces, read from its `_l` or `_r` suffix
[[nodiscard]] std::optional<FacingSide> facingSide(std::string_view cycle_name);

/// \brief a cycle the game builds by playing another cycle backwards under a new name
struct ReversedCycle
{
   std::string_view _name;
   std::string_view _source_name;
};

/// \brief the source of `cycle_name` if the game builds it by reversal
[[nodiscard]] std::optional<std::string_view> reversedCycleSource(std::string_view cycle_name);

/// \brief the frame rectangles of a cycle on the sprite sheet, in playback order
[[nodiscard]] std::vector<sf::IntRect> frameRects(const AnimationCycle& cycle);

/// \brief the eye position of every frame of a cycle, in frame local pixels
using CycleEyePositions = std::vector<sf::Vector2i>;
using EyePositionTable = std::map<std::string, CycleEyePositions>;

/// \brief everything a detection run found
struct EyeDetectionResult
{
   EyePositionTable _positions;                                //!< what eye_positions.json holds
   std::map<std::string, std::vector<bool>> _detected_frames;  //!< per frame: found on the sheet, or interpolated
   std::vector<std::string> _undetected_cycles;                //!< player cycles without an eye in any frame
};

/// \brief finds the player's eye in every frame of every player cycle
///
/// frames without a detectable eye (blinks, turned heads) are interpolated from their neighbours.
/// cycles the game builds by reversal get the reversed positions of their source cycle.
[[nodiscard]] EyeDetectionResult detectEyePositions(const sf::Image& sprite_sheet, const AnimationCycles& cycles);

[[nodiscard]] std::expected<AnimationCycles, std::string> readAnimationCycles(const std::filesystem::path& path);
[[nodiscard]] std::expected<EyePositionTable, std::string> readEyePositions(const std::filesystem::path& path);

/// \brief eye_positions.json as the engine reads it: three space indent, one line per array, crlf
[[nodiscard]] std::string formatEyePositions(const EyePositionTable& positions);

/// \return false when the file could not be written
[[nodiscard]] bool writeEyePositions(const std::filesystem::path& path, const EyePositionTable& positions);
