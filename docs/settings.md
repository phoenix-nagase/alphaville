# Settings

`alphaville.cfg`, in the player's folder (the [README](../README.md) lists
it for each system), holds the settings, a line `key=value` each. They can
be changed during play, by a key each or in the settings menu (F1; [below](#changed-during-play)),
which write the file; or the file edited while the game is closed (the
game writes it over when a setting changes). A line the port does not know
is kept as it is.

Each setting but `disc` is an enhancement of one kind (the
[roadmap](roadmap.md#enhancement-kinds)): graphics, sound and quality of
life start on, fixes and gameplay changes off.

| Key | Kind | Values | What |
|---|---|---|---|
| `disc` | | a path | the disc image, remembered the first time it is given |
| `textures` | graphics | `perspective` (the default), `console` | how textures lie on polygons: `perspective` as on a surface seen at an angle; `console` across the screen, as the console draws them, sliding and bending on large polygons up close. Perspective needs `vertices=native` or `precise`; with `console` here, `vertices=native` draws as `precise`, the game's polygons, since what the GPU draws in 3D is always in perspective |
| `widescreen` | graphics | `on` (the default), `off` | `on` fills the window, whatever its shape, in the flight and in the title's and the briefings' screens: wider than 4:3, more of the world at the sides; narrower, square or tall, the console's width kept and more above and below. The screens' text and pictures stay at the console's proportions in the middle, their 3D and their frames reaching the window's edges ([the screens](architecture.md#widescreen)); the boot's logos and the movies stay 4:3 with black bars. In the flight the HUD's targets are those on the whole screen, as far as its sides wherever the window puts them: a target in the part past the console's 4:3 has its box, the target button goes to it, the game picks it and does not take it away as off the screen (with either `retarget`; [the targets](architecture.md#widescreen)). `off` keeps the console's 4:3 with black bars on every screen, and its targets |
| `hud` | graphics | `center` (the default), `edges` | in a window that is not 4:3, `edges` puts the HUD's corners in the window's: the fuel at the top left, the radar and the map at the bottom left, the damage display, the missiles and the time at the bottom right; the speed, altitude, heading and sight stay in the middle; and the hangar's stat bars, with their frame and labels, at the window's left edge. `center` keeps the whole HUD, and the stat bars, around the console's 320 by 240. Either way the stat bars are as long as the console's |
| `model` | graphics | `original` (the default), `replay` | the player's aircraft seen from behind it. `original` is the game's own model for that view, made to be seen from behind: its ailerons, elevators and airbrakes move with the controls and it is lit by the sun, but it has no faces below or ahead of it (turning the view there, the far side's faces are drawn from their backs to fill the gaps). `replay` is its whole model, as the replays and the enemies flying it are drawn: complete from every side, with fixed shading and no moving parts. A model of your own for the aircraft, if there is one in the folder, is drawn for the game's with both ([models](models.md)). Either is kept the whole flight, the view turned or not; the replays draw the whole model with both, as on the console. Unlike the other graphics settings it starts as the console's, each being better at something |
| `framerate` | graphics | `console` (the default), `display` | the frames of the flight, its replay, the title's demo and the menus. `console` draws one for each of the game's, 30 a second in the flight and 60 in the menus, as the console does; `display` draws as many as the display shows (60, 120, 144 a second or more), between the game's, whose logic keeps its own 30 and 60. The camera, the aircraft, the missiles, the gun's rounds, the debris, the smoke, the explosions and the ground's scroll move between the game's frames; so do the HUD's target boxes, pitch ladder, tapes and radar; its text and numbers still change at its 30 a second ([to come](refresh-rate.md)). In the menus the hangar's model, the maps, the cursors, the panels, the fades and the title's sky move between the game's frames; what stays in place (a menu's letters as its highlight moves) stays there, and a change of screen has none between. The picture is one of the game's frames (a 30th of a second, in the menus a 60th) behind, as interpolation needs |
| `logic` | graphics | `console` (the default), `display` | the flight's logic stepped once for each frame the display shows, each step as long as that frame took, not 30 times a second ([the clock](architecture.md#the-clock), [the display's own steps](architecture.md#the-displays-own-steps)). The controls are read for every frame and the player's aircraft answers in it, the camera with it, at the time the logic has come to rather than a 30th of a second behind ([the player on the clock](architecture.md#the-player-on-the-clock)): a push of the stick shows some 10 ms later at 144 a second, against 54. The game's clocks move so, and the gun's rounds, the missiles, the debris, the smoke and the explosions ([amounts per step](architecture.md#amounts-per-step)), and the other aircraft, the ground units and the ships, which still decide 30 times a second ([the other actors on the clock](architecture.md#the-other-actors-on-the-clock)); the views after the flight, the replay and the title's demo are drawn at the logic's time too. With `display` the frames are the display's whatever `framerate` says. A frame that comes late (a dropped frame, a hitch) is a longer step, up to a 30th of a second: a computer or display slower than 30 frames a second slows the game, as the console did. On a display of 30 a second it is the console's game, state for state; faster, the aircraft takes each change of the controls when it is made, not at the next 30th, and flies within a few degrees and a sixth of a second's way of where the console's logic would have it; the campaign plays the same. It starts as the console's until playtests agree |
| `vertices` | graphics | `native` (the default), `precise`, `console` | how the 3D is drawn. `native` gives the GPU the ground, the buildings, the aircraft, the missiles and the effects (smoke, explosions, exhausts, the gun's rounds, rain, stars) in 3D, as a modern game does ([native 3D](native-3d.md)): the ground's faces are drawn whole at every distance, where the game cuts them finer as they come closer, so its textures no longer shift as the aircraft comes down; a face that reaches behind the camera is clipped there, not dropped; and a far aircraft is drawn with all its faces, where the game leaves out those too small for the console's pixels; and smoke next to the camera is as large as it is, where the console squeezes the whole puff onto the screen. `precise` draws the game's own polygons where the 3D was projected, between the console's pixels, so the scene holds still and its edges are smooth when the window is larger than the console's 320x240 (0.4's drawing). `console` draws them at whole pixels of 320x240, as the console does, with its wobbling polygons |
| `filtering` | graphics | `console` (the default), `smooth` | the textures of the 3D (with `vertices=native`): `console` shows each texel as a square, as the console does; `smooth` blends the four texels about each pixel (bilinear filtering), each looked up in its palette first, and takes none from outside the polygon's own part of the texture, so that what lies beside it in the console's video memory does not show at its edges; with `far=smooth`, where a texture is drawn smaller than it is, the far ground's averaged copies are blended whatever this setting is ([draw distance](draw-distance.md#the-far-grounds-averaged-copies)), and other textures the blend of the texels the pixel covers, each blended so too, so that the far ground does not shimmer as it moves. A texture of the player's own model ([models](models.md)) is blended too, over its whole picture. The HUD, the text and the menus are not filtered by it (`sprites`, `text` and `pictures` are theirs). It starts as the console's because it changes the look: the game's textures are small, and smoothed they are soft |
| `edges` | graphics | `smooth` (the default), `console` | `smooth` draws every polygon's edges anti-aliased (four samples a pixel, where the graphics driver has them); `console` draws each pixel whole. Smooth edges take the GPU a few milliseconds more a frame, more in a larger window (on an Apple M1, 1 to 4 ms at 1280x960 and some 6 at 2560x1920, [what a frame costs](native-3d.md#frame-cost)); `console` gives that back on a slower GPU or at a high refresh rate |
| `dither` | graphics | `console` (the default), `off` | `console` draws shaded polygons with the console's dither, a pattern of four by four pixels that hid the steps of its 15-bit colours (a pixel of the window a cell, finer than the console's); `off` draws them plain |
| `lines` | graphics | `thin` (the default), `console` | the HUD's lines in the flight and the title's demo: the pitch ladder, the sight, the radar's frame and lines, the tapes' marks. `thin` draws them half a pixel of the console's wide, at the window's resolution (two of its pixels at 1280x960, and at least one), where they were; a box's sides lie against its inside, so the radar's frame still meets its square. `console` draws them a pixel of the console's wide, as it does. The menus' lines stay the console's |
| `sprites` | graphics | `sharp` (the default), `console` | the 2D's textures (the HUD's text, numbers and pictures, the menus' text and pictures, the briefing's) in a window whose size is not a whole number of times the console's 320 by 240: at 1920x1080 a pixel of the console's is four and a half of the window's. `console` shows each texel as the nearest pixel has it, so texels are four pixels wide and five by turns and text looks uneven. `sharp` makes every texel as wide as the scale: a pixel within one texel is that texel, and a pixel across the line between two is their blend by how much of it each covers, each looked up in its palette first, none from outside the sprite's own part of the texture; see-through sprites are blended as the console blends them. Where the scale is whole (1280x960, 2560x1440; 1280x720 and other 16:9 sizes of whole height, to a 200th) both are the same picture, pixel for pixel. Everything stays where the game draws it. Where the graphics driver is OpenGL ES 2 (the web), it is always the console's ([native 3D](native-3d.md#the-2d-sharp-at-every-window-size)) |
| `pictures` | graphics | `console` (the default), `smooth`, `scale2x` | the menus' pictures (the title's room, the briefings', the hangar's): `console` draws their texels as `sprites` does; `smooth` blends the four texels about each pixel; `scale2x` draws each texel as four quarters that fill the steps of diagonal edges and leave the rest as it is, a pixel-art filter ([2D filters](filters.md)). The text (`text`) and the flight's HUD are not filtered |
| `text` | graphics | `console` (the default), `smooth`, `scale2x` | the HUD's and the menus' text and numbers (the speed, the altitude, the tapes' and the pitch ladder's numbers, the compass, the targets' names and ranges, the labels, the radio's messages; the menus' letters) and the other small 2D pieces drawn from the game's textures (marks, icons): the 2D primitives fewer than 16 texels across or down, in the flight and in the menus. `console` draws their texels as `sprites` does; `smooth` blends the four texels about each pixel; `scale2x` draws each texel as four quarters that fill the steps of diagonal edges and leave the rest as it is, a pixel-art filter ([2D filters](filters.md)). Neither takes a texel from outside the primitive's own. The HUD's larger pieces (the warnings, the sights) and the menus' pictures are not filtered by it (`pictures` is the latter's). It starts as the console's because it changes the look |
| `movies` | graphics | `console` (the default), `smooth`, `cubic` | the movies' pictures, 320 by 160 on the disc: `console` draws each pixel as a square; `smooth` blends the four about each of the window's pixels (bilinear); `cubic` the sixteen about it (Catmull-Rom), crisper than `smooth` |
| `far` | graphics | `smooth` (the default), `console` | textures drawn smaller than they are, with `vertices=native`: the far ground, and anything seen along its surface. `smooth`: each pixel is the average of the texels it covers, so far water and far ground are even where the console's glitter (the ground's textures from copies of them averaged ahead of time, which the GPU filters: a few lookups a pixel at any distance, [draw distance](draw-distance.md#the-far-grounds-averaged-copies)); and the ground keeps one picture at every distance, where the game changes to a half-size copy of it two cells from the aircraft (in the mountains of mission 2 the ground's textures shifted there as the aircraft came closer). `console`: the nearest texel, and the game's half-size copies far, as the console draws |
| `farbits` | graphics | `16` (the default), `8` | how the far ground's averaged copies (`far=smooth`; [draw distance](draw-distance.md#the-far-grounds-averaged-copies)) are kept in the GPU's memory. `16`: sixteen bits a channel (half floats on OpenGL ES), 44 MB. `8`: eight bits, 22 MB, in the one format every graphics driver stores, filters and uploads alike. With `8` the copies' smallest levels, the farthest ground's, round the faintest shares of a texel's drawn texels: a pixel there covering a few drawn texels among hundreds is left undrawn, and the colour of one covering few is a shade or two off, at the edges of see-through textures in the distance. In mission 3's flight 0.5% of the pixels are another colour with `8`, by 1 of 255; mission 16's river, a few bright texels among undrawn ones, is averaged the same (`far-picture-8`). Try `8` if the far ground shows static or textures that do not belong there |
| `depth` | graphics | `on` (the default), `off` | with `vertices=native`, what is drawn in 3D is drawn by its depth: of two things at one place on the screen the nearer shows. The console has no depths, and the game draws far to near by a table of some two thousand places, where a part of an aircraft could show through another (a nozzle through the wing) and a far hillside over a near one. Smoke, explosions and exhausts are drawn after the rest, behind what is before them. In the menus, the hangar's aircraft and KEY CONFIG's controller are drawn by their depths too: two of their faces nearly as far no longer change places as the model turns, which made it flicker through itself. `off`: the game's order alone |
| `shading` | graphics | `pixel` (the default), `console` | what the game shades at a polygon's corners, with `vertices=native`. `pixel` works the same formulas out at every pixel: the sun's light on the player's aircraft seen from behind (`model=original`), from the model's own normals, so a curved panel is lit across its curve and not in flat steps from corner to corner; and the ground's and the buildings' fade into the haze at the horizon, which follows each pixel's distance in one smooth band, where the game fades a whole face at a time, in 16 steps, and the far ground ends in a zigzag of faces. At a corner the light is the game's colour to within a shade of 255, and at the distances of the game's 16 steps the haze is the game's ([native 3D](native-3d.md#shading-per-pixel-done)). `console` shades at the corners and by the face, as the console does. Where the graphics driver is OpenGL ES 2 (the web), it is always the console's |
| `distance` | gameplay | `console` (the default), `far`, `farther` | how far out the flight's world is drawn, with `vertices=native`. `console`: as the console draws it, the ground and what stands on it to 17 cells of the map (34,814 of the game's units), aircraft, ground units, missiles and effects to half that. `far`: all of it twice as far, the haze at the horizon moved back with it; `farther`: four times as far. Targets are seen sooner, which changes the game's balance, so it starts as the console's; the game itself plays the same, state for state. `farther` draws some two thousand more cells of ground a frame; the GPU's time for them, with the far ground drawn from its averaged copies, is about what the console's distance takes ([draw distance](draw-distance.md#the-far-grounds-averaged-copies)) |
| `retarget` | gameplay | `original` (the default), `auto`, `manual` | how the player's target changes without a press of the target button (△). The game drops a target that is destroyed, or no longer one to take, at once, and one that is off the screen (behind, past its sides, too far) after a second while an enemy is on the screen; with no target and an enemy on the screen it picks the nearest on the screen, as a press of the button would, so that a target that turns out of view is replaced by another in front. Its screen ends 15 pixels in from the console's sides, at 145/160 of the screen's half-width and 105/120 of its half-height. `original` and `auto` both go by the game's rule, and differ only in a window wider or taller than 4:3 with `widescreen=on`: `original` keeps the console's share of the window, 145/160 and 105/120 of its half-width and half-height, so a target is dropped as far from the window's edge, in proportion, as from the console's (at 16:9, 20 of the window's 427 console pixels in from each side and 15 of its 240 from the top and the bottom, where `auto` has 15 and 15); `auto` takes the whole window, 15 pixels in from its edges. In a 4:3 window the two are the game's. `manual` is as in later Ace Combat games: the target stays the player's, off the screen with its arrow pointing to it, until the button is pressed or it is destroyed; then the game picks the nearest enemy ahead as it does, which keeps a chain of kills going without a press after each. `manual`'s screen is `auto`'s. A target the HUD cannot show, an aircraft hidden past its detection range, goes by the game's rule with each. It changes what the player's missiles and wingman go for, so it starts as the game's |
| `resample` | sound | `console` (the default), `sinc`, `linear` | how the sounds are played at their pitch and the music taken to the output's 44,100 samples a second. The game's sounds are recorded at 5,000 to 22,000 samples a second and played faster or slower for each note; between two of their samples something must be made up. `console` does it as the console's sound chip does, by its 4-point Gaussian interpolation, which softens the highs (a tone at a quarter of a sound's rate 3 dB down, at a third 6) and leaves little above them; the music, at 37,800, by the console's CD decoder's filter, flat to its top and 0.9 dB quieter. `sinc` keeps each sound clear to its own top and adds nothing above it (a windowed sinc, 32 samples wide): brighter than the console's, none of linear's edge. `linear` draws a straight line between two samples, as releases up to 0.5 did: brighter than the console's, but it adds copies of the highs above them (aliasing), a harsh edge on high sounds, up to 4 dB more above 16 kHz in a flight. It starts as the console's, which the game's sounds were made for. The sound comes from your computer's sound device at 44,100 a second, as the console's did ([architecture](architecture.md#sound)) |
| `touch` | quality of life | `auto` (the default), `always`, `off` | the touch controls, a stick and the controller's buttons drawn over the game ([controls](controls.md#touch)): `auto` shows them while no game controller is connected, on a touch screen (on Android from the start, on a computer once the screen is touched); `always` shows them with a game controller connected too, and on any screen; `off` never |
| `touchlayout` | quality of life | `right` (the default), `left` | where the touch controls' buttons are: `right`, the buttons on the right and the stick on the left; `left`, the other way about. L1, L2, R1 and R2 keep their sides |
| `touchsize` | quality of life | `medium` (the default), `small`, `large` | the touch controls' size: `small` four fifths of `medium`, `large` a fifth more |
| `touchopacity` | quality of life | `50` (the default), `25`, `75`, `100` | how much the touch controls cover the game, in percent: their fills and outlines, brighter where a finger holds them |
| `trace` | extras | `off` (the default), `on` | `on` keeps a record of the last frames drawn for F9 to write, to find what moves unevenly (below) |

`trace=on` keeps PsyCross's record of the last 600 frames of the flight
drawn (five seconds at 120 a second, some 15 MB), what each polygon was
and where its corners were drawn; F9 writes them to a file
`trace-DATE-TIME.txt` beside `alphaville.cfg`, for `tools/motion.py` to
find what moved unevenly ([releases](release.md)). It is off by default,
and always off on the web. The record costs the main thread time for
every polygon drawn: with `distance=farther`, some 2 ms of a frame of
22,000 vertices on an M1, where its text written by the C library's
`snprintf` took 13 ms (and more with MSVC's). Leave it off but to send
a trace.

## Changed during play

Every setting above but `disc` can be changed while the game runs, and
takes effect at once: at the next frame, or, for `framerate` and `logic`,
at the next step of the game's in the flight, a frame or two later (with
`logic=display` the step under way is cut to end on one of the game's
30ths, so that the console's logic picks up there; in the title's and the
briefings' screens at the next frame, elsewhere when the flight starts). The change is written to `alphaville.cfg` at
once. What the game builds for a frame is drawn at the next, so a change
of how the 3D is built (`vertices`, `textures`) shows a frame after it
takes effect. None but `retarget` and `widescreen` changes what the game
does: `retarget=manual` only where the game would have taken a target
away, and `widescreen=on` only in a window that is not 4:3, where a target
past the console's screen is one the HUD can take (by the console's
share of the window with `retarget=original`, by the whole window with
`auto` and `manual`). The
`settings` test changes each one both ways in a flight and finds the
game's state as without the changes, the `retarget` tests find the
game's own changes of the target with `original` and `auto` and none of
those with `manual`, `retarget-wide` a target at the side of a wide
window kept with `auto` where 4:3 takes it away, and
`retarget-original-wide` one past the console's share of a wide window
taken away with `original` and kept with `auto` ([testing](testing.md)).

What is read only at the start: `disc` (the disc image is opened before
anything else) and `controls.cfg` (the keys and controller inputs,
[controls](controls.md)). A setting that needs a restart is marked so in
the menu, and its key's note says "after a restart"; none of those above
does.

**Keys.** A key each changes a setting to its next value, after the last
the first, and a note says the new value at the top of the window for two
seconds; the keys are in `controls.cfg` (`key.SETTING`, [controls](controls.md#settings-during-play)):

| Key | Setting | Key | Setting |
|---|---|---|---|
| 1 | `framerate` | 7 | `edges` |
| 2 | `logic` | 8 | `dither` |
| 3 | `vertices` | 9 | `lines` |
| 4 | `textures` | 0 | `widescreen` |
| 5 | `filtering` | - | `hud` |
| 6 | `far` | = | `model` |

`sprites`, `text`, `pictures`, `movies`, `depth`, `shading`, `farbits`, `distance`, `retarget`, `resample`, `touch`,
`touchlayout`, `touchsize`, `touchopacity` and `trace` have none until one is
given them.

**The menu.** F1, a game controller's guide button (or its share or
capture button, where it has one), back and start held together half a
second (Select and Start; the game is given neither), or the system's
Back (Android's back button and back gesture) opens the settings menu
over the game, and closes it again. It lists the settings by their kind (Graphics,
Sound, Quality of life, Gameplay, Extras), each with its values, the one chosen marked; the help of the
setting under the pointer, the keys' or the controller's focus is below
the list. Under Extras are also the level select and the game's model
viewer, which start from the title's menu ([extras](extras.md)). The arrow keys or the controller's directional pad move about
it, Space, Enter or the controller's bottom button chooses, and Escape,
the controller's right button, Back or the menu's key closes it; the mouse
works too. The controller moves about the menu once nothing on it is
held, so the buttons that opened it do nothing there. While it is open the game is given nothing from the keyboard or
the controllers (what is held as it closes is kept from the game until it
is let go), but it does not pause: pause first (Start) to change settings
at leisure.

For example, to keep the console's look:

```
disc=/path/to/Ace Combat 2 (USA).cue
textures=console
vertices=console
widescreen=off
```
