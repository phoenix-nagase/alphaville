# Runs the game once for a test (tests/CMakeLists.txt), on the game's own
# time (--fast), in a folder of its own, and checks what it printed.
#
#   cmake -DALPHAVILLE=... -DWORK=... -DARGS="--mission;5;..." -DEXPECT=...
#         [-DSEQUENCE=...] [-DCHECK=...] [-DSETTINGS=...] [-DBASELINE=...]
#         [-DBASELINE_SETTINGS=...] [-DPREPARE=...] [-DBEFORE=...] [-DDISC=EUR]
#         -P run.cmake
#
# The disc image is ALPHAVILLE_TEST_DISC's (USA's); with DISC, the release's
# own, ALPHAVILLE_TEST_DISC_EUR, _FRA, _GER, _JPN or _JPN1 (docs/testing.md).
# Without one the test is skipped.
# EXPECT is a regular expression the output must match. SEQUENCE, if given,
# is the list of mission ends ("1", "15L" for a landing) the output must
# start with, in that order. CHECK, if given, is a command run afterwards
# with WORK as its last argument, which must succeed. SETTINGS, if given, is
# the list of alphaville.cfg's lines ("widescreen=off") the game starts
# with (docs/settings.md), over the defaults before 1.0 where 1.0's are
# others (dithering=on, the 2D filters nearest, hud=center, framerate,
# drawdistance and retarget the console's), which every run starts with so
# that the tests written for them check what they checked; FRESH, if given,
# starts from 1.0's own defaults instead, without an alphaville.cfg unless
# SETTINGS gives one, as a new install does. PREPARE, if given, is a command run before the
# game with the run's folder of settings as its last argument, to put
# files of the test's there (not the baseline's). BEFORE, if given, is the
# arguments of a run in the same folder of settings before the test's, its
# output in WORK/before.txt (a save written, for the test's run to read
# back). BASELINE, if given, is the arguments of a
# second run, for the check to compare with: its settings in a folder of
# their own (the defaults, or BASELINE_SETTINGS' lines), its output in
# WORK/baseline.txt, and
# WORK/baseline-shots for its frames, if it takes any. Any crash or report from
# AddressSanitizer or UndefinedBehaviorSanitizer fails.

set(disc_var ALPHAVILLE_TEST_DISC)
if(DEFINED DISC AND NOT DISC STREQUAL "USA")
    set(disc_var ALPHAVILLE_TEST_DISC_${DISC})
endif()
if(NOT DEFINED ENV{${disc_var}} OR "$ENV{${disc_var}}" STREQUAL "")
    message("alphaville-test: skipped: ${disc_var} names no disc image")
    return()
endif()
set(disc "$ENV{${disc_var}}")

file(REMOVE_RECURSE ${WORK})
file(MAKE_DIRECTORY ${WORK} ${WORK}/shots ${WORK}/baseline-shots)

# alphaville.cfg in DIR: the lines, after the pinned defaults of the keys
# they do not set (none with FRESH); none at all with FRESH and no lines
set(_pinned dithering=on pictures=nearest text=nearest movies=nearest hud=center
    framerate=console drawdistance=console retarget=original)
function(write_settings dir)
    set(lines ${ARGN})
    if(NOT FRESH)
        foreach(pin IN LISTS _pinned)
            string(REGEX REPLACE "=.*" "" key "${pin}")
            set(given OFF)
            foreach(line IN LISTS ARGN)
                if(line MATCHES "^${key}=")
                    set(given ON)
                endif()
            endforeach()
            if(NOT given)
                list(APPEND lines ${pin})
            endif()
        endforeach()
    endif()
    if(lines)
        file(MAKE_DIRECTORY ${dir})
        list(JOIN lines "\n" text)
        file(WRITE ${dir}/alphaville.cfg "${text}\n")
    endif()
endfunction()

set(ENV{ALPHAVILLE_PREFS} ${WORK}/prefs)
write_settings(${WORK}/prefs ${SETTINGS})
if(DEFINED PREPARE)
    file(MAKE_DIRECTORY ${WORK}/prefs)
    execute_process(COMMAND ${PREPARE} ${WORK}/prefs RESULT_VARIABLE prc)
    if(NOT prc EQUAL 0)
        message(FATAL_ERROR "the test's preparation failed (${prc})")
    endif()
endif()

if(DEFINED BEFORE)
    execute_process(
        COMMAND ${ALPHAVILLE} --fast --disc ${disc} ${BEFORE}
        OUTPUT_VARIABLE fout ERROR_VARIABLE ferr RESULT_VARIABLE frc)
    file(WRITE ${WORK}/before.txt "${fout}${ferr}")
    if(NOT frc EQUAL 0)
        message(FATAL_ERROR "the run before ended with ${frc} (${WORK}/before.txt):\n${ferr}")
    endif()
endif()

execute_process(
    COMMAND ${ALPHAVILLE} --fast --disc ${disc} ${ARGS}
    OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE rc)
file(WRITE ${WORK}/output.txt "${out}${err}")

if(NOT rc EQUAL 0)
    message(FATAL_ERROR "the game ended with ${rc} (${WORK}/output.txt):\n${err}")
endif()

if(DEFINED BASELINE)
    set(ENV{ALPHAVILLE_PREFS} ${WORK}/baseline-prefs)
    write_settings(${WORK}/baseline-prefs ${BASELINE_SETTINGS})
    execute_process(
        COMMAND ${ALPHAVILLE} --fast --disc ${disc} ${BASELINE}
        OUTPUT_VARIABLE bout ERROR_VARIABLE berr RESULT_VARIABLE brc)
    file(WRITE ${WORK}/baseline.txt "${bout}${berr}")
    if(NOT brc EQUAL 0)
        message(FATAL_ERROR "the baseline ended with ${brc} (${WORK}/baseline.txt):\n${berr}")
    endif()
    string(APPEND err "${berr}")
endif()
if("${out}${err}" MATCHES "AddressSanitizer|alphaville: crashed")
    message(FATAL_ERROR "a crash or a memory error (${WORK}/output.txt):\n${err}")
endif()
if("${out}${err}" MATCHES "runtime error: ")
    message(FATAL_ERROR "undefined behaviour (${WORK}/output.txt):\n${err}")
endif()
if(NOT out MATCHES "${EXPECT}")
    message(FATAL_ERROR "the output does not match \"${EXPECT}\" (${WORK}/output.txt)")
endif()

if(DEFINED SEQUENCE)
    string(REGEX MATCHALL "mission [0-9]+('s landing)? ends" ends "${out}")
    set(got "")
    foreach(e IN LISTS ends)
        string(REGEX REPLACE "mission ([0-9]+)('s landing)? ends" "\\1" n "${e}")
        if(e MATCHES "landing")
            string(APPEND n "L")
        endif()
        list(APPEND got ${n})
    endforeach()
    list(LENGTH SEQUENCE want_n)
    list(LENGTH got got_n)
    if(got_n LESS want_n)
        message(FATAL_ERROR "mission ends ${got}, not ${SEQUENCE} (${WORK}/output.txt)")
    endif()
    list(SUBLIST got 0 ${want_n} head)
    if(NOT head STREQUAL SEQUENCE)
        message(FATAL_ERROR "mission ends ${got}, not ${SEQUENCE} (${WORK}/output.txt)")
    endif()
endif()

if(DEFINED CHECK)
    execute_process(COMMAND ${CHECK} ${WORK} OUTPUT_VARIABLE cout ERROR_VARIABLE cerr RESULT_VARIABLE crc)
    message("${cout}${cerr}")
    if(NOT crc EQUAL 0)
        message(FATAL_ERROR "the check failed (${WORK})")
    endif()
endif()
