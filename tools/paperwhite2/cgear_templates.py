#!/usr/bin/env python3
"""The C-Gear's pages: templates to draw their art over, and the placeholder art.

The pages (Home, DexNav, Party, Pocket) and every region the code draws or places something in are listed here in screen
pixels, as the C files have them (src/paperwhite2/ov082/paperwhite2_cgear_*.c, src/paperwhite2/ov084/, src/ov079/c_gear_sw.c and
include/paperwhite2/cgear_bars.h); res/paperwhite2/cgear/README.md describes each file.

    cgear_templates.py templates      # res/paperwhite2/cgear/templates/: the pages, the loading screen, the bezel
    cgear_templates.py placeholders   # rewrites the placeholder art in res/paperwhite2/cgear/ (overwrites the art!)

A page's template is 256 by 192, the page as the touch screen shows it: the 8 by 8 tile grid, the bezel's opaque area
(res/graphics/c_gear/09.nscr, which every page keeps on top) in dark grey, and each region boxed in its layer's
color with its number, which the README gives with its exact rect: red the bars and frames the page's art is expected
to have, blue the text the game prints into the art (in its colors 1 and 2), orange what the game draws over the art in
colors of its own (icons, the HP bars, a prestige level, the DexNav's ball, arrows and star), green the sprites (OBJs),
yellow the touch areas. loading.png's template marks in pink the clear pixels of the bezel's cells, which the loading
screen covers from under the bezel (where it has a cell there, its own clear pixels show the backdrop, not the art).
bezel.png is the bezel itself, indexed in its own (default, blue) palette, and bezel_cells.png the bezel over the bars'
rows with the cells the art shares with it outlined.

`templates` also copies the templates and the README into a `c-gear-templates` folder in the folder that
paperwhite2.local names (where the hack's build copies paperwhite2.nds), when that file is in this checkout or, from
a worktree, in the main one, and removes the per-piece templates it copied there before (OLD_COPIES).
"""

import argparse
import shutil
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.nitro_2d import read_indexed_png, write_indexed_png  # noqa: E402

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
    (2, TEXT, 32, 8, 48, 16, "the time's canvas: text from x 40, letters y 9-18, in the art's colors 1 and 2"),
    (3, TEXT, 184, 8, 48, 16, "the date's canvas (Nov 30): text from x 190, letters y 9-18"),
    (4, FRAME, 0, 168, 256, 24, "the tab bar's place: draw this page's tab lit and the others not"),
    (5, TOUCH, 24, 168, 35, 24, "Map tab, x 24-58 (no page yet: does nothing)"),
    (6, TOUCH, 59, 168, 32, 24, "DexNav tab, x 59-90"),
    (7, TOUCH, 91, 167, 74, 25, "Home tab, x 91-164, from y 167 (the raised one)"),
    (8, TOUCH, 165, 168, 32, 24, "Party tab, x 165-196"),
    (9, TOUCH, 197, 168, 35, 24, "Pocket tab, x 197-231"),
]
HOME = [
    (10, OBJ, 80, 4, 32, 16, "season icon (a sprite)"),
    (11, OBJ, 112, 4, 32, 16, "time of day icon"),
    (12, OBJ, 144, 4, 32, 16, "weather icon"),
    (13, TOUCH, 229, 60, 20, 20, "edit button (239, 70), radius 10"),
    (14, TOUCH, 232, 86, 20, 20, "help (pictures) button (242, 96)"),
    (15, TOUCH, 229, 111, 20, 20, "save button (239, 121)"),
    (16, TOUCH, 14, 0, 228, 24, "in the edit mode only: the markers' shapes (the status bar, inside the bezel)"),
]
GRID_X = [20 + 36 * i for i in range(6)]
GRID_Y = [48 + 32 * j for j in range(3)]
METHOD_X = [16, 56, 96, 136]
DEXNAV = [
    (10, GAME, 80, 0, 96, 24, "the status icons' cells (season, time of day, weather at x 80, 112, 144, y 4, 32 by 16)"),
    (13, FRAME, 0, 24, 256, 24, "the info bar's place"),
    (14, TEXT, 16, 32, 224, 16, "the info bar's text canvas: the area's name from x 19, the chosen Pokemon's name, "
     "share and levels or the chain right-aligned to x 236, letters y 33-42"),
    (15, GAME, 112, 24, 16, 24, "the chosen Pokemon's ball, 16 by 16 at y 27, left of its name (its x moves with the name)"),
    (16, OBJ, 20, 48, 212, 96, "6 by 3 icons, 32 by 32 each, 36 apart across and 32 down; the cursor behind the chosen one"),
    (17, GAME, 0, 80, 8, 16, "left arrow (dexnav_marks.png)"),
    (18, GAME, 248, 80, 8, 16, "right arrow"),
    (19, FRAME, 0, 144, 256, 24, "the method bar's place"),
    (20, GAME, 16, 148, 152, 16, "the area's method icons from x 16, 40 apart (16, 56, 96, 136 with all four)"),
    (21, GAME, 176, 148, 16, 16, "the star after the last method (x 176 with four; 56, 96 or 136 with fewer)"),
]
# Pocket's example layout, as the page lays out the mockup's 12 items (pocket.c's CGearPocket_LayOut): three rows of
# hexagons edge to edge, each row centred to the 8 pixel grid, the rows centred between the bars; (x, wide) a row
POCKET_ROWS = [(48, [(8, True), (72, True), (136, True), (200, False)]), (80, [(32, True), (96, True), (160, True)]),
               (112, [(16, False), (56, False), (96, False), (136, False), (176, True)])]
POCKET = [
    (10, GAME, 80, 0, 96, 24, "the status icons' cells (season, time of day, weather at x 80, 112, 144, y 4, 32 by 16)"),
    (11, FRAME, 0, 24, 256, 144, "the items' area, y 24-167: up to 3 rows of hexagons, 32 high, edge to edge, each "
     "row centred, the rows centred down (3 rows at y 48, 80, 112; 2 at 64, 96; 1 at 80)"),
    (17, GAME, 0, 80, 8, 16, "left arrow (pocket_marks.png), with more than one page"),
    (18, GAME, 248, 80, 8, 16, "right arrow"),
    (19, TOUCH, 208, 144, 32, 24, "the bag button (pocket_marks.png's, on the bezel's BG): opens the bag on the Free "
     "Space; BAG_BUTTON_X and BAG_BUTTON_Y in paperwhite2_cgear_pocket.c"),
]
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
            POCKET.append((14 if first else 0, TEXT, hx + 32, hy + 8, 32, 16,
                           "the count's canvas (x999 from the hexagon's x 34, letters y 13-22); a Repel's steps "
                           "here too, at 50 or fewer in the game's yellow, 20 or fewer red"))
SLOT_X = [24, 128]
SLOT_Y = [32, 72, 112]
PARTY = [
    (10, OBJ, 80, 4, 32, 16, "season icon (a sprite)"),
    (11, OBJ, 112, 4, 32, 16, "time of day icon"),
    (12, OBJ, 144, 4, 32, 16, "weather icon"),
]
for i, (sx, sy) in enumerate((x, y) for y in SLOT_Y for x in SLOT_X):
    first = i == 0
    PARTY += [
        (13 if first else 0, FRAME, sx, sy, 104, 40, "a slot (104 by 40, at x 24 and 128, y 32, 72 and 112): its "
         "frame is party_panels.png's, blended over the grid; the whole slot is its touch area"),
        (14 if first else 0, OBJ, sx + 6, sy - 3, 32, 32, "the Pokemon's icon, its art centred at the slot's (22, 13)"),
        (15 if first else 0, TEXT, sx + 40, sy, 64, 24, "the nickname's canvas: from the slot's (41, 7)"),
        (16 if first else 0, TEXT, sx + 16, sy + 24, 80, 16, "the line's canvas: Lv. from the slot's (16, 27), the HP "
         "right-aligned to its x 89"),
        (17 if first else 0, GAME, sx + 41, sy + 19, 48, 3, "the HP bar, 48 by 3 (game_colours.png)"),
        (18 if first else 0, GAME, sx + 16, sy + 24, 40, 16, "a prestige level (Lv.107) in gold, over the line's left "
         "(game_colours.png)"),
    ]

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
# The text's letters and shadow, colors 1 and 2 of every page's palette
TEXT_COLORS = [(248, 248, 248), (16, 16, 24)]
# The tabs' tones from the left (Map, DexNav, Home, Party, the fifth): yellow, cyan, magenta, green, grey, the
# not-shown tabs at 5/8 of them; their edges, the user's tab bar's separators (the touch areas'); each page's tab
TAB_TONES = [(248, 216, 72), (104, 212, 248), (232, 104, 240), (104, 240, 88), (176, 176, 192)]
TAB_EDGES = [0, 59, 91, 165, 197, 256]
PAGE_TABS = [2, 1, 3, 4]
SLOT_X = [24, 128]
SLOT_Y = [32, 72, 112]

# A 5 by 7 font for the loading placeholder's "Loading..."
LETTERS = {
    "L": ["1....", "1....", "1....", "1....", "1....", "1....", "11111"],
    "o": [".....", ".....", ".111.", "1...1", "1...1", "1...1", ".111."],
    "a": [".....", ".....", ".111.", "....1", ".1111", "1...1", ".1111"],
    "d": ["....1", "....1", ".1111", "1...1", "1...1", "1...1", ".1111"],
    "i": ["..1..", ".....", ".11..", "..1..", "..1..", "..1..", ".111."],
    "n": [".....", ".....", "1111.", "1...1", "1...1", "1...1", "1...1"],
    "g": [".....", ".1111", "1...1", "1...1", ".1111", "....1", ".111."],
    ".": [".....", ".....", ".....", ".....", ".....", ".11..", ".11.."],
}


def page_palette(own):
    """A page's one palette: 0 transparent, 1 and 2 the text's, the page's own colors from 3, 13-15 the theme's."""
    colors = [(0, 0, 0)] + TEXT_COLORS + list(own)
    assert len(colors) <= 13
    return colors + [(0, 0, 0)] * (13 - len(colors)) + THEME


def page_art(page):
    """A page's whole art after the mockup of 2026-11-30, its tab lit: the status bar at the top (dark grey, a line of
    the theme's main tone under it), the tab bar at the bottom, and the page's own bars or slots; each page one
    palette (the user's plan: index 0 transparent, 13-15 the theme, the rest the art's own)."""
    own = [(43, 47, 58)] + [tuple(c * 5 // 8 for c in t) for t in TAB_TONES] + [TAB_TONES[PAGE_TABS[page]]]
    status, dim, lit = 3, 4, 9
    pixels = bytearray(WIDTH * HEIGHT)
    for y in range(24):
        for x in range(WIDTH):
            pixels[y * WIDTH + x] = 14 if y == 23 else status
    for y in range(168, 192):
        for x in range(WIDTH):
            for i in range(len(TAB_TONES)):
                if TAB_EDGES[i] <= x < TAB_EDGES[i + 1]:
                    pixels[y * WIDTH + x] = lit if i == PAGE_TABS[page] else dim + i
    if page == 1:
        # The DexNav's info bar and method bar: light grey, a darker line on the grid's side
        own += [(152, 148, 164), (120, 116, 132)]
        for y in range(24, 48):
            for x in range(WIDTH):
                pixels[y * WIDTH + x] = 11 if y == 47 else 10
        for y in range(144, 168):
            for x in range(WIDTH):
                pixels[y * WIDTH + x] = 11 if y == 144 else 10
    return pixels, page_palette(own)


def party_panels():
    """Party's slot frames, the layer blended over the grid: a dark hexagon with a teal outline, 100 by 36 inside
    each 104 by 40 slot, transparent elsewhere (party_art.png has the bars)."""
    pixels = bytearray(WIDTH * HEIGHT)
    for sy in SLOT_Y:
        for sx in SLOT_X:
            for y in range(2, 38):
                inset = 2 + abs(y - 19.5) // 2
                for x in range(104):
                    if inset <= x < 104 - inset:
                        edge = x < inset + 1 or x >= 103 - inset or y in (2, 37)
                        pixels[(sy + y) * WIDTH + sx + x] = 3 if edge else 4
    return pixels, page_palette([(80, 168, 184), (28, 32, 40)])


def pocket_marks():
    """Pocket's pieces after the mockup: the wide (64 by 32) and short (40 by 32) hexagons, dark with a teal outline,
    2 pixels clear at their sides and 1 at the top and bottom (the spacing between them, which the page doesn't add),
    the arrows (8 by 16) and the bag button (32 by 24): a box in the theme's tones with a bag drawn in it."""
    width = 160
    pixels = bytearray(width * 32)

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
    for y in range(24):
        for x in range(32):
            edge = x in (0, 31) or y in (0, 23)
            put(128 + x, y, 15 if edge else 14)
    bag = ["....####....", "...#....#...", "..########..", ".#........#.", "#..........#", "#....##....#",
           "#..........#", "#..........#", ".##########."]
    for y, row in enumerate(bag):
        for x, c in enumerate(row):
            if c == "#":
                put(128 + 10 + x, 7 + y, 1)
    colors = [(0, 0, 0), (248, 248, 248), (16, 16, 24), (80, 168, 184), (28, 32, 40)] + [(0, 0, 0)] * 8 + THEME
    return pixels, colors


def loading_art():
    """The loading placeholder: the page's middle (between the bars) in the grid's dark blue-grey, with a box in the
    theme's colors and "Loading..." in the text's white in the middle."""
    colors = [(0, 0, 0), (248, 248, 248), (16, 16, 24), (32, 40, 52), (24, 30, 40)] + [(0, 0, 0)] * 8 + THEME
    pixels = bytearray(WIDTH * HEIGHT)
    for y in range(24, 168):
        for x in range(WIDTH):
            pixels[y * WIDTH + x] = 3
    left, top, width, height = 72, 80, 112, 32
    for y in range(top, top + height):
        for x in range(left, left + width):
            edge = x in (left, left + width - 1) or y in (top, top + height - 1)
            pixels[y * WIDTH + x] = 14 if edge else 4
    text = "Loading..."
    across = len(text) * 6 - 1
    x0, y0 = left + (width - across) // 2, top + (height - 7) // 2
    for k, ch in enumerate(text):
        for j, row in enumerate(LETTERS[ch]):
            for i, bit in enumerate(row):
                if bit == "1":
                    pixels[(y0 + j + 1) * WIDTH + x0 + k * 6 + i + 1] = 2
                    pixels[(y0 + j) * WIDTH + x0 + k * 6 + i] = 1
    return pixels, colors


def placeholders():
    """The placeholder art: each page's whole art, Party's slot frames, the loading screen, the grid, the marks and the
    game's colors."""
    # Home's art is the user's own now (home_art.png): only the other pages' placeholders
    for page, name in enumerate(("home_art.png", "dexnav_art.png", "party_art.png", "pocket_art.png")):
        if page != 0:
            save(name, WIDTH, HEIGHT, *page_art(page))
    save("pocket_marks.png", 160, 32, *pocket_marks())
    save("party_panels.png", WIDTH, HEIGHT, *party_panels())
    save("loading.png", WIDTH, HEIGHT, *loading_art())
    # The grid: the summary screen's (ARCID_P_STATUS screen 73 over characters 12, sub palette 2's row 2)
    save("grid.png", WIDTH, 256, *summary_grid())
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
    save("dexnav_marks.png", 64, 32, marks,
         [(0, 0, 0), (248, 248, 248), (60, 72, 104), (240, 240, 240), (150, 150, 160), (255, 255, 255),
          (80, 80, 88)] + [(0, 0, 0)] * 6 + THEME)
    # The game's colors: 1-4 the HP bar's green, yellow, red and empty part, 5 and 6 a prestige level's letters and
    # shadow (the party list's plates' gold and black, archive 75's palette 0's 13 and 7)
    save("game_colours.png", 8, 8, bytearray(64), [(0, 0, 0), (88, 232, 96), (248, 208, 48), (240, 72, 64),
                                                   (56, 56, 64), (238, 172, 0), (0, 0, 0)])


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


# The loading screen's template: the bars every page's art is expected to have (the loading screen shows over the next
# page's art, which shows where it is clear), and its middle
LOADING = [
    (1, FRAME, 0, 0, 256, 24, "the status bar's place: keep loading.png clear here, the next page's art shows"),
    (2, FRAME, 0, 168, 256, 24, "the tab bar's place, the next page's tab lit: keep loading.png clear here"),
    (3, TEXT, 64, 72, 128, 48, "the middle: Loading... (the placeholder's box is 112 by 32 at 72, 80)"),
    (4, TEXT, 32, 8, 48, 16, "the time, drawn into the next page's art (over it if loading.png isn't clear)"),
    (5, TEXT, 184, 8, 48, 16, "the date, the same"),
    (6, GAME, 80, 0, 96, 24, "the status icons' cells, over loading.png (its pixels there don't show)"),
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
OLD_COPIES = ["status_bar.png", "tab_bar.png", "dexnav_bar.png", "dexnav_methods.png", "party_slot.png", "text.png"]


def templates():
    out = ART / "templates"
    template("home", COMMON + HOME)
    template("dexnav", COMMON + DEXNAV)
    template("party", COMMON + PARTY)
    template("pocket", COMMON + POCKET)
    template("loading", LOADING, loading=True)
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
            shutil.copyfile(png, copy / png.name)
        shutil.copyfile(ART / "README.md", copy / "README.md")
        print(f"copied the templates and the README to {copy}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("templates", "placeholders"))
    args = parser.parse_args()
    if args.command == "templates":
        templates()
    else:
        placeholders()


if __name__ == "__main__":
    main()
