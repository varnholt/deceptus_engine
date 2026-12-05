#include "gamemechanism.h"
#include "game/level/gamenode.h"
#include "game/mechanisms/gamemechanismobserver.h"

#if defined(DEVELOPMENT_MODE) && !defined(DECEPTUS_VRSFML)
#include "game/effects/lightsystem.h"
#include "game/level/levelregistry.h"

std::optional<sf::FloatRect> GameMechanism::get_editor_bounds()
{
   return getBoundingBoxPx();
}

MechanismPropertyBindings& GameMechanism::inspectorProperties()
{
   if (!_inspector_properties)
   {
      _inspector_properties = std::make_unique<MechanismPropertyBindings>();
      configureCommonInspectorProperties(*_inspector_properties);
      configureInspectorProperties(*_inspector_properties);
      if (const auto owner = dynamic_cast<GameNode*>(this))
      {
         if (const auto level = LevelRegistry::getCurrent(); level && level->getLightSystem())
         {
            level->getLightSystem()->configureInspectorProperties(*owner, *_inspector_properties);
         }
      }
   }
   return *_inspector_properties;
}

void GameMechanism::configureCommonInspectorProperties(MechanismPropertyBindings& properties)
{
   properties.bind<bool>(
      "enabled",
      [this] { return isEnabled(); },
      [this](bool value)
      {
         setEnabled(value);
         return true;
      }
   );
   properties.bind<bool>(
      "visible",
      [this] { return isVisible(); },
      [this](bool value)
      {
         setVisible(value);
         return true;
      }
   );
   properties.bind<int32_t>(
      "z",
      [this] { return getZ(); },
      [this](int32_t value)
      {
         setZ(value);
         return true;
      },
      [](int32_t value) { return value >= 0 && value <= 50; }
   );
   properties.bind("observed", _observed);
   properties.bind("serialized", _serialized);
}

std::optional<std::string> GameMechanism::getInspectorProperty(const std::string& name)
{
   return inspectorProperties().get(name);
}

bool GameMechanism::supportsInspectorProperty(const std::string& name)
{
   return inspectorProperties().supports(name);
}

bool GameMechanism::validateInspectorProperty(const std::string& name, const std::string& value)
{
   return inspectorProperties().validate(name, value);
}

bool GameMechanism::setInspectorProperty(const std::string& name, const std::string& value)
{
   return inspectorProperties().set(name, value);
}
#endif

int32_t GameMechanism::getZ() const
{
   return _z_index;
}

void GameMechanism::setZ(const int32_t& z)
{
   _z_index = z;
}

void GameMechanism::serializeState(nlohmann::json&)
{
}

void GameMechanism::deserializeState(const nlohmann::json&)
{
}

bool GameMechanism::isSerialized() const
{
   return _serialized;
}

std::optional<GameMechanismObserver::LuaVariant> GameMechanism::getProperty(const std::string&) const
{
   return std::nullopt;
}

bool GameMechanism::isDestructible() const
{
   return false;
}

const std::vector<Hitbox>& GameMechanism::getHitboxes()
{
   static std::vector<Hitbox> empty;
   return empty;
}

void GameMechanism::hit(int32_t damage)
{
}

float GameMechanism::getReferenceVolume() const
{
   return _reference_volume;
}

AudioUpdateBehavior GameMechanism::getAudioUpdateBehavior() const
{
   return _audio_update_data._update_behavior;
}

void GameMechanism::setAudioUpdateBehavior(AudioUpdateBehavior audio_update_behavior)
{
   _audio_update_data._update_behavior = audio_update_behavior;
}

const std::vector<int32_t>& GameMechanism::getRoomIds() const
{
   return _audio_update_data._room_ids;
}

void GameMechanism::setRoomIds(const std::vector<int32_t>& room_ids)
{
   _audio_update_data._room_ids = room_ids;
}

void GameMechanism::addRoomId(int32_t room_id)
{
   _audio_update_data._room_ids.push_back(room_id);
}

void GameMechanism::setReferenceVolume(float volume)
{
   _reference_volume = volume;
}

void GameMechanism::setVolume(float volume)
{
   _audio_update_data._volume = volume;
}

bool GameMechanism::hasChunks() const
{
   return !_chunks.empty();
}

const std::vector<Chunk>& GameMechanism::getChunks() const
{
   return _chunks;
}

void GameMechanism::addChunks(const sf::FloatRect& bounding_box)
{
   constexpr int32_t chunk_size_x = 1 << CHUNK_SHIFT_X;  // 512
   constexpr int32_t chunk_size_y = 1 << CHUNK_SHIFT_Y;  // 512
   for (auto y = static_cast<int32_t>(bounding_box.position.y); y <= static_cast<int32_t>(bounding_box.position.y + bounding_box.size.y);
        y += chunk_size_y)
   {
      for (auto x = static_cast<int32_t>(bounding_box.position.x); x <= static_cast<int32_t>(bounding_box.position.x + bounding_box.size.x);
           x += chunk_size_x)
      {
         Chunk chunk(x, y);
         if (!std::ranges::any_of(_chunks, [&chunk](const Chunk& existing_chunk) { return existing_chunk == chunk; }))
         {
            _chunks.push_back(chunk);
         }
      }
   }
}

bool GameMechanism::isAudioEnabled() const
{
   return _audio_enabled;
}

void GameMechanism::setAudioEnabled(bool audio_enabled)
{
   _audio_enabled = audio_enabled;
}

void GameMechanism::draw(sf::RenderTarget& /*target*/, sf::RenderTarget& /*normal*/)
{
}

void GameMechanism::draw(sf::RenderTarget& target, sf::RenderTarget& normal, const sf::RenderStates& /*states*/)
{
   draw(target, normal);
}

void GameMechanism::updateSpritePositions()
{
}

void GameMechanism::update(const sf::Time& /*dt*/)
{
}

bool GameMechanism::isEnabled() const
{
   return _enabled;
}

void GameMechanism::setEnabled(bool enabled)
{
   const auto changed = _enabled != enabled;
   _enabled = enabled;

   if (_observed && changed)
   {
      const auto* node = dynamic_cast<const GameNode*>(this);
      GameMechanismObserver::onEnabled((node != nullptr) ? node->getObjectId() : std::string{}, _group_name, enabled);
   }
}

void GameMechanism::setGroupName(const std::string& group_name)
{
   _group_name = group_name;
}

void GameMechanism::toggle()
{
   setEnabled(!isEnabled());
}

bool GameMechanism::isVisible() const
{
   return _visible;
}

bool GameMechanism::isPostLighting() const
{
   return _post_lighting;
}

bool GameMechanism::isOverlay() const
{
   return _is_overlay;
}

MechanismRenderStage GameMechanism::getRenderStage() const
{
   return _render_stage;
}

void GameMechanism::setVisible(bool visible)
{
   _visible = visible;
}

void GameMechanism::preload()
{
}

bool GameMechanism::hasAudio() const
{
   return _has_audio;
}

std::optional<AudioRange> GameMechanism::getAudioRange() const
{
   return _audio_update_data._range;
}
