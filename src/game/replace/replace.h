/* Replacing game code (docs/architecture.md, "Replacing game code"): what a
   file in src/game/replace/<program>/ is written with. Included through
   prelude.h; cmake/Game.cmake reads the REPLACES lines and builds the unit.

   REPLACES(name), on a line of its own: this file defines the function
   `name` in place of the one in Bellissima's unit of the same file name.
   The unit is compiled first, in the same translation unit, with its own
   definition renamed to BELLISSIMA(name), so the file sees the unit's types
   and statics and may call the original. Calls from inside Bellissima's
   unit still reach the original: replace the callers too where that
   matters.

   The line also refers to the original, so that a replacement of a function
   Bellissima has renamed, moved or removed does not compile (the name is
   not declared) or does not link, instead of quietly defining a function
   nothing calls.

   REPLACES_UNIT, on a line of its own: this file is compiled in place of
   the whole unit. */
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

#endif /* ALPHAVILLE_REPLACE_H */
