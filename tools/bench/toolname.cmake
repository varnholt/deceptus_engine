# the tool's name, set here and nowhere else: the executable, its command line, its settings folder
# and every text that names the tool derive from it through core/toolname.h.in, and the engine's
# root CMakeLists.txt reads it from here to build the tool next to the game. the files that cannot
# read it are listed in README.md
set(TOOL_NAME bench)
