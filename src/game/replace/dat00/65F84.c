/* The menus' two entries on a 64-bit host.

   Why: after a flight the menus load their two entries in the background
   (menu_init_async), with cdq_load_list, which puts in each id of
   menu_entries, ints, the address its entry was loaded to; menu_link_parts
   then reads those ints back as addresses. On a 64-bit host an int holds
   the low 32 bits of the address alone. The addresses are found from the
   ints here (alphaville_ptr32, memory.h); on a 32-bit host they are the
   addresses. */
REPLACES(menu_link_parts)

void menu_link_parts(void)
{
    char *b;
    char *first = (char *)alphaville_ptr32((unsigned int)menu_entries[0]);
    int i;

    b = first;
    for (i = 0; i < 2; i++)
        sys_parts[i] = b + ((int *)b)[2 + i];
    b = (char *)alphaville_ptr32((unsigned int)menu_entries[1]);
    for (i = 2; i < 9; i++)
        sys_parts[i] = b + ((int *)b)[i];
    sys_heap_used += (int)(sys_parts[7] - first);
}
