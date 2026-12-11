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
   /// \param grips where the rope is held, by the hand and the feet, from the top down; empty to draw the chain as it hangs.
   /// \note the hand hangs off a chain element by a link of its own, so the chain alone passes beside the hand
   ///       rather than through it.
   void drawForHolder(sf::RenderTarget& color, sf::RenderTarget& normal, const sf::RenderStates& states, const std::vector<DrawnPoint>& grips);

   /// \brief hands the drawing over to the one holding the rope, or gives it back.
   /// \param drawn_by_holder true while the holder draws the rope.
   /// \note the rope texture has half transparent edges, so drawing it twice would darken them.
   void setDrawnByHolder(bool drawn_by_holder);

   /// \brief holds the rope above the hand straight, on the line from the suspension point to the hand,
   ///        lays it along the legs down to the feet, and ties the rope below to the lowest grip.
   /// \param holder body holding the rope.
   /// \param local_hand_m where the holder holds it, in the holder's local frame in box2d units.
   /// \param local_feet_m where the holder's feet clamp it, in the holder's local frame; nullopt when they do not.
   /// \param hand_element_position where along the chain the hand holds it, in elements from the anchor.
   /// \note a few light links cannot carry a body as heavy as the player: they sag into a U and give a
   ///       little at every link he climbs past. under that load a real rope is straight, so the links
   ///       above the hand stop being simulated and are moved along that line instead. the rope below the
   ///       hand hangs from the holder rather than from those links: moved links ignore what pulls on them,
   ///       so the rope below would be swung harder at every swing of the hand and never give anything back.
   void holdStraight(b2Body* holder, const b2Vec2& local_hand_m, const std::optional<b2Vec2>& local_feet_m, float hand_element_position);

   /// \brief lets the whole chain hang freely again.
   void releaseStraightHold();

private:
   /// \brief moves the links above the hand onto the line from the suspension point to the hand.
   /// \param hand_m where the rope is held, in box2d units.
   /// \param hand_velocity_mps how fast the hand moves, so the straight part turns along with it.
   /// \param hand_element_position where along the chain the hand holds it, in elements from the anchor.
   void layStraight(const b2Vec2& hand_m, const b2Vec2& hand_velocity_mps, float hand_element_position);

   /// \brief moves the links between the hand and the feet onto the line along the legs.
   /// \param holder body holding the rope.
   /// \param local_hand_m where the holder holds it, in the holder's local frame in box2d units.
   /// \param local_feet_m where the holder's feet clamp it, in the holder's local frame in box2d units.
   /// \param hand_element_position where along the chain the hand holds it, in elements from the anchor.
   /// \return where along the chain the feet clamp it, in elements from the anchor.
   float layAlongLegs(b2Body* holder, const b2Vec2& local_hand_m, const b2Vec2& local_feet_m, float hand_element_position);

   /// \brief lets every link below a point of the chain be simulated again.
   /// \param element_position point along the chain, in elements from the anchor.
   void freeBelow(float element_position);

   /// \brief hangs the rope below the lowest grip from the holder instead of from the link held there.
   /// \param holder body holding the rope.
   /// \param local_grip_m where the lowest grip is, in the holder's local frame in box2d units.
   /// \param grip_element_position where along the chain the lowest grip is, in elements from the anchor.
   void tieBelowGrip(b2Body* holder, const b2Vec2& local_grip_m, float grip_element_position);

   /// \brief puts the joint below the held link back and lets go of the holder.
   void untieFromHolder();

   /// \brief makes a link simulated again, with the mass of a rod hanging from its own pivot.
   /// \param chain_element link to free.
   void makeFree(b2Body* chain_element) const;

   /// \brief describes every chain link as a rod hanging from its own pivot.
   /// \note Rope gives every link the same fixed tiny collision box regardless of how far apart the
   ///       joints put them, which leaves each link's inertia and centre of mass unrelated to the joint
   ///       arm it swings on. a short decorative rope survives that; a long one drifts apart on its own
   ///       and folds its slack into knots.
   void makeChainCarryable();

   /// \brief keeps every link within the length of rope above it from the suspension point.
   /// \param world world the chain lives in.
   void limitChainLength(b2World& world);

   /// \brief sets how far from the suspension point a link may hang.
   /// \param element_index link whose limit to set.
   /// \param slack_m how much longer than the rope above the link the limit is.
   void setLengthLimit(size_t element_index, float slack_m);

   /// \brief gives every link from the first one given down to the end of the rope the same slack in its limit.
   /// \param first_element_index index of the highest link to change.
   /// \param slack_m how much longer than the rope above each link its limit is, in box2d units.
   void setTailLengthLimits(size_t first_element_index, float slack_m);

   /// \brief returns how far from the grip a link below it may hang.
   /// \param element_index link below the grip.
   /// \param grip_element_position where along the chain the grip is, in elements from the anchor.
   /// \return longest distance between the grip and the link, in box2d units.
   float readTailTieLength(size_t element_index, float grip_element_position) const;

   /// \brief fits the limits from the grip to the links below it to where the grip is now.
   /// \param grip_element_position where along the chain the grip is, in elements from the anchor.
   void updateTailTies(float grip_element_position);

   float _weight_kg_per_m = 0.5f;      //!< how much a metre of rope weighs, read from the weight property
   float _slide_friction_mps2 = 0.0f;  //!< how hard a player sliding down is braked, read from the slide_friction property
   bool _drawn_by_holder = false;      //!< true while the player holding the rope draws it
   std::optional<size_t> _cut_element_index;  //!< link whose joint to the link below is taken out while it is held
   b2Joint* _grip_tie{nullptr};               //!< what the rope below the lowest grip hangs from while it is held
   b2Vec2 _grip_tie_local_anchor{0.0f, 0.0f}; //!< where the tie sits on the holder
   std::vector<b2DistanceJoint*> _length_limits;  //!< one limit from the suspension point to every link
   std::vector<b2DistanceJoint*> _tail_ties;      //!< limits from the grip to every link below the tied one while it is held
};
