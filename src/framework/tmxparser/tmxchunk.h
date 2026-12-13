#pragma once

#include "tmxelement.h"

///
/// \brief Represents one infinite-map TMX data chunk.
///
struct TmxChunk : TmxElement
{
   ///
   /// \brief Constructs an empty chunk.
   ///
   TmxChunk() = default;

   ///
   /// \brief Parses chunk bounds and CSV tile data.
   /// \param element XML element for `<chunk>`.
   /// \param parse_data Shared TMX parse context.
   ///
   void deserialize(tinyxml2::XMLElement* element, const std::shared_ptr<TmxParseData>& parse_data) override;
   int32_t _x_px = 0;
   int32_t _y_px = 0;
   int32_t _width_px = 0;
   int32_t _height_px = 0;
   std::vector<int32_t> _data;
};
