# Filters for the 2D: text, pictures and movies

The game's 2D is small textures: a HUD of 320 by 240 whose digits are four
texels wide, menus in fonts of eight by twenty, movies of 320 by 160. In a
window four or six times that size each texel is a square of the window's
pixels. `sharpbilinear=on` makes those squares even
([native 3D](native-3d.md#the-2d-sharp-at-every-window-size)); the three
settings here filter them instead:

| Setting | What it changes |
|---|---|
| `text=bilinear`, `scale2x` | the HUD's and the menus' text, numbers and marks, filtered |
| `pictures=bilinear`, `scale2x` | the menus' pictures, filtered |
| `movies=bilinear`, `bicubic` | the movies' frames, filtered |

Each starts as the console's ([settings](settings.md)) and changes during
play. None changes what the game does: the same primitives are built, in
the same places; only how PsyCross draws them differs.

## What the game draws

**The flight's HUD** is one texture page, 256 by 256 texels of 16 colours
at (576, 256) of video memory, the same in every mission and in the demo.
Its palettes are one colour each, dark to bright in entries 2 to 15, so a
picture's soft edges are darker entries; the HUD is drawn see-through
(added to what is behind it) and darkened by each sprite's own colour. The
game draws from it with textured rectangles, each a part of the page: the
small digits and letters (4 by 6 texels each), the tapes' decimals, the
pitch ladder's numbers (13 by 6), the compass's points (16 by 7), the
names of what is aimed at and the target boxes' labels (6 high), the large
digits of the missiles left and the time (12 by 12), the labels `FUEL`,
`DAMAGE`, `MSSL` and the others (30 to 32 by 6 to 8), the radio's
proportional font, and the ten warnings (`CAUTION`, `PULL UP`, ...; 80 or 96
by 16). The sights, rings, scales and arrows are in the same page.

**The menus** (the title's and the briefings' screens) print with five
fonts of one page, 256 by 256 at (448, 0), a character a sprite of its
cell (8 by 14, 8 by 20, 8 by 16 or 6 by 12 texels). **The menus'
pictures** (the title's room, the briefing's label, the hangar's panels)
are sprites and upright quads of 16 texels or more each way, from pages of
16 or 256 colours. **The movies** are decoded by the port to true colour
and drawn as two quads from two textures of the host's
([architecture](architecture.md#movies)).

## The filters

Two filters are written for the fork's 2D primitives: `bilinear` blends the
four texels about each pixel, each looked up in its palette first, a texel
the console does not draw left out; `scale2x` draws each texel as four
quarters by the Scale2x rule: a quarter takes the colour of its two
neighbours where they are the same and the two opposite differ, which
fills the steps of diagonal edges and leaves flat areas and straight edges
as they are. Neither takes a texel from outside the primitive's own, so a
picture made of tiles, or a word printed a letter at a time, meets as
before. The fork tells the two kinds apart by size alone, so the filters
work the same on every release's disc, whatever its pages hold:

- `pictures` is for the 2D primitives of 16 texels or more each way, in
  the title's and the briefings' screens (`PsyX_SetPictureFilter`). The
  flight's HUD is never filtered so.
- `text` is for the narrower ones: fewer than 16 texels across or down,
  textured rectangles and upright textured quads, in the flight and in the
  menus (`PsyX_SetTextFilter`). That is the menus' letters, the HUD's
  digits, letters, labels, names, compass points and the pitch ladder's
  numbers, and the other small pieces of the same size (marks, icons).

`movies` is for the movies' frames: `bilinear` blends the four pixels of the
frame about each of the window's, `bicubic` takes the sixteen
about it by Catmull-Rom's cubic, crisper than the blend
(`PsyX_SetRGBAFilter`). A frame is two textures, its left half and its
right; each has a margin of two texels of the frame's own about it, so the
halves meet without a seam under either filter.

At 1440x1080, with `text=scale2x`, a frame of the menus draws up to 259
primitives filtered and one of the flight up to 148.

## Tests

`filters-pictures`, `filters-text` and `filters-movies` count the
primitives drawn filtered (`--log filters`): the pictures in the menus and
not in the flight, the text in both, against `text=nearest`, which filters
none, and the movie's two halves in each of its frames; the game's state is
the same as without the setting. `mesh-gpu` draws sprites with both
filters on and counts each by its kind, and finds no texel from outside a
smoothed sprite. The `settings` test changes all three during a flight
([testing](testing.md)).

## What is left

- The flight's pieces of 16 texels or more each way (the HUD's warnings,
  sights and rings, the banners' big letters, the pause menu) are pictures
  by their size, which the flight does not filter: they keep their texels.
