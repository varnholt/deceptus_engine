------------------------------------------------------------------------------------------
-- Keen 4 bounder: a red ball that bounces along the ground and hurts on touch.
------------------------------------------------------------------------------------------

local walker = require "data/scripts/enemies/keen4_walker"

walker.setup{
   sprite = "data/keen4/sprites/enemy_keen_bounder.png",
   cell = {48, 46},
   frames = {right = 2, left = 2},
   speed_px_per_s = 123.0,
   frame_duration_s = 0.2,
   hop_height_px = 27.0,
   hop_period_s = 0.7,
   damage = 3
}
