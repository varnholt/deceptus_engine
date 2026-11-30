-- the water barriers: currents that push the player back up before they dive too deep, and the rect that keeps them
-- out of the atrium's depths, where the tunnel out of it begins. the wetsuit lifts all of them, for good: it is in
-- the inventory from its pickup on, also after dying and in a loaded game. picking it up, adam says so.
-- require this from the catacombs level script:
--
--    local water_barriers = require "data/level-catacombs/water_barriers"
--
--    function update(dt)
--       if (not _initialized) then
--          water_barriers.init()
--       end
--    end
--
--    function playerReceivedExtra(extra)
--       if (water_barriers.playerReceivedExtra(extra)) then
--          return
--       end
--    end
--
-- init() switches mechanisms, which needs the engine's mechanism lookup, so it belongs in the level script's first
-- update tick rather than in initialize().

local WaterBarriers = {}

-- the extra the atrium's anglerfish leaves behind (spawn_required, spawned by angler.lua's drop property)
local WETSUIT = "wetsuit"
local CURRENTS = "wind_0[1-4]"
local DEPTH_BARRIERS = "no_swimming_under_stones"
local WETSUIT_DIALOGUE = "wetsuit_acquired"


------------------------------------------------------------------------------------------------------------------------
local function lift()
   setMechanismEnabled(CURRENTS, false, "wind")
   setMechanismEnabled(DEPTH_BARRIERS, false, "blocking_rects")
end


------------------------------------------------------------------------------------------------------------------------
function WaterBarriers.hasWetsuit()
   return inventoryHas(WETSUIT)
end


------------------------------------------------------------------------------------------------------------------------
function WaterBarriers.init()
   if (WaterBarriers.hasWetsuit()) then
      lift()
   end
end


------------------------------------------------------------------------------------------------------------------------
function WaterBarriers.playerReceivedExtra(extra)
   if (extra ~= WETSUIT) then
      return false
   end

   lift()
   showDialogue(WETSUIT_DIALOGUE)
   return true
end


return WaterBarriers
