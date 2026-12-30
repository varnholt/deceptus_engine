cmake_minimum_required(VERSION 3.24)

include(${CMAKE_CURRENT_SOURCE_DIR}/toolname.cmake)

# the tool is a project of its own and ships as a single file, so everything is linked statically.
# the engine's root CMakeLists.txt builds it as a separate build of this project, because the game's
# desktop build links sfml as shared libraries
project(${TOOL_NAME} LANGUAGES CXX)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)

set(SFML_BUILD_SHARED_LIBS
    OFF
    CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS
    OFF
    CACHE BOOL "" FORCE)
# sfml offers the static runtime only for windows compilers; on linux the c++ runtime is linked
# statically by the link options below, and macos always has its own
if(WIN32)
    set(SFML_USE_STATIC_STD_LIBS
        ON
        CACHE BOOL "" FORCE)
endif()
# the music converter decodes with sfml's audio module and encodes with the vorbis it builds;
# its dependencies are fetched and built from source so they link into the one executable
set(SFML_BUILD_AUDIO
    ON
    CACHE BOOL "" FORCE)
set(SFML_USE_SYSTEM_DEPS
    OFF
    CACHE BOOL "" FORCE)
set(SFML_BUILD_NETWORK
    OFF
    CACHE BOOL "" FORCE)

# the same release the engine's desktop build pins
FetchContent_Declare(
    SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.0.2)
FetchContent_MakeAvailable(SFML)

# flow fields are lua scripts; the same lua release and build wrapper as the engine
FetchContent_Declare(
    LUA
    GIT_REPOSITORY https://github.com/lua/lua.git
    GIT_TAG v5.4.7)
FetchContent_MakeAvailable(LUA)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty/lua ${CMAKE_BINARY_DIR}/lua)

# the update and recording pages exist only on windows (see plugins.cpp), and so do the libraries
# only they use
if(WIN32)
    # the update page unpacks the release zip with miniz. its release archive is the single file
    # version, built here like any other source, so it gets the static runtime and the tool's
    # settings; miniz's own cmake predates the policy that applies CMAKE_MSVC_RUNTIME_LIBRARY
    FetchContent_Declare(
        MINIZ
        URL https://github.com/richgel999/miniz/releases/download/3.1.2/miniz-3.1.2.zip
        URL_HASH SHA256=f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a)
    FetchContent_MakeAvailable(MINIZ)
    enable_language(C)
    add_library(miniz STATIC ${miniz_SOURCE_DIR}/miniz.c ${miniz_SOURCE_DIR}/miniz.h)
    target_include_directories(miniz PUBLIC ${miniz_SOURCE_DIR})

    # the recording page writes its gifs with gif-h, a public domain single header; pinned to a
    # commit because the repository has no releases
    FetchContent_Declare(
        GIF_H
        GIT_REPOSITORY https://github.com/charlietangora/gif-h.git
        GIT_TAG 05dd65662f03f10880070f1a673f271a267b2fe8)
    FetchContent_MakeAvailable(GIF_H)
endif()

find_package(OpenGL REQUIRED)

# holds imgui, tinyxml2 and json/json.hpp, the libraries the engine reads its data files with
set(THIRDPARTY_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/../../thirdparty)
set(IMGUI_DIRECTORY ${THIRDPARTY_DIRECTORY}/imgui)

# the game's own sources, for the few self-contained files a page shares with the game so both
# compute the same thing, such as the easing curves the menu transitions page plots
set(GAME_SOURCE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/../../src)

# the window title is the name with a capital initial
string(SUBSTRING ${TOOL_NAME} 0 1 TOOL_NAME_INITIAL)
string(TOUPPER ${TOOL_NAME_INITIAL} TOOL_NAME_INITIAL)
string(SUBSTRING ${TOOL_NAME} 1 -1 TOOL_NAME_REST)
set(TOOL_TITLE "Deceptus ${TOOL_NAME_INITIAL}${TOOL_NAME_REST}")

set(GENERATED_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/generated)
configure_file(core/toolname.h.in ${GENERATED_DIRECTORY}/toolname.h @ONLY)

# the scripts the steam deck install runs on the deck go into the tool as text; line endings a
# windows checkout adds would break them there
file(READ plugins/play/steamdeckinstall.sh STEAM_DECK_INSTALL_SCRIPT)
file(READ plugins/play/steamshortcut.py STEAM_SHORTCUT_PROGRAM)
string(REPLACE "\r" "" STEAM_DECK_INSTALL_SCRIPT "${STEAM_DECK_INSTALL_SCRIPT}")
string(REPLACE "\r" "" STEAM_SHORTCUT_PROGRAM "${STEAM_SHORTCUT_PROGRAM}")
configure_file(plugins/play/steamdeckscripts.h.in ${GENERATED_DIRECTORY}/steamdeckscripts.h @ONLY)
set_property(
    DIRECTORY
    APPEND
    PROPERTY CMAKE_CONFIGURE_DEPENDS plugins/play/steamdeckinstall.sh plugins/play/steamshortcut.py)

# the level checks know which map properties the engine reads from the engine's own sources
file(
    GLOB_RECURSE
    ENGINE_NAME_SOURCES
    CONFIGURE_DEPENDS
    ${GAME_SOURCE_DIRECTORY}/game/*.cpp
    ${GAME_SOURCE_DIRECTORY}/game/*.h
    ${GAME_SOURCE_DIRECTORY}/framework/tmxparser/*.cpp
    ${GAME_SOURCE_DIRECTORY}/framework/tmxparser/*.h)
add_custom_command(
    OUTPUT ${GENERATED_DIRECTORY}/enginenames.h
    COMMAND
        ${CMAKE_COMMAND} -DSOURCE_DIRECTORY=${GAME_SOURCE_DIRECTORY}
        -DOUTPUT_FILE=${GENERATED_DIRECTORY}/enginenames.h -P
        ${CMAKE_CURRENT_SOURCE_DIR}/plugins/level_checks/collectenginenames.cmake
    DEPENDS plugins/level_checks/collectenginenames.cmake ${ENGINE_NAME_SOURCES}
    VERBATIM)

add_executable(
    ${TOOL_NAME}
    ${IMGUI_DIRECTORY}/imgui.cpp
    ${IMGUI_DIRECTORY}/imgui_draw.cpp
    ${IMGUI_DIRECTORY}/imgui_tables.cpp
    ${IMGUI_DIRECTORY}/imgui_widgets.cpp
    ${IMGUI_DIRECTORY}/imgui-SFML.cpp
    ${THIRDPARTY_DIRECTORY}/tinyxml2/tinyxml2.cpp
    core/appearance.cpp
    core/appearance.h
    core/backgroundtask.cpp
    core/backgroundtask.h
    core/browser.cpp
    core/browser.h
    core/childprocess.cpp
    core/childprocess.h
    core/commandline.cpp
    core/commandline.h
    core/consolewindow.cpp
    core/consolewindow.h
    core/detachedprocess.h
    core/directorysearch.cpp
    core/directorysearch.h
    core/executablefile.cpp
    core/executablefile.h
    core/gamesettingsdirectory.cpp
    core/gamesettingsdirectory.h
    core/imagefilename.cpp
    core/icons.h
    core/imagefilename.h
    core/jsontextpatch.cpp
    core/jsontextpatch.h
    core/levellist.cpp
    core/levellist.h
    core/logline.cpp
    core/logline.h
    core/nativeprocess.h
    core/numberparsing.h
    core/orderedjson.h
    core/outputlog.cpp
    core/outputlog.h
    core/outputpanel.cpp
    core/outputpanel.h
    core/pathinput.cpp
    core/pathinput.h
    core/plugin.cpp
    core/plugin.h
    core/filepicker.cpp
    core/filepicker.h
    core/previewtexture.cpp
    core/previewtexture.h
    core/runningexecutable.cpp
    core/runningexecutable.h
    core/settingsdirectory.cpp
    core/settingsdirectory.h
    core/settingsrows.cpp
    core/settingsrows.h
    core/sidebarlayout.cpp
    core/sidebarlayout.h
    core/textinput.cpp
    core/textinput.h
    core/textjoin.h
    core/theme.cpp
    core/theme.h
    core/tiledlauncher.cpp
    core/tiledlauncher.h
    core/toolname.h.in
    ${GENERATED_DIRECTORY}/enginenames.h
    ${GENERATED_DIRECTORY}/toolname.h
    ${GENERATED_DIRECTORY}/steamdeckscripts.h
    core/toolwindow.cpp
    core/toolwindow.h
    core/utf8.cpp
    core/utf8.h
    core/widgets.cpp
    core/widgets.h
    core/windowicon.cpp
    core/windowicon.h
    ${GAME_SOURCE_DIRECTORY}/framework/math/easing.cpp
    ${GAME_SOURCE_DIRECTORY}/framework/math/easing.h
    plugins/ambient_occlusion/ambientocclusion.cpp
    plugins/ambient_occlusion/ambientocclusion.h
    plugins/ambient_occlusion/ambientocclusionpanel.cpp
    plugins/ambient_occlusion/ambientocclusionpanel.h
    plugins/ambient_occlusion/ambientocclusionplugin.cpp
    plugins/ambient_occlusion/ambientocclusionplugin.h
    plugins/animation_editor/animationeditorpanel.cpp
    plugins/animation_editor/animationeditorpanel.h
    plugins/animation_editor/animationeditorplugin.cpp
    plugins/animation_editor/animationeditorplugin.h
    plugins/animation_editor/animationfile.cpp
    plugins/animation_editor/animationfile.h
    plugins/animation_editor/animationplayback.cpp
    plugins/animation_editor/animationplayback.h
    plugins/audio_report/audioreport.cpp
    plugins/audio_report/audioreport.h
    plugins/audio_report/audioreportplugin.cpp
    plugins/audio_report/audioreportplugin.h
    plugins/configuration/configdocument.cpp
    plugins/configuration/configdocument.h
    plugins/configuration/configeditor.cpp
    plugins/configuration/configeditor.h
    plugins/configuration/configschema.h
    plugins/configuration/configschemas.cpp
    plugins/configuration/configurationplugin.cpp
    plugins/configuration/configurationplugin.h
    plugins/cutscene_editor/actiontype.cpp
    plugins/cutscene_editor/actiontype.h
    plugins/cutscene_editor/cutscenedocument.cpp
    plugins/cutscene_editor/cutscenedocument.h
    plugins/cutscene_editor/cutsceneeditorpanel.cpp
    plugins/cutscene_editor/cutsceneeditorpanel.h
    plugins/cutscene_editor/cutsceneeditorplugin.cpp
    plugins/cutscene_editor/cutsceneeditorplugin.h
    plugins/cutscene_editor/cutsceneentry.h
    plugins/cutscene_editor/triggertype.h
    plugins/eye_positions/eyepositiondetection.cpp
    plugins/eye_positions/eyepositiondetection.h
    plugins/eye_positions/eyepositionspanel.cpp
    plugins/eye_positions/eyepositionspanel.h
    plugins/eye_positions/eyepositionsplugin.cpp
    plugins/eye_positions/eyepositionsplugin.h
    plugins/flow_field/flowfield.cpp
    plugins/flow_field/flowfield.h
    plugins/flow_field/flowfieldplugin.cpp
    plugins/flow_field/flowfieldplugin.h
    plugins/level_selector/levelselection.cpp
    plugins/level_selector/levelselection.h
    plugins/level_selector/levelselectorplugin.cpp
    plugins/level_selector/levelselectorplugin.h
    plugins/menu_transitions/menutransitionsdocument.cpp
    plugins/menu_transitions/menutransitionsdocument.h
    plugins/menu_transitions/menutransitionspanel.cpp
    plugins/menu_transitions/menutransitionspanel.h
    plugins/menu_transitions/menutransitionsplugin.cpp
    plugins/menu_transitions/menutransitionsplugin.h
    plugins/music_converter/audiobackup.cpp
    plugins/music_converter/audiobackup.h
    plugins/music_converter/audiofilemeasurement.cpp
    plugins/music_converter/audiofilemeasurement.h
    plugins/music_converter/decodedaudio.cpp
    plugins/music_converter/decodedaudio.h
    plugins/music_converter/foldernormalization.cpp
    plugins/music_converter/foldernormalization.h
    plugins/music_converter/loudness.cpp
    plugins/music_converter/loudness.h
    plugins/music_converter/musicconversion.cpp
    plugins/music_converter/musicconversion.h
    plugins/music_converter/musicconverterplugin.cpp
    plugins/music_converter/musicconverterplugin.h
    plugins/music_converter/oggvorbisencoder.cpp
    plugins/music_converter/oggvorbisencoder.h
    plugins/normal_map/normalmapgenerator.cpp
    plugins/normal_map/normalmapgenerator.h
    plugins/normal_map/normalmappanel.cpp
    plugins/normal_map/normalmappanel.h
    plugins/normal_map/normalmapplugin.cpp
    plugins/normal_map/normalmapplugin.h
    plugins/level_checks/duplicatenamecheck.cpp
    plugins/level_checks/duplicatenamecheck.h
    plugins/level_checks/filereferencecheck.cpp
    plugins/level_checks/filereferencecheck.h
    plugins/level_checks/levelcheckresult.h
    plugins/level_checks/levelchecks.cpp
    plugins/level_checks/levelchecks.h
    plugins/level_checks/levelchecksplugin.cpp
    plugins/level_checks/levelchecksplugin.h
    plugins/level_checks/propertynamecheck.cpp
    plugins/level_checks/propertynamecheck.h
    plugins/level_checks/scriptreferencecheck.cpp
    plugins/level_checks/scriptreferencecheck.h
    plugins/level_checks/xmlfile.cpp
    plugins/level_checks/xmlfile.h
    plugins/level_patcher/fuzzypatch.cpp
    plugins/level_patcher/fuzzypatch.h
    plugins/level_patcher/levelpatcherplugin.cpp
    plugins/level_patcher/levelpatcherplugin.h
    plugins/level_patcher/patchfile.cpp
    plugins/level_patcher/patchfile.h
    plugins/play/buildtools.h
    plugins/play/commandsequence.cpp
    plugins/play/commandsequence.h
    plugins/play/deployment.cpp
    plugins/play/deployment.h
    plugins/play/gamesession.cpp
    plugins/play/gamesession.h
    plugins/play/gametoolbar.cpp
    plugins/play/gametoolbar.h
    plugins/play/launchsetup.cpp
    plugins/play/launchsetup.h
    plugins/play/nativebuild.h
    plugins/play/platformcommands.cpp
    plugins/play/platformcommands.h
    plugins/play/playplugin.cpp
    plugins/play/playplugin.h
    plugins/play/playsettings.cpp
    plugins/play/playsettings.h
    plugins/play/steamdeck.cpp
    plugins/play/steamdeck.h
    plugins/play/steamdeckinstall.sh
    plugins/play/steamdeckscripts.h.in
    plugins/play/steamshortcut.py
    plugins/plugins.cpp
    plugins/plugins.h
    plugins/rasterize_layer/layerrasterizer.cpp
    plugins/rasterize_layer/layerrasterizer.h
    plugins/rasterize_layer/rasterizelayerpanel.cpp
    plugins/rasterize_layer/rasterizelayerpanel.h
    plugins/rasterize_layer/rasterizelayerplugin.cpp
    plugins/rasterize_layer/rasterizelayerplugin.h
    plugins/rasterize_layer/tilemapfile.cpp
    plugins/rasterize_layer/tilemapfile.h
    plugins/release/releaseplugin.cpp
    plugins/release/releaseplugin.h
    plugins/settings/settingsplugin.cpp
    plugins/settings/settingsplugin.h
    plugins/texture_packer/texturepacker.cpp
    plugins/texture_packer/texturepacker.h
    plugins/texture_packer/texturepackerpanel.cpp
    plugins/texture_packer/texturepackerpanel.h
    plugins/texture_packer/texturepackerplugin.cpp
    plugins/texture_packer/texturepackerplugin.h
    plugins/translations/localefile.cpp
    plugins/translations/localefile.h
    plugins/translations/sourceextraction.cpp
    plugins/translations/sourceextraction.h
    plugins/translations/translationchecks.cpp
    plugins/translations/translationchecks.h
    plugins/translations/translationsplugin.cpp
    plugins/translations/translationsplugin.h
    main.cpp)

# c++23 for the tool's own sources only: the fetched libraries pick their own standard, and
# sfml 3.0.2 misses includes that libc++ no longer pulls in transitively in c++23 mode
set_target_properties(${TOOL_NAME} PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)

target_include_directories(
    ${TOOL_NAME}
    PRIVATE ${GENERATED_DIRECTORY}
            ${IMGUI_DIRECTORY}
            ${THIRDPARTY_DIRECTORY}
            ${THIRDPARTY_DIRECTORY}/lua
            ${THIRDPARTY_DIRECTORY}/tinyxml2
            ${GAME_SOURCE_DIRECTORY}
            core
            plugins
            plugins/ambient_occlusion
            plugins/animation_editor
            plugins/audio_report
            plugins/configuration
            plugins/cutscene_editor
            plugins/eye_positions
            plugins/flow_field
            plugins/level_checks
            plugins/level_patcher
            plugins/level_selector
            plugins/menu_transitions
            plugins/music_converter
            plugins/normal_map
            plugins/play
            plugins/rasterize_layer
            plugins/release
            plugins/settings
            plugins/texture_packer
            plugins/translations
            resources)
target_link_libraries(
    ${TOOL_NAME}
    PRIVATE SFML::Audio
            SFML::Graphics
            SFML::Window
            SFML::System
            Vorbis::vorbisenc
            OpenGL::GL
            lua)

if(WIN32)
    target_sources(
        ${TOOL_NAME}
        PRIVATE core/process_windows.cpp
                plugins/play/buildtools_windows.cpp
                plugins/play/nativebuild_windows.cpp
                plugins/recording/gamerecorder.cpp
                plugins/recording/gamerecorder.h
                plugins/recording/gifencoder.cpp
                plugins/recording/gifencoder.h
                plugins/recording/imagescaling.cpp
                plugins/recording/imagescaling.h
                plugins/recording/masterfile.cpp
                plugins/recording/masterfile.h
                plugins/recording/mediaderivation.cpp
                plugins/recording/mediaderivation.h
                plugins/recording/mp4encoder.cpp
                plugins/recording/mp4encoder.h
                plugins/recording/mp4faststart.cpp
                plugins/recording/mp4faststart.h
                plugins/recording/recordingplugin.cpp
                plugins/recording/recordingplugin.h
                plugins/recording/windowcapture.cpp
                plugins/recording/windowcapture.h
                plugins/update/buildserver.cpp
                plugins/update/buildserver.h
                plugins/update/entryreplacement.cpp
                plugins/update/entryreplacement.h
                plugins/update/gameupdate.cpp
                plugins/update/gameupdate.h
                plugins/update/updatelist.cpp
                plugins/update/updatelist.h
                plugins/update/updateplugin.cpp
                plugins/update/updateplugin.h
                plugins/update/webrequest.cpp
                plugins/update/webrequest.h
                plugins/update/zipextraction.cpp
                plugins/update/zipextraction.h
                # the icon resource is what the explorer and the taskbar show; resources/make_icon.py draws it
                resources/applicationicon.rc)
    target_include_directories(${TOOL_NAME} PRIVATE ${gif_h_SOURCE_DIR} plugins/recording plugins/update)

    # the appearance follows the windows colour setting and themes the native title bar; the
    # recording page captures with windows.graphics.capture and direct3d 11, keeps its master with
    # the compression api and encodes mp4 with media foundation, and the update page downloads with
    # winhttp, all of which ship with windows
    target_link_libraries(
        ${TOOL_NAME}
        PRIVATE miniz
                advapi32
                cabinet
                d3d11
                dwmapi
                mfplat
                mfreadwrite
                mfuuid
                shell32
                runtimeobject
                winhttp)
else()
    # the window icon is drawn from resources/applicationiconpng.h, which make_icon.py writes
    target_sources(${TOOL_NAME} PRIVATE core/process_posix.cpp plugins/play/buildtools_posix.cpp resources/applicationiconpng.h)

    find_package(Threads REQUIRED)
    target_link_libraries(${TOOL_NAME} PRIVATE Threads::Threads)

    if(APPLE)
        target_sources(${TOOL_NAME} PRIVATE plugins/play/nativebuild_macos.cpp)
    else()
        target_sources(${TOOL_NAME} PRIVATE plugins/play/nativebuild_linux.cpp)

        # the c++ runtime goes into the executable like everything else, so it runs on distributions
        # with an older one; the c library and the system's x11 and opengl stay shared
        target_link_options(${TOOL_NAME} PRIVATE -static-libstdc++ -static-libgcc)
    endif()
endif()

# msbuild compiles the sources of one project one after another unless the compiler is told to
# spread them over the cores; --parallel only runs separate projects side by side
if(MSVC)
    target_compile_options(${TOOL_NAME} PRIVATE /MP)
endif()

# the engine's build installs only this component next to the game, not the headers and libraries of
# the dependencies fetched above
install(TARGETS ${TOOL_NAME} RUNTIME DESTINATION . COMPONENT ${TOOL_NAME})
