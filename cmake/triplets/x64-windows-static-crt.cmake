# vcpkg triplet for the Windows packages (docs/release.md): libraries as DLLs
# (SDL2.dll), built against the static C runtime, as alphaville.exe is, so
# that a player needs no Visual C++ runtime installed.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE static)
set(VCPKG_LIBRARY_LINKAGE dynamic)
