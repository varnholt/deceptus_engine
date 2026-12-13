------------------------------------------------------------------------------------------
-- Keen 4 poison slug: it crawls along the ground and hurts on touch.
------------------------------------------------------------------------------------------

local walker = require "data/scripts/enemies/keen4_walker"

walker.setup{
   sprite = "data/keen4/sprites/enemy_keen_slug.png",
   cell = {48, 48},
   frames = {right = 2, left = 2},
   speed_px_per_s = 56.0,
   frame_duration_s = 0.35,
   damage = 2
}
