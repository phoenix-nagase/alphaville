# Throwaway: Bellissima's C compiled for the host against PsyCross's headers,
# to count what stands in the way (roadmap step 3). Not built by default and
# not expected to build: `cmake --build <dir> --target survey -- -k 0` (Ninja;
# `-k` keeps going past the units that fail).

set(BELLISSIMA_DIR ${PROJECT_SOURCE_DIR}/extern/bellissima)

# The boot module (config/usa/main.yaml lists its C), the game program
# (dat00) and the movie player (dat01).
file(GLOB SURVEY_BOOT ${BELLISSIMA_DIR}/src/*.c)
file(GLOB SURVEY_DAT00 ${BELLISSIMA_DIR}/src/dat00/*.c)
file(GLOB SURVEY_DAT01 ${BELLISSIMA_DIR}/src/dat01/*.c)

add_custom_target(survey)

function(survey_program name)
    add_library(survey_${name} OBJECT EXCLUDE_FROM_ALL ${ARGN})
    # As Bellissima's Makefile: -Iinclude and the release macro. Its
    # -Ibuild/<region> holds files written from the player's disc: not used.
    # include/ here comes first: survey_prelude.h, forced into every unit,
    # and psyq/ shims that send Bellissima's SDK headers to PsyCross's.
    target_include_directories(survey_${name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${BELLISSIMA_DIR}/include)
    target_compile_definitions(survey_${name} PRIVATE REGION_USA)
    target_link_libraries(survey_${name} PRIVATE psycross)
    if(NOT MSVC)
        target_compile_options(survey_${name} PRIVATE
            "SHELL:-include survey_prelude.h"
            $<$<C_COMPILER_ID:Clang,AppleClang>:-ferror-limit=0>)
    endif()
    add_dependencies(survey survey_${name})
endfunction()

survey_program(boot ${SURVEY_BOOT})
survey_program(dat00 ${SURVEY_DAT00})
survey_program(dat01 ${SURVEY_DAT01})
