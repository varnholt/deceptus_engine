------------------------------------------------------------------------------------------
-- shared walking behaviour for the Keen 4 enemies.
--
-- The extractor gives every enemy a patrol path with two points on its own row of the
-- level. The enemy walks between them, turns around, and can hop on the way. Its sprite
-- sheet holds one row of cells: the right facing frames first, then the left facing ones.
--
-- A script turns this module into an enemy of its own:
--
--    local walker = require "data/scripts/enemies/keen4_walker"
--    walker.setup{
--       sprite = "data/keen4/sprites/enemy_keen_slug.png",
--       cell = {36, 36},
--       frames = {right = 2, left = 2},
--       speed_px_per_s = 24.0,
--       damage = 2
--    }
------------------------------------------------------------------------------------------

local walker = {}

local cell_width_px = 0
local cell_height_px = 0
local right_frames = 0
local left_frames = 0
local frame_duration_s = 0.15
local speed_px_per_s = 24.0
local hop_height_px = 0.0
local hop_period_s = 1.0

-- positions of the two ends of the patrol path, in pixels
local left_px = 0.0
local right_px = 0.0

local position_px = {x = 0.0, y = 0.0}
local rideable = false
local pixels_per_meter = 64.0

-- where the body was put last frame, so a rideable enemy can hand its speed to the physics
local body_px = nil
local path_ready = false
local walking_right = true
local elapsed_s = 0.0
local dead = false


------------------------------------------------------------------------------------------
-- the sprite frames are drawn centered on the node position, so the sprite is lifted
-- until its feet rest on the node position: that position is the ground line
local function place_sprite(dt)
   local index = 0

   if walking_right then
      index = math.floor(elapsed_s / frame_duration_s) % right_frames
   else
      index = right_frames + math.floor(elapsed_s / frame_duration_s) % left_frames
   end

   updateSpriteRect(0, index * cell_width_px, 0, cell_width_px, cell_height_px)

   -- the hop lifts the sprite and the collision box together, so an enemy in the air
   -- cannot hurt Keen on the ground below it
   local hop_px = 0.0
   if hop_height_px > 0.0 then
      hop_px = math.abs(math.sin(math.pi * elapsed_s / hop_period_s)) * hop_height_px
   end
   setSpriteOffset(0, 0, -cell_height_px / 2 - hop_px)

   -- setTransform takes a pixel position and an angle; it ignores calls without the angle
   setTransform(position_px.x, position_px.y - hop_px, 0.0)

   -- a body the player stands on needs a speed as well: the physics pushes him up with it, a
   -- body that only jumps from place to place would sink into him instead
   if rideable then
      local next_body_px = {x = position_px.x, y = position_px.y - hop_px}
      if body_px and dt and dt > 0.0 then
         setLinearVelocity(
            (next_body_px.x - body_px.x) / dt / pixels_per_meter,
            (next_body_px.y - body_px.y) / dt / pixels_per_meter
         )
      end
      body_px = next_body_px
   end
end


------------------------------------------------------------------------------------------
-- the node position is the ground line the enemy walks on, not the current height
local function set_ground_position(x_px, y_px)
   position_px.x = x_px
   position_px.y = y_px
   setTransform(x_px, y_px, 0.0)
end


------------------------------------------------------------------------------------------
local function walk(dt)
   if not path_ready then
      return
   end

   local target_px = walking_right and right_px or left_px
   local distance_px = target_px - position_px.x

   -- the ends of the path are half a tile apart or more, so a small remainder only
   -- means the enemy has reached its turning point
   if math.abs(distance_px) < speed_px_per_s * dt then
      set_ground_position(target_px, position_px.y)
      walking_right = not walking_right
      return
   end

   local step_px = speed_px_per_s * dt * (distance_px > 0.0 and 1.0 or -1.0)
   set_ground_position(position_px.x + step_px, position_px.y)
end


------------------------------------------------------------------------------------------
function walker.setup(config)
   cell_width_px = config.cell[1]
   cell_height_px = config.cell[2]
   right_frames = config.frames.right
   left_frames = config.frames.left
   frame_duration_s = config.frame_duration_s or frame_duration_s
   speed_px_per_s = config.speed_px_per_s or speed_px_per_s
   hop_height_px = config.hop_height_px or hop_height_px
   hop_period_s = config.hop_period_s or hop_period_s
   rideable = config.rideable or false

   -- the collision box of a harmful enemy only notices the player, it must not carry him: a
   -- sensor reports the touch without blocking, so Keen cannot stand on it. a rideable enemy
   -- is solid instead and moves its body itself, so Keen stands on it and rides along
   if rideable then
      _G.properties = {
         sprite = config.sprite,
         kinematic_body = true,
         walk_through = false,
         damage = config.damage
      }
   else
      _G.properties = {
         sprite = config.sprite,
         static_body = true,
         damage = config.damage,
         sensor = true
      }
   end

   _G.initialize = function()
      if rideable then
         -- the box sits on the ground line and is as big as the drawn ball, so Keen stands on its top
         local half_width_m = cell_width_px / 2 / pixels_per_meter
         local half_height_m = cell_height_px / 2 / pixels_per_meter
         addShapeRect(half_width_m, half_height_m, 0.0, -half_height_m)
      else
         addShapeRect(0.4, 0.4, 0.0, 0.0)
      end
      addHitbox(-cell_width_px / 2, -cell_height_px, cell_width_px, cell_height_px)
      setZ(19)
      place_sprite()
   end

   _G.retrieveProperties = function()
      updateProperties(properties)
   end

   _G.movedTo = function(x, y)
      position_px.x = x
      position_px.y = y
   end

   _G.setPath = function(_, table)
      if #table < 4 then
         return
      end

      left_px = math.min(table[1], table[3])
      right_px = math.max(table[1], table[3])
      position_px.y = table[2]
      path_ready = true
   end

   _G.update = function(dt)
      if dead then
         return
      end

      elapsed_s = elapsed_s + dt
      walk(dt)
      place_sprite(dt)
   end

   -- one raygun shot is enough, as in the original game
   _G.hit = function(damage, hitbox)
      if dead then
         return
      end

      dead = true
      die()
   end
end


return walker
