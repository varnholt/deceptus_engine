#include "screenswaptransition.h"

#include "framework/tools/sfmlcompat.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

#ifdef DECEPTUS_VRSFML
#include <span>
#endif

namespace
{

//! the screen textures hold premultiplied colors once alpha blended layers were drawn into them, so
//! they go onto the target with a premultiplied blend; plain alpha blending would darken soft edges
const sf::BlendMode blend_premultiplied{sf::BlendMode::Factor::One, sf::BlendMode::Factor::OneMinusSrcAlpha};

sf::Vector2f directionVector(ScreenSwapStyle::Direction direction)
{
   switch (direction)
   {
      case ScreenSwapStyle::Direction::Left:
         return {-1.0f, 0.0f};
      case ScreenSwapStyle::Direction::Right:
         return {1.0f, 0.0f};
      case ScreenSwapStyle::Direction::Up:
         return {0.0f, -1.0f};
      case ScreenSwapStyle::Direction::Down:
         return {0.0f, 1.0f};
   }

   return {-1.0f, 0.0f};
}

/// \brief the part of the screen a wipe has uncovered at a given progress.
sf::IntRect wipedRect(ScreenSwapStyle::Direction direction, const sf::Vector2u& size_px, float progress)
{
   const auto width = static_cast<int32_t>(size_px.x);
   const auto height = static_cast<int32_t>(size_px.y);
   const auto uncovered_x = static_cast<int32_t>(static_cast<float>(width) * progress);
   const auto uncovered_y = static_cast<int32_t>(static_cast<float>(height) * progress);

   switch (direction)
   {
      case ScreenSwapStyle::Direction::Left:
         return {{width - uncovered_x, 0}, {uncovered_x, height}};
      case ScreenSwapStyle::Direction::Right:
         return {{0, 0}, {uncovered_x, height}};
      case ScreenSwapStyle::Direction::Up:
         return {{0, height - uncovered_y}, {width, uncovered_y}};
      case ScreenSwapStyle::Direction::Down:
         return {{0, 0}, {width, uncovered_y}};
   }

   return {{0, 0}, {width, height}};
}

}  // namespace

void ScreenSwapTransition::start(const ScreenSwapStyle& style, DrawScreen outgoing, DrawScreen incoming)
{
   _style = style;
   _outgoing = std::move(outgoing);
   _incoming = std::move(incoming);
   _elapsed_s = 0.0f;
   _running = (style._effect != ScreenSwapStyle::Effect::Cut) && (style._duration_s > 0.0f);
}

void ScreenSwapTransition::stop()
{
   _running = false;
   _outgoing = nullptr;
   _incoming = nullptr;
}

void ScreenSwapTransition::update(const sf::Time& dt)
{
   if (!_running)
   {
      return;
   }

   _elapsed_s += dt.asSeconds();
   if (_elapsed_s >= _style._duration_s)
   {
      stop();
   }
}

bool ScreenSwapTransition::isRunning() const
{
   return _running;
}

bool ScreenSwapTransition::renderScreen(
   const DrawScreen& draw_screen,
   std::unique_ptr<sf::RenderTexture>& texture,
   const sf::Vector2u& size_px
)
{
   if (!texture || (texture->getSize() != size_px))
   {
      texture = sfcompat::createRenderTexture(size_px);
   }

   if (!texture)
   {
      return false;
   }

   texture->clear(sf::Color::Transparent);

   const sf::FloatRect screen_rect{{0.0f, 0.0f}, {static_cast<float>(size_px.x), static_cast<float>(size_px.y)}};
   sf::RenderStates states;
#ifdef DECEPTUS_VRSFML
   states.view = sf::View::fromRect(screen_rect);
#else
   texture->setView(sf::View(screen_rect));
#endif

   if (draw_screen)
   {
      draw_screen(*texture, states);
   }

   texture->display();
   return true;
}

void ScreenSwapTransition::drawScreen(
   sf::RenderTarget& target,
   sf::RenderStates states,
   const sf::RenderTexture& texture,
   const sf::IntRect& source,
   const sf::Vector2f& position,
   float opacity
) const
{
   // premultiplied colors fade by scaling all four channels
   const auto channel = static_cast<uint8_t>(std::clamp(opacity, 0.0f, 1.0f) * 255.0f);
   states.blendMode = blend_premultiplied;
   sfcompat::drawTextureRegion(
      target, texture.getTexture(), source, position, {1.0f, 1.0f}, sf::Color{channel, channel, channel, channel}, states
   );
}

void ScreenSwapTransition::drawColor(sf::RenderTarget& target, sf::RenderStates states, const sf::Vector2u& size_px, float opacity) const
{
   auto color = _style._color;
   color.a = static_cast<uint8_t>(std::clamp(opacity, 0.0f, 1.0f) * static_cast<float>(_style._color.a));

   const auto width = static_cast<float>(size_px.x);
   const auto height = static_cast<float>(size_px.y);
   const std::array<sf::Vertex, 4> vertices{
      sf::Vertex{{0.0f, 0.0f}, color},
      sf::Vertex{{0.0f, height}, color},
      sf::Vertex{{width, 0.0f}, color},
      sf::Vertex{{width, height}, color},
   };

   states.blendMode = sf::BlendAlpha;
#ifdef DECEPTUS_VRSFML
   target.draw(std::span<const sf::Vertex>{vertices.data(), vertices.size()}, sf::PrimitiveType::TriangleStrip, states);
#else
   target.draw(vertices.data(), vertices.size(), sf::PrimitiveType::TriangleStrip, states);
#endif
}

void ScreenSwapTransition::draw(sf::RenderTarget& target, sf::RenderStates states, const sf::Vector2u& size_px)
{
   if (!renderScreen(_outgoing, _outgoing_texture, size_px) || !renderScreen(_incoming, _incoming_texture, size_px))
   {
      // without textures the transition cannot be composed, the new screen is shown as it is
      if (_incoming)
      {
         _incoming(target, states);
      }
      return;
   }

   const auto progress = Easing::apply(_style._curve, _elapsed_s / _style._duration_s);
   const sf::IntRect whole_screen{{0, 0}, {static_cast<int32_t>(size_px.x), static_cast<int32_t>(size_px.y)}};
   const sf::Vector2f screen_size{static_cast<float>(size_px.x), static_cast<float>(size_px.y)};

   switch (_style._effect)
   {
      case ScreenSwapStyle::Effect::Cut:
      {
         drawScreen(target, states, *_incoming_texture, whole_screen, {0.0f, 0.0f}, 1.0f);
         break;
      }
      case ScreenSwapStyle::Effect::Crossfade:
      {
         drawScreen(target, states, *_outgoing_texture, whole_screen, {0.0f, 0.0f}, 1.0f - progress);
         drawScreen(target, states, *_incoming_texture, whole_screen, {0.0f, 0.0f}, progress);
         break;
      }
      case ScreenSwapStyle::Effect::FadeThroughColor:
      {
         // the first half fades the old screen to the color, the second half fades the new one in from it
         const auto first_half = (progress < 0.5f);
         drawScreen(target, states, first_half ? *_outgoing_texture : *_incoming_texture, whole_screen, {0.0f, 0.0f}, 1.0f);
         drawColor(target, states, size_px, first_half ? (2.0f * progress) : (2.0f * (1.0f - progress)));
         break;
      }
      case ScreenSwapStyle::Effect::Slide:
      {
         const auto direction = directionVector(_style._direction);
         const sf::Vector2f travel{direction.x * screen_size.x, direction.y * screen_size.y};
         drawScreen(target, states, *_outgoing_texture, whole_screen, travel * progress, 1.0f);
         drawScreen(target, states, *_incoming_texture, whole_screen, travel * (progress - 1.0f), 1.0f);
         break;
      }
      case ScreenSwapStyle::Effect::Wipe:
      {
         const auto uncovered = wipedRect(_style._direction, size_px, progress);
         drawScreen(target, states, *_outgoing_texture, whole_screen, {0.0f, 0.0f}, 1.0f);
         drawScreen(
            target,
            states,
            *_incoming_texture,
            uncovered,
            {static_cast<float>(uncovered.position.x), static_cast<float>(uncovered.position.y)},
            1.0f
         );
         break;
      }
   }
}
