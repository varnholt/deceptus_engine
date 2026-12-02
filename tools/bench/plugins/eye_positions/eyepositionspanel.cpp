#include "eyepositionspanel.h"

#include <SFML/Graphics/Sprite.hpp>

#include <algorithm>
#include <format>
#include <ranges>

#include "icons.h"
#include "imgui-SFML.h"
#include "imgui.h"
#include "sidebarlayout.h"
#include "theme.h"
#include "toolname.h"
#include "widgets.h"

namespace
{
constexpr auto minimum_zoom = 1;
constexpr auto maximum_zoom = 8;

// room around each frame, as the helmet reaches past the frame on some cycles
constexpr auto frame_padding_px = 16;

constexpr auto eye_marker_half_length_px = 2;
constexpr auto pixel_centre = 0.5f;

// the helmet sprite and where it sits relative to the eye, as ItemHeadTorch places it. The frame and
// the helmet are both drawn relative to the cycle's origin, so in frame coordinates the helmet only
// depends on the eye
const sf::IntRect helmet_rect_right{{0, 1776}, {24, 24}};
const sf::IntRect helmet_rect_left{{24, 1776}, {24, 24}};
const sf::Vector2i helmet_eye_offset_right_px{-14, -14};
const sf::Vector2i helmet_eye_offset_left_px{-9, -14};

constexpr auto cell_background_color = IM_COL32(24, 24, 32, 255);
constexpr auto detected_frame_color = IM_COL32(0, 200, 0, 255);
constexpr auto interpolated_frame_color = IM_COL32(220, 40, 40, 255);
constexpr auto eye_marker_color = IM_COL32(0, 255, 255, 255);
constexpr auto stored_eye_marker_color = IM_COL32(255, 0, 255, 255);
constexpr auto helmet_outline_color = IM_COL32(255, 200, 0, 255);

ImVec2 toScreen(const ImVec2& origin, const sf::Vector2i& local_px, float zoom)
{
   return {origin.x + static_cast<float>(local_px.x) * zoom, origin.y + static_cast<float>(local_px.y) * zoom};
}

void drawSheetRect(const sf::Texture& texture, const sf::IntRect& rect, const ImVec2& top_left, float zoom)
{
   const sf::Sprite sprite(texture, rect);
   ImGui::SetCursorScreenPos(top_left);
   ImGui::Image(sprite, sf::Vector2f(rect.size) * zoom);
}

// a short horizontal line through the middle of the eye pixel, reaching the same length to both sides
void drawEyeMarker(const ImVec2& frame_top_left, const sf::Vector2i& eye_px, float zoom, ImU32 color)
{
   const auto marker_y = frame_top_left.y + (static_cast<float>(eye_px.y) + pixel_centre) * zoom;
   const auto marker_left_x = frame_top_left.x + static_cast<float>(eye_px.x - eye_marker_half_length_px) * zoom;
   const auto marker_right_x = frame_top_left.x + static_cast<float>(eye_px.x + eye_marker_half_length_px + 1) * zoom;
   ImGui::GetWindowDrawList()->AddLine({marker_left_x, marker_y}, {marker_right_x, marker_y}, color);
}
}  // namespace

EyePositionsPanel::EyePositionsPanel() : _paths(spriteDataPaths(defaultSpritesDirectory()))
{
}

void EyePositionsPanel::draw()
{
   if (!_is_detected)
   {
      detect();
   }

   drawSidebarLayout(
      default_sidebar_width,
      0.0f,
      [this]()
      {
         drawControls();
         drawCycleList();
      },
      [this]() { drawSelectedCycle(); }
   );
}

void EyePositionsPanel::drawControls()
{
   ImGui::SeparatorText("Player Sprites");
   ImGui::TextWrapped("%s", _paths._texture.string().c_str());

   if (iconButton(Icon::search, "Detect Again"))
   {
      detect();
   }

   ImGui::SameLine();
   ImGui::BeginDisabled(_detection._positions.empty());
   if (iconButton(Icon::save, "Write eye_positions.json", ButtonRole::Primary))
   {
      write();
   }
   ImGui::EndDisabled();

   drawStatusMessage(_status);

   ImGui::SeparatorText("Review");
   ImGui::SliderInt("Zoom", &_zoom, minimum_zoom, maximum_zoom, "%dx");
   ImGui::Checkbox("Show helmet", &_show_helmet);
   drawHint(
      "Frame outline: green where the eye was found, red where it was interpolated. Cyan marks the eye, magenta the stored position where "
      "eye_positions.json differs."
   );
}

void EyePositionsPanel::drawCycleList()
{
   ImGui::SeparatorText("Cycles");
   ImGui::BeginChild("cycle list", {0.0f, 0.0f}, ImGuiChildFlags_Borders);

   for (const auto& cycle_name : _review_cycle_names)
   {
      const auto is_undetected = !_detection._positions.contains(cycle_name);
      const auto is_changed = differsFromStoredFile(cycle_name);
      const auto label = std::format("{}{}", cycle_name, is_undetected ? " (no eye)" : (is_changed ? " (changed)" : ""));

      if (is_undetected || is_changed)
      {
         ImGui::PushStyleColor(ImGuiCol_Text, is_undetected ? errorTextColour() : warningTextColour());
      }

      if (ImGui::Selectable(label.c_str(), cycle_name == _selected_cycle_name))
      {
         _selected_cycle_name = cycle_name;
      }

      if (is_undetected || is_changed)
      {
         ImGui::PopStyleColor();
      }
   }

   ImGui::EndChild();
}

void EyePositionsPanel::drawSelectedCycle()
{
   if (!_sprite_texture.has_value())
   {
      ImGui::TextWrapped("No player sprites found. Start %s from the game directory.", tool_name);
      return;
   }

   const auto frames = reviewFrames(_selected_cycle_name);
   if (!frames.has_value() || frames->_frame_rects.empty())
   {
      drawEmptyState(Icon::eye, "No Cycle Selected", "Pick an animation cycle on the left to review its eye positions.");
      return;
   }

   ImGui::TextUnformatted(frames->_description.c_str());

   const auto zoom = static_cast<float>(_zoom);
   const auto frame_size = frames->_frame_rects.front().size;
   const ImVec2 cell_size{
      static_cast<float>(frame_size.x + 2 * frame_padding_px) * zoom, static_cast<float>(frame_size.y + 2 * frame_padding_px) * zoom
   };
   const auto frame_count = static_cast<int>(frames->_frame_rects.size());
   const auto frames_per_row = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / cell_size.x));
   const auto row_count = (frame_count + frames_per_row - 1) / frames_per_row;
   const auto grid_top_left = ImGui::GetCursorScreenPos();

   for (auto frame_index = 0; frame_index < frame_count; frame_index++)
   {
      const ImVec2 cell_top_left{
         grid_top_left.x + static_cast<float>(frame_index % frames_per_row) * cell_size.x,
         grid_top_left.y + static_cast<float>(frame_index / frames_per_row) * cell_size.y
      };
      drawFrame(frame_index, frames->_frame_rects[frame_index], cell_top_left, cell_size);
   }

   // the frames were placed by hand, so the scroll region needs an item covering all of them
   ImGui::SetCursorScreenPos(grid_top_left);
   ImGui::Dummy({cell_size.x * static_cast<float>(frames_per_row), cell_size.y * static_cast<float>(row_count)});
}

void EyePositionsPanel::drawFrame(int frame_index, const sf::IntRect& frame_rect, const ImVec2& cell_top_left, const ImVec2& cell_size)
{
   const auto zoom = static_cast<float>(_zoom);
   const ImVec2 cell_bottom_right{cell_top_left.x + cell_size.x, cell_top_left.y + cell_size.y};
   const auto frame_top_left = toScreen(cell_top_left, {frame_padding_px, frame_padding_px}, zoom);
   const auto frame_bottom_right = toScreen(frame_top_left, frame_rect.size, zoom);
   auto* draw_list = ImGui::GetWindowDrawList();

   draw_list->AddRectFilled(cell_top_left, cell_bottom_right, cell_background_color);
   drawSheetRect(*_sprite_texture, frame_rect, frame_top_left, zoom);

   const auto positions = _detection._positions.find(_selected_cycle_name);
   if (positions == _detection._positions.end())
   {
      // crossed out: the head torch has nothing to follow in this cycle
      draw_list->AddLine(frame_top_left, frame_bottom_right, interpolated_frame_color);
      return;
   }

   const auto& eye_px = positions->second[frame_index];
   const auto is_detected = _detection._detected_frames.at(_selected_cycle_name)[frame_index];
   draw_list->AddRect(frame_top_left, frame_bottom_right, is_detected ? detected_frame_color : interpolated_frame_color);

   if (_show_helmet)
   {
      const auto is_facing_left = (facingSide(_selected_cycle_name) == FacingSide::Left);
      const auto& helmet_rect = is_facing_left ? helmet_rect_left : helmet_rect_right;
      const auto& helmet_eye_offset_px = is_facing_left ? helmet_eye_offset_left_px : helmet_eye_offset_right_px;
      const auto helmet_top_left = toScreen(frame_top_left, eye_px + helmet_eye_offset_px, zoom);
      drawSheetRect(*_sprite_texture, helmet_rect, helmet_top_left, zoom);
      draw_list->AddRect(helmet_top_left, toScreen(helmet_top_left, helmet_rect.size, zoom), helmet_outline_color);
   }

   drawEyeMarker(frame_top_left, eye_px, zoom, eye_marker_color);

   const auto stored_positions = _stored_positions.find(_selected_cycle_name);
   const auto has_stored_eye =
      (stored_positions != _stored_positions.end()) && (frame_index < static_cast<int>(stored_positions->second.size()));
   if (has_stored_eye && (stored_positions->second[frame_index] != eye_px))
   {
      drawEyeMarker(frame_top_left, stored_positions->second[frame_index], zoom, stored_eye_marker_color);
   }

   if (ImGui::IsMouseHoveringRect(cell_top_left, cell_bottom_right))
   {
      ImGui::SetTooltip("Frame %d: eye at (%d, %d), %s", frame_index, eye_px.x, eye_px.y, is_detected ? "found" : "interpolated");
   }
}

void EyePositionsPanel::detect()
{
   _is_detected = true;
   _detection = {};
   _review_cycle_names.clear();

   sf::Image sprite_sheet;
   if (!sprite_sheet.loadFromFile(_paths._texture))
   {
      _status = StatusMessage::error("Could not read " + _paths._texture.string());
      return;
   }

   auto cycles = readAnimationCycles(_paths._animations);
   if (!cycles.has_value())
   {
      _status = StatusMessage::error(cycles.error());
      return;
   }

   sf::Texture sprite_texture;
   if (!sprite_texture.loadFromImage(sprite_sheet))
   {
      _status = StatusMessage::error("The sprite sheet does not fit into a texture.");
      return;
   }

   _cycles = std::move(*cycles);
   _detection = detectEyePositions(sprite_sheet, _cycles);
   _sprite_texture = std::move(sprite_texture);

   _review_cycle_names = _detection._positions | std::views::keys | std::ranges::to<std::vector<std::string>>();
   _review_cycle_names.insert(_review_cycle_names.end(), _detection._undetected_cycles.begin(), _detection._undetected_cycles.end());
   std::ranges::sort(_review_cycle_names);

   readStoredPositions();
}

void EyePositionsPanel::write()
{
   if (!writeEyePositions(_paths._eye_positions, _detection._positions))
   {
      _status = StatusMessage::error("Could not write " + _paths._eye_positions.string());
      return;
   }

   readStoredPositions();
   _status = StatusMessage::success(std::format("Saved {} cycles to {}.", _detection._positions.size(), _paths._eye_positions.string()));
}

void EyePositionsPanel::readStoredPositions()
{
   const auto stored_positions = readEyePositions(_paths._eye_positions);
   _stored_positions = stored_positions.value_or(EyePositionTable{});

   const auto changed_count =
      std::ranges::count_if(_review_cycle_names, [this](const auto& cycle_name) { return differsFromStoredFile(cycle_name); });
   _status = StatusMessage::information(
      std::format(
         "{} cycles detected, {} without an eye, {} differ from eye_positions.json.",
         _detection._positions.size(),
         _detection._undetected_cycles.size(),
         changed_count
      )
   );
}

std::optional<EyePositionsPanel::ReviewFrames> EyePositionsPanel::reviewFrames(const std::string& cycle_name) const
{
   if (const auto cycle = _cycles.find(cycle_name); cycle != _cycles.end())
   {
      const auto& animation_cycle = cycle->second;
      return ReviewFrames{
         frameRects(animation_cycle),
         std::format(
            "{} frames of {}x{} px, origin ({}, {})",
            animation_cycle._sprite_count,
            animation_cycle._frame_size.x,
            animation_cycle._frame_size.y,
            animation_cycle._origin.x,
            animation_cycle._origin.y
         )
      };
   }

   const auto source_name = reversedCycleSource(cycle_name);
   if (!source_name.has_value())
   {
      return std::nullopt;
   }

   const auto source_cycle = _cycles.find(std::string{*source_name});
   if (source_cycle == _cycles.end())
   {
      return std::nullopt;
   }

   return ReviewFrames{
      frameRects(source_cycle->second) | std::views::reverse | std::ranges::to<std::vector<sf::IntRect>>(),
      std::format("{} played backwards", *source_name)
   };
}

bool EyePositionsPanel::differsFromStoredFile(const std::string& cycle_name) const
{
   const auto detected = _detection._positions.find(cycle_name);
   const auto stored = _stored_positions.find(cycle_name);
   const auto is_detected = (detected != _detection._positions.end());
   const auto is_stored = (stored != _stored_positions.end());

   if (is_detected != is_stored)
   {
      return true;
   }

   return is_detected && (detected->second != stored->second);
}
