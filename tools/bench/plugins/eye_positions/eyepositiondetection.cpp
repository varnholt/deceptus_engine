#include "eyepositiondetection.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <ranges>
#include <sstream>

#include "directorysearch.h"
#include "json/json.hpp"

namespace
{
constexpr std::string_view player_cycle_prefix = "player_";

// the sheet was authored in blocks whose palettes drifted, so the eye reads (51, 20, 35) in the
// oldest rows, (51, 23, 37) in the sword rows and (54, 23, 50) in the double jump sword row; the
// tolerance covers all of them
const sf::Color eye_color{0x33, 0x14, 0x23};
constexpr auto eye_color_tolerance = 22;

const std::array skin_colors{sf::Color{219, 150, 107}, sf::Color{200, 140, 107}, sf::Color{190, 107, 69}, sf::Color{171, 104, 74}};
constexpr auto skin_color_tolerance = 12;

// the other eye sits this many pixels to the side
constexpr auto eye_spacing_min = 2;
constexpr auto eye_spacing_max = 3;
constexpr auto eye_partner_max_row_distance = 1;

constexpr std::uint8_t opaque_alpha = 255;

// the player animation builds these by reversing another cycle and renaming it, so they are not in
// animations.json
constexpr std::array reversed_cycles{
   ReversedCycle{"player_bend_up_l", "player_bend_down_l"},
   ReversedCycle{"player_bend_up_r", "player_bend_down_r"},
   ReversedCycle{"player_bend_up_sword_l", "player_bend_down_sword_l"},
   ReversedCycle{"player_bend_up_sword_r", "player_bend_down_sword_r"},
   ReversedCycle{"player_dash_stop_l", "player_dash_init_l"},
   ReversedCycle{"player_dash_stop_r", "player_dash_init_r"},
};

bool isNear(const sf::Color& color, const sf::Color& reference, int tolerance)
{
   return (std::abs(color.r - reference.r) <= tolerance) && (std::abs(color.g - reference.g) <= tolerance) &&
          (std::abs(color.b - reference.b) <= tolerance);
}

bool isSkin(const sf::Color& color)
{
   return (color.a == opaque_alpha) &&
          std::ranges::any_of(skin_colors, [&color](const auto& skin_color) { return isNear(color, skin_color, skin_color_tolerance); });
}

std::uint32_t rgbKey(const sf::Color& color)
{
   return (static_cast<std::uint32_t>(color.r) << 16) | (static_cast<std::uint32_t>(color.g) << 8) | color.b;
}

/// \brief reads one frame of the sprite sheet in frame local coordinates
class FrameReader
{
public:
   FrameReader(const sf::Image& sprite_sheet, const sf::IntRect& frame_rect) : _sprite_sheet(sprite_sheet), _frame_rect(frame_rect)
   {
   }

   [[nodiscard]] sf::Color pixel(int local_x, int local_y) const
   {
      const auto sheet_x = _frame_rect.position.x + local_x;
      const auto sheet_y = _frame_rect.position.y + local_y;
      const auto sheet_size = sf::Vector2i(_sprite_sheet.getSize());

      // a frame reaching past the sheet reads as empty there
      if ((sheet_x < 0) || (sheet_y < 0) || (sheet_x >= sheet_size.x) || (sheet_y >= sheet_size.y))
      {
         return sf::Color::Transparent;
      }

      return _sprite_sheet.getPixel({static_cast<unsigned int>(sheet_x), static_cast<unsigned int>(sheet_y)});
   }

   [[nodiscard]] sf::Vector2i size() const
   {
      return _frame_rect.size;
   }

private:
   const sf::Image& _sprite_sheet;
   sf::IntRect _frame_rect;
};

bool touchesSkin(const FrameReader& frame, int local_x, int local_y)
{
   for (const auto delta_x : {-1, 1})
   {
      const auto neighbour_x = local_x + delta_x;
      if ((neighbour_x < 0) || (neighbour_x >= frame.size().x))
      {
         continue;
      }

      if (isSkin(frame.pixel(neighbour_x, local_y)) || isSkin(frame.pixel(neighbour_x, local_y + 1)))
      {
         return true;
      }
   }

   return false;
}

/// \brief dark pixels two pixels tall next to skin, grouped by their exact colour
std::map<std::uint32_t, std::vector<sf::Vector2i>> findEyeCandidates(const FrameReader& frame)
{
   std::map<std::uint32_t, std::vector<sf::Vector2i>> candidates_by_color;

   for (auto local_y = 0; local_y < frame.size().y - 1; local_y++)
   {
      for (auto local_x = 0; local_x < frame.size().x; local_x++)
      {
         const auto color = frame.pixel(local_x, local_y);
         if ((color.a != opaque_alpha) || !isNear(color, eye_color, eye_color_tolerance))
         {
            continue;
         }

         if (frame.pixel(local_x, local_y + 1) != color)
         {
            continue;
         }

         if (!touchesSkin(frame, local_x, local_y))
         {
            continue;
         }

         candidates_by_color[rgbKey(color)].push_back({local_x, local_y});
      }
   }

   return candidates_by_color;
}

bool hasPartner(const sf::Vector2i& candidate, const std::vector<sf::Vector2i>& same_colored_candidates)
{
   return std::ranges::any_of(
      same_colored_candidates,
      [&candidate](const auto& other)
      {
         const auto distance_x = std::abs(other.x - candidate.x);
         return (distance_x >= eye_spacing_min) && (distance_x <= eye_spacing_max) &&
                (std::abs(other.y - candidate.y) <= eye_partner_max_row_distance);
      }
   );
}

std::optional<sf::Vector2i> findEye(const FrameReader& frame, FacingSide side)
{
   // only a candidate with a partner beside it is an eye; every other dark two pixel run next to
   // skin is a nostril, a strand of hair or a fold in the collar
   std::vector<sf::Vector2i> paired;
   for (const auto& candidates : findEyeCandidates(frame) | std::views::values)
   {
      std::ranges::copy_if(
         candidates, std::back_inserter(paired), [&candidates](const auto& candidate) { return hasPartner(candidate, candidates); }
      );
   }

   if (paired.empty())
   {
      return std::nullopt;
   }

   // the eye nearer the facing side of the top row is the one the head torch is placed from
   const auto top_row_y = std::ranges::min(paired, {}, &sf::Vector2i::y).y;
   auto top_row = paired | std::views::filter([top_row_y](const auto& candidate) { return candidate.y == top_row_y; });

   return (side == FacingSide::Left) ? std::ranges::min(top_row, {}, &sf::Vector2i::x) : std::ranges::max(top_row, {}, &sf::Vector2i::x);
}

int roundHalfToEven(double value)
{
   // the python tool rounded with round(), which rounds halves to even; the default floating
   // point rounding mode does the same, and the data has to come out identical
   return static_cast<int>(std::nearbyint(value));
}

sf::Vector2i interpolate(const sf::Vector2i& previous_position, const sf::Vector2i& next_position, double blend)
{
   return {
      roundHalfToEven(previous_position.x + blend * (next_position.x - previous_position.x)),
      roundHalfToEven(previous_position.y + blend * (next_position.y - previous_position.y)),
   };
}

/// \brief fills frames without a detected eye from the nearest detected frames around them
/// \return nothing when no frame of the cycle has a detected eye
std::optional<CycleEyePositions> fillGaps(const std::vector<std::optional<sf::Vector2i>>& detected)
{
   std::vector<int> known_indices;
   for (auto frame_index = 0; frame_index < static_cast<int>(detected.size()); frame_index++)
   {
      if (detected[frame_index].has_value())
      {
         known_indices.push_back(frame_index);
      }
   }

   if (known_indices.empty())
   {
      return std::nullopt;
   }

   CycleEyePositions filled;
   for (auto frame_index = 0; frame_index < static_cast<int>(detected.size()); frame_index++)
   {
      if (detected[frame_index].has_value())
      {
         filled.push_back(*detected[frame_index]);
         continue;
      }

      const auto next_known = std::ranges::upper_bound(known_indices, frame_index);
      if (next_known == known_indices.begin())
      {
         filled.push_back(*detected[*next_known]);
         continue;
      }

      const auto previous_index = *std::prev(next_known);
      if (next_known == known_indices.end())
      {
         filled.push_back(*detected[previous_index]);
         continue;
      }

      const auto next_index = *next_known;
      const auto blend = static_cast<double>(frame_index - previous_index) / static_cast<double>(next_index - previous_index);
      filled.push_back(interpolate(*detected[previous_index], *detected[next_index], blend));
   }

   return filled;
}

sf::Vector2i readIntPair(const nlohmann::json& pair)
{
   return {pair.at(0).get<int>(), pair.at(1).get<int>()};
}

sf::Vector2f readFloatPair(const nlohmann::json& pair)
{
   return {pair.at(0).get<float>(), pair.at(1).get<float>()};
}

std::expected<nlohmann::json, std::string> readJson(const std::filesystem::path& path)
{
   std::ifstream file(path);
   if (!file)
   {
      return std::unexpected("unable to read " + path.string());
   }

   try
   {
      return nlohmann::json::parse(file);
   }
   catch (const nlohmann::json::exception& error)
   {
      return std::unexpected(path.string() + ": " + error.what());
   }
}

std::string formatIntArray(const CycleEyePositions& positions, int sf::Vector2i::*coordinate)
{
   std::ostringstream text;
   text << "[";
   for (auto position_index = 0u; position_index < positions.size(); position_index++)
   {
      text << ((position_index == 0) ? "" : ", ") << positions[position_index].*coordinate;
   }
   text << "]";
   return text.str();
}
}  // namespace

SpriteDataPaths spriteDataPaths(const std::filesystem::path& sprites_directory)
{
   return {sprites_directory / "player.png", sprites_directory / "animations.json", sprites_directory / "eye_positions.json"};
}

std::optional<FacingSide> facingSide(std::string_view cycle_name)
{
   if (cycle_name.ends_with("_l"))
   {
      return FacingSide::Left;
   }

   if (cycle_name.ends_with("_r"))
   {
      return FacingSide::Right;
   }

   return std::nullopt;
}

std::optional<std::string_view> reversedCycleSource(std::string_view cycle_name)
{
   const auto reversed_cycle = std::ranges::find(reversed_cycles, cycle_name, &ReversedCycle::_name);
   if (reversed_cycle == reversed_cycles.end())
   {
      return std::nullopt;
   }

   return reversed_cycle->_source_name;
}

std::vector<sf::IntRect> frameRects(const AnimationCycle& cycle)
{
   std::vector<sf::IntRect> rects;
   for (auto frame_index = 0; frame_index < cycle._sprite_count; frame_index++)
   {
      rects.emplace_back(sf::Vector2i{cycle._frame_offset.x + frame_index * cycle._frame_size.x, cycle._frame_offset.y}, cycle._frame_size);
   }

   return rects;
}

EyeDetectionResult detectEyePositions(const sf::Image& sprite_sheet, const AnimationCycles& cycles)
{
   EyeDetectionResult result;

   for (const auto& [cycle_name, cycle] : cycles)
   {
      const auto side = facingSide(cycle_name);
      if (!cycle_name.starts_with(player_cycle_prefix) || !side.has_value())
      {
         continue;
      }

      std::vector<std::optional<sf::Vector2i>> detected;
      for (const auto& frame_rect : frameRects(cycle))
      {
         detected.push_back(findEye(FrameReader{sprite_sheet, frame_rect}, *side));
      }

      auto positions = fillGaps(detected);
      if (!positions.has_value())
      {
         result._undetected_cycles.push_back(cycle_name);
         continue;
      }

      result._positions[cycle_name] = std::move(*positions);
      result._detected_frames[cycle_name] =
         detected | std::views::transform([](const auto& eye) { return eye.has_value(); }) | std::ranges::to<std::vector<bool>>();
   }

   for (const auto& reversed_cycle : reversed_cycles)
   {
      const std::string source_name{reversed_cycle._source_name};
      const auto source = result._positions.find(source_name);
      if (source == result._positions.end())
      {
         continue;
      }

      const std::string reversed_name{reversed_cycle._name};
      result._positions[reversed_name] = source->second | std::views::reverse | std::ranges::to<CycleEyePositions>();
      result._detected_frames[reversed_name] =
         result._detected_frames[source_name] | std::views::reverse | std::ranges::to<std::vector<bool>>();
   }

   return result;
}

std::expected<AnimationCycles, std::string> readAnimationCycles(const std::filesystem::path& path)
{
   const auto animations = readJson(path);
   if (!animations.has_value())
   {
      return std::unexpected(animations.error());
   }

   try
   {
      AnimationCycles cycles;
      for (const auto& [cycle_name, cycle] : animations->items())
      {
         cycles[cycle_name] = {
            readIntPair(cycle.at("frame_offset")),
            readIntPair(cycle.at("frame_size")),
            cycle.at("sprite_count").get<int>(),
            readFloatPair(cycle.at("origin")),
         };
      }
      return cycles;
   }
   catch (const nlohmann::json::exception& error)
   {
      return std::unexpected(path.string() + ": " + error.what());
   }
}

std::expected<EyePositionTable, std::string> readEyePositions(const std::filesystem::path& path)
{
   const auto eye_positions = readJson(path);
   if (!eye_positions.has_value())
   {
      return std::unexpected(eye_positions.error());
   }

   try
   {
      EyePositionTable table;
      for (const auto& [cycle_name, cycle] : eye_positions->items())
      {
         const auto& x_positions = cycle.at("eye_positions_x");
         const auto& y_positions = cycle.at("eye_positions_y");
         const auto frame_count = std::min(x_positions.size(), y_positions.size());

         auto& positions = table[cycle_name];
         for (auto frame_index = 0u; frame_index < frame_count; frame_index++)
         {
            positions.emplace_back(x_positions[frame_index].get<int>(), y_positions[frame_index].get<int>());
         }
      }
      return table;
   }
   catch (const nlohmann::json::exception& error)
   {
      return std::unexpected(path.string() + ": " + error.what());
   }
}

std::string formatEyePositions(const EyePositionTable& positions)
{
   constexpr std::string_view line_end = "\r\n";

   std::ostringstream text;
   text << "{" << line_end;

   auto cycle_index = 0u;
   for (const auto& [cycle_name, cycle_positions] : positions)
   {
      const auto is_last_cycle = (++cycle_index == positions.size());
      text << "   \"" << cycle_name << "\": {" << line_end;
      text << "      \"eye_positions_x\": " << formatIntArray(cycle_positions, &sf::Vector2i::x) << "," << line_end;
      text << "      \"eye_positions_y\": " << formatIntArray(cycle_positions, &sf::Vector2i::y) << line_end;
      text << "   }" << (is_last_cycle ? "" : ",") << line_end;
   }

   text << "}" << line_end;
   return text.str();
}

bool writeEyePositions(const std::filesystem::path& path, const EyePositionTable& positions)
{
   // binary, so the crlf line ends are written as they are on every platform
   std::ofstream file(path, std::ios::binary);
   file << formatEyePositions(positions);
   return static_cast<bool>(file);
}

std::filesystem::path defaultSpritesDirectory()
{
   return findDataDirectory().value_or(std::filesystem::path{"data"}) / "sprites";
}
