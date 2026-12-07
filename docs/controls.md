# Controls

The keyboard, or a game controller (any SDL knows: Xbox, PlayStation,
Switch and most others; on the web, any the browser knows), is the
console's controller. Both work at once: the game sees an analog pad,
flown with the left stick, while the game controller is the one played
with (it was used last, or was just connected), and a digital pad while
the keyboard is. A controller can be connected and disconnected while
the game runs. The game's own controls are chosen in OPTION, KEY CONFIG;
with its defaults:

| Controller | Keyboard | Game controller | In flight | In menus |
|---|---|---|---|---|
| direction pad | arrow keys | d-pad (left stick when digital) | pitch and roll (up: nose down) | move |
| R1 / L1 | W / S | right / left shoulder | throttle up / down | |
| L2 / R2 | A / D | left / right trigger | yaw (expert controls) | |
| ✕ | K, Space | A (bottom) | machine gun | choose |
| ○ | L | B (right) | missile | |
| △ | I | Y (top) | next target | back |
| □ | J | X (left) | map | |
| Select | V | Back | view | |
| Start | Enter, Escape | Start | pause | start |
| | | right stick up / down | throttle, analog: more / less thrust, at rest the cruising speed | |
| | | right stick left / right | yaw, analog (expert controls) | |

The game reads an analog throttle and rudder only from an analog
joystick; the port gives them to any game controller, on the right stick,
while it is moved (the shoulder buttons and triggers still work at rest).
The controller rumbles with the game's vibration (on in KEY CONFIG, which
has it as VIBRATION), in the browser too where it can.

Yaw is in the game's EXPERT controls only: in NOVICE, the game's default,
L2, R2 and the right stick's yaw do nothing. Choose EXPERT in OPTION, KEY
CONFIG, MODE. After MODE is changed with a game controller, the game asks to calibrate its sticks, as it did for an analog
controller: move both to the top, the bottom, the left and the right,
release them, and press Start.

Hold △ and press Start or ✕ to pass the opening briefing, as on the
console.

The keys and controller inputs are set in `controls.cfg`, in the same
folder as `alphaville.cfg`; it is written with these defaults the first
time Alphaville runs, and says how to change them: `throttle` and `yaw`
take the controller's axes (`throttle = righttrigger, -lefttrigger` puts
the throttle on the triggers; move `pad.l2` and `pad.r2` then), `rumble =
off` stops the rumble, and `mode = digital` or `analog` fixes the kind of
controller the game sees. Delete it to have the defaults back.

