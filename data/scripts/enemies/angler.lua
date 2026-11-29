------------------------------------------------------------------------------------------------------------------------
-- The atrium anglerfish: a deep-sea angler in the flooded atrium. It lurks in one pool, leaps out over the stone or
-- platform the player stands on in one arc and dives into the pool on the other side; bubbles rising where it will
-- come out and where it will land announce each leap. Its jaws bite only on these leaps. The glowing lure in front of
-- its face is the only weak spot and a light in the room.
-- Every leap skims over the stones at head height, so the player ducks to let it pass.
-- Bubbles tell what comes: a few, and it leaps in an arc that cannot be struck; many, and it shoots straight up out
-- of the pool next to the player, very high, and falls straight back into it, lure first: on the way down the lure
-- passes the platform's edge and can be struck, while its body stays over its own pool and does no harm.
-- At a ledge, many bubbles likewise mean a breach whose lure opens on the way down; with a few, the lure stays dim.
-- A player on a ledge beyond the outermost pool is attacked from the water: the fish breaches straight up out of
-- that pool to their height, spits glowing orbs at them from the top and falls back in; while it is up, its lure can
-- be struck from the ledge's edge.
-- Between attacks only its lure glows under the water, drifting towards the player and then gliding to where it will
-- come out.
-- Wherever it crosses the water line it splashes like the player: a splash, waves on the surface, and bubbles when
-- it goes in. It fades out over the end of every arc.
-- Every hit on the lure makes it furious: the water boils in every pool at once, then it hops fast out of and
-- into every pool in a row towards the far end, biting. Struck from a ledge, it rises out of the pool by the ledge
-- instead and sprays its orbs like a sprinkler, sweeping across the sky; they hover, then all hunt the player like
-- rockets until they burn out. From the second phase on it fans hunting orbs out over its back at the top of every
-- leap, high jump and furious hop too.
-- Three hits end a phase, three phases kill it. Sword hits on its body only clank; only a hit on the lure flashes it.
--
-- The fight is one state machine: STATES holds what every state does on enter, update and exit, and
-- chooseNextState holds every transition.
--
-- Level object: a rectangle whose top edge lies on the water surface, over the pools and what is between them.
--   pools   the pools' x ranges in level pixels, "x0-x1,x0-x1,..." (default: the rectangle is one pool)
--
-- Sprites come from enemy_angler.png (tools/pixelart, assets/catacombs/angler.json): the fish facing right with its
-- jaw closed or open, red and in grey, its bulb dark, and the lit bulb on its own. The engine turns the fish along its
-- path and mirrors it when it faces left.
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
-- a bite on an arc kicks the player up and on in the fish's direction, off their stone into the pool it dives into
local BITE_REACH_W_PX = 56            -- the biting part of the fish, around its centre
local BITE_REACH_H_PX = 40
-- a breach bites with its jaws only: a player at the very edge of the ledge is bitten and kicked back against the
-- wall, one a step back, where the lure is struck from, is not
local JAW_BITE_PX = 24
local DUCK_CLEARANCE_PX = 26          -- ducking, the bite's lowest part passes over them, also where the arc dips 9 px
local BITE_KNOCK_BACK_X_M_S = 3.5
local BITE_KNOCK_BACK_UP_M_S = 3.0
local BITE_KNOCK_BACK_S = 0.5         -- the player's own control is suspended this long
local BITE_SHAKE = 0.3
local BITE_MIN_VISIBILITY = 0.5       -- it bites only once it is this far out of the water
-- the water surface is pinned at the pool's edges: the fish's full speed would drag the whole surface down like a
-- rubber band, so it passes on only a share of it
local SURFACE_SPLASH_SHARE = 0.25
-- high_every: every this many attacks is a high jump, high_s long
local PHASES = {
   {leap_s = 1.8, leaps = 1, high_every = 3, high_s = 2.4},
   {leap_s = 1.5, leaps = 1, high_every = 2, high_s = 2.2},
   {leap_s = 1.3, leaps = 2, high_every = 2, high_s = 2.0},  -- leaps straight back once
}
-- the more it is hurt, the sooner it comes back: the lurk between attacks and the warning bubbles shrink with every
-- hit, from unhurt to its last hit; the warning never gets too short to read
local LURK_UNHURT_S = 2.0
local LURK_LAST_HIT_S = 0.4
local TELL_UNHURT_S = 1.4
local TELL_LAST_HIT_S = 0.7
-- under water between attacks only its lure shows, a dim glow tinted by the water: it drifts towards the pool nearest
-- the player while the fish lurks, stalking them, and glides to where it will come out while the bubbles warn
local GLIMMER_DEPTH_PX = 34           -- the fish's centre this far under the surface
local GLIMMER_ALPHA = 0.55
local GLIMMER_DRIFT_PX_S = 70
local GLIMMER_DASH_PX_S = 360
local GLIMMER_POOL_INSET_PX = 14      -- it stays this far inside the pool's edges
local START_DEPTH_PX = 40             -- the fish starts and ends a high jump or breach this far under the surface
local EDGE_INSET_PX = 24              -- a breach's bubbles rise this far inside its pool's edges
-- a leap leaves and enters the water almost straight up and down, out of the far half of each pool: the fish is
-- about as wide as a pool, and a slanted take-off would drag its body over the stone next to it
local LEAP_DEPTH_PX = 70              -- it starts and ends this far under the surface, already fast
local LEAP_EDGE_INSET_PX = 30         -- this far inside the pools' far edges, at most half a pool
-- a leap skims over the stone at head height: the bite reaches 8 px below a standing player's head (24 px above
-- their position), so standing they are bitten; ducking takes their head DUCK_CLEARANCE_PX lower and lets it pass
local APEX_ABOVE_PLAYER_PX = 36
local MIN_APEX_PX = 56                -- above the surface, when no player is between the pools
-- a player on a ledge: it breaches straight up out of the outermost pool to their height and spits at them
local BREACH_EDGE_INSET_PX = 30         -- it breaches this far into the pool from the edge nearest the player
local BREACH_S = 1.6
local BREACH_ABOVE_PLAYER_PX = 36     -- the breach tops out this far above the player's centre: its head clears theirs
local BREACH_FACE_TILT_DEG = 20       -- facing the player, its head tilted towards them
local SPIT_FROM = 0.1                 -- share of the breach: it spits on the way up, so the orbs land before the lure opens
local BREACH_STRIKE_FROM = 0.5        -- the lure can be struck from this share of the breach on: on the way down
local SPIT_COUNT = 3
local SPIT_INTERVAL_S = 0.1
-- every orb is lobbed to land on the player's centre after this long, where they are when it is spat
local SPIT_FLIGHT_S = 0.45            -- the breach's orbs land by 0.8 s, before its lure opens on the way down
local SPIT_GRAVITY = 0.5
local SPIT_RADIUS_M = 0.1
-- the engine fires an orb with an impulse: velocity times the orb's mass (a disc, density 1 kg/m^2), and gravity
-- pulls it down at the world's gravity (data/config/physics.json) times SPIT_GRAVITY
local SPIT_MASS_KG = math.pi * SPIT_RADIUS_M * SPIT_RADIUS_M
local WORLD_GRAVITY_M_S2 = 8.0
local PIXELS_PER_M = 48.0
local MOUTH_X_PX = 24                 -- where the orb leaves its mouth, from the fish's centre, facing right
local MOUTH_Y_PX = 4
-- the high jump: straight up out of the pool next to the player and straight back down into it
local HIGH_ABOVE_PLAYER_PX = 110      -- its top over the player's centre: the whole fall passes them
local HIGH_MIN_APEX_PX = 140          -- above the surface at least
local HIGH_EDGE_GAP_PX = 30           -- its centre this far into the pool from the edge nearest the player
local HIGH_TILT_DEG = 10              -- a little off vertical, facing the player, so the lure leans their way
local HIGH_STRIKE_FROM = 0.5          -- the lure can be struck from this share of the jump on: on the way down

-- furious: struck, it answers with a run: the water boils in every pool, then it hops fast out of and
-- into every pool in a row, towards the far end, biting
local FURIOUS_TELL_S = 1.0
-- the pools it will come out of bubble like before a high jump, all of them before the run, then those still
-- ahead of it; the bubbles stay this far inside a pool's edges, as bubbles outside the water pop
local FURIOUS_BUBBLE_EDGE_PX = 8
local FURIOUS_SHAKE = 0.3
local FURIOUS_HOP_S = 1.2               -- about a leap's pace: the rage is in the hops following each other without a pause
local FURIOUS_MIN_APEX_PX = 88        -- above the surface, when no player is between the pools: clears the stones
-- the orbs are a show, not physics: they glide out in a pattern without gravity, slow down to a hover, and then all
-- of a pattern turn on the player at the same moment and dart in as a swarm
-- struck from a ledge, a run would miss the player: it rises out of the pool by the ledge instead and sprays its orbs
-- like a sprinkler, sweeping back and forth across the sky three times; they hunt the player until they burn out,
-- slower than the player walks (2.5 m/s) and jumps (2.4 m/s)
local FURIOUS_SPIT_S = 2.4
local FURIOUS_SPIT_ABOVE_PLAYER_PX = 64
local FURIOUS_SPIT_FROM = 0.25        -- share of the rise: it starts spitting on the way up
local FURIOUS_SPIT_COUNT = 80
local FURIOUS_SPIT_DURATION_S = 1.0   -- all of them within this time, several per frame
local FURIOUS_SPIT_SWEEPS = 3         -- back and forth across the sky this many times
local FURIOUS_SPIT_FROM_DEG = -20     -- the sweep's ends: all upwards, and a little below level on both sides
local FURIOUS_SPIT_TO_DEG = 200
local FURIOUS_SPIT_HOVER_S = 0.4      -- after the last orb they all hover this long, then turn on the player together
local LEDGE_RAGE_ORB = {launch_m_s = 6.0, drag = 2.2, speed_m_s = 2.0, turn_rate_deg_s = 140, hunt_s = 5.0,
   lifetime_s = 6.0}
-- hurt, it bursts orbs at the top of every leap, high jump and furious hop: an even fan over its back that glides
-- out, hovers, and then hunts the player hard for a moment and streaks on; a player who keeps moving makes them miss
local APEX_BURST_COUNTS = {0, 12, 24}  -- per phase
local APEX_FAN_FROM_DEG = -15
local APEX_FAN_TO_DEG = 195
local APEX_HOVER_S = 0.9              -- gliding out and hovering until they all turn on the player
local APEX_ORB = {launch_m_s = 5.0, drag = 2.4, speed_m_s = 2.6, turn_rate_deg_s = 360, hunt_s = 0.6, lifetime_s = 4.0}

-- beaten, it stays down this long before it is gone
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

-- the lure is always lit out of the water, and can be struck once per attack; struck, it goes out for a moment,
-- flickers back on and stays dim for the rest of the attack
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

-- it never vanishes at once: its transparency follows the water at most this fast
local ARC_FADE_SHARE = 1.0 / 6.0      -- it fades out over this last share of every arc
local FADE_PER_S = 1.6

-- a hit that counts shakes the screen a little, the last hit of a phase more
local HIT_SHAKE = 0.25
local PHASE_SHAKE = 0.6

-- the orbs it spits glow and pulse (tools/pixelart: python -m pixelart.glow_orb)
local ORB_SPRITE = "data/sprites/enemy_angler_orb.png"
local ORB_FRAME_PX = 24
local ORB_FRAME_COUNT = 4
local ORB_FRAME_S = 0.08

local CLANK_SAMPLE = "arrow_hit_1.ogg"
local LURE_HIT_SAMPLE = "arrow_hit_2.ogg"


------------------------------------------------------------------------------------------------------------------------
-- state
mState = "lurk"
mStateTime = 0
mStartPosition = v2d.Vector2D(0, 0)
mPlayerPosition = v2d.Vector2D(0, 0)
mPools = {}
mPoolsText = nil
mWidthPx = 0
mPhase = 1
mPhaseHits = 0
mLeapsLeft = 0
mAttack = "leap"                      -- the coming attack: leap, high_jump or breach
mAttacksSinceChance = 0
mIsChance = false                     -- the coming attack is a chance to strike: a high jump or a near breach
mFromPool = 1
mToPool = 2
mHighJumpX = 0
mIsFuriousRunDue = false               -- struck: the next thing it does is a furious run
mFuriousStep = 1                      -- the run's direction through the pools, +1 or -1
mFuriousAttack = "furious_hop"        -- the rage: furious_hop (a run through the pools) or furious_spit (from a ledge)
mStruckThisAttack = false
mBitThisAttack = false
mBurstThisAttack = false
mHead = v2d.Vector2D(0, 0)            -- the fish's centre
mHeadAngleDeg = 90.0
mPreviousHead = v2d.Vector2D(0, 0)
mMoveFrom = v2d.Vector2D(0, 0)
mMoveTo = v2d.Vector2D(0, 0)
mMoveControl1 = v2d.Vector2D(0, 0)
mMoveControl2 = v2d.Vector2D(0, 0)
mArcTime = 0                          -- the current arc's duration (a flinch shortens what is left of it)
mUnderWater = true
mVisible = false
mFade = 0                             -- how visible the fish is, 0..1, following the water gradually
mJawOpen = true                       -- this attack comes with the mouth open
mNextBubbles = 0
mSpitsLeft = 0
mNextSpit = 0
mElapsed = 0
mStruckAt = -100                      -- when the lure was last struck (mElapsed)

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

local function isPlayerRightOf(x)
   return mPlayerPosition:getX() >= x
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
local function poolsAroundPlayer()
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
   local inset_a = math.min(LEAP_EDGE_INSET_PX, (a.right - a.left) / 2)
   local inset_b = math.min(LEAP_EDGE_INSET_PX, (b.right - b.left) / 2)
   if ((from == to) or (a.left < b.left)) then
      return a.left + inset_a, b.right - inset_b
   end
   return a.right - inset_a, b.left + inset_b
end

-- a breach leaves its pool at the side away from the ledge and comes back in at the side nearest it
local function breachPoints(pool)
   local p = mPools[pool]
   if (mPlayerPosition:getX() < p.left) then
      return p.right - EDGE_INSET_PX, p.left + EDGE_INSET_PX
   end
   return p.left + EDGE_INSET_PX, p.right - EDGE_INSET_PX
end

local function takeOffPoints()
   if (mAttack == "breach") then
      return breachPoints(mFromPool)
   end
   return leapPoints(mFromPool, mToPool)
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

-- a breach at a player on a ledge, else a leap over them, between the pools around them
local function chooseAttackAndPools()
   local ledge = ledgePool()
   if (ledge ~= nil) then
      mAttack = "breach"
      mFromPool, mToPool = ledge, ledge
   else
      mAttack = "leap"
      mFromPool, mToPool = poolsAroundPlayer()
   end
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

-- along the current arc (a cubic curve) at an even pace; returns true at its end
local function followArc()
   local t = clamp(mStateTime / mArcTime, 0.0, 1.0)
   local u = 1.0 - t
   local a, b, c, d = u * u * u, 3.0 * u * u * t, 3.0 * u * t * t, t * t * t
   moveHead(
      a * mMoveFrom:getX() + b * mMoveControl1:getX() + c * mMoveControl2:getX() + d * mMoveTo:getX(),
      a * mMoveFrom:getY() + b * mMoveControl1:getY() + c * mMoveControl2:getY() + d * mMoveTo:getY()
   )
   return mStateTime >= mArcTime
end

-- a parabola from the head's position to (to_x, to_y) bending through (control_x, control_y), as a cubic curve
local function setParabolaTo(control_x, control_y, to_x, to_y)
   local from_x, from_y = mHead:getX(), mHead:getY()
   mMoveFrom = v2d.Vector2D(from_x, from_y)
   mMoveTo = v2d.Vector2D(to_x, to_y)
   mMoveControl1 = v2d.Vector2D(from_x + 2.0 * (control_x - from_x) / 3.0, from_y + 2.0 * (control_y - from_y) / 3.0)
   mMoveControl2 = v2d.Vector2D(to_x + 2.0 * (control_x - to_x) / 3.0, to_y + 2.0 * (control_y - to_y) / 3.0)
end

-- a parabola from (from_x, from_y) to (to_x, to_y) whose top lies at top_y: a parabola is halfway at
-- (start + 2 control + end) / 4
local function setArc(from_x, from_y, to_x, to_y, top_y, duration_s)
   mHead = v2d.Vector2D(from_x, from_y)
   setParabolaTo((from_x + to_x) / 2, 2.0 * top_y - (from_y + to_y) / 2, to_x, to_y)
   mArcTime = duration_s
end

-- straight up out of the water at from_x, over, and straight down into it at to_x, topping out at top_y: with
-- both controls at the same height c the curve tops out at from_y + 3/4 (c - from_y)
local function setUprightArc(from_x, to_x, from_y, top_y, duration_s)
   local control_y = from_y + (top_y - from_y) / 0.75
   mHead = v2d.Vector2D(from_x, from_y)
   mMoveFrom = v2d.Vector2D(from_x, from_y)
   mMoveTo = v2d.Vector2D(to_x, from_y)
   mMoveControl1 = v2d.Vector2D(from_x, control_y)
   mMoveControl2 = v2d.Vector2D(to_x, control_y)
   mArcTime = duration_s
end

local function setHittable(body, lure)
   setHitboxEnabled(mBodyHitbox, body)
   setHitboxEnabled(mLureHitbox, lure)
end

-- out of the water for an attack, the lure struck at most once
local function surface()
   mStruckThisAttack = false
   mBitThisAttack = false
   mBurstThisAttack = false
   mVisible = true
   setHittable(true, false)
end


------------------------------------------------------------------------------------------------------------------------
-- the states' work
local function enterLurk()
   mLeapsLeft = phase().leaps
end

-- the fish (unseen, only its lure glows) glides under the water towards target_x at speed_px_s
local function glideUnderWaterTo(target_x, speed_px_s, dt)
   local target_y = surfaceY() + GLIMMER_DEPTH_PX
   local dx, dy = target_x - mHead:getX(), target_y - mHead:getY()
   local distance = math.sqrt(dx * dx + dy * dy)
   local step = math.min(distance, speed_px_s * dt)
   if (distance > 0.5) then
      moveHead(mHead:getX() + dx / distance * step, mHead:getY() + dy / distance * step)
   end
end

-- the x in the pool nearest the player, as close to them as the pool allows
local function nearestPoolX()
   local px = mPlayerPosition:getX()
   local best_x, best_distance = mHead:getX(), nil
   for _, pool in ipairs(mPools) do
      local x = clamp(px, pool.left + GLIMMER_POOL_INSET_PX, pool.right - GLIMMER_POOL_INSET_PX)
      local distance = math.abs(px - x)
      if ((best_distance == nil) or (distance < best_distance)) then
         best_x, best_distance = x, distance
      end
   end
   return best_x
end

-- how hurt it is, 0 (unhurt, grey) .. 1 (its last hit, full red)
local function injuryShare()
   local hits = (math.min(mPhase, #PHASES + 1) - 1) * HITS_PER_PHASE + mPhaseHits
   return clamp(hits / (#PHASES * HITS_PER_PHASE), 0.0, 1.0)
end

local function lurkTime()
   return lerp(LURK_UNHURT_S, LURK_LAST_HIT_S, injuryShare())
end

local function tellTime()
   return lerp(TELL_UNHURT_S, TELL_LAST_HIT_S, injuryShare())
end

local function updateLurk(dt)
   glideUnderWaterTo(nearestPoolX(), GLIMMER_DRIFT_PX_S, dt)
   return mStateTime >= lurkTime()
end

-- every high_every-th attack is a chance to strike, announced by many bubbles: between the pools a high jump, at a
-- ledge a breach whose lure opens; the others are a leap over the player, or a breach that only spits
local function enterTell()
   chooseAttackAndPools()
   mAttacksSinceChance = mAttacksSinceChance + 1
   mIsChance = (mAttacksSinceChance >= phase().high_every)
   if (mIsChance) then
      mAttacksSinceChance = 0
      if (mAttack == "leap") then
         mAttack = "high_jump"
         mHighJumpX = highJumpX()
      end
   end
   local from_x = (mAttack == "high_jump") and mHighJumpX or takeOffPoints()
   spawnBubbles(from_x, surfaceY() + BUBBLE_DEPTH_PX, mIsChance and HIGH_TELL_BUBBLES or TELL_BUBBLES,
      mIsChance and HIGH_BUBBLE_SPREAD_PX or TELL_BUBBLE_SPREAD_PX, tellTime())
   playSample("underwater_bubbles.ogg", mIsChance and 1.0 or 0.6)
   mNextBubbles = 0
end

-- bubbles rise from inside the water where it will come out and, thinner, where it will land
local function updateTell(dt)
   mNextBubbles = mNextBubbles - dt
   if (mNextBubbles <= 0) then
      mNextBubbles = BUBBLE_INTERVAL_S
      local from_x, to_x = takeOffPoints()
      local y = surfaceY() + BUBBLE_DEPTH_PX
      if (mIsChance) then
         local chance_x = (mAttack == "high_jump") and mHighJumpX or from_x
         spawnBubbles(chance_x, y, HIGH_TAKE_OFF_BUBBLES, HIGH_BUBBLE_SPREAD_PX, BUBBLE_INTERVAL_S)
      else
         spawnBubbles(from_x, y, TAKE_OFF_BUBBLES, BUBBLE_SPREAD_PX, BUBBLE_INTERVAL_S)
         if (mStateTime > (tellTime() / 2)) then
            spawnBubbles(to_x, y, LANDING_BUBBLES, BUBBLE_SPREAD_PX, BUBBLE_INTERVAL_S)
         end
      end
   end
   local from_x = (mAttack == "high_jump") and mHighJumpX or takeOffPoints()
   glideUnderWaterTo(from_x, GLIMMER_DASH_PX_S, dt)
   return mStateTime >= tellTime()
end

-- out of one pool, over the player, into the other; the arc's top a jump above the player when they are under it
-- an arc's top: min_apex_px above the surface, and a jump above the player when they are under it
local function leapTopY(from_x, to_x, min_apex_px)
   local top_y = surfaceY() - min_apex_px
   local px = mPlayerPosition:getX()
   if ((px > math.min(from_x, to_x)) and (px < math.max(from_x, to_x))) then
      top_y = math.min(top_y, mPlayerPosition:getY() - APEX_ABOVE_PLAYER_PX)
   end
   return top_y
end

local function enterLeap()
   local from_x, to_x = takeOffPoints()
   local start_y = surfaceY() + LEAP_DEPTH_PX
   setUprightArc(from_x, to_x, start_y, leapTopY(from_x, to_x, MIN_APEX_PX), phase().leap_s)
   mHeadAngleDeg = 90.0
   mJawOpen = math.random() >= JAW_CLOSED_CHANCE
   surface()
end

-- straight up out of the pool by the ledge, close to it, above_player_px over the player, and back in
local function riseByLedge(above_player_px, duration_s)
   local pool = mPools[mFromPool]
   local x = (mPlayerPosition:getX() < pool.left) and (pool.left + BREACH_EDGE_INSET_PX) or (pool.right - BREACH_EDGE_INSET_PX)
   local start_y = surfaceY() + START_DEPTH_PX
   local top_y = math.min(surfaceY() - MIN_APEX_PX, mPlayerPosition:getY() - above_player_px)
   setArc(x, start_y, x, start_y, top_y, duration_s)
   mHeadAngleDeg = 90.0
   mJawOpen = true
   surface()
end

local function mouthPosition()
   local facing = isPlayerRightOf(mHead:getX()) and 1 or -1
   return round(mHead:getX() + facing * MOUTH_X_PX), round(mHead:getY() + MOUTH_Y_PX)
end

-- facing the player while rising and falling, head tilted towards them
local function facePlayerFromPool()
   local tilt = (mPlayerPosition:getY() < mHead:getY()) and BREACH_FACE_TILT_DEG or -BREACH_FACE_TILT_DEG
   mHeadAngleDeg = isPlayerRightOf(mHead:getX()) and tilt or (180.0 - tilt)
end

-- the run goes towards the end with more pools ahead
local function enterFuriousTell()
   mIsFuriousRunDue = false
   local ledge = ledgePool()
   if (ledge ~= nil) then
      mFuriousAttack = "furious_spit"
      mFromPool, mToPool = ledge, ledge
   else
      mFuriousAttack = "furious_hop"
   end
   mFuriousStep = ((mFromPool - 1) > (#mPools - mFromPool)) and -1 or 1
   mNextBubbles = 0
   boom(0.0, 1.0, FURIOUS_SHAKE)
   playSample("underwater_bubbles.ogg", 1.0)
end

-- a stream of bubbles in the pools from first_pool on, in the run's direction, up to last_pool if given
local function streamFuriousBubbles(dt, first_pool, last_pool)
   mNextBubbles = mNextBubbles - dt
   if (mNextBubbles > 0) then
      return
   end
   mNextBubbles = BUBBLE_INTERVAL_S
   local pool_index = first_pool
   while ((pool_index >= 1) and (pool_index <= #mPools)) do
      local pool = mPools[pool_index]
      local spread = math.max(0, (pool.right - pool.left) / 2 - FURIOUS_BUBBLE_EDGE_PX)
      spawnBubbles((pool.left + pool.right) / 2, surfaceY() + BUBBLE_DEPTH_PX, HIGH_TAKE_OFF_BUBBLES, spread,
         BUBBLE_INTERVAL_S)
      if (pool_index == last_pool) then
         return
      end
      pool_index = pool_index + mFuriousStep
   end
end

-- the pools it will come out of: all of them before a run, the one by the ledge before a spit
local function updateFuriousTell(dt)
   if (mFuriousAttack == "furious_spit") then
      streamFuriousBubbles(dt, mFromPool, mFromPool)
   else
      streamFuriousBubbles(dt, (mFuriousStep > 0) and 1 or #mPools, nil)
   end
   return mStateTime >= FURIOUS_TELL_S
end

local function updateFuriousHop(dt)
   streamFuriousBubbles(dt, mToPool, nil)
   return followArc()
end

local function enterFuriousSpit()
   riseByLedge(FURIOUS_SPIT_ABOVE_PLAYER_PX, FURIOUS_SPIT_S)
   mSpitsLeft = FURIOUS_SPIT_COUNT
   mNextSpit = FURIOUS_SPIT_FROM * FURIOUS_SPIT_S
end

-- an orb gliding out at angle_deg (counter-clockwise, 0 is right); after free_flight_s it hunts the player as the
-- kind says
local function spitHomingOrb(kind, angle_deg, free_flight_s)
   local mouth_x, mouth_y = mouthPosition()
   local angle = math.rad(angle_deg)
   local impulse_x = math.cos(angle) * kind.launch_m_s * SPIT_MASS_KG
   local impulse_y = -math.sin(angle) * kind.launch_m_s * SPIT_MASS_KG
   useWeaponHoming(0, mouth_x, mouth_y, impulse_x, impulse_y, free_flight_s, kind.speed_m_s, kind.turn_rate_deg_s,
      kind.hunt_s, kind.lifetime_s, kind.drag)
end

-- all at once, one splash for the whole burst
-- an even fan, all at once, one splash for the whole burst
local function spitHomingFan(count, kind)
   playSample("splash.ogg", 0.8)
   for i = 1, count do
      local share = (i - 0.5) / count
      spitHomingOrb(kind, lerp(APEX_FAN_FROM_DEG, APEX_FAN_TO_DEG, share), APEX_HOVER_S)
   end
end

local function updateFuriousSpit()
   local done = followArc()
   facePlayerFromPool()
   while ((mSpitsLeft > 0) and (mStateTime >= mNextSpit)) do
      -- one splash for the whole burst: a sound per orb would take every free sound slot
      if (mSpitsLeft == FURIOUS_SPIT_COUNT) then
         playSample("splash.ogg", 0.8)
      end
      -- the sprinkler: the angle sweeps back and forth; each orb hovers until the last one is out, plus a beat, so
      -- they all turn on the player together
      local index = FURIOUS_SPIT_COUNT - mSpitsLeft
      local sweep = (index * FURIOUS_SPIT_SWEEPS / FURIOUS_SPIT_COUNT) % 1.0
      local across = 1.0 - math.abs(2.0 * sweep - 1.0)
      local spat_at_s = index * FURIOUS_SPIT_DURATION_S / FURIOUS_SPIT_COUNT
      spitHomingOrb(LEDGE_RAGE_ORB, lerp(FURIOUS_SPIT_FROM_DEG, FURIOUS_SPIT_TO_DEG, across),
         (FURIOUS_SPIT_DURATION_S - spat_at_s) + FURIOUS_SPIT_HOVER_S)
      mSpitsLeft = mSpitsLeft - 1
      mNextSpit = mNextSpit + FURIOUS_SPIT_DURATION_S / FURIOUS_SPIT_COUNT
   end
   return done
end

local function enterFuriousHop()
   mToPool = mFromPool + mFuriousStep
   local from_x, to_x = leapPoints(mFromPool, mToPool)
   local start_y = surfaceY() + LEAP_DEPTH_PX
   setUprightArc(from_x, to_x, start_y, leapTopY(from_x, to_x, FURIOUS_MIN_APEX_PX), FURIOUS_HOP_S)
   mJawOpen = true
   surface()
end

local function hasFuriousHopAhead()
   local next_pool = mFromPool + mFuriousStep
   return (next_pool >= 1) and (next_pool <= #mPools)
end

-- straight up out of the pool next to the player, very high, and straight back down into it
local function enterHighJump()
   local start_y = surfaceY() + START_DEPTH_PX
   local top_y = math.min(surfaceY() - HIGH_MIN_APEX_PX, mPlayerPosition:getY() - HIGH_ABOVE_PLAYER_PX)
   setArc(mHighJumpX, start_y, mHighJumpX, start_y, top_y, phase().high_s)
   mJawOpen = true
   surface()
end

-- up head first and down head first, a little off vertical towards the player
local function updateHighJump()
   local done = followArc()
   local falling = mStateTime >= (mArcTime / 2)
   local angle = falling and (-90 + HIGH_TILT_DEG) or (90 - HIGH_TILT_DEG)
   mHeadAngleDeg = isPlayerRightOf(mHead:getX()) and angle or (180.0 - angle)
   return done
end

-- a player on a ledge: straight up out of the outermost pool, close to the ledge, to their height, and back in;
-- the lure, held out in front of its face, comes within the sword's reach there
local function enterBreach()
   riseByLedge(BREACH_ABOVE_PLAYER_PX, BREACH_S)
   mSpitsLeft = SPIT_COUNT
   mNextSpit = SPIT_FROM * BREACH_S
end

local function spitAtPlayer(flight_s)
   local mouth_x, mouth_y = mouthPosition()
   local dx_m = (mPlayerPosition:getX() - mouth_x) / PIXELS_PER_M
   local dy_m = (mPlayerPosition:getY() - mouth_y) / PIXELS_PER_M
   local gravity = WORLD_GRAVITY_M_S2 * SPIT_GRAVITY
   local velocity_x = dx_m / flight_s
   local velocity_y = dy_m / flight_s - 0.5 * gravity * flight_s
   useWeapon(0, mouth_x, mouth_y, velocity_x * SPIT_MASS_KG, velocity_y * SPIT_MASS_KG)
   playSample("splash.ogg", 0.4)
end

-- it rises and falls facing the player, head tilted towards them, and spits around the top, unless struck
local function updateBreach()
   local done = followArc()
   facePlayerFromPool()
   if ((not mStruckThisAttack) and (mSpitsLeft > 0) and (mStateTime >= mNextSpit)) then
      spitAtPlayer(SPIT_FLIGHT_S)
      mSpitsLeft = mSpitsLeft - 1
      mNextSpit = mStateTime + SPIT_INTERVAL_S
   end
   return done
end

-- back in the water at the end of an arc, gone from sight: the next attack starts from the pool it went into
local function exitArc()
   setHittable(false, false)
   mVisible = false
   mFade = 0.0
   mFromPool = mToPool
end

local function returnTrue()
   return true
end

local function returnFalse()
   return false
end


------------------------------------------------------------------------------------------------------------------------
-- the state machine
-- enter/update/exit: update(dt) returns true when the state is done
-- arc: it is out of the water on an arc (fades out at its end, shows its jaw); bites: touching it hurts (its body,
-- or with bites_with_jaws only its jaws)
-- bursts_at_top: badly hurt, it bursts homing orbs at the top of the arc
-- glimmers: it is under water and only its lure shows, dimly
-- isLureOpen: whether the lure can be struck now (once per attack, and only while it is out of the water)
local STATES = {
   lurk = {
      enter = enterLurk,
      update = updateLurk,
      glimmers = true
   },
   tell = {
      enter = enterTell,
      update = updateTell,
      glimmers = true
   },
   leap = {
      enter = enterLeap,
      update = followArc,
      exit = exitArc,
      arc = true,
      bites = true,
      bursts_at_top = true
   },
   high_jump = {
      enter = enterHighJump,
      update = updateHighJump,
      exit = exitArc,
      arc = true,
      bursts_at_top = true,
      isLureOpen = function() return mStateTime >= (HIGH_STRIKE_FROM * mArcTime) end
   },
   breach = {
      enter = enterBreach,
      update = updateBreach,
      exit = exitArc,
      arc = true,
      bites = true,
      bites_with_jaws = true,
      isLureOpen = function() return mIsChance and (mStateTime >= (BREACH_STRIKE_FROM * mArcTime)) end
   },
   furious_tell = {
      enter = enterFuriousTell,
      update = updateFuriousTell
   },
   furious_spit = {
      enter = enterFuriousSpit,
      update = updateFuriousSpit,
      exit = exitArc,
      arc = true
   },
   furious_hop = {
      enter = enterFuriousHop,
      update = updateFuriousHop,
      exit = exitArc,
      arc = true,
      bites = true,
      bursts_at_top = true
   },
   sink = {
      update = function() return mStateTime >= SINK_S end
   },
   dead = {
      enter = function() die() end,
      update = returnFalse
   },
}

-- every transition: the state that follows the current one once it is done and has been left
local function chooseNextState()
   if (mState == "lurk") then
      return "tell"
   end
   if (mState == "tell") then
      return mAttack
   end
   if (mState == "furious_tell") then
      return mFuriousAttack
   end
   if (STATES[mState].arc) then
      if (mPhase > #PHASES) then
         return "sink"
      end
      if ((mState == "furious_hop") and hasFuriousHopAhead()) then
         return "furious_hop"
      end
      if (mIsFuriousRunDue and (#mPools > 1)) then
         return "furious_tell"
      end
      -- a late phase leaps straight on, from the pool it is in, over the player wherever they are now
      if (mLeapsLeft > 1) then
         mLeapsLeft = mLeapsLeft - 1
         chooseAttackAndPools()
         return "leap"
      end
      return "lurk"
   end
   return "dead"
end

local function moveToNextState()
   local exit = STATES[mState].exit
   if (exit ~= nil) then
      exit()
   end
   mState = chooseNextState()
   mStateTime = 0
   local enter = STATES[mState].enter
   if (enter ~= nil) then
      enter()
   end
end

local function isLureExposed()
   if (mStruckThisAttack or (mFade < LURE_VULNERABLE_ALPHA)) then
      return false
   end
   local isLureOpen = STATES[mState].isLureOpen
   return (isLureOpen ~= nil) and isLureOpen()
end

-- bitten once per attack: hurt, and kicked on the way the fish flies
local function bitePlayer()
   mBitThisAttack = true
   local direction = mMoveTo:getX() - mMoveFrom:getX()
   if (direction == 0) then
      direction = mPlayerPosition:getX() - mHead:getX()
   end
   local sign = (direction >= 0) and 1 or -1
   damage(BITE_DAMAGE, 0, 0)
   knockBackPlayer(sign * BITE_KNOCK_BACK_X_M_S, -BITE_KNOCK_BACK_UP_M_S, BITE_KNOCK_BACK_S)
   boom(0.0, 1.0, BITE_SHAKE)
end

-- a leap or a furious hop bites whoever its body touches while it is out of the water, a breach whoever its jaws
-- touch; the high jump neither hurts nor shoves the player
local function updateBite()
   local state = STATES[mState]
   local biting = (state.bites == true)
   setActive(biting)
   setDamage(0)
   if ((not biting) or mBitThisAttack or (mFade < BITE_MIN_VISIBILITY)) then
      return
   end
   local centre_x, centre_y, width, height = mHead:getX(), mHead:getY(), BITE_REACH_W_PX, BITE_REACH_H_PX
   if (state.bites_with_jaws) then
      centre_x, centre_y = mouthPosition()
      width, height = JAW_BITE_PX, JAW_BITE_PX
   end
   if (isPlayerCrouching()) then
      -- ducking: the bite's lowest part passes over them
      height = math.max(0, height - DUCK_CLEARANCE_PX)
      centre_y = centre_y - DUCK_CLEARANCE_PX / 2
   end
   if (intersectsWithPlayer(centre_x - width / 2, centre_y - height / 2, width, height)) then
      bitePlayer()
   end
end

-- die() destroys the fish's body: nothing may touch it afterwards
local function isDead()
   return mState == "dead"
end

-- badly hurt, once per attack at the top of the arc
local function updateApexBurst()
   local count = APEX_BURST_COUNTS[math.min(mPhase, #APEX_BURST_COUNTS)]
   if ((not STATES[mState].bursts_at_top) or mBurstThisAttack or (count == 0)) then
      return
   end
   if (mStateTime >= (mArcTime / 2)) then
      mBurstThisAttack = true
      spitHomingFan(count, APEX_ORB)
   end
end

local function updateFight(dt)
   mStateTime = mStateTime + dt
   if (STATES[mState].update(dt)) then
      moveToNextState()
   end
   if (isDead()) then
      return
   end
   updateBite()
   updateApexBurst()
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
   -- struck, or a breach that is no chance: dim
   local is_dim = mStruckThisAttack or ((mState == "breach") and (not mIsChance))
   return is_dim and (glow * LURE_STRUCK_ALPHA) or glow
end

-- under the water it is hidden, fading in as it rises to the surface
local function waterFade(y)
   return 1.0 - clamp((y - surfaceY()) / UNDERWATER_FADE_PX, 0.0, 1.0)
end

-- out of the water it fades in; on every arc it fades out over the last part of the path, wherever that ends
local function updateFade(dt)
   local target = mVisible and waterFade(mHead:getY()) or 0.0
   local fade = mFade + clamp(target - mFade, -FADE_PER_S * dt, FADE_PER_S * dt)
   local state = STATES[mState]
   if (state.arc and (mArcTime > 0)) then
      local t = mStateTime / mArcTime
      fade = math.min(fade, clamp((1.0 - t) / ARC_FADE_SHARE, 0.0, 1.0))
   end
   mFade = fade
end

local function drawAngler()
   -- one frame, facing right, turned smoothly by the engine about its centre; mirrored when it faces left, so it
   -- is never upside down
   local left = math.cos(math.rad(mHeadAngleDeg)) < 0.0
   local angle = left and (180.0 - mHeadAngleDeg) or mHeadAngleDeg
   angle = math.fmod(angle + 540.0, 360.0) - 180.0
   local jaw = (STATES[mState].arc and mJawOpen) and "open" or "closed"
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
   setSpriteColor(GREY_SPRITE, 255, 255, 255, round(255 * mFade))
   setSpriteColor(FISH_SPRITE, 255, 255, 255, round(255 * mFade * injuryShare()))

   -- the bulb at the lure's end, turned with the fish
   local a = math.rad(angle)
   local bulb_x = LURE_OFFSET_X_PX * math.cos(a) + LURE_OFFSET_Y_PX * math.sin(a)
   local bulb_y = -LURE_OFFSET_X_PX * math.sin(a) + LURE_OFFSET_Y_PX * math.cos(a)
   if (left) then
      bulb_x = -bulb_x
   end
   local glimmer = STATES[mState].glimmers and GLIMMER_ALPHA or 0.0
   local glow = lureAlpha() * math.max(mFade, glimmer)
   local bulb = frames.bulb_lit
   updateSpriteRect(BULB_SPRITE, bulb.x, bulb.y, bulb.w, bulb.h)
   setSpriteScale(BULB_SPRITE, 1.0, 1.0)
   setSpriteOrigin(BULB_SPRITE, 0, 0)
   setSpriteOffset(BULB_SPRITE, round(bulb_x), round(bulb_y))
   setSpriteColor(BULB_SPRITE, 255, 255, 255, round(255 * glow))
   setLightOffset(mLight, bulb_x, bulb_y)
   setLightColor(mLight, LIGHT_COLOUR[1], LIGHT_COLOUR[2], LIGHT_COLOUR[3], round(LIGHT_STRENGTH * glow))
   setHitboxOffset(mLureHitbox, round(bulb_x - LURE_HITBOX_PX / 2), round(bulb_y - LURE_HITBOX_PX / 2))
   setHitboxEnabled(mLureHitbox, isLureExposed())
end


------------------------------------------------------------------------------------------------------------------------
-- the water line: where it crosses it, a splash and waves like the player's, and bubbles where it goes in
local function updateWaterLine(dt)
   if (dt <= 0) then
      return
   end
   local velocity_y = (mHead:getY() - mPreviousHead:getY()) / dt
   local under = mHead:getY() > surfaceY()
   local crossed = (under ~= mUnderWater) and mVisible
   mUnderWater = under
   if (not crossed) then
      return
   end
   splashWater(mHead:getX(), surfaceY(), velocity_y * SURFACE_SPLASH_SHARE)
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
   -- it spits glowing orbs, so they show in the dark
   addWeapon(WeaponType["Gun"], 1, BITE_DAMAGE, SPIT_GRAVITY, SPIT_RADIUS_M)
   updateProjectileAnimation(0, ORB_SPRITE, ORB_FRAME_PX, ORB_FRAME_PX, ORB_FRAME_PX / 2, ORB_FRAME_PX / 2,
      ORB_FRAME_S, ORB_FRAME_COUNT, ORB_FRAME_COUNT, 0)
   mLight = addLight(LIGHT_SIZE_PX, LIGHT_SIZE_PX, LIGHT_COLOUR[1], LIGHT_COLOUR[2], LIGHT_COLOUR[3], 0)
   -- the lure first: a sword stroke reports the first hitbox it touches, and one that reaches the lure
   -- usually touches the body as well
   mLureHitbox = addHitbox(0, 0, LURE_HITBOX_PX, LURE_HITBOX_PX)
   mBodyHitbox = addHitbox(-BODY_HITBOX_W_PX / 2, -BODY_HITBOX_H_PX / 2, BODY_HITBOX_W_PX, BODY_HITBOX_H_PX)

   mHead = v2d.Vector2D(mStartPosition:getX(), surfaceY() + START_DEPTH_PX)
   setHittable(false, false)
   setActive(false)
   mState = "lurk"
   mStateTime = 0
   enterLurk()
end


------------------------------------------------------------------------------------------------------------------------
function update(dt)
   if (isDead()) then
      return
   end
   if (#mPools == 0) then
      -- the properties arrive after initialize
      parsePools()
   end
   mElapsed = mElapsed + dt
   mPreviousHead = mHead
   updateFight(dt)
   if (isDead()) then
      return
   end
   updateWaterLine(dt)
   updateFade(dt)
   setTransform(mHead:getX(), mHead:getY(), 0.0)
   drawAngler()
end


------------------------------------------------------------------------------------------------------------------------
function hit(damage, hitbox)
   if (isDead()) then
      return
   end
   if ((hitbox ~= mLureHitbox) or (not isLureExposed())) then
      playSample(CLANK_SAMPLE, 0.7)
      return
   end

   flash()
   mStruckAt = mElapsed
   boom(0.0, 1.0, HIT_SHAKE)
   playSample(LURE_HIT_SAMPLE, 1.0)
   mStruckThisAttack = true
   mIsFuriousRunDue = true
   setHitboxEnabled(mLureHitbox, false)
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
