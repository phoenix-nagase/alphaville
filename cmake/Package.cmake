# What a player downloads (docs/release.md): `cmake --install` puts the
# program, LICENSE.txt, the players' README.txt and the third-party licence
# texts in one folder, and `cpack` (from the build folder) makes the archive
# alphaville-<version>-<platform>: a .zip on Windows and the web, a .tar.gz
# on Linux and macOS (which keeps the program executable).
#
#   windows-x86, windows-x64   alphaville.exe and SDL2.dll
#   linux-x86, linux-x64       alphaville, which takes SDL2 from the system
#   macos-<arch>               alphaville, likewise
#   web                        index.html, alphaville.js and alphaville.wasm
#
# Everything sits at the top of the folder, the licences in licenses/.

if(EMSCRIPTEN)
    set(ALPHAVILLE_PACKAGE_PLATFORM web)
else()
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(arch x86)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
        set(arch x64)
    else()
        string(TOLOWER ${CMAKE_SYSTEM_PROCESSOR} arch)
    endif()
    if(WIN32)
        set(ALPHAVILLE_PACKAGE_PLATFORM windows-${arch})
    elseif(APPLE)
        set(ALPHAVILLE_PACKAGE_PLATFORM macos-${arch})
    else()
        set(ALPHAVILLE_PACKAGE_PLATFORM linux-${arch})
    endif()
endif()

# The program.
if(EMSCRIPTEN)
    # The page as index.html, so that the folder's address opens it; it
    # loads the other two by their names.
    install(FILES $<TARGET_FILE:alphaville> DESTINATION . RENAME index.html)
    install(FILES
        $<TARGET_FILE_DIR:alphaville>/alphaville.js
        $<TARGET_FILE_DIR:alphaville>/alphaville.wasm
        DESTINATION .)
else()
    install(TARGETS alphaville RUNTIME DESTINATION .)
endif()
# Its .pdb on Windows, from which a crash's stack in the log names the
# functions (src/platform/log.c).
if(MSVC)
    install(FILES $<TARGET_PDB_FILE:alphaville> DESTINATION . OPTIONAL)
endif()

# SDL2's library beside the program, where it is not the system's: on
# Windows (vcpkg's SDL2.dll).
if(WIN32 AND TARGET SDL2::SDL2)
    get_target_property(sdl2_type SDL2::SDL2 TYPE)
    if(sdl2_type STREQUAL "SHARED_LIBRARY")
        install(FILES $<TARGET_FILE:SDL2::SDL2> DESTINATION .)
    endif()
endif()

# The players' README and Alphaville's licence.
configure_file(${PROJECT_SOURCE_DIR}/packaging/README.txt.in
    ${PROJECT_BINARY_DIR}/package/README.txt @ONLY)
install(FILES ${PROJECT_BINARY_DIR}/package/README.txt DESTINATION .)
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION . RENAME LICENSE.txt)

# The third-party licences: those the sources carry, from the sources;
# packaging/licenses/ has the texts of the libraries that keep theirs inside
# a source file (miniz, dr_flac, ImGui's font and its list of kanji, which
# is compiled in though unused and ImGui has no switch to leave out, the
# jsmn inside cgltf.h) or
# outside the copy libchdr bundles (zstd).
install(FILES ${PSYCROSS_DIR}/LICENSE DESTINATION licenses RENAME PsyCross.txt)
install(FILES ${IMGUI_DIR}/LICENSE.txt DESTINATION licenses RENAME imgui.txt)
install(FILES ${LIBCHDR_DIR}/LICENSE.txt DESTINATION licenses RENAME libchdr.txt)
install(FILES ${PROJECT_SOURCE_DIR}/extern/cgltf/LICENSE DESTINATION licenses RENAME cgltf.txt)
file(GLOB lzma_licenses ${LIBCHDR_DIR}/deps/lzma-*/LICENSE)
install(FILES ${lzma_licenses} DESTINATION licenses RENAME lzma-sdk.txt)
install(FILES
    ${PROJECT_SOURCE_DIR}/packaging/licenses/miniz.txt
    ${PROJECT_SOURCE_DIR}/packaging/licenses/zstd.txt
    ${PROJECT_SOURCE_DIR}/packaging/licenses/dr_flac.txt
    ${PROJECT_SOURCE_DIR}/packaging/licenses/proggyforever.txt
    ${PROJECT_SOURCE_DIR}/packaging/licenses/imgui-kanji.txt
    ${PROJECT_SOURCE_DIR}/packaging/licenses/jsmn.txt
    ${PROJECT_SOURCE_DIR}/packaging/licenses/shinonome.txt
    DESTINATION licenses)

# SDL2's licence, where SDL2 is in the package (Windows, and the web, where
# it is compiled in): from vcpkg's copy of SDL2 (its share/sdl2/copyright,
# beside the SDL2Config.cmake found) or Emscripten's port of it, which is
# fetched at the first build, so looked for at install time.
if(EMSCRIPTEN)
    execute_process(COMMAND ${EMSCRIPTEN_ROOT_PATH}/em-config CACHE
        OUTPUT_VARIABLE em_cache OUTPUT_STRIP_TRAILING_WHITESPACE)
    set(sdl2_license_glob "${em_cache}/ports/sdl2/SDL-*/LICENSE.txt")
elseif(WIN32 AND SDL2_DIR)
    set(sdl2_license_glob "${SDL2_DIR}/copyright")
endif()
if(sdl2_license_glob)
    install(CODE "
        file(GLOB found \"${sdl2_license_glob}\")
        if(NOT found)
            message(FATAL_ERROR \"SDL2's licence is not at ${sdl2_license_glob}\")
        endif()
        list(GET found 0 found)
        configure_file(\"\${found}\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/licenses/SDL2.txt\" COPYONLY)
        message(STATUS \"Installing: \${CMAKE_INSTALL_PREFIX}/licenses/SDL2.txt\")
    ")
endif()

# The web build's runtime: Emscripten's JavaScript and its C and C++
# libraries (musl, libc++, libc++abi), from the toolchain.
if(EMSCRIPTEN)
    set(em_lib ${EMSCRIPTEN_ROOT_PATH}/system/lib)
    install(FILES ${EMSCRIPTEN_ROOT_PATH}/LICENSE DESTINATION licenses RENAME emscripten.txt)
    install(FILES ${em_lib}/libc/musl/COPYRIGHT DESTINATION licenses RENAME musl.txt)
    install(FILES ${em_lib}/libcxx/LICENSE.TXT DESTINATION licenses RENAME libc++.txt)
    install(FILES ${em_lib}/libcxxabi/LICENSE.TXT DESTINATION licenses RENAME libc++abi.txt)
endif()

# The archive.
set(CPACK_PACKAGE_NAME alphaville)
set(CPACK_PACKAGE_VENDOR Alphaville)
set(CPACK_PACKAGE_VERSION ${ALPHAVILLE_VERSION_TEXT})
set(CPACK_PACKAGE_FILE_NAME alphaville-${ALPHAVILLE_VERSION_TEXT}-${ALPHAVILLE_PACKAGE_PLATFORM})
set(CPACK_PACKAGE_DIRECTORY ${PROJECT_BINARY_DIR}/package)
if(WIN32 OR EMSCRIPTEN)
    set(CPACK_GENERATOR ZIP)
else()
    set(CPACK_GENERATOR TGZ)
endif()
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
# Not stripped: a crash's stack in the log (src/platform/log.c) gives addresses,
# which the program's symbols turn into functions (addr2line).
set(CPACK_STRIP_FILES OFF)
include(CPack)
