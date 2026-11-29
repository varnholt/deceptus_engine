
#ifndef BLOCKINGRECT_H
#define BLOCKINGRECT_H

#include <vector>

#include "game/effects/texturecollapse.h"
#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/level/tilemap.h"
#include "game/mechanisms/gamemechanism.h"

/// \brief represents a static solid rectangle that blocks movement and optionally renders custom textures.
class BlockingRect : public GameMechanism, public GameNode
{
public:
   /// \brief creates a blocking rectangle node.
   /// \param parent parent node in the scene graph.
   BlockingRect(GameNode* parent = nullptr);

   /// \brief returns the mechanism type identifier.
   /// \return non-owning string view with value "BlockingRect".
   std::string_view objectName() const override;

   /// \brief initializes rectangle geometry, optional textures, and a static box2d collider from tmx data.
   /// \param data deserialize context containing object properties and physics world.
   void setup(const GameDeserializeData& data);

   /// \brief draws the configured texture and normal map when the rectangle is enabled.
   /// \param target color render target.
   /// \param normal normal-map render target.
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal) override;

   /// \brief draws the configured texture and normal map with explicit render states (used in WASM to carry the level view).
   /// \param target color render target.
   /// \param normal normal-map render target.
   /// \param states render states to apply.
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal, const sf::RenderStates& states) override;
   using GameMechanism::draw;

   /// \brief updates runtime logic.
   /// \param dt elapsed frame time.
   void update(const sf::Time& dt) override;

   /// \brief enables or disables the underlying box2d body.
   /// \param enabled true to keep the blocker collidable.
   void setEnabled(bool enabled) override;

   /// \brief returns the blocking rectangle in pixel coordinates.
   /// \return rectangle bounds used for culling and overlap checks.
   std::optional<sf::FloatRect> getBoundingBoxPx() override;

   /// \brief returns the configured pixel rectangle.
   /// \return rectangle occupied by this blocking mechanism.
   const sf::FloatRect& getPixelRect() const;

   /// \brief picks the tile layers named in collapse_layers; their tiles inside the rectangle fall away when it is disabled.
   /// \param tile_maps all tile layers of the level.
   void setTileMaps(const std::vector<std::shared_ptr<TileMap>>& tile_maps);

private:
   /// \brief takes the tiles inside the rectangle out of the collapse layers.
   /// \return the fragments the removed tiles break into.
   std::vector<TextureCollapse::Fragment> removeCollapseTiles();

   // rendering
   std::shared_ptr<sf::Texture> _texture_map;
   std::shared_ptr<sf::Texture> _normal_map;
   std::unique_ptr<sf::Sprite> _sprite;
   sf::FloatRect _rectangle;
   float _texture_offset_y_px{0.0f};  //!< draws the texture above the rectangle, e.g. for grass that sticks out of the ground

   // collapsing
   bool _casts_shadow{true};                                   //!< a barrier under water must not block the light
   bool _collapse_when_disabled{false};                        //!< disabling the rectangle once it has been seen lets its texture fall away
   bool _drawn{false};                                         //!< whether the rectangle has been drawn at least once
   TextureCollapse _collapse;                                  //!< the pieces the texture breaks into once the rectangle is disabled
   std::vector<std::string> _collapse_layer_names;             //!< tile layers whose tiles inside the rectangle collapse
   std::vector<std::shared_ptr<TileMap>> _collapse_tile_maps;  //!< the tile layers named in _collapse_layer_names
   float _collapse_extend_up_px{0.0f};  //!< collapse tiles above the rectangle as well, e.g. grass that sticks out of the ground

   // physics
   b2Body* _body = nullptr;
   b2Vec2 _position_b2d;
   sf::Vector2f _position_sfml;
   b2PolygonShape _shape_bounds;
};

#endif  // BLOCKINGRECT_H
