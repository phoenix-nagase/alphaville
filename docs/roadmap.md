# Roadmap

What each release holds, done and to do. An item becomes an issue when its
work starts. Enhancements are settings, sorted [by kind](#enhancement-kinds).

## 0.1: the game runs (released 2026-12-07)

- Bellissima's C compiled for the host against PsyCross; the three retail
  programs linked into one executable ([architecture](architecture.md)).
- The player's disc image read directly (`.bin`/`.cue`, `.iso`, `.chd`):
  files, streamed music, movies.
- Drawing, geometry, sound, input (keyboard and any game controller, with
  rumble, analog throttle and yaw on the right stick) and saves, native.
- Windows, Linux and web builds; macOS and 64-bit hosts from source.
- Checked: all 30 missions and the whole campaign, unattended, on macOS
  ([the campaign](release.md#the-campaign-checked)); release builds in CI to
  their window, the web through every mission's start.

## 0.2: graphics (released 2026-12-08)

- Rendering at the window's resolution, up to 1,920 lines inside (4K and 8K
  are scaled up from that).
- Sub-pixel vertices and textures in perspective: no wobble, no sliding
  textures (`vertices=console`, `textures=console` for the console's).
- Widescreen at any shape, 32:9 and past (`widescreen=off` for 4:3);
  `hud=edges` puts the HUD's corners in the window's.
- Tall windows filled: the 4:3 width kept, more shown above and below.
- Settings in `alphaville.cfg` ([settings](settings.md)).
- Sanitizers (AddressSanitizer, UndefinedBehaviorSanitizer) over every
  mission and the campaign; CI's checks under both ([testing](testing.md)).

## 0.3: controls (released 2026-12-08)

- **Presets** in `controls.cfg`: modern (new files), original, and
  original+camera ([controls](controls.md)).
- **Look around with the right stick**, from the cockpit and behind the
  aircraft; **R3 looks back**, **L3 changes the view**. In modern the
  throttle is on the triggers and the rudder on the shoulder buttons.
- **Hold △ for the target view**; a tap still picks the next target.
- **Analog throttle** at the pull's share of the aircraft's own rate.
- **The aircraft's model behind it** a setting: the game's own, or the
  whole model the replays use (`model=replay`).
- **Every action remappable**, the port's new ones (the look, look back)
  included; the hold time too.
- A development build's script plays a game controller of its own, and logs
  the game's state and the camera: the `look` test checks that the game
  plays the same with the look as without ([testing](testing.md)).

## 0.4: high refresh rate (released 2026-12-10)

- **`framerate=display`**: the flight drawn at the display's rate (60, 120,
  144 a second or more) between the game's frames, its logic at its own 30
  ([plan](refresh-rate.md)). The camera, the aircraft, the missiles, the
  gun's rounds, the ground's scroll, the sky and the HUD's target boxes,
  pitch ladder, tapes and radar move between them.
- The ground, the buildings and the sky placed without the game's rounding
  to pixels, so they hold still at any rate.
- A motion trace of what is drawn, frame by frame (`trace=on` and F9, or
  `--trace-motion`), and `tools/motion.py`, which finds what moves
  unevenly ([settings](settings.md)).

## 0.5: native 3D

- **The world's meshes drawn as a modern game draws them** ([plan](native-3d.md)):
  the ground, the buildings and the models handed to the GPU in 3D, with
  its clipping and textures in perspective, in the game's own order. No
  more textures that readjust as the ground comes closer (the game's cuts
  of near cells), no polygons lost near the camera.
- The demo and the replays drawn between their recorded poses.

## 0.6: delta time

- **Logic at the display's rate**: the flight's per-frame quantities
  (speeds, timers, smoothing, chances per frame) named in Bellissima and
  made functions of the time step, one system at a time behind a setting.
  Kept exact at 30 Hz (the same state digests as the console's logic over
  every mission) and checked against the 30 Hz game at other rates. The
  tools and lessons go to Stagecoach for other ports.

## Later

- **Remastered aircraft models** (Graphics; a stretch goal): the player's
  aircraft complete from every side, with the moving controls and the
  sun's light of the game's model behind it, as `model=remastered`.
- **Native 4K and 8K:** a render target the size of the display rather than
  of all of VRAM, which caps it at 1,920 lines now.
- **Draw distance** (Gameplay, off by default): ground, aircraft and targets
  further out, the fog moved back with them.
- **Wingman orders in flight** (Gameplay).
- **Level select** and **model viewer** (Extras), from the game's own debug
  menu and aircraft viewer.
- **Android**, then other platforms.
- **The other releases** (Europe, France, Germany, Japan), which Bellissima
  builds from the same source.

## Enhancement kinds

Each is a setting ([settings](settings.md)), so the console's way is a line
away.

| Kind | What | Starts |
|---|---|---|
| Graphics | how the game is drawn, not what the player faces | on |
| Quality of life | controls and conveniences that leave what the player faces as it was | on |
| Fixes | the original game's own bugs, fixed (the port's own are simply fixed) | off |
| Gameplay | what the player faces or can do: anything that changes the balance | off |
| Extras | around the game: tools, viewers, menus to jump about | in their own menu |
