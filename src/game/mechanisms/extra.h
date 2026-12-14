#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <SFML/Graphics.hpp>

#include "game/animation/animationpool.h"
#include "game/level/gamenode.h"
#include "game/mechanisms/gamemechanism.h"
#include "game/mechanisms/interactioninterface.h"

struct ExtraItem;
class GameNode;
struct GameDeserializeData;
struct InventoryItem;
class TileMap;
struct TmxLayer;
struct TmxTileSet;

/// \brief represents a collectible extra that can be animated, gated, and added to inventory.
class Extra : public GameMechanism, public GameNode, public InteractionInterface
{
public:
#if defined(DEVELOPMENT_MODE) && !defined(DECEPTUS_VRSFML)
   /// \copydoc GameMechanism::configureInspectorProperties
   void configureInspectorProperties(MechanismPropertyBindings& properties) override;
#endif

   /// \brief creates an extra mechanism.
   /// \param parent parent node in the scene graph.
   Extra(GameNode* parent = nullptr);

   /// \brief returns the mechanism registry name.
   /// \return string view containing `Extra`.
   std::string_view objectName() const override;

   /// \brief loads visuals, interaction flags, audio, and animations from TMX properties.
   /// \param data deserialize context containing TMX object properties.
   /// \return true when TMX object data exists and setup completes.
   bool deserialize(const GameDeserializeData& data);

   /// \brief draws spawn and pickup animations, then draws the item when active and visible.
   /// \param target render target.
   /// \param normal normal-map render target (unused).
   void draw(sf::RenderTarget& target, sf::RenderTarget& /*normal*/) override;

   /// \brief draws spawn and pickup animations with explicit render states (used in WASM to carry the level view).
   /// \param target render target.
   /// \param normal normal-map render target (unused).
   /// \param states render states to apply.
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal, const sf::RenderStates& states) override;
   using GameMechanism::draw;

   /// \brief updates animations and handles pickup checks against the player rectangle.
   /// \param dt elapsed frame time.
   void update(const sf::Time& dt) override;

   /// \brief checks whether this extra can still be picked up.
   /// \return true while the extra is active and, when it spawns, has finished spawning.
   bool isInteractionAvailable() const override;

   /// \brief returns the collectible interaction rectangle.
   /// \return extra rectangle in pixels.
   std::optional<sf::FloatRect> getBoundingBoxPx() override;

   /// \brief marks the extra as spawned, applies a position offset, and starts spawn animation playback when configured.
   /// \param offset pixel offset applied to the pickup rect and all animations before becoming collectable.
   void spawn(sf::Vector2f offset = {});

   /// \brief advances the sine wave offset and moves all main animations and the sprite accordingly.
   /// \param delta_time elapsed frame time.
   void updateSineWave(const sf::Time& delta_time);

   /// \brief advances the pickup animation while it is still playing.
   /// \param delta_time elapsed frame time.
   void updatePickupAnimation(const sf::Time& delta_time);

   /// \brief advances the active main animation and cycles to the next one when it finishes.
   /// \param delta_time elapsed frame time.
   void updateMainAnimations(const sf::Time& delta_time);

   /// \brief writes the active flag into the save-state json so pickup survives level reloads.
   /// \param json json object that receives the entry keyed by this extra's name.
   void serializeState(nlohmann::json& json) override;

   /// \brief restores the active flag from a previously serialized save-state entry.
   /// \param json json object containing the saved active field.
   void deserializeState(const nlohmann::json& json) override;

   /// \brief exposes whether this extra has not been collected yet.
   std::optional<GameMechanismObserver::LuaVariant> getProperty(const std::string& property_name) const override;

   using ExtraCallback = std::function<void(const std::string&)>;

   bool _active{true};
   bool _spawn_required{false};
   bool _spawned{false};
   std::string _name;
   std::optional<std::string> _sample;
   std::unique_ptr<sf::Sprite> _sprite;
   std::shared_ptr<sf::Texture> _texture;
   sf::FloatRect _rect;
   std::vector<ExtraCallback> _callbacks;
   bool _requires_button_press{false};
   bool _is_treasure{false};   //!< when true, pickup is routed to treasures instead of inventory
   bool _collect_item{true};   //!< when false the pickup only scores, nothing is put into the inventory
   std::optional<std::string> _item;  //!< inventory item to add when it differs from the object name
   std::string _pickup_event;  //!< optional event name announced on pickup, empty when the extra just collects
   int32_t _health_max_add{0};  //!< quarter hearts a health upgrade adds to the maximum, 0 for every other extra
   int32_t _points{0};          //!< score added on pickup, 0 for every non-scoring extra
   int32_t _life_add{0};        //!< extra lives granted on pickup, 0 for every other extra
   int32_t _ammo_add{0};        //!< shots added to the selected gun on pickup, 0 for every other extra

   std::vector<std::shared_ptr<Animation>> _animations_main;
   std::shared_ptr<Animation> _animation_spawn;
   std::shared_ptr<Animation> _animation_pickup;
   std::vector<std::shared_ptr<Animation>>::iterator _animations_main_it;

   float _base_y_px{0.0f};          //!< original Y position in pixels
   float _sine_amplitude_px{0.0f};  //!< sine wave amplitude in pixels
   float _sine_frequency{0.0f};     //!< sine wave frequency in Hz
   float _elapsed{0.0f};            //!< accumulated time in seconds
   float _sine_offset_y_px{0.0f};   //!< current sine Y offset in pixels
};
