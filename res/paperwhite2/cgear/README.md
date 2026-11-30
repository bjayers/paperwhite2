# The C-Gear's pages: art

The C-Gear's touch screen is a watch of pages (Home, DexNav, Party; `docs/paperwhite2/plugins.md`, C-Gear). Every
page has the status bar at the top and the tab bar at the bottom; DexNav and Party draw over a drifting grid. The art
here is placeholder art after the mockup of 2026-11-30: replace the PNGs, keeping their sizes, and build. The
editor's **Graphics & Palettes → Sprite sheets** lists every piece ("C-Gear: ..."), checks a replacement and writes it
here.

- Each piece is an **indexed PNG of 16 colors**, color 0 transparent, cut into 8 by 8 tiles; a tile and its flips are
  stored once. Its own palette becomes one BG palette row (below). `tools/paperwhite2/cgear_pages.py tiles` prints
  each piece's tiles against its budget, and the build stops on one over it.
- **Templates** (`templates/{home,dexnav,party}.png`, from `tools/paperwhite2/cgear_templates.py templates`): each
  page at 1:1 on the 8 by 8 grid, the bezel's opaque area in dark grey (it stays on top of every page: keep the bars
  clear there), and every region boxed in its layer's color with a number: red the art (these PNGs), blue the text
  and icons the code draws over it, green sprites, yellow touch areas. The numbers are the tables below.
- `cgear_templates.py placeholders` writes the placeholders again (over the art here).

## The pieces

| File | Size | Tiles at most | Palette row | Where | What may change |
| --- | --- | --- | --- | --- | --- |
| `status_bar.png` | 256×24 | 60 | Home 11, pages 2 | y 0, every page | anything; colors **15 and 14** are the time's and date's letters and shadow, which are drawn on the art itself |
| `tab_bar.png` | 256×48 | 96 | Home 12, pages 3 | y 168, every page | the top half is every tab not shown, the bottom half the shown tab's look, cut by the tabs' columns: Home x 16-71, DexNav 72-127, Party 128-183, the fourth 184-239 (no page yet) |
| `grid.png` | 256×256 | 64 | 1 | DexNav and Party, the lowest BG | it drifts 1 px right and down every 4 frames and wraps, so it must repeat with a period that divides 256 (placeholder: the summary screen's grid) |
| `dexnav_bar.png` | 256×24 | 64 | 5 | DexNav, y 24 | anything under the text (area name from x 12; ball, name, share and levels right-aligned to x 244) |
| `dexnav_methods.png` | 256×24 | 64 | 6 | DexNav, y 144 | anything under the method icons (x 12, 48, 84, 120, y 148, 32×16), the star (x 156) and "Chain ×N" (right to x 244) |
| `dexnav_marks.png` | 64×32 | 32 | 7 | DexNav | cursor 32×32 at (0,0), drawn behind the chosen icon; arrows 8×16 at (32,0) left and (40,0) right, shown at x 0 and 248, y 80 with more than 18 Pokémon; star 16×16 disabled (32,16), off (48,0), on (48,16) |
| `party_slot.png` | 104×40 | 65 | 5 | Party, x 24 and 128, y 32, 72, 112 | the slot's look; the icon is at its (4,0), the nickname (38,2), the HP bar (38,17) 60×3, level and HP (38,22) |
| `text.png` | 8×8 | 0 | 4 | DexNav and Party text | only its palette: 1 letters, 2 shadow, 3 dim letters, 4-6 the HP bar's green, yellow and red, 7 its empty part |

The region numbers on the templates: 1-8 every page's (status bar, time, date, tab bar, the four tabs' touch areas);
Home 9-11 the status icons (sprites) and 12-14 the edit, help and save buttons; DexNav 9-11 the status icons, 12 the
info bar, 13 the area's name, 14 the chosen Pokémon's line, 15 the 6×3 icons (32×32, 36 apart across, 32 down from
20, 48), 16-17 the arrows, 18 the method bar, 19 the method icons, 20 the star, 21 the chain; Party 9-11 the status
icons, 12 a slot, 13 its icon, 14 nickname, 15 HP bar, 16 level and HP.

## The limits (measured 2026-11-30)

- **BG characters:** the touch screen's BG VRAM is 32 KB with four 2 KB screens, so 768 tiles for every layer. Home
  keeps the C-Gear's own 320 and the picture's 255 and has 192 for the bars (the time's and date's 36 among them). On
  DexNav and Party the bezel takes 40, the bars 192, the status icons 39, and each page's text its own (DexNav about
  240, Party 270); the budgets above fit together.
- **Palette rows (BG):** pages 0 bezel, 1 grid, 2 status bar, 3 tab bar, 4 text, 5-6 the page's bars or slot, 7 marks,
  8-11 the status and method icons (the Area tab's sheet, `res/paperwhite2/pokedex_art/area_icons.png`), 12 the
  balls (the Evo page's), 13-15 Pokémon icons past the sprites' 16 rows. Home: 11 and 12, which the C-Gear leaves
  free.
- **Sprites:** 16 KB of OBJ VRAM. Home uses 15.1 KB (the C-Gear's 14.7 and the status icons'); DexNav's 18 icons a
  frame each and the chosen one's second frame 9.7 KB; Party's 6 icons with both frames 6 KB.
- **Colors per tile:** 15 and transparent, from the piece's palette.
