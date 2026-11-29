#include "projectile.h"

#include "framework/math/sfmlmath.h"
#include "game/audio/audio.h"
#include "game/player/playerutils.h"
#include "game/weapons/projectilehitanimation.h"
#include "game/weapons/projectilehitaudio.h"

#include "box2d/box2d.h"

#include <algorithm>
#include <iostream>
#include <memory>

namespace
{

struct HitInformation
{
   b2Vec2 _pos = b2Vec2{0.0f, 0.0};
   float _angle = 0.0f;
   WeaponType _weapon_type = WeaponType::None;
   std::string _projectile_animation_identifier;
   bool _audio_enabled{true};
};

std::vector<HitInformation> _hit_information;
std::set<Projectile*> _projectiles;
}  // namespace

Projectile::Projectile() : FixtureNode(this)
{
   setClassName(typeid(Projectile).name());
   _type = ObjectTypeProjectile;
   _projectiles.insert(this);

   ProjectileHitAnimation::setupDefaultAnimation();
}

Projectile::~Projectile()
{
   for (const auto& cb : _destroyed_callbacks)
   {
      cb();
   }

   if (_body)
   {
      _body->GetWorld()->DestroyBody(_body);
   }
}

bool Projectile::isScheduledForRemoval() const
{
   return _scheduled_for_removal;
}

void Projectile::setScheduledForRemoval(bool remove)
{
   _scheduled_for_removal = remove;
}

bool Projectile::isScheduledForInactivity() const
{
   return _scheduled_for_inactivity;
}

void Projectile::setScheduledForInactivity(bool scheduled_for_inactivity)
{
   _scheduled_for_inactivity = scheduled_for_inactivity;
}

b2Body* Projectile::getBody() const
{
   return _body;
}

void Projectile::setBody(b2Body* body)
{
   _body = body;
}

void Projectile::clear()
{
   _hit_information.clear();

   // delete all projectiles that have not been scheduled for removal until just now
   std::for_each(
      _projectiles.begin(),
      _projectiles.end(),
      [](auto projectile)
      {
         // there's no more need to notify the parent weapons since they're probably also already deleted;
         // also, we should not care about the box2d representation of the object, just avoid the memory
         // leak here. all box2d instances are deleted right after calling Projectile::clear().
         projectile->_destroyed_callbacks.clear();
         projectile->_body = nullptr;
         delete projectile;
      }
   );
   _projectiles.clear();
}

void Projectile::collectHitInformation()
{
   _hit_information.clear();

   for (auto it = _projectiles.begin(); it != _projectiles.end();)
   {
      auto projectile = *it;
      if (projectile->isScheduledForRemoval())
      {
         _hit_information.push_back(
            {b2Vec2(projectile->getBody()->GetPosition()),
             projectile->_rotation,
             projectile->_weapon_type,
             projectile->_projectile_identifier,
             projectile->_audio_enabled}
         );

         delete projectile;

         _projectiles.erase(it++);
      }
      else
      {
         ++it;
      }
   }
}

void Projectile::processHitInformation()
{
   std::vector<HitInformation>::iterator it;
   for (it = _hit_information.begin(); it != _hit_information.end(); ++it)
   {
      const auto& hit_info = *it;
      const auto& vec = hit_info._pos;
      const auto gx = vec.x * PPM;
      const auto gy = vec.y * PPM;

      // Log::Info() << "adding hit animation at: " << gx << ", " << gy << " angle: " << it->_angle;

      if (hit_info._audio_enabled)
      {
         // play sample
         const auto reference_samples = ProjectileHitAudio::getReferenceSamples(hit_info._projectile_animation_identifier);
         if (!reference_samples.empty())
         {
            ProjectileHitAudio::ProjectileHitSample sample = reference_samples[std::rand() % reference_samples.size()];
            Audio::getInstance().playSample({sample._sample, sample._volume});
         }
      }

      // play animation (skip if no hit animation was registered for this projectile type)
      const auto reference_animation = ProjectileHitAnimation::getReferenceAnimation(hit_info._projectile_animation_identifier);
      if (reference_animation != ProjectileHitAnimation::getReferenceAnimationsEnd())
      {
         ProjectileHitAnimation::playHitAnimation(gx, gy, it->_angle, reference_animation->second);
      }
   }
}

void Projectile::setAudioEnabled(bool enabled)
{
   _audio_enabled = enabled;
}

std::optional<AudioUpdateData> Projectile::getParentAudioUpdateData() const
{
   return _parent_audio_update_data;
}

void Projectile::setParentAudioUpdateData(const AudioUpdateData& audio_update_data)
{
   _parent_audio_update_data = audio_update_data;
}

std::string Projectile::getProjectileIdentifier() const
{
   return _projectile_identifier;
}

void Projectile::setProjectileIdentifier(const std::string& projectile_identifier)
{
   _projectile_identifier = projectile_identifier;
}

Animation& Projectile::getAnimation()
{
   return _animation;
}

void Projectile::setAnimation(const Animation& sprite)
{
   _animation = sprite;
}

float Projectile::getRotation() const
{
   return _rotation;
}

void Projectile::setRotation(float rotation)
{
   _rotation = rotation;
}

bool Projectile::isRotating() const
{
   return _rotating;
}

void Projectile::setRotating(bool rotating)
{
   _rotating = rotating;
}

void Projectile::update(const sf::Time& dt)
{
   // this is for projectiles that are just not hitting anything
   for (auto& projectile : _projectiles)
   {
      projectile->_time_alive += dt;
      if (projectile->_time_alive.asSeconds() > 30.0)
      {
         projectile->setScheduledForRemoval(true);
      }
   }

   for (auto& projectile : _projectiles)
   {
      projectile->steerTowardsTarget();
   }

   collectHitInformation();
   processHitInformation();
   ProjectileHitAnimation::updateHitAnimations(dt);
}

void Projectile::setGuidance(const ProjectileGuidance& guidance)
{
   _guidance = guidance;
}

void Projectile::steerTowardsTarget()
{
   if (!_guidance.has_value() || !_body || _hit_something)
   {
      return;
   }

   const auto elapsed_s = _time_alive.asSeconds();
   const auto& guidance = _guidance.value();

   // past its arrival it flies on freely; a velocity aimed at a time already gone would fling it away
   if (elapsed_s >= guidance._arrival_s)
   {
      _guidance.reset();
      return;
   }

   // the velocity of the parabola from here to the target in the time left: gravity bends it down by
   // g t^2 / 2 on the way, so it starts that much higher
   const auto remaining_s = guidance._arrival_s - elapsed_s;
   const auto gravity = _body->GetWorld()->GetGravity().y * _body->GetGravityScale();
   const auto position = _body->GetPosition();
   const b2Vec2 on_parabola{
      (guidance._target_m.x - position.x) / remaining_s,
      (guidance._target_m.y - position.y) / remaining_s - 0.5f * gravity * remaining_s
   };

   // free at first, then eased onto the parabola; once fully on it, it stays on it and lands on the target
   const auto share = (guidance._steer_s > 0.0f) ? std::clamp(elapsed_s / guidance._steer_s, 0.0f, 1.0f) : 1.0f;
   const auto weight = share * share * (3.0f - 2.0f * share);
   const auto velocity = _body->GetLinearVelocity();
   _body->SetLinearVelocity(velocity + weight * (on_parabola - velocity));
}

std::set<Projectile*>& Projectile::getProjectiles()
{
   return _projectiles;
}

void Projectile::addDestroyedCallback(const DestroyedCallback& destroyed_callback)
{
   _destroyed_callbacks.push_back(destroyed_callback);
}

bool Projectile::isSticky() const
{
   return _sticky;
}

void Projectile::setSticky(bool sticky)
{
   _sticky = sticky;
}

bool Projectile::hitSomething() const
{
   return _hit_something;
}

void Projectile::setHitSomething(bool hit_something)
{
   _hit_something = hit_something;
}
