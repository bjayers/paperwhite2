# The Entree's screens: art specs

The Entralink's Entree (the monolith app, overlay 143, `src/paperwhite2/ov143/paperwhite2_entree_menu.c` and
`paperwhite2_entree_lists.c`) shows each of its screens over art of its own, which the user draws. Built 2026-12-21.
This file is the spec to draw from: what each screen is made of, its limits, and where the game draws over it.

## How to draw and import

The editor's **Graphics & Palettes → Screens** lists each screen as a target named **Entree: …**
(`res/paperwhite2/art/targets.json`, `docs/paperwhite2/art.md`). For each of its layers:

1. **Download as PNG**: the layer as the game has it now, an indexed PNG in its palette with transparency, to draw over
   (Aseprite: keep it 256×192).
2. Draw, in any colours (they are rounded to the DS's 5 bits an axis), then **Choose art…**: the editor shows the
   result as the DS will and marks each 8×8 tile that can't be drawn.
3. **Apply to the game's files**, then build. A layer you don't give art for is kept.

**Guides** (on by default, the page's Guides checkbox): dashed yellow boxes over both pictures where the game draws
over the art (the text areas, the list's Pokémon, the rank bar, the menu's buttons, the touch bar), each named and with
its pixels on hover. They are `targets.json`'s `guides` for each target (`art_targets.schema.json`); they change no
file, and the downloaded PNG doesn't have them.

Exporting and importing a layer unchanged gives the same picture (checked for every Entree target).

## What a screen is made of

Like the monolith's own screens, each Entree screen is two BG layers that share one sheet of tiles and one palette:

- **Backdrop** (main BG 3 on top, sub BG 7 on the touch screen): the opaque layer at the back.
- **Panels** (main BG 2 / sub BG 6): drawn **half see-through** over the backdrop. The DS adds 15/16 of each colour
  channel of both layers, capped at white, so a panel lightens what is under it (the original's glassy boxes). For an
  opaque look, draw everything on the backdrop and leave the panels layer transparent.
- The text is on its own layer above both (main BG 0 / sub BG 4), in the game's font colours (palette row 13).

Limits, the same for every Entree screen:

| | Top screen | Touch screen |
| --- | --- | --- |
| Palette rows for the art | 0-11 (12 rows of 15 colours and transparent) | 0-10 (11 rows) |
| Different tiles (both layers together; repeats and flipped repeats are free) | 1015 | 896 |
| Tile colours | 15 and transparent per 8×8 tile, all from one row | same |

Transparent pixels of the backdrop show palette colour 0 (row 0, index 0). The rows the art doesn't use stay free.
While a screen shows, its art takes the monolith's sheet, backdrop and palette rows; the game puts the original back
when the screen ends, so the screens never mix.

## Changing screens (2026-12-21)

A screen that changes fades to black and back (4 frames each way, by the master brightness at VBlank), and only the
screen that changes: from the menu to the Status page or the Records the top screen stays; to or from a list both
fade. The Entree opens by fading its first screens in once their art has loaded, and closes with the monolith's own
fade-out over the screens as they are.

**Why (proven in py-desmume, 2026-12-21):** a screen's art takes several frames to load (about 6 from the menu to a
list), and its parts landed on different frames while the layers were visible: `Entree_HideArt`'s sheet at one VBlank,
its backdrop map mid-scan the next frame (line 141), then `Entree_ShowArt`'s sheet at a VBlank and its maps at lines
91-130 of the next, with the palette (sent from the fade's buffer at a VBlank the loading kept missing) a few frames
later still. The frames between showed the old maps over the new sheet (jumbled tiles), the new tiles in the old
colours, the monolith's own backdrop, and the list's text window before it was printed. Frame captures before and
after: the session scratchpad's `entree2/` (`before_nightmares.png`, `after_nightmares.png`, `after_open.png`,
`exit.png`). Each screen now covers itself before it ends (`Entree_Cover`, its proc's last state, or `Entree_EndTop`
for a top screen), loads while covered, and uncovers once loaded (`Entree_Uncover`, a list once its rows are printed);
`monolith_main.c` steps the fades in its VBlank after the palettes (`Entree_FadeVBlank`) and starts both screens
covered without its fade-in wipe. Closing doesn't put the original art back (nothing shows it after).

## The screens

All coordinates are pixels of a 256×192 screen. "Text" lists where the game prints; keep those areas calm enough to
read white text with a dark outline.

### Entree: Status (top) — `entree_status_top`

The top screen while the menu, the Status page or the Records are on the touch screen.

- Title "ENTREE": x 16-255, y 0-23 (text from y 4).
- Ranks text: x 16-255, y 64-127 (four lines of 16: White Tree rank, milestones, Black Tree rank, Shards).
- **The rank bar:** the game draws the White/Black bar over y 160-167, x 8-247 with the original's tiles and colours
  (palette row 12, kept out of the art's rows), whatever the art has there.

### Entree: list description (top) — `entree_list_top`

The top screen beside the lists (Nightmares, Bosses, Special, Catchable, Buffs, Hall of Fame).

- Title (the list's name): x 16-239, y 0-23 (text from y 4).
- **The entry's Pokémon** (Nightmares, Bosses, Special and Catchable; added 2026-12-21): its battle sprite's 96×96
  still, front, in its own colours, at **x 144-239, y 24-119**, drawn by the game over the art (OBJs above the
  panels). Shown once the entry is known (met, its room found; a Catchable entry always), nothing for "?????" and on
  the Buffs and Hall of Fame. The sprite's transparent pixels show the art, so a calm, darker area behind it reads
  best; a frame around it is the art's to draw.
- Description of the entry under the cursor, lines of 16 from y 32: **x 16-143 beside the Pokémon** (y 32-119, five
  lines; the lists' messages break their lines to fit there, the boss's enemies one a line), then **x 16-239** below it
  (y 120-191). The Buffs and Hall of Fame have no Pokémon, and their text runs the full width from y 32.

### Entree: Status page (bottom) — `entree_status` and Records pages (bottom) — `entree_records`

The touch screen's pages of rows: two targets with the same layout, so the two can differ.

- Title bar: y 0-23. Title ("STATUS" / "RECORDS") x 16-175, text from y 4.
- Page number (only when there is more than one page): centred in x 192-223, text from y 4, e.g. "1/2".
- Page arrows: x 176-191 (left) and x 224-239 (right), y 0-23; their own art, below.
- Rows: x 16-239, y 32-159, 8 rows of 16 px; labels from x 16 (indented ones from x 24), values right-aligned to
  x 240. The margins are 16 px on both sides.
- **Touch bar:** the game's own bar covers y 168-191, with the return button at x 232-248, y 172-188 (a sprite).

### Entree: lists (bottom) — `entree_list`

The touch screen's list, for every list. The list's layout is the original's.

- List: x 16-223, y 8-167, 10 rows of 16, with the cursor at its left.
- **Touch bar:** y 168-191, as above.

### Entree: menu (bottom) — `entree_menu`

The touch screen behind the menu's buttons. The buttons (Status, Records, … Exit) are sprites drawn by the game over
the art: two columns of frames about 112×16 at x 10-122 and 134-246, y 20-36, 52-68, 84-100 and 116-132, and Exit at
x 72-184, y 148-164 (their touch areas). Backdrop only (no panels layer). **Touch bar:** y 168-191.

### Entree: page arrows — `entree_page_arrows`

A 32×24 picture: the left arrow in its left half (x 0-15), the right one in its right half (x 16-31). They show on
the title bar of the Status and Records pages at x 176-191 and 224-239, y 0-23, each only where there is a page that
way (the first page shows only the right arrow, the last only the left), and they are touchable. They are on the
text's layer, over the page's art, so transparent pixels show the art; palette row 11 (15 colours for both arrows).
The first art is a small white triangle with a dark outline, centred on y 10 (the title text's middle).

## Files

| Target | Palette | Sheet | Backdrop | Panels |
| --- | --- | --- | --- | --- |
| `entree_status_top` | `monolith/20.pal` | `21.png` | `22.nscr` | `23.nscr` |
| `entree_list_top` | `24.pal` | `25.png` | `26.nscr` | `27.nscr` |
| `entree_status` | `28.pal` | `29.png` | `30.nscr` | `31.nscr` |
| `entree_records` | `32.pal` | `33.png` | `34.nscr` | `35.nscr` |
| `entree_list` | `36.pal` | `37.png` | `38.nscr` | `39.nscr` |
| `entree_menu` | `40.pal` | `41.png` | `42.nscr` | — |
| `entree_page_arrows` | `43.pal` (row 11) | `44.png` | `45.nscr` (32×24) | — |

The Pokémon on the list description isn't art: it is the battle sprite's still from `a/0/0/4`
(`res/pokemon/<species>/front_single.png`, a form's `form_<n>/`), loaded as OBJs (`PokeGra_LoadClAct*`, as the PC
boxes do) in main OBJ palette rows 14 and 15 in turn (the monolith's palette fade rewrites rows 0-13 every frame), the
new one loaded before the old one is freed so a change never shows half of each (`EntreeInfo_ShowSprite`,
`paperwhite2_entree_lists.c`).

All under `res/graphics/monolith/` (ARCID_MONOLITH's members 20-45, after the original's 0-19), packed by the build as
every graphics archive is. Their first contents are the original's screens (files 11/12, 11/14, 4/5 and 4, on copies
of sheets 17/16 and palettes 18/19), so the game looks as before until the user's art replaces them. The code's member
numbers are `sArts` and `ARROWS_*` in `paperwhite2_entree_menu.c`.
