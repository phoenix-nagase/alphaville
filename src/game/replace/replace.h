/* Replacing game code (docs/architecture.md, "Replacing game code"): what a
   file in src/game/replace/<program>/ is written with. Included through
   prelude.h; cmake/Game.cmake reads the REPLACES lines and builds the unit.

   REPLACES(name), on a line of its own: this file defines the function
   `name` in place of the one in Bellissima's unit of the same file name.
   A copy of the unit is compiled first, in the same translation unit, with
   that function's definition renamed to BELLISSIMA(name) and nothing else,
   so the file sees the unit's types and statics and may call the original,
   and every call of `name`, from inside the unit too, reaches the file's.

   The line also refers to the original, so that a replacement of a function
   Bellissima has renamed, moved or removed does not compile (the name is
   not declared) or does not link, instead of quietly defining a function
   nothing calls.

   REPLACES_UNIT, on a line of its own: this file is compiled in place of
   the whole unit.

   SHARES(name), on a line of its own: the object `name` the unit defines
   without a value is one for every release (the port compiles each
   release's units, cmake/Game.cmake): not renamed for the release, and
   defined marked ALPHAVILLE_SHARED_CLEARED. */
#ifndef ALPHAVILLE_REPLACE_H
#define ALPHAVILLE_REPLACE_H

/* Two steps, so that the program's renames (game_renames.h) apply to the
   name first: BELLISSIMA(cdq_update) is bellissima__dat00__cdq_update in
   the game program. */
#define BELLISSIMA(name) ALPHAVILLE_BELLISSIMA_(name)
#define ALPHAVILLE_BELLISSIMA_(name) bellissima__##name

#define REPLACES(name) ALPHAVILLE_REPLACES_(name)
#define ALPHAVILLE_REPLACES_(name) \
    void (*const alphaville_replaces__##name)(void) = (void (*)(void))bellissima__##name;

#define REPLACES_UNIT

#define SHARES(name)

/* What these files define is compiled into every release's units
   (cmake/Game.cmake), which rename their functions but not their data:
   the objects they define for the port's other code (a development
   build's counters, alphaville_*), and their large buffers, which only the
   release playing uses (the meshes' packets), are one object for every
   release. An object without a value needs nothing for it: the releases'
   tentative definitions merge as commons (-fcommon; MSVC's C merges them
   too). One with a value is marked ALPHAVILLE_SHARED: each release's units
   define it, and the linker keeps one. The prelude has defined
   __attribute__ away, so the other spelling. */
#if defined(_MSC_VER)
#define ALPHAVILLE_SHARED __declspec(selectany)
#else
#define ALPHAVILLE_SHARED __attribute((weak))
#endif

/* A unit's object without a value, defined in each release's units where
   a SHARES line says (cmake/Game.cmake): a common, which the releases'
   definitions merge into, also where the unit is compiled without them
   (commons.c, -fno-common), and kept cleared rather than in the
   executable's file as a weak object would be; MSVC's C merges such
   definitions as it is. */
#if defined(_MSC_VER)
#define ALPHAVILLE_SHARED_CLEARED
#else
#define ALPHAVILLE_SHARED_CLEARED __attribute((common))
#endif

#endif /* ALPHAVILLE_REPLACE_H */
