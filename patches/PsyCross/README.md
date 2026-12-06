# PsyCross patches

Fixes to the pinned PsyCross (`extern/PsyCross`) that are not yet upstream.
CMake applies them to the submodule's checkout at configure time
(`cmake/PsyCross.cmake`); each is generic, meant for an upstream pull
request, and is deleted once the submodule points at a commit that has it.

| Patch | Fixes |
|---|---|
| 0001-libgpu-assert-h-and-64-bit-tags | `libgpu.h` uses `static_assert` without `<assert.h>` (C before C23 needs it); the wide primitive tag's length in words (`P_LEN`) is chosen by pointer size rather than by `_M_X64`/`__amd64__`, which left 64-bit ARM with the 32-bit value |
| 0002-libpress-match-prototypes | `DecDCTin`/`DecDCTout` defined with `u_long *`, declared with `u_int *`: conflicting `extern "C"` declarations |
| 0003-libetc-pointer-casts | `ResetCallback`/`VSyncCallback` cast a function pointer to `int`, an error at 64 bits in C++ |
| 0004-libcd-no-malloc-h-on-macos | `<malloc.h>` does not exist on macOS |
| 0005-libpad-c-linkage-for-pad-flag | `g_padCommEnable` is defined with C++ linkage and declared `extern "C"`; MSVC decorates C++ variables, so Windows does not link |
