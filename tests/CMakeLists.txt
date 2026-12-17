# The development build's tests (docs/testing.md). The game's runs need the
# player's disc image, named by ALPHAVILLE_TEST_DISC when ctest runs (USA's;
# the release-* tests take the other releases' from ALPHAVILLE_TEST_DISC_EUR
# and the like); without it they are skipped.

# The port's own code, without the game or a disc: the player's folder, the
# memory card's files, the console's addresses, controls.cfg, the logic's
# clock and the times it opens, the readers of the player's models.
add_executable(alphaville_unit unit.c ${PROJECT_SOURCE_DIR}/src/platform/card.c
    ${PROJECT_SOURCE_DIR}/src/platform/prefs.c ${PROJECT_SOURCE_DIR}/src/platform/log.c
    ${PROJECT_SOURCE_DIR}/src/platform/settings.c ${PROJECT_SOURCE_DIR}/src/platform/trace.c
    ${PROJECT_SOURCE_DIR}/src/platform/touch.c
    ${PROJECT_SOURCE_DIR}/src/game/controls.c ${PROJECT_SOURCE_DIR}/src/game/memory.c
    ${PROJECT_SOURCE_DIR}/src/game/clock.c
    ${PROJECT_SOURCE_DIR}/src/game/timed.c
    ${PROJECT_SOURCE_DIR}/src/game/fine.c
    ${PROJECT_SOURCE_DIR}/src/game/turn.c
    ${PROJECT_SOURCE_DIR}/src/game/fmath.c
    ${PROJECT_SOURCE_DIR}/src/game/models.c ${PROJECT_SOURCE_DIR}/src/game/cgltf.c
    ${PROJECT_SOURCE_DIR}/src/game/png.c)
target_include_directories(alphaville_unit PRIVATE ${PROJECT_SOURCE_DIR}/src/platform ${PROJECT_SOURCE_DIR}/src/game
    ${PROJECT_BINARY_DIR} ${PROJECT_SOURCE_DIR}/extern/cgltf ${MINIZ_DIR})
if(MSVC)
    target_link_libraries(alphaville_unit PRIVATE dbghelp)
endif()
target_link_libraries(alphaville_unit PRIVATE psycross miniz)
alphaville_fixed_address(alphaville_unit)
add_test(NAME unit-clean COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_CURRENT_BINARY_DIR}/work/unit)
add_test(NAME unit COMMAND alphaville_unit ${CMAKE_CURRENT_BINARY_DIR}/work/unit)
set_tests_properties(unit-clean PROPERTIES FIXTURES_SETUP unit-work)
set_tests_properties(unit PROPERTIES FIXTURES_REQUIRED unit-work)

# The boundary between the platform and the game (tests/boundary.cmake):
# nothing in src/platform/ includes a header of the game's or Bellissima's.
add_test(NAME boundary COMMAND ${CMAKE_COMMAND} -DSOURCE=${PROJECT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/boundary.cmake)

# PsyCross's meshes, without the game or a disc (tests/mesh.c): polygons
# given in the camera's space land where the same polygons fall projected
# by the geometry coprocessor, by the motion trace's corners (mesh), and by
# the pixels drawn in a hidden window, where one crossing the near plane is
# clipped, not dropped (mesh-gpu; skipped where no window opens).
add_executable(alphaville_mesh mesh.c)
if(MSVC)
    target_link_libraries(alphaville_mesh PRIVATE dbghelp)
    # its .pdb, for a crash's dump (PsyCross writes mesh.dmp) to be read
    target_link_options(alphaville_mesh PRIVATE $<$<CONFIG:Release>:/DEBUG /OPT:REF /OPT:ICF>)
endif()
target_link_libraries(alphaville_mesh PRIVATE psycross)
alphaville_fixed_address(alphaville_mesh)
add_test(NAME mesh-work COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/work/mesh)
add_test(NAME mesh COMMAND alphaville_mesh ${CMAKE_CURRENT_BINARY_DIR}/work/mesh)
add_test(NAME mesh-gpu COMMAND alphaville_mesh ${CMAKE_CURRENT_BINARY_DIR}/work/mesh --gpu)
set_tests_properties(mesh-work PROPERTIES FIXTURES_SETUP mesh-work)
set_tests_properties(mesh mesh-gpu PROPERTIES FIXTURES_REQUIRED mesh-work)
set_tests_properties(mesh-gpu PROPERTIES SKIP_REGULAR_EXPRESSION "alphaville-test: skipped")

set(_work ${CMAKE_CURRENT_BINARY_DIR}/work)

# The game started as tests/run.cmake starts it, without the disc: on an
# image of another volume, in a folder named with spaces and parentheses
# (tests/disc_refused.py). It must open its log, take the options, read
# the image through its cue sheet and refuse it, its message read from
# the pipes, then end with 1: what every run of the game passes through.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME disc-refused COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/disc_refused.py
        $<TARGET_FILE:alphaville> ${_work}/disc-refused)
endif()

# PsyCross's libgte tables, without the game or a disc (tests/gte_tables.py):
# each one the copy the game links, as Bellissima has it.
if(Python3_FOUND)
    add_test(NAME gte-tables COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/gte_tables.py ${PROJECT_SOURCE_DIR})
endif()

# PsyCross's fragment shaders take their derivatives (dFdx, dFdy, the
# mipmapped copies' level) before anything is discarded, where OpenGL ES
# defines them, without the game or a disc (tests/shader_order.py).
if(Python3_FOUND)
    add_test(NAME shader-order COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/shader_order.py ${PROJECT_SOURCE_DIR})
endif()

# The console's sizes the build counts the heap's blocks at, without the
# game or a disc (tools/console_sizes.py --check): src/game/console_sizes.txt
# what clang, for the console's processor, measures in Bellissima's units.
find_program(ALPHAVILLE_CLANG clang)
if(Python3_FOUND AND ALPHAVILLE_CLANG)
    add_test(NAME console-sizes COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/console_sizes.py --check
        --bellissima ${BELLISSIMA_DIR})
endif()

# Start alone skips the opening. Without it the briefing lasts over a minute.
add_test(NAME opening-skip COMMAND ${CMAKE_COMMAND}
    -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/opening-skip
    "-DARGS=--press;cross:3,start:5;--quit;45"
    "-DEXPECT=mission 1 flies"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

# The campaign from a fresh start, nobody at the keys: every flight won five
# seconds in, the first choice of every menu. Its first branches give these
# missions, the landings of 15 and 30, then the ending, the title and a new
# campaign's first mission.
add_test(NAME campaign COMMAND ${CMAKE_COMMAND}
    -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/campaign
    "-DARGS=--finish;won:5;--press;cross:3,start:5;--quit;1250"
    "-DEXPECT=s: quit"
    "-DSEQUENCE=1;2;3;4;6;7;9;10;12;13;15;15L;16;17;19;22;25;28;30;30L;31;1"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

# Every mission from the FREE MISSION list, won: through its briefing and
# aircraft selection (mission-N), and straight into its flight (fly-N).
foreach(n RANGE 1 33)
    if(n EQUAL 14 OR n EQUAL 18 OR n EQUAL 20)
        continue()
    endif()
    add_test(NAME mission-${n} COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/mission-${n}
        "-DARGS=--mission;${n};--finish;won:5;--press;cross:3,start:5;--quit;60"
        "-DEXPECT=mission ${n} flies, its targets.*mission ${n} ends as won"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME fly-${n} COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/fly-${n}
        "-DARGS=--mission;${n};--fly;--finish;won:5;--quit;30"
        "-DEXPECT=mission ${n} flies, its targets.*mission ${n} ends as won"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
endforeach()

# The radar's frame meets its dark square at every window size, a flight
# frame taken at each (tests/radar_edges.py): integer and other scales of
# the 320x240 picture, a square and a tall window, where it keeps 4:3, and
# wide windows, where the flight is wider.
if(Python3_FOUND)
    foreach(size 320x240 640x480 960x720 1000x750 1280x960 960x960 720x1280 1920x1080 2560x1080)
        add_test(NAME radar-${size} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/radar-${size}
            "-DARGS=--mission;1;--fly;--window;${size};--shots;${_work}/radar-${size}/shots:8.5;--quit;9"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/radar_edges.py"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # In a 16:9 window the flight fills the window, its margins showing the
    # world; with widescreen=off it keeps 4:3, with black bars at the sides,
    # and in a tall window above and below; with it on it fills tall, square,
    # 32:9 and 48:9 windows too, the tall and square ones with rows above and
    # below (tests/wide_edges.py).
    foreach(test on:1920x1080:on off:1920x1080:off on:720x1280:tall off:720x1280:tall-off on:960x960:square on:3840x1080:32x9 on:5760x1080:48x9)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 mode)
        list(GET parts 1 size)
        list(GET parts 2 kind)
        set(name widescreen-${kind})
        add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${name}
            "-DARGS=--mission;1;--fly;--window;${size};--shots;${_work}/${name}/shots:8.5;--quit;9"
            "-DSETTINGS=widescreen=${mode}"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/wide_edges.py;${mode}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # The sky in a wide window while the aircraft rolls: the shaded band's
    # rows on the clouds' line and reaching past the view at both ends, and
    # the flat top past the view's corners, at 21:9 and 48:9; and in a tall
    # window and the 48:9 one while it climbs and rolls (tests/sky_wide.py,
    # tests/scripts/sky-roll.txt, sky-climb.txt).
    foreach(test 2520x1080:sky-wide-21x9:sky-roll 5760x1080:sky-wide-48x9:sky-roll 720x1280:sky-tall-9x16:sky-climb 5760x1080:sky-climb-48x9:sky-climb)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 size)
        list(GET parts 1 name)
        list(GET parts 2 script)
        add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${name}
            "-DARGS=--mission;1;--fly;--window;${size};--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/${script}.txt;--trace-motion;${_work}/${name}/motion.txt:140:150;--quit;9"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/sky_wide.py;${size}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # The menus in a wide view: the campaign's start, from the boot through
    # the title, skipping the opening briefing, to the hangar, mission 1 and its
    # debriefing, in a window of each shape, with widescreen=on and off
    # (tests/menus_wide.py); in the wide windows the hangar's frames traced,
    # its stat bars checked, with hud=center and (menus-bars-*) hud=edges.
    foreach(_shape 16x9:1280x720:wide:center 21x9:1680x720:wide:center 9x16:540x960:tall:- 4x3:960x720:square:-
                   16x9:1280x720:wide:edges 21x9:1680x720:wide:edges)
        string(REPLACE ":" ";" _shape ${_shape})
        list(GET _shape 0 _name)
        list(GET _shape 1 _size)
        list(GET _shape 2 _kind)
        list(GET _shape 3 _hud)
        set(_menus "--window;${_size};--finish;won:5;--press;cross:3,start:5;--quit;65")
        set(_test menus-wide-${_name})
        set(_args "${_menus}")
        set(_base "${_menus}")
        set(_check "${_kind}")
        if(NOT _hud STREQUAL "-")
            if(_hud STREQUAL "edges")
                set(_test menus-bars-${_name})
            endif()
            set(_args "${_menus};--trace-menus;--trace-motion;${_work}/${_test}/motion.txt:1400:400")
            set(_base "${_menus};--trace-menus;--trace-motion;${_work}/${_test}/baseline-motion.txt:1400:400")
            set(_check "${_kind};${_hud}")
        else()
            set(_hud center)
        endif()
        add_test(NAME ${_test} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${_test}
            "-DARGS=${_args}"
            "-DBASELINE=${_base}"
            "-DSETTINGS=widescreen=on;hud=${_hud}" "-DBASELINE_SETTINGS=widescreen=off;hud=${_hud}"
            "-DEXPECT=mission 1 ends as won"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/menus_wide.py;${_check}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The hangar's stat bars after two flights: the campaign to the hangar
    # before mission 3, where the flights' HUD had left its anchors' ranges
    # over the bars' packets, with hud=edges and center, at framerate=console
    # and display (120 a second), the hangar's frames traced: the bars steady
    # where the hud setting puts them (tests/hangar_bars.py).
    foreach(_case edges:console:4600:250 center:console:4600:250 edges:display:9250:400 center:display:9250:400)
        string(REPLACE ":" ";" _case ${_case})
        list(GET _case 0 _hud)
        list(GET _case 1 _rate)
        list(GET _case 2 _start)
        list(GET _case 3 _count)
        set(_test menus-bars-later-${_hud})
        set(_extra "")
        if(_rate STREQUAL "display")
            set(_test ${_test}-display)
            set(_extra "--menus-rate;120;")
        endif()
        add_test(NAME ${_test} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${_test}
            "-DARGS=--window;1280x720;--finish;won:5;--press;cross:3,start:5;--quit;129;${_extra}--trace-menus;--trace-motion;${_work}/${_test}/motion.txt:${_start}:${_count}"
            "-DSETTINGS=widescreen=on;hud=${_hud};framerate=${_rate}"
            "-DEXPECT=mission 3 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/hangar_bars.py;${_hud};1280x720"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # The menus at the display's rate: the campaign's start, as above, with
    # framerate=interpolation on a display of 60, 120 and 144 frames a second,
    # against framerate=console; and the motion of the menus' frames at 120
    # against the console's over the same time, and their frames between
    # against the updates' (tests/menus_rate.py).
    set(_menus "--finish;won:5;--press;cross:3,start:5;--quit;65")
    foreach(_rate 60 120 144)
        add_test(NAME menus-rate-${_rate} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/menus-rate-${_rate}
            "-DARGS=${_menus};--menus-rate;${_rate}"
            "-DBASELINE=${_menus}"
            "-DSETTINGS=framerate=interpolation" "-DBASELINE_SETTINGS=framerate=console"
            "-DEXPECT=mission 1 ends as won"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/menus_rate.py;${_rate}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # Change aircraft during the motion trace so it covers the hangar.
    set(_hangar "--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/menus-hangar.txt;--quit;43")
    add_test(NAME menus-rate-motion COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/menus-rate-motion
        "-DARGS=${_hangar};--menus-rate;120;--trace-menus;--trace-motion;${_work}/menus-rate-motion/motion.txt:3200:600"
        "-DBASELINE=${_hangar};--trace-menus;--trace-motion;${_work}/menus-rate-motion/baseline-motion.txt:1600:300"
        "-DSETTINGS=framerate=interpolation" "-DBASELINE_SETTINGS=framerate=console"
        "-DEXPECT=s: quit"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/menus_rate.py;motion"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The title's OPTION menu at 240 a second, its highlight moving through
    # the entries, then framerate=console set there (tests/menus_rate.py).
    add_test(NAME menus-rate-options COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/menus-rate-options
        "-DARGS=--title;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/menus-options.txt;--quit;24;--menus-rate;240;--trace-menus;--trace-motion;${_work}/menus-rate-options/motion.txt:0:7000"
        "-DSETTINGS=framerate=interpolation"
        "-DEXPECT=s: quit"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/menus_rate.py;options"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The menus' models at 240 frames a second drawn by their depths: the
    # hangar's aircraft as it is changed and KEY CONFIG's controller as it
    # tilts, their faces no longer changing places from one update to the
    # next, against depthbuffer=off's, the game's order (tests/menus_models.py).
    add_test(NAME menus-models-hangar COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/menus-models-hangar
        "-DARGS=${_hangar};--menus-rate;240;--trace-menus;--trace-motion;${_work}/menus-models-hangar/motion.txt:6600:1200"
        "-DBASELINE=${_hangar};--menus-rate;240;--trace-menus;--trace-motion;${_work}/menus-models-hangar/baseline-motion.txt:6600:1200"
        "-DSETTINGS=framerate=interpolation;depthbuffer=on" "-DBASELINE_SETTINGS=framerate=interpolation;depthbuffer=off"
        "-DEXPECT=s: quit"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/menus_models.py;hangar"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME menus-models-keycfg COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/menus-models-keycfg
        "-DARGS=--title;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/menus-keycfg.txt;--quit;18;--menus-rate;240;--trace-menus;--trace-motion;${_work}/menus-models-keycfg/motion.txt:3500:700"
        "-DBASELINE=--title;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/menus-keycfg.txt;--quit;18;--menus-rate;240;--trace-menus;--trace-motion;${_work}/menus-models-keycfg/baseline-motion.txt:3500:700"
        "-DSETTINGS=framerate=interpolation;depthbuffer=on" "-DBASELINE_SETTINGS=framerate=interpolation;depthbuffer=off"
        "-DEXPECT=s: quit"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/menus_models.py;keycfg"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The ground the map is drawn from stays inside the game's grid in the
    # widest view, at every heading (tests/map_grid.py).
    add_test(NAME map-grid COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/map-grid
        "-DARGS=--mission;1;--fly;--window;5760x1080;--quit;6"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/map_grid.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # A flight flown by the script's own game controller, with the state
    # and the camera logged (tests/pad_script.py).
    add_test(NAME pad-script COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/pad-script
        "-DARGS=--mission;1;--fly;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/pad-pitch.txt;--log;state,camera;--quit;9"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/pad_script.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The touch controls by the script's fingers, against the same moves of
    # the script's game controller (tests/touch.py).
    set(_touch "--mission;1;--fly;--log;state,camera;--quit;11;--script")
    add_test(NAME touch COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/touch
        "-DARGS=${_touch};${CMAKE_CURRENT_SOURCE_DIR}/scripts/touch.txt"
        "-DBASELINE=${_touch};${CMAKE_CURRENT_SOURCE_DIR}/scripts/touch-baseline.txt"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/touch.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # touch = always: the controls shown with the game controller connected
    # (the baseline's script), from the start, and taking the fingers.
    add_test(NAME touch-always COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/touch-always
        "-DARGS=${_touch};${CMAKE_CURRENT_SOURCE_DIR}/scripts/touch-baseline.txt"
        "-DSETTINGS=touch=always"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/touch.py;always"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The GL context lost and made again twice in a flight, against a run
    # without (tests/context.py).
    set(_context "--mission;1;--fly;--window;640x480;--log;state;--quit;7.6;--script")
    add_test(NAME context COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/context
        "-DARGS=${_context};${CMAKE_CURRENT_SOURCE_DIR}/scripts/context.txt;--shots;${_work}/context/shots:0.5:4"
        "-DBASELINE=${_context};${CMAKE_CURRENT_SOURCE_DIR}/scripts/context-baseline.txt;--shots;${_work}/context/baseline-shots:0.5:4"
        "-DSETTINGS=text=scale2x"
        "-DBASELINE_SETTINGS=text=scale2x"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/context.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The analog throttle, in the modern preset: the speed rises as fast as
    # the trigger is pulled (tests/throttle.py).
    add_test(NAME throttle COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/throttle
        "-DARGS=--mission;1;--fly;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/throttle.txt;--log;speed;--quit;19"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/throttle.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The map with hud=edges, the window resized while flying: the map's
    # drawing area, moved to the window's corner, drawn on screen, never off
    # screen into VRAM past its edges (which wrote over the memory after it).
    add_test(NAME map-resize COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/map-resize
        "-DARGS=--mission;2;--fly;--window;1280x960;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/map-resize.txt;--quit;18"
        "-DSETTINGS=hud=edges"
        "-DEXPECT=: 0 drawings off screen past VRAM's edges"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The look and the target view, in the modern preset; and the game's
    # state the same as without them (tests/look.py).
    set(_look "--mission;1;--fly;--log;state,camera;--quit;27;--script")
    add_test(NAME look COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/look
        "-DARGS=${_look};${CMAKE_CURRENT_SOURCE_DIR}/scripts/look.txt"
        "-DBASELINE=${_look};${CMAKE_CURRENT_SOURCE_DIR}/scripts/look-baseline.txt"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/look.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # Every setting changed during a flight, each way: in effect at the next
    # frame (or step of the game's), what it changes shown there, saved,
    # and the game's state the same as without the changes; the settings'
    # keys and the menu by the keyboard, the game given nothing while it is
    # open (tests/settings.py).
    set(_settings "--mission;1;--fly;--window;1280x720;--log;state,settings;--quit;28;--script")
    add_test(NAME settings COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/settings
        "-DARGS=${_settings};${CMAKE_CURRENT_SOURCE_DIR}/scripts/settings.txt"
        "-DBASELINE=${_settings};${CMAKE_CURRENT_SOURCE_DIR}/scripts/settings-baseline.txt"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/settings.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The picture filters (tests/filters.py): the menus' pictures with
    # pictures=scale2x through mission 1's briefing, flight and debriefing
    # (filtered in the menus, not in the flight; the state the same); the
    # text with text=scale2x through the same (filtered in the menus and
    # in the flight, the pictures not; the state the same), against
    # text=nearest, which filters none; and the movie after the logos with
    # movies=bicubic (its two halves filtered in every frame).
    set(_pictures "--mission;1;--window;1440x1080;--finish;won:5;--press;cross:3,start:5;--quit;75;--log;state,filters")
    add_test(NAME filters-pictures COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/filters-pictures
        "-DARGS=${_pictures}"
        "-DSETTINGS=pictures=scale2x"
        "-DBASELINE=${_pictures}"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/filters.py;pictures"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME filters-text COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/filters-text
        "-DARGS=${_pictures}"
        "-DSETTINGS=text=scale2x"
        "-DBASELINE=${_pictures}"
        "-DBASELINE_SETTINGS=text=nearest"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/filters.py;text"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME filters-movies COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/filters-movies
        "-DARGS=--window;1440x1080;--quit;30;--log;filters"
        "-DSETTINGS=movies=bicubic"
        "-DBASELINE=--window;1440x1080;--quit;30;--log;filters"
        "-DEXPECT=alphaville"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/filters.py;movies"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The draw distance (drawdistance=far, farther; tests/distance.py): missions
    # 1 (an interception over the sea), 16 (the canyon) and 8 (the attack
    # on a mine: buildings and ground units), shooting (tests/scripts/combat.txt), with the setting
    # and without: the game's state the same, ground, map objects and
    # models drawn past the console's distances with it and none without,
    # no mesh left out (mission 16's flight ends in the canyon's wall ten
    # seconds in: eight digests). Mission 1 again with the console's shading and
    # order (the fog by the palettes' copies, the order table alone), and
    # flown up to the game's ceiling (tests/scripts/ceiling.txt), for the
    # high ground's pattern past the console's distance.
    foreach(test 1:farther:models 16:far:ground 8:farther:objects,models palettes:far:models high:farther:high)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 _name)
        list(GET parts 1 _value)
        list(GET parts 2 _wants)
        string(REPLACE "," ";" _wants "${_wants}")
        set(_mission ${_name})
        set(_with "distance=${_value}")
        set(_script combat.txt)
        if(_name STREQUAL "high")
            # up to the game's ceiling and level again: the high ground's
            # pattern past the console's distance
            set(_mission 1)
            set(_script ceiling.txt)
        endif()
        unset(_without)
        if(_name STREQUAL "palettes")
            set(_mission 1)
            set(_with "distance=${_value};pixellighting=off;depthbuffer=off")
            set(_without "-DBASELINE_SETTINGS=pixellighting=off;depthbuffer=off")
        endif()
        set(_distance "--mission;${_mission};--fly;--quit;20;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/${_script};--log;state,settings")
        add_test(NAME distance-${_name} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/distance-${_name}
            "-DARGS=${_distance}"
            "-DBASELINE=${_distance}"
            "-DSETTINGS=${_with}" ${_without}
            "-DEXPECT=mission ${_mission} flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/distance.py;${_wants}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # console-NAME (tests/console_traces.py): a mission's flight against a
    # trace of the console's own game that an emulator recorded
    # (tests/console/NAME.txt: N.txt with nobody at the keys, N-WHAT.txt
    # with a recorded controller), played with the same controller from the
    # same start (--movie, the reference itself: the seed, and the words of
    # the console's leftover memory the flight reads): the state, the actors
    # and their target records the console's at every step the reference
    # keeps. Mission 10's again with steps half the game's, the controller
    # at the game's steps.
    file(GLOB _references ${CMAKE_CURRENT_SOURCE_DIR}/console/*.txt)
    foreach(_ref ${_references})
        get_filename_component(_name ${_ref} NAME_WE)
        string(REGEX MATCH "^[0-9]+" _mission ${_name})
        set(_kinds console)
        if(_name STREQUAL "10")
            list(APPEND _kinds half)
        endif()
        foreach(_kind ${_kinds})
            set(_trace "--mission;${_mission};--fly;--quit;100;--movie;${_ref};--log;trace;--trace-every;150")
            set(_test console-${_name})
            if(_kind STREQUAL "half")
                set(_trace "${_trace};--logic-dt;1/2;--pad-steps")
                set(_test console-${_name}-half)
            endif()
            add_test(NAME ${_test} COMMAND ${CMAKE_COMMAND}
                -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${_test}
                "-DARGS=${_trace}"
                "-DEXPECT=mission ${_mission} flies"
                "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/console_traces.py;${_ref}"
                -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
        endforeach()
    endforeach()
    # retarget (tests/retarget.py): mission 4's flight in a 4:3 window,
    # shooting, where the game takes an off-screen target away at 33
    # seconds, then the target button pressed (tests/scripts/retarget.txt).
    # original against no setting, and auto against original (the two the
    # game's at 4:3): the same game and the same changes; manual against
    # auto: the target kept until the press, which changes it.
    set(_retarget "--mission;4;--fly;--quit;45;--log;state,target;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/retarget.txt")
    foreach(_value original auto manual)
        if(_value STREQUAL "manual")
            set(_against "-DBASELINE_SETTINGS=retarget=auto")
        elseif(_value STREQUAL "auto")
            set(_against "-DBASELINE_SETTINGS=retarget=original")
        else()
            unset(_against)
        endif()
        add_test(NAME retarget-${_value} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/retarget-${_value}
            "-DARGS=${_retarget}"
            "-DBASELINE=${_retarget}"
            "-DSETTINGS=retarget=${_value}" ${_against}
            "-DEXPECT=mission 4 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/retarget.py;${_value}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # retarget-wide: mission 4's flight in a 2560x1080 window with
    # retarget=auto, widescreen turned on at 13 seconds
    # (tests/scripts/retarget-wide.txt), against the same in a 4:3 window:
    # the target 4:3 takes away at 17 seconds is in the wide window's
    # margin, boxed there and kept (the targets over the wide view).
    set(_wide "--mission;4;--fly;--quit;20;--log;state,target;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/retarget-wide.txt")
    add_test(NAME retarget-wide COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/retarget-wide
        "-DARGS=${_wide};--window;2560x1080"
        "-DBASELINE=${_wide};--window;1280x960"
        "-DSETTINGS=widescreen=off;retarget=auto"
        "-DEXPECT=mission 4 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/retarget.py;wide"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # retarget-original-wide: mission 1's flight, shooting
    # (tests/scripts/combat.txt), in a 2560x1080 window with
    # retarget=original against the same with auto: the target original
    # takes away at 14.5 seconds, past the console's share of the window,
    # is boxed there with auto and kept.
    set(_original "--mission;1;--fly;--quit;16;--window;2560x1080;--log;state,target;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt")
    add_test(NAME retarget-original-wide COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/retarget-original-wide
        "-DARGS=${_original}"
        "-DBASELINE=${_original}"
        "-DSETTINGS=retarget=original"
        "-DBASELINE_SETTINGS=retarget=auto"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/retarget.py;original-wide"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    set(_menu "--mission;1;--fly;--log;state;--quit;13;--script")
    add_test(NAME settings-menu COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/settings-menu
        "-DARGS=${_menu};${CMAKE_CURRENT_SOURCE_DIR}/scripts/settings-menu.txt"
        "-DBASELINE=${_menu};${CMAKE_CURRENT_SOURCE_DIR}/scripts/settings-menu-baseline.txt"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/settings.py;menu"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The same menu by the game controller alone (back+start, the direction
    # pad, A and B), the system's Back and the guide button, against the
    # same baseline (tests/settings.py pad).
    add_test(NAME settings-menu-pad COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/settings-menu-pad
        "-DARGS=${_menu};${CMAKE_CURRENT_SOURCE_DIR}/scripts/settings-menu-pad.txt"
        "-DBASELINE=${_menu};${CMAKE_CURRENT_SOURCE_DIR}/scripts/settings-menu-baseline.txt"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/settings.py;pad"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # Three frames drawn for each of the game's (--draws 3, as
    # framerate=interpolation draws them between), and the game the same as with
    # one (tests/hfr.py).
    add_test(NAME hfr COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/hfr
        "-DARGS=--mission;1;--fly;--log;state,camera,drawn;--quit;27;--draws;3;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/look.txt"
        "-DBASELINE=${_look};${CMAKE_CURRENT_SOURCE_DIR}/scripts/look.txt"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/hfr.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The same while shooting: the gun held, a missile every second and a
    # half, turning (tests/scripts/combat.txt). The HUD works out what the
    # game reads as it draws (the target's grade, its distance from the
    # sight); the frames between must leave it.
    set(_combat "--mission;1;--fly;--quit;42;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt")
    add_test(NAME hfr-combat COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/hfr-combat
        "-DARGS=${_combat};--log;state,camera,drawn;--draws;3"
        "-DBASELINE=${_combat};--log;state,camera"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/hfr.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # Four frames drawn for each of the game's while the aircraft rolls and
    # climbs: the sky and the ground move evenly between the console's
    # pixels, frame to frame (tests/motion.py, tools/motion.py).
    add_test(NAME motion COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/motion
        "-DARGS=--mission;1;--fly;--quit;8.5;--draws;4;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/turn.txt;--trace-motion;${_work}/motion/motion.txt:300:600"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/motion.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The target view (triangle held) at 240 a second while the aircraft
    # rolls: the ground and the objects move as evenly, the view in floating
    # point (tests/motion.py; the hud-look tests' flight, below).
    add_test(NAME motion-look COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/motion-look
        "-DARGS=--mission;1;--fly;--quit;13.5;--logic-dt;1/8;--pad-steps;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/hud-look.txt;--trace-motion;${_work}/motion-look/motion.txt:2720:400"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/motion.py;ground,objects"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The same with drawdistance=far (docs/draw-distance.md): the ground past
    # the console's distance, a mesh a cell, moves as evenly, and the trace
    # has its cells and vertices (half the frames traced: with three times
    # the meshes the trace is as many times the size).
    add_test(NAME motion-distance COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/motion-distance
        "-DARGS=--mission;1;--fly;--quit;8.5;--draws;4;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/turn.txt;--trace-motion;${_work}/motion-distance/motion.txt:300:300"
        "-DSETTINGS=drawdistance=far"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/motion.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The same with vertices=precise: the ground's and the buildings'
    # polygons the game's, drawn where the GTE projected them.
    add_test(NAME motion-precise COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/motion-precise
        "-DARGS=--mission;1;--fly;--quit;8.5;--draws;4;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/turn.txt;--trace-motion;${_work}/motion-precise/motion.txt:300:600"
        "-DSETTINGS=vertices=precise"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/motion.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The effects' motion: the combat flight, four frames drawn for each of
    # the game's; the gun's rounds and the smoke, as meshes, move evenly
    # between the console's pixels (tests/motion.py effects).
    add_test(NAME motion-effects COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/motion-effects
        "-DARGS=--mission;1;--fly;--quit;13;--draws;4;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt;--trace-motion;${_work}/motion-effects/motion.txt:600:900"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/motion.py;effects"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The meshes' camera in floating point (tests/camera.py): the same
    # flight with it and with the game's camera (--camera-game), the
    # ground, the buildings and the other aircraft moving evenly between
    # the game's frames; with the expert controls too (--expert), whose
    # aircraft's attitude the game keeps as a matrix.
    foreach(test camera:none camera-expert:--expert)
        string(REPLACE ":" ";" test ${test})
        list(GET test 0 _name)
        list(GET test 1 _how)
        set(_camera "--mission;1;--fly;--quit;8.5;--draws;4;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/turn.txt")
        if(NOT _how STREQUAL "none")
            list(APPEND _camera ${_how})
            set(_check "${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/camera.py;expert")
        else()
            set(_check "${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/camera.py")
        endif()
        add_test(NAME ${_name} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${_name}
            "-DARGS=${_camera};--trace-motion;${_work}/${_name}/motion.txt:300:600"
            "-DBASELINE=${_camera};--camera-game;--trace-motion;${_work}/${_name}/game.txt:300:600"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${_check}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The recordings played back, drawn between their frames as the flight
    # is (tests/hfr_replays.py): the replay after mission 1, won five seconds
    # in, which loops every seven seconds through the replay's views; and the
    # title's demo, which plays some 100 seconds after the start. Four frames
    # drawn for each of the game's, and the game, the replay's state with it,
    # the same as with one.
    set(_replay "--mission;1;--fly;--finish;won:5;--quit;40;--log")
    add_test(NAME hfr-replay COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/hfr-replay
        "-DARGS=${_replay};state,camera,drawn;--draws;4"
        "-DBASELINE=${_replay};state,camera"
        "-DEXPECT=mission 1 replays"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/hfr_replays.py;replay"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME hfr-demo COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/hfr-demo
        "-DARGS=--quit;115;--log;state,camera,drawn;--draws;4"
        "-DBASELINE=--quit;115;--log;state,camera"
        "-DEXPECT=the demo plays"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/hfr_replays.py;demo"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The replay's motion: in its third loop, where its camera circles the
    # aircraft close by, the ground, the sky and the aircraft move evenly
    # between the console's pixels (tests/motion.py).
    add_test(NAME motion-replay COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/motion-replay
        "-DARGS=--mission;1;--fly;--finish;won:5;--quit;40;--draws;4;--trace-motion;${_work}/motion-replay/motion.txt:3990:600"
        "-DEXPECT=mission 1 replays, frame drawn 2232"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/motion.py;ground,sky,objects"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # Down toward the ground and low over it, four frames drawn for each of
    # the game's: the ground's textures move evenly on the screen, and do
    # not jump: the ground is drawn as meshes, uncut (tests/texels.py,
    # tools/motion.py --texels). With vertices=precise, the game's polygons,
    # cut finer as they come closer: they jump no more than in 0.4.
    set(_texels "--mission;1;--fly;--quit;14;--draws;4;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/low.txt")
    add_test(NAME texels COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/texels
        "-DARGS=${_texels};--trace-motion;${_work}/texels/motion.txt:900:600"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/texels.py;native"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME texels-precise COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/texels-precise
        "-DARGS=${_texels};--trace-motion;${_work}/texels-precise/motion.txt:900:600"
        "-DSETTINGS=vertices=precise"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/texels.py;precise"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The same flight in mission 2's mountains, whose far faces have a
    # half-size copy of their texture in the game: with the default
    # (mipmapping=on) and with mipmapping=off no face changes its texture as
    # it comes closer, and no place jumps; with mipmapping=console the far
    # faces have the copy, as the game's, and the check counts the faces
    # that change (tests/texels.py).
    set(_texels2 "--mission;2;--fly;--quit;14;--draws;4;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/low.txt")
    add_test(NAME texels-far COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/texels-far
        "-DARGS=${_texels2};--trace-motion;${_work}/texels-far/motion.txt:900:600"
        "-DEXPECT=mission 2 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/texels.py;far"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME texels-far-off COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/texels-far-off
        "-DARGS=${_texels2};--trace-motion;${_work}/texels-far-off/motion.txt:900:600"
        "-DSETTINGS=mipmapping=off"
        "-DEXPECT=mission 2 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/texels.py;far"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME texels-far-console COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/texels-far-console
        "-DARGS=${_texels2};--trace-motion;${_work}/texels-far-console/motion.txt:900:600"
        "-DSETTINGS=mipmapping=console"
        "-DEXPECT=mission 2 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/texels.py;far-console"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # Mission 16's river, a texture of a few bright texels among undrawn
    # ones, seen along its plane: with mipmapping=off (the nearest texel) the
    # far water is bright lines a pixel high, another set each frame; with
    # the default it is mipmapped (tests/far_picture.py).
    set(_water "--mission;16;--fly;--quit;7;--window;1280x960;--shots")
    add_test(NAME far-picture COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/far-picture
        "-DARGS=${_water};${_work}/far-picture/shots:0.5"
        "-DBASELINE=${_water};${_work}/far-picture/baseline-shots:0.5"
        "-DSETTINGS=mipmapping=off"
        "-DEXPECT=mission 16 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/far_picture.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # Up past 15000 units, where the game draws the high ground's pattern,
    # and the nose down onto it (tests/scripts/high.txt): its textures do
    # not jump either, the frames the aircraft is up there traced.
    set(_high "--mission;1;--fly;--draws;4;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/high.txt")
    add_test(NAME texels-high COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/texels-high
        "-DARGS=${_high};--quit;16;--trace-motion;${_work}/texels-high/motion.txt:1340:80"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/texels.py;high"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The buildings' textures, in the title's demo, whose recording flies
    # low through a city: the frames between two cuts of its camera, four
    # drawn for each of the game's. As meshes no place in them jumps; with
    # vertices=precise, the game's polygons, cut as the ground's are, no
    # more than in 0.4.
    foreach(vertices native precise)
        if(vertices STREQUAL native)
            set(name texels-buildings)
            set(mode buildings)
        else()
            set(name texels-buildings-precise)
            set(mode buildings-precise)
        endif()
        add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${name}
            "-DARGS=--quit;116;--draws;4;--trace-motion;${_work}/${name}/motion.txt:1208:192"
            "-DSETTINGS=vertices=${vertices}"
            "-DEXPECT=the demo plays"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/texels.py;${mode}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The same flight's pictures, the ground as meshes and as the game's
    # polygons (vertices=precise): nearly the same while the ground is far,
    # alike over the high ground and near it (tests/native_picture.py).
    add_test(NAME ground-picture COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/ground-picture
        "-DARGS=${_high};--quit;19;--window;1280x960;--shots;${_work}/ground-picture/shots:0.5"
        "-DBASELINE=${_high};--quit;19;--camera-game;--window;1280x960;--shots;${_work}/ground-picture/baseline-shots:0.5"
        "-DSETTINGS=vertices=precise" "-DBASELINE_SETTINGS=pixellighting=off"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/native_picture.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The same with model=replay: the aircraft behind it from its whole
    # model, turned or not (tests/look.py reads the setting).
    add_test(NAME look-replay COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/look-replay
        "-DARGS=${_look};${CMAKE_CURRENT_SOURCE_DIR}/scripts/look.txt"
        "-DBASELINE=${_look};${CMAKE_CURRENT_SOURCE_DIR}/scripts/look-baseline.txt"
        "-DSETTINGS=model=replay"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/look.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The player's own model for an aircraft (docs/models.md): a file the
    # test writes, models/0.obj, drawn for the A-4's model seen from behind
    # (the look test's flight) and for its whole models (a mission won and
    # its replay, model=replay), against the same without the file
    # (tests/model_file.py); and the same dart as glTF, a .gltf with its
    # data in a .bin beside it in the look test's flight and a .glb in the
    # replay, and a .glb with a texture in the replay.
    foreach(_test look replay gltf-look glb-replay textured-replay)
        if(_test MATCHES "^(gltf|glb|textured)-(.*)$")
            set(_kind ${CMAKE_MATCH_1})
            set(_which ${CMAKE_MATCH_2})
        else()
            set(_kind obj)
            set(_which ${_test})
        endif()
        if(_which STREQUAL "look")
            set(_file "--mission;1;--fly;--quit;27;--log;state,settings;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/look.txt")
            set(_expect "mission 1 flies")
            set(_model "model=original")
        else()
            set(_file "--mission;1;--fly;--finish;won:5;--quit;40;--log;state,settings")
            set(_expect "mission 1 replays")
            set(_model "model=replay")
        endif()
        add_test(NAME model-file-${_test} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/model-file-${_test}
            "-DARGS=${_file}"
            "-DBASELINE=${_file}"
            "-DSETTINGS=${_model}" "-DBASELINE_SETTINGS=${_model}"
            "-DPREPARE=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/model_file.py;write;${_kind}"
            "-DEXPECT=${_expect}"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/model_file.py;${_which};${_kind}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # (These tests compare the meshes with the game's polygons, which the
    # game's camera places: their meshes are drawn with it too,
    # --camera-game; the camera in floating point has its own, above.)
    # The models as meshes: the look test's flight, two frames drawn for each
    # of the game's, with vertices=precise (the models' faces the console's
    # polygons) and with the default (meshes); the same polygons at the same
    # places, in the same order (tests/models_mesh.py).
    set(_mesh "--mission;1;--fly;--quit;24;--draws;2;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/look.txt")
    add_test(NAME models-mesh COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/models-mesh
        "-DARGS=${_mesh};--trace-motion;${_work}/models-mesh/precise.txt:1040:300"
        "-DBASELINE=${_mesh};--camera-game;--trace-motion;${_work}/models-mesh/mesh.txt:1040:300"
        "-DSETTINGS=vertices=precise"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/models_mesh.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The same flight's pictures, and those of a flight's replay, whose
    # camera looks at the aircraft from close by: the models as meshes and
    # as the game's polygons (--models-polygons), over the same ground,
    # alike (tests/models_picture.py). Both shaded as the console
    # (pixellighting=off: the game's polygons have a colour a corner and a
    # palette a face), in the game's order (depthbuffer=off)
    # and with the nearest texel (mipmapping=off): the console's polygons have
    # no depths and their textures are not averaged, and the meshes with
    # either are another picture (picture-depth and picture-far, below).
    set(_pictures "--camera-game;--window;1280x960;--shots;${_work}/models-picture")
    set(_picture_look "--mission;1;--fly;--quit;27;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/look.txt")
    add_test(NAME models-picture COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/models-picture
        "-DARGS=${_picture_look};--models-polygons;${_pictures}/shots:0.5"
        "-DBASELINE=${_picture_look};${_pictures}/baseline-shots:0.5"
        "-DSETTINGS=depthbuffer=off;mipmapping=off;pixellighting=off" "-DBASELINE_SETTINGS=depthbuffer=off;mipmapping=off;pixellighting=off"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/models_picture.py;look"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    set(_picture_replay "--mission;1;--fly;--finish;won:5;--quit;40")
    add_test(NAME models-picture-replay COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/models-picture-replay
        "-DARGS=${_picture_replay};--models-polygons;${_pictures}-replay/shots:0.5"
        "-DBASELINE=${_picture_replay};${_pictures}-replay/baseline-shots:0.5"
        "-DSETTINGS=depthbuffer=off;mipmapping=off;pixellighting=off" "-DBASELINE_SETTINGS=depthbuffer=off;mipmapping=off;pixellighting=off"
        "-DEXPECT=mission 1 replays"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/models_picture.py;replay"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The effects as meshes and as the game's lines, tiles and polygons
    # (--effects-polygons), over the same ground and models: the pictures
    # alike (tests/effects_picture.py). The gun's rounds and the missiles'
    # smoke in mission 1, the rain in mission 23, the debris of mission 28's
    # first targets, the stars of mission 16, and the exhausts from behind
    # the aircraft.
    foreach(test combat:1:combat.txt:20 rain:23:combat.txt:12 debris:28:combat.txt:14 stars:16:turn.txt:12 look:1:look.txt:27)
        string(REPLACE ":" ";" test ${test})
        list(GET test 0 _kind)
        list(GET test 1 _mission)
        list(GET test 2 _script)
        list(GET test 3 _quit)
        set(_effects "--mission;${_mission};--fly;--quit;${_quit};--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/${_script};--camera-game;--window;1280x960;--shots")
        add_test(NAME effects-picture-${_kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/effects-picture-${_kind}
            "-DARGS=${_effects};${_work}/effects-picture-${_kind}/shots:0.5;--effects-polygons"
            "-DBASELINE=${_effects};${_work}/effects-picture-${_kind}/baseline-shots:0.5"
            "-DEXPECT=mission ${_mission} flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/effects_picture.py;${_kind}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # The picture's settings (tests/options_picture.py): the turning flight's
    # pictures with each and with none. The console's values written out
    # are the default's pixels (msaa=on is the default's); filtering=
    # smooth, msaa=off and dithering=off each run and change the picture
    # as far as they should.
    set(_options "--mission;1;--fly;--quit;8.5;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/turn.txt;--window;1280x960;--shots")
    # mipmapping=off and depthbuffer=off, the nearest texel far and the game's
    # order alone, are each another picture than the default, by a little.
    # thinlines=off, the HUD's lines a console's pixel wide, another by
    # the HUD's lines.
    foreach(_kind default filtering edges dither far depth lines)
        set(_lines "bilinear=off;msaa=on;dithering=on")
        if(_kind STREQUAL "far")
            set(_lines "mipmapping=off")
        elseif(_kind STREQUAL "depth")
            set(_lines "depthbuffer=off")
        elseif(_kind STREQUAL "lines")
            set(_lines "thinlines=off")
        endif()
        if(_kind STREQUAL "filtering")
            set(_lines "bilinear=on")
        elseif(_kind STREQUAL "edges")
            set(_lines "msaa=off")
        elseif(_kind STREQUAL "dither")
            set(_lines "dithering=off")
        endif()
        add_test(NAME picture-${_kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/picture-${_kind}
            "-DARGS=${_options};${_work}/picture-${_kind}/shots:0.5"
            "-DBASELINE=${_options};${_work}/picture-${_kind}/baseline-shots:0.5"
            "-DSETTINGS=${_lines}"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/options_picture.py;${_kind}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # sharpbilinear=off, the 2D's textures the nearest texel: at 1280x960, four
    # times the console's, every frame the same pixels as the default's
    # (sharp); at 1440x1080, four and a half times, another picture by the
    # pixels between the HUD's texels.
    foreach(_kind sprites sprites-between)
        set(_window "1280x960")
        if(_kind STREQUAL "sprites-between")
            set(_window "1440x1080")
        endif()
        string(REPLACE "1280x960" "${_window}" _sprites "${_options}")
        add_test(NAME picture-${_kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/picture-${_kind}
            "-DARGS=${_sprites};${_work}/picture-${_kind}/shots:0.5"
            "-DBASELINE=${_sprites};${_work}/picture-${_kind}/baseline-shots:0.5"
            "-DSETTINGS=sharpbilinear=off"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/options_picture.py;${_kind}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # Shading per pixel (tests/shading.py): the look test's flight with the
    # default and with pixellighting=off. The lit model's corners given
    # their normals are within a shade of the coprocessor's colours, the
    # ground fades by the pixel, neither with pixellighting=off; and the
    # pictures differ in a small part of a frame.
    add_test(NAME shading COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/shading
        "-DARGS=${_picture_look};--window;1280x960;--shots;${_work}/shading/shots:0.5"
        "-DBASELINE=${_picture_look};--window;1280x960;--shots;${_work}/shading/baseline-shots:0.5"
        "-DBASELINE_SETTINGS=pixellighting=off"
        "-DEXPECT=shading per pixel: [1-9][0-9]* corners"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/shading.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # What a frame costs (tests/frame_time.py; tools/frametime.py times
    # every setting): the frames of the demo's city and of mission 16's
    # canyon in a 1280x960 window, with the default settings and with the
    # picture's extras off, their wall, CPU and GPU times printed.
    set(_frame_city "--quit;111;--frame-times;103:7")
    set(_frame_canyon "--mission;16;--fly;--quit;9;--frame-times;3:5")
    foreach(_scene city canyon)
        add_test(NAME frame-time-${_scene} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/frame-time-${_scene}
            "-DARGS=${_frame_${_scene}};--window;1280x960"
            "-DBASELINE=${_frame_${_scene}};--window;1280x960"
            "-DBASELINE_SETTINGS=mipmapping=off;depthbuffer=off;msaa=off;thinlines=off;pixellighting=off"
            "-DEXPECT=frame times"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/frame_time.py"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
        # alone: the times are the GPU's, which other tests share
        set_tests_properties(frame-time-${_scene} PROPERTIES RUN_SERIAL TRUE)
    endforeach()

    # What a frame costs the GL, counted (tests/frame_cost.py): mission 4's
    # combat, many targets, at a display's 240 frames a second with the
    # display's frames and logic, with drawdistance=farther and without, each
    # frame's draw calls, state changes, uniforms, vertices, VRAM's uploads
    # and read-backs within bounds (--log cost).
    set(_cost "--mission;4;--fly;--quit;20;--logic-dt;display:240;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt;--log;cost")
    add_test(NAME frame-cost COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/frame-cost
        "-DARGS=${_cost}"
        "-DBASELINE=${_cost}"
        "-DSETTINGS=drawdistance=farther;framerate=deltatime"
        "-DBASELINE_SETTINGS=framerate=deltatime"
        "-DEXPECT=mission 4 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/frame_cost.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The draw distance's worst case as a playtest flew it (tests/frame_cost.py
    # horizon): mission 1's start, level over the sea toward the horizon, in a
    # wide window (2560x1080), at a display's 240 frames a second, with
    # drawdistance=farther and without: the frames timed (printed) and counted,
    # the far ground drawn from its averaged copies, few made.
    set(_horizon "--mission;1;--fly;--quit;9;--window;2560x1080;--logic-dt;display:240;--frame-times;3:5;--log;cost")
    add_test(NAME frame-cost-horizon COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/frame-cost-horizon
        "-DARGS=${_horizon}"
        "-DBASELINE=${_horizon}"
        "-DSETTINGS=drawdistance=farther;framerate=deltatime"
        "-DBASELINE_SETTINGS=framerate=deltatime"
        "-DEXPECT=frame times"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/frame_cost.py;horizon"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # alone: the times are the GPU's, which other tests share
    set_tests_properties(frame-cost-horizon PROPERTIES RUN_SERIAL TRUE)

    # The frame report a player sends (tests/frame_report.py): mission 1's
    # flight with drawdistance=farther, a line a second.
    add_test(NAME frame-report COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/frame-report
        "-DARGS=--mission;1;--fly;--quit;40;--frame-report;1"
        "-DSETTINGS=drawdistance=farther"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/frame_report.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The screen's resolution never below the console's 240 rows
    # (docs/settings.md): 25 in a window of 1280x720 would be 320x180, and
    # is drawn at 240 rows, as wide as the window's shape makes them; the
    # frame report says the setting.
    add_test(NAME resolution-floor COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/resolution-floor
        "-DARGS=--mission;1;--fly;--quit;40;--window;1280x720;--frame-report;1"
        "-DSETTINGS=resolution=25;upscale=nearest"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/frame_report.py;--drawn;427x240;--setting;resolution=25;--setting;upscale=nearest"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # resolution=console, the setting's fifth value: the console's 240 rows
    # in the same window
    add_test(NAME resolution-console COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/resolution-console
        "-DARGS=--mission;1;--fly;--quit;40;--window;1280x720;--frame-report;1"
        "-DSETTINGS=resolution=console"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/frame_report.py;--drawn;427x240;--setting;resolution=console;--setting;upscale=sharp"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The presets (tests/presets.py), from 1.0's own defaults (FRESH): a new
    # install's flight, modern; the console preset chosen in it, then one of
    # its settings changed (custom); and 0.7's alphaville.cfg, its older
    # names and no preset line, kept with its values.
    set(_presets "--mission;1;--fly;--quit;12;--log;settings")
    add_test(NAME presets-fresh COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/presets-fresh
        "-DARGS=--mission;1;--fly;--quit;40;--log;settings;--frame-report;1" -DFRESH=ON
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/presets.py;fresh"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME presets-switch COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/presets-switch
        "-DARGS=${_presets};--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/presets.txt" -DFRESH=ON
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/presets.py;switch"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME presets-old COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/presets-old
        "-DARGS=${_presets}" -DFRESH=ON
        "-DSETTINGS=textures=perspective;dither=off;distance=far;logic=display;framerate=console;pictures=smooth;edges=console;hud=edges;far=smooth;farbits=8"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/presets.py;old"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # 1.0's alphaville.cfg, its mipmapping values 16, 8 and off: off, the
    # game's own far textures, under the console preset is console; 8 is on
    # (tests/presets.py).
    add_test(NAME presets-1.0-console COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/presets-1.0-console
        "-DARGS=${_presets}" -DFRESH=ON
        "-DSETTINGS=preset=console;vertices=console;perspective=off;bilinear=off;mipmapping=off;depthbuffer=off;pixellighting=off;msaa=off;dithering=on;thinlines=off;sharpbilinear=off;pictures=nearest;text=nearest;movies=nearest;widescreen=off;hud=center;model=original;framerate=console;drawdistance=console;retarget=original;resample=gaussian"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/presets.py;1.0-console"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME presets-1.0-8 COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/presets-1.0-8
        "-DARGS=${_presets}" -DFRESH=ON
        "-DSETTINGS=preset=modern;mipmapping=8"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/presets.py;1.0-8"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    add_test(NAME pause-hud COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/pause-hud
        "-DARGS=--mission;1;--fly;--window;640x480;--draws;2;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/pause-hud.txt;--shots;${_work}/pause-hud/shots:1;--quit;6.8"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/pause_hud.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The HUD's corner elements: with hud=center (the default) where the
    # console draws them; with hud=edges in the corners of a 16:9 and a tall
    # window (tests/hud_edges.py).
    foreach(test center:1920x1080:center edges:1920x1080:edges center:720x1280:center-tall edges:720x1280:edges-tall)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 mode)
        list(GET parts 1 size)
        list(GET parts 2 kind)
        add_test(NAME hud-${kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/hud-${kind}
            "-DARGS=--mission;1;--fly;--window;${size};--shots;${_work}/hud-${kind}/shots:8.5;--quit;9"
            "-DSETTINGS=hud=${mode}"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/hud_edges.py;${mode}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # No sprite of a flight frame reads past its texture page, as on the
    # console (tests/sprite_pages.py).
    add_test(NAME sprite-pages COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/sprite-pages
        "-DARGS=--mission;1;--fly;--gpudump;${_work}/sprite-pages/flight.psxgpu:8.5;--quit;9"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/sprite_pages.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # A flight's polygons are drawn where the geometry coprocessor projected
    # them, between the console's pixels, or as meshes (tests/subpixel.py);
    # and with vertices=precise, the ground's too found where it projected
    # them.
    foreach(vertices native precise)
        if(vertices STREQUAL native)
            set(name subpixel)
        else()
            set(name subpixel-precise)
        endif()
        add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${name}
            "-DARGS=--mission;1;--fly;--window;1280x960;--quit;20"
            "-DSETTINGS=vertices=${vertices}"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/subpixel.py"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

        # The same near the ground: the title's demo, over the city low, where a
        # vertex near the camera is projected more than a pixel from the console's
        # and its polygons must still be drawn in perspective on every frame.
        add_test(NAME ${name}-near COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${name}-near
            "-DARGS=--quit;116"
            "-DSETTINGS=vertices=${vertices}"
            "-DEXPECT=s: quit"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/subpixel.py"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # The logic stepped by the clock (framerate=deltatime, docs/architecture.md,
    # "The clock"; tests/logic.py). With steps of 1 (--logic-dt 1) every
    # mission's flight, the gun held and missiles fired by
    # tests/scripts/combat.txt, is the game the console's logic plays: the
    # same states, the same step counts at the same times. (Two runs of a
    # flight must play the same for it: these found a missile's side read
    # from an address, docs/architecture.md, "64-bit hosts".)
    foreach(n RANGE 1 33)
        if(n EQUAL 14 OR n EQUAL 18 OR n EQUAL 20)
            continue()
        endif()
        set(_logic "--mission;${n};--fly;--quit;16;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt;--log;state,clock")
        add_test(NAME logic-${n} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/logic-${n}
            "-DARGS=${_logic};--logic-dt;1"
            "-DBASELINE=${_logic}"
            "-DSETTINGS=framerate=deltatime"
            "-DEXPECT=mission ${n} flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/logic.py;1"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The campaign at every rate, as the campaign test plays it: with steps
    # of 1, of a half, of 5/24 (144 a second) and of a display's own
    # (jittered 144 a second, frames dropped, hitches, the window moved),
    # each against the campaign test's own run with the console's logic:
    # the same missions in the same order, to the ending and a new
    # campaign, and the same results of each (tests/campaign.py).
    set_tests_properties(campaign PROPERTIES FIXTURES_SETUP campaign-console)
    foreach(test logic:1 half:1/2 144:5/24 display:display:144:jitter)
        string(FIND ${test} ":" colon)
        string(SUBSTRING ${test} 0 ${colon} kind)
        math(EXPR colon "${colon} + 1")
        string(SUBSTRING ${test} ${colon} -1 dt)
        if(kind STREQUAL "logic")
            set(name campaign-logic)
        else()
            set(name campaign-logic-${kind})
        endif()
        add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${name}
            "-DARGS=--finish;won:5;--press;cross:3,start:5;--quit;1250;--logic-dt;${dt}"
            "-DSETTINGS=framerate=deltatime"
            "-DEXPECT=s: quit"
            "-DSEQUENCE=1;2;3;4;6;7;9;10;12;13;15;15L;16;17;19;22;25;28;30;30L;31;1"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/campaign.py;${_work}/campaign/output.txt"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
        set_tests_properties(${name} PROPERTIES FIXTURES_REQUIRED campaign-console)
    endforeach()
    # The display's own steps (framerate=deltatime on a real display, here a
    # development build's frame times, --logic-dt display:...): mission 1's
    # flight with a jittered 144 a second (frames late and early, dropped,
    # hitches longer than a game step, frames that took no time, the window
    # moved), shooting, the pause and the settings menu
    # (tests/scripts/display.txt); and mission 4's combat with the display
    # changed every 10 seconds, 60, 165, 120 and 144 a second, jittered;
    # the scripts' lines at the game's steps, each against the console's
    # logic: the same game, the clocks within a game step, the steps
    # adding up, each game step in one call of the game's frame
    # (tests/logic.py display).
    set(_display "--mission;1;--fly;--quit;26;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/display.txt;--log;state,camera,clock")
    add_test(NAME logic-display-144 COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/logic-display-144
        "-DARGS=${_display};--logic-dt;display:144:jitter;--pad-steps"
        "-DBASELINE=${_display}"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/logic.py;display"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    set(_display "--mission;4;--fly;--quit;45;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt;--log;state,camera,clock")
    add_test(NAME logic-display-rates COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/logic-display-rates
        "-DARGS=${_display};--logic-dt;display:60,165,120,144:jitter;--pad-steps"
        "-DBASELINE=${_display}"
        "-DEXPECT=mission 4 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/logic.py;display"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The displays a player may have (framerate=deltatime, here a development
    # build's frame times; tests/displays.py): mission 4's combat flown
    # once with the console's logic (displays-console) and then on a
    # display of 60, 75, 120, 144, 165 and 240 a second, every frame on
    # time; a display whose rate varies (48 to 144 a second); vertical sync
    # off (frames of 0.2 to 8 ms and more); the window dragged from a 144
    # display to a 60 one and back; a computer that draws 20 to 29 frames
    # a second; and stalls of a tenth of a second to 5; the scripts' lines
    # at the game's steps, each against the console's run: the logic
    # tests' rules (the same game, the clocks, the steps adding up), every
    # frame at the logic's time, moving by its share, each frame's time
    # the last's plus its step. tools/displays.py runs these and more.
    set(_displays "--mission;4;--fly;--quit;45;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt;--log")
    add_test(NAME displays-console COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/displays-console
        "-DARGS=${_displays};state,camera,clock,others"
        "-DEXPECT=mission 4 flies"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    set_tests_properties(displays-console PROPERTIES FIXTURES_SETUP displays-console)
    foreach(test steady-60:60:steady steady-75:75:steady steady-120:120:steady steady-144:144:steady
            steady-165:165:steady steady-240:240:steady vrr:144|vrr:vrr free:144|free:free
            switch:144,60,144:switch slow:60|slow:slow stall:144|stall:stall)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 name)
        list(GET parts 1 frames)
        list(GET parts 2 kind)
        string(REPLACE "|" ":" frames ${frames})
        add_test(NAME displays-${name} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/displays-${name}
            "-DARGS=${_displays};state,camera,clock,others,display;--logic-dt;display:${frames};--pad-steps"
            "-DSETTINGS=framerate=deltatime"
            "-DEXPECT=mission 4 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/displays.py;${kind};${_work}/displays-console/output.txt"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
        set_tests_properties(displays-${name} PROPERTIES FIXTURES_REQUIRED displays-console)
    endforeach()
    # Other steps: the game's own step runs once for each game step the
    # clock completes, and the clock's times are within a game step of its
    # own. With shorter steps the player's aircraft takes the controls in
    # each logic step, so the game is the console's while they do not
    # change within a game step: here the scripts' lines are applied at
    # the game's steps (--pad-steps), and the game is the console's all
    # through. Half steps (60 a second) over the look test's flight, the
    # frames drawn at the clock's fraction; 5/24 (144 a second) and 3/2
    # (20 a second) over the combat's. (Controls that change between the
    # game's steps: the player tests, below.)
    set(_logic_look "--mission;1;--fly;--quit;27;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/look.txt")
    add_test(NAME logic-half COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/logic-half
        "-DARGS=${_logic_look};--log;state,camera,drawn,clock;--logic-dt;1/2;--pad-steps"
        "-DBASELINE=${_logic_look};--log;state,camera,clock"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/logic.py;1/2"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    foreach(test 144:5/24 slow:3/2)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 kind)
        list(GET parts 1 dt)
        add_test(NAME logic-${kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/logic-${kind}
            "-DARGS=${_combat};--log;state,camera,clock,player;--logic-dt;${dt};--pad-steps"
            "-DBASELINE=${_combat};--log;state,camera,clock,player"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/logic.py;${dt}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The HUD while the look (the right stick) and the target view (triangle
    # held) turn the view, the logic at 120, 144 and 240 a second, in a
    # 16:9 window: its middle placed from the frame's camera to the part of
    # a pixel, at the game steps' frames as between, and its angles by one
    # rule in every frame; its corners at their whole pixels, with
    # hud=center as with hud=edges, and the tapes, the ladder, the arrow
    # and the ring's pointer on with the middle to the part of a pixel; the
    # game's state the console's logic's (tests/hud_look.py,
    # docs/refresh-rate.md).
    set(_hud_look "--mission;1;--fly;--quit;14;--window;1920x1080;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/hud-look.txt")
    foreach(test 120:1/4:center 144:5/24:center 240:1/8:center 240:1/8:edges)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 rate)
        list(GET parts 1 dt)
        list(GET parts 2 hud)
        set(name hud-look-${rate})
        if(hud STREQUAL "edges")
            set(name hud-look-edges-${rate})
        endif()
        add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/${name}
            "-DARGS=${_hud_look};--log;state,drawn,hud;--logic-dt;${dt};--pad-steps"
            "-DBASELINE=${_hud_look};--log;state"
            "-DSETTINGS=hud=${hud}"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/hud_look.py"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The gunsight's lead mark, the arrow and the ring's pointer at 240 a
    # second, a target ahead in mission 5: each placed from the frame to the
    # part of a pixel, the lead but where its entry's age changes; the
    # game's state the console's logic's (tests/hud_look.py lead).
    set(_hud_lead "--mission;5;--fly;--quit;24;--window;1920x1080;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/hud-lead.txt")
    add_test(NAME hud-lead-240 COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/hud-lead-240
        "-DARGS=${_hud_lead};--log;state,hud,aim;--logic-dt;1/8;--pad-steps"
        "-DBASELINE=${_hud_lead};--log;state"
        "-DEXPECT=mission 5 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/hud_look.py;lead"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # The setting alone, which under --fast steps by halves: mission 1 won
    # four and a half seconds in and its replay, and the title's demo. (Won
    # at five, --finish would set the flight's counts as they reach 150,
    # between two of the game's steps: a half step sees them there first.)
    set(_logic_replay "--mission;1;--fly;--finish;won:4.5;--quit;40;--log")
    add_test(NAME logic-replay COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/logic-replay
        "-DARGS=${_logic_replay};state,camera,drawn,clock"
        "-DBASELINE=${_logic_replay};state,camera,clock"
        "-DSETTINGS=framerate=deltatime"
        "-DEXPECT=mission 1 replays"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/logic.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME logic-demo COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/logic-demo
        "-DARGS=--quit;115;--log;state,camera,clock"
        "-DBASELINE=--quit;115;--log;state,camera,clock"
        "-DSETTINGS=framerate=deltatime"
        "-DEXPECT=the demo plays"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/logic.py"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # What the clock runs (docs/architecture.md, "What the clock runs";
    # tests/events.py): the things done at a time (--log events) are the
    # console's logic's, each within a logic step of its time there, with
    # steps of 5/24 over the combat's flight and of a half over mission
    # 4's, where the warning tone sounds; and with three frames drawn for
    # each of the game's steps, at the same times.
    set(_events1 "--mission;1;--fly;--quit;40;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt;--log;events")
    set(_events4 "--mission;4;--fly;--quit;90;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt;--log;events")
    foreach(test 144:1:5/24:--logic-dt:5/24:--pad-steps half:4:1/2:--logic-dt:1/2:--pad-steps draws:4:1:--draws:3:)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 kind)
        list(GET parts 1 n)
        list(GET parts 2 dt)
        list(GET parts 3 option)
        list(GET parts 4 value)
        list(GET parts 5 more)
        if(more)
            list(APPEND value ${more})
        endif()
        add_test(NAME events-${kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/events-${kind}
            "-DARGS=${_events${n}};${option};${value}"
            "-DBASELINE=${_events${n}}"
            "-DEXPECT=mission ${n} flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/events.py;${dt}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The amounts per step the clock runs (docs/architecture.md, "Amounts
    # per step"; tests/fine.py): the gun's rounds, the missiles, the debris
    # and the sprites move by the logic step's share of their amounts, in
    # finer units (--trace-fine), arrive at each game step where the game's
    # step puts them, and are drawn from that state a game step behind
    # (--log placed). With steps of a half over the combat's flight to
    # where debris falls; of 5/24 over mission 4's, where missiles home on
    # the player; with the console's logic and three frames drawn for
    # each of the game's steps, which places them the same way; and with
    # steps of a half over a flight won six seconds in and its replay,
    # whose frames step the sprites and the debris.
    set(_fine1 "--mission;1;--fly;--quit;50;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt")
    set(_fine4 "--mission;4;--fly;--quit;62;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt")
    set(_fineR "--mission;1;--fly;--finish;won:6;--quit;40;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt")
    foreach(test half:1:1/2:--logic-dt:1/2:placed:--pad-steps 144:4:5/24:--logic-dt:5/24:clock:--pad-steps
            draws:1:1:--draws:3:placed: replay:R:1/2:--logic-dt:1/2:placed:--pad-steps)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 kind)
        list(GET parts 1 n)
        list(GET parts 2 dt)
        list(GET parts 3 option)
        list(GET parts 4 value)
        list(GET parts 5 logs)
        list(GET parts 6 more)
        if(more)
            list(APPEND value ${more})
        endif()
        add_test(NAME fine-${kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/fine-${kind}
            "-DARGS=${_fine${n}};--trace-fine;${_work}/fine-${kind}/fine.txt;--log;${logs};${option};${value}"
            "-DBASELINE=${_fine${n}};--trace-fine;${_work}/fine-${kind}/fine-baseline.txt"
            "-DEXPECT=mission [14] flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/fine.py;${dt}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The player's aircraft on the clock (docs/architecture.md, "The player
    # on the clock"; tests/player.py): a flight whose script changes the
    # controls between the game's steps (tests/scripts/player.txt), against
    # the same flight with the console's logic. With steps of 1 the same
    # game; with steps of a half and of 5/24 the aircraft within bounds of
    # the console's at every game step, the controls read each logic step,
    # the aircraft and the camera moved every logic step from the logic,
    # and the latency printed.
    set(_player "--mission;1;--fly;--quit;24;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/player.txt;--log;state,player")
    foreach(test one:1 half:1/2 144:5/24)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 kind)
        list(GET parts 1 dt)
        add_test(NAME player-${kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/player-${kind}
            "-DARGS=${_player};--logic-dt;${dt}"
            "-DBASELINE=${_player}"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/player.py;${dt};${CMAKE_CURRENT_SOURCE_DIR}/scripts/player.txt"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # And with a display's own steps, a jittered 144 a second, a display
    # whose rate varies up to 144 and vertical sync off (frames of 0.2 to
    # 8 ms): the same bounds, the latency measured frame by frame.
    foreach(kind display:jitter display-vrr:vrr display-free:free)
        string(REPLACE ":" ";" parts ${kind})
        list(GET parts 0 name)
        list(GET parts 1 frames)
        add_test(NAME player-${name} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/player-${name}
            "-DARGS=${_player};--logic-dt;display:144:${frames}"
            "-DBASELINE=${_player}"
            "-DEXPECT=mission 1 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/player.py;display;${CMAKE_CURRENT_SOURCE_DIR}/scripts/player.txt"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The other actors, the views after a mission and a crash on the clock
    # (docs/architecture.md, "The other actors on the clock" and "The views
    # after the flight"; tests/others.py): mission 15's flight, shooting,
    # won ten seconds in, the view circling the aircraft, and its landing
    # (tests/scripts/landing.txt); mission 1's, dived into the ground
    # (tests/scripts/crash.txt). With logic steps of 1 the same game, and
    # with a half, 5/24 and a quarter, the scripts' lines applied at the
    # game's steps, the same game too, every frame at the logic's time in
    # every phase of the flight, nothing drawn moving a game step's way at
    # once, and the bounds at the whole times.
    set(_others_won "--mission;15;--fly;--quit;45;--finish;won:10;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/landing.txt;--log;others,state")
    set(_others_crash "--mission;1;--fly;--quit;16;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/crash.txt;--log;others,state")
    foreach(flight won crash)
        foreach(test one:1 half:1/2 144:5/24 quarter:1/4)
            string(REPLACE ":" ";" parts ${test})
            list(GET parts 0 kind)
            list(GET parts 1 dt)
            add_test(NAME others-${flight}-${kind} COMMAND ${CMAKE_COMMAND}
                -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/others-${flight}-${kind}
                "-DARGS=${_others_${flight}};--logic-dt;${dt};--pad-steps"
                "-DBASELINE=${_others_${flight}}"
                "-DEXPECT=mission 1[5]? flies"
                "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/others.py;${dt}"
                -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
        endforeach()
    endforeach()
    # The replay after a mission and the title's demo at the logic's time
    # (docs/architecture.md, "The views after the flight"; tests/others.py
    # with --log replay): mission 1 won four and a half seconds in and its
    # replay, and the demo. With logic steps of 1 the same game; with a
    # half, 5/24 and a quarter the same game too, every frame drawn between
    # the recorded frame the last game step loaded and the next, read ahead,
    # at the logic's time, nothing moving a game step's way at once, and
    # the whole times the game's.
    set(_replay_won "--mission;1;--fly;--finish;won:4.5;--quit;40;--log;replay,state")
    set(_replay_demo "--quit;115;--log;replay,state")
    foreach(test won:one:1 won:half:1/2 won:144:5/24 won:quarter:1/4 demo:144:5/24)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 what)
        list(GET parts 1 kind)
        list(GET parts 2 dt)
        add_test(NAME replay-${what}-${kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/replay-${what}-${kind}
            "-DARGS=${_replay_${what}};--logic-dt;${dt}"
            "-DBASELINE=${_replay_${what}}"
            "-DEXPECT=mission 1 replays|the demo plays"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/others.py;${dt};replay"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # Every mission at a rate (docs/testing.md, "Every mission at every
    # rate"; tests/rates.py): the first seconds of each mission's flight,
    # shooting as the logic tests do, the scripts' lines at the game's
    # steps, with logic steps of a half, 5/24 or a quarter in turn (the
    # logic tests fly each with steps of 1): the same game as the console's
    # logic, every frame at the logic's time, nothing drawn moving a game
    # step's way at once, and the things stepped in finer units arriving
    # where the game's step puts them. tools/rates.py flies every mission
    # at every rate.
    set(_rates 1/2 5/24 1/4)
    foreach(n RANGE 1 33)
        if(n EQUAL 14 OR n EQUAL 18 OR n EQUAL 20)
            continue()
        endif()
        math(EXPR _k "${n} % 3")
        list(GET _rates ${_k} dt)
        set(_flight "--mission;${n};--fly;--quit;16;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt;--log;others,state")
        add_test(NAME rates-${n} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/rates-${n}
            "-DARGS=${_flight};--trace-fine;${_work}/rates-${n}/fine.txt;--logic-dt;${dt};--pad-steps"
            "-DBASELINE=${_flight};--trace-fine;${_work}/rates-${n}/fine-baseline.txt"
            "-DEXPECT=mission ${n} flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/rates.py;${dt}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The sound's resampling (resample=linear and sinc, each against the
    # console's): mission 9's flight, shooting, its sound written by
    # --audio-out; the game the same, and the levels in bands of frequency
    # as each resampling gives them (tests/sound.py).
    set(_sound "--mission;9;--fly;--quit;25;--log;state;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt")
    foreach(kind linear sinc)
        add_test(NAME sound-${kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/sound-${kind}
            "-DARGS=${_sound};--audio-out;${_work}/sound-${kind}/sound.wav"
            "-DSETTINGS=resample=${kind}"
            "-DBASELINE=${_sound};--audio-out;${_work}/sound-${kind}/baseline.wav"
            "-DEXPECT=mission 9 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/sound.py;${kind}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    # The aim at the logic's time (docs/refresh-rate.md, "The aim";
    # tests/aim.py): mission 9's first 41 seconds, shooting, with logic
    # steps of a half and 5/24: the gun's lead mark and the first target
    # box where the console's frames place them, and a missile closing in
    # on its target as the game's steps do.
    set(_aim "--mission;9;--fly;--quit;41;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt")
    foreach(test half:1/2 144:5/24)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 kind)
        list(GET parts 1 dt)
        add_test(NAME aim-${kind} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/aim-${kind}
            "-DARGS=${_aim};--log;aim,placed,state;--trace-fine;${_work}/aim-${kind}/fine.txt;--logic-dt;${dt};--pad-steps"
            "-DBASELINE=${_aim};--log;aim,state"
            "-DEXPECT=mission 9 flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/aim.py;${dt}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # Mission 4's first minute, shooting, with steps of 5/24: at 55.6
    # seconds a hit kicks the player's aircraft, which turns at once in
    # the game's step, as on the console; the gun's lead mark with it.
    set(_aim "--mission;4;--fly;--quit;60;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/combat.txt")
    add_test(NAME aim-kick COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/aim-kick
        "-DARGS=${_aim};--log;aim,state;--logic-dt;5/24;--pad-steps"
        "-DBASELINE=${_aim};--log;aim,state"
        "-DEXPECT=mission 4 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/aim.py;5/24;--kicked"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # Missions 5, 30 and 31 flown at their targets (tests/scripts/hits-N.txt,
    # made by tools/steer.py), with steps of 5/24: a missile locked on and
    # hitting, drawn closing in until the step that removes it.
    foreach(n 5 30 31)
        set(_aim "--mission;${n};--fly;--quit;45;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/hits-${n}.txt")
        add_test(NAME aim-hits-${n} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/aim-hits-${n}
            "-DARGS=${_aim};--log;aim,placed,state;--trace-fine;${_work}/aim-hits-${n}/fine.txt;--logic-dt;5/24;--pad-steps"
            "-DBASELINE=${_aim};--log;aim,state"
            "-DEXPECT=mission ${n} flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/aim.py;5/24;--hits"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()

    add_test(NAME cheats-flight COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/cheats-flight
        "-DARGS=--mission;1;--fly;--window;960x720;--log;hud;--quit;18;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/cheats-flight.txt"
        "-DEXPECT=mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/cheats.py;flight"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME cheats-never-fail COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/cheats-never-fail
        "-DARGS=--mission;6;--fly;--window;960x720;--log;events,player;--finish;won:14;--quit;20;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/cheats-never-fail.txt"
        "-DEXPECT=mission 6 ends as won"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/cheats.py;never-fail"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME cheats-banner COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/cheats-banner -DFRESH=ON
        "-DARGS=--mission;1;--fly;--window;960x720;--log;events,hud;--finish;won:9;--quit;16;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/cheats-banner.txt"
        "-DEXPECT=event: banner 21:"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/cheats.py;banner"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    # Quit with the confirmation open. Neither the save nor a backup
    # should be written by the editor before confirmation.
    add_test(NAME cheats-draft COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/cheats-draft
        "-DARGS=--title;--save-title;--window;960x720;--quit;8.4;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/cheats-save.txt"
        "-DEXPECT=the save written at the title"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/cheats.py;draft"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # The Extras (docs/extras.md). The level select by the settings menu's
    # keys from the title's menu (--title), missions 1, 16 and 33 flown at
    # once, won, and the title again: the game's state the same as with
    # --mission N --fly; the save, written at the title before and after
    # (--save-title), the same file, the missions not being reached. And
    # the model viewer opened, a model turned by the script's controller,
    # and closed to the title (tests/extras.py).
    foreach(test 1:30 16:35 33:70)
        string(REPLACE ":" ";" parts ${test})
        list(GET parts 0 n)
        list(GET parts 1 quit)
        add_test(NAME extras-level-${n} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/extras-level-${n}
            "-DARGS=--title;--save-title;--log;state;--finish;won:5;--quit;${quit};--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/extras-level-${n}.txt"
            "-DBASELINE=--mission;${n};--fly;--log;state;--finish;won:5;--quit;12"
            "-DEXPECT=mission ${n} flies"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/extras.py;level;${n}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # The same start with the save's progress as after the campaign won in
    # both line-ups (--unlock): played as FREE MISSION, the records kept.
    add_test(NAME extras-free-16 COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/extras-free-16
        "-DARGS=--title;--unlock;--save-title;--log;state;--finish;won:5;--quit;35;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/extras-level-16.txt"
        "-DBASELINE=--mission;16;--fly;--log;state;--finish;won:5;--quit;12"
        "-DEXPECT=mission 16 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/extras.py;free;16"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME extras-viewer COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/extras-viewer
        "-DARGS=--title;--quit;17;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/extras-viewer.txt"
        "-DEXPECT=extras: viewer closed"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/extras.py;viewer"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)

    # Every release, each on its own disc (ALPHAVILLE_TEST_DISC for USA's,
    # ALPHAVILLE_TEST_DISC_EUR, _FRA, _GER, _JPN, _JPN1 for the others';
    # skipped without one), its rate and its file on the card checked
    # (tests/releases.py): the boot to the title, Japan's menu captions drawn
    # from the port's Kanji ROM (the Shinonome font); missions 1, 16 and 30
    # flown at once in 16:9 with widescreen=on, won, the state log said;
    # the campaign's start through the hangar to mission 1 won and its
    # debriefing, in 16:9 with widescreen=on against off (as menus-wide-16x9,
    # tests/menus_wide.py; France's and Germany's take 10 seconds longer);
    # and a save written at the title, read back at the next boot, the other
    # releases' files on the card left alone. The menus take a choice with
    # the release's button: cross, circle in Europe and Japan.
    foreach(_release usa:USA:cross eur:EUR:circle fra:FRA:circle ger:GER:circle jpn:JPN:circle jpn1:JPN1:circle)
        string(REPLACE ":" ";" _release ${_release})
        list(GET _release 0 _r)
        list(GET _release 1 _disc)
        list(GET _release 2 _choose)
        set(_check ${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/releases.py)
        add_test(NAME cheats-save-${_r} COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/cheats-save-${_r} -DDISC=${_disc}
            "-DARGS=--title;--save-title;--window;960x720;--quit;10;--script;${CMAKE_CURRENT_SOURCE_DIR}/scripts/cheats-save.txt"
            "-DEXPECT=the save written at the title"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/cheats.py;${_r}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
        add_test(NAME release-${_r}-title COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/release-${_r}-title -DDISC=${_disc}
            "-DARGS=--press;start:5;--quit;25"
            "-DEXPECT=extras: at the title's menu"
            "-DCHECK=${_check};title;${_r}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
        foreach(n 1 16 30)
            add_test(NAME release-${_r}-fly-${n} COMMAND ${CMAKE_COMMAND}
                -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/release-${_r}-fly-${n} -DDISC=${_disc}
                "-DARGS=--mission;${n};--fly;--window;1280x720;--log;state;--finish;won:5;--quit;30"
                "-DSETTINGS=widescreen=on"
                "-DEXPECT=mission ${n} flies.*mission ${n} ends as won"
                "-DCHECK=${_check};fly;${n};${_r}"
                -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
        endforeach()
        set(_menus "--window;1280x720;--finish;won:5;--press;${_choose}:3,start:5;--quit;80")
        add_test(NAME release-${_r}-campaign COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/release-${_r}-campaign -DDISC=${_disc}
            "-DARGS=${_menus}" "-DBASELINE=${_menus}"
            "-DSETTINGS=widescreen=on" "-DBASELINE_SETTINGS=widescreen=off"
            "-DEXPECT=release ${_r} .*mission 1 ends as won"
            "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/menus_wide.py;wide"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
        add_test(NAME release-${_r}-save COMMAND ${CMAKE_COMMAND}
            -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/release-${_r}-save -DDISC=${_disc}
            "-DPREPARE=${_check};prepare;${_r}"
            "-DBEFORE=--title;--save-title;--quit;12"
            "-DARGS=--title;--save-title;--quit;12"
            "-DEXPECT=the save written at the title"
            "-DCHECK=${_check};save;${_r}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
    # A PAL release's rates (Europe's disc): 25 game steps and 50 blanks a
    # second, each check taking the release's rates from the run
    # (tests/release_rates.py). The menus at 120 a second against framerate=console
    # (as menus-rate-120); mission 4's combat on a display whose rate
    # changes, jittered (as logic-display-rates); the game's events and the
    # amounts per step with steps of 5/24 (as events-144 and fine-144).
    set(_menus "--finish;won:5;--press;circle:3,start:5;--quit;65")
    add_test(NAME release-eur-menus-rate-120 COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/release-eur-menus-rate-120 -DDISC=EUR
        "-DARGS=${_menus};--menus-rate;120"
        "-DBASELINE=${_menus}"
        "-DSETTINGS=framerate=interpolation" "-DBASELINE_SETTINGS=framerate=console"
        "-DEXPECT=release eur .*mission 1 ends as won"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/menus_rate.py;120"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME release-eur-logic-display-rates COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/release-eur-logic-display-rates -DDISC=EUR
        "-DARGS=${_display};--logic-dt;display:60,165,120,144:jitter;--pad-steps"
        "-DBASELINE=${_display}"
        "-DEXPECT=release eur .*mission 4 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/logic.py;display"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME release-eur-events-144 COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/release-eur-events-144 -DDISC=EUR
        "-DARGS=${_events1};--logic-dt;5/24;--pad-steps"
        "-DBASELINE=${_events1}"
        "-DEXPECT=release eur .*mission 1 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/events.py;5/24"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    add_test(NAME release-eur-fine-144 COMMAND ${CMAKE_COMMAND}
        -DALPHAVILLE=$<TARGET_FILE:alphaville> -DWORK=${_work}/release-eur-fine-144 -DDISC=EUR
        "-DARGS=${_fine4};--trace-fine;${_work}/release-eur-fine-144/fine.txt;--log;clock;--logic-dt;5/24;--pad-steps"
        "-DBASELINE=${_fine4};--trace-fine;${_work}/release-eur-fine-144/fine-baseline.txt"
        "-DEXPECT=release eur .*mission 4 flies"
        "-DCHECK=${Python3_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/fine.py;5/24"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
endif()

get_property(_tests DIRECTORY PROPERTY TESTS)
# Poison (CMakeLists.txt): every allocation filled with 0xA5 by macOS's
# malloc, glibc's, or AddressSanitizer's (to any size: its own stops at 4 KB)
if(ALPHAVILLE_POISON)
    set_tests_properties(${_tests} PROPERTIES ENVIRONMENT
        "MallocPreScribble=1;MallocScribble=1;MALLOC_PERTURB_=165;ASAN_OPTIONS=malloc_fill_byte=165:max_malloc_fill_size=2147483647")
endif()
list(REMOVE_ITEM _tests unit unit-clean mesh-work mesh mesh-gpu)
set_tests_properties(${_tests} PROPERTIES
    SKIP_REGULAR_EXPRESSION "alphaville-test: skipped"
    TIMEOUT 900
    LABELS disc)
