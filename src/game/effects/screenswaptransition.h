#pragma once

#include "SFML/Graphics.hpp"

#include "framework/math/easing.h"

#include <functional>
#include <memory>

/// \brief how one screen gives way to the next.
struct ScreenSwapStyle
{
   enum class Effect
   {
      Cut,               //!< the new screen replaces the old one at once
      Crossfade,         //!< the old screen fades out while the new one fades in
      FadeThroughColor,  //!< the old screen fades to a color, then the new one fades in from it
      Slide,             //!< the new screen pushes the old one out
      Wipe,              //!< an edge moves across and uncovers the new screen behind it
   };

   //!< where a slide moves both screens, or where a wipe's edge travels
   enum class Direction
   {
      Left,
      Right,
      Up,
      Down,
   };

   Effect _effect = Effect::Cut;
   float _duration_s = 0.0f;
   Easing::Curve _curve = Easing::Curve::Linear;
   Direction _direction = Direction::Left;
   sf::Color _color = sf::Color::Black;  //!< the color a fade through color passes
};

/// \brief plays a ScreenSwapStyle between two screens.
///
/// the screens are only known as functions that draw them, so this knows nothing about menus or
/// anything else it is used for. both are drawn every frame into their own texture, which keeps
/// animated screens moving, and the two textures are then composed according to the style.
class ScreenSwapTransition
{
public:
   using DrawScreen = std::function<void(sf::RenderTarget& target, sf::RenderStates states)>;

   /// \brief starts a transition; a cut or a zero duration finishes at once.
   /// \param style how the screens are swapped.
   /// \param outgoing draws the screen that goes.
   /// \param incoming draws the screen that comes.
   void start(const ScreenSwapStyle& style, DrawScreen outgoing, DrawScreen incoming);

   /// \brief ends a running transition at once.
   void stop();

   /// \brief advances the transition.
   /// \param dt elapsed frame time.
   void update(const sf::Time& dt);

   /// \brief reports whether a transition is playing.
   /// \return true until the incoming screen is fully shown.
   bool isRunning() const;

   /// \brief draws both screens composed at the transition's current progress.
   /// \param target target to draw onto, its view covering size_px from the origin.
   /// \param states render states, e.g. carrying that view.
   /// \param size_px size of a screen in pixels.
   void draw(sf::RenderTarget& target, sf::RenderStates states, const sf::Vector2u& size_px);

private:
   /// \brief draws a screen into its texture, creating the texture when the size changed.
   /// \return false when no texture could be created.
   bool renderScreen(const DrawScreen& draw_screen, std::unique_ptr<sf::RenderTexture>& texture, const sf::Vector2u& size_px);

   /// \brief draws part of a screen texture.
   /// \param source the part of the screen to draw.
   /// \param position where on the target the part goes.
   /// \param opacity 0 is invisible, 1 is fully shown.
   void drawScreen(
      sf::RenderTarget& target,
      sf::RenderStates states,
      const sf::RenderTexture& texture,
      const sf::IntRect& source,
      const sf::Vector2f& position,
      float opacity
   ) const;

   /// \brief covers the whole screen with the style's color.
   /// \param opacity 0 is invisible, 1 is fully covered.
   void drawColor(sf::RenderTarget& target, sf::RenderStates states, const sf::Vector2u& size_px, float opacity) const;

   ScreenSwapStyle _style;
   DrawScreen _outgoing;
   DrawScreen _incoming;
   float _elapsed_s = 0.0f;
   bool _running = false;

   std::unique_ptr<sf::RenderTexture> _outgoing_texture;
   std::unique_ptr<sf::RenderTexture> _incoming_texture;
};
