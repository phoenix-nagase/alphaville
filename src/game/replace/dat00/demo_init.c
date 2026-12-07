/* The aircraft table in the demo, on a native host.

   Why: the player's aircraft is set up from plr_ac_specs, a table in the
   flight's data that the flight's link sets (flt_link_data). The demo's
   link, demo_link_data, does not set it, and the demo plays before any
   flight: the console then reads the table at address 0, its low memory,
   as does a web build, where address 0 is memory too. A native host has
   nothing there. Here the demo finds a table of zeros instead, until a
   flight sets the real one; the demo replays its flight whatever the
   aircraft's numbers. */
REPLACES(demo_link_data)

void demo_link_data(void)
{
    static PlrAcSpec none[0x18];

    BELLISSIMA(demo_link_data)();
    if (plr_ac_specs == 0)
        plr_ac_specs = none;
}
