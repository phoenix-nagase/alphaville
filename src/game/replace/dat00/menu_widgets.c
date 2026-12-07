/* Typewriter text on a native host.

   Why: menu_print_typed cuts the string short by writing a 0 into it for
   the length of the call, and the strings it is given are the game's own
   constants (the opening story's lines among them). The console's memory,
   and a web build's, can be written anywhere; a native host keeps a C
   program's string constants in memory it cannot write. Here the cut is
   made in a copy. */
REPLACES(menu_print_typed)

int menu_print_typed(char *a, int b, int c, int d)
{
    char buf[512];
    int n = d < (int)sizeof(buf) - 1 ? d : (int)sizeof(buf) - 1;
    int i;

    for (i = 0; i < n && a[i] != 0; i++)
        buf[i] = a[i];
    buf[i] = 0;
    menu_print_reveal = d;
    menu_print(buf, b, c);
    menu_print_reveal = 0;
    return (unsigned char)a[d] == 0;
}
