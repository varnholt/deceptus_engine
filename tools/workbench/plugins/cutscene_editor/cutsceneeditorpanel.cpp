#include "cutsceneeditorpanel.h"

#include "imgui.h"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <vector>

namespace
{
constexpr auto open_popup_name = "open cutscene";
constexpr auto save_popup_name = "save cutscene as";
constexpr auto popup_width = 640.0f;

constexpr auto timeline_height = 100.0f;
constexpr auto list_panel_width_ratio = 0.35f;
constexpr auto list_buttons_padding = 4.0f;

constexpr size_t text_capacity = 256;
constexpr size_t path_capacity = 512;

/// \brief the small and the ctrl-held step of a number input's +/- buttons
struct InputSteps
{
   float _step = 0.0f;       //!< step of a plain click
   float _fast_step = 0.0f;  //!< step while ctrl is held
};

constexpr InputSteps pixel_steps{1.0f, 10.0f};
constexpr InputSteps second_steps{0.1f, 1.0f};
constexpr InputSteps zoom_steps{0.05f, 0.25f};
constexpr InputSteps fade_speed_steps{0.1f, 1.0f};
constexpr auto millisecond_step = 100;
constexpr auto millisecond_fast_step = 1000;

constexpr std::array<const char*, 4> easing_options = {"linear", "ease_in", "ease_out", "ease_in_out"};
constexpr std::array<const char*, 4> transition_options = {"let_current_finish", "crossfade", "immediate", "fade_out_then_new"};
constexpr std::array<const char*, 3> post_action_options = {"none", "loop", "play_next"};

constexpr auto minimum_timeline_seconds = 5.0f;
constexpr auto timeline_seconds_after_last_entry = 1.0f;
constexpr auto timeline_left_margin = 12.0f;
constexpr auto timeline_right_margin = 12.0f;
constexpr auto timeline_axis_height_ratio = 0.52f;
constexpr auto timeline_axis_thickness = 1.5f;
constexpr auto tick_interval_seconds = 0.5f;
constexpr auto ticks_per_major_tick = 2;
constexpr auto major_tick_half_length = 6.0f;
constexpr auto minor_tick_half_length = 3.0f;
constexpr auto tick_label_offset = 10.0f;
constexpr auto marker_radius = 6.0f;
constexpr auto marker_hover_radius = marker_radius * 1.5f;
constexpr auto marker_stack_spacing = marker_radius * 2.6f;
constexpr auto marker_label_gap = 1.0f;

constexpr auto axis_color = IM_COL32(150, 150, 150, 255);
constexpr auto tick_color = IM_COL32(130, 130, 130, 255);
constexpr auto tick_label_color = IM_COL32(110, 110, 110, 255);
constexpr auto marker_color = IM_COL32(80, 140, 230, 255);
constexpr auto hovered_marker_color = IM_COL32(180, 210, 255, 255);
constexpr auto selected_marker_color = IM_COL32(255, 160, 40, 255);
constexpr auto marker_outline_color = IM_COL32(255, 255, 255, 55);
constexpr auto marker_connector_color = IM_COL32(100, 100, 100, 140);
constexpr auto marker_label_color = IM_COL32(190, 190, 190, 255);
constexpr auto selected_marker_label_color = IM_COL32(255, 200, 100, 255);

/// \brief returns the index of value in an option list, or 0 if not found.
/// \param options the options shown in a combo box.
/// \param value string to find.
/// \return zero-based index of the first match, or 0 when value is absent.
template <size_t option_count>
int32_t findOptionIndex(const std::array<const char*, option_count>& options, const std::string& value)
{
   const auto match = std::ranges::find(options, value);
   return (match == options.end()) ? 0 : static_cast<int32_t>(std::distance(options.begin(), match));
}

/// \brief shows a combo box over string options and stores the chosen option in value.
/// \return true when the value was changed this frame.
template <size_t option_count>
bool comboOptions(const char* label, std::string& value, const std::array<const char*, option_count>& options)
{
   auto option_index = findOptionIndex(options, value);
   if (!ImGui::Combo(label, &option_index, options.data(), static_cast<int32_t>(option_count)))
   {
      return false;
   }
   value = options[option_index];
   return true;
}

bool inputFloat(const char* label, float& value, const InputSteps& steps, const char* format)
{
   return ImGui::InputFloat(label, &value, steps._step, steps._fast_step, format);
}

/// \brief wraps ImGui::InputText for std::string values.
/// \param label widget label shown to the left of the input.
/// \param value string to read from and write to.
/// \param buffer_capacity maximum number of characters including the null terminator.
/// \return true when the value was changed this frame.
bool inputText(const char* label, std::string& value, size_t buffer_capacity)
{
   std::vector<char> text_buffer(buffer_capacity);
   std::copy_n(value.begin(), std::min(value.size(), buffer_capacity - 1), text_buffer.begin());
   if (ImGui::InputText(label, text_buffer.data(), buffer_capacity))
   {
      value = text_buffer.data();
      return true;
   }
   return false;
}

std::string triggerLabel(const CutsceneEntry& entry)
{
   if (entry._trigger_type == TriggerType::At)
   {
      return std::format("at={:.2f}", entry._at_time);
   }
   if (entry._delay > 0.0f)
   {
      return std::format("on={:<20} +{:.1f}s", entry._on_event, entry._delay);
   }
   return std::format("on={:<24}", entry._on_event);
}
}  // namespace

void CutsceneEditorPanel::newDocument()
{
   _document.reset();
   _selected_entry_index = -1;
   _status.clear();
}

void CutsceneEditorPanel::openFile(const std::filesystem::path& path)
{
   _status = _document.load(path.string()) ? std::string{} : std::format("unable to load {}", path.string());
   _selected_entry_index = -1;
}

void CutsceneEditorPanel::writeDocument()
{
   if (_document.save(_document._filepath))
   {
      _document._modified = false;
      _status.clear();
      return;
   }
   _status = std::format("unable to save {}", _document._filepath);
}

void CutsceneEditorPanel::saveFile()
{
   if (_document._filepath.empty())
   {
      requestSaveAs();
      return;
   }
   writeDocument();
}

void CutsceneEditorPanel::requestSaveAs()
{
   if (!_document._filepath.empty())
   {
      _save_file_picker.showFile(_document._filepath);
   }
   _is_save_as_requested = true;
}

void CutsceneEditorPanel::saveFileAs(const std::filesystem::path& path)
{
   _document._filepath = path.string();
   writeDocument();
}

void CutsceneEditorPanel::handleShortcuts()
{
   // keyboard shortcuts — only when no text field has focus
   const auto& input = ImGui::GetIO();
   if (!input.KeyCtrl || input.WantTextInput || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
   {
      return;
   }

   if (ImGui::IsKeyPressed(ImGuiKey_N, false))
   {
      newDocument();
   }
   else if (ImGui::IsKeyPressed(ImGuiKey_O, false))
   {
      _is_open_requested = true;
   }
   else if (ImGui::IsKeyPressed(ImGuiKey_S, false))
   {
      if (input.KeyShift)
      {
         requestSaveAs();
      }
      else
      {
         saveFile();
      }
   }
}

void CutsceneEditorPanel::draw()
{
   handleShortcuts();

   ImGui::BeginChild("cutscene_editor", {0.0f, 0.0f}, ImGuiChildFlags_None, ImGuiWindowFlags_MenuBar);

   drawMenuBar();

   const float main_panels_height = ImGui::GetContentRegionAvail().y - timeline_height - ImGui::GetStyle().ItemSpacing.y;
   const float list_panel_width = ImGui::GetContentRegionAvail().x * list_panel_width_ratio;

   ImGui::BeginChild("##entry_list", {list_panel_width, main_panels_height}, ImGuiChildFlags_Borders);
   drawEntryList();
   ImGui::EndChild();

   ImGui::SameLine();

   ImGui::BeginChild("##entry_editor", {0.0f, main_panels_height}, ImGuiChildFlags_Borders);
   drawEntryEditor();
   ImGui::EndChild();

   ImGui::BeginChild("##timeline", {0.0f, 0.0f}, ImGuiChildFlags_Borders);
   drawTimeline();
   ImGui::EndChild();

   ImGui::EndChild();

   // popups are opened outside the menu so they share the id stack with their BeginPopupModal
   if (_is_open_requested)
   {
      ImGui::OpenPopup(open_popup_name);
      _is_open_requested = false;
   }
   if (_is_save_as_requested)
   {
      ImGui::OpenPopup(save_popup_name);
      _is_save_as_requested = false;
      _file_to_overwrite.reset();
   }

   drawOpenPopup();
   drawSaveAsPopup();
}

void CutsceneEditorPanel::drawOpenPopup()
{
   ImGui::SetNextWindowSize({popup_width, 0.0f});
   if (!ImGui::BeginPopupModal(open_popup_name, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
   {
      return;
   }

   if (const auto chosen_file = _open_file_picker.draw())
   {
      openFile(*chosen_file);
      ImGui::CloseCurrentPopup();
   }

   if (ImGui::Button("cancel"))
   {
      ImGui::CloseCurrentPopup();
   }

   ImGui::EndPopup();
}

void CutsceneEditorPanel::drawSaveAsPopup()
{
   ImGui::SetNextWindowSize({popup_width, 0.0f});
   if (!ImGui::BeginPopupModal(save_popup_name, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
   {
      return;
   }

   if (_file_to_overwrite.has_value())
   {
      ImGui::TextWrapped("%s already exists. overwrite it?", _file_to_overwrite->string().c_str());
      if (ImGui::Button("overwrite"))
      {
         saveFileAs(*_file_to_overwrite);
         _file_to_overwrite.reset();
         ImGui::CloseCurrentPopup();
      }
      ImGui::SameLine();
      if (ImGui::Button("cancel"))
      {
         _file_to_overwrite.reset();
      }
      ImGui::EndPopup();
      return;
   }

   ImGui::TextUnformatted("pick a file or type a path and press enter");
   if (const auto chosen_file = _save_file_picker.draw())
   {
      if (std::filesystem::exists(*chosen_file))
      {
         _file_to_overwrite = chosen_file;
      }
      else
      {
         saveFileAs(*chosen_file);
         ImGui::CloseCurrentPopup();
      }
   }

   if (ImGui::Button("cancel"))
   {
      ImGui::CloseCurrentPopup();
   }

   ImGui::EndPopup();
}

void CutsceneEditorPanel::drawMenuBar()
{
   if (!ImGui::BeginMenuBar())
   {
      return;
   }

   if (ImGui::BeginMenu("File"))
   {
      if (ImGui::MenuItem("New", "Ctrl+N"))
      {
         newDocument();
      }
      if (ImGui::MenuItem("Open...", "Ctrl+O"))
      {
         _is_open_requested = true;
      }
      ImGui::Separator();
      if (ImGui::MenuItem("Save", "Ctrl+S", false, !_document._filepath.empty()))
      {
         saveFile();
      }
      if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S"))
      {
         requestSaveAs();
      }
      ImGui::EndMenu();
   }

   // filepath + unsaved marker displayed inline in the menu bar
   ImGui::Separator();
   if (_document._filepath.empty())
   {
      ImGui::TextDisabled("[unsaved]");
   }
   else
   {
      const auto display_path = _document._filepath + (_document._modified ? " *" : "");
      ImGui::TextDisabled("%s", display_path.c_str());
   }

   if (!_status.empty())
   {
      ImGui::Separator();
      ImGui::TextUnformatted(_status.c_str());
   }

   ImGui::EndMenuBar();
}

void CutsceneEditorPanel::drawEntryList()
{
   ImGui::TextUnformatted("Entries");
   ImGui::Separator();

   const float buttons_height = ImGui::GetFrameHeightWithSpacing() + list_buttons_padding;
   ImGui::BeginChild("##list_scroll", {0.0f, ImGui::GetContentRegionAvail().y - buttons_height});

   for (int32_t entry_index = 0; entry_index < static_cast<int32_t>(_document._entries.size()); entry_index++)
   {
      const auto& entry = _document._entries[entry_index];

      const auto selectable_label = std::format(
         "[{:02}] {} | {}##entry_{}", entry_index + 1, triggerLabel(entry), actionTypeToString(entry._action_type), entry_index
      );

      if (ImGui::Selectable(selectable_label.c_str(), _selected_entry_index == entry_index))
      {
         _selected_entry_index = entry_index;
      }
   }

   ImGui::EndChild();

   if (ImGui::Button("+ Add"))
   {
      _document._entries.push_back(CutsceneEntry{});
      _selected_entry_index = static_cast<int32_t>(_document._entries.size()) - 1;
      _document._modified = true;
   }
   ImGui::SameLine();

   const bool can_remove = (_selected_entry_index >= 0) && (_selected_entry_index < static_cast<int32_t>(_document._entries.size()));
   if (ImGui::Button("- Remove") && can_remove)
   {
      _document._entries.erase(_document._entries.begin() + _selected_entry_index);
      _selected_entry_index = std::min(_selected_entry_index, static_cast<int32_t>(_document._entries.size()) - 1);
      _document._modified = true;
   }
   ImGui::SameLine();

   const bool can_move_up = _selected_entry_index > 0;
   if (ImGui::Button("^") && can_move_up)
   {
      std::swap(_document._entries[_selected_entry_index], _document._entries[_selected_entry_index - 1]);
      _selected_entry_index--;
      _document._modified = true;
   }
   ImGui::SameLine();

   const bool can_move_down = (_selected_entry_index >= 0) && (_selected_entry_index < static_cast<int32_t>(_document._entries.size()) - 1);
   if (ImGui::Button("v") && can_move_down)
   {
      std::swap(_document._entries[_selected_entry_index], _document._entries[_selected_entry_index + 1]);
      _selected_entry_index++;
      _document._modified = true;
   }
}

void CutsceneEditorPanel::drawEntryEditor()
{
   const bool valid_selection = (_selected_entry_index >= 0) && (_selected_entry_index < static_cast<int32_t>(_document._entries.size()));
   if (!valid_selection)
   {
      ImGui::TextDisabled("No entry selected.");
      return;
   }

   auto& entry = _document._entries[_selected_entry_index];

   // ---- trigger ----
   ImGui::TextUnformatted("Trigger");
   ImGui::Separator();

   auto trigger_radio = static_cast<int32_t>(entry._trigger_type);
   if (ImGui::RadioButton("At  (time-based)", &trigger_radio, static_cast<int32_t>(TriggerType::At)))
   {
      entry._trigger_type = TriggerType::At;
      _document._modified = true;
   }
   ImGui::SameLine();
   if (ImGui::RadioButton("On  (event-based)", &trigger_radio, static_cast<int32_t>(TriggerType::On)))
   {
      entry._trigger_type = TriggerType::On;
      _document._modified = true;
   }

   ImGui::Spacing();

   if (entry._trigger_type == TriggerType::At)
   {
      if (inputFloat("Time (seconds)", entry._at_time, second_steps, "%.3f"))
      {
         _document._modified = true;
      }
   }
   else
   {
      if (inputText("Event name", entry._on_event, text_capacity))
      {
         _document._modified = true;
      }
      if (inputFloat("Delay (seconds)", entry._delay, second_steps, "%.3f"))
      {
         entry._delay = std::max(entry._delay, 0.0f);
         _document._modified = true;
      }
   }

   // ---- action ----
   ImGui::Spacing();
   ImGui::TextUnformatted("Action");
   ImGui::Separator();

   auto action_index = static_cast<int32_t>(entry._action_type);
   if (ImGui::Combo("Action type", &action_index, actionTypeNames(), action_type_count))
   {
      entry._action_type = static_cast<ActionType>(action_index);
      _document._modified = true;
   }

   // ---- fields ----
   ImGui::Spacing();
   ImGui::TextUnformatted("Fields");
   ImGui::Separator();

   drawActionFields(entry);
}

void CutsceneEditorPanel::drawActionFields(CutsceneEntry& entry)
{
   auto changed = false;

   switch (entry._action_type)
   {
      case ActionType::SetCameraPosition:
      {
         changed |= inputFloat("X", entry._x, pixel_steps, "%.1f");
         changed |= inputFloat("Y", entry._y, pixel_steps, "%.1f");
         break;
      }
      case ActionType::MoveCamera:
      {
         changed |= inputFloat("Target X", entry._x, pixel_steps, "%.1f");
         changed |= inputFloat("Target Y", entry._y, pixel_steps, "%.1f");
         changed |= inputFloat("Duration (seconds)", entry._duration_s, second_steps, "%.2f");
         changed |= comboOptions("Easing", entry._easing, easing_options);
         changed |= inputText("Event (optional)", entry._event, text_capacity);
         break;
      }
      case ActionType::SetZoom:
      {
         changed |= inputFloat("Zoom factor", entry._factor, zoom_steps, "%.2f");
         break;
      }
      case ActionType::PlayMusic:
      {
         changed |= inputText("File path", entry._file, path_capacity);
         changed |= comboOptions("Transition", entry._transition, transition_options);
         changed |= ImGui::InputInt("Duration (ms)", &entry._duration_ms, millisecond_step, millisecond_fast_step);
         changed |= comboOptions("Post action", entry._post_action, post_action_options);
         break;
      }
      case ActionType::PlaySound:
      {
         changed |= inputText("Sound ID", entry._id, text_capacity);
         break;
      }
      case ActionType::CreateSprite:
      {
         changed |= inputText("Sprite name", entry._name, text_capacity);
         changed |= inputText("Animation file", entry._animation_file, path_capacity);
         changed |= inputText("Animation", entry._animation, text_capacity);
         changed |= inputFloat("X", entry._x, pixel_steps, "%.1f");
         changed |= inputFloat("Y", entry._y, pixel_steps, "%.1f");
         changed |= ImGui::Checkbox("Looped", &entry._looped);
         break;
      }
      case ActionType::DestroySprite:
      {
         changed |= inputText("Sprite name", entry._name, text_capacity);
         break;
      }
      case ActionType::SetSpriteAnimation:
      {
         changed |= inputText("Sprite name", entry._name, text_capacity);
         changed |= inputText("Animation", entry._animation, text_capacity);
         changed |= ImGui::Checkbox("Looped", &entry._looped);
         break;
      }
      case ActionType::SetSpriteVisible:
      {
         changed |= inputText("Sprite name", entry._name, text_capacity);
         changed |= ImGui::Checkbox("Visible", &entry._visible);
         break;
      }
      case ActionType::MoveSprite:
      {
         changed |= inputText("Sprite name", entry._name, text_capacity);
         changed |= inputFloat("Target X", entry._x, pixel_steps, "%.1f");
         changed |= inputFloat("Target Y", entry._y, pixel_steps, "%.1f");
         changed |= inputFloat("Speed (px/s)", entry._speed, pixel_steps, "%.1f");
         changed |= inputText("Event (optional)", entry._event, text_capacity);
         break;
      }
      case ActionType::FadeIn:
      case ActionType::FadeOut:
      {
         changed |= inputFloat("Speed", entry._speed, fade_speed_steps, "%.2f");
         break;
      }
      case ActionType::ShowDialogue:
      {
         changed |= inputText("Dialogue ID", entry._id, text_capacity);
         break;
      }
      case ActionType::SetPlayerVisible:
      case ActionType::SetInfoLayerVisible:
      {
         changed |= ImGui::Checkbox("Visible", &entry._visible);
         break;
      }
      case ActionType::UnlockCamera:
      case ActionType::NextLevel:
      {
         ImGui::TextDisabled("No parameters.");
         break;
      }
   }

   if (changed)
   {
      _document._modified = true;
   }
}

void CutsceneEditorPanel::drawTimeline()
{
   // determine the time range — always show at least 5 seconds
   auto max_time = minimum_timeline_seconds;
   for (const auto& entry : _document._entries)
   {
      if (entry._trigger_type == TriggerType::At)
      {
         max_time = std::max(max_time, entry._at_time + timeline_seconds_after_last_entry);
      }
   }

   const ImVec2 canvas_pos = ImGui::GetCursorScreenPos();
   const ImVec2 canvas_size = ImGui::GetContentRegionAvail();
   const float usable_width = canvas_size.x - timeline_left_margin - timeline_right_margin;
   const float axis_y = canvas_pos.y + canvas_size.y * timeline_axis_height_ratio;

   auto time_to_x = [&](float time) -> float { return canvas_pos.x + timeline_left_margin + (time / max_time) * usable_width; };

   // place the invisible button first so IsItemClicked() works for the full canvas area
   ImGui::InvisibleButton("##timeline_input", canvas_size);
   const bool canvas_clicked = ImGui::IsItemClicked();
   const ImVec2 mouse_pos = ImGui::GetMousePos();

   ImDrawList* draw_list = ImGui::GetWindowDrawList();

   // axis line
   draw_list->AddLine(
      {canvas_pos.x + timeline_left_margin, axis_y},
      {canvas_pos.x + canvas_size.x - timeline_right_margin, axis_y},
      axis_color,
      timeline_axis_thickness
   );

   // tick marks — minor every 0.5 s, major every 1 s with a time label
   const float text_y = axis_y + tick_label_offset;
   const float text_height = ImGui::GetTextLineHeight();
   for (int32_t tick_index = 0; tick_index * tick_interval_seconds <= max_time; tick_index++)
   {
      const float tick_time = tick_index * tick_interval_seconds;
      const float tick_x = time_to_x(tick_time);
      const bool is_major = (tick_index % ticks_per_major_tick) == 0;
      const float tick_half = is_major ? major_tick_half_length : minor_tick_half_length;

      draw_list->AddLine({tick_x, axis_y - tick_half}, {tick_x, axis_y + tick_half}, tick_color);

      if (is_major)
      {
         const auto time_label = std::format("{:.0f}s", tick_time);
         const ImVec2 label_size = ImGui::CalcTextSize(time_label.c_str());
         draw_list->AddText({tick_x - label_size.x * 0.5f, text_y}, tick_label_color, time_label.c_str());
      }
   }

   // markers for each At entry; entries at the same pixel x are stacked upward
   // so overlapping actions (e.g. multiple at=0.0 entries) remain individually clickable
   std::map<int32_t, int32_t> stack_count_at_pixel;
   int32_t hovered_entry_index = -1;

   for (int32_t entry_index = 0; entry_index < static_cast<int32_t>(_document._entries.size()); entry_index++)
   {
      const auto& entry = _document._entries[entry_index];
      if (entry._trigger_type != TriggerType::At)
      {
         continue;
      }

      const float marker_x = time_to_x(entry._at_time);
      const auto pixel_bucket = static_cast<int32_t>(marker_x);
      const int32_t stack_index = stack_count_at_pixel[pixel_bucket]++;
      const float marker_y = axis_y - stack_index * marker_stack_spacing;

      const bool is_selected = _selected_entry_index == entry_index;
      const float distance_x = mouse_pos.x - marker_x;
      const float distance_y = mouse_pos.y - marker_y;
      const bool is_hovered = (distance_x * distance_x + distance_y * distance_y) <= (marker_hover_radius * marker_hover_radius);

      if (is_hovered)
      {
         hovered_entry_index = entry_index;
         if (canvas_clicked)
         {
            _selected_entry_index = entry_index;
         }
      }

      const ImU32 fill_color = is_selected ? selected_marker_color : (is_hovered ? hovered_marker_color : marker_color);

      // connector line from axis up to a stacked marker
      if (stack_index > 0)
      {
         draw_list->AddLine({marker_x, axis_y - marker_radius}, {marker_x, marker_y + marker_radius}, marker_connector_color);
      }

      draw_list->AddCircleFilled({marker_x, marker_y}, marker_radius, fill_color);
      draw_list->AddCircle({marker_x, marker_y}, marker_radius, marker_outline_color);

      // entry index label centred above the marker
      const auto index_label = std::format("{:02}", entry_index + 1);
      const ImVec2 label_size = ImGui::CalcTextSize(index_label.c_str());
      draw_list->AddText(
         {marker_x - label_size.x * 0.5f, marker_y - marker_radius - text_height - marker_label_gap},
         is_selected ? selected_marker_label_color : marker_label_color,
         index_label.c_str()
      );
   }

   // tooltip for whichever marker the mouse is over
   if (hovered_entry_index >= 0)
   {
      const auto& hovered_entry = _document._entries[hovered_entry_index];
      const auto tooltip = std::format(
         "[{:02}] at={:.3f}s | {}", hovered_entry_index + 1, hovered_entry._at_time, actionTypeToString(hovered_entry._action_type)
      );
      ImGui::SetTooltip("%s", tooltip.c_str());
   }
}
