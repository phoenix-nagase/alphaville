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

## 0.2: graphics

Done:

- Rendering at the window's resolution, up to 1,920 lines inside (4K and 8K
  are scaled up from that).
- Sub-pixel vertices and textures in perspective: no wobble, no sliding
  textures (`vertices=console`, `textures=console` for the console's).
- Widescreen at any shape, 32:9 and past (`widescreen=off` for 4:3);
  `hud=edges` puts the HUD's corners in the window's.
- Settings in `alphaville.cfg` ([settings](settings.md)).
- Sanitizers (AddressSanitizer, UndefinedBehaviorSanitizer) over every
  mission and the campaign; CI's checks under both ([testing](testing.md)).

To do:

- Tall windows filled: the 4:3 width kept, more shown above and below.

## 0.3: controls

- **Camera on the right stick**, looking around the aircraft; the throttle
  and yaw then on the triggers and shoulders.
- **Hold △ to keep the camera on the target**; a tap still picks the next.
- **Every action remappable**, the port's new ones (look, target camera)
  and L3 and R3 included. `controls.cfg` already maps each console button to
  any key or controller input ([controls](controls.md)).
- The disc suite on Linux as well as macOS.

## Later

- **High refresh rate:** drawing between the game's frames, its logic at its
  own rate ([plan](refresh-rate.md)). A release of its own (0.4).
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

As Ship of Harkinian (the Ocarina of Time port) sorts its own; each is a
setting ([settings](settings.md)), so the console's way is a line away.

| Kind | What | Starts |
|---|---|---|
| Graphics | how the game is drawn, not what the player faces | on |
| Quality of life | controls and conveniences that leave what the player faces as it was | on |
| Fixes | the original game's own bugs, fixed (the port's own are simply fixed) | off |
| Gameplay | what the player faces or can do: anything that changes the balance | off |
| Extras | around the game: tools, viewers, menus to jump about | in their own menu |
