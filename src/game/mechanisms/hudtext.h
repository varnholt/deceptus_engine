#pragma once

#include <SFML/Graphics.hpp>

#include <memory>
#include <optional>
#include <string>

#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/mechanisms/gamemechanism.h"

/// \brief draws a line of text at a fixed position on the screen.
///
/// The text may contain the placeholders `{score}`, `{lives}`, `{health}` and `{ammo}`; they are replaced with the
/// player's current values whenever they change. The mechanism is drawn in screen space, so it stays in
/// place while the camera moves.
///
/// The optional `align` property sets which part of the text sits at the object's x position: `left`
/// (the default), `center` or `right`. Use `center` or `right` for a text that has to stay in a box or
/// on the right side of the screen, because the text width changes when the number of digits changes.
class HudText : public GameMechanism, public GameNode
{
public:
   /// \brief creates a HUD text without a font.
   /// \param parent owning game node in the scene graph.
   HudText(GameNode* parent = nullptr);

   /// \brief returns the mechanism registry name.
   /// \return string view containing `HudText`.
   std::string_view objectName() const override;

   /// \brief replaces the placeholders with the current player values.
   /// \param dt elapsed frame time, unused because the values are polled.
   void update(const sf::Time& dt) override;

   /// \brief draws the text in screen space, ignoring the level camera.
   /// \param target render target.
   /// \param normal normal-map render target, unused by this mechanism.
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal) override;

   /// \brief draws the text in screen space with explicit render states (used in WASM to carry the level view).
   /// \param target render target.
   /// \param normal normal-map render target, unused by this mechanism.
   /// \param states render states of the level camera, replaced by a screen view while drawing.
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal, const sf::RenderStates& states) override;
   using GameMechanism::draw;

   /// \brief reports that a HUD text does not expose a gameplay bounding box.
   /// \return std::nullopt.
   std::optional<sf::FloatRect> getBoundingBoxPx() override;

   /// \brief creates a HUD text from tmx data and loads its font.
   /// \param parent owning game node in the scene graph.
   /// \param data deserialization data containing the font, position and format string.
   /// \return configured HUD text, or nullptr when the font cannot be loaded.
   static std::shared_ptr<HudText> deserialize(GameNode* parent, const GameDeserializeData& data);

private:
   /// \brief rebuilds the displayed string when one of the substituted values changed.
   void updateText();

   /// \brief moves the text so that the edge set by the `align` property meets the object position.
   void updatePosition();

   /// \brief returns the format string with its placeholders replaced by the current player values.
   /// \return displayable text.
   std::string formatText() const;

   std::string _format;
   std::string _displayed;
   sf::Vector2f _position;
   std::string _align = "left";

#ifdef DECEPTUS_VRSFML
   std::optional<sf::Font> _font;
#else
   sf::Font _font;
   std::string _font_data;  //!< font bytes backing _font; must outlive it (openFromMemory references, not copies)
#endif
   std::unique_ptr<sf::Text> _text;
};
