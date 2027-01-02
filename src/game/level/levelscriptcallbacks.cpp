// levelscriptcallbacks
#include "levelscriptcallbacks.h"

#include <cstdlib>
#include <lua.hpp>
#include <sstream>
#include <type_traits>
#include <variant>

#include "SFML/Graphics.hpp"
#include "framework/tmxparser/tmxtools.h"
#include "framework/tools/assetsource.h"
#include "framework/tools/localization.h"
#include "framework/tools/log.h"
#include "game/audio/musicplayertypes.h"
#include "game/effects/risingbubbles.h"
#include "game/level/levelscript.h"
#include "game/mechanisms/dialogue.h"
#include "game/state/displaymode.h"
#include "game/state/savestate.h"
#include "json/json.hpp"

namespace LevelScriptCallbacks
{

namespace
{
const char* progressId(lua_State* state)
{
   luaL_checktype(state, 1, LUA_TSTRING);
   const auto* id = luaL_checkstring(state, 1);
   luaL_argcheck(state, id[0] != '\0', 1, "progress id must not be empty");
   return id;
}
}  // namespace

int32_t progressCompleted(lua_State* state)
{
   lua_pushboolean(state, SaveState::getCurrent()._progress.completed(progressId(state)));
   return 1;
}

int32_t progressComplete(lua_State* state)
{
   lua_pushboolean(state, SaveState::getCurrent()._progress.complete(progressId(state)));
   return 1;
}

int32_t progressReset(lua_State* state)
{
   lua_pushboolean(state, SaveState::getCurrent()._progress.reset(progressId(state)));
   return 1;
}

int32_t addCollisionRect(lua_State* state)
{
   if (lua_gettop(state) != 4)
   {
      return 0;
   }

   const auto x_px = static_cast<int32_t>(lua_tointeger(state, 1));
   const auto y_px = static_cast<int32_t>(lua_tointeger(state, 2));
   const auto w_px = static_cast<int32_t>(lua_tointeger(state, 3));
   const auto h_px = static_cast<int32_t>(lua_tointeger(state, 4));

   const auto rect_id = LevelScript::getCurrent()->addCollisionRect({{x_px, y_px}, {w_px, h_px}});
   lua_pushinteger(state, rect_id);
   return 1;
}

int32_t addSensorRectCallback(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   const std::string rect_id = lua_tostring(state, 1);
   LevelScript::getCurrent()->addSensorRectCallback(rect_id);
   return 0;
}

int32_t isPlayerIntersectingSensorRect(lua_State* state)
{
   if (lua_gettop(state) < 1)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);
   lua_pushboolean(state, LevelScript::getCurrent()->isPlayerIntersectingSensorRect(search_pattern));
   return 1;
}

int32_t isMechanismEnabled(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if (argc < 1 || argc > 2)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);
   std::optional<std::string> group;
   if (argc == 2)
   {
      group = lua_tostring(state, 2);
   }

   lua_pushboolean(state, LevelScript::getCurrent()->isMechanismEnabled(search_pattern, group));
   return 1;
}

int32_t isMechanismVisible(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if (argc < 1 || argc > 2)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);
   std::optional<std::string> group;
   if (argc == 2)
   {
      group = lua_tostring(state, 2);
   }

   lua_pushboolean(state, LevelScript::getCurrent()->isMechanismVisible(search_pattern, group));
   return 1;
}

int32_t getMechanismProperty(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if (argc != 3)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);
   const std::string group = lua_tostring(state, 2);
   const std::string property_name = lua_tostring(state, 3);

   const auto property = LevelScript::getCurrent()->getMechanismProperty(search_pattern, group, property_name);
   if (!property.has_value())
   {
      lua_pushnil(state);
      return 1;
   }

   std::visit(
      [state](const auto& property_value)
      {
         using PropertyType = std::decay_t<decltype(property_value)>;
         if constexpr (std::is_same_v<PropertyType, bool>)
         {
            lua_pushboolean(state, property_value);
         }
         else if constexpr (std::is_same_v<PropertyType, int64_t>)
         {
            lua_pushinteger(state, property_value);
         }
         else if constexpr (std::is_same_v<PropertyType, double>)
         {
            lua_pushnumber(state, property_value);
         }
         else
         {
            lua_pushstring(state, property_value.c_str());
         }
      },
      property.value()
   );

   return 1;
}

int32_t setMechanismEnabled(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if (argc < 2 || argc > 3)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);
   const auto enabled = lua_toboolean(state, 2);
   std::optional<std::string> group;
   if (argc == 3)
   {
      group = lua_tostring(state, 3);
   }

   LevelScript::getCurrent()->setMechanismEnabled(search_pattern, enabled, group);
   return 0;
}

int32_t setMechanismVisible(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if (argc < 2 || argc > 3)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);
   const auto visible = lua_toboolean(state, 2);
   std::optional<std::string> group;
   if (argc == 3)
   {
      group = lua_tostring(state, 3);
   }

   LevelScript::getCurrent()->setMechanismVisible(search_pattern, visible, group);
   return 0;
}

int32_t flashMechanism(lua_State* state)
{
   if (lua_gettop(state) != 5)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);
   const auto red = static_cast<float>(lua_tonumber(state, 2));
   const auto green = static_cast<float>(lua_tonumber(state, 3));
   const auto blue = static_cast<float>(lua_tonumber(state, 4));
   const auto duration = static_cast<float>(lua_tonumber(state, 5));

   LevelScript::getCurrent()->flashMechanism(search_pattern, red, green, blue, duration);
   return 0;
}

int32_t setWaterPoolDepth(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if (argc != 2)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);
   const auto depth_px = static_cast<float>(lua_tonumber(state, 2));

   LevelScript::getCurrent()->setWaterPoolDepth(search_pattern, depth_px);
   return 0;
}

int32_t strikeThunderMechanism(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if (argc < 1 || argc > 4)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);

   // nil in the sample slot means "pick one at random", so a caller can give a volume without naming one
   std::optional<std::string> sample;
   if (argc >= 2 && !lua_isnoneornil(state, 2))
   {
      sample = lua_tostring(state, 2);
   }

   std::optional<float> volume;
   if (argc >= 3 && !lua_isnoneornil(state, 3))
   {
      volume = static_cast<float>(lua_tonumber(state, 3));
   }

   std::optional<std::string> group;
   if (argc == 4)
   {
      group = lua_tostring(state, 4);
   }

   LevelScript::getCurrent()->strikeThunderMechanism(search_pattern, sample, volume, group);
   return 0;
}

int32_t toggle(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if (argc < 1 || argc > 2)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);
   std::optional<std::string> group;
   if (argc == 2)
   {
      group = lua_tostring(state, 2);
   }

   LevelScript::getCurrent()->toggle(search_pattern, group);
   return 0;
}

int32_t getMechanismRect(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if (argc < 1 || argc > 2)
   {
      return 0;
   }

   const std::string search_pattern = lua_tostring(state, 1);
   std::optional<std::string> group;
   if (argc == 2)
   {
      group = lua_tostring(state, 2);
   }

   const auto rect = LevelScript::getCurrent()->getMechanismRect(search_pattern, group);
   if (!rect.has_value())
   {
      lua_pushnil(state);
      return 1;
   }

   lua_createtable(state, 0, 4);
   lua_pushnumber(state, rect->position.x);
   lua_setfield(state, -2, "x");
   lua_pushnumber(state, rect->position.y);
   lua_setfield(state, -2, "y");
   lua_pushnumber(state, rect->size.x);
   lua_setfield(state, -2, "width");
   lua_pushnumber(state, rect->size.y);
   lua_setfield(state, -2, "height");
   return 1;
}

int32_t getCameraCenter(lua_State* state)
{
   const auto camera_center = LevelScript::getCurrent()->getCameraCenter();
   lua_createtable(state, 0, 2);
   lua_pushnumber(state, camera_center.x);
   lua_setfield(state, -2, "x");
   lua_pushnumber(state, camera_center.y);
   lua_setfield(state, -2, "y");
   return 1;
}

int32_t getRestingCameraCenter(lua_State* state)
{
   const auto camera_center = LevelScript::getCurrent()->getRestingCameraCenter();
   lua_createtable(state, 0, 2);
   lua_pushnumber(state, camera_center.x);
   lua_setfield(state, -2, "x");
   lua_pushnumber(state, camera_center.y);
   lua_setfield(state, -2, "y");
   return 1;
}

int32_t clampCameraToRoom(lua_State* state)
{
   if (lua_gettop(state) != 2)
   {
      return 0;
   }

   const auto x_px = static_cast<float>(lua_tonumber(state, 1));
   const auto y_px = static_cast<float>(lua_tonumber(state, 2));
   const auto clamped = LevelScript::getCurrent()->clampCameraToRoom(x_px, y_px);

   lua_createtable(state, 0, 2);
   lua_pushnumber(state, clamped.x);
   lua_setfield(state, -2, "x");
   lua_pushnumber(state, clamped.y);
   lua_setfield(state, -2, "y");
   return 1;
}

int32_t showDialogue(lua_State* state)
{
   const auto argument_count = lua_gettop(state);
   if (argument_count < 1)
   {
      return 0;
   }

   if (lua_isstring(state, 1))
   {
      LevelScript::getCurrent()->showDialogue(lua_tostring(state, 1));
      return 0;
   }

   std::vector<Dialogue::DialogueItem> dialogue_items;
   for (auto argument_index = 1; argument_index <= argument_count; argument_index++)
   {
      if (!lua_istable(state, argument_index))
      {
         continue;
      }

      Dialogue::DialogueItem item;

      lua_getfield(state, argument_index, "message");
      if (lua_isstring(state, -1))
      {
         item._message = lua_tostring(state, -1);
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "text_color");
      if (lua_isstring(state, -1))
      {
         const auto rgba = TmxTools::color(lua_tostring(state, -1));
         item._text_color = sf::Color{rgba[0], rgba[1], rgba[2]};
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "bg_color");
      if (lua_isstring(state, -1))
      {
         const auto rgba = TmxTools::color(lua_tostring(state, -1));
         item._background_color = sf::Color{rgba[0], rgba[1], rgba[2]};
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "animate");
      if (lua_isboolean(state, -1))
      {
         item._animate_text = lua_toboolean(state, -1);
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "animate_speed");
      if (lua_isnumber(state, -1))
      {
         item._animate_text_speed = static_cast<float>(lua_tonumber(state, -1));
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "avatar");
      if (lua_isstring(state, -1))
      {
         item._avatar_path = lua_tostring(state, -1);
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "avatar_side");
      if (lua_isstring(state, -1))
      {
         const std::string avatar_side = lua_tostring(state, -1);
         item._avatar_side = (avatar_side == "right") ? MessageBoxAvatarSide::Right : MessageBoxAvatarSide::Left;
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "avatar_offset_x_px");
      if (lua_isnumber(state, -1))
      {
         item._avatar_offset_px.x = static_cast<float>(lua_tonumber(state, -1));
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "avatar_offset_y_px");
      if (lua_isnumber(state, -1))
      {
         item._avatar_offset_px.y = static_cast<float>(lua_tonumber(state, -1));
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "speaker_name");
      if (lua_isstring(state, -1))
      {
         item._speaker_name = lua_tostring(state, -1);
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "speaker_name_color");
      if (lua_isstring(state, -1))
      {
         const auto rgba = TmxTools::color(lua_tostring(state, -1));
         item._speaker_name_color = sf::Color{rgba[0], rgba[1], rgba[2]};
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "speaker_plate_color");
      if (lua_isstring(state, -1))
      {
         const auto rgba = TmxTools::color(lua_tostring(state, -1));
         item._speaker_plate_color = sf::Color{rgba[0], rgba[1], rgba[2]};
      }
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "x_px");
      const auto has_x = lua_isnumber(state, -1);
      const auto x_px = has_x ? static_cast<float>(lua_tonumber(state, -1)) : 0.0f;
      lua_pop(state, 1);

      lua_getfield(state, argument_index, "y_px");
      const auto has_y = lua_isnumber(state, -1);
      const auto y_px = has_y ? static_cast<float>(lua_tonumber(state, -1)) : 0.0f;
      lua_pop(state, 1);

      if (has_x && has_y)
      {
         item._pos = sf::Vector2f{x_px, y_px};
      }

      dialogue_items.push_back(item);
   }

   if (!dialogue_items.empty())
   {
      LevelScript::getCurrent()->showDialogue(std::move(dialogue_items));
   }

   return 0;
}

int32_t addPlayerSkill(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->addPlayerSkill(static_cast<int32_t>(lua_tointeger(state, 1)));
   return 0;
}

int32_t removePlayerSkill(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->removePlayerSkill(static_cast<int32_t>(lua_tointeger(state, 1)));
   return 0;
}

int32_t addPlayerHealth(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->addPlayerHealth(static_cast<int32_t>(lua_tointeger(state, 1)));
   return 0;
}

int32_t addPlayerHealthMax(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->addPlayerHealthMax(static_cast<int32_t>(lua_tointeger(state, 1)));
   return 0;
}

int32_t addAchievement(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->addAchievement(lua_tostring(state, 1));
   return 0;
}

int32_t hasAchievement(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   lua_pushboolean(state, LevelScript::getCurrent()->hasAchievement(lua_tostring(state, 1)));
   return 1;
}

int32_t addTreasure(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->addTreasure(lua_tostring(state, 1));
   return 0;
}

int32_t hasTreasure(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   lua_pushboolean(state, LevelScript::getCurrent()->hasTreasure(lua_tostring(state, 1)));
   return 1;
}

int32_t inventoryAdd(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->inventoryAdd(lua_tostring(state, 1));
   return 0;
}

int32_t inventoryRemove(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->inventoryRemove(lua_tostring(state, 1));
   return 0;
}

int32_t inventoryHas(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   lua_pushboolean(state, LevelScript::getCurrent()->inventoryHas(lua_tostring(state, 1)));
   return 1;
}

int32_t giveWeaponBow(lua_State* /*state*/)
{
   LevelScript::getCurrent()->giveWeaponBow();
   return 0;
}

int32_t giveWeaponGun(lua_State* /*state*/)
{
   LevelScript::getCurrent()->giveWeaponGun();
   return 0;
}

int32_t giveWeaponSword(lua_State* /*state*/)
{
   LevelScript::getCurrent()->giveWeaponSword();
   return 0;
}

int32_t writeLuaNodeProperty(lua_State* state)
{
   if (lua_gettop(state) != 3)
   {
      return 0;
   }

   LevelScript::getCurrent()->writeLuaNodeProperty(lua_tostring(state, 1), lua_tostring(state, 2), lua_tostring(state, 3));
   return 0;
}

int32_t setLuaNodeVisible(lua_State* state)
{
   if (lua_gettop(state) != 2)
   {
      return 0;
   }

   LevelScript::getCurrent()->setLuaNodeVisible(lua_tostring(state, 1), lua_toboolean(state, 2));
   return 0;
}

int32_t setLuaNodeActive(lua_State* state)
{
   if (lua_gettop(state) != 2)
   {
      return 0;
   }

   LevelScript::getCurrent()->setLuaNodeActive(lua_tostring(state, 1), lua_toboolean(state, 2));
   return 0;
}

int32_t playMusic(lua_State* state)
{
   if (lua_gettop(state) != 4)
   {
      return 0;
   }

   const auto filename = std::string(lua_tostring(state, 1));
   const auto transition_type = static_cast<MusicPlayerTypes::TransitionType>(lua_tointeger(state, 2));
   const auto transition_duration = std::chrono::milliseconds(lua_tointeger(state, 3));
   const auto post_action = static_cast<MusicPlayerTypes::PostPlaybackAction>(lua_tointeger(state, 4));

   LevelScript::getCurrent()->playMusic(filename, transition_type, transition_duration, post_action);
   return 0;
}

int32_t setLevelMusic(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->setLevelMusic(std::string(lua_tostring(state, 1)));
   return 0;
}

int32_t getCheckpoint(lua_State* state)
{
   lua_pushinteger(state, LevelScript::getCurrent()->getCheckpoint());
   return 1;
}

int32_t lockPlayerControls(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->lockPlayerControls(std::chrono::milliseconds{static_cast<int32_t>(lua_tointeger(state, 1))});
   return 0;
}

int32_t startPlayerHardLanding(lua_State* /*state*/)
{
   LevelScript::getCurrent()->startPlayerHardLanding();
   return 0;
}

int32_t lockPlayerOrientation(lua_State* state)
{
   if (lua_gettop(state) != 2)
   {
      return 0;
   }

   const auto duration = std::chrono::milliseconds{static_cast<int32_t>(lua_tointeger(state, 1))};
   const std::string orientation = lua_tostring(state, 2);
   LevelScript::getCurrent()->lockPlayerOrientation(duration, orientation == "left");
   return 0;
}

int32_t setCutsceneActive(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   const auto active = lua_toboolean(state, 1);
   if (active)
   {
      DisplayMode::getInstance().enqueueSet(Display::CutsceneActive);
   }
   else
   {
      DisplayMode::getInstance().enqueueUnset(Display::CutsceneActive);
   }
   return 0;
}

int32_t fadeOut(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->fadeOut(static_cast<float>(lua_tonumber(state, 1)));
   return 0;
}

int32_t fadeIn(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->fadeIn(static_cast<float>(lua_tonumber(state, 1)));
   return 0;
}

int32_t transitionPlayerTo(lua_State* state)
{
   if (lua_gettop(state) != 2)
   {
      return 0;
   }

   LevelScript::getCurrent()->transitionPlayerTo(static_cast<float>(lua_tonumber(state, 1)), static_cast<float>(lua_tonumber(state, 2)));
   return 0;
}

int32_t flashScreen(lua_State* state)
{
   if (lua_gettop(state) != 5)
   {
      return 0;
   }

   const auto red = static_cast<uint8_t>(lua_tointeger(state, 1));
   const auto green = static_cast<uint8_t>(lua_tointeger(state, 2));
   const auto blue = static_cast<uint8_t>(lua_tointeger(state, 3));
   const auto peak_intensity = static_cast<float>(lua_tonumber(state, 4));
   const auto duration_s = static_cast<float>(lua_tonumber(state, 5));

   LevelScript::getCurrent()->flashScreen(red, green, blue, peak_intensity, duration_s);
   return 0;
}

int32_t setAmbient(lua_State* state)
{
   if (lua_gettop(state) != 4)
   {
      return 0;
   }

   const auto r = static_cast<uint8_t>(lua_tointeger(state, 1));
   const auto g = static_cast<uint8_t>(lua_tointeger(state, 2));
   const auto b = static_cast<uint8_t>(lua_tointeger(state, 3));
   const auto a = static_cast<uint8_t>(lua_tointeger(state, 4));
   LevelScript::getCurrent()->setAmbient(sf::Color{r, g, b, a});
   return 0;
}

int32_t setZoomFactor(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->setZoomFactor(static_cast<float>(lua_tonumber(state, 1)));
   return 0;
}

int32_t boom(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if (argc != 4 && argc != 5)
   {
      return 0;
   }

   const auto x_factor = static_cast<float>(lua_tonumber(state, 1));
   const auto y_factor = static_cast<float>(lua_tonumber(state, 2));
   const auto intensity = static_cast<float>(lua_tonumber(state, 3));
   const auto duration_s = static_cast<float>(lua_tonumber(state, 4));
   const auto fade_out_share = (argc == 5) ? static_cast<float>(lua_tonumber(state, 5)) : 1.0f;

   LevelScript::getCurrent()->boom(x_factor, y_factor, intensity, duration_s, fade_out_share);
   return 0;
}

int32_t spawnBubbles(lua_State* state)
{
   const auto argc = lua_gettop(state);
   if ((argc < 3) || (argc > 5))
   {
      return 0;
   }

   const auto x = static_cast<float>(lua_tonumber(state, 1));
   const auto y = static_cast<float>(lua_tonumber(state, 2));
   const auto count = static_cast<int32_t>(lua_tointeger(state, 3));
   const auto spread_px = (argc >= 4) ? static_cast<float>(lua_tonumber(state, 4)) : RisingBubbles::default_spread_px;
   const auto duration_s = (argc == 5) ? static_cast<float>(lua_tonumber(state, 5)) : RisingBubbles::default_duration_s;

   LevelScript::getCurrent()->spawnBubbles(x, y, count, spread_px, duration_s);
   return 0;
}

int32_t playEventRecording(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   const char* filename = lua_tostring(state, 1);
   if (filename == nullptr)
   {
      return 0;
   }

   LevelScript::getCurrent()->playEventRecording(std::string(filename));
   return 0;
}

int32_t setCameraPosition(lua_State* state)
{
   if (lua_gettop(state) != 2)
   {
      return 0;
   }

   const auto x_px = static_cast<float>(lua_tonumber(state, 1));
   const auto y_px = static_cast<float>(lua_tonumber(state, 2));
   LevelScript::getCurrent()->setCameraPosition(x_px, y_px);
   return 0;
}

int32_t unlockCamera(lua_State* /*state*/)
{
   LevelScript::getCurrent()->unlockCamera();
   return 0;
}

int32_t setPlayerVisible(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->setPlayerVisible(lua_toboolean(state, 1));
   return 0;
}

int32_t setInfoLayerVisible(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->setHudVisible(lua_toboolean(state, 1));
   return 0;
}

int32_t nextLevel(lua_State* /*state*/)
{
   LevelScript::getCurrent()->nextLevel();
   return 0;
}

int32_t addSample(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->addSample(lua_tostring(state, 1));
   return 0;
}

int32_t playSound(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->playSound(lua_tostring(state, 1));
   return 0;
}

int32_t createSprite(lua_State* state)
{
   if (lua_gettop(state) != 6)
   {
      return 0;
   }

   const std::string name = lua_tostring(state, 1);
   const std::string animation_file = lua_tostring(state, 2);
   const std::string animation_id = lua_tostring(state, 3);
   const auto x_px = static_cast<float>(lua_tonumber(state, 4));
   const auto y_px = static_cast<float>(lua_tonumber(state, 5));
   const bool looped = lua_toboolean(state, 6);
   LevelScript::getCurrent()->createSprite(name, animation_file, animation_id, x_px, y_px, looped);
   return 0;
}

int32_t destroySprite(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   LevelScript::getCurrent()->destroySprite(lua_tostring(state, 1));
   return 0;
}

int32_t setSpriteAnimation(lua_State* state)
{
   if (lua_gettop(state) != 3)
   {
      return 0;
   }

   LevelScript::getCurrent()->setSpriteAnimation(lua_tostring(state, 1), lua_tostring(state, 2), lua_toboolean(state, 3));
   return 0;
}

int32_t setSpriteVisible(lua_State* state)
{
   if (lua_gettop(state) != 2)
   {
      return 0;
   }

   LevelScript::getCurrent()->setSpriteVisible(lua_tostring(state, 1), lua_toboolean(state, 2));
   return 0;
}

int32_t moveSpriteAtSpeed(lua_State* state)
{
   if (lua_gettop(state) != 5)
   {
      return 0;
   }

   const std::string name = lua_tostring(state, 1);
   const auto target_x = static_cast<float>(lua_tonumber(state, 2));
   const auto target_y = static_cast<float>(lua_tonumber(state, 3));
   const auto speed_px_per_s = static_cast<float>(lua_tonumber(state, 4));
   const std::string arrive_event = lua_tostring(state, 5);
   LevelScript::getCurrent()->moveSpriteAtSpeed(name, target_x, target_y, speed_px_per_s, arrive_event);
   return 0;
}

int32_t loadCutscene(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   const std::string path = lua_tostring(state, 1);
   const auto file_contents = AssetSource::readFile(path);
   if (!file_contents.has_value())
   {
      Log::Error() << "loadCutscene: cannot open " << path;
      return 0;
   }

   nlohmann::json json_data;
   try
   {
      json_data = nlohmann::json::parse(*file_contents);
   }
   catch (const std::exception& exception)
   {
      Log::Error() << "loadCutscene: parse error in " << path << ": " << exception.what();
      return 0;
   }

   lua_newtable(state);
   int32_t array_index = 1;
   for (const auto& entry : json_data)
   {
      lua_newtable(state);
      for (const auto& [key, value] : entry.items())
      {
         lua_pushstring(state, key.c_str());
         if (value.is_string())
         {
            lua_pushstring(state, value.get<std::string>().c_str());
         }
         else if (value.is_number_float())
         {
            lua_pushnumber(state, value.get<double>());
         }
         else if (value.is_number_integer())
         {
            lua_pushinteger(state, value.get<int64_t>());
         }
         else if (value.is_boolean())
         {
            lua_pushboolean(state, value.get<bool>() ? 1 : 0);
         }
         else
         {
            lua_pop(state, 1);
            continue;
         }
         lua_settable(state, -3);
      }
      lua_rawseti(state, -2, array_index);
      array_index++;
   }
   return 1;
}

int32_t debug(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   Log::Info() << lua_tostring(state, 1);
   return 0;
}

int32_t translate(lua_State* state)
{
   if (lua_gettop(state) != 1)
   {
      return 0;
   }

   const auto translated = tr(lua_tostring(state, 1));
   lua_pushstring(state, translated.c_str());
   return 1;
}

[[noreturn]] void error(lua_State* state, const char* /*scope*/)
{
   std::stringstream output_stream;
   output_stream << lua_tostring(state, -1);
   Log::Error() << output_stream.str();
   lua_pop(state, 1);
   exit(1);
}

}  // namespace LevelScriptCallbacks
