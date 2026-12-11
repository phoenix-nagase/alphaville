# The boundary between the platform and the game (docs/architecture.md, "The
# platform and the game"): nothing in src/platform/ includes a header of
# the game's (src/game/) or Bellissima's. A quoted include names a header
# of src/platform/ itself, PsyCross's (PsyX/), Dear ImGui's or the
# version's the build writes; none reaches up a folder; none names a header
# src/game/ has. The platform is also compiled with its own folder alone to
# include from (CMakeLists.txt), so a header of the game's would not be
# found; this check says which line it was, and runs without a compiler.
#
#     cmake -DSOURCE=<the checkout> -P tests/boundary.cmake
cmake_minimum_required(VERSION 3.20) # in script mode too: IN_LIST needs policy CMP0057

if(NOT SOURCE)
    get_filename_component(SOURCE "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()
set(platform ${SOURCE}/src/platform)
set(game ${SOURCE}/src/game)

file(GLOB game_headers RELATIVE ${game} ${game}/*.h ${game}/*.inc)
file(GLOB sources ${platform}/*.c ${platform}/*.cpp ${platform}/*.h)
set(broken 0)
set(lines 0)
foreach(source ${sources})
    file(STRINGS ${source} includes REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"]")
    get_filename_component(name ${source} NAME)
    foreach(line ${includes})
        math(EXPR lines "${lines} + 1")
        string(REGEX REPLACE "^[ \t]*#[ \t]*include[ \t]*([<\"])([^>\"]*)[>\"].*$" "\\1;\\2" parts "${line}")
        list(GET parts 0 kind)
        list(GET parts 1 header)
        get_filename_component(base ${header} NAME)
        set(why "")
        if(header MATCHES "\\.\\." OR header MATCHES "(^|/)(game|bellissima|dat00|dat01)/")
            set(why "reaches out of src/platform")
        elseif(base IN_LIST game_headers)
            set(why "names a header of src/game")
        elseif(kind STREQUAL "\"" AND NOT EXISTS ${platform}/${header}
               AND NOT header MATCHES "^PsyX/" AND NOT header MATCHES "^imgui"
               AND NOT header STREQUAL "alphaville_version.h")
            set(why "is not a header of src/platform, PsyCross or Dear ImGui")
        endif()
        if(why)
            message("src/platform/${name}: ${line}: ${why}")
            math(EXPR broken "${broken} + 1")
        endif()
    endforeach()
endforeach()

list(LENGTH sources files)
if(broken)
    message(FATAL_ERROR "boundary: ${broken} of ${lines} includes in src/platform/'s ${files} files cross it")
endif()
message("boundary: ${lines} includes in src/platform/'s ${files} files, none of the game's or Bellissima's")
