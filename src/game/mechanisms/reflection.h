#pragma once

#include "framework/tools/sfmlshader.h"
#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/mechanisms/gamemechanism.h"

#include <SFML/Graphics.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

class ReflectionPicture;

/// \brief a flat reflecting surface of any outline. what it looks like is up to its shader, see
/// ReflectionPuddle and ReflectionGlass.
///
/// it is drawn after the lighting from the finished picture, so everything on the screen can show up in it, lights
/// included. what is outside the screen cannot be reflected, and only overlays such as the interaction hints
/// can be drawn over it.
class Reflection : public GameMechanism, public GameNode
{
public:
   /// \brief draws the surface onto the finished picture, in the overlay pass.
   /// \param target target that holds the lit picture.
   /// \param normal unused, there are no normals after the lighting.
   /// \param states render states that carry the level view on the vrsfml targets.
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal, const sf::RenderStates& states) override;

   /// \brief announces a new frame to the picture all surfaces share.
   void updateSpritePositions() override;

   [[nodiscard]] std::optional<sf::FloatRect> getBoundingBoxPx() override;

protected:
   /// \brief reads what all surfaces have in common: name, outline and whether it is enabled.
   /// \param data deserialization data with the tiled object, a rectangle or a polygon.
   /// \param shader_path fragment shader the surface is drawn with.
   /// \param tint color the reflection is multiplied with.
   /// \param default_strength opacity of the reflection from 0 to 1 when the object does not set "strength".
   Reflection(
      GameNode* parent,
      const GameDeserializeData& data,
      const std::string& shader_path,
      const sf::Color& tint,
      float default_strength
   );

   /// \brief sets the uniforms only this kind of surface has.
   /// \param shader shader the surface is about to be drawn with.
   /// \param view_rect_px part of the level that is on the screen, in pixels.
   virtual void setSurfaceUniforms(sfcompat::Shader& shader, const sf::FloatRect& view_rect_px) = 0;

   sf::FloatRect _rect;

private:
   std::shared_ptr<ReflectionPicture> _picture;
   std::vector<sf::Vector2f> _triangles_px;  //!< the outline cut into triangles, three points each
   sfcompat::Shader _shader;
   sf::Color _color;  //!< tint, and the strength as its alpha
};
