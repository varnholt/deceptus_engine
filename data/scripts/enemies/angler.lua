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
-- that pool to their height, throws showers of glowing orbs all around them and falls back in; while it is up, its lure can
-- be struck from the ledge's edge.
-- Wherever it crosses the water line it splashes like the player: a splash, waves on the surface, and bubbles when
-- it goes in. It fades out over the end of every arc.
-- Every hit on the lure makes it furious: the water boils in every pool at once, then it hops fast out of and
-- into every pool in a row towards the far end, biting. Struck from a ledge, it rises out of the pool by the ledge
-- instead and flings a storm of orbs away from the player, which then lock on to them and streak on. Angry (from
-- its third hit on), it throws a guided burst every time it comes out of the water, which chases the player slower
-- than they walk.
-- Badly hurt, it shoots straight up instead, somersaults and fires rings of orbs in all directions: the first time
-- for sure, then now and then. Its warning is its own: the water whirls under the spot and a ring of bubbles builds up
-- there, turning the way the fish will turn; as it shoots up, the water wells up behind it and sweeps the bubbles up.
-- It lies dormant until the player first enters the water or the level wakes it (property wake = "true", e.g. when
-- the player steps onto a stone); then bubbles rise in the pool nearest them and it ambushes them from below, before
-- the fight above goes on.
-- Three hits end a phase, three phases kill it. Sword hits on its body only clank; only a hit on the lure flashes it.
-- It tells the level when the fight begins (raiseEvent "fight" "started", as the ambush bubbles rise) and when it is
-- over ("fight" "over", as it stops and flashes); the level picks the music.
--
-- The fight is one state machine: STATES holds what every state does on enter, update and exit, and
-- chooseNextState holds every transition.
--
-- Level object: a rectangle whose top edge lies on the water surface, over the pools and what is between them.
--   pools   the pools' x ranges in level pixels, "x0-x1,x0-x1,..." (default: the rectangle is one pool)
--   drop    optional: the name of an extra (spawn_required) that appears above its bones once they lie still
-- The level script can write the property beaten = "true" (writeLuaNodeProperty) while the fish is still dormant: it
-- was beaten on an earlier visit, so it stays gone and never wakes.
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
   normal_map = "data/sprites/enemy_angler_normals.png",  -- the lights shade its body (pixel art pipeline)
   damage = 0,
   flash_on_hit = false
}


------------------------------------------------------------------------------------------------------------------------
-- the constants are grouped into tables by what they tune: a Lua chunk holds at most 200 locals

-- the fish's body and hitboxes (pixels, relative to the fish's centre)
local BODY = {
   z = 20,                            -- the player's layer; behind the water (26), so it is tinted in it
   head_radius_m = 22.0 / 48.0,
   hitbox_w_px = 64,
   hitbox_h_px = 48,
}

-- the lure: the bulb in front of its face, the only weak spot and a light in the room
-- it is always lit out of the water, and can be struck once per attack; struck, it goes out for a moment, flickers
-- back on and stays dim for the rest of the attack
local LURE = {
   offset_x_px = 36.8,                -- the bulb's centre from the fish's centre, facing right at 0 degrees
   offset_y_px = -16.0,
   hitbox_px = 44,                    -- generous: the sword's stroke is short
   out_s = 0.4,
   flicker_s = 0.8,
   flicker_hz = 12.0,
   struck_alpha = 0.4,
   dim_per_hit = 0.12,                -- a little dimmer with every hit
   pulse_low = 0.7,
   pulse_hz = 4.0,
   vulnerable_alpha = 0.5,            -- out of the water at least this much, it can be struck
}
local LIGHT = {size_px = 192, colour = {255, 236, 196}, strength = 140}

-- the fight
local HITS_PER_PHASE = 3
-- a bite on an arc kicks the player up and on in the fish's direction, off their stone into the pool it dives into;
-- a breach bites with its jaws only: a player at the very edge of the ledge is bitten and kicked back against the
-- wall, one a step back, where the lure is struck from, is not
local BITE = {
   damage = 1,
   reach_w_px = 56,                   -- the biting part of the fish, around its centre
   reach_h_px = 40,
   jaw_px = 24,
   knock_back_x_m_s = 3.5,
   knock_back_up_m_s = 3.0,
   knock_back_s = 0.5,                -- the player's own control is suspended this long
   shake = 0.3,
   min_visibility = 0.5,              -- it bites only once it is this far out of the water
}
-- the water surface is pinned at the pool's edges: the fish's full speed would drag the whole surface down like a
-- rubber band, so it passes on only a share of it
local SURFACE_SPLASH_SHARE = 0.25
-- high_every: every this many attacks is a high jump, high_s long
local PHASES = {
   {leap_s = 1.8, high_every = 3, high_s = 2.4},
   {leap_s = 1.5, high_every = 2, high_s = 2.2},
   {leap_s = 1.3, high_every = 2, high_s = 2.0},
}
-- the more it is hurt, the sooner it comes back: the lurk between attacks and the warning bubbles shrink with every
-- hit, from unhurt to its last hit; the warning never gets too short to read
local PACE = {
   lurk_unhurt_s = 2.0,
   lurk_last_hit_s = 0.4,
   tell_unhurt_s = 1.4,
   tell_last_hit_s = 0.7,
}
-- the fight opens with an ambush: the fish lies dormant, unseen, until the player enters the water; then bubbles
-- rise beneath them, following them, and it shoots straight up at where they are, biting; then the fight goes on
-- the first warning is long and builds up: a few bubbles beneath the player at first, a boil at the end
local AMBUSH = {
   tell_s = 3.0,
   bubbles_first = 2,
   bubbles_last = 16,
   s = 1.4,
   depth_px = 70,  -- it comes from this far under the surface
   above_surface_px = 80,  -- and tops out this far above it
   pool_inset_px = 20,  -- it stays this far inside the pool's edges
}
local START_DEPTH_PX = 40             -- the fish starts and ends a high jump or breach this far under the surface
-- a leap leaves and enters the water almost straight up and down, out of the far half of each pool: the fish is
-- about as wide as a pool, and a slanted take-off would drag its body over the stone next to it
-- it skims over the stone at head height: the bite reaches 8 px below a standing player's head (24 px above their
-- position), so standing they are bitten; a ducking player is never bitten by a leap or a hop
local LEAP = {
   depth_px = 70,                     -- it starts and ends this far under the surface, already fast
   edge_inset_px = 30,                -- this far inside the pools' far edges, at most half a pool
   apex_above_player_px = 36,
   min_apex_px = 56,                  -- above the surface, when no player is between the pools
}
-- a player on a ledge: it breaches straight up out of the outermost pool to their height and spits at them
local BREACH = {
   edge_inset_px = 30,                -- it breaches this far into the pool from the edge nearest the player
   s = 1.9,
   above_player_px = 100,             -- it tops out high above the player, so its showers rain down on the ledge
   face_tilt_deg = 20,                -- facing the player, its head tilted towards them
   spit_from = 0.42,                  -- share of the breach: it spits near its top
   strike_from = 0.5,                 -- the lure can be struck from this share of the breach on: on the way down
   spit_count = 3,                    -- showers per breach
   spit_interval_s = 0.3,
}
-- a shower: this many orbs at once, lobbed around where the player stands at that moment and slow to land, so
-- standing still is hit and a step aside or a jump down onto the stone dodges it
local SHOWER = {
   orbs = 12,
   spread_px = 12,
   flight_min_s = 0.8,
   flight_max_s = 1.1,
   orb_lifetime_s = 4.0,              -- a lobbed orb that hits nothing is gone after this long
}
-- every orb is lobbed to land on the player's centre after its flight time, where they are when it is spat
-- the engine fires an orb with an impulse: velocity times the orb's mass (a disc, density 1 kg/m^2), and gravity
-- pulls it down at the world's gravity (data/config/physics.json) times gravity_scale
local LOBBED_ORB = {
   gravity_scale = 0.5,
   radius_m = 0.1,
   world_gravity_m_s2 = 8.0,
   pixels_per_m = 48.0,
}
LOBBED_ORB.mass_kg = math.pi * LOBBED_ORB.radius_m * LOBBED_ORB.radius_m
local MOUTH = {x_px = 24, y_px = 4}   -- where an orb leaves its mouth, from the fish's centre, facing right
-- the high jump: straight up out of the pool next to the player and straight back down into it
local HIGH = {
   above_player_px = 110,             -- its top over the player's centre: the whole fall passes them
   min_apex_px = 140,                 -- above the surface at least
   edge_gap_px = 30,                  -- its centre this far into the pool from the edge nearest the player
   tilt_deg = 10,                     -- a little off vertical, facing the player, so the lure leans their way
   strike_from = 0.5,                 -- the lure can be struck from this share of the jump on: on the way down
}

-- furious: struck, it answers with a run: the water boils in every pool, then it hops out of and into every pool
-- in a row, from one end to the other, biting; between the pools the player ducks as it passes over
-- the pools it will come out of bubble like before a high jump, all of them before the run, then those still
-- ahead of it; the bubbles stay bubble_edge_px inside a pool's edges, as bubbles outside the water pop
-- struck from a ledge, a run would miss the player: it rises out of the pool by the ledge instead and flings a
-- storm of orbs in all directions; they fly and fall apart, then each locks on to the player for a moment and streaks
-- on: there is always a way out, keep moving and they pass behind
local FURIOUS = {
   tell_s = 1.0,
   bubble_edge_px = 8,
   shake = 0.3,
   hop_s = 1.2,                       -- about a leap's pace: the rage is in the hops following each other without a pause
   min_apex_px = 88,                  -- above the surface, when no player is between the pools: clears the stones
   spit_s = 2.4,
   spit_above_player_px = 64,
   spit_from = 0.25,                  -- share of the rise: it starts spitting on the way up
   spit_count = 80,
   spit_duration_s = 1.0,             -- all of them within this time, several per frame
}
-- every storm orb: thrown out away from the player and upwards, never at them, flying and falling apart for a moment,
-- then it locks on to the player and streaks on: nothing hits at once, and a player who keeps moving lets it pass behind
local STORM_THROW = {
   away_from_deg = -20,               -- the directions for a player on the left (0 is right, 90 up); mirrored for one
   away_to_deg = 120,                 -- on the right
   launch_m_s = 4.5,
   free_min_s = 0.5,
   free_max_s = 1.0,
}
-- the storm's orbs lock on once and streak on: keep moving and they pass behind
local STORM_ORB = {speed_m_s = 2.2, turn_rate_deg_s = 400, hunt_s = 0.45, lifetime_s = 4.5}
-- angry, every time it surfaces it throws a guided burst that chases the player: slower than they walk (2.5 m/s) and
-- turning slowly, so they can outrun it or jump over it and let it overshoot; standing still, it gets them
local ANGER = {
   from_injury = 0.3,                 -- share of all its hits taken: from the third hit on
   burst_orbs = {6, 14},              -- when it gets angry .. at its last hit
}
local GUIDED_ORB = {speed_m_s = 1.9, turn_rate_deg_s = 120, hunt_s = 3.5, lifetime_s = 4.0}
-- badly hurt, instead of a leap or a breach, it shoots straight up out of the pool next to the player, turns a
-- somersault at the top and fires two rings of orbs in all directions, the second offset into the first's gaps; they
-- fly straight out, so the player steps into a gap. The first time it is badly hurt it always does, so every fight
-- shows it; after that it is a surprise now and then
local SOMERSAULT = {
   from_injury = 0.6,
   chance = 0.3,
   s = 2.4,
   above_player_px = 120,
   spin_from = 0.4,  -- the spin takes this share of the jump to SOMERSAULT.spin_to
   spin_to = 0.6,
   turn_deg = 540,
}
-- its own warning: no cloud, but the water whirls under the spot where it shoots up and the bubbles there circle
-- like the turn to come, the way it will turn; the player learns to step clear and watch for the rings' gaps
local SOMERSAULT_TELL = {
   radius_px = 30,
   turns_per_s = 1.6,
   interval_first_s = 0.2,            -- the ring builds up: a bubble now and then at first, then faster and faster
   interval_last_s = 0.03,
   ring_min_share = 0.4,              -- every bubble appears its own distance out, where the whirl holds it fast:
   ring_max_share = 0.75,             -- a rough ring that visibly turns
   ring_spread_px = 3,
   release_s = 0.5,                   -- as the fish shoots up through the ring, the whirl lets go and the water wells
   release_lift_px_s = 260,           -- up behind it, sweeping the bubbles up with it before they rise on as usual
}
local RING = {
   orbs = 16,
   speed_m_s = 2.2,
   lifetime_s = 3.5,
}
-- beaten, it stops in the air and flashes, then it is gone in a bang and leaves its bones, which fall, sink through
-- the water and stay on the bottom; the node stays (die() would take the bones with it)
local DYING = {seconds = 0.9, flash_interval_s = 0.15}
local BONES = {
   gravity_px_s2 = 600,
   sink_px_s = 18,                    -- under the water they sink slowly
   floor_depth_px = 80,               -- and come to rest this far under the surface
   tumble_deg_s = 50,
   under_water_alpha = 0.75,
   shake = 0.8,
   frames = {"bones_p0000", "bones_loose1", "bones_loose2", "bones_loose3"},  -- coming apart as they sink
}
-- what it swallowed comes out of its bones and floats above them, inside the pool, where the player can reach it:
-- the bones lie deeper than a player may swim during the fight
local DROP = {
   depth_px = 30,                     -- its centre under the surface
   pool_margin_px = 20,               -- its centre stays this far inside the pool's edges: about half the extra
}

-- crossing the water line: a splash and waves like the player's, and bubbles where it goes in
local WATER_ENTRY = {bubbles = 8, bubble_depth_px = 10, bubble_spread_px = 10, bubble_s = 0.4}

-- bubbles: a stream rising from inside the water where it will come out, a thinner one where it will land
local BUBBLES = {
   depth_px = 24,
   interval_s = 0.2,
   take_off = 3,                      -- a few: an arc that cannot be struck
   high_take_off = 12,                -- many: a high jump, the chance to strike
   landing = 2,
   spread_px = 14,
   high_spread_px = 22,
   tell = 6,                          -- the first cloud when the tell begins
   high_tell = 24,
   tell_spread_px = 14,
}

-- its mouth is wide open as it comes out, now and then closed
local JAW_CLOSED_CHANCE = 0.25

-- it never vanishes at once: its transparency follows the water at most per_s fast
local FADE = {
   underwater_px = 26,                -- rising out of the water it fades in over this depth
   arc_share = 1.0 / 6.0,             -- it fades out over this last share of every arc
   per_s = 1.6,
}

-- after it dives in it passes once through the whole back of the pool, half size, seen through the water, like a
-- shark: it fades in where it went under and swims slowly to the far end, timed to fade out there as the warning
-- ends, so it never shows where it comes out; only the bubbles do. In front it only ever fades out into the water and
-- in out of it, at full size
local BACKGROUND = {
   scale = 0.5,
   depth_px = 40,                     -- its centre under the surface
   alpha = 0.55,
   alpha_per_s = 2.0,                 -- how fast it fades in and out in the back
   fade_out_s = 0.5,                  -- it is gone this long before the warning ends
   beyond_pools_px = 60,              -- it ends this far past the outermost pool's edge
}

-- a hit that counts shakes the screen a little, the last hit of a phase more
local SHAKE = {hit = 0.25, phase = 0.6}

-- the orbs it spits glow and pulse (tools/pixelart: python -m pixelart.glow_orb)
local ORB_LOOK = {sprite = "data/sprites/enemy_angler_orb.png", frame_px = 24, frame_count = 4, frame_s = 0.08}

local SAMPLES = {clank = "arrow_hit_1.ogg", lure_hit = "arrow_hit_2.ogg"}


------------------------------------------------------------------------------------------------------------------------
-- state
mState = "dormant"
mAmbushX = 0                          -- where the ambush comes up: under the player
mStateTime = 0
mStartPosition = v2d.Vector2D(0, 0)
mPlayerPosition = v2d.Vector2D(0, 0)
mPools = {}
mPoolsText = nil
mWidthPx = 0
mPhase = 1
mPhaseHits = 0
mAttack = "leap"                      -- the coming attack: leap, high_jump or breach
mAttacksSinceChance = 0
mIsChance = false                     -- the coming attack is a chance to strike: a high jump or a near breach
mFromPool = 1
mToPool = 2
mHighJumpX = 0
mSpinFacingLeft = nil                 -- in a somersault: its facing, kept while it turns; nil otherwise
mSpinAngleDeg = 0                     -- in a somersault: its turn, counter-clockwise
mSomersaults = 0                      -- somersaults so far
mBackgroundAlpha = 0                  -- its pass through the back of the pool: how visible it is, 0..BACKGROUND.alpha
mBackgroundDirection = 0              -- the pass's direction, +1 right, -1 left; 0 when it has no pass going
mBackgroundSpeed = 0                  -- px/s, so the pass ends as the warning does
mBackgroundEndAt = 0                  -- mElapsed when the warning ends
mWoken = false                        -- the level woke it (property wake): the player stepped onto a stone
mRingsFired = 0
mIsFuriousRunDue = false               -- struck: the next thing it does is a furious run
mFuriousStep = 1                      -- the run's direction through the pools, +1 or -1
mFuriousAttack = "furious_hop"        -- the rage: furious_hop (a run through the pools) or furious_spit (from a ledge)
mStruckThisAttack = false
mBitThisAttack = false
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
BONES_SPRITE = 3
mBonesVelocityY = 0
mBonesAngleDeg = 0
mDrop = nil                           -- the extra it leaves next to its bones (level property drop)
mNextFlash = 0
mLight = nil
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
   local inset_a = math.min(LEAP.edge_inset_px, (a.right - a.left) / 2)
   local inset_b = math.min(LEAP.edge_inset_px, (b.right - b.left) / 2)
   if ((from == to) or (a.left < b.left)) then
      return a.left + inset_a, b.right - inset_b
   end
   return a.right - inset_a, b.left + inset_b
end

-- a breach rises straight up out of the pool by the ledge, close to it
local function breachX()
   local pool = mPools[mFromPool]
   return (mPlayerPosition:getX() < pool.left) and (pool.left + BREACH.edge_inset_px) or (pool.right - BREACH.edge_inset_px)
end

local function takeOffPoints()
   if (mAttack == "breach") then
      return breachX(), breachX()
   end
   if (mAttack == "somersault") then
      return mHighJumpX, mHighJumpX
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
            best_x = edge[1] + edge[2] * HIGH.edge_gap_px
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

-- a parabola from (from_x, from_y) to (to_x, to_y) whose top lies at top_y, as a cubic curve: a parabola is halfway
-- at (start + 2 control + end) / 4, and its cubic controls lie 2/3 of the way to the control
local function setArc(from_x, from_y, to_x, to_y, top_y, duration_s)
   local control_x, control_y = (from_x + to_x) / 2, 2.0 * top_y - (from_y + to_y) / 2
   mHead = v2d.Vector2D(from_x, from_y)
   mMoveFrom = v2d.Vector2D(from_x, from_y)
   mMoveTo = v2d.Vector2D(to_x, to_y)
   mMoveControl1 = v2d.Vector2D(from_x + 2.0 * (control_x - from_x) / 3.0, from_y + 2.0 * (control_y - from_y) / 3.0)
   mMoveControl2 = v2d.Vector2D(to_x + 2.0 * (control_x - to_x) / 3.0, to_y + 2.0 * (control_y - to_y) / 3.0)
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
   mVisible = true
   setHittable(true, false)
end


------------------------------------------------------------------------------------------------------------------------
-- the states' work
-- how hurt it is, 0 (unhurt, grey) .. 1 (its last hit, full red)
local function injuryShare()
   local hits = (math.min(mPhase, #PHASES + 1) - 1) * HITS_PER_PHASE + mPhaseHits
   return clamp(hits / (#PHASES * HITS_PER_PHASE), 0.0, 1.0)
end

local function lurkTime()
   return lerp(PACE.lurk_unhurt_s, PACE.lurk_last_hit_s, injuryShare())
end

local function tellTime()
   return lerp(PACE.tell_unhurt_s, PACE.tell_last_hit_s, injuryShare())
end

-- the whirl's center: deep enough that the bubbles circling at its top stay under the surface
local function somersaultWhirlY()
   return surfaceY() + BUBBLES.depth_px + SOMERSAULT_TELL.radius_px
end

-- the whirl holds the bubbles for the whole tell and lets go as the fish shoots up
local function somersaultWhirlTime()
   return tellTime() + SOMERSAULT_TELL.release_s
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
   elseif (((mAttack == "leap") or (mAttack == "breach")) and (injuryShare() >= SOMERSAULT.from_injury)
      and ((mSomersaults == 0) or (math.random() < SOMERSAULT.chance))) then
      mAttack = "somersault"
      mHighJumpX = highJumpX()
      mSomersaults = mSomersaults + 1
   end
   local from_x = (mAttack == "high_jump") and mHighJumpX or takeOffPoints()
   if (mAttack == "somersault") then
      -- the fish turns counter-clockwise facing right, mirrored facing left; it faces the player
      local turns = isPlayerRightOf(mHighJumpX) and -SOMERSAULT_TELL.turns_per_s or SOMERSAULT_TELL.turns_per_s
      addBubbleWhirl(mHighJumpX, somersaultWhirlY(), SOMERSAULT_TELL.radius_px, turns,
         somersaultWhirlTime(), SOMERSAULT_TELL.release_s, SOMERSAULT_TELL.release_lift_px_s)
   else
      spawnBubbles(from_x, surfaceY() + BUBBLES.depth_px, mIsChance and BUBBLES.high_tell or BUBBLES.tell,
         mIsChance and BUBBLES.high_spread_px or BUBBLES.tell_spread_px, tellTime())
   end
   playSample("underwater_bubbles.ogg", mIsChance and 1.0 or 0.6)
   mNextBubbles = 0
end

-- bubbles rise from inside the water where it will come out and, thinner, where it will land
-- the player is in the water when their position is under the surface over one of the pools
local function isPlayerInWater()
   if (mPlayerPosition:getY() <= surfaceY()) then
      return false
   end
   for _, pool in ipairs(mPools) do
      if ((mPlayerPosition:getX() >= pool.left) and (mPlayerPosition:getX() <= pool.right)) then
         return true
      end
   end
   return false
end

-- under the player, kept inside the pool they are in or nearest to
local function ambushX()
   local px = mPlayerPosition:getX()
   local nearest, nearest_distance = nil, nil
   for _, pool in ipairs(mPools) do
      local distance = math.max(pool.left - px, px - pool.right, 0)
      if ((nearest_distance == nil) or (distance < nearest_distance)) then
         nearest, nearest_distance = pool, distance
      end
   end
   return clamp(px, nearest.left + AMBUSH.pool_inset_px, nearest.right - AMBUSH.pool_inset_px)
end

-- the lure's light exists only once the fish is awake: dormant or gone, a light would still reach into the
-- neighbouring room's view and take one of the light system's channels; by the door that blacked out the scene
local function switchLightOn()
   if (mLight == nil) then
      mLight = addLight(LIGHT.size_px, LIGHT.size_px, LIGHT.colour[1], LIGHT.colour[2], LIGHT.colour[3], 0)
   end
end

local function enterAmbushTell()
   switchLightOn()
   mAmbushX = ambushX()
   mNextBubbles = 0
   playSample("underwater_bubbles.ogg", 1.0)
   raiseEvent("fight", "started")
end

-- more and more bubbles where it will come up: fixed when the warning begins, so moving to another stone does not
-- move it, and the player can read where it comes from
local function updateAmbushTell(dt)
   mNextBubbles = mNextBubbles - dt
   if (mNextBubbles <= 0) then
      mNextBubbles = BUBBLES.interval_s
      local count = round(lerp(AMBUSH.bubbles_first, AMBUSH.bubbles_last, mStateTime / AMBUSH.tell_s))
      spawnBubbles(mAmbushX, surfaceY() + BUBBLES.depth_px, count, BUBBLES.spread_px, BUBBLES.interval_s)
   end
   return mStateTime >= AMBUSH.tell_s
end

local function enterAmbush()
   local start_y = surfaceY() + AMBUSH.depth_px
   setArc(mAmbushX, start_y, mAmbushX, start_y, surfaceY() - AMBUSH.above_surface_px, AMBUSH.s)
   mHeadAngleDeg = 90.0
   mJawOpen = true
   surface()
end

-- straight up head first and back down head first
local function updateAmbush()
   local done = followArc()
   mHeadAngleDeg = (mStateTime < (mArcTime / 2)) and 90.0 or -90.0
   return done
end

-- bubbles keep coming into the whirl, which carries them round, until it starts to let go
local function updateSomersaultTell(dt)
   mNextBubbles = mNextBubbles - dt
   local building_s = somersaultWhirlTime() - SOMERSAULT_TELL.release_s
   if ((mNextBubbles <= 0) and (mStateTime < building_s)) then
      mNextBubbles = lerp(SOMERSAULT_TELL.interval_first_s, SOMERSAULT_TELL.interval_last_s, mStateTime / building_s)
      local angle = math.random() * 2.0 * math.pi
      local ring_px = SOMERSAULT_TELL.radius_px
         * lerp(SOMERSAULT_TELL.ring_min_share, SOMERSAULT_TELL.ring_max_share, math.random())
      spawnBubbles(mHighJumpX + math.cos(angle) * ring_px, somersaultWhirlY() + math.sin(angle) * ring_px, 1,
         SOMERSAULT_TELL.ring_spread_px, 0.0)
   end
   return mStateTime >= tellTime()
end

local function updateTell(dt)
   if (mAttack == "somersault") then
      return updateSomersaultTell(dt)
   end
   mNextBubbles = mNextBubbles - dt
   if (mNextBubbles <= 0) then
      mNextBubbles = BUBBLES.interval_s
      local from_x, to_x = takeOffPoints()
      local y = surfaceY() + BUBBLES.depth_px
      if (mIsChance) then
         local chance_x = (mAttack == "high_jump") and mHighJumpX or from_x
         spawnBubbles(chance_x, y, BUBBLES.high_take_off, BUBBLES.high_spread_px, BUBBLES.interval_s)
      else
         spawnBubbles(from_x, y, BUBBLES.take_off, BUBBLES.spread_px, BUBBLES.interval_s)
         if (mStateTime > (tellTime() / 2)) then
            spawnBubbles(to_x, y, BUBBLES.landing, BUBBLES.spread_px, BUBBLES.interval_s)
         end
      end
   end
   return mStateTime >= tellTime()
end

-- out of one pool, over the player, into the other; the arc's top a jump above the player when they are under it
-- an arc's top: min_apex_px above the surface, and a jump above the player when they are under it
local function leapTopY(from_x, to_x, min_apex_px)
   local top_y = surfaceY() - min_apex_px
   local px = mPlayerPosition:getX()
   if ((px > math.min(from_x, to_x)) and (px < math.max(from_x, to_x))) then
      top_y = math.min(top_y, mPlayerPosition:getY() - LEAP.apex_above_player_px)
   end
   return top_y
end

local function enterLeap()
   local from_x, to_x = takeOffPoints()
   local start_y = surfaceY() + LEAP.depth_px
   setUprightArc(from_x, to_x, start_y, leapTopY(from_x, to_x, LEAP.min_apex_px), phase().leap_s)
   mHeadAngleDeg = 90.0
   mJawOpen = math.random() >= JAW_CLOSED_CHANCE
   surface()
end

-- straight up out of the pool by the ledge, close to it, above_player_px over the player, and back in
local function riseByLedge(above_player_px, duration_s)
   local x = breachX()
   local start_y = surfaceY() + START_DEPTH_PX
   local top_y = math.min(surfaceY() - LEAP.min_apex_px, mPlayerPosition:getY() - above_player_px)
   setArc(x, start_y, x, start_y, top_y, duration_s)
   mHeadAngleDeg = 90.0
   mJawOpen = true
   surface()
end

local function mouthPosition()
   local facing = isPlayerRightOf(mHead:getX()) and 1 or -1
   return round(mHead:getX() + facing * MOUTH.x_px), round(mHead:getY() + MOUTH.y_px)
end

-- facing the player while rising and falling, head tilted towards them
local function facePlayerFromPool()
   local tilt = (mPlayerPosition:getY() < mHead:getY()) and BREACH.face_tilt_deg or -BREACH.face_tilt_deg
   mHeadAngleDeg = isPlayerRightOf(mHead:getX()) and tilt or (180.0 - tilt)
end

-- struck from between the pools, the run goes through every pool, from one end to the other, left to right or right
-- to left at random; struck from a ledge, it spits from the pool by the ledge instead
local function enterFuriousTell()
   mIsFuriousRunDue = false
   local ledge = ledgePool()
   if (ledge ~= nil) then
      mFuriousAttack = "furious_spit"
      mFromPool, mToPool = ledge, ledge
      mFuriousStep = ((mFromPool - 1) > (#mPools - mFromPool)) and -1 or 1
   else
      mFuriousAttack = "furious_hop"
      mFuriousStep = (math.random() < 0.5) and -1 or 1
      mFromPool = (mFuriousStep > 0) and 1 or #mPools
   end
   mNextBubbles = 0
   boom(0.0, 1.0, FURIOUS.shake)
   playSample("underwater_bubbles.ogg", 1.0)
end

-- a stream of bubbles in the pools from first_pool on, in the run's direction, up to last_pool if given
local function streamFuriousBubbles(dt, first_pool, last_pool)
   mNextBubbles = mNextBubbles - dt
   if (mNextBubbles > 0) then
      return
   end
   mNextBubbles = BUBBLES.interval_s
   local pool_index = first_pool
   while ((pool_index >= 1) and (pool_index <= #mPools)) do
      local pool = mPools[pool_index]
      local spread = math.max(0, (pool.right - pool.left) / 2 - FURIOUS.bubble_edge_px)
      spawnBubbles((pool.left + pool.right) / 2, surfaceY() + BUBBLES.depth_px, BUBBLES.high_take_off, spread,
         BUBBLES.interval_s)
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
   return mStateTime >= FURIOUS.tell_s
end

local function updateFuriousHop(dt)
   streamFuriousBubbles(dt, mToPool, nil)
   return followArc()
end

local function enterFuriousSpit()
   riseByLedge(FURIOUS.spit_above_player_px, FURIOUS.spit_s)
   mSpitsLeft = FURIOUS.spit_count
   mNextSpit = FURIOUS.spit_from * FURIOUS.spit_s
end

-- an orb thrown out in a random direction away from the player; it locks on to them after its own short free flight
local function spitHomingOrb(kind)
   local mouth_x, mouth_y = mouthPosition()
   local away_deg = lerp(STORM_THROW.away_from_deg, STORM_THROW.away_to_deg, math.random())
   if (isPlayerRightOf(mHead:getX())) then
      away_deg = 180.0 - away_deg
   end
   local angle = math.rad(away_deg)
   local impulse_x = math.cos(angle) * STORM_THROW.launch_m_s * LOBBED_ORB.mass_kg
   local impulse_y = -math.sin(angle) * STORM_THROW.launch_m_s * LOBBED_ORB.mass_kg
   useWeaponHoming(0, mouth_x, mouth_y, impulse_x, impulse_y, lerp(STORM_THROW.free_min_s, STORM_THROW.free_max_s, math.random()),
      kind.speed_m_s, kind.turn_rate_deg_s, kind.hunt_s, kind.lifetime_s)
end

-- angry: a guided burst each time it comes out of the water, more orbs the more it is hurt
local function spitGuidedBurst()
   local share = (injuryShare() - ANGER.from_injury) / (1.0 - ANGER.from_injury)
   for _ = 1, round(lerp(ANGER.burst_orbs[1], ANGER.burst_orbs[2], clamp(share, 0.0, 1.0))) do
      spitHomingOrb(GUIDED_ORB)
   end
end

local function updateFuriousSpit()
   local done = followArc()
   facePlayerFromPool()
   while ((mSpitsLeft > 0) and (mStateTime >= mNextSpit)) do
      -- one splash for the whole storm: a sound per orb would take every free sound slot
      if (mSpitsLeft == FURIOUS.spit_count) then
         playSample("splash.ogg", 0.8)
      end
      spitHomingOrb(STORM_ORB)
      mSpitsLeft = mSpitsLeft - 1
      mNextSpit = mNextSpit + FURIOUS.spit_duration_s / FURIOUS.spit_count
   end
   return done
end

local function enterFuriousHop()
   mToPool = mFromPool + mFuriousStep
   local from_x, to_x = leapPoints(mFromPool, mToPool)
   local start_y = surfaceY() + LEAP.depth_px
   setUprightArc(from_x, to_x, start_y, leapTopY(from_x, to_x, FURIOUS.min_apex_px), FURIOUS.hop_s)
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
   local top_y = math.min(surfaceY() - HIGH.min_apex_px, mPlayerPosition:getY() - HIGH.above_player_px)
   setArc(mHighJumpX, start_y, mHighJumpX, start_y, top_y, phase().high_s)
   mJawOpen = true
   surface()
end

-- up head first and down head first, a little off vertical towards the player
local function enterSomersault()
   local start_y = surfaceY() + START_DEPTH_PX
   local top_y = math.min(surfaceY() - HIGH.min_apex_px, mPlayerPosition:getY() - SOMERSAULT.above_player_px)
   setArc(mHighJumpX, start_y, mHighJumpX, start_y, top_y, SOMERSAULT.s)
   mHeadAngleDeg = 90.0
   mJawOpen = true
   mSpinFacingLeft = not isPlayerRightOf(mHighJumpX)
   mRingsFired = 0
   surface()
end

-- a ring of orbs flying straight out from the fish in all directions, turned by offset_deg
local function fireRing(offset_deg)
   for i = 0, RING.orbs - 1 do
      local angle = math.rad(offset_deg + i * 360.0 / RING.orbs)
      useWeaponHoming(0, mHead:getX(), mHead:getY(), math.cos(angle) * RING.speed_m_s * LOBBED_ORB.mass_kg,
         -math.sin(angle) * RING.speed_m_s * LOBBED_ORB.mass_kg, 0, 0, 0, 0, RING.lifetime_s)
   end
   playSample("splash.ogg", 0.8)
end

-- up head first, a turn and a half at the top with a ring at a quarter and at three quarters of it, down head first
local function updateSomersault()
   local done = followArc()
   local t = mStateTime / mArcTime
   local spin = clamp((t - SOMERSAULT.spin_from) / (SOMERSAULT.spin_to - SOMERSAULT.spin_from), 0.0, 1.0)
   -- one and a half turns: from head up at the top round to head down for the fall
   mSpinAngleDeg = 90.0 + SOMERSAULT.turn_deg * spin
   local half_step = 180.0 / RING.orbs
   if ((mRingsFired == 0) and (spin >= 0.25)) then
      fireRing(0.0)
      mRingsFired = 1
   elseif ((mRingsFired == 1) and (spin >= 0.75)) then
      fireRing(half_step)
      mRingsFired = 2
   end
   return done
end

local function updateHighJump()
   local done = followArc()
   local falling = mStateTime >= (mArcTime / 2)
   local angle = falling and (-90 + HIGH.tilt_deg) or (90 - HIGH.tilt_deg)
   mHeadAngleDeg = isPlayerRightOf(mHead:getX()) and angle or (180.0 - angle)
   return done
end

-- a player on a ledge: straight up out of the outermost pool, close to the ledge, to their height, and back in;
-- the lure, held out in front of its face, comes within the sword's reach there
local function enterBreach()
   riseByLedge(BREACH.above_player_px, BREACH.s)
   mSpitsLeft = BREACH.spit_count
   mNextSpit = BREACH.spit_from * BREACH.s
end

-- an orb lobbed to land on (target_x, target_y) after flight_s
local function lobOrbAt(target_x, target_y, flight_s)
   local mouth_x, mouth_y = mouthPosition()
   local dx_m = (target_x - mouth_x) / LOBBED_ORB.pixels_per_m
   local dy_m = (target_y - mouth_y) / LOBBED_ORB.pixels_per_m
   local gravity = LOBBED_ORB.world_gravity_m_s2 * LOBBED_ORB.gravity_scale
   local velocity_x = dx_m / flight_s
   local velocity_y = dy_m / flight_s - 0.5 * gravity * flight_s
   -- through the homing call, never hunting: useWeapon fires at most one shot per millisecond, so a shower of orbs
   -- in one frame would be a single orb
   useWeaponHoming(0, mouth_x, mouth_y, velocity_x * LOBBED_ORB.mass_kg, velocity_y * LOBBED_ORB.mass_kg, SHOWER.orb_lifetime_s,
      0, 0, 0, SHOWER.orb_lifetime_s)
end

-- a shower of orbs lobbed all around where the player stands, each landing at its own time
local function spitShowerAtPlayer()
   for _ = 1, SHOWER.orbs do
      local target_x = mPlayerPosition:getX() + (math.random() * 2.0 - 1.0) * SHOWER.spread_px
      lobOrbAt(target_x, mPlayerPosition:getY(), lerp(SHOWER.flight_min_s, SHOWER.flight_max_s, math.random()))
   end
   playSample("splash.ogg", 0.6)
end

-- it rises and falls facing the player, head tilted towards them, and spits around the top, unless struck
local function updateBreach()
   local done = followArc()
   facePlayerFromPool()
   if ((not mStruckThisAttack) and (mSpitsLeft > 0) and (mStateTime >= mNextSpit)) then
      spitShowerAtPlayer()
      mSpitsLeft = mSpitsLeft - 1
      mNextSpit = mStateTime + BREACH.spit_interval_s
   end
   return done
end

-- struck for the last time: it stops in the air, seen in full, and flashes
local function enterDying()
   mVisible = true
   mFade = 1.0
   mNextFlash = 0
   setHittable(false, false)
   raiseEvent("fight", "over")
end

local function updateDying()
   if (mStateTime >= mNextFlash) then
      flash()
      mNextFlash = mStateTime + DYING.flash_interval_s
   end
   return mStateTime >= DYING.seconds
end

local function enterBones()
   -- dead, its lure is dark for good: off, so the light takes no channel while the player is nearby
   if (mLight ~= nil) then
      setLightEnabled(mLight, false)
   end
   boom(0.0, 1.0, BONES.shake)
   playSample("splash.ogg", 1.0)
   mBonesVelocityY = 0
   mBonesAngleDeg = mHeadAngleDeg
end

-- the bones fall, sink slowly through the water and stay on the bottom, tumbling until they rest
local function leaveDrop()
   local x = mHead:getX()
   local nearest = nil
   for _, pool in ipairs(mPools) do
      local centre = (pool.left + pool.right) / 2
      if ((nearest == nil) or (math.abs(centre - x) < math.abs((nearest.left + nearest.right) / 2 - x))) then
         nearest = pool
      end
   end
   x = clamp(x, nearest.left + DROP.pool_margin_px, nearest.right - DROP.pool_margin_px)
   spawnExtra(mDrop, x, surfaceY() + DROP.depth_px)
   mDrop = nil
end

local function updateBones(dt)
   local floor_y = surfaceY() + BONES.floor_depth_px
   if ((mHead:getY() >= floor_y) and (mDrop ~= nil)) then
      leaveDrop()
   end
   if (mHead:getY() < floor_y) then
      if (mHead:getY() < surfaceY()) then
         mBonesVelocityY = mBonesVelocityY + BONES.gravity_px_s2 * dt
      else
         mBonesVelocityY = BONES.sink_px_s
      end
      mHead = v2d.Vector2D(mHead:getX(), math.min(floor_y, mHead:getY() + mBonesVelocityY * dt))
      mBonesAngleDeg = mBonesAngleDeg + BONES.tumble_deg_s * dt
   end
   return false
end

-- back in the water at the end of an arc, gone from sight: the next attack starts from the pool it went into
local function exitArc()
   setHittable(false, false)
   mVisible = false
   mFade = 0.0
   mFromPool = mToPool
end

local function returnFalse()
   return false
end


------------------------------------------------------------------------------------------------------------------------
-- the state machine
-- enter/update/exit: update(dt) returns true when the state is done
-- arc: it is out of the water on an arc (fades out at its end, shows its jaw); bites: touching it hurts (its body,
-- or with bites_with_jaws only its jaws; bites_from_below: no visibility minimum, ducking does not help)
-- isLureOpen: whether the lure can be struck now (once per attack, and only while it is out of the water)
local STATES = {
   dormant = {
      update = function() return mWoken or isPlayerInWater() end
   },
   gone = {
      update = returnFalse
   },
   ambush_tell = {
      enter = enterAmbushTell,
      update = updateAmbushTell
   },
   ambush = {
      enter = enterAmbush,
      update = updateAmbush,
      exit = exitArc,
      arc = true,
      bites = true,
      bites_from_below = true
   },
   lurk = {
      update = function() return mStateTime >= lurkTime() end
   },
   tell = {
      enter = enterTell,
      update = updateTell
   },
   leap = {
      enter = enterLeap,
      update = followArc,
      exit = exitArc,
      arc = true,
      bites = true
   },
   somersault = {
      enter = enterSomersault,
      update = updateSomersault,
      exit = function() mSpinFacingLeft = nil; exitArc() end,
      arc = true
   },
   high_jump = {
      enter = enterHighJump,
      update = updateHighJump,
      exit = exitArc,
      arc = true,
      isLureOpen = function() return mStateTime >= (HIGH.strike_from * mArcTime) end
   },
   breach = {
      enter = enterBreach,
      update = updateBreach,
      exit = exitArc,
      arc = true,
      bites = true,
      bites_with_jaws = true,
      isLureOpen = function() return mIsChance and (mStateTime >= (BREACH.strike_from * mArcTime)) end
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
      bites = true
   },
   dying = {
      enter = enterDying,
      update = updateDying
   },
   bones = {
      enter = enterBones,
      update = updateBones
   },
}

-- every transition: the state that follows the current one once it is done and has been left
local function chooseNextState()
   if (mState == "dormant") then
      return "ambush_tell"
   end
   if (mState == "ambush_tell") then
      return "ambush"
   end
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
         return "dying"
      end
      if ((mState == "furious_hop") and hasFuriousHopAhead()) then
         return "furious_hop"
      end
      if (mIsFuriousRunDue and (#mPools > 1)) then
         return "furious_tell"
      end
      return "lurk"
   end
   return "bones"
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
   if (mStruckThisAttack or (mFade < LURE.vulnerable_alpha)) then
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
   damage(BITE.damage, 0, 0)
   knockBackPlayer(sign * BITE.knock_back_x_m_s, -BITE.knock_back_up_m_s, BITE.knock_back_s)
   boom(0.0, 1.0, BITE.shake)
end

-- a leap or a furious hop bites whoever its body touches while it is out of the water, a breach whoever its jaws
-- touch; the high jump neither hurts nor shoves the player
local function updateBite()
   local state = STATES[mState]
   local biting = (state.bites == true)
   -- the body never shoves the player: the bite is all the script's
   setActive(false)
   setDamage(0)
   -- coming up from below it bites what it meets, in the water or ducking right where it surfaces: no safe spot
   -- on top of the ambush
   local from_below = (state.bites_from_below == true)
   if ((not biting) or mBitThisAttack or ((not from_below) and (mFade < BITE.min_visibility))) then
      return
   end
   -- ducking always lets an arc pass
   if ((not from_below) and (not state.bites_with_jaws) and isPlayerCrouching()) then
      return
   end
   local centre_x, centre_y, width, height = mHead:getX(), mHead:getY(), BITE.reach_w_px, BITE.reach_h_px
   if (from_below) then
      width, height = BITE.reach_h_px, BITE.reach_w_px   -- upright, rising
   end
   if (state.bites_with_jaws) then
      centre_x, centre_y = mouthPosition()
      width, height = BITE.jaw_px, BITE.jaw_px
   end
   if (intersectsWithPlayer(centre_x - width / 2, centre_y - height / 2, width, height)) then
      bitePlayer()
   end
end

local function isBeaten()
   return mPhase > #PHASES
end

local function updateFight(dt)
   mStateTime = mStateTime + dt
   -- beaten, it leaves its arc at once, to die where it was struck
   if (STATES[mState].update(dt) or (STATES[mState].arc and isBeaten())) then
      moveToNextState()
   end
   updateBite()
end


------------------------------------------------------------------------------------------------------------------------
-- drawing
local function lureAlpha()
   local wave = 0.5 + 0.5 * math.sin(mElapsed * LURE.pulse_hz * 2.0 * math.pi)
   local top = 1.0 - LURE.dim_per_hit * mPhaseHits
   local glow = lerp(LURE.pulse_low * top, top, wave)
   local since = mElapsed - mStruckAt
   if (since < LURE.out_s) then
      return 0.0
   end
   if (since < (LURE.out_s + LURE.flicker_s)) then
      -- on and off at random, more often on as it recovers
      local recovered = (since - LURE.out_s) / LURE.flicker_s
      local slot = math.floor(since * LURE.flicker_hz)
      return ((((slot * 7919) % 13) / 13.0) < recovered) and (glow * LURE.struck_alpha) or 0.0
   end
   -- struck, or a breach that is no chance: dim
   local is_dim = mStruckThisAttack or ((mState == "breach") and (not mIsChance))
   return is_dim and (glow * LURE.struck_alpha) or glow
end

-- under the water it is hidden, fading in as it rises to the surface
local function waterFade(y)
   return 1.0 - clamp((y - surfaceY()) / FADE.underwater_px, 0.0, 1.0)
end

-- out of the water it fades in; on every arc it fades out over the last part of the path, wherever that ends
local function updateFade(dt)
   local target = mVisible and waterFade(mHead:getY()) or 0.0
   local fade = mFade + clamp(target - mFade, -FADE.per_s * dt, FADE.per_s * dt)
   local state = STATES[mState]
   if (state.arc and (mArcTime > 0)) then
      local t = mStateTime / mArcTime
      fade = math.min(fade, clamp((1.0 - t) / FADE.arc_share, 0.0, 1.0))
   end
   mFade = fade
end

-- the bones, once it is beaten: in its place, tumbling, coming apart as they sink, dimmer under the water; the fish,
-- its bulb and its light are gone
function drawBones(left)
   if (mState ~= "bones") then
      setSpriteColor(BONES_SPRITE, 255, 255, 255, 0)
      return
   end
   setSpriteColor(GREY_SPRITE, 255, 255, 255, 0)
   setSpriteColor(FISH_SPRITE, 255, 255, 255, 0)
   setSpriteColor(BULB_SPRITE, 255, 255, 255, 0)
   if (mLight ~= nil) then
      setLightColor(mLight, LIGHT.colour[1], LIGHT.colour[2], LIGHT.colour[3], 0)
   end
   local sunk = clamp((mHead:getY() - surfaceY()) / BONES.floor_depth_px, 0.0, 1.0)
   local rect = frames[BONES.frames[1 + math.floor(sunk * (#BONES.frames - 1) + 0.5)]]
   updateSpriteRect(BONES_SPRITE, rect.x, rect.y, rect.w, rect.h)
   setSpriteOrigin(BONES_SPRITE, rect.w / 2, rect.h / 2)
   setSpriteScale(BONES_SPRITE, left and -1.0 or 1.0, 1.0)
   setSpriteRotation(BONES_SPRITE, left and mBonesAngleDeg or -mBonesAngleDeg)
   setSpriteOffset(BONES_SPRITE, round(rect.w / 2), round(rect.h / 2))
   local alpha = (mHead:getY() > surfaceY()) and BONES.under_water_alpha or 1.0
   setSpriteColor(BONES_SPRITE, 255, 255, 255, round(255 * alpha))
end

local function isInTheBack()
   return mBackgroundDirection ~= 0
end

-- one pass through the whole back after every dive, from where it went under to the far end of the pools, over the
-- lurk and the warning together
local function updateBackgroundSwim(dt)
   if (((mState ~= "lurk") and (mState ~= "tell")) or (#mPools == 0)) then
      mBackgroundDirection = 0
      mBackgroundAlpha = 0
      return
   end
   local left = mPools[1].left - BACKGROUND.beyond_pools_px
   local right = mPools[#mPools].right + BACKGROUND.beyond_pools_px
   if ((mState == "lurk") and (mBackgroundDirection == 0) and (mStateTime <= dt)) then
      local x = clamp(mHead:getX(), mPools[1].left, mPools[#mPools].right)
      mBackgroundDirection = ((x - left) > (right - x)) and -1 or 1
      local duration_s = lurkTime() + tellTime()
      mBackgroundSpeed = math.abs(((mBackgroundDirection > 0) and right or left) - x) / duration_s
      mBackgroundEndAt = mElapsed + duration_s
      mHead = v2d.Vector2D(x, surfaceY() + BACKGROUND.depth_px)
      mHeadAngleDeg = (mBackgroundDirection > 0) and 0.0 or 180.0
   end
   if (mBackgroundDirection == 0) then
      return
   end
   local x = mHead:getX() + mBackgroundDirection * mBackgroundSpeed * dt
   mHead = v2d.Vector2D(x, surfaceY() + BACKGROUND.depth_px)
   local target = ((mBackgroundEndAt - mElapsed) > BACKGROUND.fade_out_s) and BACKGROUND.alpha or 0.0
   mBackgroundAlpha = mBackgroundAlpha + clamp(target - mBackgroundAlpha, -BACKGROUND.alpha_per_s * dt, BACKGROUND.alpha_per_s * dt)
end

local function drawAngler()
   -- one frame, facing right, turned smoothly by the engine about its centre; mirrored when it faces left, so it
   -- is never upside down; in a somersault it keeps its facing and turns all the way round
   local left = math.cos(math.rad(mHeadAngleDeg)) < 0.0
   local angle = left and (180.0 - mHeadAngleDeg) or mHeadAngleDeg
   if (mSpinFacingLeft ~= nil) then
      left = mSpinFacingLeft
      angle = mSpinAngleDeg
   end
   angle = math.fmod(angle + 540.0, 360.0) - 180.0
   local jaw = (STATES[mState].arc and mJawOpen) and "open" or "closed"
   for _, layer in ipairs({{GREY_SPRITE, "angler_%s_grey"}, {FISH_SPRITE, "angler_%s_p0000"}}) do
      local id = layer[1]
      local rect = frames[string.format(layer[2], jaw)]
      updateSpriteRect(id, rect.x, rect.y, rect.w, rect.h)
      setSpriteOrigin(id, rect.w / 2, rect.h / 2)
      local size = isInTheBack() and BACKGROUND.scale or 1.0
      setSpriteScale(id, (left and -1.0 or 1.0) * size, size)
      setSpriteRotation(id, left and angle or -angle)
      -- the engine places a sprite's origin at the node's position less half the frame
      setSpriteOffset(id, round(rect.w / 2), round(rect.h / 2))
   end
   local seen = isInTheBack() and mBackgroundAlpha or mFade
   setSpriteColor(GREY_SPRITE, 255, 255, 255, round(255 * seen))
   setSpriteColor(FISH_SPRITE, 255, 255, 255, round(255 * seen * injuryShare()))

   -- the bulb at the lure's end, turned with the fish
   local a = math.rad(angle)
   local bulb_x = LURE.offset_x_px * math.cos(a) + LURE.offset_y_px * math.sin(a)
   local bulb_y = -LURE.offset_x_px * math.sin(a) + LURE.offset_y_px * math.cos(a)
   if (left) then
      bulb_x = -bulb_x
   end
   local bulb_size = isInTheBack() and BACKGROUND.scale or 1.0
   bulb_x, bulb_y = bulb_x * bulb_size, bulb_y * bulb_size
   -- in the back it is a dark shape: the lure is out, and lights nothing from behind the stones
   local glow = isInTheBack() and 0.0 or (lureAlpha() * mFade)
   local bulb = frames.bulb_lit
   updateSpriteRect(BULB_SPRITE, bulb.x, bulb.y, bulb.w, bulb.h)
   setSpriteScale(BULB_SPRITE, bulb_size, bulb_size)
   setSpriteOrigin(BULB_SPRITE, 0, 0)
   setSpriteOffset(BULB_SPRITE, round(bulb_x), round(bulb_y))
   setSpriteColor(BULB_SPRITE, 255, 255, 255, round(255 * glow))
   if (mLight ~= nil) then
      setLightEnabled(mLight, (not isInTheBack()) and (mState ~= "bones"))
      setLightOffset(mLight, bulb_x, bulb_y)
      setLightColor(mLight, LIGHT.colour[1], LIGHT.colour[2], LIGHT.colour[3], round(LIGHT.strength * glow))
   end
   setHitboxOffset(mLureHitbox, round(bulb_x - LURE.hitbox_px / 2), round(bulb_y - LURE.hitbox_px / 2))
   setHitboxEnabled(mLureHitbox, isLureExposed())
   drawBones(left)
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
      spawnBubbles(mHead:getX(), surfaceY() + WATER_ENTRY.bubble_depth_px, WATER_ENTRY.bubbles, WATER_ENTRY.bubble_spread_px, WATER_ENTRY.bubble_s)
   elseif ((mState ~= "furious_spit") and (mState ~= "somersault") and (injuryShare() >= ANGER.from_injury)) then
      spitGuidedBurst()
   end
end


------------------------------------------------------------------------------------------------------------------------
function initialize()
   addShapeCircle(BODY.head_radius_m, 0.0, 0.0)
   addSample(SAMPLES.clank)
   addSample(SAMPLES.lure_hit)
   addSample("splash.ogg")
   addSample("underwater_bubbles.ogg")
   setZ(BODY.z)
   addSprite()   -- sprite 0 (the grey fish) exists already; then the red fish over it, the bulb over both, the bones
   addSprite()
   addSprite()
   -- it spits glowing orbs, so they show in the dark
   addWeapon(WeaponType["Gun"], 1, BITE.damage, LOBBED_ORB.gravity_scale, LOBBED_ORB.radius_m)
   updateProjectileAnimation(0, ORB_LOOK.sprite, ORB_LOOK.frame_px, ORB_LOOK.frame_px, ORB_LOOK.frame_px / 2, ORB_LOOK.frame_px / 2,
      ORB_LOOK.frame_s, ORB_LOOK.frame_count, ORB_LOOK.frame_count, 0)
   -- the lure first: a sword stroke reports the first hitbox it touches, and one that reaches the lure
   -- usually touches the body as well
   mLureHitbox = addHitbox(0, 0, LURE.hitbox_px, LURE.hitbox_px)
   mBodyHitbox = addHitbox(-BODY.hitbox_w_px / 2, -BODY.hitbox_h_px / 2, BODY.hitbox_w_px, BODY.hitbox_h_px)

   mHead = v2d.Vector2D(mStartPosition:getX(), surfaceY() + START_DEPTH_PX)
   setHittable(false, false)
   setActive(false)
   mState = "dormant"
   mStateTime = 0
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
   updateBackgroundSwim(dt)
   updateWaterLine(dt)
   updateFade(dt)
   setTransform(mHead:getX(), mHead:getY(), 0.0)
   drawAngler()
end


------------------------------------------------------------------------------------------------------------------------
function hit(damage, hitbox)
   if (isBeaten()) then
      return
   end
   if ((hitbox ~= mLureHitbox) or (not isLureExposed())) then
      playSample(SAMPLES.clank, 0.7)
      return
   end

   flash()
   mStruckAt = mElapsed
   boom(0.0, 1.0, SHAKE.hit)
   playSample(SAMPLES.lure_hit, 1.0)
   mStruckThisAttack = true
   mIsFuriousRunDue = true
   setHitboxEnabled(mLureHitbox, false)
   mPhaseHits = mPhaseHits + 1
   if (mPhaseHits >= HITS_PER_PHASE) then
      boom(0.0, 1.0, SHAKE.phase)
      mPhase = mPhase + 1
      mPhaseHits = 0
   end
end


------------------------------------------------------------------------------------------------------------------------
function writeProperty(parameter, value)
   if (parameter == "pools") then
      mPoolsText = value
      mPools = {}
   elseif ((parameter == "beaten") and (value == "true") and (mState == "dormant")) then
      mState = "gone"
   elseif ((parameter == "wake") and (value == "true")) then
      mWoken = true
   elseif (parameter == "drop") then
      mDrop = value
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
