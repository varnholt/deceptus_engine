#pragma once

#include <optional>

#include "SFML/Graphics.hpp"
#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/mechanisms/gamemechanism.h"

/// \brief moves the player to another place in the same level when he presses up in the door.
/// \details Keen 4 stores a door as a 2x2 block of equal values in the sprite plane. The value
///          holds the destination: x in the high byte, y in the low byte, one row below the
///          destination's top row. The extractor turns every block into one of these doors.
///
///          The level exit is a door as well, but its destination has no door tiles. Such a door
///          carries the `level_exit` property and ends the level when the player presses up.
class KeenDoor : public GameMechanism, public GameNode
{
public:
   /// \brief creates a door.
   /// \param parent owning game node in the scene graph.
   explicit KeenDoor(GameNode* parent = nullptr);

   /// \brief returns the mechanism type name used by the serialization system.
   /// \return constant string view containing "KeenDoor".
   std::string_view objectName() const override;

   /// \brief teleports the player, or ends the level, when he stands in the door and presses up.
   /// \param dt elapsed frame time, unused by this mechanism.
   void update(const sf::Time& dt) override;

   /// \brief returns the door rectangle in pixel space.
   /// \return area used for the player intersection check.
   std::optional<sf::FloatRect> getBoundingBoxPx() override;

   /// \brief reads the rectangle and the destination from the tmx object.
   /// \param data deserialization data for this door.
   void setup(const GameDeserializeData& data);

private:
   sf::FloatRect _rect_px;
   sf::Vector2f _destination_px;
   bool _level_exit{false};  //!< true when the door is the level exit instead of a passage
   bool _armed{true};  //!< false until the player leaves the door again, so one press moves him once
};
