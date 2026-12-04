#include "menutransitionspanel.h"

#include "directorysearch.h"
#include "icons.h"

#include "framework/math/easing.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <format>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

namespace
{

constexpr auto any_screen = "*";

// the names the game accepts, see src/menus/menutransitions.cpp, src/framework/math/easing.cpp and
// screenName() in src/menus/menu.cpp
constexpr std::array<std::string_view, 13> screen_names{
   any_screen,
   "none",
   "main",
   "file_select",
   "name_select",
   "options",
   "controls",
   "video",
   "audio",
   "game",
   "achievements",
   "credits",
   "pause",
};
constexpr std::array<std::string_view, 5> effect_names{"cut", "crossfade", "fade_through_color", "slide", "wipe"};
constexpr std::array<std::string_view, 4> easing_names{"linear", "ease_in", "ease_out", "ease_in_out"};
constexpr std::array<std::string_view, 4> direction_names{"left", "right", "up", "down"};

constexpr auto effects_with_direction = std::array<std::string_view, 2>{"slide", "wipe"};
constexpr auto effect_with_color = "fade_through_color";

// what the game uses when the default leaves a value out, see ScreenSwapStyle in
// src/game/effects/screenswaptransition.h
constexpr auto built_in_effect = "cut";
constexpr auto built_in_duration_s = 0.0f;
constexpr auto built_in_easing = "linear";
constexpr auto built_in_direction = "left";
constexpr auto built_in_color = "#000000";

constexpr auto config_file_name = "menu_transitions.json";
constexpr auto discard_popup_name = "Discard Changes?";

constexpr auto list_panel_width_ratio = 0.35f;
constexpr auto maximum_duration_s = 5.0f;
constexpr auto duration_drag_speed = 0.01f;
constexpr auto easing_plot_sample_count = 64;
constexpr auto easing_plot_height = 120.0f;
constexpr auto colour_channel_maximum = 255.0f;
constexpr auto rgb_text_length = 7;
constexpr auto rgba_text_length = 9;

TransitionStyle builtInStyle()
{
   TransitionStyle style;
   style._effect = built_in_effect;
   style._duration_s = built_in_duration_s;
   style._easing = built_in_easing;
   style._direction = built_in_direction;
   style._color = built_in_color;
   return style;
}

/// \brief the values a switch uses: style's own, else those of inherited
TransitionStyle resolveStyle(const TransitionStyle& style, const TransitionStyle& inherited)
{
   TransitionStyle resolved = inherited;
   resolved._effect = style._effect.has_value() ? style._effect : inherited._effect;
   resolved._duration_s = style._duration_s.has_value() ? style._duration_s : inherited._duration_s;
   resolved._easing = style._easing.has_value() ? style._easing : inherited._easing;
   resolved._direction = style._direction.has_value() ? style._direction : inherited._direction;
   resolved._color = style._color.has_value() ? style._color : inherited._color;
   return resolved;
}

/// \brief a combo box over a list of names; a name the list lacks is shown as it is
bool drawNameCombo(const char* label, std::string& value, std::span<const std::string_view> names)
{
   auto is_changed = false;
   if (ImGui::BeginCombo(label, value.c_str()))
   {
      for (const auto name : names)
      {
         const auto is_selected = (value == name);
         if (ImGui::Selectable(std::string{name}.c_str(), is_selected))
         {
            is_changed = (value != name);
            value = name;
         }
         if (is_selected)
         {
            ImGui::SetItemDefaultFocus();
         }
      }
      ImGui::EndCombo();
   }
   return is_changed;
}

/// \brief reads "#rrggbb" or "#rrggbbaa" into 0..1 channels; anything else reads as opaque black
std::array<float, 4> parseColor(const std::string& text)
{
   std::array<float, 4> channels{0.0f, 0.0f, 0.0f, 1.0f};
   if (((text.size() != rgb_text_length) && (text.size() != rgba_text_length)) || (text[0] != '#'))
   {
      return channels;
   }

   const auto channel_count = (text.size() - 1) / 2;
   for (auto channel = 0u; channel < channel_count; ++channel)
   {
      const auto digits_begin = text.data() + 1 + channel * 2;
      auto channel_value = 0u;
      // invalid digits leave the channel at 0
      std::ignore = std::from_chars(digits_begin, digits_begin + 2, channel_value, 16);
      channels[channel] = static_cast<float>(channel_value) / colour_channel_maximum;
   }
   return channels;
}

/// \brief writes "#rrggbb", or "#rrggbbaa" when the colour is not opaque
std::string formatColor(const std::array<float, 4>& channels)
{
   const auto toByte = [](float channel) { return static_cast<uint32_t>(channel * colour_channel_maximum + 0.5f); };
   const auto rgb = std::format("#{:02x}{:02x}{:02x}", toByte(channels[0]), toByte(channels[1]), toByte(channels[2]));
   const auto alpha = toByte(channels[3]);
   return (alpha == static_cast<uint32_t>(colour_channel_maximum)) ? rgb : std::format("{}{:02x}", rgb, alpha);
}

/// \brief a field whose value may be left out: the checkbox sets it, unticked it shows the inherited value greyed out
template <typename Value, typename DrawEditor>
bool drawOptionalField(const char* id, std::optional<Value>& value, const Value& inherited, DrawEditor draw_editor)
{
   auto is_changed = false;
   ImGui::PushID(id);

   auto is_set = value.has_value();
   if (ImGui::Checkbox("##is_set", &is_set))
   {
      value = is_set ? std::optional<Value>{inherited} : std::nullopt;
      is_changed = true;
   }
   ImGui::SetItemTooltip("Unticked, the value is left out of the file and inherited");
   ImGui::SameLine();

   if (value.has_value())
   {
      is_changed |= draw_editor(*value);
   }
   else
   {
      ImGui::BeginDisabled();
      auto shown_value = inherited;
      std::ignore = draw_editor(shown_value);
      ImGui::EndDisabled();
   }

   ImGui::PopID();
   return is_changed;
}

void drawEasingPlot(const std::string& easing_name, float duration_s)
{
   const auto curve = Easing::fromName(easing_name);
   if (!curve.has_value())
   {
      drawHint(std::format("The game does not know the easing '{}' and keeps the inherited one.", easing_name));
      return;
   }

   std::array<float, easing_plot_sample_count> samples{};
   for (auto sample = 0u; sample < samples.size(); ++sample)
   {
      samples[sample] = Easing::apply(*curve, static_cast<float>(sample) / static_cast<float>(samples.size() - 1));
   }

   const auto overlay = std::format("{} over {} s", easing_name, duration_s);
   ImGui::PlotLines(
      "##easing",
      samples.data(),
      static_cast<int>(samples.size()),
      0,
      overlay.c_str(),
      0.0f,
      1.0f,
      {ImGui::GetContentRegionAvail().x, easing_plot_height}
   );
   drawHint("Progress of the transition (up) over its duration (right).");
}

std::string describeRule(const TransitionRule& rule)
{
   return std::format("{} > {}   {}", rule._from, rule._to, rule._style._effect.value_or(""));
}

}  // namespace

void MenuTransitionsPanel::draw()
{
   if (!_has_tried_loading)
   {
      _has_tried_loading = true;
      loadFile();
   }

   if (!_is_file_found)
   {
      drawEmptyState(Icon::next, "No Menu Transitions", "Start the bench from the game directory or the repository, then reload.");
      if (iconButton(Icon::refresh, "Reload"))
      {
         loadFile();
      }
      return;
   }

   drawToolbar();

   const auto list_panel_width = ImGui::GetContentRegionAvail().x * list_panel_width_ratio;

   ImGui::BeginChild("##entry_list", {list_panel_width, 0.0f}, ImGuiChildFlags_Borders);
   drawEntryList();
   ImGui::EndChild();

   ImGui::SameLine();

   ImGui::BeginChild("##entry_editor", {0.0f, 0.0f}, ImGuiChildFlags_Borders);
   drawEntryEditor();
   ImGui::EndChild();

   // popups are opened outside the toolbar so they share the id stack with their BeginPopupModal
   if (_is_discard_requested)
   {
      ImGui::OpenPopup(discard_popup_name);
      _is_discard_requested = false;
   }
   drawDiscardPopup();
}

void MenuTransitionsPanel::loadFile()
{
   const auto data_directory = findDataDirectory();
   _is_file_found = data_directory.has_value() && std::filesystem::exists(*data_directory / "config" / config_file_name);
   if (!_is_file_found)
   {
      return;
   }

   const auto path = *data_directory / "config" / config_file_name;
   const auto error = _document.load(path);
   if (error.has_value())
   {
      _status = StatusMessage::error(*error);
      return;
   }

   _selected_rule.reset();
   _status = StatusMessage::information(std::format("Loaded {} rules.", _document._rules.size()));
}

void MenuTransitionsPanel::saveFile()
{
   const auto error = _document.save();
   _status =
      error.has_value() ? StatusMessage::error(*error) : StatusMessage::success("Saved; a running development build picks it up at once.");
}

void MenuTransitionsPanel::drawToolbar()
{
   ImGui::BeginDisabled(!_document._is_modified);
   if (iconButton(Icon::save, "Save", ButtonRole::Primary))
   {
      saveFile();
   }
   ImGui::EndDisabled();

   ImGui::SameLine();
   if (iconButton(Icon::refresh, "Reload"))
   {
      if (_document._is_modified)
      {
         _is_discard_requested = true;
      }
      else
      {
         loadFile();
      }
   }

   ImGui::SameLine();
   const auto display_path = _document._path.string() + (_document._is_modified ? " *" : "");
   ImGui::AlignTextToFramePadding();
   ImGui::TextDisabled("%s", display_path.c_str());

   if (_status._kind != StatusMessage::Kind::None)
   {
      drawStatusMessage(_status);
   }
}

void MenuTransitionsPanel::drawEntryList()
{
   const auto buttons_height = ImGui::GetFrameHeightWithSpacing();
   ImGui::BeginChild("##list_scroll", {0.0f, ImGui::GetContentRegionAvail().y - buttons_height});

   if (ImGui::Selectable("Default", !_selected_rule.has_value()))
   {
      _selected_rule.reset();
   }

   ImGui::SeparatorText("Rules");

   for (auto rule_index = 0u; rule_index < _document._rules.size(); ++rule_index)
   {
      const auto& rule = _document._rules[rule_index];
      if (rule._follows_blank_line && (rule_index > 0))
      {
         ImGui::Spacing();
      }

      ImGui::PushID(static_cast<int>(rule_index));
      if (ImGui::Selectable(describeRule(rule).c_str(), _selected_rule == rule_index))
      {
         _selected_rule = rule_index;
      }
      ImGui::PopID();
   }

   ImGui::EndChild();

   drawRuleButtons();
}

void MenuTransitionsPanel::drawRuleButtons()
{
   auto& rules = _document._rules;

   if (iconButton(Icon::add, "Add"))
   {
      const auto insert_index = _selected_rule.has_value() ? (*_selected_rule + 1) : rules.size();
      rules.insert(rules.begin() + static_cast<std::ptrdiff_t>(insert_index), TransitionRule{});
      _selected_rule = insert_index;
      _document._is_modified = true;
   }

   ImGui::SameLine();
   ImGui::BeginDisabled(!_selected_rule.has_value());
   const auto remove_pressed = iconButton(Icon::remove, "Remove");
   ImGui::EndDisabled();
   if (remove_pressed)
   {
      rules.erase(rules.begin() + static_cast<std::ptrdiff_t>(*_selected_rule));
      _selected_rule = rules.empty() ? std::nullopt : std::optional{std::min(*_selected_rule, rules.size() - 1)};
      _document._is_modified = true;
   }

   ImGui::SameLine();
   ImGui::BeginDisabled(!_selected_rule.has_value() || (*_selected_rule == 0));
   const auto move_up_pressed = iconOnlyButton("move_up", Icon::move_up, "Move Up");
   ImGui::EndDisabled();
   if (move_up_pressed)
   {
      std::swap(rules[*_selected_rule], rules[*_selected_rule - 1]);
      --*_selected_rule;
      _document._is_modified = true;
   }

   ImGui::SameLine();
   ImGui::BeginDisabled(!_selected_rule.has_value() || (*_selected_rule + 1 >= rules.size()));
   const auto move_down_pressed = iconOnlyButton("move_down", Icon::move_down, "Move Down");
   ImGui::EndDisabled();
   if (move_down_pressed)
   {
      std::swap(rules[*_selected_rule], rules[*_selected_rule + 1]);
      ++*_selected_rule;
      _document._is_modified = true;
   }
}

void MenuTransitionsPanel::drawEntryEditor()
{
   const auto built_in = builtInStyle();

   if (!_selected_rule.has_value())
   {
      ImGui::SeparatorText("Default");
      drawHint("Used for every switch no rule matches. A value left out here is the game's built-in one.");
      drawStyleEditor(_document._default, built_in, true);
      return;
   }

   drawRuleEditor(_document._rules[*_selected_rule], *_selected_rule);
}

void MenuTransitionsPanel::drawRuleEditor(TransitionRule& rule, std::size_t rule_index)
{
   ImGui::SeparatorText("Screens");

   _document._is_modified |= drawNameCombo("From", rule._from, screen_names);
   _document._is_modified |= drawNameCombo("To", rule._to, screen_names);
   drawHint("The screen that goes and the screen that comes; * stands for any screen, none for no menu.");

   const auto earlier_rule = std::find_if(
      _document._rules.begin(),
      _document._rules.begin() + static_cast<std::ptrdiff_t>(rule_index),
      [&rule](const auto& other) { return (other._from == rule._from) && (other._to == rule._to); }
   );
   if (earlier_rule != _document._rules.begin() + static_cast<std::ptrdiff_t>(rule_index))
   {
      drawStatusMessage(StatusMessage::error("An earlier rule names the same screens, the game never uses this one."));
   }

   _document._is_modified |= ImGui::Checkbox("Empty line before the rule", &rule._follows_blank_line);
   ImGui::SetItemTooltip("Groups the rules in the file; the game ignores it");

   ImGui::SeparatorText("Transition");
   drawHint("Ticked values replace those of the default.");
   drawStyleEditor(rule._style, resolveStyle(_document._default, builtInStyle()), false);
}

void MenuTransitionsPanel::drawStyleEditor(TransitionStyle& style, const TransitionStyle& inherited, bool is_default)
{
   auto is_changed = false;

   is_changed |= drawOptionalField(
      "effect", style._effect, *inherited._effect, [](std::string& value) { return drawNameCombo("Effect", value, effect_names); }
   );
   is_changed |= drawOptionalField(
      "duration",
      style._duration_s,
      *inherited._duration_s,
      [](float& value) {
         return ImGui::DragFloat(
            "Duration (s)", &value, duration_drag_speed, 0.0f, maximum_duration_s, "%.2f", ImGuiSliderFlags_AlwaysClamp
         );
      }
   );
   is_changed |= drawOptionalField(
      "easing", style._easing, *inherited._easing, [](std::string& value) { return drawNameCombo("Easing", value, easing_names); }
   );

   const auto resolved = resolveStyle(style, inherited);
   const auto uses_direction = std::ranges::find(effects_with_direction, *resolved._effect) != effects_with_direction.end();
   if (is_default || uses_direction || style._direction.has_value())
   {
      is_changed |= drawOptionalField(
         "direction",
         style._direction,
         *inherited._direction,
         [](std::string& value) { return drawNameCombo("Direction", value, direction_names); }
      );
   }

   const auto uses_color = (*resolved._effect == effect_with_color);
   if (is_default || uses_color || style._color.has_value())
   {
      is_changed |= drawOptionalField(
         "color",
         style._color,
         *inherited._color,
         [](std::string& value)
         {
            auto channels = parseColor(value);
            if (!ImGui::ColorEdit4("Color", channels.data(), ImGuiColorEditFlags_AlphaPreviewHalf))
            {
               return false;
            }
            value = formatColor(channels);
            return true;
         }
      );
   }

   if (is_default)
   {
      drawHint("Direction is used by slide and wipe, color by fade_through_color.");
   }

   _document._is_modified |= is_changed;

   ImGui::SeparatorText("Easing");
   drawEasingPlot(*resolved._easing, *resolved._duration_s);
}

void MenuTransitionsPanel::drawDiscardPopup()
{
   if (!ImGui::BeginPopupModal(discard_popup_name, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
   {
      return;
   }

   ImGui::TextUnformatted("Reload the file and lose the unsaved changes?");

   if (iconButton(Icon::refresh, "Reload", ButtonRole::Primary))
   {
      loadFile();
      ImGui::CloseCurrentPopup();
   }

   ImGui::SameLine();
   if (iconButton(Icon::cancel, "Cancel"))
   {
      ImGui::CloseCurrentPopup();
   }

   ImGui::EndPopup();
}
