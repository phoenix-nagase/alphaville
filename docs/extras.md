# Extras

Around the game, not part of it: a level select and the game's own model
viewer, both in the settings menu (F1, or a game controller's guide
button; [settings](settings.md#changed-during-play)) under **Extras**,
for every player, whatever the save has opened. Both start from the
title's menu, the screen with GAME, LOAD and OPTIONS (after the intro
movie, or ✕ through it), where the game can switch modes safely; elsewhere
their buttons are greyed and say so.

## Level select

Any of the 30 missions, at any level, in any aircraft the player can fly:

- **mission**: the arrows step through them, the list picks one. They are
  numbered as the FREE MISSION list orders them, 1 to 33 (14, 18 and 20 are
  not missions), and named as the list names them; one the save has not
  reached is marked so.
- **level**: easy, normal or hard, as the game's Play Level.
- **aircraft**: the 24 the game lets the player fly, the NORMAL line-up's
  16 and the EXTRA line-up's other 8; or the selection's first, the one
  the game's aircraft selection would start on. One the save does not
  offer is marked so.
- **Fly** starts the flight at once; **Briefing** through the mission's
  briefing and the game's aircraft selection, which then offers the
  aircraft chosen as well and starts on it.

The game starts the mission as its FREE MISSION list does, without the
menus (Bellissima's `title_game_update`), with the free mission's own
record of a campaign, so the campaign's save slots are never touched.

**The save.** A start the FREE MISSION list could have made (the list is
offered once the campaign is won in both line-ups, and lists the missions
the save has reached, in the aircraft it has) plays as FREE MISSION: the
mission's records (its best time at the level, the kills, the time
played) are kept, and the title opens at the FREE MISSION list after the
flight, where its Save writes them, as after any free mission. Any other
start leaves the save's progress as it was: what the save has reached is
kept aside as the mission starts and put back when the title comes again
after it (the flight won, lost or left, or the ending after the last
mission), before the game can write the card, and the title opens at its
top menu. A mission the save has not reached is so never marked reached
or cleared, its best time never kept, and the save's file after such a
flight is the file before it. Played this way rather than kept from the
records altogether because a player who has reached a mission expects the
FREE MISSION list's records of it; one who has not has not earned them.
The options (the key and game configurations) are left as they were set,
in the flight's pause too.

## Model viewer

The game's MODEL DISPLAY, which its OPTIONS offer once every aircraft of
the rank grid is earned: a list of 47 models (the player's aircraft, the
enemies', the helicopters, the bombers and the rest), ✕ or START shows
one with its data. The d-pad turns it, R1 or R2 brings it nearer and L1
or L2 takes it further, ✕ or START shows the file's next model (some
have several: the A-4 four), and △ goes back to the list; △ in the list
goes back to the title's menu (from the OPTIONS the game goes back to
them). The port adds the mouse, dragged over the window, and the look (the
right stick in the modern and original+camera presets, the numeric
keypad's 4, 6, 8 and 2 in all: `controls.cfg`'s `lookx` and `looky`,
[controls](controls.md)) to turn it, and the wheel to bring it nearer.

With `vertices=native` (the default) the model is drawn as meshes, as the
flight's models are ([native 3D](native-3d.md#the-models-done)): its
corners where they belong without the console's rounding to whole pixels,
its textures in perspective, and every face that faces the camera,
however thin it looks; with `depthbuffer=on` by depth. With `precise` or
`console` it is the game's drawing.

## How

`src/game/extras.h` says what the menu asks and the game answers; the
game's side is `src/game/replace/dat00/title_screens.c`
([architecture](architecture.md#the-extras)). A development build logs
each start, what the save's progress was put back from, and the viewer's
states (`alphaville: extras: ...`), and has `--title`, `--save-title` and
`--unlock` for the tests ([releases](release.md#the-extras-tests),
[testing](testing.md)).
