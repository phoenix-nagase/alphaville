# Settings

`alphaville.cfg`, in the player's folder (the [README](../README.md) lists
it for each system), holds the settings, a line `key=value` each. They can
be changed during play, by a key each or in the settings menu (F1; [below](#changed-during-play)),
which write the file; or the file edited while the game is closed (the
game writes it over when a setting changes). A line the port does not know
is kept as it is.

Each setting but `disc` is in one of the settings menu's groups: graphics,
sound, controls and debug.

**Presets.** `preset`, the menu's first row, sets the graphics and sound
settings below at once (all but the touch controls' and `trace`):
`modern`, the port's recommended settings, every setting's default, which a
new install has; or `console`, the PlayStation's picture and behaviour
([below](#the-console-preset)). Choosing one (in the menu or by its key)
also changes `controls.cfg`'s preset, to `modern` or `original`
([controls](controls.md#presets)), keeping the lines changed there. A
setting changed afterwards keeps its change, and `preset` then shows
`custom`, which is only shown and saved, never chosen; choosing `modern` or
`console` again sets them all back. `preset` is written to
`alphaville.cfg` as the settings have it: a line put there by hand does not
choose the preset (choose it in the menu, by its key, or set each setting).
An `alphaville.cfg` of a release before 1.0 has no preset line: it keeps
every value it has, and where it has no line the default before 1.0 (the
console's `dithering`, `pictures`, `text`, `movies`, `hud`, `framerate`,
`drawdistance` and `retarget`), so an upgrade changes nothing; it is
written back with `preset=custom`, or a preset's name if its values are
that preset's.

| Key | Kind | Values | What |
|---|---|---|---|
| `disc` | | a path | the disc image, remembered the first time it is given; any of the six releases ([README](../README.md#playing)), which the disc itself names |
| `preset` | graphics | `modern` (the default), `console`; `custom` shown | modern: recommended settings for best modern experience. console: original PSX style. The settings below at once ([above](#settings)) |
| `perspective` | graphics | `on` (the default), `off` | how textures lie on polygons: `on` as on a surface seen at an angle; `off` across the screen, as the console draws them, sliding and bending on large polygons up close. Perspective needs `vertices=native` or `precise`; with `off` here, `vertices=native` draws as `precise`, the game's polygons, since what the GPU draws in 3D is always in perspective |
| `widescreen` | graphics | `on` (the default), `off` | `on` fills the window, whatever its shape, in the flight and in the title's and the briefings' screens: wider than 4:3, more of the world at the sides; narrower, square or tall, the console's width kept and more above and below. The screens' text and pictures stay at the console's proportions in the middle, their 3D and their frames reaching the window's edges ([the screens](architecture.md#widescreen)); the boot's logos and the movies stay 4:3 with black bars. In the flight the HUD's targets are those on the whole screen, as far as its sides wherever the window puts them: a target in the part past the console's 4:3 has its box, the target button goes to it, the game picks it and does not take it away as off the screen (with either `retarget`; [the targets](architecture.md#widescreen)). `off` keeps the console's 4:3 with black bars on every screen, and its targets |
| `hud` | graphics | `edges` (the default), `center` | in a window that is not 4:3, `edges` puts the HUD's corners in the window's: the fuel at the top left, the radar and the map at the bottom left, the damage display, the missiles and the time at the bottom right; the speed, altitude, heading and sight stay in the middle; and the hangar's stat bars, with their frame and labels, at the window's left edge. `center` keeps the whole HUD, and the stat bars, around the console's 320 by 240. Either way the stat bars are as long as the console's |
| `model` | graphics | `original` (the default), `replay` | the player's aircraft seen from behind it. `original` is the game's own model for that view, made to be seen from behind: its ailerons, elevators and airbrakes move with the controls and it is lit by the sun, but it has no faces below or ahead of it (turning the view there, the far side's faces are drawn from their backs to fill the gaps). `replay` is its whole model, as the replays and the enemies flying it are drawn: complete from every side, with fixed shading and no moving parts. A model of your own for the aircraft, if there is one in the folder, is drawn for the game's with both ([models](models.md)). Either is kept the whole flight, the view turned or not; the replays draw the whole model with both, as on the console. Both presets have `original`, each being better at something |
| `framerate` | graphics | `deltatime` (the default), `console`, `interpolation` | the frames a second of the flight, its replay, the title's demo and the menus. `console` draws one for each of the game's, 30 a second in the flight and 60 in the menus (25 and 50 in the PAL releases: Europe, France and Germany), as the console does; `interpolation` draws as many as the display shows (60, 120, 144 a second or more), between the game's, whose logic keeps its own 30 and 60. The camera, the aircraft, the missiles, the gun's rounds, the debris, the smoke, the explosions and the ground's scroll move between the game's frames; so do the HUD's target boxes, pitch ladder, tapes and radar; its text and numbers still change at its 30 a second ([to come](refresh-rate.md)). In the menus the hangar's model, the maps, the cursors, the panels, the fades and the title's sky move between the game's frames; what stays in place (a menu's letters as its highlight moves) stays there, and a change of screen has none between. The picture is one of the game's frames (a 30th of a second, in the menus a 60th) behind, as interpolation needs |. `deltatime` has the flight's logic stepped once for each frame the display shows, each step as long as that frame took, not 30 times a second ([the clock](architecture.md#the-clock), [the display's own steps](architecture.md#the-displays-own-steps)). The controls are read for every frame and the player's aircraft answers in it, the camera with it, at the time the logic has come to rather than a 30th of a second behind ([the player on the clock](architecture.md#the-player-on-the-clock)): a push of the stick shows some 10 ms later at 144 a second, against 54. The game's clocks move so, and the gun's rounds, the missiles, the debris, the smoke and the explosions ([amounts per step](architecture.md#amounts-per-step)), and the other aircraft, the ground units and the ships, which still decide 30 times a second ([the other actors on the clock](architecture.md#the-other-actors-on-the-clock)); the views after the flight, the replay and the title's demo are drawn at the logic's time too. The menus, which delta time leaves at their 60 steps a second, are drawn as with `interpolation`. A frame that comes late (a dropped frame, a hitch) is a longer step, up to a 30th of a second: a computer or display slower than 30 frames a second slows the game, as the console did. On a display of 30 a second it is the console's game, state for state; faster, the aircraft takes each change of the controls when it is made, not at the next 30th, and flies within a few degrees and a sixth of a second's way of where the console's logic would have it; the campaign plays the same |
| `vertices` | graphics | `native` (the default), `precise`, `console` | how the 3D is drawn. `native` gives the GPU the ground, the buildings, the aircraft, the missiles and the effects (smoke, explosions, exhausts, the gun's rounds, rain, stars) in 3D, as a modern game does ([native 3D](native-3d.md)): the ground's faces are drawn whole at every distance, where the game cuts them finer as they come closer, so its textures no longer shift as the aircraft comes down; a face that reaches behind the camera is clipped there, not dropped; and a far aircraft is drawn with all its faces, where the game leaves out those too small for the console's pixels; and smoke next to the camera is as large as it is, where the console squeezes the whole puff onto the screen. `precise` draws the game's own polygons where the 3D was projected, between the console's pixels, so the scene holds still and its edges are smooth when the window is larger than the console's 320x240 (0.4's drawing). `console` draws them at whole pixels of 320x240, as the console does, with its wobbling polygons |
| `bilinear` | graphics | `off` (the default), `on` | the textures of the 3D (with `vertices=native`): `off` shows each texel as a square, as the console does; `on` blends the four texels about each pixel (bilinear filtering), each looked up in its palette first, and takes none from outside the polygon's own part of the texture, so that what lies beside it in the console's video memory does not show at its edges; with `mipmapping=on`, where a texture is drawn smaller than it is, its mipmaps are blended whatever this setting is ([draw distance](draw-distance.md#the-meshes-mipmapped-copies)), so that the far ground does not shimmer as it moves. A texture of the player's own model ([models](models.md)) is blended too, over its whole picture. The HUD, the text and the menus are not filtered by it (`sprites`, `text` and `pictures` are theirs). Both presets have it off, because it changes the look: the game's textures are small, and smoothed they are soft |
| `resolution` | graphics | `100` (the default), `75`, `50`, `25`, `console` | the size the screen is drawn at, in percent of the window's pixels each way: `50` in a window of 2000x1200 draws 1000x600, a quarter of the pixels, and scales it to the window (`upscale`). Never fewer rows than the console's 240: `25` in a window of 1280x720 (320x180) draws 427x240. `console` draws the console's own, 240 rows as wide as the window's shape makes them. Everything is drawn at it, the HUD and the menus too. A lower one costs the GPU less, roughly in proportion to the pixels, and smooth edges' samples with them: on a tablet of 2000x1200 with an Adreno 618, a GPU that cannot fill its whole screen at 30 frames a second ([what a frame costs](native-3d.md#frame-cost)). Neither preset sets it |
| `upscale` | graphics | `sharp` (the default), `nearest`, `bilinear` | how a `resolution` under 100 is scaled to the window. `nearest` shows each of its pixels as a block of the window's, even at `50` and `25` (two or four of the window's pixels each way) and uneven at `75` (a block of two now and then among those of one); `sharp` shows them as the same blocks, made even at any scale by blending the window's pixel at a block's side with the next block (sharp bilinear); `bilinear` blends each with its neighbours, softer. At `100` the three are the same. Neither preset sets it |
| `msaa` | graphics | `on` (the default), `off` | `on` draws every polygon's edges anti-aliased (four samples a pixel, where the graphics driver has them); `off` draws each pixel whole. Smooth edges take the GPU a few milliseconds more a frame, more in a larger window (on an Apple M1, 1 to 4 ms at 1280x960 and some 6 at 2560x1920, [what a frame costs](native-3d.md#frame-cost)); `off` gives that back on a slower GPU or at a high refresh rate |
| `dithering` | graphics | `off` (the default), `on` | `on` draws shaded polygons with the console's dither, a pattern of four by four pixels that hid the steps of its 15-bit colours (a pixel of the window a cell, finer than the console's); `off` draws them plain |
| `thinlines` | graphics | `on` (the default), `off` | the HUD's lines in the flight and the title's demo: the pitch ladder, the sight, the radar's frame and lines, the tapes' marks. `on` draws them half a pixel of the console's wide, at the window's resolution (two of its pixels at 1280x960, and at least one), where they were; a box's sides lie against its inside, so the radar's frame still meets its square. `off` draws them a pixel of the console's wide, as it does. The menus' lines stay the console's |
| `sharpbilinear` | graphics | `on` (the default), `off` | the 2D's textures (the HUD's text, numbers and pictures, the menus' text and pictures, the briefing's) in a window whose size is not a whole number of times the console's 320 by 240: at 1920x1080 a pixel of the console's is four and a half of the window's. `off` shows each texel as the nearest pixel has it, so texels are four pixels wide and five by turns and text looks uneven. `on` makes every texel as wide as the scale: a pixel within one texel is that texel, and a pixel across the line between two is their blend by how much of it each covers, each looked up in its palette first, none from outside the sprite's own part of the texture; see-through sprites are blended as the console blends them. Where the scale is whole (1280x960, 2560x1440; 1280x720 and other 16:9 sizes of whole height, to a 200th) both are the same picture, pixel for pixel. Everything stays where the game draws it. Where the graphics driver is OpenGL ES 2 (the web), it is always the console's ([native 3D](native-3d.md#the-2d-sharp-at-every-window-size)) |
| `pictures` | graphics | `scale2x` (the default), `nearest`, `bilinear` | the menus' pictures (the title's room, the briefings', the hangar's): `nearest` draws their texels as `sprites` does; `bilinear` blends the four texels about each pixel; `scale2x` draws each texel as four quarters that fill the steps of diagonal edges and leave the rest as it is, a pixel-art filter ([2D filters](filters.md)). The text (`text`) and the flight's HUD are not filtered |
| `text` | graphics | `scale2x` (the default), `nearest`, `bilinear` | the HUD's and the menus' text and numbers (the speed, the altitude, the tapes' and the pitch ladder's numbers, the compass, the targets' names and ranges, the labels, the radio's messages; the menus' letters) and the other small 2D pieces drawn from the game's textures (marks, icons): the 2D primitives fewer than 16 texels across or down, in the flight and in the menus. `nearest` draws their texels as `sprites` does; `bilinear` blends the four texels about each pixel; `scale2x` draws each texel as four quarters that fill the steps of diagonal edges and leave the rest as it is, a pixel-art filter ([2D filters](filters.md)). Neither takes a texel from outside the primitive's own. The HUD's larger pieces (the warnings, the sights) and the menus' pictures are not filtered by it (`pictures` is the latter's) |
| `movies` | graphics | `bicubic` (the default), `nearest`, `bilinear` | the movies' pictures, 320 by 160 on the disc: `nearest` draws each pixel as a square; `bilinear` blends the four about each of the window's pixels (bilinear); `bicubic` the sixteen about it (Catmull-Rom), crisper than `bilinear` |
| `mipmapping` | graphics | `on` (the default), `off`, `console` | textures drawn smaller than they are, with `vertices=native`: the far ground, and anything seen along its surface. `on`: mipmaps, sampled as `bilinear` says (with `bilinear=on` trilinear, and anisotropic where the driver has it, up to 16 times; with `off` each level's nearest texel, square as the console's, the two levels about the pixel's size blended): each face's part of the texture is copied once, through its palette, with its smaller copies made ahead of time, so each pixel is the average of the texels it covers and far water and far ground are even where the console's glitter ([draw distance](draw-distance.md#the-meshes-mipmapped-copies)); and the ground keeps one picture at every distance. `off`: no mipmaps of any kind: the nearest texel at every distance, of the same picture, so the far ground glitters but nothing changes as it comes closer. `console`: as the console draws: the nearest texel, and the game's own level of detail, a half-size copy of a ground texture two cells from the aircraft, which the ground changes to and from as the aircraft moves (in the mountains of mission 2 the ground's textures shift there). With other `vertices` the game draws its own ground, as `console`. Where the graphics driver is OpenGL ES 2 (the web), `on` is `off`: it has no array textures for the copies |
| `depthbuffer` | graphics | `on` (the default), `off` | with `vertices=native`, what is drawn in 3D is drawn by its depth: of two things at one place on the screen the nearer shows. The console has no depths, and the game draws far to near by a table of some two thousand places, where a part of an aircraft could show through another (a nozzle through the wing) and a far hillside over a near one. Smoke, explosions and exhausts are drawn after the rest, behind what is before them. In the menus, the hangar's aircraft and KEY CONFIG's controller are drawn by their depths too: two of their faces nearly as far no longer change places as the model turns, which made it flicker through itself. `off`: the game's order alone |
| `pixellighting` | graphics | `on` (the default), `off` | what the game shades at a polygon's corners, with `vertices=native`. `on` works the same formulas out at every pixel: the sun's light on the player's aircraft seen from behind (`model=original`), from the model's own normals, so a curved panel is lit across its curve and not in flat steps from corner to corner; and the ground's and the buildings' fade into the haze at the horizon, which follows each pixel's distance in one smooth band, where the game fades a whole face at a time, in 16 steps, and the far ground ends in a zigzag of faces. At a corner the light is the game's colour to within a shade of 255, and at the distances of the game's 16 steps the haze is the game's ([native 3D](native-3d.md#shading-per-pixel-done)). `off` shades at the corners and by the face, as the console does. Where the graphics driver is OpenGL ES 2 (the web), it is always the console's |
| `drawdistance` | graphics | `far` (the default), `farther`, `console` | how far out the flight's world is drawn, with `vertices=native`. `console`: as the console draws it, the ground and what stands on it to 17 cells of the map (34,814 of the game's units), aircraft, ground units, missiles and effects to half that. `far`: all of it twice as far, the haze at the horizon moved back with it; `farther`: four times as far. Targets are seen sooner, which changes the game's balance (the `console` preset keeps the console's distance); the game itself plays the same, state for state. `farther` draws some two thousand more cells of ground a frame; the GPU's time for them, with the far ground drawn from its averaged copies, is about what the console's distance takes ([draw distance](draw-distance.md#the-meshes-mipmapped-copies)) |
| `retarget` | graphics | `manual` (the default), `original`, `auto` | how the player's target changes without a press of the target button (△). The game drops a target that is destroyed, or no longer one to take, at once, and one that is off the screen (behind, past its sides, too far) after a second while an enemy is on the screen; with no target and an enemy on the screen it picks the nearest on the screen, as a press of the button would, so that a target that turns out of view is replaced by another in front. Its screen ends 15 pixels in from the console's sides, at 145/160 of the screen's half-width and 105/120 of its half-height. `original` and `auto` both go by the game's rule, and differ only in a window wider or taller than 4:3 with `widescreen=on`: `original` keeps the console's share of the window, 145/160 and 105/120 of its half-width and half-height, so a target is dropped as far from the window's edge, in proportion, as from the console's (at 16:9, 20 of the window's 427 console pixels in from each side and 15 of its 240 from the top and the bottom, where `auto` has 15 and 15); `auto` takes the whole window, 15 pixels in from its edges. In a 4:3 window the two are the game's. `manual` is as in later Ace Combat games: the target stays the player's, off the screen with its arrow pointing to it, until the button is pressed or it is destroyed; then the game picks the nearest enemy ahead as it does, which keeps a chain of kills going without a press after each. `manual`'s screen is `auto`'s. A target the HUD cannot show, an aircraft hidden past its detection range, goes by the game's rule with each. It changes what the player's missiles and wingman go for (the `console` preset keeps the game's) |
| `resample` | sound | `gaussian` (the default), `sinc`, `linear` | how the sounds are played at their pitch and the music taken to the output's 44,100 samples a second. The game's sounds are recorded at 5,000 to 22,000 samples a second and played faster or slower for each note; between two of their samples something must be made up. `gaussian` does it as the console's sound chip does, by its 4-point Gaussian interpolation, which softens the highs (a tone at a quarter of a sound's rate 3 dB down, at a third 6) and leaves little above them; the music, at 37,800, by the console's CD decoder's filter, flat to its top and 0.9 dB quieter. `sinc` keeps each sound clear to its own top and adds nothing above it (a windowed sinc, 32 samples wide): brighter than the console's, none of linear's edge. `linear` draws a straight line between two samples, as releases up to 0.5 did: brighter than the console's, but it adds copies of the highs above them (aliasing), a harsh edge on high sounds, up to 4 dB more above 16 kHz in a flight. Both presets have the console's, which the game's sounds were made for. The sound comes from your computer's sound device at 44,100 a second, as the console's did ([architecture](architecture.md#sound)) |
| `touch` | controls | `auto` (the default), `always`, `off` | the touch controls, a stick and the controller's buttons drawn over the game ([controls](controls.md#touch)): `auto` shows them while no game controller is connected, on a touch screen (on Android from the start, on a computer once the screen is touched); `always` shows them with a game controller connected too, and on any screen; `off` never |
| `touchlayout` | controls | `right` (the default), `left` | where the touch controls' buttons are: `right`, the buttons on the right and the stick on the left; `left`, the other way about. L1, L2, R1 and R2 keep their sides |
| `touchsize` | controls | `medium` (the default), `small`, `large` | the touch controls' size: `small` four fifths of `medium`, `large` a fifth more |
| `touchopacity` | controls | `50` (the default), `25`, `75`, `100` | how much the touch controls cover the game, in percent: their fills and outlines, brighter where a finger holds them |
| `trace` | debug | `off` (the default), `on` | `on` keeps a record of the last frames drawn for F9 to write, to find what moves unevenly (below) |

`trace=on` keeps PsyCross's record of the last 600 frames of the flight
drawn (five seconds at 120 a second, some 15 MB), what each polygon was
and where its corners were drawn; F9 writes them to a file
`trace-DATE-TIME.txt` beside `alphaville.cfg`, for `tools/motion.py` to
find what moved unevenly ([releases](release.md)). It is off by default,
and always off on the web. The record costs the main thread time for
every polygon drawn: with `drawdistance=farther`, some 2 ms of a frame of
22,000 vertices on an M1, where its text written by the C library's
`snprintf` took 13 ms (and more with MSVC's). Leave it off but to send
a trace.

## Changed during play

Every setting above but `disc` can be changed while the game runs, and
takes effect at once: at the next frame, or, for `framerate`,
at the next step of the game's in the flight, a frame or two later (with
`framerate=deltatime` the step under way is cut to end on one of the game's
30ths, so that the console's logic picks up there; in the title's and the
briefings' screens at the next frame, elsewhere when the flight starts). The change is written to `alphaville.cfg` at
once. What the game builds for a frame is drawn at the next, so a change
of how the 3D is built (`vertices`, `perspective`) shows a frame after it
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
[controls](controls.md)), which is read again when a preset is chosen. A setting that needs a restart is marked so in
the menu, and its key's note says "after a restart"; none of those above
does.

**Keys.** A key each changes a setting to its next value, after the last
the first, and a note says the new value at the top of the window for two
seconds; the keys are in `controls.cfg` (`key.SETTING`, [controls](controls.md#settings-during-play)):

| Key | Setting | Key | Setting |
|---|---|---|---|
| 1 | `framerate` | 7 | `msaa` |
| 2 | | 8 | `dithering` |
| 3 | `vertices` | 9 | `thinlines` |
| 4 | `perspective` | 0 | `widescreen` |
| 5 | `bilinear` | - | `hud` |
| 6 | `mipmapping` | = | `model` |

`preset`, `sharpbilinear`, `text`, `pictures`, `movies`, `depthbuffer`, `pixellighting`, `drawdistance`, `resolution`, `upscale`, `retarget`, `resample`, `touch`,
`touchlayout`, `touchsize`, `touchopacity` and `trace` have none until one is
given them.

**The menu.** F1, a game controller's guide button (or its share or
capture button, where it has one), back and start held together half a
second (Select and Start; the game is given neither), or the system's
Back (Android's back button and back gesture) opens the settings menu
over the game, and closes it again. The [Cheats tab](cheats.md) also
includes a save editor at the title screen. The Settings tab lists the settings by their kind (Graphics,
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

For example, the modern preset with the console's dither and 2D (a file
without a `preset` line is read as one of a release before 1.0, above):

```
disc=/path/to/Ace Combat 2 (USA).cue
preset=custom
dithering=on
pictures=nearest
text=nearest
```

## The console preset

`preset=console` sets these; `modern` sets every setting's default (the
table above). Both leave `bilinear` off, `model` at `original` and
`resample` at `gaussian`; neither sets `resolution` or `upscale`, which
are the GPU's to choose, not the picture's.

| Setting | `console` | Setting | `console` |
|---|---|---|---|
| `vertices` | `console` | `sharpbilinear` | `off` |
| `perspective` | `off` | `pictures` | `nearest` |
| `mipmapping` | `console` | `text` | `nearest` |
| `depthbuffer` | `off` | `movies` | `nearest` |
| `pixellighting` | `off` | `widescreen` | `off` |
| `msaa` | `off` | `hud` | `center` |
| `dithering` | `on` | `framerate` | `console` |
| `thinlines` | `off` | `drawdistance` | `console` |
| `retarget` | `original` | `controls.cfg`'s preset | `original` |
