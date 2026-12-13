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

- Wingman orders in flight.
- Automatic target switching as a setting: as the game does, its screen
  the console's share of a wide window or the whole of it, or the target
  kept until a press, as in later games (done: `retarget`,
  [settings](settings.md)).
- Sharper 2D ([started](hud-vector.md)): the HUD's and the menus' text
  as the port's own vector letters (`text=vector`), filters for the menus'
  pictures and the movies (`pictures`, `movies`); the HUD's marks and
  scales as strokes to come.
- Remastered aircraft models, worked out from the game's own as it runs
  ([started](models.md): the player's whole model lit by the sun).
- Android: the APK ([android](android.md)), touch controls for playing
  without a controller (done: [controls](controls.md#touch)).

## 1.0

- Every release: Europe, France, Germany and Japan, as well as the USA.
- The defaults settled.
- Fixes and new options from playtesting.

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
