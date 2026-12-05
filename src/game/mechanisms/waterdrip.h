#pragma once

#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/mechanisms/gamemechanism.h"
#include "game/physics/landingsurfaces.h"

#include <SFML/Graphics.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

/// \brief drops of water that form on a ceiling, fall and splash on the surface below.
///
/// the tmx rectangle spans the drip column: drops form along its top edge, hang there for a moment, fall straight
/// down and splash on the first level surface below them. a drop that finds nothing to land on vanishes at the bottom
/// edge of the rectangle. falling and landing follow the rain overlay, the difference is that drips stay where the
/// level designer put them and can be seen from anywhere in the room.
class WaterDrip : public GameMechanism, public GameNode
{
public:
   /// \brief level designer settings of one drip rectangle.
   struct Settings
   {
      int32_t _drop_count = 1;                      //!< drops cycling through the rectangle independently of each other
      float _interval_min_s = 1.0f;                 //!< shortest wait between a splash and the next drop forming
      float _interval_max_s = 3.0f;                 //!< longest wait between a splash and the next drop forming
      float _form_time_s = 3.0f;                    //!< time a drop grows on the ceiling before it falls
      float _fall_speed_px_per_s = 400.0f;          //!< speed of a falling drop
      std::optional<int32_t> _randomize_range_px;   //!< width of the randomized downward shift of the landing position
      std::optional<int32_t> _randomize_offset_px;  //!< constant shift applied on top of the randomized landing position
      std::string _texture_path;                    //!< texture holding the forming, falling and splash frames
      std::string _sound;                           //!< sample played when a drop splashes; empty disables audio
      float _sound_volume = 1.0f;                   //!< volume of the splash sample next to the drip
   };

   /// \brief creates a water drip.
   /// \param parent owning game node in the scene graph.
   WaterDrip(GameNode* parent = nullptr);

   /// \brief returns the mechanism type name used by the serialization system.
   /// \return constant string view containing "WaterDrip".
   std::string_view objectName() const override;

   /// \brief draws the forming and falling drops and their splashes.
   /// \param target render target.
   /// \param normal normal render target.
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal) override;

   /// \brief draws the drops with explicit render states (used in WASM to carry the level view).
   /// \param target render target.
   /// \param normal normal render target.
   /// \param states render states to apply.
   void draw(sf::RenderTarget& target, sf::RenderTarget& normal, const sf::RenderStates& states) override;
   using GameMechanism::draw;

   /// \brief moves every drop on through waiting, forming and falling, and ages the splashes.
   /// \param dt elapsed frame time.
   void update(const sf::Time& dt) override;

   /// \brief returns the drip rectangle in pixel space.
   /// \return the column the drops form and fall in.
   std::optional<sf::FloatRect> getBoundingBoxPx() override;

   /// \brief creates a water drip from a tmx rectangle and its properties.
   /// \param parent owning game node in the scene graph.
   /// \param data deserialization data with bounds and drip settings.
   /// \return configured water drip.
   static std::shared_ptr<WaterDrip> deserialize(GameNode* parent, const GameDeserializeData& data);

private:
   /// \brief the stages a drop goes through, in order, before it starts over.
   enum class Phase
   {
      Waiting,
      Forming,
      Falling
   };

   /// \brief one drop cycling through the rectangle.
   struct Drop
   {
      Phase _phase = Phase::Waiting;
      float _phase_elapsed_s = 0.0f;       //!< time spent in the current phase
      float _wait_s = 0.0f;                //!< time this drop waits before it forms again
      sf::Vector2f _pos_px;                //!< ceiling point while forming, lower end of the drop while falling
      std::optional<float> _landing_y_px;  //!< y of the surface the drop splashes on, if one is in its way
      float _landing_offset_px = 0.0f;     //!< randomized shift so splashes do not all sit on the very same line
   };

   /// \brief the animation a drop leaves behind where it lands.
   struct Splash
   {
      sf::Vector2f _pos_px;
      float _age_s = 0.0f;
   };

   /// \brief sends a drop back to waiting at a new spot on the ceiling.
   /// \param drop drop to restart.
   void restart(Drop& drop);

   /// \brief advances one drop and adds a splash when it lands.
   /// \param drop drop to advance.
   /// \param dt_s elapsed time in seconds.
   void updateDrop(Drop& drop, float dt_s);

   /// \brief returns a random value between the two given bounds.
   /// \param min lower bound.
   /// \param max upper bound.
   /// \return value in [min, max].
   [[nodiscard]] float randomBetween(float min, float max);

   /// \brief plays the splash sample at the volume the audio updater worked out from the player's distance.
   void playSplashSound();

   sf::FloatRect _rect;
   Settings _settings;
   std::shared_ptr<sf::Texture> _texture;
   std::vector<Drop> _drops;
   std::vector<Splash> _splashes;
   std::vector<LandingSurface> _surfaces;  //!< level surfaces inside the rectangle, read once the level's physics exist
   bool _surfaces_collected{false};
   std::mt19937 _random_engine{std::random_device{}()};
};
