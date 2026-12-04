#include "playercontrolstate.h"

#include "game/state/displaymode.h"
#include "game/state/gamestate.h"

namespace
{
// global callback for querying playback status - defaults to always returning false
PlayerControlState::PlaybackStatusQuery __playback_status_query = []() { return false; };

// global callback for querying whether a script has locked the controls - defaults to unlocked
PlayerControlState::ControlsLockedQuery __controls_locked_query = []() { return false; };

// global callback for querying whether a level has finished loading - defaults to ready
PlayerControlState::LevelReadyQuery __level_ready_query = []() { return true; };
}  // namespace

bool PlayerControlState::checkState()
{
   // if playback is active, always allow input
   if (__playback_status_query && __playback_status_query())
   {
      return true;
   }

   const auto& display_mode = DisplayMode::getInstance();
   if (display_mode.isAnySet(Display::Modal, Display::CameraPanorama))
   {
      return false;
   }

   if (__controls_locked_query && __controls_locked_query())
   {
      return false;
   }

   if (GameState::getInstance().getMode() != ExecutionMode::Running)
   {
      return false;
   }

   return true;
}

bool PlayerControlState::checkStateCpanOkay()
{
   // if playback is active, always allow input
   if (__playback_status_query && __playback_status_query())
   {
      return true;
   }

   const auto& display_mode = DisplayMode::getInstance();
   if (display_mode.isSet(Display::Modal))
   {
      return false;
   }

   if (__controls_locked_query && __controls_locked_query())
   {
      return false;
   }

   if (GameState::getInstance().getMode() != ExecutionMode::Running)
   {
      return false;
   }

   return true;
}

bool PlayerControlState::checkStateUseInventory()
{
   // this should always be strict, regardless of playback state
   const auto& display_mode = DisplayMode::getInstance();
   if (display_mode.isAnySet(Display::Modal, Display::IngameMenu, Display::CutsceneActive))
   {
      return false;
   }

   if (__controls_locked_query && __controls_locked_query())
   {
      return false;
   }

   // an item is handed to the level's script, and while a level loads that script is still being set up on the
   // loader thread
   if (__level_ready_query && !__level_ready_query())
   {
      return false;
   }

   if (GameState::getInstance().getMode() != ExecutionMode::Running)
   {
      return false;
   }

   return true;
}

void PlayerControlState::setPlaybackStatusQuery(const PlaybackStatusQuery& query_func)
{
   __playback_status_query = query_func;
}

void PlayerControlState::setControlsLockedQuery(const ControlsLockedQuery& query_func)
{
   __controls_locked_query = query_func;
}

void PlayerControlState::setLevelReadyQuery(const LevelReadyQuery& query_func)
{
   __level_ready_query = query_func;
}
