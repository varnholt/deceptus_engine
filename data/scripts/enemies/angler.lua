------------------------------------------------------------------------------------------------------------------------
-- The atrium anglerfish: a deep-sea angler in the flooded atrium. It lurks in one pool, leaps out over the stone or
-- platform the player stands on in one arc and dives into the pool on the other side; bubbles rising where it will
-- come out and where it will land announce each leap. Its jaws bite only where it bursts out of or dives into the
-- water; in flight the glowing lure in front of its face (the only weak spot, and a light in the room) passes over
-- the player, who can jump and strike it, once per leap. A player on a ledge beyond the outermost pool is attacked
-- from the water: the fish breaches straight up out of that pool to their height, spits water at them from the top
-- and falls back in; while it is up, its lure can be struck from the ledge's edge.
-- Bubbles tell what comes: a few, and it leaps in an arc that cannot be struck; many, and it shoots straight up out
-- of the pool next to the player, very high, and falls straight back into it, lure first: on the way down the lure
-- passes the platform's edge and can be struck, while its body stays over its own pool and does no harm.
-- Wherever it crosses the water line it splashes like the player: a splash, waves on the surface, and bubbles when
-- it goes in. Under the water it sinks on and fades out towards the pool's floor.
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
local UNDERWATER_FADE_PX = 26         -- rising out of the water it fades in over this depth
local ANGLER_Z = 20                    -- the player's layer; behind the water (26), so it is tinted in it

-- light: the lure lights the room around it
local LIGHT_SIZE_PX = 192
local LIGHT_COLOUR = {255, 236, 196}
local LIGHT_STRENGTH = 140

-- body and hitboxes (pixels, relative to the fish's centre)
local HEAD_RADIUS_M = 22.0 / 48.0
local BODY_HITBOX_W_PX = 64
local BODY_HITBOX_H_PX = 48
local LURE_HITBOX_PX = 44             -- generous: the sword's stroke is short

-- the fight
local HITS_PER_PHASE = 3
local BITE_DAMAGE = 1
-- the water surface is pinned at the pool's edges: the fish's full speed would drag the whole surface down like a
-- rubber band, so it passes on only a share of it
local SURFACE_SPLASH_SHARE = 0.25
-- high_every: every this many attacks is a high jump, high_s long
local PHASES = {
   {lurk_s = 3.0, tell_s = 1.4, leap_s = 1.8, leaps = 1, high_every = 3, high_s = 2.4},
   {lurk_s = 2.4, tell_s = 1.2, leap_s = 1.5, leaps = 1, high_every = 2, high_s = 2.2},
   {lurk_s = 1.8, tell_s = 1.0, leap_s = 1.3, leaps = 2, high_every = 2, high_s = 2.0},  -- leaps straight back once
}
local START_DEPTH_PX = 40             -- the fish starts and ends a leap this far under the surface
local EDGE_INSET_PX = 24              -- a leap leaves and enters this far inside the pools' far edges
local APEX_ABOVE_PLAYER_PX = 40       -- the arc's top over the player: the lure a jump above their head
local MIN_APEX_PX = 56                -- above the surface, when no player is between the pools
-- a player on a ledge: it breaches straight up out of the outermost pool to their height and spits water at them
local BREACH_EDGE_INSET_PX = 30         -- it breaches this far into the pool from the edge nearest the player
local BREACH_S = 1.6
local BREACH_ABOVE_PLAYER_PX = 8      -- the breach tops out this far above the player's centre
local BREACH_FACE_TILT_DEG = 20       -- facing the player, its head tilted towards them
local SPIT_FROM = 0.4                 -- share of the breach: it spits around its top
local SPIT_COUNT = 3
local SPIT_INTERVAL_S = 0.15
local SPIT_IMPULSE_X = 0.05           -- per 100 px to the player
local SPIT_IMPULSE_UP = 0.02
local SPIT_GRAVITY = 0.5
local SPIT_RADIUS_M = 0.1
local MOUTH_X_PX = 24                 -- where the water leaves its mouth, from the fish's centre, facing right
local MOUTH_Y_PX = 4
-- the high jump: straight up out of the pool next to the player and straight back down into it
local HIGH_ABOVE_PLAYER_PX = 110      -- its top over the player's centre: the whole fall passes them
local HIGH_MIN_APEX_PX = 140          -- above the surface at least
local HIGH_EDGE_GAP_PX = 30           -- its centre this far into the pool from the edge nearest the player
local HIGH_TILT_DEG = 10              -- a little off vertical, facing the player, so the lure leans their way
local HIGH_STRIKE_FROM = 0.5          -- the lure can be struck from this share of the jump on: on the way down

-- under the water it sinks on in the direction it went in, slowing down, and fades out towards the floor
local SINK_S = 2.0

-- crossing the water line: a splash and waves like the player's, and bubbles where it goes in
local ENTRY_BUBBLES = 8
local ENTRY_BUBBLE_DEPTH_PX = 10
local ENTRY_BUBBLE_SPREAD_PX = 10
local ENTRY_BUBBLE_S = 0.4

-- bubbles: a stream rising from inside the water where it will come out, a thinner one where it will land
local BUBBLE_DEPTH_PX = 24
local BUBBLE_INTERVAL_S = 0.2
local TAKE_OFF_BUBBLES = 3             -- a few: an arc that cannot be struck
local HIGH_TAKE_OFF_BUBBLES = 12       -- many: a high jump, the chance to strike
local LANDING_BUBBLES = 2
local BUBBLE_SPREAD_PX = 14
local HIGH_BUBBLE_SPREAD_PX = 22
local TELL_BUBBLES = 6                 -- the first cloud when the tell begins
local HIGH_TELL_BUBBLES = 24
local TELL_BUBBLE_SPREAD_PX = 14

-- the lure is always lit out of the water, and can be struck once per leap; struck, it dims for the rest of it
-- struck, the lure goes out for a moment, then flickers back on
local LURE_OUT_S = 0.4
local LURE_FLICKER_S = 0.8
local LURE_FLICKER_HZ = 12.0
local LURE_STRUCK_ALPHA = 0.4
-- its mouth is wide open as it comes out, now and then closed
local JAW_CLOSED_CHANCE = 0.25
local LURE_DIM_PER_HIT = 0.12         -- a little dimmer with every hit
local LURE_PULSE_LOW = 0.7
local LURE_PULSE_HZ = 4.0
local LURE_VULNERABLE_ALPHA = 0.5     -- out of the water at least this much, it can be struck

-- struck, it flinches up and away from the player for the rest of the leap, and does not bite until it is back
local FLINCH_RISE_PX = 70

-- it never vanishes at once: its transparency follows the water at most this fast
local ARC_FADE_SHARE = 1.0 / 6.0      -- it fades out over this last share of every arc
local FADE_PER_S = 1.6

-- a hit that counts shakes the screen a little, the last hit of a phase more
local HIT_SHAKE = 0.25
local PHASE_SHAKE = 0.6

local CLANK_SAMPLE = "arrow_hit_1.ogg"
local LURE_HIT_SAMPLE = "arrow_hit_2.ogg"


------------------------------------------------------------------------------------------------------------------------
-- state
State = {Lurk = 1, Tell = 2, Leap = 3, Dive = 4, Sink = 5, Breach = 6, HighJump = 7}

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
mStrike = false                       -- the player is on a ledge: breach and spit at them
mHead = v2d.Vector2D(0, 0)            -- the fish's centre
mHeadAngleDeg = 90.0
mMoveFrom = v2d.Vector2D(0, 0)
mMoveTo = v2d.Vector2D(0, 0)
mMoveControl = v2d.Vector2D(0, 0)
mFromPool = 1
mToPool = 2
mHigh = false                         -- the coming attack is a high jump
mHighX = 0
mAttacks = 0                          -- attacks since the last high jump
mVelocity = v2d.Vector2D(0, 0)        -- px/s over the last frame
mPreviousHead = v2d.Vector2D(0, 0)
mUnderWater = true
mNextBubbles = 0
mElapsed = 0
mFade = 0                             -- how visible the fish is, 0..1, following the water gradually
mSpitsLeft = 0
mNextSpit = 0
mStruckAt = -100                      -- when the lure was last struck (mElapsed)
mJawOpen = true                       -- this leap comes with the mouth open
mLeapTime = 0                         -- the current leap's duration (a flinch shortens what is left of it)
mVisible = false

GREY_SPRITE = 0                       -- the fish unhurt, grey; the red one fades in over it as it is hurt
FISH_SPRITE = 1
BULB_SPRITE = 2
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
   local wave = 0.5 + 0.5 * math.sin(mElapsed * LURE_PULSE_HZ * 2.0 * math.pi)
   local top = 1.0 - LURE_DIM_PER_HIT * mPhaseHits
   local glow = lerp(LURE_PULSE_LOW * top, top, wave)
   local since = mElapsed - mStruckAt
   if (since < LURE_OUT_S) then
      return 0.0
   end
   if (since < (LURE_OUT_S + LURE_FLICKER_S)) then
      -- on and off at random, more often on as it recovers
      local recovered = (since - LURE_OUT_S) / LURE_FLICKER_S
      local slot = math.floor(since * LURE_FLICKER_HZ)
      return ((((slot * 7919) % 13) / 13.0) < recovered) and (glow * LURE_STRUCK_ALPHA) or 0.0
   end
   return mStruckThisLeap and (glow * LURE_STRUCK_ALPHA) or glow
end

local function isJawOpen()
   local out = (mState == State.Leap) or (mState == State.Breach) or (mState == State.HighJump)
   return out and mJawOpen
end

-- the lure can be struck only on the high jump's way down and while it breaches at a ledge, once each
local function lureExposed()
   if (mStruckThisLeap or (mFade < LURE_VULNERABLE_ALPHA)) then
      return false
   end
   if (mState == State.HighJump) then
      return mStateTime >= (HIGH_STRIKE_FROM * mLeapTime)
   end
   return mState == State.Breach
end

local function setVisible(visible)
   mVisible = visible
end

-- under the water it is hidden, fading in as it rises to the surface
local function waterFade(y)
   return 1.0 - clamp((y - surfaceY()) / UNDERWATER_FADE_PX, 0.0, 1.0)
end

-- how hurt it is, 0 (unhurt, grey) .. 1 (its last hit, full red)
local function injuryShare()
   local hits = (math.min(mPhase, #PHASES + 1) - 1) * HITS_PER_PHASE + mPhaseHits
   return clamp(hits / (#PHASES * HITS_PER_PHASE), 0.0, 1.0)
end

local function drawAngler()
   -- one frame, facing right, turned smoothly by the engine about its centre; mirrored when it faces left, so it
   -- is never upside down
   local left = math.cos(math.rad(mHeadAngleDeg)) < 0.0
   local angle = left and (180.0 - mHeadAngleDeg) or mHeadAngleDeg
   angle = math.fmod(angle + 540.0, 360.0) - 180.0
   local jaw = isJawOpen() and "open" or "closed"
   local fade = mFade
   for _, layer in ipairs({{GREY_SPRITE, "angler_%s_grey"}, {FISH_SPRITE, "angler_%s_p0000"}}) do
      local id = layer[1]
      local rect = frames[string.format(layer[2], jaw)]
      updateSpriteRect(id, rect.x, rect.y, rect.w, rect.h)
      setSpriteOrigin(id, rect.w / 2, rect.h / 2)
      setSpriteScale(id, left and -1.0 or 1.0, 1.0)
      setSpriteRotation(id, left and angle or -angle)
      -- the engine places a sprite's origin at the node's position less half the frame
      setSpriteOffset(id, round(rect.w / 2), round(rect.h / 2))
   end
   local injury = injuryShare()
   setSpriteColor(GREY_SPRITE, 255, 255, 255, round(255 * fade))
   setSpriteColor(FISH_SPRITE, 255, 255, 255, round(255 * fade * injury))

   -- the bulb at the lure's end, turned with the fish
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
   setHitboxEnabled(mLureHitbox, lureExposed())
end

-- out of the water it fades in; on every arc it fades out over the last part of the path, wherever that ends
local function updateFade(dt)
   local target = mVisible and waterFade(mHead:getY()) or 0.0
   local fade = mFade + clamp(target - mFade, -FADE_PER_S * dt, FADE_PER_S * dt)
   local on_arc = (mState == State.Leap) or (mState == State.HighJump) or (mState == State.Breach)
   if (on_arc and (mLeapTime > 0)) then
      local t = mStateTime / mLeapTime
      fade = math.min(fade, clamp((1.0 - t) / ARC_FADE_SHARE, 0.0, 1.0))
   elseif (mState == State.Dive) then
      fade = 0.0
   end
   mFade = fade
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

-- a regular arc cannot be struck, and touching it always hurts; the high jump, struck on its way down, neither
-- hurts nor shoves the player under it
local function updateBite()
   local biting = (mState == State.Leap)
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
   if (mHigh) then
      spawnBubbles(mHighX, y, HIGH_TAKE_OFF_BUBBLES, HIGH_BUBBLE_SPREAD_PX, BUBBLE_INTERVAL_S)
      return
   end
   spawnBubbles(from_x, y, TAKE_OFF_BUBBLES, BUBBLE_SPREAD_PX, BUBBLE_INTERVAL_S)
   if (mStateTime > (phase().tell_s / 2)) then
      spawnBubbles(to_x, y, LANDING_BUBBLES, BUBBLE_SPREAD_PX, BUBBLE_INTERVAL_S)
   end
end

-- the high jump comes out of the pool next to the player, at the pool edge nearest them
local function highJumpX()
   local px = mPlayerPosition:getX()
   local best_x, best_distance = nil, nil
   for _, pool in ipairs(mPools) do
      for _, edge in ipairs({{pool.left, 1}, {pool.right, -1}}) do
         local distance = math.abs(px - edge[1])
         if ((best_distance == nil) or (distance < best_distance)) then
            best_distance = distance
            best_x = edge[1] + edge[2] * HIGH_EDGE_GAP_PX
         end
      end
   end
   return best_x
end

local function startTell()
   chooseAttack()
   mAttacks = mAttacks + 1
   mHigh = (not mStrike) and (mAttacks >= phase().high_every)
   if (mHigh) then
      mAttacks = 0
      mHighX = highJumpX()
   end
   local from_x = mHigh and mHighX or takeOffPoints()
   spawnBubbles(from_x, surfaceY() + BUBBLE_DEPTH_PX, mHigh and HIGH_TELL_BUBBLES or TELL_BUBBLES,
      mHigh and HIGH_BUBBLE_SPREAD_PX or TELL_BUBBLE_SPREAD_PX, phase().tell_s)
   playSample("underwater_bubbles.ogg", mHigh and 1.0 or 0.6)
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
   mJawOpen = math.random() >= JAW_CLOSED_CHANCE
   setVisible(true)
   setHittable(true, false)
   enter(State.Leap)
end

-- straight up out of the pool next to the player, very high, and straight back down into it
local function startHighJump()
   local start_y = surfaceY() + START_DEPTH_PX
   local top = math.min(surfaceY() - HIGH_MIN_APEX_PX, mPlayerPosition:getY() - HIGH_ABOVE_PLAYER_PX)
   mHead = v2d.Vector2D(mHighX, start_y)
   mMoveFrom = v2d.Vector2D(mHighX, start_y)
   mMoveTo = v2d.Vector2D(mHighX, start_y)
   mMoveControl = v2d.Vector2D(mHighX, 2.0 * top - start_y)
   mLeapTime = phase().high_s
   mStruckThisLeap = false
   mJawOpen = true
   setVisible(true)
   setHittable(true, false)
   enter(State.HighJump)
end

-- up head first and down head first, a little off vertical towards the player; returns true when it is back in
local function updateHighJump()
   local done = glide(mLeapTime)
   local towards_player = (mPlayerPosition:getX() >= mHead:getX()) and 1 or -1
   local falling = mStateTime >= (mLeapTime / 2)
   local angle = falling and (-90 + HIGH_TILT_DEG) or (90 - HIGH_TILT_DEG)
   mHeadAngleDeg = (towards_player > 0) and angle or (180.0 - angle)
   return done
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

-- a ballistic arc (a quadratic curve at an even pace) between two points, topping out apex_px above the higher one
local function startArcTo(to_x, to_y, apex_px, duration_s)
   local from_x, from_y = mHead:getX(), mHead:getY()
   local top = math.min(from_y, to_y) - apex_px
   mMoveFrom = v2d.Vector2D(from_x, from_y)
   mMoveTo = v2d.Vector2D(to_x, to_y)
   mMoveControl = v2d.Vector2D((from_x + to_x) / 2, 2.0 * top - (from_y + to_y) / 2)
   mLeapTime = duration_s
end

-- a player on a ledge: breach straight up out of the outermost pool to their height, and back into it
local function startBreach()
   local pool = mPools[mFromPool]
   -- close to the ledge, so the lure, held out in front of its face, comes within the sword's reach there
   local x = (mPlayerPosition:getX() < pool.left) and (pool.left + BREACH_EDGE_INSET_PX) or (pool.right - BREACH_EDGE_INSET_PX)
   mHead = v2d.Vector2D(x, surfaceY() + START_DEPTH_PX)
   mHeadAngleDeg = 90.0
   local top = math.min(surfaceY() - MIN_APEX_PX, mPlayerPosition:getY() - BREACH_ABOVE_PLAYER_PX)
   startArcTo(x, surfaceY() + START_DEPTH_PX, surfaceY() + START_DEPTH_PX - top, BREACH_S)
   mStruckThisLeap = false
   mJawOpen = true
   mSpitsLeft = SPIT_COUNT
   mNextSpit = SPIT_FROM * BREACH_S
   setVisible(true)
   setHittable(true, false)
   enter(State.Breach)
end

local function spitAt()
   local facing = (mPlayerPosition:getX() >= mHead:getX()) and 1 or -1
   local dx = mPlayerPosition:getX() - mHead:getX()
   useWeapon(0, round(mHead:getX() + facing * MOUTH_X_PX), round(mHead:getY() + MOUTH_Y_PX),
      SPIT_IMPULSE_X * dx / 100.0, -SPIT_IMPULSE_UP)
   playSample("splash.ogg", 0.4)
end

-- it rises and falls facing the player, head tilted towards them, and spits around the top; returns true when
-- it is back in the water
local function updateBreach()
   local done = glide(mLeapTime)
   local facing_right = mPlayerPosition:getX() >= mHead:getX()
   local tilt = (mPlayerPosition:getY() < mHead:getY()) and BREACH_FACE_TILT_DEG or -BREACH_FACE_TILT_DEG
   mHeadAngleDeg = facing_right and tilt or (180.0 - tilt)
   if ((not mStruckThisLeap) and (mSpitsLeft > 0) and (mStateTime >= mNextSpit)) then
      spitAt()
      mSpitsLeft = mSpitsLeft - 1
      mNextSpit = mStateTime + SPIT_INTERVAL_S
   end
   return done
end

local function startDive()
   setHittable(false, false)
   enter(State.Dive)
end

-- under the water it sinks on the way it went in: the water takes its sideways speed and slows its fall, and it
-- fades out towards the floor; it never swims sideways or comes back up
-- the arc has already faded it out; the dive only ends the attack
local function updateDive(dt)
   return true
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
            startBreach()
         elseif (mHigh) then
            startHighJump()
         else
            startLeap()
         end
      end

   elseif (mState == State.HighJump) then
      if (updateHighJump()) then
         startDive()
      end

   elseif (mState == State.Breach) then
      if (updateBreach()) then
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
-- the water line: where it crosses it, a splash and waves like the player's, and bubbles where it goes in
local function updateWaterLine(dt)
   if (dt <= 0) then
      return
   end
   mVelocity = v2d.Vector2D((mHead:getX() - mPreviousHead:getX()) / dt, (mHead:getY() - mPreviousHead:getY()) / dt)
   local under = mHead:getY() > surfaceY()
   local crossed = (under ~= mUnderWater) and mVisible
   mUnderWater = under
   if (not crossed) then
      return
   end
   splashWater(mHead:getX(), surfaceY(), mVelocity:getY() * SURFACE_SPLASH_SHARE)
   playSample("splash.ogg", 0.8)
   if (under) then
      spawnBubbles(mHead:getX(), surfaceY() + ENTRY_BUBBLE_DEPTH_PX, ENTRY_BUBBLES, ENTRY_BUBBLE_SPREAD_PX, ENTRY_BUBBLE_S)
   end
end


------------------------------------------------------------------------------------------------------------------------
function initialize()
   addShapeCircle(HEAD_RADIUS_M, 0.0, 0.0)
   addSample(CLANK_SAMPLE)
   addSample(LURE_HIT_SAMPLE)
   addSample("splash.ogg")
   addSample("underwater_bubbles.ogg")
   setZ(ANGLER_Z)
   addSprite()   -- sprite 0 (the grey fish) exists already; then the red fish over it, and the bulb over both
   addSprite()
   -- it spits glowing orbs, so they show in the dark (the orb frame in its own sheet)
   addWeapon(WeaponType["Gun"], 1, BITE_DAMAGE, SPIT_GRAVITY, SPIT_RADIUS_M)
   updateProjectileTexture(0, properties.sprite, frames.orb.x, frames.orb.y, frames.orb.w, frames.orb.h)
   mLight = addLight(LIGHT_SIZE_PX, LIGHT_SIZE_PX, LIGHT_COLOUR[1], LIGHT_COLOUR[2], LIGHT_COLOUR[3], 0)
   -- the lure first: a sword stroke reports the first hitbox it touches, and one that reaches the lure
   -- usually touches the body as well
   mLureHitbox = addHitbox(0, 0, LURE_HITBOX_PX, LURE_HITBOX_PX)
   mBodyHitbox = addHitbox(-BODY_HITBOX_W_PX / 2, -BODY_HITBOX_H_PX / 2, BODY_HITBOX_W_PX, BODY_HITBOX_H_PX)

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
   mPreviousHead = mHead
   updateFight(dt)
   updateWaterLine(dt)
   updateFade(dt)
   setTransform(mHead:getX(), mHead:getY(), 0.0)
   drawAngler()
end


------------------------------------------------------------------------------------------------------------------------
function hit(damage, hitbox)
   if ((hitbox ~= mLureHitbox) or (not lureExposed())) then
      playSample(CLANK_SAMPLE, 0.7)
      return
   end

   flash()
   mStruckAt = mElapsed
   boom(0.0, 1.0, HIT_SHAKE)
   playSample(LURE_HIT_SAMPLE, 1.0)
   mStruckThisLeap = true
   setHitboxEnabled(mLureHitbox, false)
   if (mState == State.Leap) then
      flinch()
   end
   mPhaseHits = mPhaseHits + 1
   if (mPhaseHits >= HITS_PER_PHASE) then
      boom(0.0, 1.0, PHASE_SHAKE)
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
