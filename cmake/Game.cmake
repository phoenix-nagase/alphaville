# The game: Bellissima's C, compiled for the host against PsyCross's headers
# once for each release of Ace Combat 2 the build plays (docs/architecture.md,
# "Compiling the game" and "Every release in one binary"). Each release's
# three programs are object libraries of their own, game_<release>_<program>
# (game_usa_boot, game_eur_dat00, ...): the boot program, the game program
# (dat00) and the movie player (dat01). A program two releases have the same
# image of is built once (dat01: Japan's two releases take USA's, France and
# Germany Europe's).
#
# Not built: the SDK's own units (src/lib*.c and their copies in dat00/ and
# dat01/), for which PsyCross stands, and the hand-written assembly, which
# INCLUDE_ASM leaves out (src/game/prelude.h).

set(BELLISSIMA_DIR ${PROJECT_SOURCE_DIR}/extern/bellissima)
set(GAME_DIR ${PROJECT_SOURCE_DIR}/src/game)
set(GAME_BINARY_DIR ${PROJECT_BINARY_DIR}/game)

# The releases, by Bellissima's tags (its docs/regions.md): each one's macro
# (include/common.h), its name for the player, and the date its volume was
# made, which tells the two Japanese releases apart (they have one program
# name); empty where the program's name is enough.
set(GAME_ALL_RELEASES usa eur fra ger jpn jpn1)
set(GAME_usa_REGION REGION_USA)
set(GAME_usa_NAME "USA")
set(GAME_usa_DATE "")
set(GAME_eur_REGION REGION_EUR)
set(GAME_eur_NAME "Europe")
set(GAME_eur_DATE "")
set(GAME_fra_REGION REGION_FRA)
set(GAME_fra_NAME "France")
set(GAME_fra_DATE "")
set(GAME_ger_REGION REGION_GER)
set(GAME_ger_NAME "Germany")
set(GAME_ger_DATE "")
set(GAME_jpn_REGION REGION_JPN)
set(GAME_jpn_NAME "Japan")
set(GAME_jpn_DATE "19970425")
set(GAME_jpn1_REGION REGION_JPN1)
set(GAME_jpn1_NAME "Japan, Rev 1")
set(GAME_jpn1_DATE "19970710")
# Whose build of each program a release takes: its own, but for dat01.
foreach(release ${GAME_ALL_RELEASES})
    set(GAME_${release}_boot ${release})
    set(GAME_${release}_dat00 ${release})
    if(release MATCHES "^(eur|fra|ger)$")
        set(GAME_${release}_dat01 eur)
    else()
        set(GAME_${release}_dat01 usa)
    endif()
endforeach()

# The releases this build plays: all of them unless a smaller set is asked
# for (a quicker development build); a disc of another is refused.
set(ALPHAVILLE_RELEASES "${GAME_ALL_RELEASES}" CACHE STRING
    "The releases the build plays, of usa;eur;fra;ger;jpn;jpn1")
foreach(release ${ALPHAVILLE_RELEASES})
    if(NOT release IN_LIST GAME_ALL_RELEASES)
        message(FATAL_ERROR "ALPHAVILLE_RELEASES: no release ${release} (usa;eur;fra;ger;jpn;jpn1)")
    endif()
endforeach()
if(NOT ALPHAVILLE_RELEASES)
    message(FATAL_ERROR "ALPHAVILLE_RELEASES names no release")
endif()

# Each program: its folder of C in Bellissima and its symbol file in a
# release's config/<release>/.
set(GAME_PROGRAMS boot dat00 dat01)
set(GAME_boot_SRC ${BELLISSIMA_DIR}/src)
set(GAME_boot_SYMBOLS symbol_addrs.txt)
set(GAME_dat00_SRC ${BELLISSIMA_DIR}/src/dat00)
set(GAME_dat00_SYMBOLS symbol_addrs.dat00.txt)
set(GAME_dat01_SRC ${BELLISSIMA_DIR}/src/dat01)
set(GAME_dat01_SYMBOLS symbol_addrs.dat01.txt)

# The builds: each program of each release the build plays, once for the
# releases that share it, as <release>_<program> (usa_dat01 for USA and
# Japan).
set(GAME_BUILDS "")
foreach(release ${ALPHAVILLE_RELEASES})
    foreach(program ${GAME_PROGRAMS})
        set(build ${GAME_${release}_${program}}_${program})
        if(NOT build IN_LIST GAME_BUILDS)
            list(APPEND GAME_BUILDS ${build})
            set(GAME_${build}_RELEASE ${GAME_${release}_${program}})
            set(GAME_${build}_PROGRAM ${program})
        endif()
    endforeach()
endforeach()

# Names the game calls that the host's C library defines: never renamed.
set(GAME_HOST_NAMES
    exit printf sprintf puts putchar memchr memcmp memcpy memmove memset
    strcat strchr strcmp strcpy strlen strncmp strncpy strrchr tolower toupper
    setjmp longjmp abs rand srand)

# ---------------------------------------------------------------------------
# Every release's three programs, one executable (docs/architecture.md). The
# programs were linked apart, and so were the releases: the same names are
# defined in each. Each build's units are compiled with a header that
# renames every name of the game's with the build's release and program
# and two underscores (usa_boot__main, eur_dat00__cdq_state), by a means
# that works the same with MSVC, GCC, Clang and Emscripten. The names are
# those of every release's symbol files, and the functions the port's own
# files of game code define (src/game/replace/, src/game/develop/), but not
# the SDK's (PsyCross's headers) nor the host's C library's. So no name of
# one build's is another's: the programs share memory by address
# (FIXED_RAM), and the port reaches a release's programs through its table
# (src/game/release.h).
#
# The SDK's own internal names in those files (CD_status, _spu_RQ, ...) are
# renamed too where they occur, so each program keeps its own as on the
# console.

set(_game_names "")
foreach(release ${GAME_ALL_RELEASES})
    foreach(program ${GAME_PROGRAMS})
        set(symbols ${BELLISSIMA_DIR}/config/${release}/${GAME_${program}_SYMBOLS})
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${symbols})
        file(STRINGS ${symbols} lines REGEX "^[A-Za-z_][A-Za-z0-9_]* = 0x[0-9A-Fa-f]+;")
        # Each name with its address, for the build's own release below.
        set(GAME_${release}_${program}_LINES "${lines}")
        list(TRANSFORM lines REPLACE "^([A-Za-z_][A-Za-z0-9_]*) = .*$" "\\1")
        list(APPEND _game_names ${lines})
    endforeach()
endforeach()

# The functions the port's own files of game code define (not static): a
# line that starts with the type, then the name, the parameters and the
# brace that opens the body, as the replacements' definitions are found
# below. Their data is not renamed: what those files define for the port to
# read (the counters of a development build, alphaville_* ) is one object
# for every release, the tentative definitions merged as commons and the
# initialised ones marked ALPHAVILLE_SHARED (replace.h).
file(GLOB_RECURSE _game_own CONFIGURE_DEPENDS
    ${GAME_DIR}/replace/*.c ${GAME_DIR}/replace/*.inc
    ${GAME_DIR}/develop/*.c ${GAME_DIR}/develop/*.inc)
foreach(file ${_game_own})
    file(READ ${file} text)
    string(REGEX MATCHALL "\n[A-Za-z_][^\n;{}=#()]*[ \t*][A-Za-z_][A-Za-z0-9_]*[ \t]*\\([^;{}]*\\)[ \t\r\n]*{"
        definitions "\n${text}")
    foreach(definition ${definitions})
        if(definition MATCHES "^\n(static|typedef)[ \t]")
            continue()
        endif()
        string(REGEX MATCH "([A-Za-z_][A-Za-z0-9_]*)[ \t]*\\(" _ "${definition}")
        list(APPEND _game_names ${CMAKE_MATCH_1})
    endforeach()
endforeach()
list(REMOVE_DUPLICATES _game_names)

# The objects shared by SHARES(name) lines (below): one name in every
# release, not renamed.
foreach(file ${_game_own})
    file(STRINGS ${file} shares REGEX "^SHARES\\([A-Za-z_][A-Za-z0-9_]*\\)")
    foreach(share ${shares})
        string(REGEX REPLACE "^SHARES\\(([A-Za-z0-9_]+)\\).*$" "\\1" name "${share}")
        set(_game_keep_${name} 1)
    endforeach()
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
# Each program's main is its own whatever the SDK says, and so is
# PadIdentifier, which PsyCross's libetc.h declares and the boot program's
# commons.c defines (the SDK's variable, which PsyCross does not define).
unset(_game_keep_main)
unset(_game_keep_PadIdentifier)
# The file table, which the port defines for every program
# (src/game/memory.c).
set(_game_keep_D_80016800 1)

set(GAME_NAMES "")
foreach(name ${_game_names})
    if(NOT _game_keep_${name})
        list(APPEND GAME_NAMES ${name})
    endif()
endforeach()
list(LENGTH GAME_NAMES count)
message(STATUS "Game: ${count} names renamed in each build")

foreach(build ${GAME_BUILDS})
    set(text "/* Written by cmake/Game.cmake from every release's symbol files and the\n")
    string(APPEND text "   port's files of game code: the game's names, renamed for the units of\n")
    string(APPEND text "   ${build}. */\n")
    list(JOIN GAME_NAMES "\n" names)
    string(REGEX REPLACE "([^\n]+)" "#define \\1 ${build}__\\1" names "${names}")
    string(APPEND text "${names}\n")
    file(CONFIGURE OUTPUT ${GAME_BINARY_DIR}/${build}/game_renames.h CONTENT "${text}" @ONLY)
endforeach()

# What the port needs to know of each release, from Bellissima's config:
# the boot program's file name and the programs' entry points (region.mk,
# which an EXEC record names), and the boot program's two title images
# (boot.c, boot_image0 and boot_image1), which the matching build writes
# into the C from the player's executable, each from its address to the
# next symbol's: the port reads the same bytes from the disc at run time
# (src/game/assets.c), at these addresses. Written into game_releases.c,
# the table of the releases (src/game/release.h).
set(_game_table "")
set(_game_parts "")
foreach(release ${ALPHAVILLE_RELEASES})
    set(config ${BELLISSIMA_DIR}/config/${release})
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${config}/region.mk)
    file(STRINGS ${config}/region.mk mk REGEX "^[A-Za-z0-9_]+[ \t]*:=")
    foreach(line ${mk})
        string(REGEX MATCH "^([A-Za-z0-9_]+)[ \t]*:=[ \t]*([^ \t#]*)" _ "${line}")
        set(_mk_${CMAKE_MATCH_1} ${CMAKE_MATCH_2})
    endforeach()
    if(NOT _mk_VERSION OR NOT _mk_ENTRY OR NOT _mk_dat00_ENTRY OR NOT _mk_dat01_ENTRY)
        message(FATAL_ERROR "${config}/region.mk lacks VERSION or an entry point")
    endif()

    unset(image0)
    unset(image1)
    set(addresses "")
    foreach(line ${GAME_${release}_boot_LINES})
        string(REGEX MATCH "^([A-Za-z_][A-Za-z0-9_]*) = (0x[0-9A-Fa-f]+)" _ "${line}")
        math(EXPR address "${CMAKE_MATCH_2}")
        list(APPEND addresses ${address})
        if(CMAKE_MATCH_1 STREQUAL "boot_image0")
            set(image0 ${address})
        elseif(CMAKE_MATCH_1 STREQUAL "boot_image1")
            set(image1 ${address})
        endif()
    endforeach()
    if(NOT image0 OR NOT image1)
        message(FATAL_ERROR "No boot_image0 or boot_image1 in ${config}/${GAME_boot_SYMBOLS}")
    endif()
    set(end 0)
    foreach(address ${addresses})
        if(address GREATER image1 AND (end EQUAL 0 OR address LESS end))
            set(end ${address})
        endif()
    endforeach()
    foreach(var image0 image1 end)
        math(EXPR ${var} "${${var}}" OUTPUT_FORMAT HEXADECIMAL)
    endforeach()

    if(release MATCHES "^(eur|fra|ger)$")
        set(pal 1)
    else()
        set(pal 0)
    endif()
    set(boot ${GAME_${release}_boot}_boot)
    set(dat00 ${GAME_${release}_dat00}_dat00)
    set(dat01 ${GAME_${release}_dat01}_dat01)
    string(APPEND _game_table
        "    { \"${release}\", \"${GAME_${release}_NAME}\", \"${_mk_VERSION}\", \"${GAME_${release}_DATE}\", ${pal},\n"
        "      { ${_mk_ENTRY}u, ${_mk_dat00_ENTRY}u, ${_mk_dat01_ENTRY}u }, ${image0}u, ${image1}u, ${end}u,\n"
        "      &alphaville_${boot}, &alphaville_${dat00}, &alphaville_${dat01} },\n")
    foreach(part ${boot} ${dat00} ${dat01})
        if(NOT part IN_LIST _game_parts)
            list(APPEND _game_parts ${part})
        endif()
    endforeach()
endforeach()
set(text "/* Written by cmake/Game.cmake from Bellissima's config/: the releases the\n")
string(APPEND text "   build plays (release.h). */\n#include \"release.h\"\n\n")
foreach(part ${_game_parts})
    string(REGEX MATCH "_(boot|dat00|dat01)$" _ ${part})
    if(CMAKE_MATCH_1 STREQUAL "boot")
        set(type AlphavilleBootPart)
    elseif(CMAKE_MATCH_1 STREQUAL "dat00")
        set(type AlphavilleDat00Part)
    else()
        set(type AlphavilleDat01Part)
    endif()
    string(APPEND text "extern const ${type} alphaville_${part};\n")
endforeach()
list(LENGTH ALPHAVILLE_RELEASES count)
string(APPEND text "\nconst AlphavilleRelease alphaville_releases[] = {\n${_game_table}};\n")
string(APPEND text "const int alphaville_release_count = ${count};\n")
file(CONFIGURE OUTPUT ${GAME_BINARY_DIR}/game_releases.c CONTENT "${text}" @ONLY)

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
#   SHARES(name)     the object `name` the unit defines without a value, one
#                    for every release: not renamed, and defined in the copy
#                    of the unit marked ALPHAVILLE_SHARED_CLEARED, so that the
#                    linker keeps one of the releases' definitions (a large
#                    buffer only the release playing uses, the game
#                    program's heap).
#
# A replacement of something Bellissima no longer has stops the build: here
# when the unit is gone or no longer defines the function, and at the
# REPLACES line (replace.h) when the compiler or the link finds no such
# function.
#
# The heap's blocks at the console's sizes (docs/architecture.md, "The heap
# at the console's sizes"): the game's sys_heap_alloc(SIZE); calls whose
# SIZE has a sizeof, or a macro the port gives another value, are written
# ALPHAVILLE_HEAP_COUNTED(SIZE, CONSOLE); (prelude.h), CONSOLE the same with
# the numbers src/game/console_sizes.txt gives for them, which
# tools/console_sizes.py measures with the console's compiler. A sizeof the
# table does not have stops the build. A call is one line, a statement of
# its own (`p = (T *)sys_heap_alloc(n * sizeof(T));`), as all of the game's
# are.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${GAME_DIR}/console_sizes.txt)
file(STRINGS ${GAME_DIR}/console_sizes.txt lines REGEX "^[^#]")
set(GAME_CONSOLE_SIZE_KEYS "")
set(GAME_CONSOLE_SIZE_VALUES "")
foreach(line ${lines})
    string(REGEX MATCH "^(.*) ([0-9]+)$" _ "${line}")
    list(APPEND GAME_CONSOLE_SIZE_KEYS "${CMAKE_MATCH_1}")
    list(APPEND GAME_CONSOLE_SIZE_VALUES ${CMAKE_MATCH_2})
endforeach()

function(game_heap_counted text_var shown)
    set(text "${${text_var}}")
    string(REGEX MATCHALL "sys_heap_alloc\\([^;\n]*\\)" calls "${text}")
    foreach(call ${calls})
        string(REGEX REPLACE "^sys_heap_alloc\\((.*)\\)$" "\\1" host "${call}")
        set(console "${host}")
        set(counted FALSE)
        string(REGEX MATCHALL "sizeof\\([^()]*\\)" sizes "${host}")
        foreach(size ${sizes})
            # The key as tools/console_sizes.py writes it: one space
            # between words, none before a star.
            string(REGEX REPLACE "^sizeof\\((.*)\\)$" "\\1" type "${size}")
            string(REGEX REPLACE "[ \t\r\n]+" " " type "${type}")
            string(STRIP "${type}" type)
            string(REPLACE " *" "*" type "${type}")
            list(FIND GAME_CONSOLE_SIZE_KEYS "sizeof(${type})" i)
            if(i LESS 0)
                message(FATAL_ERROR
                    "${shown}: ${call}: src/game/console_sizes.txt has no "
                    "sizeof(${type}): run tools/console_sizes.py.")
            endif()
            list(GET GAME_CONSOLE_SIZE_VALUES ${i} value)
            string(REPLACE "${size}" "${value}" console "${console}")
            set(counted TRUE)
        endforeach()
        set(i 0)
        foreach(key ${GAME_CONSOLE_SIZE_KEYS})
            if(NOT key MATCHES "^sizeof\\(" AND console MATCHES "(^|[^A-Za-z0-9_])${key}([^A-Za-z0-9_]|$)")
                list(GET GAME_CONSOLE_SIZE_VALUES ${i} value)
                string(REGEX REPLACE "(^|[^A-Za-z0-9_])${key}([^A-Za-z0-9_]|$)" "\\1${value}\\2"
                    console "${console}")
                set(counted TRUE)
            endif()
            math(EXPR i "${i} + 1")
        endforeach()
        if(counted)
            string(REPLACE "${call};" "ALPHAVILLE_HEAP_COUNTED(${host}, ${console});" text "${text}")
        endif()
    endforeach()
    set(${text_var} "${text}" PARENT_SCOPE)
endfunction()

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
            file(STRINGS ${file} file_marks
                REGEX "^(REPLACES(_UNIT|\\([A-Za-z_][A-Za-z0-9_]*\\))|SHARES\\([A-Za-z_][A-Za-z0-9_]*\\))[ \t]*$")
            if(NOT file_marks)
                message(FATAL_ERROR
                    "${file_shown} has no REPLACES(name), REPLACES_UNIT or SHARES(name) "
                    "line: it must say what it replaces.")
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
            if(mark MATCHES "^SHARES\\(([A-Za-z0-9_]+)\\)")
                # The object's definition at the start of a line: its type,
                # the name, then its size, a comment or the semicolon.
                set(name ${CMAKE_MATCH_1})
                set(definition "\n([A-Za-z_][^\n;{}=#()]*[ \t*]${name}[ \t]*[[;])")
                if(NOT text MATCHES "${definition}")
                    message(FATAL_ERROR
                        "${shown} shares ${name}, which Bellissima's "
                        "${original_shown} does not define (renamed, moved or "
                        "removed?): update the replacement.")
                endif()
                string(REGEX REPLACE "${definition}" "\nALPHAVILLE_SHARED_CLEARED \\1" text "${text}")
                list(APPEND names ${name})
                continue()
            endif()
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
        game_heap_counted(text "${original_shown}")
        string(SUBSTRING "${text}" 1 -1 text)
        set(output ${GAME_BINARY_DIR}/${program}/replace/${unit})
        file(WRITE ${output}.in
            "/* Written by cmake/Game.cmake: Bellissima's ${original_shown} with the\n"
            "   definitions of the functions replaced renamed, the objects shared\n"
            "   marked and the heap's blocks counted at the console's sizes,\n"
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

# Each program's units, with its replacements, then compiled once for each
# build of it: with the release's macro and the build's renames, and its
# part of the release's table (src/game/release_part.c).
foreach(program ${GAME_PROGRAMS})
    file(GLOB sources CONFIGURE_DEPENDS ${GAME_${program}_SRC}/*.c)
    list(FILTER sources EXCLUDE REGEX "/lib[^/]*\\.c$")
    game_replacements(${program} sources)
    # The units not copied for a replacement, copied where their heap's
    # blocks are counted at the console's sizes (above).
    set(counted_sources "")
    foreach(source ${sources})
        string(FIND "${source}" "${GAME_${program}_SRC}/" at)
        if(NOT at EQUAL 0)
            list(APPEND counted_sources ${source})
            continue()
        endif()
        file(READ ${source} text)
        set(before "${text}")
        file(RELATIVE_PATH shown ${BELLISSIMA_DIR} ${source})
        game_heap_counted(text "${shown}")
        if(text STREQUAL before)
            list(APPEND counted_sources ${source})
            continue()
        endif()
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${source})
        get_filename_component(unit ${source} NAME)
        set(output ${GAME_BINARY_DIR}/${program}/counted/${unit})
        file(WRITE ${output}.in
            "/* Written by cmake/Game.cmake: Bellissima's ${shown} with the heap's\n"
            "   blocks counted at the console's sizes. */\n"
            "#line 1 \"${source}\"\n${text}")
        configure_file(${output}.in ${output} COPYONLY)
        list(APPEND counted_sources ${output})
        message(STATUS "Game: ${program}/${unit}: the heap's blocks counted")
    endforeach()
    set(GAME_${program}_SOURCES ${counted_sources})
endforeach()

# A bare return in a function with a result, which the console's compiler
# let pass and France's and Germany's keycfg_calib_update has: an error by
# default in newer compilers (Clang 16, GCC 14), as MSVC's C4716 below.
# GCC 14 names it -Wreturn-mismatch, Clang -Wreturn-type (Clang takes any
# -Wno- it does not know without complaint, so both are given).
include(CheckCCompilerFlag)
check_c_compiler_flag(-Wno-return-mismatch GAME_NO_RETURN_MISMATCH)

set(GAME_LIBRARIES "")
foreach(build ${GAME_BUILDS})
    set(program ${GAME_${build}_PROGRAM})
    set(release ${GAME_${build}_RELEASE})
    string(TOUPPER ${program} upper)

    add_library(game_${build} OBJECT ${GAME_${program}_SOURCES} ${GAME_DIR}/release_part.c)
    list(APPEND GAME_LIBRARIES game_${build})
    # src/game first: prelude.h and the empty assets/ (boot.c). Then the
    # build's renames, Bellissima's include/ and, from psycross, the SDK's.
    target_include_directories(game_${build} PRIVATE
        ${GAME_DIR}
        ${GAME_BINARY_DIR}/${build}
        ${BELLISSIMA_DIR}/include)
    target_compile_definitions(game_${build} PRIVATE ${GAME_${release}_REGION}
        ALPHAVILLE_PROGRAM_${upper} ALPHAVILLE_PART=alphaville_${build})
    if(ALPHAVILLE_DEVELOPMENT)
        target_compile_definitions(game_${build} PRIVATE ALPHAVILLE_DEVELOPMENT)
    endif()
    target_link_libraries(game_${build} PRIVATE psycross)

    if(MSVC)
        # C4716, an error by default: a function with a result returns
        # none, which the console's compiler let pass (the callers ignore
        # it).
        target_compile_options(game_${build} PRIVATE
            /FI${GAME_DIR}/prelude.h /W0 /wd4716)
    else()
        # -fcommon: the game declares its commons in more than one unit as
        # the console's compiler allowed (int x; with no extern), which GCC 10
        # and Clang 11 no longer merge by default. The others keep the
        # console compiler's meaning where the host's would differ: signed
        # char (MIPS), wrapping signed arithmetic, no type-based aliasing.
        target_compile_options(game_${build} PRIVATE
            "SHELL:-include ${GAME_DIR}/prelude.h"
            -fcommon -fsigned-char -fwrapv -fno-strict-aliasing -w)
        if(GAME_NO_RETURN_MISMATCH)
            target_compile_options(game_${build} PRIVATE -Wno-return-mismatch)
        endif()
        target_compile_options(game_${build} PRIVATE -Wno-return-type)
        # Android's C library, fortified (the NDK's -D_FORTIFY_SOURCE=2),
        # declares sprintf and its kind as overloads, which the game's own
        # declarations of them (by the console's types) then clash with.
        if(ANDROID)
            target_compile_options(game_${build} PRIVATE -U_FORTIFY_SOURCE)
        endif()
        # commons.c defines each of the program's commons once, by itself:
        # as ordinary definitions there (the other units' tentative ones
        # merge into them), AddressSanitizer guards them as it does any
        # other variable, which it cannot do for a common symbol.
        set_source_files_properties(${GAME_${program}_SRC}/commons.c
            TARGET_DIRECTORY game_${build} PROPERTIES COMPILE_OPTIONS -fno-common)
    endif()
endforeach()
string(REPLACE ";" " " _game_builds "${GAME_BUILDS}")
message(STATUS "Game: releases ${ALPHAVILLE_RELEASES}, builds ${_game_builds}")
