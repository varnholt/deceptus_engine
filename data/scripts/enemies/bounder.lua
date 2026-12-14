------------------------------------------------------------------------------------------
-- Keen 4 bounder: a red ball that bounces along the ground. it never hurts Keen: he can
-- stand on it and ride its bounce up to a higher ledge.
------------------------------------------------------------------------------------------

local walker = require "data/scripts/enemies/keen4_walker"

walker.setup{
   sprite = "data/keen4/sprites/enemy_keen_bounder.png",
   cell = {48, 46},
   frames = {right = 2, left = 2},
   speed_px_per_s = 123.0,
   frame_duration_s = 0.2,
   -- the original ball bounces about one and a half tiles high
   hop_height_px = 48.0,
   hop_period_s = 0.7,
   rideable = true,
   damage = 0
}
