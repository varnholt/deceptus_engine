------------------------------------------------------------------------------------------
-- Keen 4 lick: it hops along the ground and bites on touch.
------------------------------------------------------------------------------------------

local walker = require "data/scripts/enemies/keen4_walker"

walker.setup{
   sprite = "data/keen4/sprites/enemy_keen_lick.png",
   cell = {48, 32},
   frames = {right = 4, left = 4},
   speed_px_per_s = 83.0,
   frame_duration_s = 0.16,
   hop_height_px = 13.0,
   hop_period_s = 0.9,
   damage = 2
}
