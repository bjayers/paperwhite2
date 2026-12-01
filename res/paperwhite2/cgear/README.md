# The C-Gear's pages: art

The C-Gear's touch screen is a watch of pages (Home, DexNav, Party; `docs/paperwhite2/plugins.md`, C-Gear). Every
page has the status bar at the top and the tab bar at the bottom; DexNav and Party draw over a drifting grid. The art
here is placeholder art after the mockup of 2026-11-30: replace the PNGs, keeping their sizes, and build. The
editor's **Graphics & Palettes → Sprite sheets** lists every piece ("C-Gear: ..."), checks a replacement and writes it
here.

- Each piece is an **indexed PNG of 16 colors**, color 0 transparent, cut into 8 by 8 tiles; a tile and its flips are
  stored once. Its own palette becomes one BG palette row (below). `tools/paperwhite2/cgear_pages.py tiles` prints
  each piece's tiles against its budget, and the build stops on one over it.
- **Templates** (`templates/`, from `tools/paperwhite2/cgear_templates.py templates`, which also copies them with
  this README into `c-gear-templates` in the folder the hack's build copies `paperwhite2.nds` to):
  - `home.png`, `dexnav.png`, `party.png`: each page at 1:1 on the 8 by 8 grid, the bezel's opaque area in dark grey,
    and every region boxed in its layer's color with a number: red the art (these PNGs), blue the text and icons the
    code draws over it, green sprites, yellow touch areas. The numbers are the tables below.
  - `bezel.png`: the bezel itself (`res/graphics/c_gear/08.png` through `09.nscr`), indexed in its own palette (the
    default blue skin's row; it uses indices 1-10 and 12-14, 0 where it is clear).
  - `bezel_cells.png`: the bezel over the bars' rows (light blue), with the cells where a bar is under some of the
    bezel's pixels outlined in red.
- `cgear_templates.py placeholders` writes the placeholders again (over the art here).
- The text is the game's **small font** (lines 10 pixels apart, as the Pokédex's Info panels use), in the text
  piece's colors.

## The bezel and the bars

The bezel stays **on top of the bars** on every page, in its own colors: the customized color (Home's customize,
then a screen corner) for the player's gender, on Home and on the pages alike. So the bars need no bezel of their own
and no special colors: **draw each bar as a full 256-pixel-wide rectangle**. Where the bezel's pixels are opaque they
cover the bar; where they are clear (inside its curve) the bar shows, so the curve meets the bar unbroken whatever
the bar looks like. Pixels of the bar under the bezel's opaque pixels never show (`bezel_cells.png` outlines the cells
where the two overlap, `bezel.png` has the exact pixels).

How: on Home the bars are on the rings' BG, under the bezel's BG (and the background picture has no cells under the
bars, so it never tints them); on DexNav and Party the bezel is on the text BG, the top one, over the art BG with the
bars, so the pages' text keeps off the bezel's cells (columns 0-1 and 30-31 of rows 3-4 and 19-20, columns 0 and 31 of
rows 5-6 and 17-18).

## The pieces

| File | Size | Tiles at most | Palette row | Where | What may change |
| --- | --- | --- | --- | --- | --- |
| `status_bar.png` | 256×24 | 60 | Home 11, pages 2 | y 0, every page, under the bezel | anything, to the screen's edges; colors **15 and 14** are the time's and date's letters and shadow, which are drawn on the art itself |
| `tab_bar.png` | 256×48 | 96 | Home 12, pages 3 | y 168, every page, under the bezel | the top half is every tab not shown, the bottom half the shown tab's look, cut by the tabs' columns: Home x 0-71, DexNav 72-127, Party 128-183, the fourth 184-255 (no page yet); the touch areas are x 16-71, 72-127, 128-183, 184-239 |
| `grid.png` | 256×256 | 64 | 1 | DexNav and Party, the lowest BG | it drifts 1 px right and down every 4 frames and wraps, so it must repeat with a period that divides 256 (placeholder: the summary screen's grid) |
| `dexnav_bar.png` | 256×24 | 64 | 5 | DexNav, y 24, under the bezel's edge | anything under the text (area name from x 19; ball, name, share and levels right-aligned to x 236, the text's middle at y 35) |
| `dexnav_methods.png` | 256×24 | 64 | 6 | DexNav, y 144, under the bezel's edge | anything under the method icons (32×16 at y 148: the area's methods only, from x 16, 35 apart with no gaps: x 16, 51, 86, 121 with all four), the star after the last (x 156 with four) and "Chain ×N" (right to x 236) |
| `dexnav_marks.png` | 64×32 | 32 | 7 | DexNav | cursor 32×32 at (0,0), drawn behind the chosen icon; arrows 8×16 at (32,0) left and (40,0) right, shown at x 0 and 248, y 80 with more than 18 Pokémon; star 16×16 disabled (32,16), off (48,0), on (48,16) |
| `party_slot.png` | 104×40 | 65 | 5 | Party, x 24 and 128, y 32, 72, 112 | the slot's look; keep 2 pixels clear at its edges so that the slots part by 4 (the placeholder's hexagon is 100×36 at its (2,2)); the icon's art is centred at its (22,13), the nickname at (41,5), the HP bar (41,19) 48×3, the level at (16,25) and the HP right-aligned to its x 89 |
| `text.png` | 8×8 | 0 | 4 | DexNav and Party text | only its palette: 1 letters, 2 shadow, 3 dim letters, 4-6 the HP bar's green, yellow and red, 7 its empty part |

The region numbers on the templates: 1-8 every page's (status bar, time, date, tab bar, the four tabs' touch areas);
Home 9-11 the status icons (sprites) and 12-14 the edit, help and save buttons; DexNav 9-11 the status icons, 12 the
info bar, 13 the area's name, 14 the chosen Pokémon's line, 15 the 6×3 icons (32×32, 36 apart across, 32 down from
20, 48), 16-17 the arrows, 18 the method bar, 19 the method icons, 20 the star, 21 the chain; Party 9-11 the status
icons, 12 a slot, 13 its icon, 14 nickname, 15 HP bar, 16 level and HP.

**Pokémon icons** are placed by their art, not their frame: each icon's opaque pixels (both frames together, so it
doesn't jump as it animates) are centred in its 32 by 32 square, on the DexNav grid's cells (the cursor's square) and
in the Party slots, as sprites and as the grid's icons drawn on the BG alike.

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
- **Colors per tile:** 15 and transparent, from the piece's palette.
