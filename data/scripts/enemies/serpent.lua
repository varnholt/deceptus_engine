------------------------------------------------------------------------------------------------------------------------
-- The atrium serpent: an armoured eel whose head is stuck in a drowned diver's brass helmet. It lurks in the
-- water, rises beside the player and bites. When a bite misses, the head is stuck for a moment and the lure
-- over its jaws (the only weak spot) can be struck; three hits end a phase, three phases kill it. Sword hits on
-- the helmet and the armour plates only clank.
--
-- Level object: a rectangle over the pool, its top edge on the water surface; the serpent rises anywhere
-- along its width.
--
-- Sprites come from enemy_serpent.png (tools/pixelart, assets/catacombs/serpent.json): the head at nine
-- angles from -90 to 90 degrees facing right, jaw closed or open, body and tail plates at the same angles, the
-- lit bulb on its own. Left-facing frames are the right-facing ones mirrored.
------------------------------------------------------------------------------------------------------------------------
require "data/scripts/enemies/constants"
v2d = require "data/scripts/enemies/vectorial2"
local frames = require "data/scripts/enemies/serpent_frames"


------------------------------------------------------------------------------------------------------------------------
properties = {
   static_body = true,
   sprite = "data/sprites/enemy_serpent.png",
   damage = 0
}


------------------------------------------------------------------------------------------------------------------------
-- look
local ANGLE_STEP_DEG = 22.5           -- the sheet's angles: -90 to 90 in these steps
local MAX_FRAME_ANGLE_DEG = 90.0
local LURE_OFFSET_X_PX = 30.0         -- the bulb's centre from the helmet's centre, head facing right at 0 degrees
local LURE_OFFSET_Y_PX = -21.5
local NECK_BACK_PX = 34               -- how far behind the helmet's centre the first plate sits
local PLATE_SPACING_PX = 15           -- plates overlap, each covers the front of the one behind it
local PLATE_COUNT = 8
local TAIL_SPACING_PX = 11
local TAIL_COUNT = 3
local TRAIL_STEP_PX = 3               -- the head's path is recorded every few pixels; the body follows it
local SERPENT_Z = 24                  -- in front of the player, behind the water (26), so it is tinted under water

-- body and hitboxes (pixels, relative to the helmet's centre)
local HELMET_RADIUS_M = 19.0 / 48.0
local HELMET_HITBOX_PX = 36
local PLATE_HITBOX_PX = 26
local PLATE_HITBOX_COUNT = 4
local LURE_HITBOX_PX = 16

-- the fight
local HITS_PER_PHASE = 3
local BITE_DAMAGE = 1                 -- only the lunge hurts: the stuck head must be safe to stand beside
local PHASES = {
   {lurk_s = 2.2, tell_s = 0.8, windup_s = 0.5, lunge_px_per_s = 380, stuck_s = 1.6, bites = 1},
   {lurk_s = 1.7, tell_s = 0.7, windup_s = 0.4, lunge_px_per_s = 460, stuck_s = 1.4, bites = 1},
   {lurk_s = 1.3, tell_s = 0.6, windup_s = 0.3, lunge_px_per_s = 540, stuck_s = 1.2, bites = 2},
}
local RISE_S = 0.6
local RISE_SIDE_PX = 70               -- the head comes up this far from the player, towards the pool's middle
local RISE_HEIGHT_PX = 70             -- above the surface
local SUBMERGED_DEPTH_PX = 60
local LUNGE_REACH_PX = 170
local LUNGE_OVERSHOOT_PX = 16
local RECOIL_S = 0.3                  -- between the two bites of a double bite
local RETREAT_S = 0.7
local HURT_S = 0.8
local SINK_S = 2.5
local DEFAULT_POOL_WIDTH_PX = 384     -- when the object has no width
local TELL_BUBBLE_COUNT = 12          -- bubbles where the head will come up
local TELL_BUBBLE_SPREAD_PX = 24
local RECOIL_TOWARDS_RISE = 0.6       -- how far back towards where it rose the head draws between two bites
local THRASH_PX = 3                   -- the head's shake when hurt
local THRASH_RAD_PER_S = 40.0
local TRAIL_SPARE_PX = 40             -- recorded beyond the tail's end

-- the lure: dimmer with every hit, full before a bite
local LURE_DIM_PER_HIT = 0.22
local LURE_MIN_ALPHA = 0.35
local LURE_PULSE_HZ = 6.0

local CLANK_SAMPLE = "arrow_hit_1.ogg"
local LURE_HIT_SAMPLE = "arrow_hit_2.ogg"


------------------------------------------------------------------------------------------------------------------------
-- state
State = {Lurk = 1, Tell = 2, Rise = 3, Windup = 4, Lunge = 5, Recoil = 6, Stuck = 7, Retreat = 8, Hurt = 9, Sink = 10}

mStartPosition = v2d.Vector2D(0, 0)
mPlayerPosition = v2d.Vector2D(0, 0)
mPoolWidthPx = DEFAULT_POOL_WIDTH_PX
mState = State.Lurk
mStateTime = 0
mPhase = 1
mPhaseHits = 0
mBitesLeft = 0
mBitPlayer = false
mHead = v2d.Vector2D(0, 0)
mHeadAngleDeg = 90.0
mMoveFrom = v2d.Vector2D(0, 0)
mMoveTo = v2d.Vector2D(0, 0)
mRiseX = 0
mTrail = {}
mElapsed = 0
mVisible = false

-- sprite ids: the tail's end is drawn first, the head and its bulb last
mBodySpriteIds = {}
mHeadSpriteId = 0
mBulbSpriteId = 0

-- hitbox ids
mHelmetHitbox = 0
mLureHitbox = 0
mPlateHitboxes = {}


------------------------------------------------------------------------------------------------------------------------
-- small helpers
local function clamp(value, low, high)
   return math.max(low, math.min(high, value))
end

local function lerp(a, b, t)
   return a + (b - a) * t
end

local function easeInOut(t)
   return t * t * (3.0 - 2.0 * t)
end

local function round(value)
   return math.floor(value + 0.5)
end

-- the object's position is its rectangle's top left corner
local function surfaceY()
   return mStartPosition:getY()
end

local function poolLeft()
   return mStartPosition:getX()
end

local function poolRight()
   return mStartPosition:getX() + mPoolWidthPx
end

local function poolMiddle()
   return mStartPosition:getX() + mPoolWidthPx / 2
end

local function phase()
   return PHASES[mPhase]
end

local function enter(state)
   mState = state
   mStateTime = 0
end


------------------------------------------------------------------------------------------------------------------------
-- frames
local function angleTag(angle_deg)
   local tenths = round(math.abs(angle_deg) * 10)
   return string.format("%s%04d", (angle_deg < 0) and "m" or "p", tenths)
end

-- a screen angle (degrees, counter-clockwise, 0 = right) as (frame angle facing right, facing left)
local function frameAngle(angle_deg)
   local facing_left = math.cos(math.rad(angle_deg)) < 0.0
   local a = facing_left and (180.0 - angle_deg) or angle_deg
   a = math.fmod(a + 540.0, 360.0) - 180.0
   a = clamp(a, -MAX_FRAME_ANGLE_DEG, MAX_FRAME_ANGLE_DEG)
   return round(a / ANGLE_STEP_DEG) * ANGLE_STEP_DEG, facing_left
end

local function showFrame(sprite_id, name, facing_left, offset_x, offset_y)
   local rect = frames[name]
   updateSpriteRect(sprite_id, rect.x, rect.y, rect.w, rect.h)
   if (facing_left) then
      -- mirrored about the frame's right edge, so it covers the same area as unmirrored
      setSpriteScale(sprite_id, -1.0, 1.0)
      setSpriteOrigin(sprite_id, rect.w, 0)
   else
      setSpriteScale(sprite_id, 1.0, 1.0)
      setSpriteOrigin(sprite_id, 0, 0)
   end
   setSpriteOffset(sprite_id, round(offset_x), round(offset_y))
end


------------------------------------------------------------------------------------------------------------------------
-- the body follows the path the head took
local function resetTrail(from_x, from_y)
   -- the body hangs straight down into the water below the head
   mTrail = {}
   local length = NECK_BACK_PX + PLATE_COUNT * PLATE_SPACING_PX + TAIL_COUNT * TAIL_SPACING_PX + TRAIL_SPARE_PX
   for d = 0, length, TRAIL_STEP_PX do
      table.insert(mTrail, v2d.Vector2D(from_x, from_y + d))
   end
end

local function recordTrail()
   local newest = mTrail[1]
   local dx = mHead:getX() - newest:getX()
   local dy = mHead:getY() - newest:getY()
   if ((dx * dx + dy * dy) >= (TRAIL_STEP_PX * TRAIL_STEP_PX)) then
      table.insert(mTrail, 1, v2d.Vector2D(mHead:getX(), mHead:getY()))
      table.remove(mTrail)
   end
end

-- the point on the head's path at distance px behind the head, and the body's heading there (screen degrees)
local function trailPoint(distance_px)
   local previous = mHead
   local travelled = 0
   for i = 1, #mTrail do
      local point = mTrail[i]
      local dx = previous:getX() - point:getX()
      local dy = previous:getY() - point:getY()
      local step = math.sqrt(dx * dx + dy * dy)
      if ((step > 0.0) and ((travelled + step) >= distance_px)) then
         local t = (distance_px - travelled) / step
         local x = previous:getX() - dx * t
         local y = previous:getY() - dy * t
         return x, y, math.deg(math.atan(-dy, dx))
      end
      travelled = travelled + step
      previous = point
   end
   return previous:getX(), previous:getY(), 90.0
end


------------------------------------------------------------------------------------------------------------------------
-- drawing
local function lureAlpha()
   local base = math.max(LURE_MIN_ALPHA, 1.0 - LURE_DIM_PER_HIT * mPhaseHits)
   if ((mState == State.Windup) or (mState == State.Lunge)) then
      return 1.0
   end
   if (mState == State.Stuck) then
      -- it flickers while it can be struck
      return base * (0.75 + 0.25 * math.sin(mElapsed * LURE_PULSE_HZ * 2.0 * math.pi))
   end
   if (mState == State.Sink) then
      return base * (1.0 - clamp(mStateTime / SINK_S, 0.0, 1.0))
   end
   return base
end

local function isJawOpen()
   return (mState == State.Windup) or (mState == State.Lunge) or (mState == State.Hurt)
end

local function setVisible(visible)
   mVisible = visible
   for _, id in ipairs(mBodySpriteIds) do
      setSpriteVisible(id, visible)
   end
   setSpriteVisible(mHeadSpriteId, visible)
   setSpriteVisible(mBulbSpriteId, visible)
end

local function drawSerpent()
   local head_angle, head_left = frameAngle(mHeadAngleDeg)
   local jaw = isJawOpen() and "open" or "closed"
   showFrame(mHeadSpriteId, string.format("head_%s_out_%s", jaw, angleTag(head_angle)), head_left, 0, 0)

   -- the bulb at the lure's end, turned with the head frame (not the exact angle, so it stays on the stalk)
   local a = math.rad(head_angle)
   local bulb_x = LURE_OFFSET_X_PX * math.cos(a) + LURE_OFFSET_Y_PX * math.sin(a)
   local bulb_y = -LURE_OFFSET_X_PX * math.sin(a) + LURE_OFFSET_Y_PX * math.cos(a)
   if (head_left) then
      bulb_x = -bulb_x
   end
   showFrame(mBulbSpriteId, "bulb_lit", false, bulb_x, bulb_y)
   -- the bulb's brightness is its alpha, so it decides its visibility too
   setSpriteColor(mBulbSpriteId, 255, 255, 255, mVisible and round(255 * lureAlpha()) or 0)
   setHitboxOffset(mLureHitbox, round(bulb_x - LURE_HITBOX_PX / 2), round(bulb_y - LURE_HITBOX_PX / 2))

   for k, id in ipairs(mBodySpriteIds) do
      local is_tail = k > PLATE_COUNT
      local distance = NECK_BACK_PX + math.min(k - 1, PLATE_COUNT) * PLATE_SPACING_PX
      if (is_tail) then
         distance = distance + (k - 1 - PLATE_COUNT) * TAIL_SPACING_PX
      end
      local x, y, heading = trailPoint(distance)
      local angle, left = frameAngle(heading)
      local part = is_tail and "tail" or "segment"
      local offset_x = x - mHead:getX()
      local offset_y = y - mHead:getY()
      showFrame(id, string.format("%s_%s", part, angleTag(angle)), left, offset_x, offset_y)
      if (k <= PLATE_HITBOX_COUNT) then
         setHitboxOffset(mPlateHitboxes[k], round(offset_x - PLATE_HITBOX_PX / 2), round(offset_y - PLATE_HITBOX_PX / 2))
      end
   end
end


------------------------------------------------------------------------------------------------------------------------
-- moving the head
local function moveHead(x, y, keep_angle)
   local dx = x - mHead:getX()
   local dy = y - mHead:getY()
   if ((not keep_angle) and ((dx * dx + dy * dy) > 0.25)) then
      mHeadAngleDeg = math.deg(math.atan(-dy, dx))
   end
   mHead = v2d.Vector2D(x, y)
   recordTrail()
end

local function glide(duration_s)
   local t = easeInOut(clamp(mStateTime / duration_s, 0.0, 1.0))
   moveHead(lerp(mMoveFrom:getX(), mMoveTo:getX(), t), lerp(mMoveFrom:getY(), mMoveTo:getY(), t))
   return mStateTime >= duration_s
end

local function startMove(to_x, to_y)
   mMoveFrom = v2d.Vector2D(mHead:getX(), mHead:getY())
   mMoveTo = v2d.Vector2D(to_x, to_y)
end

local function setHittable(body, lure)
   setHitboxEnabled(mHelmetHitbox, body)
   for _, id in ipairs(mPlateHitboxes) do
      setHitboxEnabled(id, body)
   end
   setHitboxEnabled(mLureHitbox, lure)
end


------------------------------------------------------------------------------------------------------------------------
-- the fight, one function per state; each returns when its state is over
local function startTell()
   -- rise beside the player, on the side towards the pool's middle
   local towards_middle = (mPlayerPosition:getX() < poolMiddle()) and 1 or -1
   mRiseX = clamp(mPlayerPosition:getX() + towards_middle * RISE_SIDE_PX, poolLeft(), poolRight())
   spawnBubbles(mRiseX, surfaceY(), TELL_BUBBLE_COUNT, TELL_BUBBLE_SPREAD_PX, phase().tell_s)
   playSample("underwater_bubbles.ogg", 0.6)
   enter(State.Tell)
end

local function startRise()
   mHead = v2d.Vector2D(mRiseX, surfaceY() + SUBMERGED_DEPTH_PX)
   mHeadAngleDeg = 90.0
   resetTrail(mHead:getX(), mHead:getY())
   startMove(mRiseX, surfaceY() - RISE_HEIGHT_PX)
   setVisible(true)
   setActive(true)
   setHittable(true, false)
   playSample("splash.ogg", 0.8)
   mBitesLeft = phase().bites
   enter(State.Rise)
end

local function startLunge()
   -- at where the player is now, a little beyond, but not further than the neck reaches
   local dx = mPlayerPosition:getX() - mHead:getX()
   local dy = mPlayerPosition:getY() - mHead:getY()
   local length = math.max(1.0, math.sqrt(dx * dx + dy * dy))
   local reach = math.min(length + LUNGE_OVERSHOOT_PX, LUNGE_REACH_PX)
   startMove(mHead:getX() + dx / length * reach, mHead:getY() + dy / length * reach)
   mBitPlayer = false
   mBitesLeft = mBitesLeft - 1
   setDamage(BITE_DAMAGE)
   enter(State.Lunge)
end

local function startRetreat()
   -- back the way it came, into the water where it rose, not through the bank it bit
   startMove(mRiseX, surfaceY() + SUBMERGED_DEPTH_PX)
   setHittable(false, false)
   enter(State.Retreat)
end

local function updateFight(dt)
   mStateTime = mStateTime + dt

   if (mState == State.Lurk) then
      if (mStateTime >= phase().lurk_s) then
         startTell()
      end

   elseif (mState == State.Tell) then
      if (mStateTime >= phase().tell_s) then
         startRise()
      end

   elseif (mState == State.Rise) then
      if (glide(RISE_S)) then
         enter(State.Windup)
      end

   elseif (mState == State.Windup) then
      -- the head draws back and turns to the player before it strikes
      local dx = mPlayerPosition:getX() - mHead:getX()
      local dy = mPlayerPosition:getY() - mHead:getY()
      mHeadAngleDeg = math.deg(math.atan(-dy, dx))
      if (mStateTime >= phase().windup_s) then
         startLunge()
      end

   elseif (mState == State.Lunge) then
      local distance = math.sqrt((mMoveTo:getX() - mMoveFrom:getX()) ^ 2 + (mMoveTo:getY() - mMoveFrom:getY()) ^ 2)
      local done = glide(math.max(0.1, distance / phase().lunge_px_per_s))
      if (mBitPlayer or done) then
         setDamage(0)
      end
      if (mBitPlayer) then
         startRetreat()
      elseif (done) then
         if (mBitesLeft > 0) then
            startMove(lerp(mHead:getX(), mRiseX, RECOIL_TOWARDS_RISE), surfaceY() - RISE_HEIGHT_PX)
            enter(State.Recoil)
         else
            setHittable(true, true)
            enter(State.Stuck)
         end
      end

   elseif (mState == State.Recoil) then
      if (glide(RECOIL_S)) then
         enter(State.Windup)
      end

   elseif (mState == State.Stuck) then
      if (mStateTime >= phase().stuck_s) then
         startRetreat()
      end

   elseif (mState == State.Hurt) then
      -- it thrashes, then dives
      moveHead(mMoveFrom:getX() + THRASH_PX * math.sin(mStateTime * THRASH_RAD_PER_S), mMoveFrom:getY(), true)
      if (mStateTime >= HURT_S) then
         if (mPhase > #PHASES) then
            startMove(mHead:getX(), surfaceY() + SUBMERGED_DEPTH_PX * 2)
            enter(State.Sink)
         else
            startRetreat()
         end
      end

   elseif (mState == State.Retreat) then
      if (glide(RETREAT_S)) then
         setVisible(false)
         setActive(false)
         enter(State.Lurk)
      end

   elseif (mState == State.Sink) then
      if (glide(SINK_S)) then
         die()
      end
   end
end


------------------------------------------------------------------------------------------------------------------------
function initialize()
   addShapeCircle(HELMET_RADIUS_M, 0.0, 0.0)
   addSample(CLANK_SAMPLE)
   addSample(LURE_HIT_SAMPLE)
   addSample("splash.ogg")
   addSample("underwater_bubbles.ogg")
   setZ(SERPENT_Z)

   -- sprite 0 exists already; the body's last tail plate is drawn first
   local body_count = PLATE_COUNT + TAIL_COUNT
   for _ = 1, body_count + 1 do
      addSprite()
   end
   for k = 1, body_count do
      mBodySpriteIds[k] = body_count - k
   end
   mHeadSpriteId = body_count
   mBulbSpriteId = body_count + 1

   local half = HELMET_HITBOX_PX / 2
   mHelmetHitbox = addHitbox(-half, -half, HELMET_HITBOX_PX, HELMET_HITBOX_PX)
   for k = 1, PLATE_HITBOX_COUNT do
      mPlateHitboxes[k] = addHitbox(0, 0, PLATE_HITBOX_PX, PLATE_HITBOX_PX)
   end
   mLureHitbox = addHitbox(0, 0, LURE_HITBOX_PX, LURE_HITBOX_PX)

   mHead = v2d.Vector2D(poolMiddle(), surfaceY() + SUBMERGED_DEPTH_PX)
   resetTrail(mHead:getX(), mHead:getY())
   setHittable(false, false)
   setVisible(false)
   setActive(false)
   enter(State.Lurk)
end


------------------------------------------------------------------------------------------------------------------------
function update(dt)
   mElapsed = mElapsed + dt
   updateFight(dt)
   setTransform(mHead:getX(), mHead:getY(), 0.0)
   drawSerpent()
end


------------------------------------------------------------------------------------------------------------------------
function hit(damage, hitbox)
   if ((hitbox ~= mLureHitbox) or (mState ~= State.Stuck)) then
      playSample(CLANK_SAMPLE, 0.7)
      return
   end

   playSample(LURE_HIT_SAMPLE, 1.0)
   mPhaseHits = mPhaseHits + 1
   if (mPhaseHits >= HITS_PER_PHASE) then
      mPhase = mPhase + 1
      mPhaseHits = 0
      mMoveFrom = v2d.Vector2D(mHead:getX(), mHead:getY())
      setHittable(false, false)
      enter(State.Hurt)
   end
end


------------------------------------------------------------------------------------------------------------------------
function collisionWithPlayer()
   if (mState == State.Lunge) then
      mBitPlayer = true
   end
end


------------------------------------------------------------------------------------------------------------------------
function writeProperty(parameter, value)
   if ((parameter == "region_width_px") and (tonumber(value) > 0)) then
      mPoolWidthPx = tonumber(value)
   end
end


------------------------------------------------------------------------------------------------------------------------
function setPath(name, table)
end


------------------------------------------------------------------------------------------------------------------------
function retrieveProperties()
   updateProperties(properties)
end


------------------------------------------------------------------------------------------------------------------------
function setStartPosition(x, y)
   mStartPosition = v2d.Vector2D(x, y)
end


------------------------------------------------------------------------------------------------------------------------
function movedTo(x, y)
end


------------------------------------------------------------------------------------------------------------------------
function playerMovedTo(x, y)
   mPlayerPosition = v2d.Vector2D(x, y)
end


------------------------------------------------------------------------------------------------------------------------
function timeout(id)
end
