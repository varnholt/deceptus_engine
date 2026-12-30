#pragma once

#include "framework/tools/sfmlshader.h"
#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/mechanisms/gamemechanism.h"

#include <SFML/Graphics.hpp>
#include <memory>
#include <optional>
#include <vector>

class Weather;

/// \brief a flat reflecting surface of any outline, such as a puddle, a mirror or a glass pane.
///
/// it is drawn from the finished, lit picture, so everything on screen can show up in it, lights included.
/// what is outside the screen cannot be reflected.
class Reflection : public GameMechanism, public GameNode
{
public:
   /// \brief how the surface lies in the room
   enum class Surface
   {
      Ground,  //!< mirrors what is above its upper edge upside down, e.g. a puddle
      Behind,  //!< shows the player shifted, behind the player, e.g. a mirror or polished wall
      Front,   //!< covers the player and shows the room faintly shifted, e.g. a glass pane
   };

   explicit Reflection(GameNode* parent = nullptr);

   [[nodiscard]] std::string_view objectName() const override;
   void setup(const GameDeserializeData& data);
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal) override;
   void update(const sf::Time& dt) override;
   [[nodiscard]] std::optional<sf::FloatRect> getBoundingBoxPx() override;

private:
   /// \brief a ring that runs outwards over the surface and bends the reflection
   struct Ripple
   {
      sf::Vector2f _pos_px;
      float _age_s = 0.0f;
      float _strength = 1.0f;
   };

   void updateSteps(const sf::Time& dt);
   [[nodiscard]] std::vector<Ripple> collectRipples() const;

   sfcompat::Shader _shader;
   std::vector<sf::Vector2f> _triangles_px;  //!< the outline cut into triangles, three points each
   sf::FloatRect _rect;
   Surface _surface = Surface::Ground;
   sf::Color _color{150, 170, 190, 130};  //!< tint, and the strength as its alpha
   sf::Vector2f _offset_px;               //!< how far the reflection is shifted
   float _wave_px = 1.0f;
   float _fade_px = 64.0f;
   float _squash = 1.0f;  //!< how much the mirrored picture is flattened, since a puddle is seen from the side
   float _sheen = 0.0f;
   float _ripple_strength = 1.0f;
   std::vector<Ripple> _steps;  //!< ripples made by the player
   std::optional<float> _last_step_x_px;
   std::optional<std::vector<std::weak_ptr<Weather>>> _weather;  //!< looked up once all mechanisms are loaded
   sf::Time _elapsed;
};
