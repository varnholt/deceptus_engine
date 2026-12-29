------------------------------------------------------------------------------------------------------------------------

_initialized = false

-- the owl statue carries two cut rubies as eyes, and the inventory item that holds them is called "gems"
_owl_eye_item = "gems"
_owl_eyes_taken_progress = "graveyard_owl_eyes_taken"

-- seconds left until the pickup message is shown, or nil when none is pending
_pickup_message_delay_s = nil

-- long enough for the strike to land and start decaying before the message slides in
_pickup_message_delay_default_s = 1.5

-- the trap in front of the mound: the grass gives way under the first step and drops the player into the tomb.
-- "trap_trigger" (sensor_rects) notices the step, "trap_ground" (blocking_rects) is the ground that disappears.
-- the story needs the fall: "trap_bypass" (blocking_rects) closes the top of the mound until the ground has given
-- way, so nobody swings over from the rope. it is open for the way back.
-- the grass itself is dstar's animation, the script draws it over the gap in the level's grass
_trap_grass_animation = "data/level-graveyard/falling_grass.json"
_trap_grass_x_px = 112 * 24
_trap_grass_y_px = 71 * 24
_trap_sample = "mechanism_collapsing_platform_crumble.ogg"
_trap_sprung = false

-- the grass is about half gone by then, so the player sees it break before falling
_trap_open_delay_default_s = 0.35
_trap_open_delay_s = nil


------------------------------------------------------------------------------------------------------------------------
function initialize()
   for _, id in ipairs({_owl_eyes_taken_progress, "catacombs_owl_eyes_inserted"}) do
      if (hasTreasure(id)) then
         progress.complete(id)
      end
   end
   setInfoLayerVisible(true)
   addSample(_trap_sample)
end


------------------------------------------------------------------------------------------------------------------------
-- the tile layers already draw the owl with hollow sockets, the "owl-eyes" image layer is what paints the two
-- rubies into them. taking the eyes therefore only has to hide that image layer.
--
--   owl-eyes image layer   ->  glowing rubies in the sockets
--   decoration-b tiles     ->  the same shrine with empty sockets
--
-- since the shrine tiles moved in the tileset, both images carry the whole owl: "owl-empty" is the one with
-- dark sockets and takes over once the rubies are gone
function setOwlEyesPresent(present)
   setMechanismVisible("owl-eyes", present, "imagelayers")
   setMechanismVisible("owl-empty", not present, "imagelayers")
   setMechanismEnabled("shrine_rect", present, "button_rects")
   setMechanismEnabled("shrine_help_take", present, "interaction_help")
   setMechanismEnabled("shrine_help_examine", not present, "interaction_help")
end


------------------------------------------------------------------------------------------------------------------------
-- the birds own the graveyard for as long as the weather holds. once the storm breaks they give it up, so the two are
-- switched together: the emitter fades itself out over its fade_duration_s rather than cutting off mid call.
function setStormActive(active)
   setMechanismEnabled("thunderstorm", active, "weather")
   setMechanismEnabled("birds", not active, "sound_emitters")

   -- the storm drives its leaves across the way back to the tower
   setMechanismEnabled("storm_wind", active, "wind")
end


------------------------------------------------------------------------------------------------------------------------
-- taking the eyes remains true after the catacombs shrine consumes the rubies
function owlEyesTaken()
   return progress.completed(_owl_eyes_taken_progress) or inventoryHas(_owl_eye_item)
      or progress.completed("catacombs_owl_eyes_inserted")
end

function initShrine()
   local owl_eyes_taken = owlEyesTaken()
   setOwlEyesPresent(not owl_eyes_taken)
   setStormActive(owl_eyes_taken)

   if (owl_eyes_taken) then
      progress.complete(_owl_eyes_taken_progress)
      setMechanismEnabled("trap_bypass", false, "blocking_rects")
      wakeGhosts()
   end
end


------------------------------------------------------------------------------------------------------------------------
-- taking the rubies is what wakes the dead in the graves along the way back to the tower
function wakeGhosts()
   writeLuaNodeProperty("ghost_.*", "wake", "true")
end


------------------------------------------------------------------------------------------------------------------------
function initTrap()
   createSprite("trap_grass", _trap_grass_animation, "idle", _trap_grass_x_px, _trap_grass_y_px, false)
   addSensorRectCallback("trap_trigger")
end


------------------------------------------------------------------------------------------------------------------------
function springTrap()
   if (_trap_sprung) then
      return
   end

   log("graveyard trap sprung")
   _trap_sprung = true
   _trap_open_delay_s = _trap_open_delay_default_s
   setSpriteAnimation("trap_grass", "fall", false)
   playSound(_trap_sample)

   -- the quake holds its strength for the first half and dies down over the rest
   boom(0.5, 1.0, 0.15, 1.0, 0.5)
end


------------------------------------------------------------------------------------------------------------------------
function updateTrap(dt)
   if (_trap_open_delay_s == nil) then
      return
   end

   _trap_open_delay_s = _trap_open_delay_s - dt
   if (_trap_open_delay_s <= 0.0) then
      _trap_open_delay_s = nil
      setMechanismEnabled("trap_ground", false, "blocking_rects")
      setMechanismEnabled("trap_bypass", false, "blocking_rects")
   end
end


------------------------------------------------------------------------------------------------------------------------
function takeOwlEyes()
   if (owlEyesTaken()) then
      return
   end

   log("owl eyes taken")
   progress.complete(_owl_eyes_taken_progress)

   setOwlEyesPresent(false)
   inventoryAdd(_owl_eye_item)

   -- the storm the owl was keeping asleep breaks the moment its eyes come out, on the same frame the
   -- sockets go dark. the strike is fired through the weather mechanism rather than as a screen flash
   -- so it looks and sounds like the storm that follows it
   setStormActive(true)
   strikeThunderMechanism("thunderstorm", "weather_thunder_02.ogg", 1.0, "weather")
   wakeGhosts()

   -- the pickup message is the same one every item shows, it just waits for the thunder
   _pickup_message_delay_s = _pickup_message_delay_default_s
end


------------------------------------------------------------------------------------------------------------------------
function update(dt)
   -- the mechanism lookup is not wired up yet while initialize() runs, so the shrine is set up on the first frame
   if (not _initialized) then
      _initialized = true
      initShrine()
      initTrap()
   end

   updateTrap(dt)

   if (_pickup_message_delay_s ~= nil) then
      _pickup_message_delay_s = _pickup_message_delay_s - dt
      if (_pickup_message_delay_s <= 0.0) then
         _pickup_message_delay_s = nil
         showDialogue("rubies_acquired")
      end
   end
end


------------------------------------------------------------------------------------------------------------------------
function mechanismEvent(object_id, group_id, event_name, value)
   -- player pressed the action button in front of the shrine
   if (object_id == "shrine_rect" and event_name == "pressed" and value == "true") then
      takeOwlEyes()
   end

end


------------------------------------------------------------------------------------------------------------------------
function playerCollidesWithRect(rect_id)
end


------------------------------------------------------------------------------------------------------------------------
function playerCollidesWithSensorRect(rect_id)
   if (rect_id == "trap_trigger") then
      springTrap()
   end
end
