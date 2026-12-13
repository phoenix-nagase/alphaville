# Dear ImGui (MIT), a submodule pinned to a release, for the port's overlay:
# the settings menu and the notes of settings changed by their keys
# (src/platform/overlay.cpp). Its core and two of its backends: SDL2 for the
# window's events and the controller, OpenGL 3 for drawing, which draws
# with OpenGL ES 2 (WebGL 1) on the web, as PsyCross does there.

set(IMGUI_DIR ${PROJECT_SOURCE_DIR}/extern/imgui CACHE PATH "Dear ImGui's source")

add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
# SDL2, found or from Emscripten's ports, as PsyCross has it (cmake/PsyCross.cmake).
target_link_libraries(imgui PUBLIC psycross)
# Nothing the overlay does not use: no demo window, no debug tools, and of
# the two fonts ImGui carries only its scalable one, ProggyForever (MIT, its
# notice in packaging/licenses/proggyforever.txt).
target_compile_definitions(imgui PUBLIC IMGUI_DISABLE_DEMO_WINDOWS IMGUI_DISABLE_DEBUG_TOOLS
    IMGUI_DISABLE_DEFAULT_FONT_BITMAP)
if(ALPHAVILLE_GLES)
    # OpenGL ES 3 (CMakeLists.txt), as on Android, where ImGui finds it itself
    target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_ES3)
elseif(EMSCRIPTEN)
    target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_ES2)
endif()
if(NOT MSVC)
    # third-party code: its warnings are not ours to fix here
    target_compile_options(imgui PRIVATE -w)
endif()
