# PsyCross as a static library, defined by the game as REDRIVER2 does
# (src_rebuild/premake5_psycross.lua there): every source in the submodule,
# its two include folders and SDL2. PsyCross's own CMakeLists.txt globs only
# "*.c", which misses its ".C" files where globbing is case-sensitive (Linux),
# and requires OpenAL, so it is not used.

# PSYCROSS_DIR may name another checkout, to try changes to PsyCross before
# the submodule points at them.
set(PSYCROSS_DIR ${PROJECT_SOURCE_DIR}/extern/PsyCross CACHE PATH "PsyCross's source")

# The submodule is the `present` branch of the port's fork of PsyCross, with
# what the port needs beyond upstream (docs/architecture.md, Open-source
# parts); nothing is patched here.

file(GLOB_RECURSE PSYCROSS_SRCS
    ${PSYCROSS_DIR}/src/*.c ${PSYCROSS_DIR}/src/*.C ${PSYCROSS_DIR}/src/*.cpp)
# macOS and Windows glob without case: "*.c" and "*.C" find the same files.
list(REMOVE_DUPLICATES PSYCROSS_SRCS)

# Sound: PsyCross's SPU in software on SDL's audio (PSYX_SPU_SDL, below), on
# every platform. Its OpenAL backend then compiles to nothing; OpenAL Soft,
# the implementation on Windows and Linux, is LGPL, and Alphaville keeps to
# permissive licenses.

# All of it as C++. REDRIVER2's build leaves the language to the compiler:
# GCC and Clang (Linux, web) take ".C" for C++, MSVC for C. One language on
# every platform keeps the builds alike; PsyCross's own sources need C++
# (LIBAPI.C does not compile as C), and its headers declare the SDK
# extern "C", so the game's C links to it.
set_source_files_properties(${PSYCROSS_SRCS} PROPERTIES LANGUAGE CXX)

add_library(psycross STATIC ${PSYCROSS_SRCS})
# include/psx only for the game, as REDRIVER2 does: its strings.h would hide
# the C library's from PsyCross's own sources.
target_include_directories(psycross
    PUBLIC ${PSYCROSS_DIR}/include
    INTERFACE ${PSYCROSS_DIR}/include/psx
    PRIVATE ${PSYCROSS_DIR}/src)

# Primitives with the console's one-word tags, not PsyCross's wider ones (a
# host pointer, a length and a PGXP index): the game builds its tags and
# packets by the console's sizes and offsets (docs/architecture.md,
# "Primitives"). PGXP needs the wider tags, so it is off too. Sub-pixel
# vertices take its place: polygons are drawn where the GTE projected them,
# not snapped to the console's pixels, when the window is larger than its
# picture (docs/architecture.md, "Resolution").
target_compile_definitions(psycross PUBLIC USE_EXTENDED_PRIM_POINTERS=0 USE_PGXP=0
    USE_SUBPIXEL_VERTICES=1)
target_compile_definitions(psycross PRIVATE PSYX_SPU_SDL)

# CHD images (MAME's compressed disc format) through libchdr, a submodule
# pinned to a release: its static library alone, not its tests or shared
# library. libchdr is BSD-3-Clause, and what it bundles is permissive too:
# the LZMA SDK (public domain), miniz (MIT), zstd (BSD, of its BSD and GPLv2)
# and dr_flac (public domain or MIT-0). PsyCross reads CHD with USE_CHD.
set(LIBCHDR_DIR ${PROJECT_SOURCE_DIR}/extern/libchdr CACHE PATH "libchdr's source")
# A development build's --glyph-sheet writes PNGs with miniz's compression,
# which libchdr leaves out (it only decompresses): on there, by a variable
# its option() takes under CMP0077's new behaviour.
if(ALPHAVILLE_DEVELOPMENT)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(MINIZ_DEFLATE_APIS ON)
endif()
add_subdirectory(${LIBCHDR_DIR} ${CMAKE_BINARY_DIR}/libchdr EXCLUDE_FROM_ALL)
target_link_libraries(psycross PRIVATE chdr-static)
target_compile_definitions(psycross PRIVATE USE_CHD)

# OpenGL ES 3.0 (CMakeLists.txt, ALPHAVILLE_GLES; Android's): PsyCross's
# renderer for it (PSYX_GLES3, include/PsyX/PsyX_render.h), its functions
# from the system's library (libGLESv2 on Linux), WebGL 2 on the web.
if(ALPHAVILLE_GLES)
    target_compile_definitions(psycross PUBLIC PSYX_GLES3)
endif()

if(EMSCRIPTEN)
    # SDL2 from Emscripten's ports.
    target_compile_options(psycross PUBLIC "SHELL:-s USE_SDL=2")
    if(ALPHAVILLE_GLES)
        set(_webgl "SHELL:-s MIN_WEBGL_VERSION=2" "SHELL:-s MAX_WEBGL_VERSION=2" "SHELL:-s FULL_ES3=1")
    else()
        set(_webgl "SHELL:-s FULL_ES2=1")
    endif()
    target_link_options(psycross PUBLIC
        "SHELL:-s USE_SDL=2" ${_webgl} "SHELL:-s ASYNCIFY=1"
        "SHELL:-s ALLOW_MEMORY_GROWTH=1")
elseif(ANDROID)
    # SDL2 built here, from its source (extern/SDL, a submodule only the
    # Android build fetches: docs/android.md), as the shared library its
    # Java activity loads; OpenGL ES 3 from the system, and its log.
    # SDL_DIR may name another copy of the same release.
    set(SDL_DIR ${PROJECT_SOURCE_DIR}/extern/SDL CACHE PATH "SDL2's source (Android)")
    if(NOT EXISTS ${SDL_DIR}/CMakeLists.txt)
        message(FATAL_ERROR "SDL2's source is not in ${SDL_DIR}: "
            "git -c submodule.extern/SDL.update=checkout submodule update --init extern/SDL")
    endif()
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    add_subdirectory(${SDL_DIR} ${CMAKE_BINARY_DIR}/SDL EXCLUDE_FROM_ALL)
    target_link_libraries(psycross PUBLIC SDL2::SDL2 GLESv3 log android ${CMAKE_DL_LIBS})
else()
    find_package(SDL2 CONFIG REQUIRED)
    if(TARGET SDL2::SDL2)
        target_link_libraries(psycross PUBLIC SDL2::SDL2)
    else()
        # Older sdl2-config.cmake files give variables, not a target.
        target_include_directories(psycross PUBLIC ${SDL2_INCLUDE_DIRS})
        target_link_libraries(psycross PUBLIC ${SDL2_LIBRARIES})
    endif()

    find_package(Threads REQUIRED)
    target_link_libraries(psycross PUBLIC Threads::Threads ${CMAKE_DL_LIBS})

    if(ALPHAVILLE_GLES)
        find_library(GLES_LIBRARY GLESv2 REQUIRED)
        target_link_libraries(psycross PUBLIC ${GLES_LIBRARY})
    endif()
endif()

if(WIN32)
    target_compile_definitions(psycross PUBLIC _WINDOWS _CRT_SECURE_NO_WARNINGS)
endif()

if(MSVC)
    target_compile_options(psycross PRIVATE /W1)
else()
    # PsyCross is third-party code: its warnings are not ours to fix here.
    target_compile_options(psycross PRIVATE -w
        $<$<CXX_COMPILER_ID:GNU>:-fpermissive>
        $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wno-c++11-narrowing>)
endif()
