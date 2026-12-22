#pragma once

#include "waterfallshader.h"

#include <SFML/Graphics.hpp>

#include <cstdint>
#include <expected>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct TmxImageLayer;
struct TmxLayer;
struct TmxObjectGroup;
struct TmxTileSet;

/// \brief the artwork of a level around its waterfalls, drawn in the game's depth order
///
/// tile layers, their animations, plain image layers and the waterfalls are drawn. lights, parallax
/// layers, the player and the layers the game cuts out with a stencil are left out.
class RoomScene
{
public:
   /// \brief loads a level and the textures its layers use
   /// \param level_path tmx file, relative to the repository's root
   /// \return the scene, or a message saying what is missing
   [[nodiscard]] static std::expected<RoomScene, std::string> load(const std::string& level_path);

   //! every waterfall of the level, ordered by its position from left to right
   [[nodiscard]] const std::vector<Waterfall>& waterfalls() const;

   /// \brief draws the part of the level the target's view shows
   /// \param shader draws every waterfall in view
   /// \param time_s time the tile animations and the shader are drawn at
   /// \param top_animation_shown true draws the animated tiles the level lays over the top of each waterfall;
   ///                            false leaves them out and lets the shader's water start at the pipe instead
   void draw(sf::RenderTarget& target, WaterfallShader& shader, float time_s, bool top_animation_shown) const;

private:
   struct TileSetTexture
   {
      std::shared_ptr<TmxTileSet> _tile_set;
      std::shared_ptr<sf::Texture> _texture;
   };

   struct ImageLayer
   {
      std::shared_ptr<TmxImageLayer> _layer;
      std::shared_ptr<sf::Texture> _texture;
      int32_t _z = 0;
   };

   std::expected<void, std::string> addTileSet(const std::shared_ptr<TmxTileSet>& tile_set);
   std::expected<void, std::string> addImageLayer(const std::shared_ptr<TmxImageLayer>& layer, const std::string& level_directory);
   void addTileLayer(const std::shared_ptr<TmxLayer>& layer);
   void addWaterfalls(const TmxObjectGroup& object_group);
   void findPipes();

   void drawTileLayer(sf::RenderTarget& target, const TmxLayer& layer, float time_s) const;
   void drawImageLayer(sf::RenderTarget& target, const ImageLayer& image_layer) const;

   std::map<int32_t, TileSetTexture> _tile_sets;  //!< keyed by the first tile id of each tileset
   std::vector<std::shared_ptr<TmxLayer>> _tile_layers;
   std::vector<ImageLayer> _image_layers;
   std::vector<Waterfall> _waterfalls;
   std::shared_ptr<sf::Texture> _noise_texture;  //!< the texture the level assigns to its waterfalls
};
