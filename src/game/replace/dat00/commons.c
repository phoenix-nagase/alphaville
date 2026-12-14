/* The game program's heap, where it loads a mission's files and the
   menus' (sys_heap_alloc, cdq_set_load_area): 1.25 MB, one for every
   release. The port compiles every release's game program, but plays one,
   and its executable's data must stay within the 16 MB a primitive's tag
   reaches (docs/architecture.md, "Every release in one binary"). */
SHARES(sys_heap)
