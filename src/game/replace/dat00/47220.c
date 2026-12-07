/* The game's analog throttle and rudder from any game controller. The game
   reads them (pad_axes[0] and pad_axes[3], flagged in pad_axis_mask) only
   from an analog joystick, which few have now; the analog pad gives it the
   left stick alone. After the game's own reading, the controller's
   throttle and yaw (src/input.h, controls.cfg) are put there while they
   are moved, so the buttons for both still work at rest. */
REPLACES(pad_read)

#include "../../../input.h"

void pad_read(void)
{
    int throttle;
    int yaw;

    BELLISSIMA(pad_read)();
    if (pad_type == 0)
        return;

    alphaville_input_flight(&throttle, &yaw);
    if (throttle != 0)
    {
        /* The joystick's lever: forward (negative) is more thrust, and at
           rest the cruising speed. */
        pad_axes[0] = -throttle;
        pad_axis_mask |= 1;
    }
    if (yaw != 0)
    {
        /* With the response curve KEY CONFIG chose, as for the sticks. */
        if (pad_opt_flags & 2)
            yaw = pad_resp_quick(yaw);
        else if (pad_opt_flags & 4)
            yaw = pad_resp_slow(yaw);
        pad_axes[3] = yaw;
        pad_axis_mask |= 8;
    }
}
