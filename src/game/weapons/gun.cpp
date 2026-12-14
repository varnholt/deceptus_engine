// base
#include "game/weapons/gun.h"

// framework
#include "framework/tools/assetsource.h"
#include "framework/tools/sfmlcompat.h"

// game
#include "framework/tools/log.h"
#include "game/constants.h"
#include "game/io/texturepool.h"
#include "game/weapons/homingprojectile.h"
#include "game/weapons/projectile.h"
#include "game/weapons/projectilehitanimation.h"

#include "json/json.hpp"

#include <iostream>

namespace
{
// projectiles are too small to throw a shadow; CategoryNoCastShadow is in no mask, so collisions stay the same
uint16_t category_bits = CategoryEnemyCollideWith | CategoryNoCastShadow | CategoryFriendly;  // I am a ...
// the mask also reaches enemies the player walks through, and the category carries the friendly
// bit because such an enemy only collides with friendly and boundary fixtures
uint16_t mask_bits_standing = CategoryBoundary | CategoryFriendly | CategoryEnemyWalkThrough;  // I collide with ...
// one group for all bullets, so two of them pass each other instead of knocking each other out
int16_t group_index = -1;
}  // namespace

sf::Rect<int32_t> Gun::_empty_rect;

Gun::Gun() : _shape(std::make_unique<b2CircleShape>())
{
   _type = WeaponType::Gun;
   _shape->m_radius = 0.05f;

   // start it so the elapsed timer is exceeded on first use
   _fire_clock.restart();

   readConfiguration();

   setProjectileAnimation(TexturePool::getInstance().get(_projectile_reference_animation._texture_path));
}

void Gun::readConfiguration()
{
   const auto contents = AssetSource::readFile("data/weapons/gun.json");
   if (!contents.has_value())
   {
      return;
   }

   const auto config = nlohmann::json::parse(*contents, nullptr, false);
   if (config.is_discarded() || !config.is_object())
   {
      Log::Error() << "gun: data/weapons/gun.json is not a json object";
      return;
   }

   if (const auto it = config.find("projectile"); (it != config.end()) && it->is_string())
   {
      _projectile_reference_animation._texture_path = it->get<std::string>();
   }

   if (const auto it = config.find("use_interval_ms"); (it != config.end()) && it->is_number_integer())
   {
      _use_interval_ms = it->get<int32_t>();
   }

   if (const auto it = config.find("speed_px_per_s"); (it != config.end()) && it->is_number())
   {
      _speed_px_per_s = it->get<float>();
   }

   if (const auto it = config.find("ammo"); (it != config.end()) && it->is_number_integer())
   {
      _ammo = it->get<int32_t>();
   }
}

Gun::Gun(const WeaponProperties& properties) : _shape(std::move(properties._shape))
{
   _use_interval_ms = properties.read<int32_t>("use_interval_ms", 100);
   _damage = properties.read<int32_t>("damage", 100);
   _gravity_scale = properties.read<float>("gravity_scale", 0.0f);
   _density = properties.read<float>("density", 1.0f);

   // start it so the elapsed timer is exceeded on first use
   _fire_clock.restart();

   setProjectileAnimation(TexturePool::getInstance().get(_projectile_reference_animation._texture_path));
}

void Gun::copyReferenceAnimation(Projectile* projectile)
{
   Animation animation(_projectile_reference_animation._animation);
   animation._reset_to_first_frame = false;
   animation.updateVertices();
   animation.play();

   projectile->setAnimation(animation);
}

void Gun::use(const std::shared_ptr<b2World>& world, const b2Vec2& pos, const b2Vec2& dir)
{
   launch(world, pos, dir, new Projectile());
}

void Gun::launch(const std::shared_ptr<b2World>& world, const b2Vec2& pos, const b2Vec2& dir, Projectile* projectile)
{
   b2BodyDef body_definition;
   body_definition.type = b2_dynamicBody;
   body_definition.position.Set(pos.x, pos.y);

   auto bullet_body = world->CreateBody(&body_definition);
   bullet_body->SetBullet(true);
   bullet_body->SetGravityScale(_gravity_scale);

   b2FixtureDef fixture_definition;
   fixture_definition.shape = _shape.get();
   fixture_definition.density = _density;

   fixture_definition.filter.groupIndex = group_index;
   fixture_definition.filter.maskBits = mask_bits_standing;
   fixture_definition.filter.categoryBits = category_bits;
   auto fixture = bullet_body->CreateFixture(&fixture_definition);

   // a fixed speed keeps every shot the same. an impulse of a fixed size made the small
   // projectile leave at several thousand pixels per second, which reads as a laser beam
   const auto direction_length = dir.Length();
   if ((_speed_px_per_s > 0.0f) && (direction_length > 0.0f))
   {
      bullet_body->SetLinearVelocity((_speed_px_per_s * MPP / direction_length) * dir);
   }
   else
   {
      bullet_body->ApplyLinearImpulse(dir, pos, true);
   }

   // create a projectile animation copy from the reference animation
   copyReferenceAnimation(projectile);

   projectile->setProperty("damage", _damage);
   projectile->setBody(bullet_body);

   projectile->addDestroyedCallback(
      [this, projectile]() { _projectiles.erase(std::remove(_projectiles.begin(), _projectiles.end(), projectile), _projectiles.end()); }
   );

   if (_projectile_reference_animation._identifier.has_value())
   {
      projectile->setProjectileIdentifier(_projectile_reference_animation._identifier.value());
   }

   fixture->SetUserData(static_cast<void*>(projectile));

   // store audio update data if present
   if (_parent_audio_update_data.has_value())
   {
      projectile->setParentAudioUpdateData(_parent_audio_update_data.value());
   }

   // store projectile
   _projectiles.push_back(projectile);
}

void Gun::useInIntervals(const std::shared_ptr<b2World>& world, const b2Vec2& pos, const b2Vec2& dir)
{
   if (!hasAmmo())
   {
      return;
   }

   if (_fire_clock.getElapsedTime().asMilliseconds() > _use_interval_ms)
   {
      use(world, pos, dir);

      if (_ammo > 0)
      {
         _ammo--;
      }

      _fire_clock.restart();
   }
}

int32_t Gun::getAmmo() const
{
   return _ammo;
}

bool Gun::hasAmmo() const
{
   return _ammo != 0;
}

void Gun::addAmmo(int32_t count)
{
   if (_ammo < 0)
   {
      return;
   }

   _ammo += count;
}

void Gun::useHoming(const std::shared_ptr<b2World>& world, const b2Vec2& pos, const b2Vec2& dir, const ProjectileHoming& homing)
{
   launch(world, pos, dir, new HomingProjectile(homing));
}

void Gun::setProjectileSpeedPxPerS(float speed_px_per_s)
{
   _speed_px_per_s = speed_px_per_s;
}

int32_t Gun::getUseIntervalMs() const
{
   return _use_interval_ms;
}

void Gun::setUseIntervalMs(int32_t use_intervals)
{
   _use_interval_ms = use_intervals;
}

void Gun::updateProjectiles(const sf::Time& time)
{
   for (auto projectile : _projectiles)
   {
      auto& projectile_animation = projectile->getAnimation();

      if (projectile->isRotating())
      {
         sfcompat::setRotation(projectile_animation, sf::radians(projectile->getRotation()));
      }

      sfcompat::setPosition(
         projectile_animation, {projectile->getBody()->GetPosition().x * PPM, projectile->getBody()->GetPosition().y * PPM}
      );

      projectile_animation.update(time);
   }
}

void Gun::drawProjectiles(sf::RenderTarget& target, const sf::RenderStates& states)
{
   for (auto projectile : _projectiles)
   {
      target.draw(projectile->getAnimation(), states);
   }
}

std::optional<std::string> Gun::getProjectileIdentifier() const
{
   return _projectile_reference_animation._identifier;
}

void Gun::setProjectileIdentifier(const std::string& projectile_identifier)
{
   _projectile_reference_animation._identifier = projectile_identifier;
}

void Gun::draw(sf::RenderTarget& target, const sf::RenderStates& states)
{
   drawProjectiles(target, states);
}

void Gun::update(const WeaponUpdateData& data)
{
   // update all projectile animations
   updateProjectiles(data._time);

   // can't set the bodies inactive in the postsolve step because the world is still locked
   for (auto* projectile : _projectiles)
   {
      if (projectile->isScheduledForRemoval())
      {
         continue;
      }

      if (projectile->isScheduledForInactivity())
      {
         if (projectile->getBody()->IsEnabled())
         {
            projectile->getBody()->SetEnabled(false);
         }
      }
   }
}

int32_t Gun::getDamage() const
{
   return 20;
}

std::string Gun::getName() const
{
   return "gun";
}

// create a reference animation from a single frame
void Gun::setProjectileAnimation(const std::shared_ptr<sf::Texture>& texture, const sf::Rect<int32_t>& texture_rect_px)
{
   sf::Rect<int32_t> tmp_rect_px = texture_rect_px;
   if (tmp_rect_px.size.x == 0)
   {
      tmp_rect_px.size.x = texture->getSize().x;
      tmp_rect_px.size.y = texture->getSize().y;
   }

   // TODO, SFML3, is the below line really needed?
   // _projectile_reference_animation._animation.textureRect = tmp_rect_px;
   _projectile_reference_animation._animation._color_texture = texture;
   _projectile_reference_animation._animation._frames.clear();
   _projectile_reference_animation._animation._frames.push_back(tmp_rect_px);
   _projectile_reference_animation._animation.setFrameTimes({sf::seconds(0.1f)});

   // auto-generate origin from shape
   // this should move into the luanode; the engine should not 'guess' the origin
   if (_shape->GetType() == b2Shape::e_polygon)
   {
      sfcompat::setOrigin(_projectile_reference_animation._animation, {0, 0});
   }
   else if (_shape->GetType() == b2Shape::e_circle)
   {
      const auto origin_x_px = static_cast<float>(tmp_rect_px.size.x / 2);
      const auto origin_y_px = static_cast<float>(tmp_rect_px.size.y / 2);
      sfcompat::setOrigin(_projectile_reference_animation._animation, {origin_x_px, origin_y_px});
   }
}

// create a reference animation from multiple frames
void Gun::setProjectileAnimation(const AnimationFrameData& frame_data)
{
   _projectile_reference_animation._animation._color_texture = frame_data._texture;
   sfcompat::setOrigin(_projectile_reference_animation._animation, frame_data._origin);
   _projectile_reference_animation._animation._frames = frame_data._frames;
   _projectile_reference_animation._animation.setFrameTimes(frame_data._frame_times);
}

void Gun::drawProjectileHitAnimations(sf::RenderTarget& target, const sf::RenderStates& states)
{
   // draw projectile hits
   const auto& hit_animations = ProjectileHitAnimation::getHitAnimations();
   for (auto hit_animation : hit_animations)
   {
      target.draw(*hit_animation, states);
   }
}
