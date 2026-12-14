# Roadmap

Alphaville plays Ace Combat 2 natively on modern systems. Every
enhancement is a setting, sorted [by kind](#enhancement-kinds).

## 0.1: the game runs (released 2026-12-07)

- Windows, Linux and web; macOS from source.
- The player's disc image (`.cue`/`.bin`, `.iso`, `.chd`).
- Keyboard and game controllers; saves.

## 0.2: graphics (released 2026-12-08)

- Any resolution, any aspect ratio, widescreen.
- No wobbling polygons or sliding textures.
- The HUD at the window's edges.

## 0.3: controls (released 2026-12-08)

- Control presets: modern, original, original+camera.
- Free look, look back, the target view.
- Analog throttle; every action remappable.

## 0.4: high refresh rate (released 2026-12-10)

- The flight drawn at the display's rate.

## 0.5: native 3D (released 2026-12-11)

- The world drawn as a modern game draws it: real 3D, a depth buffer,
  per-pixel lighting, smooth edges.
- Sharp HUD and text at any window size.
- Every setting changed during play, from a menu (F1).

## 0.6: delta time (released 2026-12-13)

- The game's logic at the display's rate.
- The menus, the hangar and the briefing in widescreen and at the
  display's rate.
- Draw distance.
- Sound resampled as the console's sound chip does.
- Level select and model viewer.
- The platform layer separate from the game's code.

## 0.7

- Automatic target switching as a setting: as the game does, its screen
  the console's share of a wide window or the whole of it, or the target
  kept until a press, as in later games (done: `retarget`,
  [settings](settings.md)).
- Sharper 2D: filters for the HUD's and the menus' text, the menus'
  pictures and the movies (done: `text`, `pictures`, `movies`,
  [2D filters](filters.md)).
- Android: the APK ([android](android.md)), touch controls for playing
  without a controller (done: [controls](controls.md#touch)).

## 1.0

- Every release: Europe, France, Germany and Japan, as well as the USA, in
  one binary, the disc choosing (done: all six play and pass their tests,
  [architecture](architecture.md#every-release-in-one-binary); Japan's
  menu captions, from the console's BIOS, drawn with the Shinonome font).
- The defaults settled (done: two presets, `modern` the default and
  `console`, [settings](settings.md); the settings by their common names,
  and the menu's own descriptions).
- Fixes from playtesting (done: the title's clouds beside the menus in a
  wide window).

## Enhancement kinds

| Kind | What | Starts |
|---|---|---|
| Graphics | how the game is drawn | on |
| Sound | how the game sounds | on |
| Quality of life | controls and conveniences | on |
| Fixes | the original game's own bugs | off |
| Gameplay | anything that changes what the player faces | off |
| Extras | tools and viewers around the game | in their own menu |

Kept as the console's on purpose: the memory card's files, the menus'
pace, and the game's drawing order as the default.
