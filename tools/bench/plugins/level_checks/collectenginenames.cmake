# writes every quoted identifier of the engine's sources into a header, one array entry each. the
# engine reads a map property by its quoted name, so a property the header does not list is read by
# nobody. runs as a script: cmake -DSOURCE_DIRECTORY=<src> -DOUTPUT_FILE=<header> -P <this file>
file(GLOB_RECURSE SOURCE_FILES ${SOURCE_DIRECTORY}/game/*.cpp ${SOURCE_DIRECTORY}/game/*.h
     ${SOURCE_DIRECTORY}/framework/tmxparser/*.cpp ${SOURCE_DIRECTORY}/framework/tmxparser/*.h)

set(ENGINE_NAMES)
foreach(SOURCE_FILE IN LISTS SOURCE_FILES)
    file(READ ${SOURCE_FILE} SOURCE_TEXT)
    string(REGEX MATCHALL "\"[A-Za-z_][A-Za-z0-9_]*\"" SOURCE_NAMES "${SOURCE_TEXT}")
    list(APPEND ENGINE_NAMES ${SOURCE_NAMES})
endforeach()
list(REMOVE_DUPLICATES ENGINE_NAMES)
list(SORT ENGINE_NAMES)
list(JOIN ENGINE_NAMES ",\n   " ENGINE_NAMES)

file(
    WRITE ${OUTPUT_FILE}
    "#pragma once

#include <array>
#include <string_view>

inline constexpr auto engine_names = std::to_array<std::string_view>({
   ${ENGINE_NAMES}
});
")
