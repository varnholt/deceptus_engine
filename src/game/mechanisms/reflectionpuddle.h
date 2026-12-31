#pragma once

#include "game/effects/waterdisturbances.h"
#include "game/effects/waterripples.h"
#include "game/mechanisms/reflection.h"

#include <string_view>

/// \brief water lying on the ground. it mirrors what is above its upper edge upside down, and rain and steps ripple it.
class ReflectionPuddle : public Reflection, private WaterDisturbances::Listener
{
public:
   /// \brief creates a puddle from a tiled object.
   ReflectionPuddle(GameNode* parent, const GameDeserializeData& data);

   [[nodiscard]] std::string_view objectName() const override;
   void update(const sf::Time& dt) override;

protected:
   void setSurfaceUniforms(sfcompat::Shader& shader, const sf::FloatRect& view_rect_px) override;

private:
   /// \brief starts a ring when the disturbance touched the puddle.
   void onWaterDisturbance(const WaterDisturbances::Disturbance& disturbance) override;

   WaterRipples _ripples;
   sf::Time _elapsed;
   float _wave_px{1.0f};          //!< how far waves push the reflection sideways
   float _fade_px{64.0f};         //!< how far below the upper edge the reflection is gone, 0 for no fade
   float _squash{1.6f};           //!< how much the reflection is flattened, since a puddle is seen from the side
   float _ripple_strength{1.0f};  //!< multiplies the strength of every ring
};
