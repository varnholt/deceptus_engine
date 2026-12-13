#include "tmxchunk.h"

#include "tmxtools.h"

void TmxChunk::deserialize(tinyxml2::XMLElement* element, const std::shared_ptr<TmxParseData>& parse_data)
{
   TmxElement::deserialize(element, parse_data);

   _x_px = element->IntAttribute("x");
   _y_px = element->IntAttribute("y");
   _width_px = element->IntAttribute("width");
   _height_px = element->IntAttribute("height");
   _data.clear();

   const auto* csv = element->GetText();
   if (csv && _width_px > 0 && _height_px > 0)
   {
      if (auto tiles = TmxTools::parseTileCsv(csv, _width_px, _height_px))
      {
         _data = std::move(*tiles);
      }
   }
}
