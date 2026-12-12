/* --trace-draw in a development build (src/game/develop.h): each block the
   game takes from its heap said, where it is in the arena, how long, and
   which function took it (as an offset from this function), so that
   tools/drawtrace.py names what the drawing changed in the heap by the
   function that allocated it. */
REPLACES(sys_heap_alloc)

#include "develop.h"

#ifdef _MSC_VER
#include <intrin.h>
#pragma intrinsic(_ReturnAddress)
#define RETURN_ADDRESS() _ReturnAddress()
#else
#define RETURN_ADDRESS() __builtin_return_address(0)
#endif

char *sys_heap_alloc(int n)
{
    char *p = BELLISSIMA(sys_heap_alloc)(n);

    if (p && n > 0)
        alphaville_develop_heap(p, n, (const char *)RETURN_ADDRESS() - (const char *)&sys_heap_alloc);
    return p;
}
