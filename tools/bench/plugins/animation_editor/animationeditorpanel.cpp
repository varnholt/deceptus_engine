#include "animationeditorpanel.h"

#include <SFML/Graphics/Sprite.hpp>

#include <algorithm>
#include <format>

#include "imgui-SFML.h"
#include "imgui.h"

#include "directorysearch.h"
#include "icons.h"
#include "pathinput.h"
#include "sidebarlayout.h"
#include "theme.h"
#include "toolname.h"
#include "widgets.h"

namespace
{
constexpr auto settings_panel_width = 380.0f;
constexpr auto animation_list_height = 240.0f;
constexpr auto default_zoom = 5.0f;
constexpr auto minimum_zoom = 1.0f;
constexpr auto maximum_zoom = 16.0f;

// a new frame lasts as long as the one before it; the first frame of an empty animation gets
// the duration most sprites use
constexpr auto default_frame_duration_ms = 100;

// the checkerboard cell is measured in sprite pixels so it scales with the zoom like the sprite
constexpr auto checkerboard_cell_pixels = 16.0f;
constexpr auto origin_marker_radius = 6.0f;
constexpr auto origin_marker_thickness = 1.0f;

const auto checkerboard_light = IM_COL32(128, 128, 128, 255);
const auto checkerboard_dark = IM_COL32(96, 96, 96, 255);
const auto frame_background = IM_COL32(0, 0, 0, 100);
const auto origin_marker_color = IM_COL32(255, 64, 64, 255);

sf::IntRect frameRectangle(const AnimationDefinition& definition, std::size_t frame)
{
   const auto frame_index = static_cast<int32_t>(frame);
   return sf::IntRect{
      {definition._frame_offset[0] + (frame_index * definition._frame_size[0]), definition._frame_offset[1]},
      {definition._frame_size[0], definition._frame_size[1]}
   };
}

void drawCheckerboard(const ImVec2& top_left, const ImVec2& size, float cell_size)
{
   auto* draw_list = ImGui::GetWindowDrawList();

   for (auto row = 0; (static_cast<float>(row) * cell_size) < size.y; row++)
   {
      for (auto column = 0; (static_cast<float>(column) * cell_size) < size.x; column++)
      {
         const ImVec2 cell_top_left{
            top_left.x + (static_cast<float>(column) * cell_size), top_left.y + (static_cast<float>(row) * cell_size)
         };
         const auto color = (((row + column) % 2) == 0) ? checkerboard_light : checkerboard_dark;
         draw_list->AddRectFilled(cell_top_left, {cell_top_left.x + cell_size, cell_top_left.y + cell_size}, color);
      }
   }
}

void drawOriginMarker(const ImVec2& origin)
{
   auto* draw_list = ImGui::GetWindowDrawList();
   draw_list->AddLine(
      {origin.x - origin_marker_radius, origin.y}, {origin.x + origin_marker_radius, origin.y}, origin_marker_color, origin_marker_thickness
   );
   draw_list->AddLine(
      {origin.x, origin.y - origin_marker_radius}, {origin.x, origin.y + origin_marker_radius}, origin_marker_color, origin_marker_thickness
   );
}

std::string displayedPath(const std::filesystem::path& path, const std::filesystem::path& game_directory)
{
   return path.lexically_relative(game_directory).generic_string();
}
}  // namespace

AnimationEditorPanel::AnimationEditorPanel()
    : _data_directory(findDataDirectory().value_or(std::filesystem::absolute("data"))), _zoom(default_zoom)
{
}

void AnimationEditorPanel::draw()
{
   if (!std::filesystem::is_directory(_data_directory))
   {
      ImGui::TextWrapped("No data directory at %s. Start %s from the game directory.", _data_directory.string().c_str(), tool_name);
      return;
   }

   // searched when the tab is first shown, so command line runs of other plugins skip it
   if (!_animation_file_paths.has_value())
   {
      _animation_file_paths = findAnimationFiles(_data_directory);
   }

   if (auto* definition = selectedAnimation())
   {
      _playback.advance(sf::seconds(ImGui::GetIO().DeltaTime), definition->_frame_durations_ms, _looped);
   }

   drawSidebarLayout(
      settings_panel_width,
      0.0f,
      [this]()
      {
         drawFileControls();
         drawAnimationList();
         drawPlaybackControls();
         drawSettings();
      },
      [this]() { drawPreview(); }
   );
}

void AnimationEditorPanel::drawFileControls()
{
   ImGui::SeparatorText("File");

   const auto game_directory = _data_directory.parent_path();
   const auto current_label =
      _animation_file.has_value() ? displayedPath(_animation_file->_path, game_directory) : std::string{"pick a file"};

   if (ImGui::BeginCombo("##animation file", current_label.c_str()))
   {
      for (const auto& path : *_animation_file_paths)
      {
         const auto is_current = _animation_file.has_value() && (_animation_file->_path == path);
         if (ImGui::Selectable(displayedPath(path, game_directory).c_str(), is_current))
         {
            loadFile(path);
         }
      }
      ImGui::EndCombo();
   }

   ImGui::BeginDisabled(!_animation_file.has_value());
   if (iconButton(Icon::save, "Save", ButtonRole::Primary))
   {
      saveFile();
   }

   ImGui::SameLine();

   // reload also drops the cached textures, so a sprite sheet changed in a paint program shows up
   if (iconButton(Icon::refresh, "Reload"))
   {
      _textures.clear();
      loadFile(_animation_file->_path);
   }
   ImGui::EndDisabled();

   if (_has_unsaved_changes)
   {
      ImGui::SameLine();
      ImGui::TextColored(warningTextColour(), "Unsaved changes");
   }

   drawStatusMessage(_status);
}

void AnimationEditorPanel::drawAnimationList()
{
   if (!_animation_file.has_value())
   {
      return;
   }

   ImGui::SeparatorText("Animations");

   // the list takes the cursor keys itself, so imgui's keyboard navigation is kept out of it
   ImGui::BeginChild("animation list", {0.0f, animation_list_height}, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoNavInputs);

   for (auto index = 0u; index < _animation_file->_animations.size(); index++)
   {
      const auto is_selected = (index == _selected_animation);
      if (ImGui::Selectable(_animation_file->_animations[index]._name.c_str(), is_selected))
      {
         selectAnimation(index);
      }

      if (is_selected && _scroll_to_selected_animation)
      {
         ImGui::SetScrollHereY();
         _scroll_to_selected_animation = false;
      }
   }

   if (ImGui::IsWindowFocused())
   {
      selectAnimationWithCursorKeys();
   }

   ImGui::EndChild();
}

void AnimationEditorPanel::drawPlaybackControls()
{
   auto* definition = selectedAnimation();
   if (definition == nullptr)
   {
      return;
   }

   ImGui::SeparatorText("Playback");

   if (iconOnlyButton("play", Icon::play, "Play"))
   {
      _playback.play();
   }

   ImGui::SameLine();
   if (iconOnlyButton("pause", Icon::pause, "Pause"))
   {
      _playback.pause();
   }

   ImGui::SameLine();
   if (iconOnlyButton("stop", Icon::stop, "Stop"))
   {
      _playback.stop();
   }

   ImGui::SameLine();
   if (iconOnlyButton("previous", Icon::previous, "Previous Frame"))
   {
      _playback.showPreviousFrame();
   }

   ImGui::SameLine();
   if (iconOnlyButton("next", Icon::next, "Next Frame"))
   {
      _playback.showNextFrame(definition->_frame_durations_ms.size());
   }

   ImGui::Checkbox("Loop", &_looped);
   ImGui::SameLine();
   ImGui::Text("Frame %zu of %zu", _playback.currentFrame() + 1, definition->_frame_durations_ms.size());

   ImGui::SliderFloat("Zoom", &_zoom, minimum_zoom, maximum_zoom, "%.1fx");
}

void AnimationEditorPanel::drawSettings()
{
   auto* definition = selectedAnimation();
   if (definition == nullptr)
   {
      return;
   }

   ImGui::SeparatorText("Settings");

   auto edited = false;
   edited |= ImGui::InputInt2("Frame size", definition->_frame_size.data());
   edited |= ImGui::InputInt2("Frame offset", definition->_frame_offset.data());
   edited |= ImGui::InputFloat2("Origin", definition->_origin.data(), "%.1f");
   edited |= inputPath("Texture", definition->_texture_path, {._extensions = {".png"}, ._relative_to = gameDirectory()});

   if (edited)
   {
      _has_unsaved_changes = true;
   }

   drawFrameDurations(*definition);
}

void AnimationEditorPanel::drawFrameDurations(AnimationDefinition& definition)
{
   if (!ImGui::TreeNodeEx("Frame durations (ms)", ImGuiTreeNodeFlags_DefaultOpen))
   {
      return;
   }

   auto& durations = definition._frame_durations_ms;

   for (auto frame = 0u; frame < durations.size(); frame++)
   {
      const auto label = std::format("frame {} (ms)", frame + 1);
      if (ImGui::InputInt(label.c_str(), &durations[frame]))
      {
         durations[frame] = std::max(durations[frame], 0);
         _has_unsaved_changes = true;
      }
   }

   if (iconButton(Icon::add, "Add Frame"))
   {
      durations.push_back(durations.empty() ? default_frame_duration_ms : durations.back());
      _has_unsaved_changes = true;
   }

   ImGui::SameLine();

   ImGui::BeginDisabled(durations.empty());
   if (iconButton(Icon::remove, "Remove Last Frame"))
   {
      durations.pop_back();
      _has_unsaved_changes = true;
   }
   ImGui::EndDisabled();

   ImGui::TreePop();
}

void AnimationEditorPanel::drawPreview()
{
   const auto* definition = selectedAnimation();
   if (definition == nullptr)
   {
      drawEmptyState(Icon::animation, "No Animation Selected", "Pick an animation file and one of its animations on the left.");
      return;
   }

   const auto top_left = ImGui::GetCursorScreenPos();
   const auto available_size = ImGui::GetContentRegionAvail();
   drawCheckerboard(top_left, available_size, checkerboard_cell_pixels * _zoom);

   if (definition->_frame_durations_ms.empty())
   {
      drawEmptyState(Icon::animation, "No Frames", "Add a frame under Settings on the left.");
      return;
   }

   const auto* sprite_sheet = texture(definition->_texture_path);
   if (sprite_sheet == nullptr)
   {
      ImGui::TextDisabled("Could not load %s", definition->_texture_path.c_str());
      return;
   }

   const sf::Sprite frame{*sprite_sheet, frameRectangle(*definition, _playback.currentFrame())};
   const sf::Vector2f displayed_size{
      static_cast<float>(definition->_frame_size[0]) * _zoom, static_cast<float>(definition->_frame_size[1]) * _zoom
   };

   ImGui::GetWindowDrawList()->AddRectFilled(top_left, {top_left.x + displayed_size.x, top_left.y + displayed_size.y}, frame_background);
   ImGui::Image(frame, displayed_size);

   drawOriginMarker({top_left.x + (definition->_origin[0] * _zoom), top_left.y + (definition->_origin[1] * _zoom)});
}

void AnimationEditorPanel::loadFile(const std::filesystem::path& path)
{
   auto animation_file = readAnimationFile(path);
   if (!animation_file.has_value())
   {
      _status = StatusMessage::error(animation_file.error());
      return;
   }

   const auto previous_name = (selectedAnimation() != nullptr) ? selectedAnimation()->_name : std::string{};

   _animation_file = std::move(*animation_file);
   _has_unsaved_changes = false;
   _status = StatusMessage::information("Loaded " + path.string());

   // a reload stays on the animation that was being looked at
   const auto& animations = _animation_file->_animations;
   const auto same_name = std::ranges::find(animations, previous_name, &AnimationDefinition::_name);
   selectAnimation((same_name != animations.end()) ? static_cast<std::size_t>(same_name - animations.begin()) : 0u);
}

void AnimationEditorPanel::saveFile()
{
   const auto written = writeAnimationFile(*_animation_file);
   if (!written.has_value())
   {
      _status = StatusMessage::error(written.error());
      return;
   }

   _has_unsaved_changes = false;
   _status = StatusMessage::success("Saved " + _animation_file->_path.string());
}

void AnimationEditorPanel::selectAnimation(std::size_t index)
{
   _selected_animation = index;
   _scroll_to_selected_animation = true;
   _playback.stop();
   _playback.play();
}

void AnimationEditorPanel::selectAnimationWithCursorKeys()
{
   const auto last_index = _animation_file->_animations.size() - 1;

   if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) && (_selected_animation > 0))
   {
      selectAnimation(_selected_animation - 1);
   }

   if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) && (_selected_animation < last_index))
   {
      selectAnimation(_selected_animation + 1);
   }
}

AnimationDefinition* AnimationEditorPanel::selectedAnimation()
{
   if (!_animation_file.has_value() || (_selected_animation >= _animation_file->_animations.size()))
   {
      return nullptr;
   }

   return &_animation_file->_animations[_selected_animation];
}

const sf::Texture* AnimationEditorPanel::texture(const std::string& texture_path)
{
   auto cached = _textures.find(texture_path);
   if (cached == _textures.end())
   {
      // texture paths in the animation files are relative to the game directory; the path is
      // checked first because sfml reports every failed load on the console, and a path being
      // typed fails at every keystroke
      const auto path = _data_directory.parent_path() / texture_path;
      sf::Texture loaded;
      const auto is_loaded = std::filesystem::is_regular_file(path) && loaded.loadFromFile(path);
      cached = _textures.emplace(texture_path, is_loaded ? std::optional{std::move(loaded)} : std::nullopt).first;
   }

   return cached->second.has_value() ? &*cached->second : nullptr;
}
