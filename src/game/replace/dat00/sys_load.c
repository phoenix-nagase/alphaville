/* The game program's packs on a 64-bit host.

   Why: sys_load_pack loads the entries whose ids are in a list of ints
   (cdq_load_list puts in each the address its entry was loaded to) and
   reads that list back as pointers. On a 64-bit host an int holds the low
   32 bits of the address alone, and a pointer read over two of them is
   neither. The addresses are found from the ints here (alphaville_ptr32,
   memory.h); on a 32-bit host they are the addresses. */
REPLACES(sys_load_pack)

/* The address the load put in the list's entry i. */
static char *sys_load_entry(void *list, int i)
{
    return (char *)alphaville_ptr32((unsigned int)((int *)list)[i]);
}

int sys_load_pack(void *a, int b, int c, int d)
{
    int i, j;
    char *s1;
    char *elem;
    int *offsets;
    int count;

    s1 = sys_heap_alloc(0);
    loadscr_load(a, b, s1);

    if (c < 0) {
        sys_parts[d] = s1;
        return 0;
    }

    for (i = 0; i < b; i++) {
        elem = sys_load_entry(a, i);
        count = ((PackHdr *)elem)->count;
        offsets = ((PackHdr *)elem)->offs;
        for (j = 0; j < count; j++)
            sys_parts[d++] = elem + *offsets++;
    }

    if (c != 0)
        sys_heap_used = sys_heap_used + (int)(sys_parts[d - c] - sys_load_entry(a, 0));
    return 0;
}
