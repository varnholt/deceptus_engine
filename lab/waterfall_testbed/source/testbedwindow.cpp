#include "testbedwindow.h"

#include "roomscene.h"
#include "shaderdocument.h"
#include "shaderparameters.h"
#include "theme.h"

#include <SFML/Graphics.hpp>

#include "imgui-SFML.h"
#include "imgui.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace
{
constexpr auto initial_window_size = sf::Vector2u{1720, 980};
constexpr auto game_shader_path = "data/shaders/waterfall.frag";
constexpr auto variant_directory = "lab/waterfall_testbed/shaders";
constexpr auto initially_edited_shader = "waterfall_foam";
constexpr auto step_s = 1.0f / 60.0f;
constexpr auto file_poll_interval_s = 0.25f;
constexpr auto min_zoom = 1;
constexpr auto max_zoom = 16;
constexpr auto min_grid_zoom = 4;  //!< the pixel grid would cover the picture below this zoom
constexpr auto max_speed = 2.0f;
constexpr auto unlimited_drag_speed = 0.01f;
constexpr auto grid_color = IM_COL32(255, 255, 255, 40);

/// \brief one shader of the list with the picture it is shown in
struct ShaderPane
{
   std::unique_ptr<ShaderDocument> _document;
   std::unique_ptr<sf::RenderTexture> _picture;  //!< exactly as large as the pane, so nothing is scaled
   bool _shown = false;
   bool _top_animation_shown = false;  //!< the level draws the top of the water, otherwise the shader does
};

int resizeTextCallback(ImGuiInputTextCallbackData* data)
{
   if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
   {
      auto* text = static_cast<std::string*>(data->UserData);
      text->resize(static_cast<std::size_t>(data->BufTextLen));
      data->Buf = text->data();
   }
   return 0;
}

class Testbed
{
public:
   explicit Testbed(const RoomScene& scene) : _scene(scene)
   {
      openShaders();
      centerOnWaterfall();
   }

   void update(float elapsed_s)
   {
      if (!_paused)
      {
         _time_s += elapsed_s * _speed;
      }

      _time_since_poll_s += elapsed_s;
      if (_time_since_poll_s >= file_poll_interval_s)
      {
         _time_since_poll_s = 0.0f;
         std::ranges::for_each(_panes, [](ShaderPane& pane) { pane._document->pollFile(); });
      }
   }

   void draw()
   {
      const auto* viewport = ImGui::GetMainViewport();
      ImGui::SetNextWindowPos(viewport->WorkPos);
      ImGui::SetNextWindowSize(viewport->WorkSize);
      ImGui::Begin("testbed", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus);

      drawToolbar();

      if (ImGui::BeginTable("layout", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV))
      {
         ImGui::TableSetupColumn("pictures", ImGuiTableColumnFlags_WidthStretch, 0.62f);
         ImGui::TableSetupColumn("editor", ImGuiTableColumnFlags_WidthStretch, 0.38f);
         ImGui::TableNextColumn();
         drawPictures();
         ImGui::TableNextColumn();
         drawEditor();
         ImGui::EndTable();
      }

      ImGui::End();
   }

private:
   void openShaders()
   {
      addPane(game_shader_path);
      _panes.back()._top_animation_shown = true;

      std::vector<std::filesystem::path> variant_paths;
      for (const auto& entry : std::filesystem::directory_iterator(variant_directory))
      {
         if (entry.path().extension() == ".frag")
         {
            variant_paths.push_back(entry.path());
         }
      }
      std::ranges::sort(variant_paths);
      std::ranges::for_each(variant_paths, [this](const auto& path) { addPane(path); });

      const auto edited_pane =
         std::ranges::find(_panes, initially_edited_shader, [](const ShaderPane& pane) { return pane._document->path().stem().string(); });
      _edited_pane = (edited_pane != _panes.end()) ? static_cast<std::size_t>(edited_pane - _panes.begin()) : 0;
   }

   void addPane(const std::filesystem::path& path)
   {
      ShaderPane pane;
      pane._document = std::make_unique<ShaderDocument>(path);
      pane._picture = std::make_unique<sf::RenderTexture>();
      pane._shown = true;
      _panes.push_back(std::move(pane));
   }

   void centerOnWaterfall()
   {
      _view_center = _scene.waterfalls()[_waterfall_index]._rect.getCenter();
   }

   static std::string waterfallLabel(const Waterfall& waterfall)
   {
      return std::format(
         "{} ({:.0f} x {:.0f} at {:.0f}, {:.0f})",
         waterfall._id,
         waterfall._rect.size.x,
         waterfall._rect.size.y,
         waterfall._rect.position.x,
         waterfall._rect.position.y
      );
   }

   void drawToolbar()
   {
      const auto& waterfalls = _scene.waterfalls();

      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted("Waterfall");
      ImGui::SameLine();
      ImGui::SetNextItemWidth(290.0f);
      if (ImGui::BeginCombo("##waterfall", waterfallLabel(waterfalls[_waterfall_index]).c_str(), ImGuiComboFlags_HeightLargest))
      {
         for (auto index = 0uz; index < waterfalls.size(); index++)
         {
            if (ImGui::Selectable(waterfallLabel(waterfalls[index]).c_str(), index == _waterfall_index))
            {
               _waterfall_index = index;
               centerOnWaterfall();
            }
         }
         ImGui::EndCombo();
      }

      ImGui::SameLine();
      if (ImGui::Button("Center"))
      {
         centerOnWaterfall();
      }
      ImGui::SameLine();
      ImGui::SetNextItemWidth(130.0f);
      ImGui::SliderInt("Zoom", &_zoom, min_zoom, max_zoom, "%dx", ImGuiSliderFlags_AlwaysClamp);
      ImGui::SameLine();
      ImGui::Checkbox("Pixel grid", &_grid_shown);

      ImGui::SameLine();
      if (ImGui::Button(_paused ? "Play" : "Pause"))
      {
         _paused = !_paused;
      }
      ImGui::SameLine();
      if (ImGui::Button("Step"))
      {
         _paused = true;
         _time_s += step_s;
      }
      ImGui::SameLine();
      ImGui::SetNextItemWidth(120.0f);
      ImGui::SliderFloat("Speed", &_speed, 0.0f, max_speed, "%.2f", ImGuiSliderFlags_AlwaysClamp);
      ImGui::SameLine();
      ImGui::SetNextItemWidth(120.0f);
      ImGui::SliderFloat("Brightness", &_brightness, 0.1f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
      ImGui::SetItemTooltip("Darkens the picture like an unlit corner of the room");
   }

   void drawPictures()
   {
      const auto shown_count = std::max<std::ptrdiff_t>(1, std::ranges::count(_panes, true, &ShaderPane::_shown));

      for (auto& pane : _panes)
      {
         ImGui::PushID(&pane);
         ImGui::Checkbox(pane._document->path().stem().string().c_str(), &pane._shown);
         ImGui::PopID();
         ImGui::SameLine();
      }
      ImGui::NewLine();

      const auto available = ImGui::GetContentRegionAvail();
      const auto spacing = ImGui::GetStyle().ItemSpacing.x;
      const auto pane_width = (available.x - (spacing * static_cast<float>(shown_count - 1))) / static_cast<float>(shown_count);

      auto is_first = true;
      for (auto& pane : _panes)
      {
         if (!pane._shown)
         {
            continue;
         }
         if (!is_first)
         {
            ImGui::SameLine();
         }
         is_first = false;
         drawPicture(pane, {pane_width, available.y});
      }
   }

   void drawPicture(ShaderPane& pane, const ImVec2& available)
   {
      ImGui::BeginGroup();
      ImGui::PushID(&pane);
      ImGui::AlignTextToFramePadding();
      ImGui::TextDisabled("%s", pane._document->path().stem().string().c_str());
      ImGui::SameLine();
      ImGui::Checkbox("Top animation", &pane._top_animation_shown);
      ImGui::SetItemTooltip("On: the level's animated tiles cover the top. Off: the shader's water starts at the pipe");
      ImGui::PopID();

      const auto available_height = available.y - ImGui::GetFrameHeightWithSpacing();
      const auto zoom = static_cast<uint32_t>(_zoom);

      // the picture covers whole level pixels and is shown without scaling, otherwise some pixels
      // would look wider than others because of the testbed and not because of the shader
      const sf::Vector2u area_size{
         std::max(1u, static_cast<uint32_t>(std::max(1.0f, available.x)) / zoom),
         std::max(1u, static_cast<uint32_t>(std::max(1.0f, available_height)) / zoom)
      };
      const auto picture_size = area_size * zoom;
      if ((pane._picture->getSize() != picture_size) && !pane._picture->resize(picture_size))
      {
         ImGui::EndGroup();
         return;
      }

      const sf::Vector2f top_left{
         std::floor(_view_center.x - (static_cast<float>(area_size.x) * 0.5f)),
         std::floor(_view_center.y - (static_cast<float>(area_size.y) * 0.5f))
      };
      pane._picture->setView(sf::View{sf::FloatRect{top_left, sf::Vector2f{area_size}}});
      pane._picture->clear();
      _scene.draw(*pane._picture, pane._document->shader(), _time_s, pane._top_animation_shown);
      darken(*pane._picture, {top_left, sf::Vector2f{area_size}});
      pane._picture->display();

      const auto cursor = ImGui::GetCursorScreenPos();
      const ImVec2 position{std::floor(cursor.x), std::floor(cursor.y)};
      ImGui::SetCursorScreenPos(position);
      ImGui::Image(*pane._picture, sf::Vector2f{picture_size});
      handlePictureInput();

      if (_grid_shown && (_zoom >= min_grid_zoom))
      {
         drawGrid(position, picture_size);
      }
      ImGui::EndGroup();
   }

   void darken(sf::RenderTarget& target, const sf::FloatRect& area) const
   {
      const auto level = static_cast<uint8_t>(std::lround(_brightness * 255.0f));
      sf::RectangleShape shade{area.size};
      shade.setPosition(area.position);
      shade.setFillColor({level, level, level});
      target.draw(shade, sf::BlendMultiply);
   }

   void handlePictureInput()
   {
      if (!ImGui::IsItemHovered())
      {
         return;
      }

      const auto& io = ImGui::GetIO();
      if (io.MouseWheel != 0.0f)
      {
         _zoom = std::clamp(_zoom + ((io.MouseWheel > 0.0f) ? 1 : -1), min_zoom, max_zoom);
      }
      if (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f))
      {
         _view_center -= sf::Vector2f{io.MouseDelta.x, io.MouseDelta.y} / static_cast<float>(_zoom);
      }
   }

   void drawGrid(const ImVec2& position, const sf::Vector2u& picture_size) const
   {
      auto* draw_list = ImGui::GetWindowDrawList();
      const auto right = position.x + static_cast<float>(picture_size.x);
      const auto bottom = position.y + static_cast<float>(picture_size.y);
      for (auto x = position.x; x <= right; x += static_cast<float>(_zoom))
      {
         draw_list->AddLine({x, position.y}, {x, bottom}, grid_color);
      }
      for (auto y = position.y; y <= bottom; y += static_cast<float>(_zoom))
      {
         draw_list->AddLine({position.x, y}, {right, y}, grid_color);
      }
   }

   void drawEditor()
   {
      auto& document = *_panes[_edited_pane]._document;

      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted("Edit");
      ImGui::SameLine();
      ImGui::SetNextItemWidth(-1.0f);
      if (ImGui::BeginCombo("##edited", document.path().generic_string().c_str()))
      {
         for (auto index = 0uz; index < _panes.size(); index++)
         {
            if (ImGui::Selectable(_panes[index]._document->path().generic_string().c_str(), index == _edited_pane))
            {
               _edited_pane = index;
            }
         }
         ImGui::EndCombo();
      }

      drawFileButtons(document);
      drawParameters(document);
      drawText(document);
   }

   void drawFileButtons(ShaderDocument& document)
   {
      const auto save_requested = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S);

      ImGui::BeginDisabled(!document.hasUnsavedChanges());
      const auto save_clicked = ImGui::Button("Save");
      ImGui::SameLine();
      const auto revert_clicked = ImGui::Button("Revert");
      ImGui::EndDisabled();

      ImGui::SameLine();
      if (ImGui::Button("Save as new variant..."))
      {
         ImGui::OpenPopup("new variant");
      }
      drawNewVariantPopup();

      if (save_clicked || (save_requested && document.hasUnsavedChanges()))
      {
         _save_failed = !document.save();
      }
      if (revert_clicked)
      {
         document.reload();
      }

      if (_save_failed)
      {
         ImGui::TextColored(errorTextColour(), "The file could not be written.");
      }
      if (document.hasConflict())
      {
         ImGui::TextColored(warningTextColour(), "The file was changed outside. Save keeps your text, Revert takes the file.");
      }
   }

   void drawNewVariantPopup()
   {
      if (!ImGui::BeginPopup("new variant"))
      {
         return;
      }

      ImGui::InputText("Name", _variant_name.data(), _variant_name.size());
      const auto path = std::filesystem::path{variant_directory} / (std::string{_variant_name.data()} + ".frag");
      const auto is_usable = (_variant_name.front() != '\0') && !std::filesystem::exists(path);

      ImGui::BeginDisabled(!is_usable);
      if (ImGui::Button("Create"))
      {
         createVariant(path);
         ImGui::CloseCurrentPopup();
      }
      ImGui::EndDisabled();
      ImGui::EndPopup();
   }

   void createVariant(const std::filesystem::path& path)
   {
      const auto text = _panes[_edited_pane]._document->text();
      addPane(path);
      _edited_pane = _panes.size() - 1;

      auto& document = *_panes.back()._document;
      document.setText(text);
      _save_failed = !document.save();
   }

   static void drawParameters(ShaderDocument& document)
   {
      if (!ImGui::CollapsingHeader("Settings", ImGuiTreeNodeFlags_DefaultOpen))
      {
         return;
      }

      const auto parameters = findShaderParameters(document.text());
      const auto row_count = std::min<float>(static_cast<float>(parameters.size()), 11.0f);
      const auto padding = ImGui::GetStyle().WindowPadding.y * 2.0f;
      ImGui::BeginChild("settings", {0.0f, (row_count * ImGui::GetFrameHeightWithSpacing()) + padding}, ImGuiChildFlags_Borders);
      ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
      for (auto parameter : parameters)
      {
         if (drawParameter(parameter))
         {
            document.setText(replaceParameterValue(document.text(), parameter));
         }
         if (!parameter._comment.empty())
         {
            ImGui::SetItemTooltip("%s", parameter._comment.c_str());
         }
      }
      ImGui::PopItemWidth();
      ImGui::EndChild();
   }

   static bool drawParameter(ShaderParameter& parameter)
   {
      const auto* name = parameter._name.c_str();
      const auto is_color = (parameter._component_count >= 3) && parameter._name.contains("col");
      if (is_color)
      {
         return (parameter._component_count == 3) ? ImGui::ColorEdit3(name, parameter._values.data())
                                                  : ImGui::ColorEdit4(name, parameter._values.data());
      }

      const auto component_count = static_cast<int>(parameter._component_count);
      if (parameter._minimum < parameter._maximum)
      {
         return ImGui::SliderScalarN(
            name, ImGuiDataType_Float, parameter._values.data(), component_count, &parameter._minimum, &parameter._maximum, "%.4f"
         );
      }
      return ImGui::DragScalarN(
         name, ImGuiDataType_Float, parameter._values.data(), component_count, unlimited_drag_speed, nullptr, nullptr, "%.4f"
      );
   }

   static void drawText(ShaderDocument& document)
   {
      const auto& compiler_output = document.shader().compilerOutput();
      const auto output_height = compiler_output.empty() ? 0.0f : 130.0f;

      auto text = document.text();
      ImGui::PushFont(toolFonts()._code);
      const auto edited = ImGui::InputTextMultiline(
         ("##" + document.path().string()).c_str(),
         text.data(),
         text.capacity() + 1,
         {-1.0f, ImGui::GetContentRegionAvail().y - output_height},
         ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_CallbackResize,
         resizeTextCallback,
         &text
      );
      if (!compiler_output.empty())
      {
         ImGui::PushStyleColor(ImGuiCol_Text, errorTextColour());
         ImGui::BeginChild("compiler output");
         ImGui::TextWrapped("%s", compiler_output.c_str());
         ImGui::EndChild();
         ImGui::PopStyleColor();
      }
      ImGui::PopFont();

      if (edited)
      {
         document.setText(text);
      }
   }

   const RoomScene& _scene;
   std::vector<ShaderPane> _panes;
   std::size_t _edited_pane = 0;
   std::size_t _waterfall_index = 0;
   sf::Vector2f _view_center;  //!< middle of all pictures, in level pixels
   int _zoom = 4;              //!< screen pixels per level pixel; the game shows 3 on a full hd display
   float _time_s = 0.0f;
   float _time_since_poll_s = 0.0f;
   float _speed = 1.0f;
   float _brightness = 1.0f;
   bool _paused = false;
   bool _grid_shown = false;
   bool _save_failed = false;
   std::array<char, 64> _variant_name{};
};
}  // namespace

namespace
{
/// \brief tells imgui when the window gains or loses the keyboard focus
///
/// imgui ignores all input while it believes the window has no focus. sfml drops the message about the
/// focus a window gets while it is being created, so relying on its events can leave the tool dead.
class FocusTracker
{
public:
   void update(const sf::Window& window)
   {
      const auto has_focus = window.hasFocus();
      if (has_focus == _had_focus)
      {
         return;
      }

      _had_focus = has_focus;
      ImGui::SFML::ProcessEvent(window, has_focus ? sf::Event{sf::Event::FocusGained{}} : sf::Event{sf::Event::FocusLost{}});
   }

private:
   std::optional<bool> _had_focus;  //!< empty before the first update
};
}  // namespace

bool runTestbedWindow(const RoomScene& scene)
{
   sf::RenderWindow window(sf::VideoMode(initial_window_size), "Waterfall testbed");
   window.setVerticalSyncEnabled(true);
   if (!ImGui::SFML::Init(window, false))
   {
      return false;
   }

   ImGui::GetIO().IniFilename = nullptr;
   applyToolStyle(true);
   loadToolFonts();
   if (!ImGui::SFML::UpdateFontTexture())
   {
      return false;
   }

   Testbed testbed(scene);
   FocusTracker focus_tracker;
   sf::Clock frame_clock;
   while (window.isOpen())
   {
      focus_tracker.update(window);
      while (const auto event = window.pollEvent())
      {
         ImGui::SFML::ProcessEvent(window, *event);
         if (event->is<sf::Event::Closed>())
         {
            window.close();
         }
      }

      const auto elapsed = frame_clock.restart();
      ImGui::SFML::Update(window, elapsed);
      testbed.update(elapsed.asSeconds());
      testbed.draw();

      window.clear();
      ImGui::SFML::Render(window);
      window.display();
   }

   ImGui::SFML::Shutdown();
   return true;
}
