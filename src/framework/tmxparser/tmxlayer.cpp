#include "tmxlayer.h"

#include "framework/tools/log.h"
#include "tmxchunk.h"
#include "tmxproperties.h"
#include "tmxtools.h"

#include <algorithm>
#include <limits>
#include <string_view>

TmxLayer::TmxLayer()
{
   _type = TmxElement::Type::TypeLayer;
}

void TmxLayer::deserialize(tinyxml2::XMLElement* element, const std::shared_ptr<TmxParseData>& parse_data)
{
   TmxElement::deserialize(element, parse_data);

   _opacity = element->FloatAttribute("opacity", 1.0f);
   _visible = element->BoolAttribute("visible", true);
   _position_x_px = element->IntAttribute("offsetx", 0);
   _position_y_px = element->IntAttribute("offsety", 0);
   _width_tl = _height_tl = 0;
   _offset_x_px = _offset_y_px = 0;
   _data.clear();
   _properties.reset();

   if (auto* properties = element->FirstChildElement("properties"))
   {
      _properties = std::make_shared<TmxProperties>();
      _properties->deserialize(properties, parse_data);
   }

   auto* data = element->FirstChildElement("data");
   if (!data || !data->Attribute("encoding", "csv") || data->Attribute("compression"))
   {
      Log::Error() << "TMX layer '" << _name << "' requires uncompressed CSV tile data";
      return;
   }

   auto* chunk_element = data->FirstChildElement("chunk");
   if (!chunk_element)
   {
      const auto width = element->IntAttribute("width");
      const auto height = element->IntAttribute("height");
      const auto* text = data->GetText();
      if (width >= 0 && height >= 0 && static_cast<uint64_t>(width) * height <= std::numeric_limits<uint32_t>::max())
      {
         if (auto tiles = TmxTools::parseTileCsv(text ? std::string_view{text} : std::string_view{}, width, height))
         {
            _width_tl = width;
            _height_tl = height;
            _data = std::move(*tiles);
            return;
         }
      }

      Log::Error() << "Invalid CSV tile data in TMX layer '" << _name << "' (" << width << "x" << height << ")";
      return;
   }

   std::vector<TmxChunk> chunks;
   int64_t x_min = std::numeric_limits<int32_t>::max();
   int64_t y_min = std::numeric_limits<int32_t>::max();
   int64_t x_end = std::numeric_limits<int32_t>::min();
   int64_t y_end = std::numeric_limits<int32_t>::min();
   for (; chunk_element; chunk_element = chunk_element->NextSiblingElement("chunk"))
   {
      auto& chunk = chunks.emplace_back();
      chunk.deserialize(chunk_element, parse_data);
      if (chunk._data.empty())
      {
         Log::Error() << "Invalid CSV tile data in TMX layer '" << _name << "' at chunk (" << chunk._x_px << ", " << chunk._y_px << ")";
         return;
      }

      x_min = std::min<int64_t>(x_min, chunk._x_px);
      y_min = std::min<int64_t>(y_min, chunk._y_px);
      x_end = std::max(x_end, static_cast<int64_t>(chunk._x_px) + chunk._width_px);
      y_end = std::max(y_end, static_cast<int64_t>(chunk._y_px) + chunk._height_px);
   }

   const auto width = x_end - x_min;
   const auto height = y_end - y_min;
   if (width > std::numeric_limits<uint32_t>::max() / height)
   {
      Log::Error() << "Chunk bounds exceed the tile grid limit in TMX layer '" << _name << "'";
      return;
   }

   _width_tl = static_cast<uint32_t>(width);
   _height_tl = static_cast<uint32_t>(height);
   _offset_x_px = static_cast<int32_t>(x_min);
   _offset_y_px = static_cast<int32_t>(y_min);
   _data.resize(_width_tl * _height_tl);
   for (const auto& chunk : chunks)
   {
      const auto x = chunk._x_px - x_min;
      const auto y = chunk._y_px - y_min;
      for (int64_t row = 0; row < chunk._height_px; ++row)
      {
         std::copy_n(chunk._data.begin() + row * chunk._width_px, chunk._width_px, _data.begin() + (y + row) * width + x);
      }
   }
}
