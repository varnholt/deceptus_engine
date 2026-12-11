#include "playerrope.h"

#include "game/audio/audio.h"
#include "game/constants.h"
#include "game/mechanisms/grabrope.h"
#include "game/mechanisms/grabropewrapper.h"
#include "game/physics/physicsconfiguration.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
constexpr auto climb_speed_up_mps = 0.3f;
constexpr auto climb_speed_down_mps = 0.3f;
// a person on a rope pumps the swing with his body, at half of gravity. against the rope's friction where it
// hangs, pumping in time with the swing tops out at about 75 degrees with this full push: the friction
// brakes with the rope's pull, which near the top of such a swing outgrows what pumping adds. high up the rope
// he gets less of it, see full_swing_push_distance_from_anchor_m
constexpr auto swing_control_acceleration = 4.0f;
constexpr auto suspension_friction = 0.22f;
constexpr auto jump_off_push_mps = 1.5f;
constexpr auto jump_off_lift_share = 0.5f;
constexpr auto settle_speed_mps = 1.5f;
constexpr auto release_grace_duration_s = 0.6f;
constexpr auto regrab_block_duration_s = 1.0f;

// a rope is bolted to something solid, so climbing all the way up to the suspension point would pull
// the player into it. this is roughly his own height, which leaves his head below whatever holds it.
constexpr auto climb_min_distance_from_anchor_m = 0.75f;

// high up the rope he is about as long as the rope above him, so most of a swing is his own body turning
// round his hands, and he cannot throw his weight into it. below this much rope he pumps less and less
constexpr auto full_swing_push_distance_from_anchor_m = 3.0f;

// the share of the push that is left at the top of the rope
constexpr auto top_swing_push_share = 0.7f;
}  // namespace

void PlayerRope::update(const sf::Time& dt, const RopeInput& input)
{
   const auto jump_button_just_pressed = input._jump_button_pressed && !_jump_button_was_pressed;
   _jump_button_was_pressed = input._jump_button_pressed;

   if (_regrab_blocked_s > 0.0f)
   {
      _regrab_blocked_s -= dt.asSeconds();
   }

   if (_release_grace_remaining_s > 0.0f)
   {
      _release_grace_remaining_s -= dt.asSeconds();
   }

   if (input._dead || input._in_water)
   {
      reset();
      return;
   }

   if (_hold.isAttached())
   {
      if (jump_button_just_pressed)
      {
         release();
         jumpOff(input);
      }
      else
      {
         updateHold(dt, input);
      }
   }
   else
   {
      updateGrab(input);
   }

   _hold.syncVerticalKeyClaim(input._controls, _hold.isAttached());
}

void PlayerRope::updateGrab(const RopeInput& input)
{
   if (!input._player_body || !input._world || !input._in_air || input._carried_elsewhere)
   {
      return;
   }

   // climbing is up and down, so the rope cannot be grabbed while they belong to something else - the
   // harpoon aiming, for one, would otherwise sweep its angle from the same key that climbs
   if (_hold.areVerticalKeysOwnedElsewhere(input._controls))
   {
      return;
   }

   const auto rope = GrabRopeWrapper::getGrabRopeAt(input._player_rect_px);

   if (!rope || rope->getChainElements().empty())
   {
      return;
   }

   // only the rope just let go of stays out of reach for a moment; another one can be caught mid-jump
   if ((_regrab_blocked_s > 0.0f) && (rope == _released_rope.lock()))
   {
      return;
   }

   grab(rope, input);
}

void PlayerRope::grab(const std::shared_ptr<GrabRope>& rope, const RopeInput& input)
{
   const auto& chain_elements = rope->getChainElements();
   const auto attachment_m = PlayerRopeHold::readPlayerAttachmentPosition(input._player_body);

   // the element closest to the player is the one he grabs, which is what makes running into a rope
   // half way up catch him there instead of at its end
   auto closest_index = 0;
   auto closest_distance_squared = std::numeric_limits<float>::max();

   for (auto element_index = 0u; element_index < chain_elements.size(); element_index++)
   {
      const auto distance_squared = (chain_elements[element_index]->GetPosition() - attachment_m).LengthSquared();

      if (distance_squared < closest_distance_squared)
      {
         closest_distance_squared = distance_squared;
         closest_index = static_cast<int32_t>(element_index);
      }
   }

   _rope = rope;
   // the player grips the rope in front of his body, so the player side draws the rope he holds
   rope->setDrawnByHolder(true);
   _segment_length_m = rope->getSegmentLength();
   _element_index = closest_index;

   // starting from the distance he already has keeps the grab from yanking him onto the rope
   _link_length_m = std::clamp(std::sqrt(closest_distance_squared), 0.0f, _segment_length_m);

   _hold.attach(
      input._world, chain_elements[static_cast<size_t>(_element_index)], input._player_body, b2Vec2{0.0f, 0.0f}, readLooseLinkLength()
   );
   _hold.setAnchorLimit(rope->getAnchorBody(), rope->getAnchorLocalPosition(), readDistanceAlongRope());

   // the gap between his hands and the rope is drawn in after the grab, so he does not hang beside it
   _grab_gap_m = _link_length_m;

   // whatever speed he has down the rope is not thrown away: he slides on with it until friction stops
   // him. his speed across the rope stays with the body and becomes the swing.
   _slide_speed_mps = std::max(0.0f, b2Dot(input._player_body->GetLinearVelocity(), readDirectionDownRope(input._player_body)));

   // claimed right here rather than at the end of the frame, so climbing can read its own keys on the
   // very frame the rope is grabbed instead of sitting at zero for one frame
   _hold.syncVerticalKeyClaim(input._controls, true);
}

float PlayerRope::readDistanceAlongRope() const
{
   // the rope between the suspension point and the player is the segments above him plus the link
   return (static_cast<float>(_element_index) * _segment_length_m) + _link_length_m;
}

float PlayerRope::readSwingPushShare() const
{
   const auto height_share = std::clamp(
      (readDistanceAlongRope() - climb_min_distance_from_anchor_m) /
         (full_swing_push_distance_from_anchor_m - climb_min_distance_from_anchor_m),
      0.0f,
      1.0f
   );

   return top_swing_push_share + ((1.0f - top_swing_push_share) * height_share);
}

float PlayerRope::readHandElementPosition() const
{
   // the hand sits a link length below the held element, which is that share of a segment further down the chain
   return static_cast<float>(_element_index) + (_link_length_m / _segment_length_m);
}

std::optional<float> PlayerRope::readFeetElementPosition() const
{
   if (!_local_feet_m.has_value() || (_segment_length_m <= 0.0f))
   {
      return std::nullopt;
   }

   // the rope runs straight along his legs, so the feet are as much rope further down as they are below the hand
   const auto legs_length_m = (_local_feet_m.value() - _hold.readLocalHeldPoint()).Length();
   return readHandElementPosition() + (legs_length_m / _segment_length_m);
}

float PlayerRope::readLooseLinkLength() const
{
   // the rope above the hand is held straight, so the anchor limit alone carries him on a line exactly as
   // long as that rope. the link to the held element only keeps the hold on the chain: a segment of slack
   // keeps it from ever pulling, which it otherwise did whenever the hand trailed the hold by a step
   return _link_length_m + _segment_length_m;
}

void PlayerRope::updateHold(const sf::Time& dt, const RopeInput& input)
{
   if (!_rope || _rope->getChainElements().empty() || !input._player_body)
   {
      reset();
      return;
   }

   drawHandsOntoRope(dt);

   // climbing and sliding set the body's speed, which the world turns into distance with its own time step;
   // the hold has to move along the rope by that same distance, or he climbs away from his own grip
   const auto physics_dt = sf::seconds(PhysicsConfiguration::getInstance()._time_step);
   updateSlide(physics_dt, input);
   updateClimb(physics_dt, input);

   auto direction = 0.0f;

   if (input._move_left_pressed)
   {
      direction -= 1.0f;
   }

   if (input._move_right_pressed)
   {
      direction += 1.0f;
   }

   _hold.applySwingControl(input._player_body, direction, swing_control_acceleration * readSwingPushShare(), true);
   _hold.applySuspensionFriction(input._player_body, suspension_friction, physics_dt.asSeconds());

   holdRopeStraight(input._player_body);
}

void PlayerRope::holdRopeStraight(b2Body* player_body)
{
   _rope->holdStraight(player_body, _hold.readLocalHeldPoint(), _local_feet_m, readHandElementPosition());
}

void PlayerRope::updateClimb(const sf::Time& dt, const RopeInput& input)
{
   // up and down cancel each other out
   const auto up_pressed = _hold.isUpPressed();
   const auto down_pressed = _hold.isDownPressed();

   if (up_pressed == down_pressed)
   {
      return;
   }

   const auto climbing_up = up_pressed;

   // at the top he stops where he is; the speed he climbed with would carry him past it and drop him back
   if (climbing_up && readDistanceAlongRope() <= climb_min_distance_from_anchor_m)
   {
      const auto down_rope = readDirectionDownRope(input._player_body);
      const auto velocity = input._player_body->GetLinearVelocity();
      const auto speed_down_rope = b2Dot(velocity, down_rope);
      if (speed_down_rope < 0.0f)
      {
         input._player_body->SetLinearVelocity(velocity - speed_down_rope * down_rope);
      }

      return;
   }

   if (!climbing_up && isAtRopeEnd())
   {
      return;
   }

   // shortening the link alone does not lift the player: the chain carries a body several times the
   // mass of one link, so box2d pulls the light rope down instead of hoisting him. a pull towards the
   // element above did lift him, but in surges: he overshot the shortened link, fell back onto it and was
   // caught again at every element.
   // both ways he moves along the rope at the climb speed itself, so his height changes evenly for as
   // long as the key is held; left to gravity on the way down, every element he passed was a small jolt
   const auto climb_speed_mps = climbing_up ? -climb_speed_up_mps : climb_speed_down_mps;
   const auto down_rope = readDirectionDownRope(input._player_body);
   const auto velocity = input._player_body->GetLinearVelocity();
   const auto speed_down_rope = b2Dot(velocity, down_rope);
   input._player_body->SetLinearVelocity(velocity + (climb_speed_mps - speed_down_rope) * down_rope);

   moveAlongRope(climb_speed_mps * dt.asSeconds());
}

void PlayerRope::drawHandsOntoRope(const sf::Time& dt)
{
   if (_grab_gap_m <= 0.0f)
   {
      return;
   }

   const auto step_m = std::min(_grab_gap_m, settle_speed_mps * dt.asSeconds());
   _grab_gap_m -= step_m;
   moveAlongRope(-step_m);
}

void PlayerRope::updateSlide(const sf::Time& dt, const RopeInput& input)
{
   if (_slide_speed_mps <= 0.0f)
   {
      return;
   }

   _slide_speed_mps = std::max(0.0f, _slide_speed_mps - _rope->getSlideFriction() * dt.asSeconds());
   moveAlongRope(_slide_speed_mps * dt.asSeconds());

   if (isAtRopeEnd())
   {
      _slide_speed_mps = 0.0f;
      return;
   }

   // the body is moved down the rope at the slide speed itself: left to gravity he would fall away from
   // the hold and be caught with a jolt, or lag behind it and slide slower than he arrived
   const auto down_rope = readDirectionDownRope(input._player_body);
   const auto velocity = input._player_body->GetLinearVelocity();
   const auto speed_down_rope = b2Dot(velocity, down_rope);
   input._player_body->SetLinearVelocity(velocity + (_slide_speed_mps - speed_down_rope) * down_rope);
}

void PlayerRope::moveAlongRope(float distance_m)
{
   const auto last_index = static_cast<int32_t>(_rope->getChainElements().size()) - 1;
   _link_length_m += distance_m;

   // the link only ever spans one segment; crossing that boundary moves the hold to the neighbouring
   // element, which is what walks the player along a chain that stays as it is
   auto element_index = _element_index;

   while (_link_length_m < 0.0f && element_index > 0)
   {
      element_index--;
      _link_length_m += _segment_length_m;
   }

   while (_link_length_m > _segment_length_m && element_index < last_index)
   {
      element_index++;
      _link_length_m -= _segment_length_m;
   }

   // the top of the rope and the free end below the last element are where the player stops
   _link_length_m = std::clamp(_link_length_m, 0.0f, _segment_length_m);

   if (element_index != _element_index)
   {
      _element_index = element_index;
      bindToElement();
   }
   else
   {
      _hold.setLinkLength(readLooseLinkLength());
   }

   _hold.setAnchorLimitDistance(readDistanceAlongRope());
}

bool PlayerRope::isAtRopeEnd() const
{
   const auto last_index = static_cast<int32_t>(_rope->getChainElements().size()) - 1;
   return (_element_index == last_index) && (_link_length_m >= _segment_length_m);
}

b2Vec2 PlayerRope::readDirectionDownRope(b2Body* player_body) const
{
   // the player swings around the suspension point, so down the rope is away from it; the chain itself
   // bows and its links point elsewhere
   const auto anchor_m = _rope->getAnchorBody()->GetWorldPoint(_rope->getAnchorLocalPosition());
   auto direction = _hold.readHeldPointPosition(player_body) - anchor_m;

   if (direction.Normalize() < b2_epsilon)
   {
      return b2Vec2{0.0f, 1.0f};
   }

   return direction;
}

void PlayerRope::bindToElement()
{
   auto* element = readHeldElement();

   if (!element)
   {
      reset();
      return;
   }

   _hold.rebind(element, b2Vec2{0.0f, 0.0f}, readLooseLinkLength());
}

b2Body* PlayerRope::readHeldElement() const
{
   if (!_rope)
   {
      return nullptr;
   }

   const auto& chain_elements = _rope->getChainElements();

   if (_element_index < 0 || _element_index >= static_cast<int32_t>(chain_elements.size()))
   {
      return nullptr;
   }

   return chain_elements[static_cast<size_t>(_element_index)];
}

void PlayerRope::release()
{
   _hold.detach();
   if (_rope)
   {
      _rope->setDrawnByHolder(false);
      _rope->releaseStraightHold();
   }

   _released_rope = _rope;
   _rope.reset();
   _element_index = 0;
   _link_length_m = 0.0f;
   _grab_gap_m = 0.0f;
   _slide_speed_mps = 0.0f;
   _segment_length_m = 0.0f;
   _release_grace_remaining_s = release_grace_duration_s;
   _regrab_blocked_s = regrab_block_duration_s;
}

void PlayerRope::jumpOff(const RopeInput& input)
{
   if (!input._player_body)
   {
      return;
   }

   // letting go with jump is a jump: the same lift a jump from the ground gets, plus a push towards the
   // side that is held, on top of whatever momentum the swing built up
   auto direction = 0.0f;

   if (input._move_left_pressed)
   {
      direction -= 1.0f;
   }

   if (input._move_right_pressed)
   {
      direction += 1.0f;
   }

   const auto mass = input._player_body->GetMass();
   const auto lift = PhysicsConfiguration::getInstance()._player_jump_impulse_factor * jump_off_lift_share;
   input._player_body->ApplyLinearImpulse(
      b2Vec2{direction * jump_off_push_mps * mass, -lift * mass}, input._player_body->GetWorldCenter(), true
   );
}

void PlayerRope::reset()
{
   _hold.detach();
   _hold.syncVerticalKeyClaim({}, false);
   if (_rope)
   {
      _rope->setDrawnByHolder(false);
      _rope->releaseStraightHold();
   }

   _rope.reset();
   _element_index = 0;
   _link_length_m = 0.0f;
   _grab_gap_m = 0.0f;
   _slide_speed_mps = 0.0f;
   _segment_length_m = 0.0f;
   _release_grace_remaining_s = 0.0f;
   _regrab_blocked_s = 0.0f;
   _released_rope.reset();
   _jump_button_was_pressed = false;
}

void PlayerRope::drawHeldRope(
   sf::RenderTarget& color,
   sf::RenderTarget& normal,
   const sf::RenderStates& states,
   const std::optional<sf::Vector2f>& hand_px,
   const std::optional<sf::Vector2f>& feet_px
)
{
   if (!_rope)
   {
      return;
   }

   std::vector<GrabRope::DrawnPoint> grips;
   if (hand_px && (_segment_length_m > 0.0f))
   {
      grips.push_back(GrabRope::DrawnPoint{b2Vec2{hand_px->x * MPP, hand_px->y * MPP}, readHandElementPosition()});

      const auto feet_element_position = readFeetElementPosition();
      if (feet_px && feet_element_position)
      {
         grips.push_back(GrabRope::DrawnPoint{b2Vec2{feet_px->x * MPP, feet_px->y * MPP}, feet_element_position.value()});
      }
   }

   _rope->drawForHolder(color, normal, states, grips);
}

void PlayerRope::setHandAnchor(const std::optional<b2Vec2>& local_anchor_player)
{
   _hold.setPlayerAnchor(local_anchor_player);
}

void PlayerRope::setFeetAnchor(const std::optional<b2Vec2>& local_feet_m)
{
   _local_feet_m = local_feet_m;
}

bool PlayerRope::isAttached() const
{
   return _hold.isAttached();
}

bool PlayerRope::isReleaseGraceActive() const
{
   return _release_grace_remaining_s > 0.0f;
}
