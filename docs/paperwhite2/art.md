# Custom art (screens)

Art drawn in an image editor (Aseprite) becomes a 2D screen of the game through `tools/paperwhite2/screen_art.py`,
which the editor's **Graphics & Palettes** runs on its **Screens** page. It writes the game's own files in `res/`,
which the build packs as it packs every graphics archive (`docs/data.md`, 2D graphics), so a converted screen is
ordinary data: `git diff w2-original -- res/graphics/` shows it.

## Targets

`res/paperwhite2/art/targets.json` (`art_targets.schema.json`) lists the screens art can replace. Each target is one
palette and the screens drawn with it; screens naming the same character sheet share its tiles, and are rebuilt
together. A target's `rows` leave out palette rows that the game uses elsewhere, and `max_tiles` is the room for its
tiles in VRAM, from the code that loads it. A target's `offset_y` (pixels, 0 by default) is for a BG that the game
scrolls up while it shows the screen (below).

| Target | Files | Where the game shows it |
| --- | --- | --- |
| `boot_logos` | `title/11.pal`, `12.png`, `13.nscr`, `14.nscr` | The first screens, which a button skips (`boot_screens.c`) |
| `copyright` | `copyright/00.pal`, `01.png`/`02.nscr`, `03.png`/`04.nscr` | The copyright lines; the credits show the top screen again in row 2's colors, and rows 1 and 2 are the credits' Japanese copyright screens' (`staff_roll_main.c`) |
| `boot_extra` | `copyright/09.pal`, `10.png`/`11.nscr`, `12.png`/`13.nscr` | The hack's own screen after the copyright (below) |
| `title_logo` | `title/white2/02.pal`, `00.png`, `01.nscr`, `03.nscr` | The title's logo and the streaks behind it, 256 colors; the credits show the logo too |
| `title_top` | `title/white2/08.pal`, `09.png`, `10.nscr` | The title's other screen, "Developed by GAME FREAK inc." |
| `pokedex_info_stats` | `pokedex_gra/131.pal`, `132.png`/`133.nscr` (new members) | The Pokédex Info page's bottom screen on Stats, under its text, bars and buttons (sub BG 6, palette row 6); the source is `res/paperwhite2/pokedex_art/info_stats.png` |
| `pokedex_info_data` | `pokedex_gra/134.pal`, `135.png`/`136.nscr` (new members) | The same on Data (palette row 7, each sub-page's art in row 6 + its place); the source is `res/paperwhite2/pokedex_art/info_data.png` |
| `pokedex_info_moves` | `pokedex_gra/140.pal`, `141.png`/`142.nscr` | The same on Moves; `info_moves.png` |
| `pokedex_info_evo` | `pokedex_gra/146.pal`, `147.png`/`148.nscr` | The same on Evo; `info_evo.png`. Its tile rows 3-6 (y 24-55, the banner's inside) are shown on the grid's BG, scrolling with the grid: they must be opaque and repeat across with a period that divides 256 (`docs/paperwhite2/plugins.md`, Evo) |
| `pokedex_info_area` | `pokedex_gra/152.pal`, `153.png`/`154.nscr` (new members) | The same on Area (palette row 10), under the page's text and icons; `info_area.png`. A second screen, `pokedex_gra/155.nscr` from `info_area_empty.png` (the tab bar and one box), shows for a species not found in the wild or only off the map, in the same characters and palette row. The icons are a sheet of their own, `area_icons.png`, and the top screen's box of the current Pokémon another, `area_top_box.png` (OBJs in main OBJ row 13), both converted by the build (`tools/paperwhite2/pokedex_area.py`, `docs/paperwhite2/plugins.md`, Area) |
| `pokedex_info_matchups` | `pokedex_gra/149.pal`, `150.png`/`151.nscr` | The same on Matchups (palette row 11); `info_matchups.png` |
| `pokedex_habitat_bar` | `pokedex_gra/156.pal`, `157.png`/`158.nscr` (new members, a 256 by 48 screen) | The Pokédex Habitat List's filter bar above its grid (`paperwhite2_habitat_dex.c`): main BG 2's top 48 rows after the list's 256 characters, in palette row 13, under the bar's icons. The top row (y 0-23) holds the area's 1 to 5 methods' icons (32 by 16, y 4) spread evenly over x 8-183 (8 px clear of the left edge and of the stamp), the bottom row (y 24-47) the season, time and weather icons at x 8, 48 and 88 (y 28), the page arrows at x 136 and 184 and the page between them; the stamp shows over x 192-255. The source is `res/paperwhite2/pokedex_art/habitat_bar.png` (at first the original text box's look); `pokedex_area_templates.py` writes `habitat_bar_canvas.png`, `_layouts.png` and `_guide.png` with every place for 1 to 5 methods |
| `pokedex_info_moves` | `pokedex_gra/140.pal`, `141.png`/`142.nscr` (new members) | The same on Moves (palette row 8): the tab strip and the sets' bar only, the rows and track drawn by the page over it; the source is `res/paperwhite2/pokedex_art/info_moves.png` |
| `pokedex_move_panel` | `pokedex_gra/143.pal`, `144.png`/`145.nscr` (new members) | The top screen's move panel, opened from Moves (`paperwhite2_pokedex_move_panel.c`): main BG 1 in palette row 6, beside the head bar's and the text's tiles, so only about 65 different tiles fit (45 used); the art behind the text is copied into the text's windows. The source is `res/paperwhite2/pokedex_art/move_panel.png` |
| `entree_status_top`, `entree_list_top` | `monolith/20.pal`-`23.nscr`, `24.pal`-`27.nscr` (new members) | The Entree's top screens, beside the menu and pages, and beside the lists: a backdrop (main BG 3) and panels (BG 2, blended half see-through over it) sharing a sheet, palette rows 0-11; the game draws the Status's rank bar over y 160-167 (`design/entree-art.md`) |
| `entree_status`, `entree_records`, `entree_list`, `entree_menu` | `monolith/28.pal`-`42.nscr` (new members) | The Entree's touch-screen pages: backdrop (sub BG 7) and panels (BG 6), the menu a backdrop only, palette rows 0-10; the game's touch bar covers y 168-191 (`design/entree-art.md`) |
| `entree_page_arrows` | `monolith/43.pal`, `44.png`/`45.nscr` (a 32 by 24 screen) | The Status and Records pages' page arrows on the title bar, on the text's BG, palette row 11 |

The C-Gear's pages' art (`res/paperwhite2/cgear/`, README there) is not a target: each page is one whole indexed
PNG with its palettes laid out in blocks of 16 (fixed theme and text slots), which the build packs as it is
(`tools/paperwhite2/cgear_pages.py`), listed on the editor's Sprite sheets page. The editor's **Graphics & Palettes →
C-Gear** page imports them as the user draws them (`tools/paperwhite2/cgear_import.py`): a page's working file
(`C-Gear-Party.png` cut into the art and `party_slot.png`), the marks (`pocket_marks.png` cropped to 120), the grid,
and Home's six side buttons' 16×16 icons (into `res/graphics/c_gear/16.png` through `cgear_sprites.py`, matched to the
buttons' palette row), each checked, previewed as the touch screen shows it, written, and undone or restored from the
last commit there.

Another screen is a new entry: its palette, its sheet and screen files, the depth and the limits, all from the code
that loads it.

## How art becomes tiles

- The art is any PNG of the screen's width (256), up to its height: 192 for a whole DS screen. Indexed, RGB and RGBA
  all read; colors count, not indices, each rounded to the DS's 5 bits an axis. Transparent pixels (alpha below 128)
  are color 0, which shows the backdrop or the layer below.
- **16 colors** (`depth` 4): each 8 by 8 tile takes its colors from one palette row, 15 and the transparent one. The
  converter finds a row for each tile among the target's rows, the tiles with the most colors first, reusing a row
  that has a tile's colors already, and never changing a color that a kept screen shows.
- **256 colors** (`depth` 8): any tile can use any color; the kept screens' colors stay where they are, and the art's
  take the free entries.
- Tiles repeated, also flipped, are stored once; tile 0 stays blank. The report gives the tiles used against the
  limit, the rows used, and each tile that can't be drawn (too many colors, or no row with room), which the editor
  marks on the preview.
- A screen given no art is kept: its tiles go into the rebuilt sheet as they were.
- **`guides`** (optional): where the game draws over the art (text areas, sprites, bars), each a `label` and a
  rectangle (`x`, `y`, `width`, `height`; `screens` to limit it to some of the target's screens). The editor outlines
  them over the screens (its Guides checkbox); nothing is converted from them. The Entree's targets have them
  (2026-12-21).
- **`offset_y`**: when the game scrolls the screen's BG up by some pixels while it shows it (to move tile-aligned
  things on the same BG, such as the Pokédex Info page's buttons, off the tile grid), the target's `offset_y` says by
  how many. The converter moves the art down by as many pixels before cutting it into tiles, so the art shows exactly
  where it was drawn; the rows it pushes past the screen's 192 are dropped, and must be transparent (a problem
  otherwise), so the art's last `offset_y` rows are left empty. `render` and `--preview` show the screen scrolled, as
  the game does, so a render is the art as drawn. The game's scroll and `offset_y` must agree: `pokedex_info_stats`
  has 2 and `pokedex_info_matchups` 3, as `sSubpageLift` in `paperwhite2_pokedex_info_panels.c` (which
  `pokedex_templates.py` checks).

`screen_art.py render TARGET SCREEN OUT.png` exports a screen as an indexed PNG in its palette, color 0 transparent,
to draw over; the editor's **Download as PNG** is the same.

## The hack's boot screen

`boot_screens.c` shows one more screen after the copyright notice, in `PAPERWHITE2` builds
(`src/paperwhite2/ov162/paperwhite2_boot_screen.c`): its art is `ARCID_COPYRIGHT`'s members 9 to 13, the target
`boot_extra`, loaded as the copyright is, faded in and out the same way, for 90 frames or until A, B or Start. While
its palette is all black (as it is until it has art) the boot screens skip it, so the boot is as before.
