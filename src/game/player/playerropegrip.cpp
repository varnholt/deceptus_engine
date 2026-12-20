#include "playerropegrip.h"

#include "game/animation/animation.h"
#include "game/animation/animationpool.h"
#include "game/player/playerharpoon.h"
#include "game/player/playerrope.h"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace
{
constexpr auto hand_anchor_name = "hand";  // the anchor in the rope frames where the hand holds the rope
constexpr auto feet_anchor_name = "feet";  // the anchor in the rope frames where the feet clamp the rope

// every rope frame animation and the layer drawn over the rope (his hands and near leg); with or without the
// sword on his back he holds the rope the same way, so both share one layer
constexpr std::array<std::pair<const char*, const char*>, 4> hands_layers{{
   {"player_rope_hang_r", "player_rope_hang_hands_r"},
   {"player_rope_hang_l", "player_rope_hang_hands_l"},
   {"player_rope_hang_sword_r", "player_rope_hang_hands_r"},
   {"player_rope_hang_sword_l", "player_rope_hang_hands_l"},
}};
}  // namespace

PlayerRopeGrip::PlayerRopeGrip(PlayerRope& rope, PlayerHarpoon& harpoon) : _rope(rope), _harpoon(harpoon)
{
}

void PlayerRopeGrip::loadAnimations(AnimationPool& pool)
{
   _hands_by_body_animation.clear();
   for (const auto& [body_animation, hands_animation] : hands_layers)
   {
      _hands_by_body_animation[body_animation] = pool.create(hands_animation, 0.0f, 0.0f, false, false);
   }
}

void PlayerRopeGrip::draw(
   sf::RenderTarget& color,
   sf::RenderTarget& normal,
   const sf::RenderStates& states,
   const std::shared_ptr<Animation>& body_cycle,
   bool body_drawn
)
{
   // the rope is drawn through the hand where the frame shows it, so it neither passes beside the glove nor
   // trails behind it between two physics steps
   std::optional<sf::Vector2f> hand_px;
   std::optional<sf::Vector2f> feet_px;
   if (body_cycle)
   {
#ifdef DECEPTUS_VRSFML
      const auto cycle_position_px = body_cycle->position;
#else
      const auto cycle_position_px = body_cycle->getPosition();
#endif
      if (const auto hand_from_origin_px = body_cycle->readAnchorFromOrigin(hand_anchor_name))
      {
         hand_px = cycle_position_px + hand_from_origin_px.value();
      }

      if (const auto feet_from_origin_px = body_cycle->readAnchorFromOrigin(feet_anchor_name))
      {
         feet_px = cycle_position_px + feet_from_origin_px.value();
      }
   }

   _rope.drawHeldRope(color, normal, states, hand_px, feet_px);
   _harpoon.drawHeldRope(color, normal, states, hand_px);

   if (!body_cycle || !body_drawn || (!_rope.isAttached() && !_harpoon.isAttached()))
   {
      return;
   }

   drawHands(color, normal, states, body_cycle);
}

void PlayerRopeGrip::drawHands(
   sf::RenderTarget& color,
   sf::RenderTarget& normal,
   const sf::RenderStates& states,
   const std::shared_ptr<Animation>& body_cycle
)
{
   const auto hands_entry = _hands_by_body_animation.find(body_cycle->_name);
   if (hands_entry == _hands_by_body_animation.end())
   {
      return;
   }

   // the hands show the body's frame at the body's position, tinted like the body when he is hurt or fades out
   const auto& hands = hands_entry->second;
   const auto last_frame = static_cast<int32_t>(hands->_frames.size()) - 1;
   hands->_current_frame = std::clamp(body_cycle->_current_frame, 0, last_frame);
   hands->updateVertices();
   hands->setColor(body_cycle->_vertices[0].color);
#ifdef DECEPTUS_VRSFML
   hands->position = body_cycle->position;
#else
   hands->setPosition(body_cycle->getPosition());
#endif

   hands->draw(color, normal, states);
}
