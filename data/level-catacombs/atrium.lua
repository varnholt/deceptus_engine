-- the atrium, the anglerfish's room: an iron door on either side, open until the player first steps in; then both
-- slam shut and stay shut, they need an item nobody has. beaten, the fish leaves the wetsuit, which lets the player
-- dive through the tunnel at the bottom right; the lever where the tunnel comes out opens both doors for good.
-- dying puts the player back at the checkpoint in front of the left door, with the level as it was at the start.
-- the fish wakes when the player first steps onto one of the three stones (or swims).
-- once the player has the wetsuit, the fish was beaten: it stays gone, and the doors no longer shut.
-- the fight has its own music: it fades in as the fish wakes and fades out when the fish dies, then the room's
-- music plays again.
-- require this from the catacombs level script:
--
--    local atrium = require "data/level-catacombs/atrium"
--
--    function update(dt)
--       if (not _initialized) then
--          atrium.init()
--       end
--    end
--
--    function mechanismEvent(object_id, group_id, event_name, value)
--       atrium.mechanismEvent(object_id, event_name, value)
--    end
--
--    function playerCollidesWithSensorRect(rect_id)
--       if (atrium.playerCollidesWithSensorRect(rect_id)) then
--          return
--       end
--    end
--
-- init() registers the sensor rect and talks to the fish, which needs the engine's mechanism lookup, so it belongs in
-- the level script's first update tick rather than in initialize().

local music_zones = require "data/scripts/music_zones"
local water_barriers = require "data/level-catacombs/water_barriers"

local Atrium = {}

local DOORS = "atrium_door_(left|right)"
local ENTERED_SENSOR = "atrium_entered"
local STONES_SENSOR = "atrium_stones"        -- over the three stones: stepping onto one wakes the fish
local LEVER = "atrium_lever"
local FISH = "angler"
local DOORS_UNLOCKED_PROGRESS = "catacombs_atrium_doors_unlocked"
local FIGHT_TRACK = "data/music/boss_track_muffler_big_fish.ogg"
local FIGHT_TRACK_CROSSFADE_MS = 1500
local FIGHT_TRACK_FADE_OUT_MS = 4000

local _shut = false
local _fish_woken = false


------------------------------------------------------------------------------------------------------------------------
local function isFishBeaten()
   return water_barriers.hasWetsuit()
end


------------------------------------------------------------------------------------------------------------------------
function Atrium.init()
   addSensorRectCallback(ENTERED_SENSOR)
   addSensorRectCallback(STONES_SENSOR)

   if (isFishBeaten()) then
      writeLuaNodeProperty(FISH, "beaten", "true")
   end
end


------------------------------------------------------------------------------------------------------------------------
function Atrium.playerCollidesWithSensorRect(rect_id)
   if (rect_id == STONES_SENSOR) then
      if (not _fish_woken) then
         writeLuaNodeProperty(FISH, "wake", "true")
         _fish_woken = true
      end
      return true
   end

   if (rect_id ~= ENTERED_SENSOR) then
      return false
   end

   if ((not _shut) and (not isFishBeaten()) and (not progress.completed(DOORS_UNLOCKED_PROGRESS))) then
      setMechanismEnabled(DOORS, false, "doors")
      _shut = true
   end

   return true
end


------------------------------------------------------------------------------------------------------------------------
function Atrium.mechanismEvent(object_id, event_name, value)
   if ((object_id == FISH) and (event_name == "fight")) then
      if (value == "started") then
         music_zones.startEncounterTrack(FIGHT_TRACK, FIGHT_TRACK_CROSSFADE_MS)
      elseif (value == "over") then
         music_zones.endEncounterTrack(FIGHT_TRACK_FADE_OUT_MS)
      end
      return
   end

   if ((object_id ~= LEVER) or (event_name ~= "state")) then
      return
   end

   -- the lever only opens: pulled back, the doors stay open
   if (value == "on") then
      setMechanismEnabled(DOORS, true, "doors")
      progress.complete(DOORS_UNLOCKED_PROGRESS)
   end
end


return Atrium
