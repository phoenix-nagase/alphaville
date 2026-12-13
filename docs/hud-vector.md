# Sharper 2D: vector text, and filters for pictures and movies

The game's 2D is small textures: a HUD of 320 by 240 whose digits are four
texels wide, menus in fonts of eight by twenty, movies of 320 by 160. In a
window four or six times that size each texel is a square of the window's
pixels. `sprites=sharp` makes those squares even
([native 3D](native-3d.md#the-2d-sharp-at-every-window-size)); the three
settings here draw something finer in their place:

| Setting | What it changes |
|---|---|
| `text=vector` | the HUD's text and numbers and the menus' text, drawn as Alphaville's own letters in strokes, at the window's resolution |
| `pictures=smooth`, `scale2x` | the menus' pictures, filtered |
| `movies=smooth`, `cubic` | the movies' frames, filtered |

Each starts as the console's ([settings](settings.md)) and changes during
play. None changes what the game does: the same primitives are built, in
the same places; only how PsyCross draws them differs.

## What the game draws

**The flight's HUD** is one texture page, 256 by 256 texels of 16 colours
at (576, 256) of video memory, the same in every mission and in the demo.
Its palettes are one colour each, dark to bright in entries 2 to 15, so a
picture's soft edges are darker entries; the HUD is drawn see-through
(added to what is behind it) and darkened by each sprite's own colour. The
game draws from it with textured rectangles, each a part of the page:

| What | Where in the page | How the game chooses |
|---|---|---|
| the small digits (speed, altitude, the tapes' numbers, the ranges, the per cents) | 4 by 6 each, side by side from (0, 0); a blank after them | the digit times 4 across (`hud_fill_readout`, `hud_draw_small_text`) |
| the small letters, A to M and N to Z | 4 by 6 each, two rows under the digits | the letter times 4 across (`hud_draw_small_text`) |
| the tapes' decimals `.0` and `.5`, and `%` | 6 by 6 and 4 by 6 at row 18 | fixed places |
| the pitch ladder's numbers, -90 to 90 by fives | 13 by 6 each with its minus, in two columns from (176, 196) and (190, 184); without the minus the same part from four texels on, 9 wide | fixed places by the angle |
| the compass's sixteen points | 16 by 7 each, two rows from (18, 51) | by the heading |
| the names of what is aimed at (84 aircraft, ships and ground targets) and the target boxes' labels (20: `TGT`, `FRND`, the aces' names) | 6 high, as wide as each word, packed between rows 55 and 158 | two tables of places and widths (`hud_icon_tex_tbl`, `hud_label_tex_tbl`) |
| `FIRE`, `HIT`, `MISS`, `IN.RANGE` | 6 high, right of the names | fixed places |
| the large digits of the missiles left and the time, and its colon | 12 by 12 each from (0, 146) | the digit times 12 across |
| the labels `FUEL`, `DAMAGE`, `MSSL`, `GUN` (framed) and `ALT`, `MISSILE`, `SPEED` (dark on a filled box) | 30 to 32 wide, 6 to 8 high | fixed places |
| the ten warnings (`CAUTION`, `PULL UP`, `STALL`, `MSSL ALERT`, ...) | 80 or 96 by 16, framed, from (0, 160) | by the warning |
| the message line's letters (the radio) | a proportional font in the page's last 16 columns | a table of each character's part, size and height (`hud_msg_glyphs`) |
| the sights, rings and target marks, the tapes' and the compass's scales, the arrows to a target (16 directions, three sizes), a missile, the map's scale `S M L` | the rest | fixed places |

The big letters of the mission's banners are in another page and drawn as
quads; so is the pause menu.

**The menus** (the title's and the briefings' screens) print with five
fonts of one page, 256 by 256 at (448, 0): each three rows of 32 cells, a
character a cell from `!` on, 8 texels apart across, the cells 8 by 14, 8 by
20, 8 by 16 (two fonts, one of them bold) and 6 by 12. `menu_print` draws a
character as a sprite of its cell and moves on by the character's width
from a table (or by the cell). The page is loaded when the menus start;
until then it holds the flight's textures.

**The menus' pictures** (the title's room, the briefing's label, the
hangar's panels) are sprites and upright quads of 16 texels or more each
way, from pages of 16 or 256 colours. **The movies** are decoded by the
port to true colour and drawn as two quads from two textures of the host's
([architecture](architecture.md#movies)).

## The glyphs

`src/game/glyphs.c` has the port's own letters, digits and marks: the
capitals, the small letters, the digits and 27 marks. Each is a few lines
from point to point on a grid 4 units wide and 6 high (small letters from
2, tails to 8), written as text (`"0,6 0,2 2,0 4,2 4,6; 0,4 4,4"` is the
A). The style is the plainest that reads at six pixels: straight strokes,
corners cut at 45 degrees, one round pen. They were designed for
Alphaville and are MIT like the rest of it; nothing in them is traced,
measured or derived from the game's fonts or textures.

A text is fitted to a box: its glyphs' widths and the gaps between them
across, its capitals' height down, the strokes half a pen inside
(`alphaville_glyphs_fit`). What the port takes from the game is where a
text is and what it says: the part of the page a sprite shows, the box in
it where the game's ink is, and the word. For the HUD that is a table,
`src/game/text_hud.inc`, a row a text; for the message line the game's own
table of parts; for the menus' fonts the cells' ink as the page has it when
the menus load (a glyph is as wide as the game's, so that the widths the
game spaces text by hold, between the lines its capitals stand between, its
small letters as high as its x).

## How a shape is drawn

PsyCross's fork has vector shapes for 2D primitives (`PsyX_Vector_Shape`,
`PsyX_Vector_Map`, `PsyX_SetVector2D`): the game gives a shape (strokes: a
line, a filled box, a line cut out of the others, in texels from the
corner of a part of a page, and the pen's width) and the part it stands
for. A textured rectangle whose texels are exactly that part, or an upright
quad of them at any size, is then drawn as the shape:

- **where the sprite is**: at its corner, moved and anchored as the sprite
  is (the wide view's corners, the look's turn, a target box's part of a
  pixel), to the window's nearest pixel;
- **in its colour and blending**: the palette entry the map names (the
  HUD's brightest), times the sprite's own colour, added or blended as the
  sprite is;
- **at the window's resolution**: the strokes are rasterised for the scale
  they are drawn at into a mask (a texture of masks, made as shapes are
  first drawn). The pen is a whole number of the window's pixels wide; the
  strokes' ends are moved to the pixels' grid, so upright and level strokes
  cover whole pixels and all are one width; a pixel at a slanted edge or a
  round end is drawn by the share of it the pen covers. Strokes that meet
  are one shape, not drawn twice.

The shapes for a screen are given when its textures are there: the page's
texels are summed and compared with the sum the shapes were made for (the
USA disc's); another page keeps the game's text, and the log says so. The
parts of the HUD's page that stay pictures are named too, so that a
development build can count any part drawn that is neither (`--log text`).

At 1440x1080 a flight's frame draws 57 to 85 sprites as shapes, a
briefing's up to some 60 letters. A shape lies within half a pixel of the
window from its sprite's place, and its ink within a console's pixel of the
sprite's rectangle (0.44 measured in the flight; the pen is rounded to
whole pixels of the window).

## Checking the shapes

A development build's `--glyph-sheet FILE.html` writes one page with every
shape beside the game's sprite it stands for, to look over by eye: 286 of
the HUD and 446 of the menus' fonts, from the player's own disc. The option
drives the game itself, unless given `--mission`, `--press` or `--script`:
mission 1's briefing (the menus' fonts are given their shapes) and its
flight (the HUD's, the message line's letters with them), with the shapes
given whatever `text=vector` says. The page is written once both have been,
some 14 seconds of the game's time (five on the clock with `--fast`), and the program
quits; a run that ends first says what was not given
(`src/game/glyph_sheet.c`).

The rows are grouped as the page has them: the HUD's small digits, small
letters, words (the names, the target boxes' labels, the calls), the tapes'
decimals, the ladder's numbers, the compass, the large digits, the labels,
the warnings and the radio's letters; then the menus' fonts 0 to 4. Each
row shows, side by side at one whole scale for its group (2 to 8, the
tallest part some 96 pixels high), drawn pixel for pixel:

- the game's sprite: its texels as video memory has them when the shapes
  are given, through the palette (the HUD's green, `0x7880`; the menus'
  plain text, `0x7A88`);
- the shape, as PsyCross rasterises it at that scale
  (`PsyX_Vector_Raster`, the masks' own code), in the palette's entry the
  map names;
- the two over one another, the game's magenta, ours green, both white.

The part's rectangle is black in a margin of a texel a shade lighter, so
that ink past it shows. Each row has its id, `hud:GROUP:TEXT` or
`menu:FONT:CHARACTER` (a character other than a letter or a digit by its
code, `x2E`; a space in a text as `_`; the same text twice in a group the
second with `@U,V`), and its numbers, in texels: the part of the page; the
game's ink (its texels at least half as bright as the shape's colour) and
ours (the pixels at least half covered); the place offset, ours less the
game's at each side; and the ink overhang, how far any of our ink reaches
past the rectangle. A checkbox and a note mark a row (a note marks it too);
**Copy marked** puts the marked rows' ids and notes on the clipboard as
plain text, a line a row (`id | note`), and shows them in a box to copy by
hand where a sandboxed frame allows neither the clipboard nor the older
copy command.

The page is one file, its pictures PNGs in `data:` URIs and its script in
it, asking for nothing from elsewhere; it reads in light and dark. It holds
the disc's pictures: it is never committed, put in a test's artifacts or
published with the port.

## The filters

`pictures` is for the menus' pictures: 2D primitives of 16 texels or more
each way, in the title's and the briefings' screens (a font's cell is
narrower; the flight's HUD is never filtered). `smooth` blends the four
texels about each pixel, each looked up in its palette first. `scale2x`
draws each texel as four quarters by the Scale2x rule: a quarter takes the
colour of its two neighbours where they are the same and the two opposite
differ, which fills the steps of diagonal edges and leaves flat areas and
straight edges as they are. Neither takes a texel from outside the
primitive's own, so pictures made of tiles meet as before. Both are
written for the fork (`PsyX_SetPictureFilter`).

`movies` is for the movies' frames: `smooth` blends the four pixels of the
frame about each of the window's (bilinear), `cubic` takes the sixteen
about it by Catmull-Rom's cubic, crisper than the blend
(`PsyX_SetRGBAFilter`). A frame is two textures, its left half and its
right; each has a margin of two texels of the frame's own about it, so the
halves meet without a seam under either filter.

## Tests

`text-vector`, `text-vector-wide` and `text-menus` play a flight (and the
menus about it) with `text=vector`: shapes in every frame, no part of the
pages missed, each shape within a pixel of its sprite, the game's state as
without the setting. `filters-pictures` and `filters-movies` count the
primitives drawn filtered, in the menus and not in the flight, and the
movie's two halves in each of its frames. The `settings` test changes all
three during a flight; the `unit` test checks the glyphs; `glyph-sheet`
writes the page above in its own folder and counts its rows and pictures
([testing](testing.md)).

## What is left

- The HUD's pictures: the sights and rings, the scales of the tapes and
  the compass, the arrows, the map's scale. They are shapes of lines and
  circles and could be strokes as the text is.
- The banners' big letters and the pause menu, in other pages, and the
  words that are part of the menus' pictures (the briefing's label).
- The frames of the labels are drawn in the text's colour; the game's are
  a shade darker than their letters.
- Other releases' pages: the shapes are given for the USA disc's textures.
