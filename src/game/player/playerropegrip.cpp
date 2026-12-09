#include "playerropegrip.h"

#include "game/animation/animation.h"
#include "game/animation/animationpool.h"
#include "game/player/playerharpoon.h"
#include "game/player/playerrope.h"

#include <algorithm>
#include <array>
#include <utility>

namespace
{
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
   const std::shared_ptr<Animation>& body_cycle
)
{
   _rope.drawHeldRope(color, normal, states);
   _harpoon.drawHeldRope(color, normal, states);

   if (!body_cycle || (!_rope.isAttached() && !_harpoon.isAttached()))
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
