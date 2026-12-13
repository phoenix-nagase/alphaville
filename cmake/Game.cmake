# The game: Bellissima's C for the USA release (REGION_USA), compiled for the
# host against PsyCross's headers (docs/architecture.md, "Compiling the
# game"). Three object libraries, one per program: game_boot (the boot
# program), game_dat00 (the game program) and game_dat01 (the movie player).
#
# Not built: the SDK's own units (src/lib*.c and their copies in dat00/ and
# dat01/), for which PsyCross stands, and the hand-written assembly, which
# INCLUDE_ASM leaves out (src/game/prelude.h).

set(BELLISSIMA_DIR ${PROJECT_SOURCE_DIR}/extern/bellissima)
set(BELLISSIMA_CONFIG ${BELLISSIMA_DIR}/config/usa)
set(GAME_DIR ${PROJECT_SOURCE_DIR}/src/game)
set(GAME_BINARY_DIR ${PROJECT_BINARY_DIR}/game)

# Each program: its folder of C in Bellissima and its symbol file.
set(GAME_PROGRAMS boot dat00 dat01)
set(GAME_boot_SRC ${BELLISSIMA_DIR}/src)
set(GAME_boot_SYMBOLS ${BELLISSIMA_CONFIG}/symbol_addrs.txt)
set(GAME_dat00_SRC ${BELLISSIMA_DIR}/src/dat00)
set(GAME_dat00_SYMBOLS ${BELLISSIMA_CONFIG}/symbol_addrs.dat00.txt)
set(GAME_dat01_SRC ${BELLISSIMA_DIR}/src/dat01)
set(GAME_dat01_SYMBOLS ${BELLISSIMA_CONFIG}/symbol_addrs.dat01.txt)

# Names the game calls that the host's C library defines: never renamed.
set(GAME_HOST_NAMES
    exit printf sprintf puts putchar memchr memcmp memcpy memmove memset
    strcat strchr strcmp strcpy strlen strncmp strncpy strrchr tolower toupper
    setjmp longjmp abs rand srand)

# ---------------------------------------------------------------------------
# Three programs, one executable (docs/architecture.md). The programs were
# linked apart, and some names are defined in more than one: the copies of
# the CD loader, the CD queue and the card code each program links, and its
# main. Each program's units are compiled with a header that renames those
# names with the program's name and two underscores (boot__main,
# dat00__cdq_state), written here from Bellissima's symbol files: a name in
# the symbol files of two programs or more is renamed in each, unless the
# SDK (PsyCross's headers) or the host's C library has it. No name is at the
# same address in two programs, so none of them is shared.
#
# The SDK's own internal names in those files (CD_status, _spu_RQ, ...) are
# renamed too where they occur, so each program keeps its own as on the
# console.

foreach(program ${GAME_PROGRAMS})
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${GAME_${program}_SYMBOLS})
    file(STRINGS ${GAME_${program}_SYMBOLS} lines
        REGEX "^[A-Za-z_][A-Za-z0-9_]* = 0x[0-9A-Fa-f]+;")
    set(GAME_${program}_NAMES "")
    foreach(line ${lines})
        string(REGEX MATCH "^([A-Za-z_][A-Za-z0-9_]*) = (0x[0-9A-Fa-f]+)" _ "${line}")
        set(name ${CMAKE_MATCH_1})
        if(NOT DEFINED _game_seen_${program}_${name})
            set(_game_seen_${program}_${name} 1)
            list(APPEND GAME_${program}_NAMES ${name})
            if(DEFINED _game_count_${name})
                math(EXPR _game_count_${name} "${_game_count_${name}} + 1")
            else()
                set(_game_count_${name} 1)
            endif()
        endif()
        if(name STREQUAL "_start")
            set(GAME_${program}_START ${CMAKE_MATCH_2})
        endif()
    endforeach()
    if(NOT GAME_${program}_START)
        message(FATAL_ERROR "No _start in ${GAME_${program}_SYMBOLS}")
    endif()
endforeach()

# The SDK's names: every identifier in PsyCross's SDK headers.
file(GLOB _game_sdk_headers ${PSYCROSS_DIR}/include/psx/*.h)
foreach(header ${_game_sdk_headers})
    file(READ ${header} text)
    string(REGEX MATCHALL "[A-Za-z_][A-Za-z0-9_]*" ids "${text}")
    foreach(id ${ids})
        set(_game_keep_${id} 1)
    endforeach()
endforeach()
foreach(id ${GAME_HOST_NAMES})
    set(_game_keep_${id} 1)
endforeach()
# Each program's main is its own whatever the SDK says.
unset(_game_keep_main)

foreach(program ${GAME_PROGRAMS})
    set(text "/* Written by cmake/Game.cmake from ${program}'s symbol file and the\n")
    string(APPEND text "   others: the names ${program} defines that another program defines\n")
    string(APPEND text "   too, renamed for the units of ${program}. */\n")
    set(count 0)
    foreach(name ${GAME_${program}_NAMES})
        if(_game_count_${name} GREATER 1 AND NOT _game_keep_${name})
            string(APPEND text "#define ${name} ${program}__${name}\n")
            set(_game_renamed_${program}_${name} 1)
            math(EXPR count "${count} + 1")
        endif()
    endforeach()
    file(CONFIGURE OUTPUT ${GAME_BINARY_DIR}/${program}/game_renames.h
        CONTENT "${text}" @ONLY)
    message(STATUS "Game: ${program} renames ${count} names")
endforeach()

# The programs' entry points, which the EXEC records the game passes to Exec
# name (src/game/programs.c).
set(text "/* Written by cmake/Game.cmake: each program's entry point (_start). */\n")
foreach(program ${GAME_PROGRAMS})
    string(TOUPPER ${program} upper)
    string(APPEND text "#define ALPHAVILLE_${upper}_START ${GAME_${program}_START}u\n")
endforeach()
file(CONFIGURE OUTPUT ${GAME_BINARY_DIR}/game_programs.h CONTENT "${text}" @ONLY)

# The boot program's two title images (boot.c, boot_image0 and boot_image1),
# which the matching build writes into the C from the player's executable,
# each from its address to the next symbol's: the port reads the same bytes
# from the disc at run time (src/game/assets.c), at these addresses.
file(STRINGS ${GAME_boot_SYMBOLS} lines REGEX "^[A-Za-z_][A-Za-z0-9_]* = 0x[0-9A-Fa-f]+;")
foreach(line ${lines})
    string(REGEX MATCH "^([A-Za-z_][A-Za-z0-9_]*) = (0x[0-9A-Fa-f]+)" _ "${line}")
    if(CMAKE_MATCH_1 STREQUAL "boot_image0")
        set(GAME_BOOT_IMAGE0 ${CMAKE_MATCH_2})
    elseif(CMAKE_MATCH_1 STREQUAL "boot_image1")
        set(GAME_BOOT_IMAGE1 ${CMAKE_MATCH_2})
    endif()
endforeach()
if(NOT GAME_BOOT_IMAGE0 OR NOT GAME_BOOT_IMAGE1)
    message(FATAL_ERROR "No boot_image0 or boot_image1 in ${GAME_boot_SYMBOLS}")
endif()
math(EXPR _game_image1 "${GAME_BOOT_IMAGE1}")
set(_game_end 0)
foreach(line ${lines})
    string(REGEX MATCH "^([A-Za-z_][A-Za-z0-9_]*) = (0x[0-9A-Fa-f]+)" _ "${line}")
    math(EXPR address "${CMAKE_MATCH_2}")
    if(address GREATER _game_image1 AND (_game_end EQUAL 0 OR address LESS _game_end))
        set(_game_end ${address})
    endif()
endforeach()
math(EXPR GAME_BOOT_IMAGES_END "${_game_end}" OUTPUT_FORMAT HEXADECIMAL)
set(text "/* Written by cmake/Game.cmake from the boot program's symbol file: where\n")
string(APPEND text "   its two title images are in the boot executable's memory. */\n")
string(APPEND text "#define ALPHAVILLE_BOOT_IMAGE0 ${GAME_BOOT_IMAGE0}u\n")
string(APPEND text "#define ALPHAVILLE_BOOT_IMAGE1 ${GAME_BOOT_IMAGE1}u\n")
string(APPEND text "#define ALPHAVILLE_BOOT_IMAGES_END ${GAME_BOOT_IMAGES_END}u\n")
file(CONFIGURE OUTPUT ${GAME_BINARY_DIR}/game_assets.h CONTENT "${text}" @ONLY)

# ---------------------------------------------------------------------------
# Replacements (docs/architecture.md, "Replacing game code"): the port's own
# version of a function of the game, or of a whole unit. Each is a file
# src/game/replace/<program>/<unit>.c, named as the unit of Bellissima's it
# stands for, which says what it replaces in lines of its own:
#
#   REPLACES(name)   the function `name` of that unit. A copy of the unit is
#                    compiled with that function's definition renamed
#                    (bellissima__<name>, which the file may still call as
#                    BELLISSIMA(name)) and the file after it, in one unit:
#                    the file sees the unit's types and statics, and defines
#                    `name`, which every call reaches, the unit's own too.
#   REPLACES_UNIT    the whole unit: the file is compiled in its place.
#
# A replacement of something Bellissima no longer has stops the build: here
# when the unit is gone or no longer defines the function, and at the
# REPLACES line (replace.h) when the compiler or the link finds no such
# function.
#
# A development build (ALPHAVILLE_DEVELOPMENT) also takes the files of
# src/game/develop/<program>/, written the same way: what only those who
# test the port use (src/game/develop.c). A unit may have a file in each
# folder: the development file's functions are replaced as well, its file
# after the other.
function(game_replacements program sources_var)
    set(sources ${${sources_var}})
    file(GLOB replacements CONFIGURE_DEPENDS ${GAME_DIR}/replace/${program}/*.c)
    file(GLOB developed CONFIGURE_DEPENDS ${GAME_DIR}/develop/${program}/*.c)
    if(ALPHAVILLE_DEVELOPMENT)
        list(APPEND replacements ${developed})
    endif()
    # The files of each unit, in that order.
    set(units "")
    foreach(replacement ${replacements})
        get_filename_component(unit ${replacement} NAME)
        list(APPEND units ${unit})
        list(APPEND files_${unit} ${replacement})
    endforeach()
    list(REMOVE_DUPLICATES units)
    foreach(unit ${units})
        set(files ${files_${unit}})
        list(GET files 0 replacement)
        file(RELATIVE_PATH shown ${PROJECT_SOURCE_DIR} ${replacement})
        set(original ${GAME_${program}_SRC}/${unit})
        file(RELATIVE_PATH original_shown ${BELLISSIMA_DIR} ${original})
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${files})
        if(NOT EXISTS ${original})
            message(FATAL_ERROR
                "${shown} replaces Bellissima's ${original_shown}, which is not "
                "there (renamed or removed?): move or drop the replacement.")
        endif()
        if(NOT original IN_LIST sources)
            # A unit the port does not build (the SDK's).
            continue()
        endif()

        set(marks "")
        set(includes "")
        foreach(file ${files})
            file(RELATIVE_PATH file_shown ${PROJECT_SOURCE_DIR} ${file})
            file(STRINGS ${file} file_marks REGEX "^REPLACES(_UNIT|\\([A-Za-z_][A-Za-z0-9_]*\\))[ \t]*$")
            if(NOT file_marks)
                message(FATAL_ERROR
                    "${file_shown} has no REPLACES(name) or REPLACES_UNIT line: it must "
                    "say what it replaces.")
            endif()
            list(LENGTH files nfiles)
            if("REPLACES_UNIT" IN_LIST file_marks AND nfiles GREATER 1)
                message(FATAL_ERROR
                    "${file_shown}: REPLACES_UNIT, and another file replaces in the same unit.")
            endif()
            foreach(mark ${file_marks})
                if(mark IN_LIST marks)
                    message(FATAL_ERROR "${file_shown}: ${mark} is in another file of the unit too.")
                endif()
            endforeach()
            list(APPEND marks ${file_marks})
            string(APPEND includes "#include \"${file}\"\n")
        endforeach()
        list(REMOVE_ITEM sources ${original})
        if("REPLACES_UNIT" IN_LIST marks)
            list(LENGTH marks count)
            if(count GREATER 1)
                message(FATAL_ERROR "${shown}: REPLACES_UNIT with other REPLACES lines.")
            endif()
            list(APPEND sources ${replacement})
            message(STATUS "Game: ${program}/${unit} replaced")
            continue()
        endif()

        # A copy of the unit with the definitions of the functions replaced
        # renamed, each after a declaration of its own name, and nothing
        # else: a definition is a line that starts with
        # its type (no parenthesis, brace, semicolon, = or # before the
        # name), then the name, its parameters and the brace that opens its
        # body. Calls keep the name, so every caller reaches the
        # replacement, the unit's own included.
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${original})
        file(READ ${original} text)
        set(text "\n${text}")
        set(names "")
        foreach(mark ${marks})
            string(REGEX REPLACE "^REPLACES\\(([A-Za-z0-9_]+)\\).*$" "\\1" name ${mark})
            set(definition "\n([A-Za-z_][^\n;{}=#()]*[ \t*])${name}([ \t]*\\([^;{}]*\\))([ \t\r\n]*{)")
            if(NOT text MATCHES "${definition}")
                message(FATAL_ERROR
                    "${shown} replaces ${name}, which Bellissima's "
                    "${original_shown} does not define (renamed, moved or "
                    "removed?): update the replacement.")
            endif()
            # Declared under its name, for the unit's callers that follow,
            # then defined as BELLISSIMA(name), which the program's renames
            # reach first (replace.h).
            string(REGEX REPLACE "${definition}"
                "\n\\1${name}\\2; \\1BELLISSIMA(${name})\\2\\3" text "${text}")
            list(APPEND names ${name})
        endforeach()
        string(SUBSTRING "${text}" 1 -1 text)
        set(output ${GAME_BINARY_DIR}/${program}/replace/${unit})
        file(WRITE ${output}.in
            "/* Written by cmake/Game.cmake: Bellissima's ${original_shown} with the\n"
            "   definitions of the functions replaced renamed,\n"
            "   then the replacements. */\n"
            "#line 1 \"${original}\"\n${text}\n"
            "${includes}")
        # Rewritten only when it changes, so that the unit is not rebuilt.
        configure_file(${output}.in ${output} COPYONLY)
        list(APPEND sources ${GAME_BINARY_DIR}/${program}/replace/${unit})
        list(JOIN names ", " names)
        message(STATUS "Game: ${program}/${unit}: ${names} replaced")
    endforeach()
    set(${sources_var} ${sources} PARENT_SCOPE)
endfunction()

foreach(program ${GAME_PROGRAMS})
    file(GLOB sources CONFIGURE_DEPENDS ${GAME_${program}_SRC}/*.c)
    list(FILTER sources EXCLUDE REGEX "/lib[^/]*\\.c$")

    game_replacements(${program} sources)

    add_library(game_${program} OBJECT ${sources})
    # src/game first: prelude.h and the empty assets/ (boot.c). Then the
    # program's renames, Bellissima's include/ and, from psycross, the SDK's.
    target_include_directories(game_${program} PRIVATE
        ${GAME_DIR}
        ${GAME_BINARY_DIR}/${program}
        ${BELLISSIMA_DIR}/include)
    target_compile_definitions(game_${program} PRIVATE REGION_USA)
    if(ALPHAVILLE_DEVELOPMENT)
        target_compile_definitions(game_${program} PRIVATE ALPHAVILLE_DEVELOPMENT)
    endif()
    target_link_libraries(game_${program} PRIVATE psycross)

    if(MSVC)
        # C4716, an error by default: a function with a result returns
        # none, which the console's compiler let pass (the callers ignore
        # it).
        target_compile_options(game_${program} PRIVATE
            /FI${GAME_DIR}/prelude.h /W0 /wd4716)
    else()
        # -fcommon: the game declares its commons in more than one unit as
        # the console's compiler allowed (int x; with no extern), which GCC 10
        # and Clang 11 no longer merge by default. The others keep the
        # console compiler's meaning where the host's would differ: signed
        # char (MIPS), wrapping signed arithmetic, no type-based aliasing.
        target_compile_options(game_${program} PRIVATE
            "SHELL:-include ${GAME_DIR}/prelude.h"
            -fcommon -fsigned-char -fwrapv -fno-strict-aliasing -w)
        # Android's C library, fortified (the NDK's -D_FORTIFY_SOURCE=2),
        # declares sprintf and its kind as overloads, which the game's own
        # declarations of them (by the console's types) then clash with.
        if(ANDROID)
            target_compile_options(game_${program} PRIVATE -U_FORTIFY_SOURCE)
        endif()
        # commons.c defines each of the program's commons once, by itself:
        # as ordinary definitions there (the other units' tentative ones
        # merge into them), AddressSanitizer guards them as it does any
        # other variable, which it cannot do for a common symbol.
        set_source_files_properties(${GAME_${program}_SRC}/commons.c
            TARGET_DIRECTORY game_${program} PROPERTIES COMPILE_OPTIONS -fno-common)
    endif()
endforeach()
