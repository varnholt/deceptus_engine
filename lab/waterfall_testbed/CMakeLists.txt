cmake_minimum_required(VERSION 3.24)

project(waterfall_testbed LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

# everything is linked statically, so the testbed is one executable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)

set(BUILD_SHARED_LIBS
    OFF
    CACHE BOOL "" FORCE)
set(SFML_BUILD_SHARED_LIBS
    OFF
    CACHE BOOL "" FORCE)
set(SFML_BUILD_AUDIO
    OFF
    CACHE BOOL "" FORCE)
set(SFML_BUILD_NETWORK
    OFF
    CACHE BOOL "" FORCE)
if(WIN32)
    set(SFML_USE_STATIC_STD_LIBS
        ON
        CACHE BOOL "" FORCE)
endif()

# the same release the engine's desktop build pins
FetchContent_Declare(
    SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.0.2)
FetchContent_MakeAvailable(SFML)

find_package(OpenGL REQUIRED)

get_filename_component(REPOSITORY_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
set(THIRDPARTY_DIRECTORY ${REPOSITORY_DIRECTORY}/thirdparty)
set(IMGUI_DIRECTORY ${THIRDPARTY_DIRECTORY}/imgui)
set(BENCH_CORE_DIRECTORY ${REPOSITORY_DIRECTORY}/tools/bench/core)

# the engine's own map reader, so the testbed sees a level the way the game does
file(GLOB TMX_PARSER_FILES CONFIGURE_DEPENDS ${REPOSITORY_DIRECTORY}/src/framework/tmxparser/*.cpp)

add_executable(
    ${PROJECT_NAME}
    ${TMX_PARSER_FILES}
    ${REPOSITORY_DIRECTORY}/src/framework/tools/assetsource.cpp
    ${REPOSITORY_DIRECTORY}/src/framework/tools/log.cpp
    ${THIRDPARTY_DIRECTORY}/tinyxml2/tinyxml2.cpp
    ${IMGUI_DIRECTORY}/imgui.cpp
    ${IMGUI_DIRECTORY}/imgui_draw.cpp
    ${IMGUI_DIRECTORY}/imgui_tables.cpp
    ${IMGUI_DIRECTORY}/imgui_widgets.cpp
    ${IMGUI_DIRECTORY}/imgui-SFML.cpp
    ${BENCH_CORE_DIRECTORY}/commandline.cpp
    ${BENCH_CORE_DIRECTORY}/theme.cpp
    ${BENCH_CORE_DIRECTORY}/utf8.cpp
    source/framesequence.cpp
    source/framesequence.h
    source/main.cpp
    source/roomscene.cpp
    source/roomscene.h
    source/shaderdocument.cpp
    source/shaderdocument.h
    source/shaderparameters.cpp
    source/shaderparameters.h
    source/testbedwindow.cpp
    source/testbedwindow.h
    source/waterfallshader.cpp
    source/waterfallshader.h)

# c++23 for the testbed's own sources only, sfml picks its own standard
set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)

# development mode makes the engine read loose files instead of its packed archive
target_compile_definitions(${PROJECT_NAME} PRIVATE DEVELOPMENT_MODE
                                                   REPOSITORY_DIRECTORY="${REPOSITORY_DIRECTORY}")

target_include_directories(
    ${PROJECT_NAME} PRIVATE ${REPOSITORY_DIRECTORY}/src ${THIRDPARTY_DIRECTORY} ${IMGUI_DIRECTORY}
                            ${BENCH_CORE_DIRECTORY} source)

target_link_libraries(${PROJECT_NAME} PRIVATE SFML::Graphics SFML::Window SFML::System OpenGL::GL)

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /MP)
endif()
