#pragma once

#include "framework/tools/sfmlshader.h"
#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/mechanisms/gamemechanism.h"

#include <SFML/Graphics.hpp>

#include <optional>
#include <string>
#include <vector>

class ReflectionPicture;

/// \brief a flat reflecting surface of any outline. what it looks like is up to its shader, see Puddle and GlassSurface.
///
/// it is drawn after the lighting from the finished picture, so everything on the screen can show up in it, lights
/// included. what is outside the screen cannot be reflected, and nothing in the level can be drawn over it.
class Reflection : public GameMechanism, public GameNode
{
public:
   /// \brief draws the surface onto the finished picture.
   ///
   /// not one of the mechanism's regular draw calls, as those happen while the picture is still being made.
   /// \param target target that holds the lit picture.
   /// \param picture copy of the picture to reflect.
   /// \param view view the picture was drawn with.
   void drawReflection(sf::RenderTarget& target, const ReflectionPicture& picture, const sf::View& view);

   /// \brief checks whether any part of the surface can be seen.
   /// \param view view of the level.
   [[nodiscard]] bool isOnScreen(const sf::View& view) const;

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
   std::vector<sf::Vector2f> _triangles_px;  //!< the outline cut into triangles, three points each
   sfcompat::Shader _shader;
   sf::Color _color;  //!< tint, and the strength as its alpha
};
