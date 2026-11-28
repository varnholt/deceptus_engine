#pragma once

// sfml
#include "SFML/Graphics.hpp"

// std
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <vector>

#include "constants.h"

struct TmxAnimation;
struct TmxLayer;
struct TmxTile;
struct TmxTileSet;

/// \brief drawable TMX tile layer with optional animated tiles and normal-map rendering.
class TileMap : public sf::Drawable, public sf::Transformable
{
public:
   TileMap() = default;

   /// \brief releases the vertex caches.
   ~TileMap() override;

   /// \brief loads tile geometry, textures, and animation metadata from TMX layer data.
   /// \param layer source TMX layer with tile indices and properties.
   /// \param tileSet TMX tileset referenced by \p layer.
   /// \param basePath base path used to resolve tileset textures.
   /// \return true when loading succeeded.
   virtual bool
   load(const std::shared_ptr<TmxLayer>& layer, const std::shared_ptr<TmxTileSet>& tileSet, const std::filesystem::path& basePath);

   /// \brief advances the tile animations and rebuilds the animated vertices when a frame changed.
   /// \param dt elapsed frame time.
   virtual void update(const sf::Time& dt);

   /// \brief draws color map and optional normal map to separate render targets.
   /// \param color color render target.
   /// \param normal normal render target.
   /// \param states render states forwarded to draw calls.
   virtual void draw(
      sf::RenderTarget& color,
      sf::RenderTarget& normal,
      sf::RenderStates states,
      const std::optional<sf::View>& normal_view,
      const std::vector<sf::FloatRect>& normal_clip_rects_px
   ) const;

   /// \brief draws this layer to a single render target.
   /// \param target render target.
   /// \param states render states forwarded to draw calls.
   void draw(sf::RenderTarget& target, sf::RenderStates states) const override;

   /// \brief renders the layer to an image file for debugging.
   /// \param output_path target png file path.
   /// \return true when the image was written successfully.
   bool dumpToPng(const std::filesystem::path& output_path) const;

   /// \brief returns z-order used for layer sorting.
   /// \return layer z index.
   int32_t getZ() const;

   /// \brief sets z-order used for layer sorting.
   /// \param z layer z index.
   void setZ(int32_t z);

   /// \brief reports whether the layer is currently visible.
   /// \return true when rendering is enabled.
   bool isVisible() const;

   /// \brief toggles layer visibility.
   /// \param visible true to draw the layer.
   void setVisible(bool visible);

   /// \brief reports whether this layer is rendered after the lighting pass.
   /// \return true when the layer uses post-lighting rendering.
   bool isPostLighting() const;

   /// \brief hides one tile at tile-grid coordinates.
   /// \param x x coordinate in pixels.
   /// \param y y coordinate in pixels.
   void hideTile(int32_t x, int32_t y);

   /// \brief a static tile that was taken out of the layer.
   struct RemovedTile
   {
      sf::Vector2f _top_left_px;  //!< where the tile was drawn
      sf::IntRect _texture_rect;  //!< the part of the tileset the tile showed
   };

   /// \brief removes the static tiles whose top left corner lies inside a rectangle.
   /// \param rect_px rectangle in pixels.
   /// \return the removed tiles.
   std::vector<RemovedTile> removeTiles(const sf::FloatRect& rect_px);

   /// \brief returns the tileset texture.
   /// \return tileset texture, may be null.
   const std::shared_ptr<sf::Texture>& getTextureMap() const;

   /// \brief returns the tileset normal map.
   /// \return tileset normal map, may be null.
   const std::shared_ptr<sf::Texture>& getNormalMap() const;

   /// \brief returns source TMX layer name.
   /// \return reference to layer name.
   const std::string& getLayerName() const;

protected:
   /// \brief draws static and animated vertex buffers near the player.
   /// \param target render target.
   /// \param states render states forwarded to draw calls.
   ///
   /// \brief submits the visible blocks of this layer as one batch.
   /// \param target render target.
   /// \param states render states for the batch.
   /// \param clip_rects_px blocks touching none of these are dropped; empty means keep everything.
   ///
   void drawVertices(sf::RenderTarget& target, sf::RenderStates states, const std::vector<sf::FloatRect>& clip_rects_px = {}) const;

private:
   /// \brief stores one tile quad as an animated tile entry.
   /// \param quad tile quad geometry and initial uv data.
   /// \param tx tile x index in tile coordinates.
   /// \param ty tile y index in tile coordinates.
   /// \param animation TMX animation description for this tile.
   void storeAnimation(const std::array<sf::Vertex, 4>& quad, int32_t tx, int32_t ty, const std::shared_ptr<TmxAnimation>& animation);

   /// \brief stores one tile quad inside the static block vertex cache.
   /// \param quad tile quad geometry and uv data.
   /// \param parallax_scale layer parallax factor used for block lookup.
   void storeStaticVertices(const std::array<sf::Vertex, 4>& quad, float parallax_scale);

   /// \brief returns the index of the tile animation playing a TMX animation, adding it on first use.
   /// \param animation TMX animation description.
   /// \return index into _tile_animations.
   size_t tileAnimationIndex(const std::shared_ptr<TmxAnimation>& animation);

   /// \brief advances every tile animation by one update.
   /// \param dt elapsed frame time.
   /// \return true when at least one animation moved to another frame.
   bool advanceTileAnimations(const sf::Time& dt);

   /// \brief rebuilds the animated vertices from the tiles within range of a block.
   /// \param player_block block the player is in.
   void rebuildAnimatedVertices(const std::array<int32_t, 2>& player_block);

   /// \brief one TMX animation of this layer. every tile that plays it shares its clock, so the frame is found
   /// once per update rather than once per tile, and all those tiles stay in phase.
   struct TileAnimation
   {
      std::vector<sf::Vector2u> _frame_tiles;  //!< column and row of each frame's tile in the tileset
      std::vector<float> _frame_ends_ms;       //!< time at which each frame ends, counted from the first frame's start
      float _duration_ms = 0.0f;
      float _elapsed_ms = 0.0f;
      size_t _current_frame = 0;
   };

   /// \brief one tile of the layer that plays a tile animation.
   struct AnimatedTile
   {
      int32_t _x_tl = 0;
      int32_t _y_tl = 0;
      size_t _animation_index = 0;
      std::array<sf::Vertex, 4> _vertices;
      bool _visible = true;
   };

   sf::Vector2u _tile_size_px;

   mutable std::map<int32_t, std::map<int32_t, sf::VertexArray>> _vertices_static_blocks;
   sf::VertexArray _vertices_animated;

   //!< every visible block plus the animated tiles of one draw, gathered so the lot goes out as a
   //!< single call. all of it shares one texture and one blend mode, and concatenating in draw
   //!< order keeps the result identical to drawing the blocks one by one
   mutable std::vector<sf::Vertex> _batched_vertices;

   std::shared_ptr<sf::Texture> _texture_map;
   std::shared_ptr<sf::Texture> _normal_map;

   std::vector<TileAnimation> _tile_animations;
   std::map<const TmxAnimation*, size_t> _tile_animation_indices;
   std::vector<AnimatedTile> _animated_tiles;

   //!< the animated vertices only need rebuilding when a frame changes, the player enters another block or a
   //!< tile gets hidden
   std::optional<std::array<int32_t, 2>> _animated_vertices_block;
   bool _animated_vertices_outdated = true;

   int32_t _z_index = 0;
   bool _visible = true;
   bool _post_lighting = false;  //!< when true, layer is rendered after the lighting pass
   std::string _layer_name;
   std::string _tileset_name;
   std::optional<sf::BlendMode> _blend_mode;
};
