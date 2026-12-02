#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "framework/tools/localization.h"
#include "game/animation/animationpool.h"
#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/mechanisms/controllerkeymap.h"
#include "game/mechanisms/gamemechanism.h"
#include "game/mechanisms/mechanismcondition.h"

struct TmxObject;

/// \brief shows contextual interaction hints when the player enters a trigger area.
class InteractionHelp : public GameMechanism, public GameNode
{
public:
   /// \brief creates an interaction-help mechanism and loads the help font.
   /// \param parent parent node in the scene graph.
   InteractionHelp(GameNode* parent = nullptr);

   /// \brief returns the mechanism registry name.
   /// \return string view containing `InteractionHelp`.
   std::string_view objectName() const override;

   /// \brief draws show or hide animations and current hint ui rows.
   /// \param target render target.
   /// \param normal normal-map render target (unused).
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal) override;

   /// \brief draws show or hide animations and current hint ui rows with explicit render states (used in WASM to carry the level view).
   /// \param target render target.
   /// \param normal normal-map render target (unused).
   /// \param states render states to apply to the world-space show/hide animations; the screen-space hint rows keep their own fixed view.
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal, const sf::RenderStates& states) override;
   using GameMechanism::draw;

   /// \brief updates trigger transitions, animation alpha, and keyboard or controller icon selection.
   /// \param dt elapsed frame time.
   void update(const sf::Time& dt) override;

   /// \brief initializes trigger bounds, show or hide animations, and help rows from TMX properties.
   /// \param data deserialize context containing TMX object data.
   void deserialize(const GameDeserializeData& data);

   /// \brief returns the interaction trigger rectangle.
   /// \return trigger rectangle in pixels.
   std::optional<sf::FloatRect> getBoundingBoxPx() override;

   /// \brief looks up the mechanisms the row conditions refer to and lays the visible rows out.
   /// \param mechanisms_by_group all mechanisms of the level, sorted into their groups.
   void resolveConditions(const MechanismCondition::MechanismsByGroup& mechanisms_by_group);

private:
   /// \brief points the controller icons at the artwork of the pad that is currently plugged in.
   ///
   /// this is a no-op while the brand does not change, so it is cheap to call every frame.
   void updateControllerIconRects();

   /// \brief re-evaluates the condition of every row.
   /// \return true when the set of visible rows changed.
   bool updateRowVisibility();

   /// \brief positions the visible rows, packed upwards from the bottom row.
   void layoutRows();

   /// \brief checks whether any row is currently visible.
   /// \return true while at least one row passes its condition.
   bool hasVisibleRow() const;

   enum class InteractionType
   {
      Read,
      Examine,
      Use
   };

   /// \brief stores one help row with button icon variants and text.
   struct HelpElement
   {
      std::unique_ptr<sf::Sprite> _button_sprite;
      std::unique_ptr<sf::Text> _text;
#ifdef DECEPTUS_VRSFML
      sf::FloatRect _button_rect_keyboard;
      sf::FloatRect _button_rect_controller;
#else
      sf::IntRect _button_rect_keyboard;
      sf::IntRect _button_rect_controller;
#endif
      std::string _icon_id_controller;               //!< controller icon id, re-resolved when the brand changes
      std::optional<MechanismCondition> _condition;  //!< when set, the row is only shown while the condition holds
      bool _visible{true};                           //!< current result of the condition
   };

   sf::FloatRect _rect_px;
   bool _player_intersected_in_last_frame{false};
   bool _active{false};
   std::shared_ptr<Animation> _animation_show;
   std::shared_ptr<Animation> _animation_hide;
   std::optional<float> _button_alpha;
   static constexpr int32_t button_max_count = 2;
   std::shared_ptr<sf::Texture> _button_texture;
   std::vector<HelpElement> _help_elements;
   std::optional<ControllerKeyMap::IconBrand> _icon_brand;  //!< brand the controller rects currently hold artwork for
   const sf::Font* _font = &getFont();
};
