------------------------------------------------------------------------------------------------------------------------
-- The atrium serpent: an armoured eel whose head is stuck in a drowned diver's brass helmet. It lurks in one
-- pool, leaps out over the stone or pillar the player stands on in one arc and dives into the pool on the other
-- side. Its head bites only where it bursts out of or dives into the water; in flight the lure over its jaws (the
-- only weak spot) passes over the player, who can jump and strike it, once per leap. A player on a ledge beyond
-- the outermost pool is struck at instead: it lunges out of that pool towards them and curls back into it. Three
-- hits end a phase, three phases kill it. Sword hits on the helmet and the armour plates only clank.
--
-- Level object: a rectangle whose top edge lies on the water surface, over the pools and what is between them.
--   pools   the pools' x ranges in level pixels, "x0-x1,x0-x1,..." (default: the rectangle is one pool)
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
local TRAIL_SPARE_PX = 40             -- recorded beyond the tail's end
local BODY_LENGTH_PX = NECK_BACK_PX + PLATE_COUNT * PLATE_SPACING_PX + TAIL_COUNT * TAIL_SPACING_PX
local UNDERWATER_FADE_PX = 28         -- below the surface a part is gone after this depth
local SERPENT_Z = 24                  -- in front of the player, behind the water (26)

-- body and hitboxes (pixels, relative to the helmet's centre)
local HELMET_RADIUS_M = 19.0 / 48.0
local HELMET_HITBOX_PX = 36
local PLATE_HITBOX_PX = 26
local PLATE_HITBOX_COUNT = 4
local LURE_HITBOX_PX = 28             -- generous: the sword should not miss it by a pixel

-- the fight
local HITS_PER_PHASE = 3
local BITE_DAMAGE = 1
local SPLASH_ZONE_PX = 40             -- the head bites only this close above the water, where it breaks the surface
local PHASES = {
   {lurk_s = 3.0, tell_s = 1.2, leap_s = 1.8, leaps = 1},
   {lurk_s = 2.4, tell_s = 1.0, leap_s = 1.5, leaps = 1},
   {lurk_s = 1.8, tell_s = 0.8, leap_s = 1.3, leaps = 2},  -- leaps straight back once
}
local START_DEPTH_PX = 40             -- the head starts and ends a leap this far under the surface
local EDGE_INSET_PX = 24              -- a leap leaves and enters this far inside the pools' far edges
local APEX_ABOVE_PLAYER_PX = 56       -- the helmet clears the player's head, the lure a jump above it
local MIN_APEX_PX = 80                -- above the surface, when no player is between the pools
local STRIKE_REACH_PX = 120           -- how far over a ledge a strike reaches from its pool's edge
local STRIKE_DURATION_SHARE = 0.8     -- of a leap's time
local DIVE_LEVEL_DEG_PER_S = 220.0    -- under the water the head turns level at this rate while the tail follows
local CURVE_SAMPLES = 16              -- to measure a leap's length
local SINK_S = 2.0
local TELL_BUBBLE_COUNT = 12          -- bubbles where it will leap out
local TELL_BUBBLE_SPREAD_PX = 24

-- the lure: dim, pulsing bright while it can be struck, a little dimmer with every hit
local LURE_IDLE_ALPHA = 0.35
local LURE_DIM_PER_HIT = 0.12
local LURE_PULSE_LOW = 0.55
local LURE_PULSE_HZ = 3.0

local CLANK_SAMPLE = "arrow_hit_1.ogg"
local LURE_HIT_SAMPLE = "arrow_hit_2.ogg"


------------------------------------------------------------------------------------------------------------------------
-- state
State = {Lurk = 1, Tell = 2, Leap = 3, Dive = 4, Sink = 5}

mStartPosition = v2d.Vector2D(0, 0)
mPlayerPosition = v2d.Vector2D(0, 0)
mPools = {}
mPoolsText = nil
mWidthPx = 0
mState = State.Lurk
mStateTime = 0
mPhase = 1
mPhaseHits = 0
mLeapsLeft = 0
mStruckThisLeap = false
mStrike = false                       -- this leap is a strike at a player on a ledge
mHead = v2d.Vector2D(0, 0)
mHeadAngleDeg = 90.0
mMoveFrom = v2d.Vector2D(0, 0)
mMoveTo = v2d.Vector2D(0, 0)
mMoveControl = v2d.Vector2D(0, 0)
mFromPool = 1
mToPool = 2
mDiveDirection = 1
mDiveSpeed = 0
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

local function round(value)
   return math.floor(value + 0.5)
end

-- the object's position is its rectangle's top left corner
local function surfaceY()
   return mStartPosition:getY()
end

-- the last leap after the final hit still flies at the last phase's pace
local function phase()
   return PHASES[math.min(mPhase, #PHASES)]
end

local function enter(state)
   mState = state
   mStateTime = 0
end


------------------------------------------------------------------------------------------------------------------------
-- pools
local function parsePools()
   mPools = {}
   if (mPoolsText ~= nil) then
      for x0, x1 in string.gmatch(mPoolsText, "(%d+)%s*%-%s*(%d+)") do
         table.insert(mPools, {left = tonumber(x0), right = tonumber(x1)})
      end
   end
   if (#mPools == 0) then
      table.insert(mPools, {left = mStartPosition:getX(), right = mStartPosition:getX() + math.max(mWidthPx, 48)})
   end
   table.sort(mPools, function(a, b) return a.left < b.left end)
end

-- the outermost pool on the side of a player who stands beyond it, on a ledge; nil when the player is between
-- pools
local function ledgePool()
   local px = mPlayerPosition:getX()
   if (px < mPools[1].left) then
      return 1
   end
   if (px > mPools[#mPools].right) then
      return #mPools
   end
   return nil
end

-- the pools on either side of the player, so the leap passes over them; at an end, the two nearest
local function choosePools()
   local count = #mPools
   if (count == 1) then
      return 1, 1
   end
   local px = mPlayerPosition:getX()
   local right = count
   for i = 1, count do
      if (mPools[i].left > px) then
         right = i
         break
      end
   end
   local left = math.max(1, right - 1)
   if (left == right) then
      right = math.min(count, left + 1)
   end
   -- leave from the pool it is in, when it is one of the two
   if (mFromPool == right) then
      return right, left
   end
   return left, right
end

-- where a leap leaves pool `from` and where it enters pool `to`: from the far side of one to the far side of
-- the other, so it flies rather than humps over what is between them
local function leapPoints(from, to)
   local a, b = mPools[from], mPools[to]
   if ((from == to) or (a.left < b.left)) then
      return a.left + EDGE_INSET_PX, b.right - EDGE_INSET_PX
   end
   return a.right - EDGE_INSET_PX, b.left + EDGE_INSET_PX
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
   if ((mState == State.Leap) and (not mStruckThisLeap)) then
      local top = 1.0 - LURE_DIM_PER_HIT * mPhaseHits
      local wave = 0.5 + 0.5 * math.sin(mElapsed * LURE_PULSE_HZ * 2.0 * math.pi)
      return lerp(LURE_PULSE_LOW, top, wave)
   end
   return LURE_IDLE_ALPHA
end

local function isJawOpen()
   -- jaws open where it bites: bursting out of and diving into the water, and all through a strike
   return (mState == State.Leap) and (mStrike or (mHead:getY() > (surfaceY() - SPLASH_ZONE_PX)))
end

local function setVisible(visible)
   mVisible = visible
end

-- parts below the surface fade out, so the serpent comes out of and goes into the water and never shows
-- through a pool's floor
local function waterFade(y)
   return 1.0 - clamp((y - surfaceY()) / UNDERWATER_FADE_PX, 0.0, 1.0)
end

local function fadeUnderWater(sprite_id, y)
   setSpriteColor(sprite_id, 255, 255, 255, mVisible and round(255 * waterFade(y)) or 0)
end

local function drawSerpent()
   local head_angle, head_left = frameAngle(mHeadAngleDeg)
   local jaw = isJawOpen() and "open" or "closed"
   showFrame(mHeadSpriteId, string.format("head_%s_out_%s", jaw, angleTag(head_angle)), head_left, 0, 0)
   fadeUnderWater(mHeadSpriteId, mHead:getY())

   -- the bulb at the lure's end, turned with the head frame (not the exact angle, so it stays on the stalk)
   local a = math.rad(head_angle)
   local bulb_x = LURE_OFFSET_X_PX * math.cos(a) + LURE_OFFSET_Y_PX * math.sin(a)
   local bulb_y = -LURE_OFFSET_X_PX * math.sin(a) + LURE_OFFSET_Y_PX * math.cos(a)
   if (head_left) then
      bulb_x = -bulb_x
   end
   showFrame(mBulbSpriteId, "bulb_lit", false, bulb_x, bulb_y)
   -- the bulb's brightness is its alpha, so it decides its visibility too
   local bulb_alpha = lureAlpha() * waterFade(mHead:getY() + bulb_y)
   setSpriteColor(mBulbSpriteId, 255, 255, 255, mVisible and round(255 * bulb_alpha) or 0)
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
      fadeUnderWater(id, y)
      if (k <= PLATE_HITBOX_COUNT) then
         setHitboxOffset(mPlateHitboxes[k], round(offset_x - PLATE_HITBOX_PX / 2), round(offset_y - PLATE_HITBOX_PX / 2))
      end
   end
end


------------------------------------------------------------------------------------------------------------------------
-- moving the head
local function moveHead(x, y)
   local dx = x - mHead:getX()
   local dy = y - mHead:getY()
   if ((dx * dx + dy * dy) > 0.25) then
      mHeadAngleDeg = math.deg(math.atan(-dy, dx))
   end
   mHead = v2d.Vector2D(x, y)
   recordTrail()
end

-- along the curve from mMoveFrom to mMoveTo through mMoveControl (quadratic Bezier); the head turns along it
local function glide(duration_s)
   local t = clamp(mStateTime / duration_s, 0.0, 1.0)
   local a, b, c = (1.0 - t) * (1.0 - t), 2.0 * (1.0 - t) * t, t * t
   moveHead(
      a * mMoveFrom:getX() + b * mMoveControl:getX() + c * mMoveTo:getX(),
      a * mMoveFrom:getY() + b * mMoveControl:getY() + c * mMoveTo:getY()
   )
   return mStateTime >= duration_s
end

local function setHittable(body, lure)
   setHitboxEnabled(mHelmetHitbox, body)
   for _, id in ipairs(mPlateHitboxes) do
      setHitboxEnabled(id, body)
   end
   setHitboxEnabled(mLureHitbox, lure)
end

-- the head bites only near the water, so a player under the arc can strike the lure unhurt; up in the air its
-- body is switched off, so it does not shove the player either
local function updateBite()
   local biting = (mState == State.Leap) and (mStrike or (mHead:getY() > (surfaceY() - SPLASH_ZONE_PX)))
   setActive(biting)
   setDamage(biting and BITE_DAMAGE or 0)
end


------------------------------------------------------------------------------------------------------------------------
-- the fight
-- a strike leaves its pool at the side away from the ledge and comes back in at the side nearest it
local function strikePoints(pool)
   local p = mPools[pool]
   if (mPlayerPosition:getX() < p.left) then
      return p.right - EDGE_INSET_PX, p.left + EDGE_INSET_PX
   end
   return p.left + EDGE_INSET_PX, p.right - EDGE_INSET_PX
end

local function takeOffPoints()
   if (mStrike) then
      return strikePoints(mFromPool)
   end
   return leapPoints(mFromPool, mToPool)
end

-- a strike at a player on a ledge, else a leap over them
local function chooseAttack()
   local ledge = ledgePool()
   mStrike = (ledge ~= nil)
   if (mStrike) then
      mFromPool, mToPool = ledge, ledge
   else
      mFromPool, mToPool = choosePools()
   end
end

local function startTell()
   chooseAttack()
   local from_x = takeOffPoints()
   spawnBubbles(from_x, surfaceY(), TELL_BUBBLE_COUNT, TELL_BUBBLE_SPREAD_PX, phase().tell_s)
   playSample("underwater_bubbles.ogg", 0.6)
   enter(State.Tell)
end

-- a quadratic curve is halfway at (start + 2 control + end) / 4: a leap's top lies over the player, a strike's
-- on the player, as far as the neck reaches over the ledge
local function leapControl(from_x, to_x, start_y)
   if (mStrike) then
      local target_x = clamp(mPlayerPosition:getX(), to_x - STRIKE_REACH_PX, to_x + STRIKE_REACH_PX)
      return 2.0 * target_x - (from_x + to_x) / 2, 2.0 * mPlayerPosition:getY() - start_y
   end
   local apex_y = surfaceY() - MIN_APEX_PX
   local px = mPlayerPosition:getX()
   if ((px > math.min(from_x, to_x)) and (px < math.max(from_x, to_x))) then
      apex_y = math.min(apex_y, mPlayerPosition:getY() - APEX_ABOVE_PLAYER_PX)
   end
   return (from_x + to_x) / 2, 2.0 * apex_y - start_y
end

local function leapDuration()
   return phase().leap_s * (mStrike and STRIKE_DURATION_SHARE or 1.0)
end

local function startLeap()
   local from_x, to_x = takeOffPoints()
   local start_y = surfaceY() + START_DEPTH_PX
   mHead = v2d.Vector2D(from_x, start_y)
   mHeadAngleDeg = 90.0
   resetTrail(from_x, start_y)
   mMoveFrom = v2d.Vector2D(from_x, start_y)
   mMoveTo = v2d.Vector2D(to_x, start_y)
   mMoveControl = v2d.Vector2D(leapControl(from_x, to_x, start_y))
   mStruckThisLeap = false
   setVisible(true)
   setHittable(true, true)
   playSample("splash.ogg", 0.8)
   enter(State.Leap)
end

local function curveLength()
   local length = 0
   local previous = mMoveFrom
   for i = 1, CURVE_SAMPLES do
      local t = i / CURVE_SAMPLES
      local a, b, c = (1.0 - t) * (1.0 - t), 2.0 * (1.0 - t) * t, t * t
      local x = a * mMoveFrom:getX() + b * mMoveControl:getX() + c * mMoveTo:getX()
      local y = a * mMoveFrom:getY() + b * mMoveControl:getY() + c * mMoveTo:getY()
      length = length + math.sqrt((x - previous:getX()) ^ 2 + (y - previous:getY()) ^ 2)
      previous = v2d.Vector2D(x, y)
   end
   return length
end

local function startDive()
   mDiveDirection = (mMoveTo:getX() >= mMoveFrom:getX()) and 1 or -1
   mDiveSpeed = curveLength() / leapDuration()
   setHittable(false, false)
   playSample("splash.ogg", 0.8)
   enter(State.Dive)
end

-- after the leap the head swims on under the water at the speed it flew, turning level, until the tail is in
local function updateDive(dt)
   local level = (mDiveDirection > 0) and 0.0 or 180.0
   -- the shortest way round to level
   local difference = math.fmod(level - mHeadAngleDeg + 540.0, 360.0) - 180.0
   local turn = clamp(difference, -DIVE_LEVEL_DEG_PER_S * dt, DIVE_LEVEL_DEG_PER_S * dt)
   local heading = math.rad(mHeadAngleDeg + turn)
   local step = mDiveSpeed * dt
   moveHead(mHead:getX() + math.cos(heading) * step, mHead:getY() - math.sin(heading) * step)
   local _, tail_y = trailPoint(BODY_LENGTH_PX)
   return tail_y > (surfaceY() + UNDERWATER_FADE_PX)
end

local function finishDive()
   setVisible(false)
   mFromPool = mToPool
   if (mPhase > #PHASES) then
      enter(State.Sink)
   elseif (mLeapsLeft > 1) then
      mLeapsLeft = mLeapsLeft - 1
      chooseAttack()
      startLeap()
   else
      mLeapsLeft = phase().leaps
      enter(State.Lurk)
   end
end

local function updateFight(dt)
   mStateTime = mStateTime + dt

   if (mState == State.Lurk) then
      if (mStateTime >= phase().lurk_s) then
         startTell()
      end

   elseif (mState == State.Tell) then
      if (mStateTime >= phase().tell_s) then
         startLeap()
      end

   elseif (mState == State.Leap) then
      if (glide(leapDuration())) then
         startDive()
      end

   elseif (mState == State.Dive) then
      if (updateDive(dt)) then
         finishDive()
      end

   elseif (mState == State.Sink) then
      if (mStateTime >= SINK_S) then
         die()
      end
   end

   updateBite()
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

   mHead = v2d.Vector2D(mStartPosition:getX(), surfaceY() + START_DEPTH_PX)
   resetTrail(mHead:getX(), mHead:getY())
   mLeapsLeft = PHASES[1].leaps
   setHittable(false, false)
   setVisible(false)
   setActive(false)
   enter(State.Lurk)
end


------------------------------------------------------------------------------------------------------------------------
function update(dt)
   if (#mPools == 0) then
      -- the properties arrive after initialize
      parsePools()
   end
   mElapsed = mElapsed + dt
   updateFight(dt)
   setTransform(mHead:getX(), mHead:getY(), 0.0)
   drawSerpent()
end


------------------------------------------------------------------------------------------------------------------------
function hit(damage, hitbox)
   if ((hitbox ~= mLureHitbox) or (mState ~= State.Leap) or mStruckThisLeap) then
      playSample(CLANK_SAMPLE, 0.7)
      return
   end

   playSample(LURE_HIT_SAMPLE, 1.0)
   mStruckThisLeap = true
   setHitboxEnabled(mLureHitbox, false)
   mPhaseHits = mPhaseHits + 1
   if (mPhaseHits >= HITS_PER_PHASE) then
      mPhase = mPhase + 1
      mPhaseHits = 0
      if (mPhase <= #PHASES) then
         mLeapsLeft = phase().leaps
      end
   end
end


------------------------------------------------------------------------------------------------------------------------
function writeProperty(parameter, value)
   if (parameter == "pools") then
      mPoolsText = value
      mPools = {}
   elseif ((parameter == "region_width_px") and (tonumber(value) ~= nil)) then
      mWidthPx = tonumber(value)
      mPools = {}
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
