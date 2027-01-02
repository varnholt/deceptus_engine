#pragma once

#include "game/io/gamedeserializedata.h"
#include "game/level/gamenode.h"
#include "game/level/watervolume.h"
#include "game/mechanisms/gamemechanism.h"

#include <memory>
#include <string>
#include <vector>

/// \brief lets water flow between two pools while it is enabled.
/// \note without a source pool the valve is an inlet, without a target pool it is a drain.
class WaterValve : public GameMechanism, public GameNode
{
public:
   WaterValve(GameNode* parent, const GameDeserializeData& data);

   std::string_view objectName() const override;
   void update(const sf::Time& dt) override;
   std::optional<sf::FloatRect> getBoundingBoxPx() override;
   void serializeState(nlohmann::json& j) override;
   void deserializeState(const nlohmann::json& j) override;

   /// \brief looks up the pools this valve connects.
   /// \param mechanisms all mechanisms of the level.
   void resolvePools(const std::vector<std::shared_ptr<GameMechanism>>& mechanisms);

private:
   sf::FloatRect _rect_px;
   std::string _from_id;
   std::string _to_id;
   std::shared_ptr<WaterVolume> _from;
   std::shared_ptr<WaterVolume> _to;
   float _flow_px2_per_s{0.0f};
   bool _serialized{false};
};
