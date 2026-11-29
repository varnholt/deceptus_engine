-- the atrium's iron door: open until the player first steps into the atrium, where the anglerfish lives; then it
-- slams shut behind them and stays shut. it needs an item nobody has, so it cannot be opened from either side.
-- dying puts the player back at the checkpoint in front of it, with the level and the door as they were at the start.
-- require this from the catacombs level script:
--
--    local atrium_door = require "data/level-catacombs/atrium_door"
--
--    function update(dt)
--       if (not _initialized) then
--          atrium_door.init()
--       end
--    end
--
--    function playerCollidesWithSensorRect(rect_id)
--       if (atrium_door.playerCollidesWithSensorRect(rect_id)) then
--          return
--       end
--    end
--
-- init() registers the sensor rect, which needs the engine's mechanism lookup, so it belongs in the level script's
-- first update tick rather than in initialize().

local AtriumDoor = {}

local DOOR = "atrium_door"
local ENTERED_SENSOR = "atrium_entered"

local _shut = false


------------------------------------------------------------------------------------------------------------------------
function AtriumDoor.init()
   addSensorRectCallback(ENTERED_SENSOR)
end


------------------------------------------------------------------------------------------------------------------------
function AtriumDoor.playerCollidesWithSensorRect(rect_id)
   if (rect_id ~= ENTERED_SENSOR) then
      return false
   end

   if (not _shut) then
      setMechanismEnabled(DOOR, false, "doors")
      _shut = true
   end

   return true
end


return AtriumDoor
