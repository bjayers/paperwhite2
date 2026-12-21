#!/usr/bin/env python3
"""The C-Gear's pages: templates to draw their art over, and the placeholder art.

The pages (Home, DexNav, Party, Pocket, Map) and every region the code draws or places something in are listed here in
screen pixels, as the C files have them (src/paperwhite2/ov082/paperwhite2_cgear_*.c, src/paperwhite2/ov084/,
src/ov079/c_gear_sw.c and include/paperwhite2/cgear_bars.h); res/paperwhite2/cgear/README.md describes each file.

    cgear_templates.py templates      # res/paperwhite2/cgear/templates/: the pages, the loading screen, the berry
                                      # page, the bezel
    cgear_templates.py placeholders   # rewrites the placeholder art in res/paperwhite2/cgear/: the grid and the
                                      # game's colours (the pages' art, the loading screen and the marks are the
                                      # user's and stay; a missing marks sheet or map_bg.png gets its placeholder)
    cgear_templates.py map-bg [--period N] [--force]
                                      # writes the Map page's placeholder background (map_bg.png) with a scanline
                                      # every N pixels (MAP_BG_SCANLINE_PERIOD, 2); over a drawn map_bg.png only with
                                      # --force
    cgear_templates.py map-vignette [--force]
                                      # writes the Map page's vignette (map_vignette.png) from Home's (12.nscr over
                                      # 08.png, 04.pal's row 3); over a changed one only with --force
    cgear_templates.py map-buttons [--force]
                                      # writes the Map page's placeholder button icon (map_buttons.png: a wing for
                                      # Fly); over a drawn one only with --force
    cgear_templates.py shift-anchors DX DY
                                      # moves every anchor of map_anchors.json by DX, DY (after the map's art moved:
                                      # shift-anchors -4 0 for the art 4 pixels left), clamped to the screen

A page's template is 256 by 192, the page as the touch screen shows it: the 8 by 8 tile grid, the bezel's opaque area
(res/graphics/c_gear/09.nscr, which every page keeps on top) in dark grey, and each region boxed in its layer's
color with its number, which the README gives with its exact rect: red the bars and frames the page's art is expected
to have, blue the text the game prints into the art (in its colors 1 and 2), orange what the game draws over the art in
colors of its own (icons, the HP bars, a prestige level, the DexNav's ball, arrows and star), green the sprites (OBJs),
yellow the touch areas. loading.png's template marks in pink the clear pixels of the bezel's cells, which the loading
screen covers from under the bezel (where it has a cell there, its own clear pixels show the backdrop, not the art).
bezel.png is the bezel itself, indexed in its own (default, blue) palette, and bezel_cells.png the bezel over the bars'
rows with the cells the art shares with it outlined.

`templates` also writes map_routes_check.png, the Map's routes as the build finds them on map_art.png
(cgear_routes.py: each route's line in its own colour, its cells outlined, its name at its anchor, unclaimed pixels
red), and copies the templates and the README into a `c-gear-templates` folder in the folder that
paperwhite2.local names (where the hack's build copies paperwhite2.nds), when that file is in this checkout or, from
a worktree, in the main one, and removes the per-piece templates it copied there before (OLD_COPIES). A template there
that isn't the one the tool last wrote (one the user drew in) is left as it is.
"""

import argparse
import re
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.nitro_2d import read_indexed_png, write_indexed_png, write_rgba_png  # noqa: E402
from tools.paperwhite2 import cgear_routes  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "res" / "paperwhite2" / "cgear"
C_GEAR = ROOT / "res" / "graphics" / "c_gear"
P_STATUS = ROOT / "res" / "graphics" / "p_status"
WIDTH, HEIGHT = 256, 192

# Layers, by their color in the templates: the text the game prints into the art (in the art's colors 1 and 2), what
# the game draws over the art on the bezel's BG in palettes of its own (icons, the HP bars, a prestige level, the
# DexNav's ball, arrows and star), sprites (OBJs), touch areas, and the bars and frames the art itself is expected to
# have (a guide, not a rule: the art is free)
TEXT, GAME, OBJ, TOUCH, FRAME = "text", "game", "obj", "touch", "frame"

# Every page's regions: (number, layer, x, y, width, height, what). The numbers are the README's
COMMON = [
    (1, FRAME, 0, 0, 256, 24, "the status bar's place (the art's own; the old status bar was here)"),
    (2, TEXT, 32, 8, 48, 16, "the time's canvas: text centred in the slot 23:20 fills (letters x 40-61; 24 or 12 "
     "hours), letters y 9-18, in the art's colors 1 (or the theme's 13, as chosen) and 2"),
    (3, TEXT, 184, 8, 48, 16, "the date's canvas (Nov 30): text from x 190, letters y 9-18, colors as the time's"),
    (4, FRAME, 0, 168, 256, 24, "the tab bar's place: draw this page's tab lit and the others not"),
    (5, TOUCH, 24, 168, 35, 24, "Map tab, x 24-58"),
    (6, TOUCH, 59, 168, 32, 24, "DexNav tab, x 59-90"),
    (7, TOUCH, 91, 167, 74, 25, "Home tab, x 91-164, from y 167 (the raised one)"),
    (8, TOUCH, 165, 168, 32, 24, "Party tab, x 165-196"),
    (9, TOUCH, 197, 168, 35, 24, "Pocket tab, x 197-231"),
]
# The status icons as sprites (Home, Party, Map): 32 by 16 at x 79, 112 and 145, y 4
STATUS_ICONS = [
    (10, OBJ, 79, 4, 32, 16, "season icon (a sprite)"),
    (11, OBJ, 112, 4, 32, 16, "time of day icon"),
    (12, OBJ, 145, 4, 32, 16, "weather icon"),
]
# Home's round buttons up the sides, each centred on the rings' outer circle under it (c_gear_sw.c's SIDE_BUTTON_*):
# (number, x, y, what); a button's circle is 19 across, its touch area radius 10, and its icon 16 by 16 centred on it
SIDE_BUTTONS = [
    (13, 236, 70, "edit button"), (14, 240, 96, "help (pictures) button"), (15, 19, 121, "save button"),
    (17, 19, 70, "trainer card button"), (18, 15, 96, "Xtransceiver button (opens the Xtransceiver)"),
    (19, 236, 121, "options button"),
]
# The status bar's touch areas in the edit mode only (c_gear_sw.c's *_TOUCH_*), inside the bezel
HOME = STATUS_ICONS + [
    (16, TOUCH, 79, 0, 98, 24, "in the edit mode only: the markers' shapes (the status icons' part, x 79-176)"),
    (20, TOUCH, 24, 0, 55, 24, "in the edit mode only: 24 or 12 hours (the time's part, x 24-78)"),
    (21, TOUCH, 177, 0, 55, 24, "in the edit mode only: the letters white or the theme's 13 (the date's part, "
     "x 177-231)"),
]
for number, bx, by, what in SIDE_BUTTONS:
    HOME += [
        (number, TOUCH, bx - 10, by - 10, 21, 21, f"{what} at ({bx}, {by}), radius 10"),
        (0, OBJ, bx - 8, by - 8, 16, 16, f"{what}'s icon, 16 by 16 centred on it"),
    ]
GRID_X = [20 + 36 * i for i in range(6)]
GRID_Y = [48 + 32 * j for j in range(3)]
DEXNAV = [
    (10, GAME, 72, 0, 112, 24, "the status icons' cells (season, time of day, weather at x 79, 112, 145, y 4, 32 by 16)"),
    (13, FRAME, 0, 24, 256, 24, "the info bar's place"),
    (14, TEXT, 16, 32, 224, 16, "the info bar's text canvas: the area's name from x 19, the chosen Pokemon's name, "
     "share and levels or the chain right-aligned to x 236, letters y 33-42"),
    (15, GAME, 112, 24, 16, 24, "the chosen Pokemon's ball, 16 by 16 at y 29 (centred on the bar), left of its name "
     "(its x moves with the name)"),
    (16, OBJ, 20, 48, 212, 96, "6 by 3 icons, 32 by 32 each, 36 apart across and 32 down; the cursor behind the "
     "chosen one, blended over the grid"),
    (17, GAME, 0, 80, 8, 16, "left arrow (dexnav_marks.png)"),
    (18, GAME, 248, 80, 8, 16, "right arrow"),
    (19, FRAME, 0, 144, 256, 24, "the method bar's place"),
    (20, GAME, 40, 148, 152, 16, "the area's method icons, 40 apart, centred with the star (x 40, 80, 120, 160 with "
     "all four; 3 from x 56, 2 from 80, 1 from 96)"),
    (21, GAME, 200, 148, 16, 16, "the star after the last method (x 200 with four; 176, 160 or 136 with fewer); none "
     "with no method"),
    (22, TEXT, 80, 88, 96, 16, "with no Pokemon here (most towns): No Pokemon Found, centred, letters y 93-102"),
]
# Pocket's example layout, as the page lays out the mockup's 12 items (pocket.c's CGearPocket_LayOut): three rows of
# hexagons edge to edge, each row centred across the screen and the block of rows centred down between the status bar
# (to y 25) and the bag's pocket buttons (from y 144), to the pixel; a row's kinds (True wide)
POCKET_AREA_TOP, POCKET_AREA_BOTTOM = 26, 144
POCKET_KINDS = [[True, True, True, False], [True, True, True], [False, False, False, False, True]]
POCKET_TOP = (POCKET_AREA_TOP + POCKET_AREA_BOTTOM - 32 * len(POCKET_KINDS)) // 2
POCKET_ROWS = []
for r, kinds in enumerate(POCKET_KINDS):
    x = 128 - sum(64 if wide else 40 for wide in kinds) // 2
    POCKET_ROWS.append((POCKET_TOP + 32 * r, []))
    for wide in kinds:
        POCKET_ROWS[-1][1].append((x, wide))
        x += 64 if wide else 40
POCKET = [
    (10, GAME, 72, 0, 112, 24, "the status icons' cells (season, time of day, weather at x 79, 112, 145, y 4, 32 by 16)"),
    (25, TEXT, 8, 72, 240, 24, "with the Free Space empty: No items in Free Space. / Move items there in the Bag for "
     "quick use., centred, their letters' pixels y 76-92"),
    (11, FRAME, 0, 26, 256, 118, "the items' area, y 26-143: up to 3 rows of hexagons, 32 high, edge to edge, each "
     "row centred across the screen and the block centred down, to the pixel (3 rows at y 37, 69, 101; 2 at 53, 85; "
     "1 at 69; a row's left edge on the 8 pixel grid or 4 pixels right of it)"),
    (17, GAME, 0, 80, 8, 16, "left arrow (pocket_marks.png), with more than one page"),
    (18, GAME, 248, 80, 8, 16, "right arrow"),
]
# The bag's pockets' buttons, y 144-167, from the left (POCKET_BUTTON_EDGES in paperwhite2_cgear_pocket.c): each opens
# the bag on its pocket; their edges halfway between the art's icons, the outer ones at the bar's slanted ends
POCKET_BUTTON_EDGES = [24, 67, 96, 127, 158, 188, 232]
for k, title in enumerate(("Items", "Medicine", "TMs & HMs", "Berries", "Key Items", "Free Space")):
    left, right = POCKET_BUTTON_EDGES[k], POCKET_BUTTON_EDGES[k + 1]
    POCKET.append((19 + k, TOUCH, left, 144, right - left, 24,
                   f"the {title} button, x {left}-{right - 1}, y 144-167: opens the bag on {title}"))
for r, (hy, row) in enumerate(POCKET_ROWS):
    for k, (hx, wide) in enumerate(row):
        first = r == 0 and k == 0
        short_first = r == 0 and k == 3
        POCKET.append((12 if first else (15 if short_first else 0), FRAME, hx, hy, 64 if wide else 40, 32,
                       "a wide hexagon, 64 by 32 (an item with a count)" if wide else
                       "a short hexagon, 40 by 32 (a key item, TM or HM)"))
        POCKET.append((13 if first else 0, OBJ, hx + 8, hy + 4, 24, 24,
                       "the item's icon: its art (the icon's upper-left 24 by 24) at the hexagon's (8, 4)"))
        if wide:
            POCKET.append((14 if first else 0, TEXT, (hx + 34) // 8 * 8, (hy + 13) // 8 * 8, 32, 16,
                           "the count's place (x999 from the hexagon's x 34, letters y 13-22; its canvas the 4 by 2 "
                           "cells from the one with the text's first pixel); a Repel's steps here too, at 50 or fewer "
                           "in the game's yellow, 20 or fewer red"))
# The slots, the block centred down between the bars (paperwhite2_cgear_party.c's SLOT_TOP and SLOT_STAGGER): the
# left column at y 33, 73 and 113, the right 8 lower (41, 81 and 121) as the party screen's plates, a pixel under the 8
# pixel grid; the canvases are the cells the text covers there
SLOT_X = [24, 128]
SLOT_Y = [33, 73, 113]
SLOT_STAGGER = 8
PARTY = list(STATUS_ICONS)
for i, (sx, sy) in enumerate((x, y + (SLOT_STAGGER if x == SLOT_X[1] else 0)) for y in SLOT_Y for x in SLOT_X):
    first = i == 0
    row = sy // 8 * 8
    PARTY += [
        (13 if first else 0, FRAME, sx, sy, 104, 40, "a slot (104 by 40, at x 24, y 33, 73 and 113, and x 128, y 41, "
         "81 and 121): its frame is party_slot.png's first frame, blended over the grid, only where the party has a "
         "Pokemon (the selected one in its looks); the whole slot is its touch area"),
        (14 if first else 0, OBJ, sx + 4, sy - 3, 32, 32, "the Pokemon's icon, its art centred at the slot's (20, 13)"),
        (15 if first else 0, TEXT, sx + 40, row + 8, 64, 16, "the nickname's canvas: from the slot's (41, 7)"),
        (16 if first else 0, TEXT, sx + 16, row + 32, 80, 16, "the line's canvas: Lv. from the slot's (16, 27), the HP "
         "right-aligned to its x 96"),
        (17 if first else 0, GAME, sx + 31, sy + 15, 65, 7, "the party screen's HP label and bar, 65 by 7 (its fill "
         "48 by 2 from the slot's (47, 18); game_colours.png)"),
        (18 if first else 0, GAME, sx + 16, row + 32, 40, 16, "a prestige level (Lv.107) in gold, over the line's left "
         "(game_colours.png)"),
        (0, OBJ, sx + 16, sy + 28, 32, 8, "a status condition's badge (the party list's), in place of the level"),
        (0, OBJ, sx + 23, sy + 21, 6, 8, "the held item's mark (the party list's), in front of the icon"),
    ]

# The Map page (src/paperwhite2/ov082/paperwhite2_cgear_map.c): the map's area between the bars, the round Fly button
# at Home's Trainer Card's place, and, as examples at Nuvema Town, Route 1 and the Dreamyard, a visited fill, the player
# marker, a roamer's icon and a minor place's marker (each at its place's anchor, map_anchors.json)
MAP = list(STATUS_ICONS) + [
    (13, FRAME, 0, 24, 256, 144, "the map's area: map_art.png (routes, circles) over map_vignette.png, blended over "
     "the bottom layer (map_land.png over map_bg.png, mixed by the build; still, in place of the grid)"),
    (14, OBJ, 9, 60, 21, 21, "the round Fly button (Home's circle, its middle at (19, 70), radius 10 its touch area; "
     "map_buttons.png's icon), shown where Fly can be used, pressed in the fly mode"),
    (15, OBJ, 208, 146, 16, 16, "a visited place's fill, 16 by 16 on a town's circle (its (7, 7) on the anchor; 8 by 8 "
     "for a small circle, its (3, 3))"),
    (16, OBJ, 208, 122, 16, 24, "the player marker, 16 by 24, its point (7, 23) on the anchor of the player's place"),
    (17, OBJ, 208, 138, 16, 16, "a roamer's icon, its cell of map_roamers.png (16 by 16 or 8 by 8), the cell's "
     "middle (7, 7) or (3, 3) on its route's anchor"),
    (18, OBJ, 213, 115, 8, 8, "a minor place's visited marker (a dungeon, forest or landmark: here the Dreamyard), 8 "
     "by 8, its (3, 3) on the anchor; shown in the fly mode too, still, and not a place to fly to"),
]
# The sheets' layouts (templates/map_marks_layout.png, map_roamers_layout.png and _8.png): each sprite's box
MAP_MARKS_REGIONS = [
    (1, OBJ, 0, 0, 32, 24, "unused: the old Fly button (the button is a round side button now, map_buttons.png)"),
    (2, OBJ, 32, 0, 32, 24, "unused: the old Fly button's fly mode look"),
    (3, OBJ, 64, 0, 16, 24, "the player marker, its point at (7, 23)"),
    (4, OBJ, 80, 0, 16, 16, "a big circle's visited fill, its middle at (7, 7)"),
    (5, OBJ, 96, 0, 8, 8, "a small circle's visited fill, its middle at (3, 3)"),
    (6, OBJ, 96, 8, 8, 8, "a minor place's visited marker, its middle at (3, 3)"),
    (7, OBJ, 0, 24, 64, 24, "unused: rows 24-47 (not read)"),
]
# map_buttons.png's layout: the round Fly button's 16 by 16 icon
MAP_BUTTONS_REGIONS = [
    (1, OBJ, 0, 0, 16, 16, "the Fly button's icon"),
]
# map_roamers.png's layouts: a cell for each trio, left to right (cgear_pages.py's ROAMER_ICONS), 8 by 8 or 16 by 16
MAP_ROAMER_NAMES = ["the birds' (Articuno, Zapdos, Moltres)", "the beasts' (Raikou, Entei, Suicune)",
                    "the forces of nature's (Tornadus, Thundurus, Landorus)"]


def map_roamers_regions(size):
    return [(n + 1, OBJ, n * size, 0, size, size, name) for n, name in enumerate(MAP_ROAMER_NAMES)]

LAYER_COLORS = {TEXT: (64, 128, 255), GAME: (240, 128, 32), OBJ: (64, 208, 96), TOUCH: (240, 208, 48),
                FRAME: (232, 64, 64)}


def nscr(path):
    data = path.read_bytes()
    size = struct.unpack_from("<I", data, 0x20)[0]
    return struct.unpack_from(f"<{size // 2}H", data, 0x24)


def bezel_mask():
    """The bezel's opaque pixels: 09.nscr over 08.png's tiles, as BG0 shows it on every page."""
    width, _, pixels, _ = read_indexed_png(C_GEAR / "08.png")
    across = width // 8
    cells = nscr(C_GEAR / "09.nscr")
    mask = bytearray(WIDTH * HEIGHT)
    for y in range(HEIGHT):
        for x in range(WIDTH):
            entry = cells[(y // 8) * 32 + x // 8]
            tile = entry & 0x3FF
            px, py = x % 8, y % 8
            if entry & 0x400:
                px = 7 - px
            if entry & 0x800:
                py = 7 - py
            if tile and pixels[((tile // across) * 8 + py) * width + (tile % across) * 8 + px]:
                mask[y * WIDTH + x] = 1
    return mask


def save(name, width, height, pixels, colors):
    (ART / name).write_bytes(write_indexed_png(width, height, bytes(pixels), (list(colors) + [(0, 0, 0)] * 16)[:16]))


def band(mask, top, height, color_of):
    """A full-width band of the screen where the bezel is clear, each pixel's index from color_of(x, y)."""
    pixels = bytearray(WIDTH * height)
    for y in range(height):
        for x in range(WIDTH):
            if not mask[(top + y) * WIDTH + x]:
                pixels[y * WIDTH + x] = color_of(x, y)
    return pixels


# The default skin's theme colors (the bezel's 1, 2 and 8: 04.pal's row 0), which the placeholders' slots 13-15 show
THEME = [(32, 115, 180), (16, 98, 164), (8, 74, 148)]
# pocket_marks.png's layout (templates/pocket_marks_layout.png): the pieces in the first 32 rows, the hexagons' two
# looks under them (cgear_pages.py's POCKET_MARK_LOOK_NAMES)
POCKET_MARKS_WIDTH, POCKET_MARKS_HEIGHT = 120, 96
POCKET_MARKS_REGIONS = [
    (1, OBJ, 0, 0, 64, 32, "the wide hexagon (an item with a count), blended over the grid"),
    (2, OBJ, 64, 0, 40, 32, "the short hexagon (a key item, TM or HM)"),
    (3, OBJ, 104, 0, 8, 16, "the left arrow, solid"),
    (4, OBJ, 112, 0, 8, 16, "the right arrow"),
    (5, OBJ, 0, 32, 64, 32, "the wide hexagon's hover look (the X focus's highlight fades to it and back): the same "
     "shape recoloured, each index of the first row one index here"),
    (6, OBJ, 64, 32, 40, 32, "the short hexagon's hover look"),
    (7, OBJ, 0, 64, 64, 32, "the wide hexagon's tap look (while an item is pressed, and A's press), the same shape "
     "recoloured"),
    (8, OBJ, 64, 64, 40, 32, "the short hexagon's tap look"),
]
# The placeholder's looks: each of its indices (outline 3, fill 4) as the hover and the tap look show it
POCKET_MARK_LOOKS = ({3: 13, 4: 15}, {3: 1, 4: 6})


def pocket_marks():
    """Pocket's pieces after the mockup: the wide (64 by 32) and short (40 by 32) hexagons, dark with a teal outline,
    2 pixels clear at their sides and 1 at the top and bottom (the spacing between them, which the page doesn't add),
    and the arrows (8 by 16); under them the hexagons' hover look (theme-coloured) and tap look (white)."""
    width = POCKET_MARKS_WIDTH
    pixels = bytearray(width * POCKET_MARKS_HEIGHT)

    def put(x, y, index):
        pixels[y * width + x] = index

    for left, size in ((0, 64), (64, 40)):
        for y in range(1, 31):
            inset = 2 + abs(y - 15.5) // 2
            for x in range(size):
                if inset <= x < size - inset:
                    edge = x < inset + 1 or x >= size - 1 - inset or y in (1, 30)
                    put(left + x, y, 3 if edge else 4)
    for y in range(16):
        across = 4 - abs(y - 7) // 2 if 2 <= y <= 13 else 0
        for x in range(across):
            put(104 + 6 - x, y, 1)
            put(112 + 1 + x, y, 1)
    for look, recolour in enumerate(POCKET_MARK_LOOKS, 1):
        for y in range(32):
            for x in range(104):
                pixels[(look * 32 + y) * width + x] = recolour.get(pixels[y * width + x], 0)
    colors = ([(0, 0, 0), (248, 248, 248), (16, 16, 24), (80, 168, 184), (28, 32, 40), (0, 0, 0), (206, 206, 206)] +
              [(0, 0, 0)] * 6 + THEME)
    return pixels, colors


TOWNMAP_GRA = ROOT / "res" / "graphics" / "townmap_gra"
# The Map page's marks (map_marks.png, one palette: the user's map art's, the theme in 13-15): each sprite's place in
# the sheet, (x, y, width, height), in the order the packer makes their frames (cgear_pages.py's SPRITES); the page
# (src/paperwhite2/ov082/paperwhite2_cgear_map.c) puts each at the pixel given in the README
MAP_MARKS_WIDTH, MAP_MARKS_HEIGHT = 128, 48
# Rows 24-47, x 104-127 and the old Fly button's places are unused (the Fly button is a round side button,
# map_buttons.png), empty in the placeholder
# The town map's player marker (townmap_gra: 19.nanr's sequence 6, cell 8 of 12.ncer, two OBJs over 08.png's tiles in
# 128K mapping, palette row 1 of 02.pal), its colours moved to the map art's: its outline to 2 (black), its grey to 6,
# its white to 1 and its three yellows to the theme's 13, 14 and 15, so that it follows the bezel's colour
TOWNMAP_PLAYER_CELL = [(0, 0, 16, 8, 26), (0, 8, 16, 16, 27)]
TOWNMAP_PLAYER_COLOURS = {1: 2, 2: 6, 15: 1, 9: 13, 10: 14, 11: 15}
# The map art's palette (the user's C-Gear-Map.png) for the placeholders
MAP_COLOURS = [(255, 0, 255), (255, 255, 255), (16, 16, 16), (32, 41, 49), (19, 27, 33), (57, 65, 82), (82, 90, 106),
               (222, 222, 222), (180, 179, 193), (127, 131, 148), (15, 23, 29), (41, 197, 213), (41, 197, 246)] + THEME
# The roamers' icons (map_roamers.png, the user's roamers.png, 64 by 32): three silhouettes in index 1, the bird at
# (0, 0), the beast at (16, 0) and the force of nature at (32, 0); the palette's 2-7 the roamers' colours (2 Zapdos and
# Raikou, 3 Moltres and Entei, 4 Articuno and Suicune, 5 Tornadus, 6 Thundurus, 7 Landorus), which cgear_pages.py
# puts in index 1 of a palette for each roamer
MAP_ROAMER_COLOURS = [(0, 0, 0), (33, 33, 33), (255, 228, 75), (255, 71, 39), (33, 139, 251), (76, 193, 68),
                      (119, 74, 197), (222, 109, 45)]


# The party screen's menu buttons (src/system/app_taskmenu.c, the party list's menu): app_menu_common's 032.png holds
# the frame's 8 by 8 corners, edges and middle (tiles 0-8), drawn 13 tiles across and 3 down (104 by 24); 031.pal's row
# 1 is a button's colours, row 0 the chosen (flashing) button's, the text in 14 (letters) and 15 (shadow)
APP_MENU_COMMON = ROOT / "res" / "graphics" / "app_menu_common"
TASK_MENU_WIDTH = 13
# The Party page's menu (party_menu.png, cgear_pages.py's FINAL_PIECES): the button (64 by 16) and the button pressed
# under it (no panel round the buttons since 2026-12-05); the placeholder's palette: 1 and 3 the label's (the game
# fills them with the page text's white and shadow), 4-7 the button's colours and 8-11 the pressed one's, 13-15 the
# theme's
PARTY_MENU_WIDTH, PARTY_MENU_HEIGHT = 64, 32
PARTY_MENU_REGIONS = [
    (1, OBJ, 0, 0, 64, 16, "a button, 64 by 16 (the label centred on it in colours 1 and 3, white letters and the "
     "page text's shadow, 2 pixels lower than its box for the small font: keep 1 and 3 out of the art); the buttons "
     "are laid edge to edge: draw the spacing inside it"),
    (2, OBJ, 0, 16, 64, 16, "the button pressed (shown for 8 frames when it is touched), in the first palette or "
     "the second (indices 16-31, its label in 17 and 19)"),
]
# The task menu's indices (031.pal's) in the placeholder's palette: the button's (row 1's colours) and pressed (row 0's)
TASK_MENU_NORMAL = {2: 7, 3: 6, 5: 4, 6: 5}
TASK_MENU_PRESSED = {2: 11, 3: 10, 5: 8, 6: 9}


def read_pal(path):
    values = path.read_text().split()
    return [tuple(int(v) for v in values[3 + i * 3:6 + i * 3]) for i in range(int(values[2]))]


def task_menu_button(across=TASK_MENU_WIDTH):
    """The party screen's menu button as app_taskmenu.c draws it, across tiles by 3: its pixels (032.png's indices)."""
    width, _, sheet, _ = read_indexed_png(APP_MENU_COMMON / "032.png")
    pixels = bytearray(across * 8 * 24)
    for ty in range(3):
        for tx in range(across):
            column = 0 if tx == 0 else 2 if tx == across - 1 else 1
            tile = ty * 3 + column
            sx, sy = tile % (width // 8) * 8, tile // (width // 8) * 8
            for y in range(8):
                for x in range(8):
                    pixels[(ty * 8 + y) * across * 8 + tx * 8 + x] = sheet[(sy + y) * width + sx + x] & 15
    return pixels


def party_menu_button_large():
    """The party screen's menu button at its own size (104 by 24) as a basis for drawing the C-Gear's: the button
    (031.pal's row 1, indices 0-15) above the chosen one (row 0, the same pixels in indices 16-31)."""
    button = task_menu_button()
    colours = read_pal(APP_MENU_COMMON / "031.pal")
    pixels = bytes(button) + bytes(v + 16 if v else 0 for v in button)
    return pixels, colours[16:32] + colours[:16]


def party_menu():
    """The Party page's menu's placeholder: the party screen's button shrunk to 64 by 16 (nearest pixels, from its 104
    by 24) and the same in the pressed colours."""
    button = task_menu_button()
    pixels = bytearray(PARTY_MENU_WIDTH * PARTY_MENU_HEIGHT)
    for y in range(16):
        for x in range(64):
            value = button[(y * 24 // 16) * 104 + x * 104 // 64]
            pixels[y * PARTY_MENU_WIDTH + x] = TASK_MENU_NORMAL.get(value, 0)
            pixels[(16 + y) * PARTY_MENU_WIDTH + x] = TASK_MENU_PRESSED.get(value, 0)
    task = read_pal(APP_MENU_COMMON / "031.pal")
    normal, pressed = task[16:32], task[:16]
    colors = [(0, 0, 0), (255, 255, 255), (24, 28, 36), (16, 16, 16), normal[5], normal[6], normal[3], normal[2],
              pressed[5], pressed[6], pressed[3], pressed[2], (0, 0, 0)] + THEME
    return pixels, colors


def townmap_player():
    """The town map's player marker, 16 by 24, in the map art's indices (TOWNMAP_PLAYER_COLOURS)."""
    width, _, pixels, _ = read_indexed_png(TOWNMAP_GRA / "08.png")
    across = width // 8
    out = bytearray(16 * 24)
    for left, top, w, h, tile in TOWNMAP_PLAYER_CELL:
        for y in range(h):
            for x in range(w):
                # One-dimensional 128K mapping: the cell's tile number counts 4 of the sheet's tiles
                index = tile * 4 + y // 8 * (w // 8) + x // 8
                value = pixels[(index // across * 8 + y % 8) * width + index % across * 8 + x % 8]
                if value:
                    out[(top + y) * 16 + left + x] = TOWNMAP_PLAYER_COLOURS.get(value, 2)
    return out


def map_marks():
    """The Map page's marks: the town map's player marker and the visited fills, a dot for the big circles (5 across,
    in white with the theme's shade) and one for the small (3 across), and the minor places' marker (3 across, in the
    map's lighter grey with a pale outline)."""
    width = MAP_MARKS_WIDTH
    pixels = bytearray(width * MAP_MARKS_HEIGHT)

    def put(x, y, index):
        pixels[y * width + x] = index

    player = townmap_player()
    for y in range(24):
        for x in range(16):
            if player[y * 16 + x]:
                put(64 + x, y, player[y * 16 + x])
    for left, middle, radius in ((80, 7, 2), (96, 3, 1)):
        for y in range(-radius, radius + 1):
            for x in range(-radius, radius + 1):
                if x * x + y * y <= radius * radius + 1:
                    put(left + middle + x, middle + y, 1 if x * x + y * y < radius * radius else 15)
    for y in range(-1, 2):
        for x in range(-1, 2):
            if x * x + y * y <= 2:
                put(96 + 3 + x, 8 + 3 + y, 6 if x == y == 0 else 8)
    return pixels, MAP_COLOURS


def map_roamers():
    """The roamers' placeholders in the user's format: a bird (a V of wings), a beast (a head with ears) and a force of
    nature (a ring), each in index 1."""
    shapes = [
        ["................", "................", ".111........111.", "1111........1111", "11111......11111",
         ".11111....11111.", "..111111111111..", "...1111111111...", "....11111111....", ".....111111.....",
         "......1111......", ".......11.......", "................", "................", "................",
         "................"],
        ["................", "..11........11..", ".1111......1111.", ".11111111111111.", ".11111111111111.",
         "..111111111111..", "..111111111111..", "..111111111111..", "..111111111111..", "...1111111111...",
         "....11111111....", ".....111111.....", "......1111......", "................", "................",
         "................"],
        ["................", ".....111111.....", "...1111111111...", "..111111111111..", ".1111111111111..",
         ".11111....11111.", ".1111......1111.", ".1111......1111.", ".1111......1111.", ".1111......1111.",
         ".11111....11111.", "..111111111111..", "...1111111111...", ".....111111.....", "................",
         "................"],
    ]
    pixels = bytearray(64 * 32)
    for s, shape in enumerate(shapes):
        for y, row in enumerate(shape):
            for x, c in enumerate(row):
                if c != ".":
                    pixels[y * 64 + s * 16 + x] = 1
    return pixels, MAP_ROAMER_COLOURS


def placeholders():
    """The placeholder art: the grid and the game's colors, and the marks where they are missing. The pages' art,
    Party's slot, the loading screen and the marks are the user's (2026-12-01) and stay."""
    if not (ART / "pocket_marks.png").exists():
        save("pocket_marks.png", POCKET_MARKS_WIDTH, POCKET_MARKS_HEIGHT, *pocket_marks())
    if not (ART / "map_marks.png").exists():
        save("map_marks.png", MAP_MARKS_WIDTH, MAP_MARKS_HEIGHT, *map_marks())
    if not (ART / "map_roamers.png").exists():
        pixels, colors = map_roamers()
        (ART / "map_roamers.png").write_bytes(write_indexed_png(64, 32, bytes(pixels), colors))
    # The grid: the summary screen's (ARCID_P_STATUS screen 73 over characters 12, sub palette 2's row 2)
    save("grid.png", WIDTH, 256, *summary_grid())
    # The Map page's background, from the grid's colours, unless the user has drawn one
    if not (ART / "map_bg.png").exists():
        save("map_bg.png", WIDTH, HEIGHT, *map_bg())
    # The Map page's vignette (Home's) and button icons, unless they are there
    if not (ART / "map_vignette.png").exists():
        save("map_vignette.png", WIDTH, HEIGHT, *map_vignette())
    if not (ART / "map_buttons.png").exists():
        save("map_buttons.png", 16, 16, *map_buttons())
    # The Party page's menu, unless it is there
    if not (ART / "party_menu.png").exists():
        save("party_menu.png", PARTY_MENU_WIDTH, PARTY_MENU_HEIGHT, *party_menu())
    # The marks: the cursor (32 by 32), the arrows (8 by 16), the star off, on and disabled (16 by 16)
    marks = bytearray(64 * 32)

    def put(x, y, index):
        marks[y * 64 + x] = index
    for i in range(32):
        for j in range(32):
            put(i, j, 1 if i in (0, 1, 30, 31) or j in (0, 1, 30, 31) else 2)
    for y in range(16):
        width = 4 - abs(y - 7) // 2 if 2 <= y <= 13 else 0
        for x in range(width):
            put(32 + 6 - x, y, 3)
            put(40 + 1 + x, y, 3)
    star = ["................", ".......##.......", ".......##.......", "......####......", "######....######",
            ".####......####.", "..##........##..", "...##......##...", "...#........#...", "..##...##...##..",
            "..#...#..#...#..", ".##..#....#..##.", ".#..#......#..#.", "....#......#....", "................",
            "................"]
    for y, row in enumerate(star):
        for x, c in enumerate(row):
            if c == "#":
                put(48 + x, y, 4)
                put(48 + x, 16 + y, 5)
                put(32 + x, 16 + y, 6)
    if not (ART / "dexnav_marks.png").exists():
        save("dexnav_marks.png", 64, 32, marks,
             [(0, 0, 0), (248, 248, 248), (60, 72, 104), (240, 240, 240), (150, 150, 160), (255, 255, 255),
              (80, 80, 88)] + [(0, 0, 0)] * 6 + THEME)
    # The game's colors: the party screen's HP bar (the "HP" label's white 1, black 4 and grey 14 and the outline 13,
    # app_menu_common's palette 0's; the fills 7-12, green, yellow and red, each a row and its darker row, the party
    # list's plate palette, archive 75's palette 0's 10-15), 2 and 3 a Repel's steps' yellow and red on Pocket, 5 and
    # 6 a prestige level's letters and shadow (the party list's plates' gold and black, archive 75's palette 0's 13
    # and 7)
    save("game_colours.png", 8, 8, bytearray(64), [(0, 0, 0), (255, 255, 255), (248, 208, 48), (240, 72, 64),
                                                   (32, 32, 32), (238, 172, 0), (0, 0, 0), (98, 255, 98),
                                                   (24, 197, 32), (255, 222, 0), (238, 172, 0), (255, 156, 156),
                                                   (255, 74, 57), (49, 49, 49), (131, 131, 131)])


# The Map page's placeholder background (map_bg.png): the grid's background colour with a horizontal scanline every
# MAP_BG_SCANLINE_PERIOD pixels down, in the grid's brighter lines' colour (its major lines, MAP_BG_SCANLINE_COLOUR:
# the user's pick with the land at 14/4 over the fainter minor lines' GRID_MINOR_LINE), on each period's last row, and
# no vertical lines. A period that divides 8 repeats in every cell, so the whole background is one tile. grid.png's
# palette, by index
MAP_BG_SCANLINE_PERIOD = 2
GRID_BACKGROUND = 8
GRID_MINOR_LINE = 7
GRID_MAJOR_LINE = 5
MAP_BG_SCANLINE_COLOUR = GRID_MAJOR_LINE


def map_bg(period=MAP_BG_SCANLINE_PERIOD):
    """The Map page's placeholder background, 256 by 192, in grid.png's palette: its pixels and colours."""
    _, _, _, colors = read_indexed_png(ART / "grid.png")
    pixels = bytearray(MAP_BG_SCANLINE_COLOUR if y % period == period - 1 else GRID_BACKGROUND
                       for y in range(HEIGHT) for _ in range(WIDTH))
    return pixels, colors


def is_map_bg_placeholder(path):
    """Whether a map_bg.png is one map_bg() wrote (any period, either lines' colour): rows of one colour, the grid's
    background or its major or minor lines' colour, and not a drawn one the user would want kept."""
    width, height, pixels, _ = read_indexed_png(path)
    rows = [set(pixels[y * width:(y + 1) * width]) for y in range(height)]
    return all(len(row) == 1 and row <= {GRID_BACKGROUND, GRID_MINOR_LINE, GRID_MAJOR_LINE} for row in rows)


def write_map_bg(period=MAP_BG_SCANLINE_PERIOD, force=False):
    path = ART / "map_bg.png"
    if path.exists() and not force and not is_map_bg_placeholder(path):
        sys.exit("cgear_templates.py: map_bg.png is drawn (not a placeholder): --force to replace it")
    if period < 1 or 8 % period:
        print(f"map_bg.png: a period of {period} doesn't divide 8, so the background takes more than one tile",
              file=sys.stderr)
    save("map_bg.png", WIDTH, HEIGHT, *map_bg(period))
    print(f"wrote map_bg.png: a scanline every {period} pixels")


# The Map page's vignette (map_vignette.png): Home's (12.nscr over 08.png in 04.pal's row 3), with its clear 0 and its
# colour 14, both the backdrop's (16, 16, 16), in 4, which it doesn't use, since the page fills 13-15 with the theme;
# every pixel is drawn, so the whole vignette blends over the bottom layer
VIGNETTE_ROW = 3
VIGNETTE_MOVES = {0: 4, 14: 4}


def map_vignette():
    """The Map page's vignette, 256 by 192: its pixels and colours (one palette)."""
    width, _, sheet, _ = read_indexed_png(C_GEAR / "08.png")
    across = width // 8
    cells = nscr(C_GEAR / "12.nscr")
    pixels = bytearray(WIDTH * HEIGHT)
    for y in range(HEIGHT):
        for x in range(WIDTH):
            entry = cells[(y // 8) * 32 + x // 8]
            tile, px, py = entry & 0x3FF, x % 8, y % 8
            if entry & 0x400:
                px = 7 - px
            if entry & 0x800:
                py = 7 - py
            value = sheet[((tile // across) * 8 + py) * width + (tile % across) * 8 + px]
            pixels[y * WIDTH + x] = VIGNETTE_MOVES.get(value, value)
    lines = (C_GEAR / "04.pal").read_text().split("\n")[3:]
    source = [tuple(int(v) for v in line.split()) for line in lines if line.strip()]
    colors = list(source[VIGNETTE_ROW * 16:VIGNETTE_ROW * 16 + 16])
    colors[4] = colors[14]
    colors[13:16] = THEME
    return pixels, colors


def write_map_vignette(force=False):
    path = ART / "map_vignette.png"
    pixels, colors = map_vignette()
    if path.exists() and not force and read_indexed_png(path)[2] != bytes(pixels):
        sys.exit("cgear_templates.py: map_vignette.png is drawn (not Home's): --force to replace it")
    save("map_vignette.png", WIDTH, HEIGHT, pixels, colors)
    print("wrote map_vignette.png: Home's vignette")


# The Map page's placeholder button icon (map_buttons.png, 16 by 16 in Home's buttons' palette row 0: 1 the circle's
# light blue, 2 its middle, 3 its dark): for Fly a wing (the wing of the user's old Fly button, 2026-12-03, its top row
# cut)
MAP_BUTTON_WING = [
    "..............3.", ".............33.", "..........22333.", ".........233332.",
    ".......2233332..", ".....233333332..", "....3333333223..", "..233333322333..",
    "..333333333332..", ".233333333332...", ".33333333332....", ".33333332.......",
    ".333332.........", ".3332...........", ".32.............", ".3..............",
]


def map_buttons():
    """The placeholder icon: the wing, in the buttons' row 0 of 14.pal."""
    pixels = bytearray(16 * 16)
    for y, row in enumerate(MAP_BUTTON_WING):
        for x, c in enumerate(row):
            if c != ".":
                pixels[y * 16 + x] = int(c)
    lines = (C_GEAR / "14.pal").read_text().split("\n")[3:]
    colors = [tuple(int(v) for v in line.split()) for line in lines if line.strip()][:16]
    return pixels, colors


def write_map_buttons(force=False):
    path = ART / "map_buttons.png"
    pixels, colors = map_buttons()
    if path.exists() and not force and read_indexed_png(path)[2] != bytes(pixels):
        sys.exit("cgear_templates.py: map_buttons.png is drawn (not the placeholder): --force to replace it")
    save("map_buttons.png", 16, 16, pixels, colors)
    print("wrote map_buttons.png: the placeholder icon")


def shift_anchors(dx, dy):
    """Moves every anchor of map_anchors.json by (dx, dy), clamped to the screen, keeping the file's layout (one line a
    place): after the map's art moved, so that the sprites follow it."""
    path = ART / "map_anchors.json"
    lines = path.read_text().split("\n")
    moved = clamped = 0
    for i, line in enumerate(lines):
        match = re.match(r'^(\s*"ZONE_[A-Z0-9_]+": \[ )(\d+), (\d+)( \],?)$', line)
        if not match:
            continue
        x, y = int(match[2]) + dx, int(match[3]) + dy
        nx, ny = min(max(x, 0), WIDTH - 1), min(max(y, 0), HEIGHT - 1)
        clamped += (nx, ny) != (x, y)
        lines[i] = f"{match[1]}{nx}, {ny}{match[4]}"
        moved += 1
    path.write_text("\n".join(lines))
    print(f"moved {moved} anchors by ({dx}, {dy})" + (f"; {clamped} held at the screen's edge" if clamped else ""))


def summary_grid():
    width, _, pixels, _ = read_indexed_png(P_STATUS / "012.png")
    across = width // 8
    cells = nscr(P_STATUS / "073.nscr")
    lines = (P_STATUS / "002.pal").read_text().split("\n")[3:]
    palette = [tuple(int(v) for v in line.split()) for line in lines if line.strip()]
    out = bytearray(WIDTH * 256)
    for y in range(256):
        for x in range(WIDTH):
            entry = cells[(y // 8) * 32 + x // 8]
            tile, px, py = entry & 0x3FF, x % 8, y % 8
            if entry & 0x400:
                px = 7 - px
            if entry & 0x800:
                py = 7 - py
            out[y * WIDTH + x] = pixels[((tile // across) * 8 + py) * width + (tile % across) * 8 + px]
    row = cells[0] >> 12
    return out, palette[row * 16:row * 16 + 16]


# A 3 by 5 font for the regions' numbers
DIGITS = ["111101101101111", "010110010010111", "111001111100111", "111001111001111", "101101111001001",
          "111100111001111", "111100111101111", "111001001001001", "111101111101111", "111101111001111"]


LAYERS = (FRAME, TEXT, GAME, OBJ, TOUCH)


def template(name, regions, loading=False):
    """A page's template: the 8 by 8 grid, the bezel's opaque area in dark grey, and each region boxed in its layer's
    color with its number. The loading template also marks the clear pixels of the bezel's cells: the loading screen
    is under the bezel there (on the art's BG, in place of the next page's art), so it shows through them, and where
    its cell is clear the backdrop does, not the art."""
    mask = bezel_mask()
    colors = [(255, 255, 255), (216, 216, 216), (64, 64, 64)] + [LAYER_COLORS[layer] for layer in LAYERS] + \
        [(0, 0, 0), (255, 200, 200)]
    index = {layer: 3 + i for i, layer in enumerate(LAYERS)}
    pixels = bytearray(WIDTH * HEIGHT)
    for y in range(HEIGHT):
        for x in range(WIDTH):
            pixels[y * WIDTH + x] = 2 if mask[y * WIDTH + x] else (1 if x % 8 == 0 or y % 8 == 0 else 0)
    if loading:
        for row in range(24):
            for column in range(32):
                if not any(mask[(row * 8 + j) * WIDTH + column * 8 + i] for j in range(8) for i in range(8)):
                    continue
                for j in range(8):
                    for i in range(8):
                        if not mask[(row * 8 + j) * WIDTH + column * 8 + i]:
                            pixels[(row * 8 + j) * WIDTH + column * 8 + i] = 9
    for number, layer, x, y, width, height, _ in sorted(regions, key=lambda r: LAYERS.index(r[1])):
        for i in range(width):
            for j in (y, y + height - 1):
                if 0 <= x + i < WIDTH and 0 <= j < HEIGHT:
                    pixels[j * WIDTH + x + i] = index[layer]
        for j in range(height):
            for i in (x, x + width - 1):
                if 0 <= i < WIDTH and 0 <= y + j < HEIGHT:
                    pixels[(y + j) * WIDTH + i] = index[layer]
        for k, digit in enumerate(str(number) if number else ""):
            for b, bit in enumerate(DIGITS[int(digit)]):
                px, py = x + 2 + k * 4 + b % 3, y + 2 + b // 3
                if bit == "1" and 0 <= px < WIDTH and 0 <= py < HEIGHT:
                    pixels[py * WIDTH + px] = 8
    out = ART / "templates"
    out.mkdir(parents=True, exist_ok=True)
    (out / f"{name}.png").write_bytes(write_indexed_png(WIDTH, HEIGHT, bytes(pixels), colors))


def sheet_template(name, width, height, regions):
    """A sprite sheet's layout at 1:1: its 8 by 8 grid and each sprite's box with its number (the README's)."""
    colors = [(255, 255, 255), (216, 216, 216), (0, 0, 0), LAYER_COLORS[OBJ]]
    pixels = bytearray(width * height)
    for y in range(height):
        for x in range(width):
            pixels[y * width + x] = 1 if x % 8 == 0 or y % 8 == 0 else 0
    for number, _, x, y, w, h, _ in regions:
        for i in range(w):
            pixels[y * width + x + i] = pixels[(y + h - 1) * width + x + i] = 3
        for j in range(h):
            pixels[(y + j) * width + x] = pixels[(y + j) * width + x + w - 1] = 3
        for b, bit in enumerate(DIGITS[number]):
            if bit == "1":
                pixels[(y + 2 + b // 3) * width + x + 2 + b % 3] = 2
    out = ART / "templates"
    out.mkdir(parents=True, exist_ok=True)
    (out / f"{name}.png").write_bytes(write_indexed_png(width, height, bytes(pixels), colors))


# The loading screen's template: the bars every page's art is expected to have (the loading screen shows over the next
# page's art, which shows where it is clear), and its middle
LOADING = [
    (1, FRAME, 0, 0, 256, 24, "the status bar's place: keep loading.png clear here, the next page's art shows"),
    (2, FRAME, 0, 168, 256, 24, "the tab bar's place: clear shows the next page's, its tab lit; or draw your own"),
    (3, TEXT, 64, 72, 128, 48, "the middle: Loading... (the placeholder's box is 112 by 32 at 72, 80)"),
    (4, TEXT, 32, 8, 48, 16, "the time, drawn into the next page's art (over it if loading.png isn't clear)"),
    (5, TEXT, 184, 8, 48, 16, "the date, the same"),
    (6, GAME, 72, 0, 112, 24, "the status icons' cells, over loading.png (its pixels there don't show)"),
]
# The berry page (src/paperwhite2/ov082/paperwhite2_cgear_berry_page.c): the loading screen with the page's status bar,
# and the berry's text and chart over berry_page.png (cgear_pages.py's BERRY_PAGE_PIECE) over the loading screen's grid.
# The text's boxes hold the longest text seen with a margin (py-desmume, 2026-12-16)
BERRY_PAGE = [
    (1, FRAME, 0, 0, 256, 24, "the status bar: the page's own (time, date, icons); berry_page.png keeps clear here"),
    (2, FRAME, 0, 168, 256, 24, "the tab bar: loading.png's; berry_page.png keeps clear here"),
    (3, FRAME, 16, 32, 224, 136, "berry_page.png's area, over the loading screen's grid (x 16-239, y 32-167)"),
    (4, GAME, 136, 48, 80, 72, "the chart's cells (x 136-215, y 48-119): keep clear, the chart has colours of its own"),
    (5, TEXT, 24, 38, 112, 16, "the berry's name, the field's font (x 24-135, y 38-53)"),
    (6, TEXT, 24, 56, 40, 12, "its count, x1 to x999 (y 56-67)"),
    (7, TEXT, 24, 84, 112, 26, "Likes and Dislikes, two lines (x 24-135, y 84-109)"),
    (8, TEXT, 24, 132, 208, 34, "the description, up to three lines (x 24-231, y 132-165)"),
    (9, TEXT, 150, 38, 52, 12, "Spicy's label, centred on x 176 (y 38-49)"),
    (10, TEXT, 210, 66, 30, 12, "Dry's label, from x 210 (y 66-77)"),
    (11, TEXT, 193, 110, 47, 12, "Sweet's label, from x 193 (y 110-121)"),
    (12, TEXT, 104, 110, 56, 12, "Bitter's label, its right end at x 159 (y 110-121)"),
    (13, TEXT, 100, 66, 43, 12, "Sour's label, its right end at x 142 (y 66-77)"),
]


def bezel():
    """The bezel as every page shows it (09.nscr over 08.png's tiles): each pixel its index of the bezel's palette row,
    0 where it is clear, and that row's colors as the default (blue) skin has them (04.pal's row 0)."""
    width, _, pixels, _ = read_indexed_png(C_GEAR / "08.png")
    across = width // 8
    cells = nscr(C_GEAR / "09.nscr")
    out = bytearray(WIDTH * HEIGHT)
    for y in range(HEIGHT):
        for x in range(WIDTH):
            entry = cells[(y // 8) * 32 + x // 8]
            tile, px, py = entry & 0x3FF, x % 8, y % 8
            if entry & 0x400:
                px = 7 - px
            if entry & 0x800:
                py = 7 - py
            if tile:
                out[y * WIDTH + x] = pixels[((tile // across) * 8 + py) * width + (tile % across) * 8 + px]
    lines = (C_GEAR / "04.pal").read_text().split("\n")[3:]
    palette = [tuple(int(v) for v in line.split()) for line in lines if line.strip()][:16]
    return out, palette


# The bars' rows of cells: the status bar's and the tab bar's
BAR_ROWS = [0, 1, 2, 21, 22, 23]


def bezel_templates(out):
    """bezel.png, the bezel indexed in its own palette, and bezel_cells.png: the bezel over the bars' rows (light
    blue), the 8 by 8 grid, and outlined in red the cells where a bar is under some of the bezel's pixels."""
    pixels, palette = bezel()
    (out / "bezel.png").write_bytes(write_indexed_png(WIDTH, HEIGHT, bytes(pixels), palette))
    # 0-15 the bezel's colors, 16 the screen, 17 the bars' rows, 18 the grid, 19 the shared cells' outline
    colors = palette + [(255, 255, 255), (200, 220, 255), (216, 216, 216), (232, 64, 64)]
    cells = bytearray(WIDTH * HEIGHT)
    for y in range(HEIGHT):
        for x in range(WIDTH):
            if pixels[y * WIDTH + x]:
                cells[y * WIDTH + x] = pixels[y * WIDTH + x]
            elif x % 8 == 0 or y % 8 == 0:
                cells[y * WIDTH + x] = 18
            else:
                cells[y * WIDTH + x] = 17 if y // 8 in BAR_ROWS else 16
    for row in BAR_ROWS:
        for column in range(32):
            if not any(pixels[(row * 8 + j) * WIDTH + column * 8 + i] for j in range(8) for i in range(8)):
                continue
            for k in range(8):
                for x, y in ((column * 8 + k, row * 8), (column * 8 + k, row * 8 + 7), (column * 8, row * 8 + k),
                             (column * 8 + 7, row * 8 + k)):
                    cells[y * WIDTH + x] = 19
    (out / "bezel_cells.png").write_bytes(write_indexed_png(WIDTH, HEIGHT, bytes(cells), colors))


def install_folder():
    """The folder paperwhite2.local names, from this checkout or, in a worktree, from the main one; None without it."""
    candidates = [ROOT / "paperwhite2.local"]
    git = ROOT / ".git"
    if git.is_file() and git.read_text().startswith("gitdir:"):
        common = git.read_text().split(":", 1)[1].strip()
        if "/.git/" in common:
            candidates.append(Path(common.split("/.git/")[0]) / "paperwhite2.local")
    for local in candidates:
        if local.exists():
            folder = Path(local.read_text().strip())
            return folder if folder.is_dir() else None
    return None


# Files this tool copied to the templates' folder before the pages' art became whole pages, removed from there
# (not party_slot.png, the old template's name, which is now the user's slot art)
OLD_COPIES = ["status_bar.png", "tab_bar.png", "dexnav_bar.png", "dexnav_methods.png", "text.png"]


def templates():
    out = ART / "templates"
    # The templates as this tool last wrote them: a copy in the user's folder that differs from its last version is
    # one the user drew in (as party_menu_layout.png became party_menu.png), which the copying below leaves alone
    before = {png.name: png.read_bytes() for png in out.glob("*.png")}
    template("home", COMMON + HOME)
    template("dexnav", COMMON + DEXNAV)
    template("party", COMMON + PARTY)
    template("pocket", COMMON + POCKET)
    # Map: the map's art over its land over the grid; its sprites (status icons, the Fly button, the marks)
    template("map", COMMON + MAP)
    sheet_template("map_marks_layout", MAP_MARKS_WIDTH, MAP_MARKS_HEIGHT, MAP_MARKS_REGIONS)
    sheet_template("map_roamers_layout", 16 * len(MAP_ROAMER_NAMES), 16, map_roamers_regions(16))
    sheet_template("map_roamers_layout_8", 8 * len(MAP_ROAMER_NAMES), 8, map_roamers_regions(8))
    sheet_template("map_buttons_layout", 16, 16, MAP_BUTTONS_REGIONS)
    sheet_template("party_menu_layout", PARTY_MENU_WIDTH, PARTY_MENU_HEIGHT, PARTY_MENU_REGIONS)
    sheet_template("pocket_marks_layout", POCKET_MARKS_WIDTH, POCKET_MARKS_HEIGHT, POCKET_MARKS_REGIONS)
    # The party screen's own menu button at its size, to draw the menu's from
    pixels, colors = party_menu_button_large()
    (out / "party_menu_button_large.png").write_bytes(write_indexed_png(104, 48, pixels, colors))
    # The Map's routes as the build finds them, to check against the art
    found = cgear_routes.find_routes()
    data, width, height = cgear_routes.check_image(found)
    (out / "map_routes_check.png").write_bytes(write_rgba_png(width, height, data))
    template("loading", LOADING, loading=True)
    template("berry_page", BERRY_PAGE)
    bezel_templates(out)
    folder = install_folder()
    if folder is not None:
        copy = folder / "c-gear-templates"
        copy.mkdir(exist_ok=True)
        # What earlier versions of the tool copied there and no longer apply: the per-piece art's templates
        for old in OLD_COPIES:
            if (copy / old).exists():
                (copy / old).unlink()
        for png in sorted(out.glob("*.png")):
            target = copy / png.name
            if target.exists() and target.read_bytes() not in (before.get(png.name), png.read_bytes()):
                print(f"left {target.name} in {copy} as it is: it isn't the template this tool wrote there (drawn "
                      "in?); the new template is in res/paperwhite2/cgear/templates/")
                continue
            shutil.copyfile(png, target)
        shutil.copyfile(ART / "README.md", copy / "README.md")
        print(f"copied the templates and the README to {copy}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("templates", "placeholders", "map-bg", "map-vignette", "map-buttons",
                                            "shift-anchors"))
    parser.add_argument("offset", nargs="*", type=int, help="shift-anchors: DX DY")
    parser.add_argument("--period", type=int, default=MAP_BG_SCANLINE_PERIOD,
                        help="map-bg: a scanline every this many pixels down")
    parser.add_argument("--force", action="store_true",
                        help="map-bg, map-vignette, map-buttons: replace a drawn file")
    args = parser.parse_args()
    if args.command == "templates":
        templates()
    elif args.command == "map-bg":
        write_map_bg(args.period, args.force)
    elif args.command == "map-vignette":
        write_map_vignette(args.force)
    elif args.command == "map-buttons":
        write_map_buttons(args.force)
    elif args.command == "shift-anchors":
        if len(args.offset) != 2:
            parser.error("shift-anchors takes DX DY")
        shift_anchors(*args.offset)
    else:
        placeholders()


if __name__ == "__main__":
    main()
