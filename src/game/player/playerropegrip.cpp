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

// every rope frame animation and the layer that has only its hands
constexpr std::array<std::pair<const char*, const char*>, 2> hands_layers{
   {{"player_rope_hang_r", "player_rope_hang_hands_r"}, {"player_rope_hang_l", "player_rope_hang_hands_l"}}
};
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
   if (body_cycle)
   {
      if (const auto hand_from_origin_px = body_cycle->readAnchorFromOrigin(hand_anchor_name))
      {
#ifdef DECEPTUS_VRSFML
         hand_px = body_cycle->position + hand_from_origin_px.value();
#else
         hand_px = body_cycle->getPosition() + hand_from_origin_px.value();
#endif
      }
   }

   _rope.drawHeldRope(color, normal, states, hand_px);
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
