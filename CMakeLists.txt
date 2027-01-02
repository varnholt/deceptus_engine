# ------------------------------------------------------------------------------------
# formatting:
#
# * uv run --project tools/cmake_format cmake-format -i CMakeLists.txt
# ------------------------------------------------------------------------------------

cmake_minimum_required(VERSION 3.16)

set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

project(
    deceptus
    VERSION 1.0
    LANGUAGES C CXX)

if(DEFINED ENV{BUILD_NUMBER})
    add_definitions(-DBUILD_NUMBER=$ENV{BUILD_NUMBER})
else()
    add_definitions(-DBUILD_NUMBER=0)
endif()

include(GNUInstallDirs)

# ----------------------------------------------------------------------------------------------------
# game sources
# ----------------------------------------------------------------------------------------------------

set(GAME_FILES
    src/framework/image/image.cpp
    src/framework/image/image.h
    src/framework/image/layer.cpp
    src/framework/image/layer.h
    src/framework/image/psd.cpp
    src/framework/image/psd.h
    src/framework/image/splash_animation.cpp
    src/framework/image/splash_animation.h
    src/framework/image/tga.cpp
    src/framework/image/tga.h
    src/framework/joystick/gamecontroller.cpp
    src/framework/joystick/gamecontroller.h
    src/framework/joystick/gamecontrollerballvector.h
    src/framework/joystick/gamecontrollerinfo.cpp
    src/framework/joystick/gamecontrollerinfo.h
    src/framework/math/box2dtools.cpp
    src/framework/math/box2dtools.h
    src/framework/math/fbm.cpp
    src/framework/math/fbm.h
    src/framework/math/easing.cpp
    src/framework/math/easing.h
    src/framework/math/hermitecurve.cpp
    src/framework/math/hermitecurve.h
    src/framework/math/hermitecurvekey.h
    src/framework/math/maptools.cpp
    src/framework/math/maptools.h
    src/framework/math/pathinterpolation.h
    src/framework/math/sfmlmath.cpp
    src/framework/math/sfmlmath.h
    src/framework/math/triangulation.cpp
    src/framework/math/triangulation.h
    src/framework/tmxparser/tmxanimation.cpp
    src/framework/tmxparser/tmxanimation.h
    src/framework/tmxparser/tmxchunk.cpp
    src/framework/tmxparser/tmxchunk.h
    src/framework/tmxparser/tmxelement.cpp
    src/framework/tmxparser/tmxelement.h
    src/framework/tmxparser/tmxframe.cpp
    src/framework/tmxparser/tmxframe.h
    src/framework/tmxparser/tmximage.cpp
    src/framework/tmxparser/tmximage.h
    src/framework/tmxparser/tmximagelayer.cpp
    src/framework/tmxparser/tmximagelayer.h
    src/framework/tmxparser/tmxlayer.cpp
    src/framework/tmxparser/tmxlayer.h
    src/framework/tmxparser/tmxobject.cpp
    src/framework/tmxparser/tmxobject.h
    src/framework/tmxparser/tmxobjectgroup.cpp
    src/framework/tmxparser/tmxobjectgroup.h
    src/framework/tmxparser/tmxparsedata.h
    src/framework/tmxparser/tmxparser.cpp
    src/framework/tmxparser/tmxparser.h
    src/framework/tmxparser/tmxpolygon.cpp
    src/framework/tmxparser/tmxpolygon.h
    src/framework/tmxparser/tmxpolyline.cpp
    src/framework/tmxparser/tmxpolyline.h
    src/framework/tmxparser/tmxproperties.cpp
    src/framework/tmxparser/tmxproperties.h
    src/framework/tmxparser/tmxproperty.cpp
    src/framework/tmxparser/tmxproperty.h
    src/framework/tmxparser/tmxtemplate.cpp
    src/framework/tmxparser/tmxtemplate.h
    src/framework/tmxparser/tmxtile.cpp
    src/framework/tmxparser/tmxtile.h
    src/framework/tmxparser/tmxtileset.cpp
    src/framework/tmxparser/tmxtileset.h
    src/framework/tmxparser/tmxtools.cpp
    src/framework/tmxparser/tmxtools.h
    src/framework/tools/assetsource.cpp
    src/framework/tools/assetsource.h
    src/framework/tools/callbackmap.cpp
    src/framework/tools/checksum.cpp
    src/framework/tools/elapsedtimer.cpp
    src/framework/tools/elapsedtimer.h
    src/framework/tools/fatalerror.cpp
    src/framework/tools/fatalerror.h
    src/framework/tools/crashhandler.cpp
    src/framework/tools/crashhandler.h
    src/framework/tools/filewatcher.cpp
    src/framework/tools/filewatcher.h
    src/framework/tools/gamepaths.cpp
    src/framework/tools/gamepaths.h
    src/framework/tools/globalclock.cpp
    src/framework/tools/jsonconfiguration.cpp
    src/framework/tools/jsonconfiguration.h
    src/framework/tools/localization.cpp
    src/framework/tools/localizedtext.cpp
    src/framework/tools/localization.h
    src/framework/tools/localizedtext.h
    src/framework/tools/log.cpp
    src/framework/tools/log.h
    src/framework/tools/logthread.cpp
    src/framework/tools/logthread.h
    src/framework/tools/platformuser.cpp
    src/framework/tools/platformuser.h
    src/framework/tools/resourcepool.h
    src/framework/tools/safefile.cpp
    src/framework/tools/safefile.h
    src/framework/tools/scopeexit.cpp
    src/framework/tools/scopeexit.h
    src/framework/tools/stringutils.cpp
    src/framework/tools/stringutils.h
    src/framework/tools/stopwatch.cpp
    src/framework/tools/stopwatch.h
    src/framework/tools/timer.cpp
    src/framework/pathmerger/databuffer.h
    src/framework/pathmerger/linef.h
    src/framework/pathmerger/mathhelpers.h
    src/framework/pathmerger/painterpath.cpp
    src/framework/pathmerger/painterpath.h
    src/framework/pathmerger/pathclipper.cpp
    src/framework/pathmerger/pathclipper.h
    src/framework/pathmerger/pathedge.h
    src/framework/pathmerger/pathmerger.cpp
    src/framework/pathmerger/pathmerger.h
    src/framework/pathmerger/pathsegments.cpp
    src/framework/pathmerger/pathsegments.h
    src/framework/pathmerger/pathvertex.h
    src/framework/pathmerger/pointf.h
    src/framework/pathmerger/rectf.h
    src/framework/pathmerger/wingededge.cpp
    src/framework/pathmerger/wingededge.h
    src/game/animation/animation.cpp
    src/game/animation/animation.h
    src/game/animation/animationframedata.cpp
    src/game/animation/animationframedata.h
    src/game/animation/animationplayer.cpp
    src/game/animation/animationplayer.h
    src/game/animation/animationpool.cpp
    src/game/animation/animationpool.h
    src/game/animation/animationsettings.cpp
    src/game/animation/animationsettings.h
    src/game/animation/detonationanimation.cpp
    src/game/animation/detonationanimation.h
    src/game/animation/framemapper.cpp
    src/game/animation/framemapper.h
    src/game/audio/audio.cpp
    src/game/audio/audio.h
    src/game/audio/audiobackend.h
    src/game/audio/audiobackenddesktop.cpp
    src/game/audio/audiobackendemscripten.cpp
    src/game/audio/audiorange.cpp
    src/game/audio/audiorange.h
    src/game/audio/audioupdatedata.cpp
    src/game/audio/audioupdatedata.h
    src/game/audio/footstepsurfaces.cpp
    src/game/audio/footstepsurfaces.h
    src/game/audio/soundrotation.cpp
    src/game/audio/soundrotation.h
    src/game/audio/musicbackend.h
    src/game/audio/musicbackenddesktop.cpp
    src/game/audio/musicbackendemscripten.cpp
    src/game/audio/musicfilenames.cpp
    src/game/audio/musicfilenames.h
    src/game/audio/musicplayer.cpp
    src/game/audio/musicplayer.h
    src/game/audio/musicplayertypes.h
    src/game/audio/volumeupdater.cpp
    src/game/audio/volumeupdater.h
    src/game/camera/camerapanorama.cpp
    src/game/camera/camerapanorama.h
    src/game/camera/cameraroomlock.cpp
    src/game/camera/cameraroomlock.h
    src/game/camera/camerasystem.cpp
    src/game/camera/camerasystem.h
    src/game/camera/camerasystemconfiguration.cpp
    src/game/camera/camerasystemconfiguration.h
    src/game/camera/camerasystemconfigurationui.cpp
    src/game/camera/camerasystemconfigurationui.h
    src/game/camera/camerazoom.cpp
    src/game/camera/camerazoom.h
    src/game/clock/gameclock.cpp
    src/game/clock/gameclock.h
    src/game/config/gameconfiguration.cpp
    src/game/config/gameconfiguration.h
    src/game/config/gpupreference.cpp
    src/game/config/gpupreference.h
    src/game/config/localizationloader.cpp
    src/game/config/localizationloader.h
    src/game/config/inputconfiguration.cpp
    src/game/config/inputconfiguration.h
    src/game/config/launchconfiguration.cpp
    src/game/config/launchconfiguration.h
    src/game/config/tweaks.cpp
    src/game/config/tweaks.h
    src/game/constants.h
    src/game/controller/gamecontrollerdata.cpp
    src/game/controller/gamecontrollerdata.h
    src/game/controller/gamecontrollerdetection.cpp
    src/game/controller/gamecontrollerdetection.h
    src/game/controller/gamecontrollerintegration.cpp
    src/game/controller/gamecontrollerintegration.h
    src/game/debug/console.cpp
    src/game/debug/console.h
    src/game/debug/debugdraw.cpp
    src/game/debug/debugdraw.h
    src/game/debug/debugdrawstates.cpp
    src/game/debug/debugdrawstates.h
    src/game/debug/drawcallcounter.cpp
    src/game/debug/drawcallcounter.h
    src/game/debug/logui.cpp
    src/game/debug/logui.h
    src/game/debug/settingsui.cpp
    src/game/debug/settingsui.h
    src/game/debug/mechanismsample.h
    src/game/debug/playerwatch.cpp
    src/game/debug/playerwatch.h
    src/game/debug/mechanismschemawriter.cpp
    src/game/debug/mechanismschemawriter.h
    src/game/debug/profilingui.cpp
    src/game/debug/profilingui.h
    src/game/debug/rendersectiontimer.h
    src/game/effects/boomeffect.cpp
    src/game/effects/boomeffect.h
    src/game/effects/boomeffectenvelope.cpp
    src/game/effects/boomeffectenvelope.h
    src/game/effects/boomeffectenveloperandom.cpp
    src/game/effects/boomeffectenveloperandom.h
    src/game/effects/boomeffectenvelopesine.cpp
    src/game/effects/boomeffectenvelopesine.h
    src/game/effects/boomsettings.cpp
    src/game/effects/boomsettings.h
    src/game/effects/fadetransitioneffect.cpp
    src/game/effects/fadetransitioneffect.h
    src/game/effects/lightsystem.cpp
    src/game/effects/lightsystem.h
    src/game/effects/screenflash.cpp
    src/game/effects/screenflash.h
    src/game/effects/screenswaptransition.cpp
    src/game/effects/screenswaptransition.h
    src/game/effects/screentransition.cpp
    src/game/effects/risingbubbles.cpp
    src/game/effects/risingbubbles.h
    src/game/effects/screentransition.h
    src/game/effects/screentransitioneffect.cpp
    src/game/effects/screentransitioneffect.h
    src/game/effects/spawneffect.cpp
    src/game/effects/spawneffect.h
    src/game/effects/texturecollapse.cpp
    src/game/effects/texturecollapse.h
    src/game/effects/waterbubbles.cpp
    src/game/effects/waterbubbles.h
    src/game/effects/waterdisturbances.cpp
    src/game/effects/waterdisturbances.h
    src/game/effects/waterripples.cpp
    src/game/effects/waterripples.h
    src/game/effects/waterwhirls.cpp
    src/game/effects/waterwhirls.h
    src/game/event/eventdistributor.cpp
    src/game/event/eventdistributor.h
    src/game/game.cpp
    src/game/game.h
    src/game/gametitle.h
    src/game/splashscreen.cpp
    src/game/splashscreen.h
    src/game/image/layerdata.cpp
    src/game/image/layerdata.h
    src/game/ingamemenu/ingamemenu.cpp
    src/game/ingamemenu/ingamemenu.h
    src/game/ingamemenu/ingamemenuarchives.cpp
    src/game/ingamemenu/ingamemenuarchives.h
    src/game/ingamemenu/ingamemenuaudio.cpp
    src/game/ingamemenu/ingamemenuaudio.h
    src/game/ingamemenu/ingamemenulabels.cpp
    src/game/ingamemenu/ingamemenulabels.h
    src/game/ingamemenu/ingamemenuinventory.cpp
    src/game/ingamemenu/ingamemenuinventory.h
    src/game/ingamemenu/ingamemenumap.cpp
    src/game/ingamemenu/ingamemenumap.h
    src/game/ingamemenu/ingamemenupage.cpp
    src/game/ingamemenu/ingamemenupage.h
    src/game/ingamemenu/menuconfig.cpp
    src/game/ingamemenu/menuconfig.h
    src/game/io/eventserializer.cpp
    src/game/io/eventserializer.h
    src/game/io/gamedeserializedata.cpp
    src/game/io/gamedeserializedata.h
    src/game/io/lazytexture.cpp
    src/game/io/lazytexture.h
    src/game/io/meshtools.cpp
    src/game/io/meshtools.h
    src/game/io/preloader.cpp
    src/game/io/preloader.h
    src/game/io/texturepool.h
    src/game/layers/ambientocclusion.cpp
    src/game/layers/ambientocclusion.h
    src/game/layers/bitmapfont.cpp
    src/game/layers/bitmapfont.h
    src/game/layers/controlleroverlay.cpp
    src/game/layers/controlleroverlay.h
    src/game/layers/infolayer.cpp
    src/game/layers/infolayer.h
    src/game/layers/parallaxlayer.cpp
    src/game/layers/parallaxlayer.h
    src/game/layers/parallaxsettings.cpp
    src/game/layers/parallaxsettings.h
    src/game/layers/rainoverlay.cpp
    src/game/layers/rainoverlay.h
    src/game/layers/thunderstormoverlay.cpp
    src/game/layers/thunderstormoverlay.h
    src/game/layers/weatheroverlay.cpp
    src/game/layers/weatheroverlay.h
    src/game/level/atmosphere.cpp
    src/game/level/atmosphere.h
    src/game/level/watervolume.cpp
    src/game/level/watervolume.h
    src/game/level/blendmodedeserializer.cpp
    src/game/level/blendmodedeserializer.h
    src/game/level/chunk.cpp
    src/game/level/chunk.h
    src/game/level/enemydescription.cpp
    src/game/level/enemydescription.h
    src/game/level/fixturenode.cpp
    src/game/level/fixturenode.h
    src/game/level/gamemechanismregistry.cpp
    src/game/level/gamemechanismregistry.h
    src/game/level/gamenode.cpp
    src/game/level/gamenode.h
    src/game/level/hitbox.cpp
    src/game/level/hitbox.h
    src/game/level/level.cpp
    src/game/level/level.h
    src/game/level/levelinterface.h
    src/game/level/levelmap.cpp
    src/game/level/levelmap.h
    src/game/level/levelregistry.cpp
    src/game/level/levelregistry.h
    src/game/level/leveldescription.cpp
    src/game/level/leveldescription.h
    src/game/level/levelfiles.cpp
    src/game/level/levelfiles.h
    src/game/level/levels.cpp
    src/game/level/levels.h
    src/game/level/leveltransitionhandler.cpp
    src/game/level/leveltransitionhandler.h
    src/game/level/levelscript.cpp
    src/game/level/levelscript.h
    src/game/level/levelscriptcallbacks.cpp
    src/game/level/levelscriptcallbacks.h
    src/game/level/luaconstants.h
    src/game/level/luainterface.cpp
    src/game/level/luainterface.h
    src/game/level/luanodecallbacks.cpp
    src/game/level/luanodecallbacks.h
    src/game/level/luanode.cpp
    src/game/level/luanode.h
    src/game/level/parsedata.cpp
    src/game/level/parsedata.h
    src/game/level/room.cpp
    src/game/level/room.h
    src/game/level/roomupdater.cpp
    src/game/level/roomupdater.h
    src/game/level/scriptproperty.cpp
    src/game/level/scriptproperty.h
    src/game/level/stenciltilemap.cpp
    src/game/level/stenciltilemap.h
    src/game/level/tilemap.cpp
    src/game/level/tilemap.h
    src/game/level/tilemapfactory.cpp
    src/game/level/tilemapfactory.h
    src/game/level/tmxenemy.cpp
    src/game/level/tmxenemy.h
    src/game/mechanisms/blockingrect.cpp
    src/game/mechanisms/blockingrect.h
    src/game/mechanisms/bouncer.cpp
    src/game/mechanisms/bouncer.h
    src/game/mechanisms/bouncerwrapper.cpp
    src/game/mechanisms/bouncerwrapper.h
    src/game/mechanisms/boxcollider.cpp
    src/game/mechanisms/boxcollider.h
    src/game/mechanisms/bubblecube.cpp
    src/game/mechanisms/bubblecube.h
    src/game/mechanisms/buttonrect.cpp
    src/game/mechanisms/buttonrect.h
    src/game/mechanisms/checkpoint.cpp
    src/game/mechanisms/checkpoint.h
    src/game/mechanisms/collapsingplatform.cpp
    src/game/mechanisms/collapsingplatform.h
    src/game/mechanisms/controllerhelp.cpp
    src/game/mechanisms/controllerhelp.h
    src/game/mechanisms/controllerkeymap.cpp
    src/game/mechanisms/controllerkeymap.h
    src/game/mechanisms/conveyorbelt.cpp
    src/game/mechanisms/conveyorbelt.h
    src/game/mechanisms/crusher.cpp
    src/game/mechanisms/crusher.h
    src/game/mechanisms/damagerect.cpp
    src/game/mechanisms/damagerect.h
    src/game/mechanisms/deathblock.cpp
    src/game/mechanisms/deathblock.h
    src/game/mechanisms/destructibleblockingrect.cpp
    src/game/mechanisms/destructibleblockingrect.h
    src/game/mechanisms/dialogue.cpp
    src/game/mechanisms/dialogue.h
    src/game/mechanisms/door.cpp
    src/game/mechanisms/door.h
    src/game/mechanisms/dust.cpp
    src/game/mechanisms/dust.h
    src/game/mechanisms/enemywall.cpp
    src/game/mechanisms/enemywall.h
    src/game/mechanisms/extra.cpp
    src/game/mechanisms/extra.h
    src/game/mechanisms/extrawrapper.cpp
    src/game/mechanisms/extrawrapper.h
    src/game/mechanisms/fan.cpp
    src/game/mechanisms/fan.h
    src/game/mechanisms/footstepsurface.cpp
    src/game/mechanisms/footstepsurface.h
    src/game/mechanisms/fireflies.cpp
    src/game/mechanisms/fireflies.h
    src/game/mechanisms/flowfieldtexturechangeevent.cpp
    src/game/mechanisms/flowfieldtexturechangeevent.h
    src/game/mechanisms/gamemechanism.cpp
    src/game/mechanisms/gamemechanism.h
    src/game/mechanisms/gamemechanismdeserializer.cpp
    src/game/mechanisms/gamemechanismdeserializer.h
    src/game/mechanisms/gamemechanismdeserializerconstants.h
    src/game/mechanisms/gamemechanismdeserializerregistry.cpp
    src/game/mechanisms/gamemechanismdeserializerregistry.h
    src/game/mechanisms/gamemechanismschema.h
    src/game/mechanisms/gamemechanismobserver.cpp
    src/game/mechanisms/gamemechanismobserver.h
    src/game/mechanisms/gateway.cpp
    src/game/mechanisms/gateway.h
    src/game/mechanisms/imagelayer.cpp
    src/game/mechanisms/imagelayer.h
    src/game/mechanisms/infooverlay.cpp
    src/game/mechanisms/infooverlay.h
    src/game/mechanisms/interactionhelp.cpp
    src/game/mechanisms/interactionhelp.h
    src/game/mechanisms/interactioninterface.h
    src/game/mechanisms/laser.cpp
    src/game/mechanisms/laser.h
    src/game/mechanisms/leveltransition.cpp
    src/game/mechanisms/leveltransition.h
    src/game/mechanisms/lever.cpp
    src/game/mechanisms/lever.h
    src/game/mechanisms/mechanismcondition.cpp
    src/game/mechanisms/mechanismcondition.h
    src/game/mechanisms/moveablebox.cpp
    src/game/mechanisms/moveablebox.h
    src/game/mechanisms/movingplatform.cpp
    src/game/mechanisms/movingplatform.h
    src/game/mechanisms/onoffblock.cpp
    src/game/mechanisms/onoffblock.h
    src/game/mechanisms/portal.cpp
    src/game/mechanisms/portal.h
    src/game/mechanisms/reflection.cpp
    src/game/mechanisms/reflection.h
    src/game/mechanisms/reflectionglass.cpp
    src/game/mechanisms/reflectionglass.h
    src/game/mechanisms/reflectionpuddle.cpp
    src/game/mechanisms/reflectionpuddle.h
    src/game/mechanisms/ringshaderlayer.cpp
    src/game/mechanisms/ringshaderlayer.h
    src/game/mechanisms/grabrope.cpp
    src/game/mechanisms/grabrope.h
    src/game/mechanisms/grabropewrapper.cpp
    src/game/mechanisms/grabropewrapper.h
    src/game/mechanisms/rope.cpp
    src/game/mechanisms/rope.h
    src/game/mechanisms/ropewithlight.cpp
    src/game/mechanisms/ropewithlight.h
    src/game/mechanisms/rotatingblade.cpp
    src/game/mechanisms/rotatingblade.h
    src/game/mechanisms/sensorrect.cpp
    src/game/mechanisms/sensorrect.h
    src/game/mechanisms/shaderlayer.cpp
    src/game/mechanisms/shaderlayer.h
    src/game/mechanisms/skillgate.cpp
    src/game/mechanisms/skillgate.h
    src/game/mechanisms/smokeeffect.cpp
    src/game/mechanisms/soundemitter.cpp
    src/game/mechanisms/soundemitter.h
    src/game/mechanisms/spikeball.cpp
    src/game/mechanisms/spikeball.h
    src/game/mechanisms/spikeblock.cpp
    src/game/mechanisms/spikeblock.h
    src/game/mechanisms/spikes.cpp
    src/game/mechanisms/spikes.h
    src/game/mechanisms/staticlight.cpp
    src/game/mechanisms/staticlight.h
    src/game/mechanisms/textlayer.cpp
    src/game/mechanisms/textlayer.h
    src/game/mechanisms/treasurechest.cpp
    src/game/mechanisms/treasurechest.h
    src/game/mechanisms/waterdamage.cpp
    src/game/mechanisms/waterdamage.h
    src/game/mechanisms/waterpool.cpp
    src/game/mechanisms/waterpool.h
    src/game/mechanisms/watervalve.cpp
    src/game/mechanisms/watervalve.h
    src/game/mechanisms/waterdrip.cpp
    src/game/mechanisms/waterdrip.h
    src/game/mechanisms/watersurface.cpp
    src/game/mechanisms/watersurface.h
    src/game/mechanisms/weather.cpp
    src/game/mechanisms/weather.h
    src/game/mechanisms/wind.cpp
    src/game/mechanisms/wind.h
    src/game/mechanisms/zoomrect.cpp
    src/game/mechanisms/zoomrect.h
    src/game/physics/chainshapeanalyzer.cpp
    src/game/physics/chainshapeanalyzer.h
    src/game/physics/gamecontactlistener.cpp
    src/game/physics/gamecontactlistener.h
    src/game/physics/landingsurfaces.cpp
    src/game/physics/landingsurfaces.h
    src/game/physics/onewaywall.cpp
    src/game/physics/onewaywall.h
    src/game/physics/physics.cpp
    src/game/physics/physics.h
    src/game/physics/fixedtimestep.cpp
    src/game/physics/fixedtimestep.h
    src/game/physics/renderinterpolation.cpp
    src/game/physics/renderinterpolation.h
    src/game/physics/physicsconfiguration.cpp
    src/game/physics/physicsconfiguration.h
    src/game/physics/physicsconfigurationui.cpp
    src/game/physics/physicsconfigurationui.h
    src/game/physics/squaremarcher.cpp
    src/game/physics/squaremarcher.h
    src/game/physics/worldquery.cpp
    src/game/physics/worldquery.h
    src/game/player/extratable.cpp
    src/game/player/extratable.h
    src/game/player/health.cpp
    src/game/player/health.h
    src/game/player/achievements.cpp
    src/game/player/achievements.h
    src/game/player/inventory.cpp
    src/game/player/inventory.h
    src/game/player/inventoryconfig.cpp
    src/game/player/inventoryconfig.h
    src/game/player/inventorybasedcontrols.cpp
    src/game/player/inventorybasedcontrols.h
    src/game/player/inventoryitemdescriptionreader.cpp
    src/game/player/inventoryitemdescriptionreader.h
    src/game/player/itemsystem.cpp
    src/game/player/itemsystem.h
    src/game/player/player.cpp
    src/game/player/player.h
    src/game/player/playerfirefly.cpp
    src/game/player/playerfirefly.h
    src/game/player/playerinterface.h
    src/game/player/playerfootfalls.cpp
    src/game/player/playerfootfalls.h
    src/game/player/playerregistry.cpp
    src/game/player/playerregistry.h
    src/game/player/playeranimation.cpp
    src/game/player/playeranimation.h
    src/game/player/playerattack.cpp
    src/game/player/playerattack.h
    src/game/player/playerattackdash.cpp
    src/game/player/playerattackdash.h
    src/game/player/playeraudio.cpp
    src/game/player/playeraudio.h
    src/game/player/playerbelt.cpp
    src/game/player/playerbelt.h
    src/game/player/playerbend.h
    src/game/player/playerclimb.cpp
    src/game/player/playerclimb.h
    src/game/player/playercontrols.cpp
    src/game/player/playercontrols.h
    src/game/player/playercontrolstate.cpp
    src/game/player/playercontrolstate.h
    src/game/player/playerdash.cpp
    src/game/player/playerdash.h
    src/game/player/playereyepositions.cpp
    src/game/player/playereyepositions.h
    src/game/player/playerfootsteps.cpp
    src/game/player/playerfootsteps.h
    src/game/player/playerinfo.cpp
    src/game/player/playerinfo.h
    src/game/player/playerinput.cpp
    src/game/player/playerinput.h
    src/game/player/playerjump.cpp
    src/game/player/playerjump.h
    src/game/player/playerjumptrace.h
    src/game/player/playerplatform.cpp
    src/game/player/playerplatform.h
    src/game/player/playerspeed.h
    src/game/player/playerstats.cpp
    src/game/player/playerstats.h
    src/game/player/playerstencil.cpp
    src/game/player/playerstencil.h
    src/game/player/playerutils.cpp
    src/game/player/playerutils.h
    src/game/player/playerdive.cpp
    src/game/player/playerdive.h
    src/game/player/skill.cpp
    src/game/player/skill.h
    src/game/player/treasures.cpp
    src/game/player/treasures.h
    src/game/player/timerlock.cpp
    src/game/player/timerlock.h
    src/game/player/weaponsystem.cpp
    src/game/player/weaponsystem.h
    src/game/rendering/postprocessingpass.cpp
    src/game/rendering/postprocessingpass.h
    src/game/rendering/reflectionpicture.cpp
    src/game/rendering/reflectionpicture.h
    src/game/rendering/rendertargets.cpp
    src/game/rendering/rendertargets.h
    src/game/scenes/forestscene.cpp
    src/game/scenes/forestscene.h
    src/game/sfx/gameaudio.cpp
    src/game/sfx/gameaudio.h
    src/game/shaders/atmosphereshader.cpp
    src/game/shaders/atmosphereshader.h
    src/game/shaders/blurshader.cpp
    src/game/shaders/blurshader.h
    src/game/shaders/deathshader.cpp
    src/game/shaders/deathshader.h
    src/game/shaders/gammashader.cpp
    src/game/shaders/gammashader.h
    src/game/shaders/postprocessing.cpp
    src/game/shaders/postprocessing.h
    src/game/mechanisms/postprocessingmechanism.cpp
    src/game/mechanisms/postprocessingmechanism.h
    src/game/demo/demomode.cpp
    src/game/demo/demomode.h
    src/game/state/displaymode.cpp
    src/game/state/displaymode.h
    src/game/state/gamestate.cpp
    src/game/state/gamestate.h
    src/game/state/savestate.cpp
    src/game/state/savestate.h
    src/game/state/progressionstate.h
    src/game/tests/test.cpp
    src/game/tests/test.h
    src/game/ui/menulabel.cpp
    src/game/ui/menulabel.h
    src/game/ui/messagebox.cpp
    src/game/ui/messagebox.h
    src/game/ui/richtextparser.cpp
    src/game/ui/richtextparser.h
    src/game/weapons/arrow.cpp
    src/game/weapons/arrow.h
    src/game/player/keyclaim.cpp
    src/game/player/keyclaim.h
    src/game/player/playerharpoon.cpp
    src/game/player/playerharpoon.h
    src/game/player/playerropehold.cpp
    src/game/player/playerropehold.h
    src/game/player/playerrope.cpp
    src/game/player/playerrope.h
    src/game/player/playerropegrip.cpp
    src/game/player/playerropegrip.h
    src/game/weapons/bow.cpp
    src/game/weapons/harpoon.cpp
    src/game/weapons/harpoon.h
    src/game/weapons/bow.h
    src/game/weapons/gun.cpp
    src/game/weapons/gun.h
    src/game/weapons/playersword.cpp
    src/game/weapons/playersword.h
    src/game/weapons/homingprojectile.cpp
    src/game/weapons/homingprojectile.h
    src/game/weapons/projectile.cpp
    src/game/weapons/projectile.h
    src/game/weapons/projectilehitanimation.cpp
    src/game/weapons/projectilehitanimation.h
    src/game/weapons/projectilehitaudio.cpp
    src/game/weapons/projectilehitaudio.h
    src/game/weapons/weapon.cpp
    src/game/weapons/weapon.h
    src/game/weapons/weaponfactory.cpp
    src/game/weapons/weaponfactory.h
    src/game/weapons/weaponproperties.cpp
    src/game/weapons/weaponproperties.h
    src/game/items/item.cpp
    src/game/items/item.h
    src/game/items/itemfactory.cpp
    src/game/items/itemfactory.h
    src/game/items/itemheadtorch.cpp
    src/game/items/itemheadtorch.h
    src/game/items/itemplayerfirefly.cpp
    src/game/items/itemplayerfirefly.h
    src/menus/menu.cpp
    src/menus/menutransitions.cpp
    src/menus/menutransitions.h
    src/menus/menu.h
    src/menus/menuaudio.cpp
    src/menus/menuaudio.h
    src/menus/menupointer.cpp
    src/menus/menupointer.h
    src/menus/menupointerarea.h
    src/menus/menupointerinput.cpp
    src/menus/menupointerinput.h
    src/menus/menuscreen.cpp
    src/menus/menuscreen.h
    src/menus/menuscreenachievements.cpp
    src/menus/menuscreenachievements.h
    src/menus/menuscreenaudio.cpp
    src/menus/menuscreenaudio.h
    src/menus/menuscreencontrols.cpp
    src/menus/menuscreencontrols.h
    src/menus/menuscreencredits.cpp
    src/menus/menuscreencredits.h
    src/menus/menuscreenfileselect.cpp
    src/menus/menuscreenfileselect.h
    src/menus/menuscreengame.cpp
    src/menus/menuscreengame.h
    src/menus/menuscreenmain.cpp
    src/menus/menuscreenmain.h
    src/menus/menuscreennameselect.cpp
    src/menus/menuscreennameselect.h
    src/menus/menuscreenoptions.cpp
    src/menus/menuscreenoptions.h
    src/menus/menuscreenpause.cpp
    src/menus/menuscreenpause.h
    src/menus/menuscreenvideo.cpp
    src/menus/menuscreenvideo.h
    src/main.cpp
    src/windows/deceptus_resource.rc
    src/opengl/gl_current.h
    src/opengl/glew.h
    src/opengl/glslprogram.cpp
    src/opengl/glslprogram.h
    src/opengl/glutils.cpp
    src/opengl/glutils.h
    src/opengl/shaderpool.cpp
    src/opengl/shaderpool.h
    src/opengl/interfaces/drawable.cpp
    src/opengl/interfaces/drawable.h
    src/opengl/interfaces/transformable.cpp
    src/opengl/interfaces/transformable.h
    src/opengl/render3d/camera3d.cpp
    src/opengl/render3d/camera3d.h
    src/opengl/render3d/menubackgroundscene.cpp
    src/opengl/render3d/menubackgroundscene.h
    src/opengl/render3d/object3d.cpp
    src/opengl/render3d/object3d.h
    src/opengl/render3d/texturedobject.cpp
    src/opengl/render3d/texturedobject.h
    src/opengl/vbos/vbomesh.cpp
    src/opengl/vbos/vbomesh.h)

set(THIRD_PARTY_FILES
    thirdparty/box2d/include/box2d/b2_api.h
    thirdparty/box2d/include/box2d/b2_block_allocator.h
    thirdparty/box2d/include/box2d/b2_body.h
    thirdparty/box2d/include/box2d/b2_broad_phase.h
    thirdparty/box2d/include/box2d/b2_chain_shape.h
    thirdparty/box2d/include/box2d/b2_circle_shape.h
    thirdparty/box2d/include/box2d/b2_collision.h
    thirdparty/box2d/include/box2d/b2_common.h
    thirdparty/box2d/include/box2d/b2_contact.h
    thirdparty/box2d/include/box2d/b2_contact_manager.h
    thirdparty/box2d/include/box2d/b2_distance.h
    thirdparty/box2d/include/box2d/b2_distance_joint.h
    thirdparty/box2d/include/box2d/b2_draw.h
    thirdparty/box2d/include/box2d/b2_dynamic_tree.h
    thirdparty/box2d/include/box2d/b2_edge_shape.h
    thirdparty/box2d/include/box2d/b2_fixture.h
    thirdparty/box2d/include/box2d/b2_friction_joint.h
    thirdparty/box2d/include/box2d/b2_gear_joint.h
    thirdparty/box2d/include/box2d/b2_growable_stack.h
    thirdparty/box2d/include/box2d/b2_joint.h
    thirdparty/box2d/include/box2d/b2_math.h
    thirdparty/box2d/include/box2d/b2_motor_joint.h
    thirdparty/box2d/include/box2d/b2_mouse_joint.h
    thirdparty/box2d/include/box2d/b2_polygon_shape.h
    thirdparty/box2d/include/box2d/b2_prismatic_joint.h
    thirdparty/box2d/include/box2d/b2_pulley_joint.h
    thirdparty/box2d/include/box2d/b2_revolute_joint.h
    thirdparty/box2d/include/box2d/b2_rope.h
    thirdparty/box2d/include/box2d/b2_settings.h
    thirdparty/box2d/include/box2d/b2_shape.h
    thirdparty/box2d/include/box2d/b2_stack_allocator.h
    thirdparty/box2d/include/box2d/b2_time_of_impact.h
    thirdparty/box2d/include/box2d/b2_time_step.h
    thirdparty/box2d/include/box2d/b2_timer.h
    thirdparty/box2d/include/box2d/b2_types.h
    thirdparty/box2d/include/box2d/b2_weld_joint.h
    thirdparty/box2d/include/box2d/b2_wheel_joint.h
    thirdparty/box2d/include/box2d/b2_world.h
    thirdparty/box2d/include/box2d/b2_world_callbacks.h
    thirdparty/box2d/include/box2d/box2d.h
    thirdparty/box2d/src/collision/b2_broad_phase.cpp
    thirdparty/box2d/src/collision/b2_chain_shape.cpp
    thirdparty/box2d/src/collision/b2_circle_shape.cpp
    thirdparty/box2d/src/collision/b2_collide_circle.cpp
    thirdparty/box2d/src/collision/b2_collide_edge.cpp
    thirdparty/box2d/src/collision/b2_collide_polygon.cpp
    thirdparty/box2d/src/collision/b2_collision.cpp
    thirdparty/box2d/src/collision/b2_distance.cpp
    thirdparty/box2d/src/collision/b2_dynamic_tree.cpp
    thirdparty/box2d/src/collision/b2_edge_shape.cpp
    thirdparty/box2d/src/collision/b2_polygon_shape.cpp
    thirdparty/box2d/src/collision/b2_time_of_impact.cpp
    thirdparty/box2d/src/common/b2_block_allocator.cpp
    thirdparty/box2d/src/common/b2_draw.cpp
    thirdparty/box2d/src/common/b2_math.cpp
    thirdparty/box2d/src/common/b2_settings.cpp
    thirdparty/box2d/src/common/b2_stack_allocator.cpp
    thirdparty/box2d/src/common/b2_timer.cpp
    thirdparty/box2d/src/dynamics/b2_body.cpp
    thirdparty/box2d/src/dynamics/b2_chain_circle_contact.cpp
    thirdparty/box2d/src/dynamics/b2_chain_circle_contact.h
    thirdparty/box2d/src/dynamics/b2_chain_polygon_contact.cpp
    thirdparty/box2d/src/dynamics/b2_chain_polygon_contact.h
    thirdparty/box2d/src/dynamics/b2_circle_contact.cpp
    thirdparty/box2d/src/dynamics/b2_circle_contact.h
    thirdparty/box2d/src/dynamics/b2_contact.cpp
    thirdparty/box2d/src/dynamics/b2_contact_manager.cpp
    thirdparty/box2d/src/dynamics/b2_contact_solver.cpp
    thirdparty/box2d/src/dynamics/b2_contact_solver.h
    thirdparty/box2d/src/dynamics/b2_distance_joint.cpp
    thirdparty/box2d/src/dynamics/b2_edge_circle_contact.cpp
    thirdparty/box2d/src/dynamics/b2_edge_circle_contact.h
    thirdparty/box2d/src/dynamics/b2_edge_polygon_contact.cpp
    thirdparty/box2d/src/dynamics/b2_edge_polygon_contact.h
    thirdparty/box2d/src/dynamics/b2_fixture.cpp
    thirdparty/box2d/src/dynamics/b2_friction_joint.cpp
    thirdparty/box2d/src/dynamics/b2_gear_joint.cpp
    thirdparty/box2d/src/dynamics/b2_island.cpp
    thirdparty/box2d/src/dynamics/b2_island.h
    thirdparty/box2d/src/dynamics/b2_joint.cpp
    thirdparty/box2d/src/dynamics/b2_motor_joint.cpp
    thirdparty/box2d/src/dynamics/b2_mouse_joint.cpp
    thirdparty/box2d/src/dynamics/b2_polygon_circle_contact.cpp
    thirdparty/box2d/src/dynamics/b2_polygon_circle_contact.h
    thirdparty/box2d/src/dynamics/b2_polygon_contact.cpp
    thirdparty/box2d/src/dynamics/b2_polygon_contact.h
    thirdparty/box2d/src/dynamics/b2_prismatic_joint.cpp
    thirdparty/box2d/src/dynamics/b2_pulley_joint.cpp
    thirdparty/box2d/src/dynamics/b2_revolute_joint.cpp
    thirdparty/box2d/src/dynamics/b2_weld_joint.cpp
    thirdparty/box2d/src/dynamics/b2_wheel_joint.cpp
    thirdparty/box2d/src/dynamics/b2_world.cpp
    thirdparty/box2d/src/dynamics/b2_world_callbacks.cpp
    thirdparty/box2d/src/rope/b2_rope.cpp
    thirdparty/imgui/imconfig-SFML.h
    thirdparty/imgui/imconfig.h
    thirdparty/imgui/imgui-SFML.cpp
    thirdparty/imgui/imgui-SFML.h
    thirdparty/imgui/imgui-SFML_export.h
    thirdparty/imgui/imgui.cpp
    thirdparty/imgui/imgui.h
    thirdparty/imgui/imgui_draw.cpp
    thirdparty/imgui/imgui_internal.h
    thirdparty/imgui/imgui_tables.cpp
    thirdparty/imgui/imgui_widgets.cpp
    thirdparty/imgui/imstb_rectpack.h
    thirdparty/imgui/imstb_textedit.h
    thirdparty/imgui/imstb_truetype.h
    thirdparty/json/json.hpp
    thirdparty/tinyxml2/tinyxml2.cpp
    thirdparty/tinyxml2/tinyxml2.h)

if(EMSCRIPTEN)
    list(REMOVE_ITEM GAME_FILES src/windows/deceptus_resource.rc)
endif()

if(NINTENDO_SWITCH)
    list(REMOVE_ITEM GAME_FILES src/windows/deceptus_resource.rc)

    # The debug UI is already compiled out on VRSFML targets, so nothing references ImGui here;
    # dropping its sources keeps them out of the .nro entirely.
    list(FILTER GAME_FILES EXCLUDE REGEX "thirdparty/imgui/.*\\.cpp$")
endif()

add_executable(
    deceptus
    ${GAME_FILES}
    data/scripts/enemies/archer.lua
    data/scripts/enemies/arrowtrap.lua
    data/scripts/enemies/arrowtrap_2.lua
    data/scripts/enemies/bat_2.lua
    data/scripts/enemies/bat_guard.lua
    data/scripts/enemies/bat_oneway.lua
    data/scripts/enemies/bat_patrol.lua
    data/scripts/enemies/blob_2.lua
    data/scripts/enemies/bonefish.lua
    data/scripts/enemies/cannon_2.lua
    data/scripts/enemies/constants.lua
    data/scripts/enemies/critter.lua
    data/scripts/enemies/deprecated_bat.lua
    data/scripts/enemies/deprecated_blob.lua
    data/scripts/enemies/deprecated_cannon.lua
    data/scripts/enemies/deprecated_dumb.lua
    data/scripts/enemies/deprecated_endboss_1.lua
    data/scripts/enemies/deprecated_klonk.lua
    data/scripts/enemies/deprecated_skeleton.lua
    data/scripts/enemies/frog.lua
    data/scripts/enemies/ghost.lua
    data/scripts/enemies/helpers.lua
    data/scripts/enemies/interpolation.lua
    data/scripts/enemies/klonk_2.lua
    data/scripts/enemies/landmine.lua
    data/scripts/enemies/minik_bomber.lua
    data/scripts/enemies/nukumaru.lua
    data/scripts/enemies/orb.lua
    data/scripts/enemies/rat.lua
    data/scripts/enemies/shadow_monk.lua
    data/scripts/enemies/spiky.lua
    data/scripts/enemies/state_machine.lua
    data/scripts/enemies/vector2.lua
    data/scripts/enemies/vectorial2.lua
    data/scripts/enemies/watermine.lua
    data/shaders/blur.frag
    data/shaders/brightness.frag
    data/shaders/death.frag
    data/shaders/death.vert
    data/shaders/flash.frag
    data/shaders/light.frag
    data/shaders/pixelate.frag
    data/shaders/raycast.frag
    data/shaders/raycast.vert
    data/shaders/water.frag
    data/shaders/waterfall.frag
    data/shaders/waterfall.vert
    data/shaders/wave.vert
    data/config/game.json
    doc/level_design/advanced_topics.md
    doc/level_design/designing_a_level.md
    doc/level_design/enemies.md
    doc/level_design/mechanisms.md
    doc/level_design/visual_effects.md
    doc/lua_interface/readme.md)

target_sources(deceptus PRIVATE ${THIRD_PARTY_FILES})

# set up third party libraries
#
# release builds keep their debug info, or a crash dump is just a list of raw offsets. this sits
# ahead of the dependencies so sfml's frames get line numbers too, which is usually where the
# interesting ones are. /Zi does not affect optimisation. windows only, the other targets bring
# their own toolchains
if(MSVC)
    string(APPEND CMAKE_C_FLAGS_RELEASE " /Zi /FS")
    string(APPEND CMAKE_CXX_FLAGS_RELEASE " /Zi /FS")
    string(APPEND CMAKE_EXE_LINKER_FLAGS_RELEASE " /DEBUG")
    string(APPEND CMAKE_SHARED_LINKER_FLAGS_RELEASE " /DEBUG")
endif()

include(FetchContent)

# SFML configuration
set(SFML_BUILD_AUDIO
    ON
    CACHE BOOL "" FORCE)
set(SFML_BUILD_GRAPHICS
    ON
    CACHE BOOL "" FORCE)
set(SFML_BUILD_WINDOW
    ON
    CACHE BOOL "" FORCE)
set(SFML_BUILD_SYSTEM
    ON
    CACHE BOOL "" FORCE)
set(SFML_BUILD_NETWORK
    ON
    CACHE BOOL "" FORCE)

# Applies a patch to a fetched dependency, following the same rule as the inline blocks below: only
# skip if a reverse-apply confirms it is already applied, otherwise fail loudly rather than silently
# building unpatched sources.
function(deceptus_apply_patch patch_file source_dir label)
    execute_process(
        COMMAND git apply --check ${patch_file}
        WORKING_DIRECTORY ${source_dir}
        RESULT_VARIABLE forward_check
        OUTPUT_QUIET ERROR_QUIET)
    if(forward_check EQUAL 0)
        execute_process(
            COMMAND git apply ${patch_file}
            WORKING_DIRECTORY ${source_dir}
            RESULT_VARIABLE apply_result)
        if(NOT apply_result EQUAL 0)
            message(FATAL_ERROR "Failed to apply ${patch_file}")
        endif()
        message(STATUS "Applied ${patch_file} to ${label}")
    else()
        execute_process(
            COMMAND git apply --reverse --check ${patch_file}
            WORKING_DIRECTORY ${source_dir}
            RESULT_VARIABLE reverse_check
            OUTPUT_QUIET ERROR_QUIET)
        if(reverse_check EQUAL 0)
            message(STATUS "${patch_file} already applied to ${label}, skipping")
        else()
            message(
                FATAL_ERROR
                    "${patch_file} does not apply to the fetched ${label} source and is not already applied - fix the patch"
            )
        endif()
    endif()
endfunction()

# DEVELOPMENT_MODE carries the whole diagnostic apparatus: the profiling ui, the per mechanism
# timers, the draw call counters, the render section timers, and on the console a log write to the
# sd card every five seconds. All of it is useful while measuring and all of it is overhead in a
# build meant to run fast, so it can be switched off without touching the sources. The console and
# the web build ship without it: neither has a window to show the profiling ui in, and on the switch
# every report is a write to the sd card. Both can still be built with it by passing
# -DDECEPTUS_DEVELOPMENT_MODE=ON, which is what a profiling run does.
#
# Declared here, ahead of the dependency fetches below, because the desktop target's SDL3 link mode
# (see the SDL_SHARED/SDL_STATIC block further down) also depends on it.
if(EMSCRIPTEN OR NINTENDO_SWITCH)
    option(DECEPTUS_DEVELOPMENT_MODE "build with the profiling and debug instrumentation" OFF)
else()
    option(DECEPTUS_DEVELOPMENT_MODE "build with the profiling and debug instrumentation" ON)
endif()

# MENU_MOUSE_SUPPORT lets the mouse point at and click menu entries and message box buttons. The
# Switch has no mouse, so it is always off there; everywhere else it can be switched off with
# -DMENU_MOUSE_SUPPORT=OFF.
if(NINTENDO_SWITCH)
    set(MENU_MOUSE_SUPPORT OFF)
else()
    option(MENU_MOUSE_SUPPORT "let the mouse point at and click menu entries and message box buttons" ON)
endif()

# MENU_TOUCH_SUPPORT lets a tap on a touchscreen act as a left click on menu entries and message box
# buttons. It is on for the Switch, whose handheld screen reports touches. Elsewhere it stays off by
# default: the Steam Deck and desktop systems already turn taps into mouse clicks, and with both on a
# tap would count twice.
if(NINTENDO_SWITCH)
    option(MENU_TOUCH_SUPPORT "let a tap point at and click menu entries and message box buttons" ON)
else()
    option(MENU_TOUCH_SUPPORT "let a tap point at and click menu entries and message box buttons" OFF)
endif()

# fetch dependencies
if(NINTENDO_SWITCH)
    # Switch homebrew target: VRSFML again, because vanilla SFML 3 renders through the
    # fixed-function pipeline and switch-mesa exposes core profile only. See "Platform traps" in
    # doc/switch_build.md.
    set(SFML_BUILD_NETWORK
        OFF
        CACHE BOOL "" FORCE)
    set(SFML_USE_STATIC_STD_LIBS
        OFF
        CACHE BOOL "" FORCE)
    set(SFML_BUILD_SHARED_LIBS
        OFF
        CACHE BOOL "" FORCE)

    # VRSFML prints a stack trace after every error it logs, through libbacktrace. That hangs the
    # Switch: libbacktrace is asked to locate the running executable itself (backtrace_create_state
    # with a null filename), which has no meaning for an NRO, and the call never returns. The
    # symptom is brutal to read -- the game freezes for good immediately after an unrelated error
    # message, with the blank line printStackTrace emits first as the only clue. VRSFML already
    # excludes Emscripten from stack traces for the same kind of reason.
    set(SFML_ENABLE_STACK_TRACES
        OFF
        CACHE BOOL "" FORCE)

    # Both dependencies are pinned to the exact revisions the Switch patches were generated against;
    # master would drift and the patches would stop applying.
    #
    # SDL3 is deliberately placed at _deps/SDL rather than left to VRSFML's CPM pin: VRSFML's
    # src/SFML/Window/CMakeLists.txt prefers a sibling ../SDL directory when one exists, which gives
    # a place to apply the Switch backend patch *before* VRSFML configures SDL. Patching afterwards
    # would be too late for SDL's own CMake logic.
    FetchContent_Declare(
        SWITCH_SDL
        GIT_REPOSITORY https://github.com/vittorioromeo/SDL.git
        GIT_TAG e205361fb67ff53868dbc333eb2c491e11ff1a51
        SOURCE_DIR ${CMAKE_BINARY_DIR}/_deps/SDL)
    FetchContent_Declare(
        SFML
        GIT_REPOSITORY https://github.com/vittorioromeo/VRSFML.git
        GIT_TAG 9c272d60134d568f35fbad9891f3b436de87cc28)
    FetchContent_Declare(
        LUA
        GIT_REPOSITORY https://github.com/lua/lua.git
        GIT_TAG v5.4.7)

    # download and patch SDL3 without configuring it; VRSFML adds it as a subdirectory
    FetchContent_Populate(SWITCH_SDL)
    deceptus_apply_patch(${CMAKE_CURRENT_SOURCE_DIR}/patches/switch-sdl3-backend.patch
                         ${CMAKE_BINARY_DIR}/_deps/SDL "SDL3")

    # likewise fetch VRSFML and patch it before it gets configured
    FetchContent_Populate(SFML)
    deceptus_apply_patch(${CMAKE_CURRENT_SOURCE_DIR}/patches/switch-vrsfml-backend.patch
                         ${sfml_SOURCE_DIR} "VRSFML")
    add_subdirectory(${sfml_SOURCE_DIR} ${sfml_BINARY_DIR})

    FetchContent_MakeAvailable(LUA)

    # luaconf.h hardcodes LUA_C89_NUMBERS to 0, so the knob its own error message tells you to set
    # cannot actually be set from the command line. The patch makes it overridable; see the
    # target_compile_definitions call further down for why the Switch needs it. Safe to apply after
    # MakeAvailable because luaconf.h is only read at compile time, unlike SDL's CMake logic above.
    deceptus_apply_patch(${CMAKE_CURRENT_SOURCE_DIR}/patches/switch-lua-c89-numbers.patch
                         ${lua_SOURCE_DIR} "Lua")
elseif(EMSCRIPTEN)
    # WASM target: VRSFML (vittorioromeo's SFML rewrite) -- the only SFML fork with an Emscripten
    # backend.
    set(SFML_BUILD_NETWORK
        OFF
        CACHE BOOL "" FORCE)
    set(SFML_USE_STATIC_STD_LIBS
        OFF
        CACHE BOOL "" FORCE)
    set(SFML_BUILD_SHARED_LIBS
        OFF
        CACHE BOOL "" FORCE)

    # SDL3 is fetched internally by VRSFML via CPM. Declaring it separately here would create
    # duplicate CMake targets.
    #
    # A commit rather than a version, because VRSFML publishes no releases -- its newest tag is 1662
    # commits behind this. Everywhere a dependency does have a release tag, this file names the tag
    # instead. It used to say `master` here, which meant an upstream commit could break the web
    # build on a clean checkout without anything in this repository changing. This is the same
    # revision the Switch target pins, and what the last verified web build was made from.
    FetchContent_Declare(
        SFML
        GIT_REPOSITORY https://github.com/vittorioromeo/VRSFML.git
        GIT_TAG 9c272d60134d568f35fbad9891f3b436de87cc28)
    FetchContent_Declare(
        LUA
        GIT_REPOSITORY https://github.com/lua/lua.git
        GIT_TAG v5.4.7)

    FetchContent_MakeAvailable(SFML LUA)

    # Apply WebGL2 compatibility patch to VRSFML on Emscripten builds. GLSL ES 3.00 forbids
    # layout(location=N) on uniforms; the patch adds #ifdef __EMSCRIPTEN__ guards to
    # DefaultShader.hpp and switches RenderTarget.cpp to glGetUniformLocation.
    execute_process(
        COMMAND git apply --check ${CMAKE_CURRENT_SOURCE_DIR}/patches/vrsfml-webgl2-uniforms.patch
        WORKING_DIRECTORY ${sfml_SOURCE_DIR}
        RESULT_VARIABLE vrsfml_patch_check
        OUTPUT_QUIET ERROR_QUIET)
    if(vrsfml_patch_check EQUAL 0)
        execute_process(
            COMMAND git apply ${CMAKE_CURRENT_SOURCE_DIR}/patches/vrsfml-webgl2-uniforms.patch
            WORKING_DIRECTORY ${sfml_SOURCE_DIR}
            RESULT_VARIABLE vrsfml_patch_result)
        if(NOT vrsfml_patch_result EQUAL 0)
            message(FATAL_ERROR "Failed to apply patches/vrsfml-webgl2-uniforms.patch")
        endif()
        message(STATUS "Applied patches/vrsfml-webgl2-uniforms.patch to VRSFML")
    else()
        # Forward apply failed - this could mean the patch is already applied, OR that it no longer
        # matches the fetched VRSFML source (e.g. line-ending mismatch, upstream changed). Only skip
        # if a reverse-apply confirms it is already applied; otherwise fail loudly instead of
        # silently building with unpatched shaders.
        execute_process(
            COMMAND git apply --reverse --check
                    ${CMAKE_CURRENT_SOURCE_DIR}/patches/vrsfml-webgl2-uniforms.patch
            WORKING_DIRECTORY ${sfml_SOURCE_DIR}
            RESULT_VARIABLE vrsfml_patch_reverse_check
            OUTPUT_QUIET ERROR_QUIET)
        if(vrsfml_patch_reverse_check EQUAL 0)
            message(
                STATUS "patches/vrsfml-webgl2-uniforms.patch already applied to VRSFML, skipping")
        else()
            message(
                FATAL_ERROR
                    "patches/vrsfml-webgl2-uniforms.patch does not apply to the fetched VRSFML source and is not already applied - fix the patch"
            )
        endif()
    endif()

    # VRSFML's miniaudio build does not define MA_ENABLE_AUDIO_WORKLETS, so on Emscripten miniaudio
    # silently falls back to the deprecated ScriptProcessorNode backend. ScriptProcessorNode runs on
    # the main browser thread and produces audio glitches and a phasey "reverb"/"hall" wash on
    # sustained audio under -pthread. Opting into the AudioWorklet backend moves audio processing
    # onto a dedicated real-time audio thread and removes the artifact. This requires the executable
    # to link with -sAUDIO_WORKLET=1 -sWASM_WORKERS=1 (set above).
    target_compile_definitions(sfml-audio PRIVATE MA_ENABLE_AUDIO_WORKLETS)
else()
    # Desktop target: vanilla/official SFML, matching master.
    set(SFML_USE_STATIC_STD_LIBS
        OFF
        CACHE BOOL "" FORCE)
    set(SFML_BUILD_SHARED_LIBS
        ON
        CACHE BOOL "" FORCE)

    # Every dependency names a release tag, never a branch. This used to say `3.0.x` for SFML, which
    # is a branch and therefore moves: an upstream commit could change what a clean checkout builds
    # without anything here changing. 3.0.2 is the release the last verified desktop build was made
    # from. Freetype, ogg, vorbis and FLAC are not listed because SFML fetches them itself, so
    # pinning SFML pins those too.
    FetchContent_Declare(
        SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_TAG 3.0.2)
    FetchContent_Declare(
        SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-3.2.4)
    FetchContent_Declare(
        LUA
        GIT_REPOSITORY https://github.com/lua/lua.git
        GIT_TAG v5.4.7)
    FetchContent_Declare(
        GLEW
        GIT_REPOSITORY https://github.com/Perlmint/glew-cmake.git
        GIT_TAG glew-cmake-2.3.0)
    # libarchive needs zlib to decode the deflated entries `cmake -E tar --format=zip` writes.
    # Neither the CI image nor a plain dev machine can be relied on to have zlib installed, so it is
    # fetched too and OVERRIDE_FIND_PACKAGE redirects libarchive's own find_package(ZLIB) call to
    # this fetched copy instead of searching the system.
    FetchContent_Declare(
        ZLIB
        GIT_REPOSITORY https://github.com/madler/zlib.git
        GIT_TAG v1.3.1
        OVERRIDE_FIND_PACKAGE)
    FetchContent_Declare(
        LIBARCHIVE
        GIT_REPOSITORY https://github.com/libarchive/libarchive.git
        GIT_TAG v3.8.9)

    # we only ever link libglew_static, so don't build the shared glew library at all
    set(glew-cmake_BUILD_SHARED
        OFF
        CACHE BOOL "" FORCE)

    # glew-cmake unconditionally links the legacy AGL framework on APPLE and attaches it PUBLIC to
    # every glew target. AGL was removed from modern macOS SDKs, so the link fails with "framework
    # 'AGL' not found". GLEW does not actually need AGL (the OpenGL framework provides the symbols),
    # so pre-seed the cache to satisfy its find_library(AGL REQUIRED) without adding a bogus
    # -framework AGL to the link.
    if(APPLE)
        set(AGL_LIBRARY
            ""
            CACHE FILEPATH "AGL is obsolete on modern macOS SDKs" FORCE)
    endif()

    # libarchive is only used to read the shipping-mode data.pak (see AssetSource), so its own
    # command-line tools, tests, and every format/filter beyond zip+deflate are switched off.
    set(ENABLE_TEST
        OFF
        CACHE BOOL "" FORCE)
    set(ENABLE_INSTALL
        OFF
        CACHE BOOL "" FORCE)
    set(ENABLE_TAR
        OFF
        CACHE BOOL "" FORCE)
    set(ENABLE_CPIO
        OFF
        CACHE BOOL "" FORCE)
    set(ENABLE_CAT
        OFF
        CACHE BOOL "" FORCE)
    set(ENABLE_UNZIP
        OFF
        CACHE BOOL "" FORCE)
    set(ENABLE_ZLIB
        ON
        CACHE BOOL "" FORCE)

    # SDL3 is only used for gamepad input (SDL_GameController). In the shipping build
    # (DECEPTUS_DEVELOPMENT_MODE=OFF) it is linked statically so the release stays a single
    # executable next to data.pak, with no DLL to remember to ship alongside it; dev builds keep
    # linking it the default (shared) way. SDL3's own CMakeLists builds both the shared and static
    # targets by default and then aliases SDL3::SDL3 to the shared one whenever it exists, so
    # SDL_SHARED has to be turned off here rather than just relying on SDL_STATIC being on.
    if(NOT DECEPTUS_DEVELOPMENT_MODE)
        set(SDL_SHARED
            OFF
            CACHE BOOL "" FORCE)
        set(SDL_STATIC
            ON
            CACHE BOOL "" FORCE)
    endif()

    FetchContent_MakeAvailable(SFML SDL3 LUA GLEW ZLIB)

    # Catch it here as a configure error rather than a working-but-DLL-dependent surprise later: if
    # some global BUILD_SHARED_LIBS override lands upstream of this point and re-enables the shared
    # target, SDL3::SDL3 silently goes back to aliasing SDL3-shared instead of SDL3-static.
    if(NOT DECEPTUS_DEVELOPMENT_MODE)
        get_target_property(sdl3_target_type SDL3::SDL3 TYPE)
        if(NOT sdl3_target_type STREQUAL "STATIC_LIBRARY")
            message(
                FATAL_ERROR
                    "SDL3::SDL3 built as ${sdl3_target_type}, not STATIC_LIBRARY -- the shipping build is "
                    "meant to link SDL3 statically. Check for a BUILD_SHARED_LIBS/SDL_SHARED override "
                    "earlier in the configure.")
        endif()
    endif()

    # OVERRIDE_FIND_PACKAGE redirects find_package(ZLIB) to the fetched copy and sets the modern
    # ZLIB::ZLIB target, but libarchive's CMakeLists reads the legacy
    # ZLIB_INCLUDE_DIR/ZLIB_LIBRARIES module variables directly, which the redirect leaves unset.
    # zlib.h lives in the source tree while the generated zconf.h lives in the build tree, so both
    # are needed as include dirs. ZLIB_LIBRARIES is set to the target name itself (zlibstatic,
    # always built by zlib's own CMakeLists regardless of BUILD_SHARED_LIBS) rather than a path, so
    # target_link_libraries resolves it as a target and propagates its include dirs/link
    # requirements normally.
    set(ZLIB_INCLUDE_DIR
        "${zlib_SOURCE_DIR};${zlib_BINARY_DIR}"
        CACHE PATH "" FORCE)
    set(ZLIB_LIBRARY
        zlibstatic
        CACHE STRING "" FORCE)
    set(ZLIB_LIBRARIES
        zlibstatic
        CACHE STRING "" FORCE)

    # BUILD_SHARED_LIBS is a global cache variable, not scoped to libarchive. libarchive itself has
    # no dedicated "build the shared library" toggle: it gates that optional target purely on this
    # global variable, and on Linux the shared archive.so fails to link against our static zlib (no
    # -fPIC). We only ever link the always-built archive_static target, so the shared one is
    # unnecessary either way. This is forced here rather than earlier so it does not retroactively
    # affect SFML/SDL3/etc. (fetched above), which are configured through their own dedicated
    # static/shared toggles instead.
    set(BUILD_SHARED_LIBS
        OFF
        CACHE BOOL "" FORCE)

    FetchContent_MakeAvailable(LIBARCHIVE)

    # Apply missing-include patch to vanilla SFML 3.0.x. Newer libc++ (Xcode 26.5+) no longer
    # transitively includes <ostream>, so SFML's OutputSoundFile.cpp fails to compile its err() <<
    # ... << std::endl statement (Err.hpp only forward-declares std::ostream via <iosfwd>). The
    # patch adds an explicit #include <ostream>.
    execute_process(
        COMMAND git apply --check ${CMAKE_CURRENT_SOURCE_DIR}/patches/sfml-ostream-include.patch
        WORKING_DIRECTORY ${sfml_SOURCE_DIR}
        RESULT_VARIABLE sfml_ostream_patch_check
        OUTPUT_QUIET ERROR_QUIET)
    if(sfml_ostream_patch_check EQUAL 0)
        execute_process(
            COMMAND git apply ${CMAKE_CURRENT_SOURCE_DIR}/patches/sfml-ostream-include.patch
            WORKING_DIRECTORY ${sfml_SOURCE_DIR}
            RESULT_VARIABLE sfml_ostream_patch_result)
        if(NOT sfml_ostream_patch_result EQUAL 0)
            message(FATAL_ERROR "Failed to apply patches/sfml-ostream-include.patch")
        endif()
        message(STATUS "Applied patches/sfml-ostream-include.patch to SFML")
    else()
        # Forward apply failed - this could mean the patch is already applied, OR that it no longer
        # matches the fetched SFML source (e.g. line-ending mismatch, upstream changed). Only skip
        # if a reverse-apply confirms it is already applied; otherwise fail loudly instead of
        # silently building against unpatched source.
        execute_process(
            COMMAND git apply --reverse --check
                    ${CMAKE_CURRENT_SOURCE_DIR}/patches/sfml-ostream-include.patch
            WORKING_DIRECTORY ${sfml_SOURCE_DIR}
            RESULT_VARIABLE sfml_ostream_patch_reverse_check
            OUTPUT_QUIET ERROR_QUIET)
        if(sfml_ostream_patch_reverse_check EQUAL 0)
            message(STATUS "patches/sfml-ostream-include.patch already applied to SFML, skipping")
        else()
            message(
                FATAL_ERROR
                    "patches/sfml-ostream-include.patch does not apply to the fetched SFML source and is not already applied - fix the patch"
            )
        endif()
    endif()
endif()

# ----------------------------------------------------------------------------------------------------
# lua configuration (lua is not a cmake project)
# ----------------------------------------------------------------------------------------------------

add_subdirectory(thirdparty/lua)
include_directories(${CMAKE_SOURCE_DIR}/thirdparty/lua)
target_link_libraries(deceptus PRIVATE lua)

if(NINTENDO_SWITCH)
    # luaconf.h uses the presence of LLONG_MAX as its proxy for C99 compliance, and devkitPro's
    # newlib does not define it in C++ mode, so Lua bails out with "Compiler does not support 'long
    # long'".
    #
    # Setting LUA_INT_TYPE directly does not work: luaconf.h defines it unconditionally rather than
    # honouring a value from the command line. LUA_C89_NUMBERS is the supported knob, and it selects
    # long plus double -- on aarch64 both are 64-bit, so this matches the default long long plus
    # double exactly rather than narrowing anything.
    #
    # This has to be PUBLIC -- every translation unit including lua.hpp must see the same luaconf
    # configuration as the library itself, or lua_Integer disagrees across the ABI boundary.
    target_compile_definitions(lua PUBLIC LUA_C89_NUMBERS=1)
endif()

# ----------------------------------------------------------------------------------------------------
# compiler & linker options
# ----------------------------------------------------------------------------------------------------

set(THIRD_PARTY_FILES_OPTIONS -w)
target_compile_options(deceptus PRIVATE $<$<COMPILE_LANGUAGE:CXX>:${THIRD_PARTY_FILES_OPTIONS}>)

target_include_directories(
    deceptus
    PRIVATE .
            src
            src/game
            thirdparty
            thirdparty/box2d/include
            thirdparty/lua
            ${CMAKE_BINARY_DIR}/_deps/sfml-src/include
            ${SDL3_INCLUDE_DIRS})

target_compile_definitions(deceptus PRIVATE USE_GL _USE_MATH_DEFINES)
if(DECEPTUS_DEVELOPMENT_MODE)
    target_compile_definitions(deceptus PRIVATE DEVELOPMENT_MODE)
    if(NOT EMSCRIPTEN AND NOT NINTENDO_SWITCH)
        target_sources(
            deceptus
            PRIVATE src/game/debug/mechanisminspector.cpp
                    src/game/debug/mechanism_property_bindings.h
                    src/game/debug/mechanisminspector.h
                    src/game/debug/mechanismsourceeditor.cpp
                    src/game/debug/mechanismsourceeditor.h)
    endif()
endif()

if(MENU_MOUSE_SUPPORT)
    target_compile_definitions(deceptus PRIVATE MENU_MOUSE_SUPPORT)
endif()
if(MENU_TOUCH_SUPPORT)
    target_compile_definitions(deceptus PRIVATE MENU_TOUCH_SUPPORT)
endif()

# Selects the VRSFML API rather than vanilla SFML's. Both the Emscripten and the Switch target build
# against VRSFML, so this is what the SFML-flavour guards key off; plain __EMSCRIPTEN__ stays
# reserved for genuinely browser-specific code.
if(EMSCRIPTEN OR NINTENDO_SWITCH)
    target_compile_definitions(deceptus PRIVATE DECEPTUS_VRSFML)
endif()

if(CMAKE_BUILD_TYPE)
    set(deceptus_build_type "${CMAKE_BUILD_TYPE}")
else()
    set(deceptus_build_type "Unknown")
endif()
target_compile_definitions(deceptus PRIVATE DECEPTUS_BUILD_TYPE="${deceptus_build_type}")

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(deceptus PRIVATE DEBUG)
endif()

# ----------------------------------------------------------------------------------------------------
# platform-specific configurations
# ----------------------------------------------------------------------------------------------------

target_link_libraries(deceptus PRIVATE SFML::System SFML::Graphics SFML::Window SDL3::SDL3 lua)
target_link_libraries(deceptus PRIVATE SFML::Audio)
if(NOT EMSCRIPTEN AND NOT NINTENDO_SWITCH)
    target_link_libraries(deceptus PRIVATE libglew_static)
    target_link_libraries(deceptus PRIVATE archive_static)

    # archive_static sets this via the old-style COMPILE_DEFINITIONS target property rather than
    # target_compile_definitions(... PUBLIC ...), so it never propagates to consumers: without it,
    # archive.h assumes the API lives in a DLL and decorates every declaration
    # __declspec(dllimport), which left AssetSource's calls unresolved at link time.
    target_compile_definitions(deceptus PRIVATE LIBARCHIVE_STATIC)
endif()

if(NINTENDO_SWITCH)
    # switch-glad is deliberately absent here; VRSFML's bundled glad provides the GL entry points.
    # Link order still matters for the rest: EGL resolves through mesa's dispatch layer, which sits
    # on the nouveau kernel interface.
    target_link_libraries(deceptus PRIVATE EGL glapi drm_nouveau)

    # The game resolves its assets through relative paths like "data/sprites/foo.png" (134 such
    # literals), so romfs has to carry a "data" directory rather than the contents of data/ at its
    # root. Staging into ${CMAKE_BINARY_DIR}/romfs/data gives that layout; main() then chdir's to
    # "romfs:/" so the relative paths resolve.
    #
    # copy_directory_if_different keeps the incremental cost down: only the first build moves the
    # full ~104 MB. nx_create_nro validates the romfs directory at configure time, so it has to
    # exist before that call even though the staging below only populates it at build time
    file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/romfs/data)

    add_custom_target(
        deceptus_romfs
        COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_SOURCE_DIR}/data
                ${CMAKE_BINARY_DIR}/romfs/data
        COMMENT "staging data/ into romfs")

    add_dependencies(deceptus deceptus_romfs)

    # the title comes from the header, so there is only one place to change it
    set(game_title_header ${CMAKE_SOURCE_DIR}/src/game/gametitle.h)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${game_title_header})
    file(STRINGS ${game_title_header} game_title_line REGEX "^#define GAME_TITLE ")
    if(NOT game_title_line MATCHES "\"(.+)\"")
        message(FATAL_ERROR "no GAME_TITLE in ${game_title_header}")
    endif()
    set(game_title "${CMAKE_MATCH_1}")

    nx_generate_nacp(
        deceptus.nacp
        NAME
        "${game_title}"
        AUTHOR
        "Matthias Varnholt"
        VERSION
        "1.0.0")

    nx_create_nro(deceptus NACP ${CMAKE_CURRENT_BINARY_DIR}/deceptus.nacp ROMFS
                  ${CMAKE_BINARY_DIR}/romfs)
endif()

if(NOT DECEPTUS_DEVELOPMENT_MODE
   AND NOT EMSCRIPTEN
   AND NOT NINTENDO_SWITCH)
    # Shipping desktop builds pack data/ into a single zip archive instead of installing it as a
    # loose tree, so assets are not directly browsable/editable next to the executable. AssetSource
    # (src/framework/tools/assetsource.cpp) reads it back at runtime via libarchive. `cmake -E tar`
    # writes entries as "data/..." when run with data/ as the working directory, matching every
    # relative "data/..." literal in the codebase without having to rewrite any of them.
    add_custom_target(
        deceptus_data_pak
        COMMAND ${CMAKE_COMMAND} -E tar cf ${CMAKE_BINARY_DIR}/data.pak --format=zip -- data
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        BYPRODUCTS ${CMAKE_BINARY_DIR}/data.pak
        COMMENT "packing data/ into data.pak")

    add_dependencies(deceptus deceptus_data_pak)

    install(FILES ${CMAKE_BINARY_DIR}/data.pak DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

if(WIN32)
    target_link_libraries(deceptus PRIVATE opengl32 glu32)

    # MiniDumpWriteDump, used by the crash handler
    target_link_libraries(deceptus PRIVATE dbghelp)

    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        set_target_properties(deceptus PROPERTIES WIN32_EXECUTABLE FALSE)
    else()
        set_target_properties(deceptus PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()

    if(win32-msvc)
        target_compile_definitions(deceptus PRIVATE _CRT_SECURE_NO_WARNINGS)
        target_compile_options(deceptus PRIVATE /wd5045)
    endif()

    if(MSVC)
        add_compile_options(/MP)
        target_compile_options(deceptus PRIVATE $<$<CONFIG:RelWithDebInfo>:/Zi>)
        target_link_options(deceptus PRIVATE $<$<CONFIG:RelWithDebInfo>:/DEBUG>)
    endif()

    # GLEW is now handled via FetchContent

    # Dev builds still link SDL3 shared (see the SDL_SHARED/SDL_STATIC block above), so SDL3.dll has
    # to sit next to the executable to run at all. The shipping build links SDL3 statically and
    # needs no such copy.
    if(DECEPTUS_DEVELOPMENT_MODE)
        add_custom_command(
            TARGET deceptus
            POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3>
                    $<TARGET_FILE_DIR:deceptus>)
    endif()

endif()

if(UNIX
   AND NOT APPLE
   AND NOT EMSCRIPTEN)

    target_link_libraries(deceptus PRIVATE GL X11 stdc++fs)

endif()

if(APPLE)

    find_library(OPENGL_LIBRARY OpenGL)
    target_link_libraries(deceptus PRIVATE ${OPENGL_LIBRARY} "-framework Cocoa")

    # force use of brew clang; prefix differs between Intel (/usr/local) and Apple Silicon
    # (/opt/homebrew)
    execute_process(
        COMMAND brew --prefix llvm
        OUTPUT_VARIABLE HOMEBREW_LLVM
        OUTPUT_STRIP_TRAILING_WHITESPACE)
    set(CMAKE_CXX_COMPILER "${HOMEBREW_LLVM}/bin/clang++")
    set(CMAKE_C_COMPILER "${HOMEBREW_LLVM}/bin/clang")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -stdlib=libc++")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -I${HOMEBREW_LLVM}/include/c++/v1")
    set(CMAKE_EXE_LINKER_FLAGS
        "${CMAKE_EXE_LINKER_FLAGS} -L${HOMEBREW_LLVM}/lib -Wl,-rpath,${HOMEBREW_LLVM}/lib")
    set(SDKROOT $ENV{SDKROOT})
endif()

# ----------------------------------------------------------------------------------------------------
# emscripten / webassembly
# ----------------------------------------------------------------------------------------------------

if(NINTENDO_SWITCH)
    # prepend src/switch so "#include <opengl/glew.h>" resolves to the glad stub instead of the
    # desktop GLEW header in src/opengl/
    #
    # src/wasm is on the path as well, but only for its SFML/* umbrella headers: those are VRSFML
    # compatibility shims (VRSFML has no monolithic SFML/Graphics.hpp, and dropped sf::Drawable and
    # sf::VertexArray), so they apply to any VRSFML target rather than to Emscripten specifically.
    #
    # Both go in a single call so the listed order is preserved -- src/switch has to come first, or
    # the GLES3 glew stub would shadow the glad one.
    target_include_directories(deceptus BEFORE PRIVATE ${CMAKE_SOURCE_DIR}/src/switch
                                                       ${CMAKE_SOURCE_DIR}/src/wasm)

    # mesa and the rest of the portlibs headers are not on the include path by default; the
    # toolchain file only teaches find_package about them
    target_include_directories(deceptus PRIVATE ${DEVKITPRO}/portlibs/switch/include)

    # GL entry points come from the glad that VRSFML bundles, which it keeps PRIVATE, so its include
    # directory has to be added by hand. devkitPro's switch-glad portlib is deliberately not used:
    # both define gladLoadGL, and VRSFML's is the loader that actually runs, since it loads GL
    # itself when creating the context.
    target_include_directories(deceptus SYSTEM
                               PRIVATE ${sfml_SOURCE_DIR}/extlibs/headers/glad/include)

    # keeps the ImGui headers inert for any translation unit that still includes them
    target_compile_definitions(deceptus PRIVATE IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
elseif(EMSCRIPTEN)
    # prepend src/wasm so "#include <opengl/glew.h>" resolves to the GLES3 stub instead of the
    # desktop GLEW header in src/opengl/
    target_include_directories(deceptus BEFORE PRIVATE ${CMAKE_SOURCE_DIR}/src/wasm)

    # Required for WASM Workers, AudioWorklet, and std::mutex/std::atomic support. -pthread implies
    # -matomics -mbulk-memory at compile time and -sUSE_PTHREADS=1 at link time.
    target_compile_options(deceptus PRIVATE -pthread)

    # WebGL 2 (GLES3) flags; allow heap growth for level assets
    target_link_options(
        deceptus
        PRIVATE
        -pthread
        -sPTHREAD_POOL_SIZE=4
        -sUSE_WEBGL2=1
        -sMIN_WEBGL_VERSION=2
        -sMAX_WEBGL_VERSION=2
        -sFULL_ES3=1
        -sALLOW_MEMORY_GROWTH=1
        -sINITIAL_MEMORY=536870912
        -sEXIT_RUNTIME=0
        -sASYNCIFY=1
        # no -sASSERTIONS: sf::Music loops by seeking its ogg reader inside the AudioWorklet callback,
        # which mallocs/frees. when the main thread holds the malloc lock at that moment, the worklet
        # (which cannot Atomics.wait) takes emscripten's busy-wait futex path. that path works for
        # audio worklets, but carries an assert(emscripten_is_main_browser_thread()) that aborts the
        # whole game when assertions are compiled in (seen intermittently right after a level loads).
        -sAUDIO_WORKLET=1
        -sWASM_WORKERS=1
        # link the IDBFS backend so settings/saves can be persisted to IndexedDB (see src/main.cpp)
        -lidbfs.js
        "-sEXPORTED_RUNTIME_METHODS=['HEAPU32','HEAPU8','HEAP32','HEAPF32','HEAPU16']"
        --preload-file
        ${CMAKE_SOURCE_DIR}/data@data)

    set_target_properties(deceptus PROPERTIES SUFFIX ".html")
endif()

# ----------------------------------------------------------------------------------------------------
# installation
# ----------------------------------------------------------------------------------------------------

install(
    TARGETS deceptus
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES LICENSE.md DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY LICENSES/ DESTINATION ${CMAKE_INSTALL_BINDIR}/LICENSES)

# ----------------------------------------------------------------------------------------------------
# developer tools
# ----------------------------------------------------------------------------------------------------

# the developer tool in tools/bench is built and installed next to the game, so a deploy copies the
# tool that matches the game's sources. it is a separate build of its own project rather than part
# of this tree: it ships as one file with sfml linked statically, while the game links sfml shared,
# and one tree builds sfml only one way. the browser and the switch have no use for it
if(NOT EMSCRIPTEN AND NOT NINTENDO_SWITCH)
    option(BUILD_DEVELOPER_TOOLS "build the developer tool in tools/bench next to the game" ON)
endif()

if(BUILD_DEVELOPER_TOOLS
   AND NOT EMSCRIPTEN
   AND NOT NINTENDO_SWITCH)
    include(ExternalProject)

    set(TOOL_SOURCE_DIRECTORY ${CMAKE_SOURCE_DIR}/tools/bench)
    include(${TOOL_SOURCE_DIRECTORY}/toolname.cmake)

    # a multi-config generator (visual studio) picks the configuration when it builds, the others
    # when they configure
    get_property(IS_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(IS_MULTI_CONFIG)
        set(TOOL_INSTALL_OPTIONS --config $<CONFIG>)
    else()
        set(TOOL_CONFIGURE_OPTIONS -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE})
    endif()

    # the cached compilers, the ones cmake found or was given: on macos the branch above switches
    # the game to homebrew's llvm through plain variables, while the tool builds with the system's
    # compiler. visual studio picks its own
    if(NOT CMAKE_GENERATOR MATCHES "^Visual Studio")
        list(APPEND TOOL_CONFIGURE_OPTIONS -DCMAKE_C_COMPILER=$CACHE{CMAKE_C_COMPILER}
             -DCMAKE_CXX_COMPILER=$CACHE{CMAKE_CXX_COMPILER}
             -DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM})
    endif()

    # BUILD_ALWAYS hands every build to the tool's own build system, which finds out what changed;
    # the install copies the executable next to the game only when it differs
    ExternalProject_Add(
        ${TOOL_NAME}
        SOURCE_DIR ${TOOL_SOURCE_DIRECTORY}
        BINARY_DIR ${CMAKE_BINARY_DIR}/${TOOL_NAME}_build
        CMAKE_ARGS ${TOOL_CONFIGURE_OPTIONS}
        BUILD_ALWAYS ON
        INSTALL_COMMAND ${CMAKE_COMMAND} --install <BINARY_DIR> ${TOOL_INSTALL_OPTIONS} --component
                        ${TOOL_NAME} --prefix $<TARGET_FILE_DIR:deceptus>
        USES_TERMINAL_CONFIGURE ON
        USES_TERMINAL_BUILD ON
        USES_TERMINAL_INSTALL ON)

    install(PROGRAMS $<TARGET_FILE_DIR:deceptus>/${TOOL_NAME}${CMAKE_EXECUTABLE_SUFFIX}
            DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
