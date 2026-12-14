#pragma once

#include <optional>

#include "SFML/Graphics.hpp"
#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/mechanisms/gamemechanism.h"

/// \brief a vertical pole the player can grab and climb up or slide down.
/// \details the pole only describes where it is; the player decides when he grabs it and how he
///          moves on it (see PlayerPole). A pole may pass through floors.
class ClimbPole : public GameMechanism, public GameNode
{
public:
   /// \brief creates a pole.
   /// \param parent owning game node in the scene graph.
   explicit ClimbPole(GameNode* parent = nullptr);

   /// \brief returns the mechanism type name used by the serialization system.
   /// \return constant string view containing "ClimbPole".
   std::string_view objectName() const override;

   /// \brief returns the pole rectangle in pixel space.
   /// \return area the player can hold on to.
   std::optional<sf::FloatRect> getBoundingBoxPx() override;

   /// \brief reads the rectangle from the tmx object.
   /// \param data deserialization data for this pole.
   void setup(const GameDeserializeData& data);

private:
   sf::FloatRect _rect_px;
};
