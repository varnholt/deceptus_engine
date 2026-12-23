#include "framesequence.h"

#include "shaderdocument.h"

#include <algorithm>
#include <format>
#include <memory>

namespace
{
constexpr auto gap_px = 8u;
const sf::Color gap_color{255, 0, 255};

const Waterfall* findWaterfall(const RoomScene& scene, const std::string& id)
{
   const auto& waterfalls = scene.waterfalls();
   if (id.empty())
   {
      return &waterfalls.front();
   }

   const auto waterfall = std::ranges::find(waterfalls, id, &Waterfall::_id);
   return (waterfall != waterfalls.end()) ? &*waterfall : nullptr;
}
}  // namespace

std::expected<void, std::string> writeFrameSequence(const RoomScene& scene, const FrameSequenceSettings& settings)
{
   const auto* waterfall = findWaterfall(scene, settings._waterfall_id);
   if (waterfall == nullptr)
   {
      return std::unexpected("there is no waterfall with the id " + settings._waterfall_id);
   }

   std::vector<std::unique_ptr<ShaderDocument>> documents;
   for (const auto& path : settings._shader_paths)
   {
      documents.push_back(std::make_unique<ShaderDocument>(path));
      const auto& compiler_output = documents.back()->shader().compilerOutput();
      if (!compiler_output.empty())
      {
         return std::unexpected(path.string() + ": " + compiler_output);
      }
   }

   const auto pane_size = settings._area_size * settings._zoom;
   const auto pane_count = static_cast<uint32_t>(documents.size());
   sf::RenderTexture pane(pane_size);
   pane.setView(sf::View{waterfall->_rect.getCenter(), sf::Vector2f{settings._area_size}});

   std::filesystem::create_directories(settings._output_directory);
   for (auto frame_index = 0u; frame_index < settings._frame_count; frame_index++)
   {
      const auto time_s = settings._start_time_s + (static_cast<float>(frame_index) / settings._frames_per_second);
      sf::Image image({(pane_count * (pane_size.x + gap_px)) - gap_px, pane_size.y}, gap_color);

      for (auto pane_index = 0u; pane_index < pane_count; pane_index++)
      {
         pane.clear();
         scene.draw(pane, documents[pane_index]->shader(), time_s, settings._top_animation_shown);
         pane.display();
         if (!image.copy(pane.getTexture().copyToImage(), {pane_index * (pane_size.x + gap_px), 0}))
         {
            return std::unexpected("unable to combine the images of the shaders");
         }
      }

      const auto image_path = settings._output_directory / std::format("frame_{:04}.png", frame_index);
      if (!image.saveToFile(image_path))
      {
         return std::unexpected("unable to write " + image_path.string());
      }
   }

   return {};
}
