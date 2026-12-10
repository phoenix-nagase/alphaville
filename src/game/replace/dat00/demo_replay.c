/* Which frame of a recording was loaded, for the frames drawn between the
   game's (framerate=display, flt_main.c): the replays and the title's demo
   play a recording a frame each update (demo_replay_load_frame), and the
   frames between are drawn between two frames of it only when they follow
   one another. */
REPLACES(demo_replay_load_frame)

/* The frame loaded since flt_main.c last kept the poses, plus 1; 0 for
   none. */
int alphaville_replay_loaded;

void demo_replay_load_frame(void)
{
    BELLISSIMA(demo_replay_load_frame)();
    alphaville_replay_loaded = demo_replay_frame + 1;
}
