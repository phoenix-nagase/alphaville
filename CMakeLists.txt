cmake_minimum_required(VERSION 3.20)

# A 32-bit build on a 64-bit Linux: -m32. Set before project() so that
# compiler checks and library searches see it. Its doubles in SSE2's
# registers, not the x87's 80 bits, which would round them otherwise than
# every other platform (docs/architecture.md, "The same numbers on every
# platform").
option(ALPHAVILLE_M32 "Build 32-bit with -m32 (Linux)" OFF)
if(ALPHAVILLE_M32)
    set(CMAKE_C_FLAGS_INIT "-m32 -msse2 -mfpmath=sse")
    set(CMAKE_CXX_FLAGS_INIT "-m32 -msse2 -mfpmath=sse")
    set(CMAKE_EXE_LINKER_FLAGS_INIT "-m32")
    set(CMAKE_SHARED_LINKER_FLAGS_INIT "-m32")
endif()

project(Alphaville C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 11)

# Android: everything goes into shared libraries (the game is one,
# CMakeLists.txt below), so position-independent code throughout, and only
# the names they are entered by exported.
if(ANDROID)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    set(CMAKE_C_VISIBILITY_PRESET hidden)
    set(CMAKE_CXX_VISIBILITY_PRESET hidden)
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# The version --version prints and the window's title shows. A release
# build is given it from its tag (-DALPHAVILLE_VERSION=0.1.0, by the release
# workflow); otherwise it is git's description of the checkout at configure
# time (dev-<commit>, or the tag's), or "dev" without git.
set(ALPHAVILLE_VERSION "" CACHE STRING "Version (default: from git)")
if(ALPHAVILLE_VERSION)
    set(ALPHAVILLE_VERSION_TEXT ${ALPHAVILLE_VERSION})
else()
    set(ALPHAVILLE_VERSION_TEXT dev)
    find_package(Git QUIET)
    if(GIT_FOUND)
        execute_process(COMMAND ${GIT_EXECUTABLE} describe --tags --always --dirty
            WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
            OUTPUT_VARIABLE described OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE failed ERROR_QUIET)
        if(NOT failed AND described MATCHES "^v([0-9].*)$")
            set(ALPHAVILLE_VERSION_TEXT ${CMAKE_MATCH_1})
        elseif(NOT failed AND described)
            set(ALPHAVILLE_VERSION_TEXT dev-${described})
        endif()
    endif()
endif()
message(STATUS "Alphaville ${ALPHAVILLE_VERSION_TEXT}")
file(CONFIGURE OUTPUT ${PROJECT_BINARY_DIR}/alphaville_version.h
    CONTENT "/* Written by CMakeLists.txt. */\n#define ALPHAVILLE_VERSION \"@ALPHAVILLE_VERSION_TEXT@\"\n"
    @ONLY)

# A development build: what a player does not need, for those who test the
# port (docs/release.md, "Development builds"): --mission, --finish, F7
# and F8, --press, --shots, --fast, --quit; and the tests (docs/testing.md).
option(ALPHAVILLE_DEVELOPMENT "Development build (--mission, --finish, --press, --shots, --fast, tests)" OFF)

# The same doubles on every platform (docs/architecture.md, "The same
# numbers on every platform"): a multiply and an add each rounded, never
# fused into one (GCC and clang fuse them on ARM64, where x86-64 cannot).
# MSVC fuses nothing without /fp:contract.
if(NOT MSVC)
    add_compile_options(-ffp-contract=off)
endif()

# AddressSanitizer on everything built here, the game's C included: a test
# run then stops at the first read or write outside an object.
option(ALPHAVILLE_ASAN "Build with AddressSanitizer (clang or GCC)" OFF)
if(ALPHAVILLE_ASAN)
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
endif()
# UndefinedBehaviorSanitizer likewise: an index past an array's end, a
# value its type cannot hold, a null pointer used, each reported where it
# happens (a test fails on any report, tests/run.cmake). Not alignment: the
# game's records keep the console's 4-byte placement, which x86-64 and ARM64
# read and write as they are (docs/testing.md).
option(ALPHAVILLE_UBSAN "Build with UndefinedBehaviorSanitizer (clang or GCC)" OFF)
if(ALPHAVILLE_UBSAN)
    add_compile_options(-fsanitize=undefined -fno-sanitize=alignment -fno-omit-frame-pointer)
    add_link_options(-fsanitize=undefined)
endif()
# Poison (docs/testing.md, "With poison"): what is read before it is written
# reads the same wrong bytes on every platform, not zeros on one and old
# memory on another. Locals not given a value start as a pattern (clang's
# and GCC's -ftrivial-auto-var-init=pattern); PsyCross fills every texture
# and buffer it makes without contents with a pattern (PsyX_SetPoison, from
# main.c and the mesh test); and the tests run with the C library's or
# AddressSanitizer's allocations filled likewise (tests/CMakeLists.txt). A
# test whose trace or picture then changes has read something unwritten.
option(ALPHAVILLE_POISON "Poison what is read before it is written: locals, allocations, GPU textures (tests)" OFF)
if(ALPHAVILLE_POISON)
    if(MSVC)
        message(FATAL_ERROR "ALPHAVILLE_POISON needs clang or GCC (-ftrivial-auto-var-init)")
    endif()
    add_compile_options(-ftrivial-auto-var-init=pattern)
    add_compile_definitions(ALPHAVILLE_POISON)
    # macOS's allocator leaves MallocPreScribble's fill out (seen on macOS 15.6: a new block reads 0):
    # there only AddressSanitizer's fills the allocations
    if(APPLE AND NOT ALPHAVILLE_ASAN)
        message(WARNING "ALPHAVILLE_POISON on macOS fills allocations only with ALPHAVILLE_ASAN=ON")
    endif()
endif()
# A release build's debug information, for a crash's stack in the log
# (src/platform/log.c): MSVC's in a .pdb beside the program.
# CI's compiler cache sets CMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded (/Z7,
# in the objects), which a cache can store; /Zi shares one .pdb.
if(MSVC AND NOT CMAKE_MSVC_DEBUG_INFORMATION_FORMAT)
    add_compile_options($<$<CONFIG:Release>:/Zi>)
endif()
# Clang links the sanitizers' runtime into a Linux executable, where its
# tables would sit among the game's data and take the arena past the 16 MB
# a primitive's tag reaches (src/game/memory.c). The shared runtime instead,
# as macOS and GCC have it, found where clang keeps it.
if((ALPHAVILLE_ASAN OR ALPHAVILLE_UBSAN) AND CMAKE_SYSTEM_NAME STREQUAL "Linux"
   AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    foreach(name libclang_rt.asan-${CMAKE_SYSTEM_PROCESSOR}.so libclang_rt.asan.so)
        execute_process(COMMAND ${CMAKE_C_COMPILER} -print-file-name=${name}
                        OUTPUT_VARIABLE sanitizer_runtime OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(IS_ABSOLUTE "${sanitizer_runtime}")
            break()
        endif()
    endforeach()
    if(NOT IS_ABSOLUTE "${sanitizer_runtime}")
        message(FATAL_ERROR "clang's shared sanitizer runtime is not installed")
    endif()
    get_filename_component(sanitizer_runtime_dir "${sanitizer_runtime}" DIRECTORY)
    add_link_options(-shared-libsan "-Wl,-rpath,${sanitizer_runtime_dir}")
endif()

# OpenGL ES 3.0, which Android draws with, on Linux (Mesa's) or the web
# (WebGL 2): PsyCross's renderer for it, and the tests' run of it, where
# there is no phone (docs/android.md). Android draws so without it.
option(ALPHAVILLE_GLES "Draw with OpenGL ES 3.0, as Android does (Linux, web)" OFF)

include(cmake/PsyCross.cmake)

include(cmake/ImGui.cmake)

include(cmake/Game.cmake)

# The executable at a fixed address, on the hosts that would move it: the
# game keeps some addresses in 32 bits (alphaville_ptr32, src/game/memory.c),
# and where the loader places the executable at random above 4 GB (Linux's
# position-independent executables, Windows' address space randomization),
# the low 32 bits of its data's addresses may be the console's
# (docs/architecture.md, "64-bit hosts"). macOS moves it by less than
# 4 GB from 0x100000000, and the web's memory starts at 0.
function(alphaville_fixed_address target)
    if(MSVC)
        target_link_options(${target} PRIVATE /DYNAMICBASE:NO)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_options(${target} PRIVATE -no-pie)
    endif()
endfunction()

# The platform (src/platform/, docs/architecture.md, "The platform and the
# game"): what is not the game's. main.c starts PsyCross and runs the game
# (game.h, what the game gives it); bios.c has the BIOS calls PsyCross
# cannot give the game under their own names (bios.h); disc.c finds and
# opens the player's disc image; prefs.c has the player's folder,
# settings.c its settings (alphaville.cfg), input.c the controls and card.c
# the saves, which the game's replaced pad and card code calls; overlay.cpp
# draws the settings menu and notes over the picture with Dear ImGui;
# log.c the log, trace.c the motion trace. Built apart, with its own folder
# alone to include from: it cannot include a header of the game's or
# Bellissima's (tests/boundary.cmake checks that it names none).
add_library(alphaville_platform OBJECT
    src/platform/main.c src/platform/log.c src/platform/bios.c src/platform/disc.c src/platform/prefs.c
    src/platform/settings.c src/platform/input.c src/platform/card.c src/platform/trace.c
    src/platform/overlay.cpp src/platform/touch.c)
# Android's part (android.c): the image's files as the activity gives them.
if(ANDROID)
    target_sources(alphaville_platform PRIVATE src/platform/android.c)
endif()
target_include_directories(alphaville_platform PRIVATE src/platform ${PROJECT_BINARY_DIR})
target_link_libraries(alphaville_platform PRIVATE psycross imgui)
if(ALPHAVILLE_DEVELOPMENT)
    target_compile_definitions(alphaville_platform PRIVATE ALPHAVILLE_DEVELOPMENT)
endif()

# On Android the game is a shared library, libalphaville.so, which
# libmain.so (android_loader.c), the library SDL's activity starts, loads
# at an address of its choosing (docs/android.md).
if(ANDROID)
    add_library(alphaville SHARED)
    # its own names only, not those of the static libraries in it (libc++)
    target_link_options(alphaville PRIVATE -Wl,--exclude-libs,ALL)
    add_library(main SHARED src/platform/android_loader.c)
    target_link_libraries(main PRIVATE log ${CMAKE_DL_LIBS})
    # libmain.so loads it by name: built with it, and packed beside it.
    add_dependencies(main alphaville)
else()
    add_executable(alphaville)
endif()
target_include_directories(alphaville PRIVATE src/game ${GAME_BINARY_DIR} ${PROJECT_BINARY_DIR})
target_link_libraries(alphaville PRIVATE alphaville_platform psycross imgui)
alphaville_fixed_address(alphaville)

if(MSVC)
    # A window, without a console beside it, keeping main() (not WinMain);
    # main.c attaches to the console it was started from, if any, for its
    # messages and --version.
    set_target_properties(alphaville PROPERTIES WIN32_EXECUTABLE ON)
    target_link_options(alphaville PRIVATE /ENTRY:mainCRTStartup)
    # A crash's stack in the log, by function (src/platform/log.c): DbgHelp walks it,
    # with the program's .pdb, which a release build writes too (the code
    # is the same; /OPT:REF and /OPT:ICF as without /DEBUG) and the package
    # has beside the program.
    target_link_libraries(alphaville PRIVATE dbghelp)
    target_link_options(alphaville PRIVATE $<$<CONFIG:Release>:/DEBUG /OPT:REF /OPT:ICF>)
endif()

# The game (cmake/Game.cmake): game.c gives the platform what is the game's
# (src/platform/game.h), config.c its settings, controls.c its controls;
# memory.c has the console's memory the game reaches by address, cd.c the
# CD calls the port adapts, frame.c what it does once a frame, view.c the
# flight's wide view, assets.c what the game's C takes from the disc,
# extras.c the level select's and the model viewer's requests and what the
# game says of them, extras_menu.cpp their rows in the settings menu;
# models.c reads the player's own aircraft models, glTF through cgltf
# (extern/cgltf, a single header of the release v1.15, MIT; cgltf.c is its
# implementation), and png.c their textures, inflated by miniz (libchdr's);
# release.c the release the disc is, with game_releases.c, the table of the
# releases the build plays, which cmake/Game.cmake writes; kanji.c the
# Kanji ROM's glyphs for Japan's releases, from kanji_shinonome.c, which
# tools/shinonome.py writes.
target_sources(alphaville PRIVATE
    src/game/game.c src/game/config.c src/game/controls.c src/game/extras_menu.cpp
    src/game/cheats_menu.cpp
    src/game/memory.c src/game/programs.c src/game/cd.c src/game/frame.c src/game/clock.c src/game/extras.c
    src/game/models.c src/game/cgltf.c src/game/png.c src/game/timed.c src/game/fine.c src/game/turn.c src/game/fmath.c src/game/view.c src/game/assets.c src/game/music.c src/game/movie.c
    src/game/frame_report.c src/game/release.c ${GAME_BINARY_DIR}/game_releases.c
    src/game/kanji.c src/game/kanji_shinonome.c)
target_link_libraries(alphaville PRIVATE ${GAME_LIBRARIES})
target_include_directories(alphaville PRIVATE extern/cgltf)
# (miniz's header beside its source: libchdr's copy, whichever version)
file(GLOB MINIZ_DIR ${LIBCHDR_DIR}/deps/miniz-*)
target_include_directories(alphaville PRIVATE ${MINIZ_DIR})
target_link_libraries(alphaville PRIVATE miniz)
# develop.c reads a development build's options, which the port's
# development versions of game code (src/game/develop/, cmake/Game.cmake)
# act on.
if(ALPHAVILLE_DEVELOPMENT)
    target_sources(alphaville PRIVATE src/game/develop.c)
    target_compile_definitions(alphaville PRIVATE ALPHAVILLE_DEVELOPMENT)
    if(NOT EMSCRIPTEN AND NOT ANDROID)
        enable_testing()
        add_subdirectory(tests)
    endif()
endif()

# For tests, which cannot listen: a line of the sound's levels once a second.
option(ALPHAVILLE_SOUND_LOG "Print the sound's levels once a second" OFF)
if(ALPHAVILLE_SOUND_LOG)
    target_compile_definitions(alphaville PRIVATE ALPHAVILLE_SOUND_LOG)
endif()

if(EMSCRIPTEN)
    set_target_properties(alphaville PROPERTIES SUFFIX ".html")
    # IDBFS: the player's folder kept in the browser's IndexedDB (src/platform/prefs.c).
    target_link_options(alphaville PRIVATE -lidbfs.js)
endif()

# What a player downloads: install rules and the archive (cmake/Package.cmake);
# on Android the APK, which Gradle makes (android/).
if(NOT ANDROID)
    include(cmake/Package.cmake)
endif()

# Not built by default: Bellissima's C against PsyCross's headers, to measure
# what stands between the two (survey/CMakeLists.txt).
add_subdirectory(survey EXCLUDE_FROM_ALL)
