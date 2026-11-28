------------------------------------------------------------------------------------------------------------------------
-- The atrium anglerfish: a deep-sea angler in the flooded atrium. It lurks in one pool, leaps out over the stone or
-- platform the player stands on in one arc and dives into the pool on the other side; bubbles rising where it will
-- come out and where it will land announce each leap. Its jaws bite only where it bursts out of or dives into the
-- water; in flight the glowing lure in front of its face (the only weak spot, and a light in the room) passes over
-- the player, who can jump and strike it, once per leap. A player on a ledge beyond the outermost pool is attacked
-- there: the fish leaps out of that pool onto the ledge where they stand, jaws first, lies there writhing for a moment,
-- lure lit and open to a strike, and flops back into its pool.
-- Three hits end a phase, three phases kill it. Sword hits on its body only clank; only a hit on the lure flashes it.
--
-- Level object: a rectangle whose top edge lies on the water surface, over the pools and what is between them.
--   pools   the pools' x ranges in level pixels, "x0-x1,x0-x1,..." (default: the rectangle is one pool)
--
-- Sprites come from enemy_angler.png (tools/pixelart, assets/catacombs/angler.json): the fish at nine angles from
-- -90 to 90 degrees facing right, jaw closed or open, its bulb dark, and the lit bulb on its own. Left-facing frames
-- are the right-facing ones mirrored.
------------------------------------------------------------------------------------------------------------------------
require "data/scripts/enemies/constants"
v2d = require "data/scripts/enemies/vectorial2"
local frames = require "data/scripts/enemies/angler_frames"


------------------------------------------------------------------------------------------------------------------------
properties = {
   static_body = true,
   sprite = "data/sprites/enemy_angler.png",
   damage = 0,
   flash_on_hit = false
}


------------------------------------------------------------------------------------------------------------------------
-- look
local ANGLE_STEP_DEG = 22.5           -- the sheet's angles: -90 to 90 in these steps
local MAX_FRAME_ANGLE_DEG = 90.0
local LURE_OFFSET_X_PX = 36.8         -- the bulb's centre from the fish's centre, facing right at 0 degrees
local LURE_OFFSET_Y_PX = -16.0
local UNDERWATER_FADE_PX = 40         -- below the surface the fish is gone after this depth
local ANGLER_Z = 24                   -- in front of the player, behind the water (26)

-- light: the lure lights the room around it
local LIGHT_SIZE_PX = 192
local LIGHT_COLOUR = {255, 236, 196}
local LIGHT_STRENGTH = 140

-- body and hitboxes (pixels, relative to the fish's centre)
local HEAD_RADIUS_M = 22.0 / 48.0
local BODY_HITBOX_W_PX = 64
local BODY_HITBOX_H_PX = 48
local LURE_HITBOX_PX = 28             -- generous: the sword should not miss it by a pixel

-- the fight
local HITS_PER_PHASE = 3
local BITE_DAMAGE = 1
local SPLASH_ZONE_PX = 40             -- the jaws bite only this close above the water, where it breaks the surface
local PHASES = {
   {lurk_s = 3.0, tell_s = 1.4, leap_s = 1.8, leaps = 1},
   {lurk_s = 2.4, tell_s = 1.2, leap_s = 1.5, leaps = 1},
   {lurk_s = 1.8, tell_s = 1.0, leap_s = 1.3, leaps = 2},  -- leaps straight back once
}
local START_DEPTH_PX = 40             -- the fish starts and ends a leap this far under the surface
local EDGE_INSET_PX = 24              -- a leap leaves and enters this far inside the pools' far edges
local APEX_ABOVE_PLAYER_PX = 40       -- the arc's top over the player: the lure a jump above their head
local MIN_APEX_PX = 56                -- above the surface, when no player is between the pools
-- a player on a ledge: it leaps out onto the ledge at them, lies there, then flops back
local LUNGE_S = 1.1
local LUNGE_APEX_PX = 50              -- the arc's top above the higher of its ends
local BEACHED_S = 1.4                 -- lying on the ledge, lure lit: the moment to strike it
local WRITHE_DEG = 10                 -- it rocks this far while it lies there
local WRITHE_HZ = 3.0
local FLOP_BACK_S = 0.7
local FLOP_APEX_PX = 30
local LEDGE_LIE_PX = 10               -- its centre this far above the player's centre while it lies on the ledge
local DIVE_LEVEL_DEG_PER_S = 220.0    -- under the water it turns level at this rate until it is out of sight
local CURVE_SAMPLES = 16              -- to measure a leap's length
local SINK_S = 2.0

-- bubbles: a stream rising from inside the water where it will come out, a thinner one where it will land
local BUBBLE_DEPTH_PX = 24
local BUBBLE_INTERVAL_S = 0.2
local TAKE_OFF_BUBBLES = 4
local LANDING_BUBBLES = 2
local BUBBLE_SPREAD_PX = 14

-- some leaps come with the lure lit, some dark; only a lit lure can be struck
local LIT_CHANCE = 0.5
local MAX_DARK_LEAPS = 2              -- never more dark leaps in a row than this
local LURE_FADE_SHARE = 0.12          -- a lit lure fades in over this share of the leap as it leaves the water
local LURE_DIM_PER_HIT = 0.12         -- a little dimmer with every hit
local LURE_PULSE_LOW = 0.7
local LURE_PULSE_HZ = 4.0
local LURE_VULNERABLE_ALPHA = 0.5     -- lit at least this much, it can be struck

-- struck, it flinches up and away from the player for the rest of the leap, and does not bite until it is back
local FLINCH_RISE_PX = 70

-- it never vanishes at once: its transparency follows the water at most this fast
local FADE_PER_S = 3.0

local CLANK_SAMPLE = "arrow_hit_1.ogg"
local LURE_HIT_SAMPLE = "arrow_hit_2.ogg"


------------------------------------------------------------------------------------------------------------------------
-- state
State = {Lurk = 1, Tell = 2, Leap = 3, Dive = 4, Sink = 5, Lunge = 6, Beached = 7, FlopBack = 8}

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
mStrike = false                       -- the player is on a ledge: leap out onto it at them
mHead = v2d.Vector2D(0, 0)            -- the fish's centre
mHeadAngleDeg = 90.0
mMoveFrom = v2d.Vector2D(0, 0)
mMoveTo = v2d.Vector2D(0, 0)
mMoveControl = v2d.Vector2D(0, 0)
mFromPool = 1
mToPool = 2
mDiveDirection = 1
mDiveSpeed = 0
mNextBubbles = 0
mElapsed = 0
mFade = 0                             -- how visible the fish is, 0..1, following the water gradually
mBeachedAngleDeg = 0
mLureLit = false                      -- this leap's lure is lit, and can be struck
mDarkLeaps = 0
mLeapTime = 0                         -- the current leap's duration (a flinch shortens what is left of it)
mVisible = false

FISH_SPRITE = 0
BULB_SPRITE = 1
mLight = 0
mBodyHitbox = 0
mLureHitbox = 0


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
-- drawing
local function lureAlpha()
   if ((mState == State.Beached) and (not mStruckThisLeap)) then
      return lerp(LURE_PULSE_LOW, 1.0, 0.5 + 0.5 * math.sin(mElapsed * LURE_PULSE_HZ * 2.0 * math.pi))
   end
   if ((mState ~= State.Leap) or mStruckThisLeap) then
      return 0.0
   end
   if (not mLureLit) then
      return 0.0
   end
   local window = clamp((mStateTime / mLeapTime) / LURE_FADE_SHARE, 0.0, 1.0)
   local top = 1.0 - LURE_DIM_PER_HIT * mPhaseHits
   local wave = 0.5 + 0.5 * math.sin(mElapsed * LURE_PULSE_HZ * 2.0 * math.pi)
   return window * lerp(LURE_PULSE_LOW * top, top, wave)
end

local function isJawOpen()
   -- jaws open where it bites: bursting out of and diving into the water, and all through a strike
   return (mState == State.Lunge) or (mState == State.Beached)
      or ((mState == State.Leap) and (mHead:getY() > (surfaceY() - SPLASH_ZONE_PX)))
end

local function setVisible(visible)
   mVisible = visible
end

-- below the surface the fish fades out, so it comes out of and goes into the water and never shows through a
-- pool's floor
local function waterFade(y)
   return 1.0 - clamp((y - surfaceY()) / UNDERWATER_FADE_PX, 0.0, 1.0)
end

local function drawAngler()
   local angle, left = frameAngle(mHeadAngleDeg)
   local jaw = isJawOpen() and "open" or "closed"
   local fade = mFade
   showFrame(FISH_SPRITE, string.format("angler_%s_%s", jaw, angleTag(angle)), left, 0, 0)
   setSpriteColor(FISH_SPRITE, 255, 255, 255, round(255 * fade))

   -- the bulb at the lure's end, turned with the frame (not the exact angle, so it stays on the drawn stalk)
   local a = math.rad(angle)
   local bulb_x = LURE_OFFSET_X_PX * math.cos(a) + LURE_OFFSET_Y_PX * math.sin(a)
   local bulb_y = -LURE_OFFSET_X_PX * math.sin(a) + LURE_OFFSET_Y_PX * math.cos(a)
   if (left) then
      bulb_x = -bulb_x
   end
   local glow = lureAlpha() * mFade
   showFrame(BULB_SPRITE, "bulb_lit", false, bulb_x, bulb_y)
   setSpriteColor(BULB_SPRITE, 255, 255, 255, round(255 * glow))
   setLightOffset(mLight, bulb_x, bulb_y)
   setLightColor(mLight, LIGHT_COLOUR[1], LIGHT_COLOUR[2], LIGHT_COLOUR[3], round(LIGHT_STRENGTH * glow))
   setHitboxOffset(mLureHitbox, round(bulb_x - LURE_HITBOX_PX / 2), round(bulb_y - LURE_HITBOX_PX / 2))
   setHitboxEnabled(mLureHitbox, glow >= LURE_VULNERABLE_ALPHA)
end

local function updateFade(dt)
   local target = mVisible and waterFade(mHead:getY()) or 0.0
   mFade = mFade + clamp(target - mFade, -FADE_PER_S * dt, FADE_PER_S * dt)
end


------------------------------------------------------------------------------------------------------------------------
-- moving the fish
local function moveHead(x, y)
   local dx = x - mHead:getX()
   local dy = y - mHead:getY()
   if ((dx * dx + dy * dy) > 0.25) then
      mHeadAngleDeg = math.deg(math.atan(-dy, dx))
   end
   mHead = v2d.Vector2D(x, y)
end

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
   setHitboxEnabled(mBodyHitbox, body)
   setHitboxEnabled(mLureHitbox, lure)
end

-- the jaws bite only near the water, so a player under the arc can strike a lit lure unhurt; up in the air the body
-- is switched off, so it does not shove the player either
local function updateBite()
   local biting = (mState == State.Lunge)
      or ((mState == State.Leap) and (not mStruckThisLeap) and (mHead:getY() > (surfaceY() - SPLASH_ZONE_PX)))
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

-- bubbles rise from inside the water where it will come out and, thinner, where it will land
local function announce(dt)
   mNextBubbles = mNextBubbles - dt
   if (mNextBubbles > 0) then
      return
   end
   mNextBubbles = BUBBLE_INTERVAL_S
   local from_x, to_x = takeOffPoints()
   local y = surfaceY() + BUBBLE_DEPTH_PX
   spawnBubbles(from_x, y, TAKE_OFF_BUBBLES, BUBBLE_SPREAD_PX, BUBBLE_INTERVAL_S)
   if (mStateTime > (phase().tell_s / 2)) then
      spawnBubbles(to_x, y, LANDING_BUBBLES, BUBBLE_SPREAD_PX, BUBBLE_INTERVAL_S)
   end
end

local function startTell()
   chooseAttack()
   local from_x = takeOffPoints()
   spawnBubbles(from_x, surfaceY(), TELL_BUBBLE_COUNT, TELL_BUBBLE_SPREAD_PX, phase().tell_s)
   playSample("underwater_bubbles.ogg", 0.6)
   mNextBubbles = 0
   enter(State.Tell)
end

-- a quadratic curve is halfway at (start + 2 control + end) / 4: a leap's top lies over the player
local function leapControl(from_x, to_x, start_y)
   local apex_y = surfaceY() - MIN_APEX_PX
   local px = mPlayerPosition:getX()
   if ((px > math.min(from_x, to_x)) and (px < math.max(from_x, to_x))) then
      apex_y = math.min(apex_y, mPlayerPosition:getY() - APEX_ABOVE_PLAYER_PX)
   end
   return (from_x + to_x) / 2, 2.0 * apex_y - start_y
end

local function leapDuration()
   return phase().leap_s
end

local function startLeap()
   local from_x, to_x = takeOffPoints()
   local start_y = surfaceY() + START_DEPTH_PX
   mHead = v2d.Vector2D(from_x, start_y)
   mHeadAngleDeg = 90.0
   mMoveFrom = v2d.Vector2D(from_x, start_y)
   mMoveTo = v2d.Vector2D(to_x, start_y)
   mMoveControl = v2d.Vector2D(leapControl(from_x, to_x, start_y))
   mStruckThisLeap = false
   mLeapTime = leapDuration()
   mLureLit = (math.random() < LIT_CHANCE) or (mDarkLeaps >= MAX_DARK_LEAPS)
   mDarkLeaps = mLureLit and 0 or (mDarkLeaps + 1)
   setVisible(true)
   setHittable(true, false)
   playSample("splash.ogg", 0.8)
   enter(State.Leap)
end

-- struck: the rest of the leap bends up, away from the player, into a new arc to the same landing point
local function flinch()
   local remaining = math.max(0.2, mLeapTime - mStateTime)
   local from_x, from_y = mHead:getX(), mHead:getY()
   mMoveFrom = v2d.Vector2D(from_x, from_y)
   mMoveControl = v2d.Vector2D((from_x + mMoveTo:getX()) / 2, math.min(from_y, mMoveTo:getY()) - FLINCH_RISE_PX)
   mLeapTime = remaining
   mStateTime = 0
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

-- a ballistic arc (a quadratic curve at an even pace) between two points, topping out apex_px above the higher one
local function startArcTo(to_x, to_y, apex_px, duration_s)
   local from_x, from_y = mHead:getX(), mHead:getY()
   local top = math.min(from_y, to_y) - apex_px
   mMoveFrom = v2d.Vector2D(from_x, from_y)
   mMoveTo = v2d.Vector2D(to_x, to_y)
   mMoveControl = v2d.Vector2D((from_x + to_x) / 2, 2.0 * top - (from_y + to_y) / 2)
   mLeapTime = duration_s
end

-- a player on a ledge: leap out of the outermost pool onto the ledge where they stand
local function startLunge()
   local pool = mPools[mFromPool]
   local x = (pool.left + pool.right) / 2
   mHead = v2d.Vector2D(x, surfaceY() + START_DEPTH_PX)
   mHeadAngleDeg = 90.0
   startArcTo(mPlayerPosition:getX(), mPlayerPosition:getY() - LEDGE_LIE_PX, LUNGE_APEX_PX, LUNGE_S)
   mStruckThisLeap = false
   setVisible(true)
   setHittable(true, false)
   playSample("splash.ogg", 0.8)
   enter(State.Lunge)
end

local function startBeached()
   mBeachedAngleDeg = (mMoveTo:getX() >= mMoveFrom:getX()) and 0.0 or 180.0
   enter(State.Beached)
end

-- back into its pool in a short hop, then on under the water as after any leap
local function startFlopBack()
   local pool = mPools[mFromPool]
   startArcTo((pool.left + pool.right) / 2, surfaceY() + START_DEPTH_PX, FLOP_APEX_PX, FLOP_BACK_S)
   setHittable(false, false)
   enter(State.FlopBack)
end

local function updateBeached()
   mHeadAngleDeg = mBeachedAngleDeg + WRITHE_DEG * math.sin(mStateTime * WRITHE_HZ * 2.0 * math.pi)
   if (mStateTime >= BEACHED_S) then
      startFlopBack()
   end
end

local function startDive()
   mDiveDirection = (mMoveTo:getX() >= mMoveFrom:getX()) and 1 or -1
   mDiveSpeed = curveLength() / mLeapTime
   setHittable(false, false)
   playSample("splash.ogg", 0.8)
   enter(State.Dive)
end

-- after the leap it swims on under the water at the speed it flew, turning level, until it is out of sight
local function updateDive(dt)
   local level = (mDiveDirection > 0) and 0.0 or 180.0
   local difference = math.fmod(level - mHeadAngleDeg + 540.0, 360.0) - 180.0
   local turn = clamp(difference, -DIVE_LEVEL_DEG_PER_S * dt, DIVE_LEVEL_DEG_PER_S * dt)
   local heading = math.rad(mHeadAngleDeg + turn)
   local step = mDiveSpeed * dt
   moveHead(mHead:getX() + math.cos(heading) * step, mHead:getY() - math.sin(heading) * step)
   return (mHead:getY() > (surfaceY() + UNDERWATER_FADE_PX)) and (mFade <= 0.0)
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
      announce(dt)
      if (mStateTime >= phase().tell_s) then
         if (mStrike) then
            startLunge()
         else
            startLeap()
         end
      end

   elseif (mState == State.Lunge) then
      if (glide(mLeapTime)) then
         startBeached()
      end

   elseif (mState == State.Beached) then
      updateBeached()

   elseif (mState == State.FlopBack) then
      if (glide(mLeapTime)) then
         mMoveTo = v2d.Vector2D(mHead:getX() + 1, mHead:getY())
         startDive()
      end

   elseif (mState == State.Leap) then
      if (glide(mLeapTime)) then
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
   addShapeCircle(HEAD_RADIUS_M, 0.0, 0.0)
   addSample(CLANK_SAMPLE)
   addSample(LURE_HIT_SAMPLE)
   addSample("splash.ogg")
   addSample("underwater_bubbles.ogg")
   setZ(ANGLER_Z)
   addSprite()   -- sprite 0 (the fish) exists already; this is the bulb, drawn over it
   mLight = addLight(LIGHT_SIZE_PX, LIGHT_SIZE_PX, LIGHT_COLOUR[1], LIGHT_COLOUR[2], LIGHT_COLOUR[3], 0)
   mBodyHitbox = addHitbox(-BODY_HITBOX_W_PX / 2, -BODY_HITBOX_H_PX / 2, BODY_HITBOX_W_PX, BODY_HITBOX_H_PX)
   mLureHitbox = addHitbox(0, 0, LURE_HITBOX_PX, LURE_HITBOX_PX)

   mHead = v2d.Vector2D(mStartPosition:getX(), surfaceY() + START_DEPTH_PX)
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
   updateFade(dt)
   setTransform(mHead:getX(), mHead:getY(), 0.0)
   drawAngler()
end


------------------------------------------------------------------------------------------------------------------------
function hit(damage, hitbox)
   local up = (mState == State.Leap) or (mState == State.Beached)
   if ((hitbox ~= mLureHitbox) or (not up) or mStruckThisLeap) then
      playSample(CLANK_SAMPLE, 0.7)
      return
   end

   flash()
   playSample(LURE_HIT_SAMPLE, 1.0)
   mStruckThisLeap = true
   setHitboxEnabled(mLureHitbox, false)
   if (mState == State.Beached) then
      startFlopBack()
   else
      flinch()
   end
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
