/* The title's load screen: the function ends without a return, so on the
   console it gave back what save_menu_run left in v0. On the host the value
   is undefined; the title then restarted the screen every frame and showed
   it black. To be dropped when Bellissima returns the value. */
REPLACES(save_menu_load)

int save_menu_load(int a)
{
    if (a == 1)
        save_menu_restart = a;
    return save_menu_run(0);
}
