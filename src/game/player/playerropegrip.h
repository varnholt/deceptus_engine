#pragma once

#include <SFML/Graphics.hpp>

#include <map>
#include <memory>
#include <string>

class Animation;
class AnimationPool;
class PlayerHarpoon;
class PlayerRope;

/// \brief draws the rope the player holds the way a hand holds it: in front of his body, behind his fingers.
/// \note while he holds a rope, the rope is drawn here, right after the player, rather than at its own depth.
///       his hands are then drawn over it from a layer of each rope frame that holds nothing but the gloves.
///       this applies to the harpoon rope and to a grab rope alike.
class PlayerRopeGrip
{
public:
   /// \brief creates the grip for the player's two ropes.
   /// \param rope grab rope the player can hold.
   /// \param harpoon harpoon whose rope the player can hold.
   PlayerRopeGrip(PlayerRope& rope, PlayerHarpoon& harpoon);

   /// \brief creates the hands layers of the rope frames.
   /// \param pool animation pool that holds the player animations.
   void loadAnimations(AnimationPool& pool);

   /// \brief draws the held rope, then the hands of the frame on screen over it.
   /// \param color color render target.
   /// \param normal normal-map render target.
   /// \param states render states to apply.
   /// \param body_cycle animation the player is drawn with.
   /// \param body_drawn false while the player is not drawn, e.g. when he blinks; his hands are then left out too.
   /// \note the rope is drawn even when the player is not, so it does not blink along with him.
   void draw(
      sf::RenderTarget& color,
      sf::RenderTarget& normal,
      const sf::RenderStates& states,
      const std::shared_ptr<Animation>& body_cycle,
      bool body_drawn
   );

private:
   /// \brief draws the hands layer that belongs to a body animation, in step with it.
   /// \param color color render target.
   /// \param normal normal-map render target.
   /// \param states render states to apply.
   /// \param body_cycle animation the player is drawn with.
   void drawHands(
      sf::RenderTarget& color,
      sf::RenderTarget& normal,
      const sf::RenderStates& states,
      const std::shared_ptr<Animation>& body_cycle
   );

   PlayerRope& _rope;
   PlayerHarpoon& _harpoon;
   std::map<std::string, std::shared_ptr<Animation>> _hands_by_body_animation;  //!< hands layer per rope frame animation
};
