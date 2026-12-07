cmake_minimum_required(VERSION 3.20)

# The game's C assumes 32-bit pointers (docs/architecture.md, "Memory"), so
# the first builds are 32-bit: -m32 on Linux, Win32 on Windows (-A Win32),
# and wasm32 on the web, which is 32-bit already. Set before project() so
# that compiler checks and library searches see it.
option(ALPHAVILLE_M32 "Build 32-bit with -m32 (Linux)" OFF)
if(ALPHAVILLE_M32)
    set(CMAKE_C_FLAGS_INIT "-m32")
    set(CMAKE_CXX_FLAGS_INIT "-m32")
    set(CMAKE_EXE_LINKER_FLAGS_INIT "-m32")
    set(CMAKE_SHARED_LINKER_FLAGS_INIT "-m32")
endif()

project(Alphaville C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 11)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(cmake/PsyCross.cmake)

include(cmake/Game.cmake)

# main.c starts PsyCross and the game's programs (src/game/programs.c);
# bios.c has the BIOS calls PsyCross cannot give the game under their own
# names (src/bios.h); disc.c finds and opens the player's disc image;
# prefs.c has the player's folder, input.c the controls and card.c the
# saves, which the game's replaced pad and card code calls (built on every
# host, used where the game links).
add_executable(alphaville src/main.c src/bios.c src/disc.c src/prefs.c src/input.c src/card.c)
target_include_directories(alphaville PRIVATE src/game ${GAME_BINARY_DIR})
target_link_libraries(alphaville PRIVATE psycross)

# The game, where it links (32-bit hosts, cmake/Game.cmake): memory.c has
# the console's memory the game reaches by address, cd.c the CD calls the
# port adapts, frame.c what it does once a frame, assets.c what the game's C
# takes from the disc.
if(GAME_LINKED)
    target_sources(alphaville PRIVATE
        src/game/memory.c src/game/programs.c src/game/cd.c src/game/frame.c
        src/game/assets.c src/game/music.c src/game/movie.c)
    target_compile_definitions(alphaville PRIVATE ALPHAVILLE_GAME)
    target_link_libraries(alphaville PRIVATE game_boot game_dat00 game_dat01)
endif()

# For tests, which cannot listen: a line of the sound's levels once a second.
option(ALPHAVILLE_SOUND_LOG "Print the sound's levels once a second" OFF)
if(ALPHAVILLE_SOUND_LOG)
    target_compile_definitions(alphaville PRIVATE ALPHAVILLE_SOUND_LOG)
endif()

if(EMSCRIPTEN)
    set_target_properties(alphaville PROPERTIES SUFFIX ".html")
    # IDBFS: the player's folder kept in the browser's IndexedDB (src/prefs.c).
    target_link_options(alphaville PRIVATE -lidbfs.js)
endif()

# Not built by default: Bellissima's C against PsyCross's headers, to measure
# what stands between the two (survey/CMakeLists.txt).
add_subdirectory(survey EXCLUDE_FROM_ALL)
