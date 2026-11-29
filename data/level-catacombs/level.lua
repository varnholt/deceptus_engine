require "data/level-catacombs/level_constants"
local cutscene = require "data/scripts/cutscene"
local music_zones = require "data/scripts/music_zones"
local lever_camera_paths = require "data/level-catacombs/lever_camera_paths"
local rift_puzzle = require "data/level-catacombs/rift_puzzle"
local atrium = require "data/level-catacombs/atrium"
local water_barriers = require "data/level-catacombs/water_barriers"

------------------------------------------------------------------------------------------------------------------------

_initialized = false

_elapsed = 0.0

_delay_to_show_dialogue = 1.5
_delay_to_start_kneel = 1.0
_delay_to_show_monk = 0.5
_delay_to_hide_monk = 2.0

_player_intersected_with_monk_rect = false
_monk_shown = false
_player_kneeled = false
_monk_dialogue_shown = false
_monk_hide = false

-- completing the encounter is saved with the player at the next checkpoint
_monk_encounter_progress = "catacombs_monk_encounter_complete"

_delay_to_show_dive_dialogue = 1.0
_player_intersected_with_water_block_sensor = false
_player_wont_dive_dialogue_shown = false

-- the rubies the player takes from the owl in the graveyard
_owl_eye_item = "gems"

-- inserting them is remembered in the save game, the inventory cannot say it: the gems are gone
-- afterwards, which looks the same as never having had them
_owl_eyes_inserted_progress = "catacombs_owl_eyes_inserted"
_locker_opened_progress = "catacombs_locker_opened"
_drawer_opened_progress = "catacombs_drawer_opened"

_sword_cage_ids = {"sword_cage_01", "sword_cage_02", "sword_cage_03", "sword_cage_04"}
_shrine_inserted_last = nil
_shrine_carrying_last = nil

-- the rubies seat with a sound, and the ward only lets go once that has landed
_shrine_insert_sample = "owl_eyes_insert.ogg"
_shrine_release_sample = "sword_ring_release.ogg"
_shrine_release_delay_s = 0.45
_release_sword_ring_at = -1.0

_sword_pickup_flash_color = {r = 255, g = 244, b = 214}
_sword_pickup_flash_intensity = 0.55
_sword_pickup_flash_duration_s = 0.45


------------------------------------------------------------------------------------------------------------------------
function setSwordCageEnabled(enabled)
   for _, cage_id in ipairs(_sword_cage_ids) do
      setMechanismEnabled(cage_id, enabled, "blocking_rects")
   end
end


------------------------------------------------------------------------------------------------------------------------
-- the owl is drawn with hollow sockets in the decoration-b tiles; the "owl-eyes" image layer is
-- what paints the rubies into them, so showing the eyes is all it takes to fill the sockets.
--
--   owl-eyes image layer   ->  rubies in the sockets, ring dead, cage open
--   decoration-b tiles     ->  the same owl with empty sockets, ring alive, sword caged
--
function setOwlEyesInserted(inserted)
   setMechanismVisible("owl-eyes", inserted, "imagelayers")
   setMechanismEnabled("shrine_dialogue", not inserted, "dialogues")
   releaseSwordRing(inserted)
end


------------------------------------------------------------------------------------------------------------------------
-- the ring expanding away and the cage opening are the same moment: the ward stops holding on
function releaseSwordRing(released)
   setMechanismEnabled("sword_ring", not released, "shader_quads")
   setSwordCageEnabled(not released)
end


------------------------------------------------------------------------------------------------------------------------
function updateShrineRelease()
   if (_release_sword_ring_at >= 0.0 and _elapsed >= _release_sword_ring_at) then
      _release_sword_ring_at = -1.0
      playSound(_shrine_release_sample)
      releaseSwordRing(true)
   end
end


------------------------------------------------------------------------------------------------------------------------
-- which prompt the shrine offers depends on whether the player is carrying the rubies
function updateShrineHelp(inserted)
   local can_insert = (not inserted) and inventoryHas(_owl_eye_item)
   setMechanismEnabled("shrine_help_insert", can_insert, "interaction_help")
   setMechanismEnabled("shrine_help_examine", not can_insert and not inserted, "interaction_help")
end


------------------------------------------------------------------------------------------------------------------------
function initShrine()
   local inserted = progress.completed(_owl_eyes_inserted_progress)
   setOwlEyesInserted(inserted)
   updateShrineHelp(inserted)
end


------------------------------------------------------------------------------------------------------------------------
function insertOwlEyes()
   if (progress.completed(_owl_eyes_inserted_progress)) then
      return
   end

   if (not inventoryHas(_owl_eye_item)) then
      return
   end

   log("owl eyes inserted")

   progress.complete(_owl_eyes_inserted_progress)
   inventoryRemove(_owl_eye_item)

   setMechanismVisible("owl-eyes", true, "imagelayers")
   setMechanismEnabled("shrine_dialogue", false, "dialogues")
   updateShrineHelp(true)

   playSound(_shrine_insert_sample)
   _release_sword_ring_at = _elapsed + _shrine_release_delay_s
end


------------------------------------------------------------------------------------------------------------------------
function initialize()
   -- import facts written by older versions without adding new facts to treasures
   for _, id in ipairs({_monk_encounter_progress, _owl_eyes_inserted_progress, _locker_opened_progress, _drawer_opened_progress}) do
      if (hasTreasure(id)) then
         progress.complete(id)
      end
   end
   -- log("initialize catacombs level script")
   setInfoLayerVisible(true)

   -- samples have to be loaded before they can be played
   addSample(_shrine_insert_sample)
   addSample(_shrine_release_sample)
   rift_puzzle.initialize()

   -- the sewers get their own track. checkpoint 1 sits behind the sewers entrance, so from there
   -- on the sewers track is what the level starts with - also after dying or reloading the level.
   music_zones.configure({
      default_track = "data/music/level_test_track_muffler_awakening.ogg",
      zones = {
         {
            sensor_rect = "zone_rect",
            track = "data/music/level_test_track_muffler_ancestors.ogg",
            from_checkpoint = 1
         }
      }
   })
end


------------------------------------------------------------------------------------------------------------------------
function writeProperty(key, value)
   -- log(string.format("write property: %s %s", key, value))
end


------------------------------------------------------------------------------------------------------------------------
function makeMonkVisible(dt)

   _delay_to_show_monk = _delay_to_show_monk - dt
   
   if (_delay_to_show_monk <= 0.0) then
      writeLuaNodeProperty("shadow", "show", "true")
      setLuaNodeVisible("shadow", true)
      _monk_shown = true
      setZoomFactor(0.75)
      lockPlayerControls(5000)

      -- the monk stands to the right of monk_rect, so face him. once his dialogue is up the
      -- player keeps that facing until it is dismissed
      lockPlayerOrientation(5000, "right")
   end
end


------------------------------------------------------------------------------------------------------------------------
function makePlayerKneel(dt)
   _delay_to_start_kneel = _delay_to_start_kneel - dt
   if (_delay_to_start_kneel <= 0.0) then
      playEventRecording("data/level-catacombs/animation_player_kneel.dat")
      _player_kneeled = true
   end
end


------------------------------------------------------------------------------------------------------------------------
function makeMonkSpeak(dt)

   _delay_to_show_dialogue = _delay_to_show_dialogue - dt

   if (_delay_to_show_dialogue <= 0.0) then
      log("make monk speak")
      _monk_dialogue_shown = true
      showDialogue("monk")
   end
end


------------------------------------------------------------------------------------------------------------------------
function makeMonkDisappear(dt)

   _delay_to_hide_monk = _delay_to_hide_monk - dt

   if (_delay_to_hide_monk <= 0.0) then
      log("make monk disappear")
      _monk_hide = false
      writeLuaNodeProperty("shadow", "hide", "true")
      setZoomFactor(1.0)
      progress.complete(_monk_encounter_progress)
   end
end


------------------------------------------------------------------------------------------------------------------------
function updateSwimAllowed(dt)
   if (_player_intersected_with_water_block_sensor and (not water_barriers.hasWetsuit())) then
      _delay_to_show_dive_dialogue = _delay_to_show_dive_dialogue - dt
      if (not _player_wont_dive_dialogue_shown and _delay_to_show_dive_dialogue <= 0.0) then
         _player_wont_dive_dialogue_shown = true
         showDialogue("cant_swim_here_01")
      end
   end
end


------------------------------------------------------------------------------------------------------------------------
function openLocker()
   log("open locker")
   progress.complete(_locker_opened_progress)
   setMechanismVisible("locker_open", true, "imagelayers")
   setMechanismVisible("handle", true, "extras")
   setMechanismEnabled("handle", true, "extras")
   setMechanismEnabled("locker_dialogue_locked", false, "dialogues")
   setMechanismEnabled("locker_dialogue_unlocked", true, "dialogues")
end


------------------------------------------------------------------------------------------------------------------------
function initLocker()
   local handle_inserted = getMechanismProperty("lever_cell", "levers", "handle_available") == true
   local handle_collected = inventoryHas("handle") or handle_inserted
      or getMechanismProperty("handle", "extras", "active") == false
   local opened = progress.completed(_locker_opened_progress) or handle_collected
      or (getMechanismProperty("locker_key", "extras", "active") == false and not inventoryHas("locker_key"))
   if (opened) then
      openLocker()
      if (handle_collected) then
         setMechanismEnabled("locker_help", false, "interaction_help")
         setMechanismEnabled("handle_dialogue_1", false, "dialogues")
         setMechanismEnabled("locker_dialogue_unlocked", false, "dialogues")
      end
      if (handle_inserted) then
         setMechanismEnabled("lever_cell_dialogue", false, "dialogues")
      end
      return
   end

   setMechanismVisible("locker_open", false, "imagelayers")
   setMechanismVisible("handle", false, "extras")
   setMechanismEnabled("handle", false, "extras")
   setMechanismEnabled("locker_dialogue_locked", true, "dialogues")
   setMechanismEnabled("locker_dialogue_unlocked", false, "dialogues")
end


------------------------------------------------------------------------------------------------------------------------
function initDrawer()
   if (drawerOpened()) then
      progress.complete(_drawer_opened_progress)
      setMechanismVisible("drawer_open", true, "imagelayers")
      setMechanismEnabled("drawer_rect", false, "button_rects")
      setMechanismEnabled("drawer_interaction_help", false, "interaction_help")
      setMechanismEnabled("drawer_dialogue_inspect", false, "dialogues")
      setMechanismEnabled("drawer_dialogue_key", false, "dialogues")
   else
      setMechanismVisible("drawer_open", false, "imagelayers")
   end
end

function drawerOpened()
   return progress.completed(_drawer_opened_progress) or inventoryHas("solar_seal")
      or getMechanismProperty("locked_box", "treasure_chests", "open") == true
end

------------------------------------------------------------------------------------------------------------------------
function initLockedBox()
   -- the chest restores its own open state from the save game, so the texts that describe it are derived from
   -- the chest instead of being remembered separately
   -- the search group is the tmx layer name, which is not the group id that mechanismEvent reports
   if (getMechanismProperty("locked_box", "treasure_chests", "open")) then
      setMechanismEnabled("locked_message", false, "dialogues")
      setMechanismEnabled("locked_box_interaction_help", false, "interaction_help")
   end
end


------------------------------------------------------------------------------------------------------------------------
function openDrawer()
   if (drawerOpened()) then
      return
   end
   log("open drawer")
   progress.complete(_drawer_opened_progress)
   setMechanismVisible("drawer_open", true, "imagelayers")
   setMechanismEnabled("drawer_rect", false, "button_rects")
   setMechanismEnabled("drawer_interaction_help", false, "interaction_help")
   setMechanismEnabled("drawer_dialogue_inspect", false, "dialogues")
   showDialogue("drawer_dialogue_key")
   setMechanismEnabled("drawer_dialogue_key", false, "dialogues")
   inventoryAdd("solar_seal")
end


------------------------------------------------------------------------------------------------------------------------
function updateMonk(dt)

   -- monk dialogue logic
   if (not _player_intersected_with_monk_rect or progress.completed(_monk_encounter_progress)) then
      return
   end
      
   -- 1. make him visible
   -- 2. make him speak
   -- 3. make him disappear again
   if (not _monk_shown) then
      makeMonkVisible(dt)
   elseif (not _player_kneeled) then
      makePlayerKneel(dt)
   elseif (not _monk_dialogue_shown) then
      makeMonkSpeak(dt)
   elseif (_monk_hide) then
      makeMonkDisappear(dt)
   end
end


------------------------------------------------------------------------------------------------------------------------
-- the player can equip or drop the rubies while standing at the shrine, and there is no callback
-- for the inventory changing, so the prompt is re-derived every frame
function updateShrine()
   local inserted = progress.completed(_owl_eyes_inserted_progress)
   if (inserted ~= _shrine_inserted_last or inventoryHas(_owl_eye_item) ~= _shrine_carrying_last) then
      _shrine_inserted_last = inserted
      _shrine_carrying_last = inventoryHas(_owl_eye_item)
      updateShrineHelp(inserted)
   end
end


------------------------------------------------------------------------------------------------------------------------
function update(dt)
   _elapsed = _elapsed + dt

   -- initialization
   if (not _initialized) then
      _initialized = true
      
      -- init monk
      addSensorRectCallback("monk_rect")
      setLuaNodeVisible("shadow", false)
      
      -- underwater barrier
      addSensorRectCallback("water_block_sensor_01")

      -- change music on zone enter event
      music_zones.registerSensorRects()

      addSensorRectCallback("sword_ring_sensor")

      initShrine()
      initLocker()
      initDrawer()
      initLockedBox()
      lever_camera_paths.init()
      rift_puzzle.init()
      water_barriers.init()
      atrium.init()
   end

   lever_camera_paths.update(dt)
   updateShrine()
   updateShrineRelease()

   updateMonk(dt)
   updateSwimAllowed(dt)
   cutscene.update(dt)
end


------------------------------------------------------------------------------------------------------------------------
function mechanismEvent(object_id, group_id, event_name, value)
   log(string.format("mechanismEvent: id='%s' group='%s' event='%s' value='%s'", object_id, group_id, event_name, tostring(value)))

   -- player pressed the action button in front of the shrine
   if (object_id == "shrine_rect" and event_name == "pressed" and value == "true") then
      insertOwlEyes()
   end

   -- update door dialogue when open
   if (object_id == "iron_door" and event_name == "state" and value == "opening") then
      setMechanismEnabled("door_locked_dialogue", false, "dialogues")
      setMechanismEnabled("door_opened_dialogue", true, "dialogues")
   end
   
   -- dialogue with monk done, hide him
   if (object_id == "monk" and event_name == "state" and value == "hide") then
      log("hide monk")
      _monk_hide = true
   end

   -- handle inserted into lever_cell, hide the "lever is missing" dialogue. the examine hint swaps
   -- itself for the operate prompt through its conditions
   if (object_id == "lever_cell" and event_name == "handle_inserted") then
      log("handle inserted into lever_cell")
      setMechanismEnabled("lever_cell_dialogue", false, "dialogues")
   end

   lever_camera_paths.mechanismEvent(object_id, event_name)
   rift_puzzle.mechanismEvent(object_id, event_name)
   atrium.mechanismEvent(object_id, event_name, value)

   -- treasure chest is locked
   if (object_id == "locked_box" and event_name == "state" and value == "locked") then
      showDialogue("locked_message")
   end
   
   -- open treasure chest
   if (object_id == "locked_box" and event_name == "state" and value == "open") then
      log("locked box opened")
      setMechanismEnabled("locked_message", false, "dialogues")
      setMechanismEnabled("locked_box_interaction_help", false, "interaction_help")
   end

   -- open diamond box
   if (object_id == "diamond_box" and event_name == "state" and value == "open") then
      setMechanismEnabled("diamond_box_interaction_help", false, "interaction_help")
   end

   -- the sealed cells are pitch black, so the tunnel stays blocked while the head torch is off.
   -- group_id is checked because the extra the locked box spawns is called "headtorch" as well.
   if (object_id == "headtorch" and group_id == "items" and event_name == "state") then
      local torch_is_off = (value == "off")
      setMechanismEnabled("tunnel_block", torch_is_off, "blocking_rects")
      setMechanismEnabled("cant_see_here_01", torch_is_off, "dialogues")
   end
   
   -- open drawer in library
   if (object_id == "drawer_rect" and event_name == "pressed" and value == "true") then
      openDrawer()
   end
end


------------------------------------------------------------------------------------------------------------------------
function playerReceivedItem(item)

   log(string.format("received item: %s", item))

end


------------------------------------------------------------------------------------------------------------------------
function playerUsedItem(item)

   log(string.format("used item: %s", item))

   -- when sensor rect flag set and key is used on locker, then change
   if (item == "locker_key") then
      -- the key only does something at the locker, so it stays unused everywhere else
      if (not isPlayerIntersectingSensorRect("locker_sensor")) then
         return false
      end

      openLocker()
      inventoryRemove("locker_key")
      return true
   end

   return false
end



------------------------------------------------------------------------------------------------------------------------
function playerReceivedExtra(extra)
   if (water_barriers.playerReceivedExtra(extra)) then
      return
   end

   -- log(string.format("player received extra: %s", extra))
   
   -- enable all blocking rects once player picked up diving suit
   if (extra == "sword") then
      log("sword acquired")
      giveWeaponSword()
      flashScreen(
         _sword_pickup_flash_color.r,
         _sword_pickup_flash_color.g,
         _sword_pickup_flash_color.b,
         _sword_pickup_flash_intensity,
         _sword_pickup_flash_duration_s
      )
   end
   
   if (extra == "handle") then
      showDialogue("handle_dialogue_2")
      setMechanismEnabled("locker_help", false, "interaction_help")
      setMechanismEnabled("handle_dialogue_1", false, "dialogues")
      setMechanismEnabled("locker_dialogue_unlocked", false, "dialogues")
   end

   if (extra == "locker_key") then
      -- change text when inspecting locker "use key"
      showDialogue("locker_key_acquired")
      setMechanismEnabled("ih_locker_key", false, "interaction_help")
      setMechanismEnabled("d_locker_key", false, "dialogues")
   end
   
   if (extra == "solar_seal") then
      setMechanismEnabled("drawer_dialogue_key", false, "dialogues")
   end

   -- head torch spawned by the locked box; Extra already put it in the
   -- inventory, this is just the acquired message
   if (extra == "headtorch") then
      showDialogue("headtorch_acquired")
   end
end


------------------------------------------------------------------------------------------------------------------------
function playerCollidesWithSensorRect(rect_id)
   log(string.format("sensor rect collision: %s", rect_id))
   
   if (music_zones.playerCollidesWithSensorRect(rect_id)) then
      return
   end

   if (rift_puzzle.playerCollidesWithSensorRect(rect_id)) then
      return
   end

   if (atrium.playerCollidesWithSensorRect(rect_id)) then
      return
   end

   if (rect_id == "monk_rect") then
      _player_intersected_with_monk_rect = not progress.completed(_monk_encounter_progress)
   elseif (rect_id == "water_block_sensor_01") then
      _player_intersected_with_water_block_sensor = true
   elseif (rect_id == "sword_ring_sensor") then
      -- the ring reacts to the player on its own, from RingShaderLayer::updateTouch. this hook is
      -- kept for whatever wants to know he reached the ring.
      -- log("player entered the sword ring")
   end
end



-- [player in front of locker] -> [player presses use]
--                                         |
--                                     [locked?] -------------------------+
--                                         |                              |
--                                         | yes                          | no
--                                         |                              |
--                                     [has key?] ----------+        [lever present] -------------+
--                                         |                |             |                       |
--                                         | yes            | no          | yes                   | no
--                                         |                |             |                       |
--                                      [unlock]       [show text]   [player gets lever]     [no action]
--                                         |            "need key"
--                                         |
--                                         |
--                                      [remove key]
--                                         |
--                                         |
--                                         |
--                                      [show text]
--                                       "got lever!"
--                                       
-- 
-- 
-- [player in front of locker] -> [player presses examine]
--                                         |
--                                     [locked?] -------------------------+
--                                         |                              |
--                                         | yes                          | no
--                                         |                              |
--                                     [has key?] ----------+        [lever present] -------------+
--                                         |                |             |                       |
--                                         | yes            | no          | yes                   | no
--                                         |                |             |                       |
--                                     [show text]       [show text]   [show text]             [show text]
--                                     "suggest use"     "need key"    "lever inside!"         "it's empty"
                                                
