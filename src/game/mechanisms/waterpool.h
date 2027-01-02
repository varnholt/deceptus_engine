#pragma once

#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/level/watervolume.h"
#include "game/mechanisms/gamemechanism.h"
#include "game/mechanisms/watersurface.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>

/// \brief a basin whose water level can rise and fall while the game runs.
/// \note the tmx rectangle covers the basin up to the highest possible water level.
class WaterPool : public GameMechanism, public GameNode
{
public:
   /// \brief creates a pool from its tmx object.
   /// \param surface wave surface that follows the water level of this pool.
   WaterPool(GameNode* parent, const GameDeserializeData& data, const std::shared_ptr<WaterSurface>& surface);

   std::string_view objectName() const override;
   void update(const sf::Time& dt) override;
   std::optional<sf::FloatRect> getBoundingBoxPx() override;
   void serializeState(nlohmann::json& j) override;
   void deserializeState(const nlohmann::json& j) override;
   std::optional<GameMechanismObserver::LuaVariant> getProperty(const std::string& property_name) const override;

   /// \brief returns the basin and its water level.
   const std::shared_ptr<WaterVolume>& getVolume() const;

   /// \brief lets the water rise or fall to a depth at the pool's own speed.
   void setTargetDepthPx(float depth_px);

private:
   void updateSurface();
   void updateDamage(const sf::Time& dt);

   std::shared_ptr<WaterVolume> _volume;
   std::shared_ptr<WaterSurface> _surface;
   std::optional<float> _target_depth_px;
   float _speed_px_per_s{0.0f};
   int32_t _damage{0};
   std::chrono::milliseconds _damage_interval{0};
   std::chrono::milliseconds _time_until_damage{0};
};
