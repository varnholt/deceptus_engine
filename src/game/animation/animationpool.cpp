#include "animationpool.h"

#include <fstream>
#include <iostream>
#include <ostream>
#include <sstream>

#include "framework/tools/assetsource.h"
#include "framework/tools/log.h"
#include "game/io/texturepool.h"

#include "json/json.hpp"

using json = nlohmann::json;

namespace
{
// the anchors are stored in frame pixels, the animation measures them from its origin
std::map<std::string, std::vector<sf::Vector2f>> readAnchorsFromOrigin(const AnimationSettings& settings)
{
   std::map<std::string, std::vector<sf::Vector2f>> anchors;
   for (const auto& [name, points] : settings._anchors)
   {
      auto& points_from_origin = anchors[name];
      for (const auto& point : points)
      {
         points_from_origin.emplace_back(point[0] - settings._origin[0], point[1] - settings._origin[1]);
      }
   }

   return anchors;
}
}  // namespace

AnimationPool::AnimationPool(const std::string& file_path) : _file_path(file_path)
{
}

void AnimationPool::initialize()
{
   if (!_initialized)
   {
      deserializeFromFile(_file_path);
      _initialized = true;
   }
}

void AnimationPool::reload()
{
   _initialized = false;
   initialize();
}

void AnimationPool::setFilePath(const std::string& file_path)
{
   _file_path = file_path;
   _initialized = false;
   _settings.clear();
   _animations.clear();
}

const std::string& AnimationPool::filePath() const
{
   return _file_path;
}

std::shared_ptr<Animation> AnimationPool::create(const std::string& name, float x, float y, bool auto_play, bool managed_by_pool)
{
   if (!_initialized)
   {
      initialize();
   }

   const auto& settings = _settings[name];

   if (!settings)
   {
      Log::Error() << "animation '" << name << "' is not defined in json";
   }

   auto animation = std::make_shared<Animation>();

#ifdef DECEPTUS_VRSFML
   animation->origin = {settings->_origin[0], settings->_origin[1]};
   animation->position = {x, y};
#else
   animation->setOrigin({settings->_origin[0], settings->_origin[1]});
   animation->setPosition({x, y});
#endif

   animation->_name = name;
   animation->_frames = settings->_frames;
   animation->_anchors_from_origin = readAnchorsFromOrigin(*settings);
   animation->_distance_per_frame_m = settings->_distance_per_frame_m;
   animation->_color_texture = settings->_texture;
   animation->_normal_texture = settings->_normal_map;
   animation->setFrameTimes(settings->_frame_durations);

   if (auto_play)
   {
      animation->play();
   }
   else
   {
      animation->pause();
   }

   if (managed_by_pool)
   {
      _animations[name] = animation;
   }

   return animation;
}

void AnimationPool::drawAnimations(sf::RenderTarget& target, const std::vector<std::string>& animations)
{
   if (animations.empty())
   {
      for (auto& [k, v] : _animations)
      {
         v->draw(target);
      }
   }
   else
   {
      for (const auto& key : animations)
      {
         const auto& animation = _animations.find(key);

         if (animation != _animations.end())
         {
            animation->second->draw(target);
         }
      }
   }
}

void AnimationPool::drawAnimations(sf::RenderTarget& color, sf::RenderTarget& normal, const std::vector<std::string>& animations)
{
   if (animations.empty())
   {
      for (auto& [k, v] : _animations)
      {
         v->draw(color, normal);
      }
   }
   else
   {
      for (const auto& key : animations)
      {
         const auto& animation = _animations.find(key);

         if (animation != _animations.end())
         {
            animation->second->draw(color, normal);
         }
      }
   }
}

void AnimationPool::updateAnimations(const sf::Time& dt)
{
   if (_settings.empty())
   {
      return;
   }

   for (auto& animation : _animations)
   {
      animation.second->update(dt);
   }

   if (_garbage_collector_enabled)
   {
      for (auto it = _animations.begin(); it != _animations.end();)
      {
         if (it->second->_paused && !it->second->_looped)
         {
            it = _animations.erase(it);
         }
         else
         {
            ++it;
         }
      }
   }
}

const std::map<std::string, std::shared_ptr<Animation>>& AnimationPool::getAnimations()
{
   return _animations;
}

void AnimationPool::deserialize(const std::string& data)
{
   try
   {
      json config = json::parse(data);

      for (const auto& item : config.get<json::object_t>())
      {
         const auto name = item.first;
         const auto settings = std::make_shared<AnimationSettings>(item.second.get<AnimationSettings>());
         _settings[name] = settings;

         auto texture = TexturePool::getInstance().get(settings->_texture_path);
         settings->_texture = texture;

         const auto normal_map_filename =
            (settings->_texture_path.stem().string() + "_normals" + settings->_texture_path.extension().string());
         const auto normal_map_path = (settings->_texture_path.parent_path() / normal_map_filename);

         if (AssetSource::exists(normal_map_path))
         {
            auto normal_map = TexturePool::getInstance().get(normal_map_path);
            settings->_normal_map = normal_map;
         }
      }
   }
   catch (const std::exception& e)
   {
      Log::Error() << e.what();
   }
}

void AnimationPool::recreateAnimationsFromSettings(UpdateFlag flag)
{
   for (const auto& [name, settings] : _settings)
   {
      if (!settings)
      {
         continue;
      }

      // find existing animation or create a new one
      auto it = _animations.find(name);
      std::shared_ptr<Animation> animation;

      if (it != _animations.end())
      {
         animation = it->second;
      }
      else
      {
         animation = std::make_shared<Animation>();
         _animations[name] = animation;
      }

      // update textures based on editor activity
      if (flag == UpdateFlag::Texture || flag == UpdateFlag::All)
      {
         auto color_texture = TexturePool::getInstance().get(settings->_texture_path);
         settings->_texture = color_texture;
         animation->_color_texture = color_texture;
      }

      if (flag == UpdateFlag::NormalMap || flag == UpdateFlag::All)
      {
         const auto normal_map_filename =
            (settings->_texture_path.stem().string() + "_normals" + settings->_texture_path.extension().string());
         const auto normal_map_path = (settings->_texture_path.parent_path() / normal_map_filename);

         if (AssetSource::exists(normal_map_path))
         {
            auto normal_map = TexturePool::getInstance().get(normal_map_path);
            settings->_normal_map = normal_map;
            animation->_normal_texture = normal_map;
         }
         else
         {
            settings->_normal_map.reset();
            animation->_normal_texture.reset();
         }
      }

      settings->createFrames();
      animation->_frames = settings->_frames;
      animation->_anchors_from_origin = readAnchorsFromOrigin(*settings);
      animation->_distance_per_frame_m = settings->_distance_per_frame_m;
#ifdef DECEPTUS_VRSFML
      animation->origin = {settings->_origin[0], settings->_origin[1]};
#else
      animation->setOrigin({settings->_origin[0], settings->_origin[1]});
#endif
      animation->setFrameTimes(settings->_frame_durations);
   }

   // remove any animations that no longer have corresponding settings
   for (auto it = _animations.begin(); it != _animations.end();)
   {
      if (_settings.find(it->first) == _settings.end())
      {
         it = _animations.erase(it);
      }
      else
      {
         ++it;
      }
   }
}

void AnimationPool::deserializeFromFile(const std::string& filename)
{
   const auto file_contents = AssetSource::readFile(filename);

   if (!file_contents.has_value())
   {
      Log::Error() << "file " << filename << " not found";
   }

   deserialize(file_contents.value_or(std::string{}));
}

const std::map<std::string, std::shared_ptr<AnimationSettings>>& AnimationPool::settings() const
{
   return _settings;
}

void AnimationPool::saveToJson()
{
   nlohmann::json json_settings;
   for (const auto& [name, settings] : _settings)
   {
      json_settings[name] = *settings;
   }

   std::ofstream ofs(_file_path);
   ofs << json_settings.dump(4);
   ofs.close();
}

void AnimationPool::reloadFromJson()
{
   try
   {
      _settings.clear();
      _animations.clear();

      deserializeFromFile(_file_path);
      initialize();
   }
   catch (const std::exception& e)
   {
      Log::Error() << "error reloading JSON: " << e.what() << std::endl;
   }
}

void AnimationPool::setGarbageCollectorEnabled(bool enabled)
{
   _garbage_collector_enabled = enabled;
}
