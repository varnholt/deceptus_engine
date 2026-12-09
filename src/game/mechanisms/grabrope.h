#pragma once

#include "game/io/gamedeserializedata.h"
#include "game/mechanisms/rope.h"

#include <optional>

/// \brief a rope the player can grab, climb and swing on.
/// \note the chain, the drawing and the wind all come from Rope. what this mechanism adds is a chain
///       that holds its shape well enough to be hung from, and access to its links so the player side
///       can hang himself off one of them. everything about grabbing, climbing and swinging lives in
///       PlayerRope - a mechanism reading player input is what this deliberately avoids.
class GrabRope : public Rope
{
public:
   /// \brief creates a grab rope mechanism instance.
   /// \param parent owning game node in the scene graph.
   GrabRope(GameNode* parent);

   /// \brief returns the mechanism type name used by the serialization system.
   /// \return constant string view containing "GrabRope".
   std::string_view objectName() const override;

   /// \brief builds the rope chain, conditions it to be hung from; the chain touches nothing.
   /// \param data deserialization data with polyline path, world, and properties.
   void setup(const GameDeserializeData& data) override;

   /// \brief returns the chain bodies the player can hang on, ordered from the anchor downwards.
   /// \return chain element bodies.
   const std::vector<b2Body*>& getChainElements() const;

   /// \brief returns the distance between two neighbouring chain elements.
   /// \return segment length in box2d units.
   float getSegmentLength() const;

   /// \brief returns the rope's suspension point in the anchor body's local frame.
   /// \return suspension point in box2d units.
   /// \note Rope leaves its anchor body at the world origin and puts the suspension point into the
   ///       shape instead, so the body's local frame and the world frame are the same thing here.
   b2Vec2 getAnchorLocalPosition() const;

   /// \brief returns how hard the rope brakes a player sliding down it.
   /// \return deceleration in metres per second squared.
   float getSlideFriction() const;

   /// \brief reports whether a rectangle is close enough to the chain to grab it.
   /// \param rect_px rectangle to test, in pixels.
   /// \return true when any segment of the chain passes through the rectangle.
   /// \note tested segment by segment rather than against one box around the whole chain: a rope swinging
   ///       wide has a box as wide as its swing, and a corner of that box can be nowhere near the rope.
   ///       the chain positions are used directly rather than Rope::getBoundingBoxPx so this follows the
   ///       rope while it moves.
   bool isWithinGrabRange(const sf::FloatRect& rect_px) const;

   /// \brief draws the rope at its own depth, unless the one holding it draws it.
   /// \param color color render target.
   /// \param normal normal-map render target.
   /// \param states render states to apply.
   void draw(sf::RenderTarget& color, sf::RenderTarget& normal, const sf::RenderStates& states) override;
   using Rope::draw;

   /// \brief draws the rope for the one holding it, at whatever depth they draw at, through the holding hand.
   /// \param color color render target.
   /// \param normal normal-map render target.
   /// \param states render states to apply.
   /// \param hand where the rope is held, nullopt to draw the chain as it hangs.
   /// \note the hand hangs off a chain element by a link of its own, so the chain alone passes beside the hand
   ///       rather than through it.
   void
   drawForHolder(sf::RenderTarget& color, sf::RenderTarget& normal, const sf::RenderStates& states, const std::optional<DrawnPoint>& hand);

   /// \brief hands the drawing over to the one holding the rope, or gives it back.
   /// \param drawn_by_holder true while the holder draws the rope.
   /// \note the rope texture has half transparent edges, so drawing it twice would darken them.
   void setDrawnByHolder(bool drawn_by_holder);

private:
   /// \brief describes every chain link as a rod hanging from its own pivot.
   /// \note Rope gives every link the same fixed tiny collision box regardless of how far apart the
   ///       joints put them, which leaves each link's inertia and centre of mass unrelated to the joint
   ///       arm it swings on. a short decorative rope survives that; a long one drifts apart on its own
   ///       and folds its slack into knots.
   void makeChainCarryable();

   /// \brief keeps every link within the length of rope above it from the suspension point.
   /// \param world world the chain lives in.
   void limitChainLength(b2World& world);

   float _weight_kg_per_m = 0.5f;      //!< how much a metre of rope weighs, read from the weight property
   float _slide_friction_mps2 = 0.0f;  //!< how hard a player sliding down is braked, read from the slide_friction property
   bool _drawn_by_holder = false;      //!< true while the player holding the rope draws it
};
