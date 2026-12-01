# The C-Gear's pages: art

The C-Gear's touch screen is a watch of pages (Home, DexNav, Party; `docs/paperwhite2/plugins.md`, C-Gear). Every
page has the status bar at the top and the tab bar at the bottom; DexNav and Party draw over a drifting grid. The art
here is placeholder art after the mockup of 2026-11-30: replace the PNGs, keeping their sizes, and build. The
editor's **Graphics & Palettes → Sprite sheets** lists every piece ("C-Gear: ..."), checks a replacement and writes it
here.

## Rules for every piece

- **Format:** an indexed PNG with a palette of **16 colors**. **Index 0 is transparent** (its color value is ignored):
  where a piece has index 0 the layer under it shows (the grid on DexNav and Party; on Home the C-Gear's own
  layers). Indices 1-15 are the piece's colors; they become one BG palette row of the touch screen.
- **Tiles:** the piece is cut into 8 by 8 tiles, and every tile may use all 15 colors. Identical tiles are stored once,
  and so are a tile's horizontal, vertical and both-way flips; a fully transparent tile costs nothing. The **tile
  budget** is the number of *different* tiles after that, so flat areas, repeats and mirrored halves are cheap.
  `tools/paperwhite2/cgear_pages.py tiles` prints each piece's count against its budget, and the build stops on one
  over it.
- **Sizes are fixed:** the code places each piece by its tiles, so a piece keeps its width and height.
- **The bezel** (the C-Gear's frame, `templates/bezel.png`) is always drawn **on top**: draw bars as full-width
  rectangles; their pixels under the bezel's opaque pixels never show (`templates/bezel_cells.png` outlines the cells
  where they meet). On the bars' rows the bezel's curve covers, for the status bar, x 0-32 at y 0 narrowing to x 0-13 at
  y 23 (and the mirror on the right, x 223-255 at y 0 to x 242-255 at y 23); for the tab bar the same upside down (x
  0-13 and 242-255 at y 168, x 0-32 and 223-255 at y 191); on the DexNav bars at most x 0-12 and 243-255. It takes the
  customized C-Gear color for the player's gender, so the bars need no colors of the bezel's.
- **Leave plain** what the game draws on top (listed per piece): text needs a calm, fairly even background in contrast
  with the text's letters and shadow; icons and the cursor sit on top of the piece.
- **The small font:** all the pages' text is the game's small font, lines 10 pixels apart. Its letters stand in the
  10-pixel line from the y given below (each place is already 2 pixels lower than the text's box, the small font's
  rule, `CGEAR_FONT_DROP`).

## The pieces, one by one

### `status_bar.png`: the status bar

- **Size** 256×24; **budget** 60 tiles; **palette row** 11 on Home, 2 on the pages.
- **Where:** y 0-23 of every page, under the bezel (its top corners).
- **Reserved colors:** **15 is the time's and date's letters, 14 their shadow**: the time and date are drawn into the
  art itself in these two indices, so set them to legible colors and don't use them for art that the text crosses.
- **Drawn on top (leave plain):** the time, letters x 40-67, y 9-18; the date ("Nov 30"), x 190-225, y 9-18; three
  status icons of 32×16 at (80, 4), (113, 4) and (146, 4) (season, time of day, weather; sprites on Home, BG tiles on
  the pages; their art is the Pokédex Area sheet's).
- **States:** none.

### `tab_bar.png`: the tab bar

- **Size** 256×48: two 256×24 halves; **budget** 96 tiles; **palette row** 12 on Home, 3 on the pages.
- **Where:** y 168-191 of every page, under the bezel (its bottom corners).
- **States:** the **top half** is every tab as it looks when its page isn't shown; the **bottom half** is the shown
  (active) tab's look. When a page is shown, the bottom half's columns of its tab replace the top half's: Home x 16-71,
  DexNav x 72-127, Party x 128-183 (the fourth tab, x 184-239, has no page yet, so it never lights). x 0-15 and 240-255
  always come from the top half (mostly under the bezel).
- **Touch areas:** x 16-71, 72-127, 128-183, 184-239, y 168-191.
- **Drawn on top:** nothing: draw the tabs' labels or icons into the art.

### `grid.png`: the pages' background

- **Size** 256×256; **budget** 64 tiles; **palette row** 1.
- **Where:** the lowest BG of DexNav and Party, under everything (seen between the bars, y 24-167 on Party and y 48-143
  on DexNav).
- **It scrolls** 1 pixel right and down every 4 frames and wraps, so it must **tile seamlessly** with a period that
  divides 256 (8, 16, 32, 64, 128 or 256) across and down.
- **Drawn on top:** the DexNav icons, the cursor and the arrows; the Party slots. Keep it low in contrast.
- **States:** none.

### `dexnav_bar.png`: DexNav's info bar

- **Size** 256×24; **budget** 64 tiles; **palette row** 5.
- **Where:** y 24-47 of the DexNav page (the bezel's side covers x 0-12 and 243-255 at most).
- **Drawn on top (leave plain), text letters at y 33-42:**
  - on the left, the **area's name** from x 19;
  - on the right, ending at x 236: **with a Pokémon chosen**, its ball (16×16, y 27-42, in its own cells left of the
    name), name, share ("27.7%") and levels ("Lv. 11 - 17"); **with none chosen**, the chain ("Chain: Caterpie ×12",
    nothing with no chain). The area's name is left out while it would meet the right-hand text.
- **States:** none (the text changes, not the art).

### `dexnav_methods.png`: DexNav's method bar

- **Size** 256×24; **budget** 64 tiles; **palette row** 6.
- **Where:** y 144-167 of the DexNav page (the bezel's side covers x 0-12 and 243-255 at most).
- **Drawn on top (leave plain):** the area's method icons, 32×16 at y 148-163, only the methods the area has, from x 16
  with no gaps, 40 apart (x 16, 56, 96, 136 with all four; the icons are the Pokédex Area sheet's,
  `res/paperwhite2/pokedex_art/area_icons.png`, in color for the method shown and grey for the others); then the star
  (16×16, y 148-163) after the last: x 56, 96, 136 or 176.
- **Touch areas:** each method icon (32 wide, y 144-167) and the star (24 wide from 4 left of it).
- **States:** none in this piece (the icons' and the star's states are theirs).

### `dexnav_marks.png`: the cursor, arrows and star

- **Size** 64×32; **budget** 32 tiles; **palette row** 7.
- **Layout in the PNG:**
  - **cursor** 32×32 at (0, 0): drawn on its own BG behind the chosen Pokémon's icon, on the grid's 32×32 cell
    (x 20 + 36 × column, y 48 + 32 × row). The icon (a sprite, its art centred in the square) is drawn over its middle,
    so keep the middle calm; shown only while a Pokémon is chosen (the page opens with none).
  - **arrows** 8×16: left at (32, 0), right at (40, 0); shown at x 0 and x 248, y 80-95, only when the method has more
    than 18 Pokémon.
  - **star** 16×16, three states: **off** at (48, 0) (the area has the special method, not shown), **on** at (48, 16)
    (the special method shown), **disabled** at (32, 16) (no special method here, or Dark Grass).
- The rest of the PNG (x 40-47 of the bottom half, x 56-63 nowhere) is unused: leave it transparent.

### `party_slot.png`: a Party slot

- **Size** 104×40; **budget** 65 tiles; **palette row** 5.
- **Where:** six slots, at x 24 and 128, y 32, 72 and 112 (only as many as the party has).
- **Keep 2 pixels transparent at every edge**, so that neighbouring slots part by 4 (the placeholder's hexagon is
  100×36 at its (2, 2)).
- **Drawn on top (leave plain), in the slot's own pixels:** the Pokémon's icon (a sprite 32×32, its art centred at
  (22, 13)); the nickname, letters from (41, 7), about 56 wide; the HP bar at (41, 19), 48×3, in the text's colors
  4-7; the level ("Lv.22", a prestige level such as "Lv.107" in gold) from (16, 27) and the HP ("53/77")
  right-aligned to x 89, at y 27-36.
- **Touch area:** the whole 104×40 opens the Pokémon's summary.
- **States:** none.

### `text.png`: the pages' text colors

- **Size** 8×8, only its **palette** counts (budget 0); it is the text's **palette row** 4 on DexNav and Party.
- **Indices:** 1 letters, 2 shadow, 3 dim letters, 4-6 the HP bar's green, yellow and red, 7 its empty part, **8 a
  prestige level's letters and 9 their shadow** (keep the party list's gold and black, (238, 172, 0) and (0, 0, 0),
  so it matches the party screen and the summary), 10-15 free.

## Templates

`templates/` (from `tools/paperwhite2/cgear_templates.py templates`, which also copies them with this README into
`c-gear-templates` in the folder the hack's build copies `paperwhite2.nds` to):

- `home.png`, `dexnav.png`, `party.png`: each page at 1:1 on the 8 by 8 grid, the bezel's opaque area in dark grey,
  and every region boxed in its layer's color with a number: red the art (these PNGs), blue the text and icons the
  code draws over it, green sprites, yellow touch areas.
- `bezel.png`: the bezel itself (`res/graphics/c_gear/08.png` through `09.nscr`), indexed in its own palette (the
  default blue skin's row; it uses indices 1-10 and 12-14, 0 where it is clear).
- `bezel_cells.png`: the bezel over the bars' rows (light blue), with the cells where a bar is under some of the
  bezel's pixels outlined in red.

`cgear_templates.py placeholders` writes the placeholders again (over the art here).

The region numbers on the templates: 1-8 every page's (status bar, time, date, tab bar, the four tabs' touch areas);
Home 9-11 the status icons (sprites) and 12-14 the edit, help and save buttons; DexNav 9-11 the status icons, 12 the
info bar, 13 the area's name, 14 the chosen Pokémon's line or the chain, 15 the 6×3 icons (32×32, 36 apart across, 32
down from 20, 48), 16-17 the arrows, 18 the method bar, 19 the method icons, 20 the star; Party 9-11 the status
icons, 12 a slot, 13 its icon, 14 nickname, 15 HP bar, 16 level and HP.

**Pokémon icons** are placed by their art, not their frame: each icon's opaque pixels (both frames together, so it
doesn't jump as it animates) are centred in its 32 by 32 square, on the DexNav grid's cells (the cursor's square) and
in the Party slots, as sprites and as the grid's icons drawn on the BG alike.

## How it is layered

On Home the bars are on the rings' BG, under the bezel's BG (and the background picture has no cells under the bars,
so it never tints them); on DexNav and Party the bezel is on the text BG, the top one, over the art BG with the bars,
so the pages' text keeps off the bezel's cells (columns 0-1 and 30-31 of rows 3-4 and 19-20, columns 0 and 31 of rows
5-6 and 17-18). A BG cell (8 by 8) has one palette row, so two things in different rows never share a cell: the method
icons are 40 apart so that each has whole cells, and the chosen Pokémon's ball has cells of its own.

## The limits (measured 2026-11-30)

- **BG characters:** the touch screen's BG VRAM is 32 KB with four 2 KB screens, so 768 tiles for every layer. Home
  keeps the C-Gear's own 320 and the picture's 255 and has 192 for the bars (the time's and date's 36 among them). On
  DexNav and Party the bezel takes 40, the bars 192, the status icons 39, and each page's text its own (DexNav 228,
  Party 330); with every piece at its budget DexNav needs 723 and Party 730.
- **Palette rows (BG):** pages 0 bezel, 1 grid, 2 status bar, 3 tab bar, 4 text, 5-6 the page's bars or slot, 7 marks,
  8-11 the status and method icons (the Area tab's sheet, `res/paperwhite2/pokedex_art/area_icons.png`), 12 the
  balls (the Evo page's), 13-15 Pokémon icons past the sprites' 16 rows. Home: 11 and 12, which the C-Gear leaves
  free.
- **Sprites:** 16 KB of OBJ VRAM. Home uses 15.1 KB (the C-Gear's 14.7 and the status icons'); DexNav's 18 icons a
  frame each and the chosen one's second frame 9.7 KB; Party's 6 icons with both frames 6 KB.
