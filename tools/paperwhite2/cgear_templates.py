#!/usr/bin/env python3
"""The C-Gear's pages: templates to draw their art over, and the placeholder art.

The pages (Home, DexNav, Party) and every region the code draws or places something in are listed here in screen
pixels, as the C files have them (src/paperwhite2/ov082/paperwhite2_cgear_*.c, src/ov079/c_gear_sw.c and
include/paperwhite2/cgear_bars.h); res/paperwhite2/cgear/README.md describes each piece.

    cgear_templates.py templates      # res/paperwhite2/cgear/templates/: the pages, the bezel and its cells
    cgear_templates.py placeholders   # rewrites the placeholder art in res/paperwhite2/cgear/ (overwrites the art!)

A page's template is 256 by 192, the page as the touch screen shows it: the 8 by 8 tile grid, the bezel's opaque area
(res/graphics/c_gear/09.nscr, which every page keeps on top) in dark grey, and each region boxed in its layer's
color with its number, which the README's table gives with its exact rect: red the bars' BG (the art), blue the text
and icons drawn over it, green the sprites (OBJs), yellow the touch areas. bezel.png is the bezel itself, indexed in
its own (default, blue) palette, and bezel_cells.png the bezel over the bars with the cells they share outlined.

`templates` also copies the templates and the README into a `c-gear-templates` folder in the folder that
paperwhite2.local names (where the hack's build copies paperwhite2.nds), when that file is in this checkout or, from
a worktree, in the main one.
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

# Layers, by their color in the templates
ART_BG, TEXT_BG, OBJ, TOUCH = "art", "text", "obj", "touch"

# Every page's regions: (number, layer, x, y, width, height, what). The numbers are the README's
COMMON = [
    (1, ART_BG, 0, 0, 256, 24, "status bar (status_bar.png)"),
    (2, TEXT_BG, 40, 9, 28, 10, "time (small font), in the status bar's colors 15 and 14"),
    (3, TEXT_BG, 190, 9, 36, 10, "date (small font), in the status bar's colors 15 and 14"),
    (4, ART_BG, 0, 168, 256, 24, "tab bar (tab_bar.png: top half the tabs not shown, bottom half the shown one)"),
    (5, TOUCH, 16, 168, 56, 24, "Home tab"),
    (6, TOUCH, 72, 168, 56, 24, "DexNav tab"),
    (7, TOUCH, 128, 168, 56, 24, "Party tab"),
    (8, TOUCH, 184, 168, 56, 24, "the fourth tab (not used yet)"),
]
STATUS_ICONS = [(80, 4), (113, 4), (146, 4)]
HOME = [
    (9, OBJ, 80, 4, 32, 16, "season icon (sprite on Home)"),
    (10, OBJ, 113, 4, 32, 16, "time of day icon"),
    (11, OBJ, 146, 4, 32, 16, "weather icon"),
    (12, TOUCH, 229, 60, 20, 20, "edit button (228, 70), radius 10"),
    (13, TOUCH, 232, 86, 20, 20, "help (pictures) button (242, 96)"),
    (14, TOUCH, 229, 111, 20, 20, "save button (239, 121)"),
]
GRID_X = [20 + 36 * i for i in range(6)]
GRID_Y = [48 + 32 * j for j in range(3)]
METHOD_X = [16, 56, 96, 136]
DEXNAV = [
    (9, TEXT_BG, 80, 4, 32, 16, "season icon"),
    (10, TEXT_BG, 113, 4, 32, 16, "time of day icon"),
    (11, TEXT_BG, 146, 4, 32, 16, "weather icon"),
    (12, ART_BG, 0, 24, 256, 24, "info bar (dexnav_bar.png)"),
    (13, TEXT_BG, 19, 33, 96, 10, "area name, from x 19 (small font); left out when it would meet 14"),
    (14, TEXT_BG, 116, 27, 120, 16, "the chosen Pokemon's ball, name, share and levels, or with none chosen "
     "Chain: Species xN, right-aligned to x 236"),
    (15, OBJ, 20, 48, 212, 96, "6 by 3 icons, 32 by 32 each, 36 apart across and 32 down"),
    (16, ART_BG, 0, 80, 8, 16, "left arrow (dexnav_marks.png)"),
    (17, ART_BG, 248, 80, 8, 16, "right arrow"),
    (18, ART_BG, 0, 144, 256, 24, "method bar (dexnav_methods.png)"),
    (19, TEXT_BG, 16, 148, 152, 16, "the area's method icons from x 16, 40 apart (16, 56, 96, 136 for all four)"),
    (20, TEXT_BG, 176, 148, 16, 16, "star after the last method (x 176 with four; 56, 96 or 136 with fewer)"),
]
SLOT_X = [24, 128]
SLOT_Y = [32, 72, 112]
PARTY = [
    (9, TEXT_BG, 80, 4, 32, 16, "season icon"),
    (10, TEXT_BG, 113, 4, 32, 16, "time of day icon"),
    (11, TEXT_BG, 146, 4, 32, 16, "weather icon"),
    (12, ART_BG, 24, 32, 104, 40, "a slot (party_slot.png), at x 24 and 128, y 32, 72 and 112"),
    (13, OBJ, 30, 29, 32, 32, "the Pokemon's icon, its art centred at the slot's (22, 13)"),
    (14, TEXT_BG, 65, 39, 56, 10, "nickname, at the slot's (41, 7)"),
    (15, TEXT_BG, 65, 51, 48, 3, "HP bar, at the slot's (41, 19), 48 by 3"),
    (16, TEXT_BG, 40, 59, 73, 10, "Lv. at the slot's (16, 27), HP right-aligned to its x 89; a prestige level "
     "in text.png's 8 and 9"),
]

LAYER_COLORS = {ART_BG: (232, 64, 64), TEXT_BG: (64, 128, 255), OBJ: (64, 208, 96), TOUCH: (240, 208, 48)}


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


def placeholders():
    """Flat colors and shapes after the user's mockup of 2026-11-30. The bars go under the bezel, which stays on top
    of them on every page, so they fill the screen's width: their pixels under the bezel's opaque ones don't show."""
    mask = bytearray(WIDTH * HEIGHT)
    # The status bar: dark grey, a lighter line under it; 14 and 15 the text's shadow and letters
    colors = [(0, 0, 0), (43, 47, 58), (90, 96, 112)] + [(0, 0, 0)] * 11 + [(16, 16, 24), (248, 248, 248)]
    save("status_bar.png", WIDTH, 24, band(mask, 0, 24, lambda x, y: 2 if y == 23 else 1), colors)
    # The tabs: magenta, cyan, green, yellow, the first and the last to the screen's edges; the top half dimmer (not
    # shown), the bottom half as the mockup
    tones = [(232, 104, 240), (104, 212, 248), (104, 240, 88), (248, 216, 72)]
    colors = [(0, 0, 0)] + [tuple(c * 5 // 8 for c in t) for t in tones] + tones + [(250, 250, 250)]
    edges = [0, 72, 128, 184, 256]

    def tab(x, y):
        for i in range(4):
            if edges[i] <= x < edges[i + 1]:
                return 1 + i + (4 if y >= 24 else 0)
        return 0
    top = band(mask, 168, 24, lambda x, y: tab(x, y))
    bottom = band(mask, 168, 24, lambda x, y: tab(x, y + 24))
    save("tab_bar.png", WIDTH, 48, top + bottom, colors)
    # The grid: the summary screen's (ARCID_P_STATUS screen 73 over characters 12, sub palette 2's row 2)
    save("grid.png", WIDTH, 256, *summary_grid())
    # The DexNav's info bar and method bar: light grey, with the text's 14 and 15
    colors = [(0, 0, 0), (152, 148, 164), (120, 116, 132)] + [(0, 0, 0)] * 11 + [(64, 60, 72), (248, 248, 248)]
    save("dexnav_bar.png", WIDTH, 24, band(mask, 24, 24, lambda x, y: 2 if y == 23 else 1), colors)
    save("dexnav_methods.png", WIDTH, 24, band(mask, 144, 24, lambda x, y: 2 if y == 0 else 1), colors)
    # The marks: the cursor (32 by 32), the arrows (8 by 16), the star off, on and disabled (16 by 16)
    marks = bytearray(64 * 32)

    def put(x, y, index):
        marks[y * 64 + x] = index
    for i in range(32):
        for j in range(32):
            if i in (0, 1, 30, 31) or j in (0, 1, 30, 31):
                put(i, j, 1)
            else:
                put(i, j, 2)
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
          (80, 80, 88)])
    # A party slot: a dark hexagon with a teal outline, 100 by 36 in the middle of the piece, so that 4 pixels part
    # the slots across and down
    slot = bytearray(104 * 40)
    for y in range(2, 38):
        inset = 2 + abs(y - 19.5) // 2
        for x in range(104):
            if inset <= x < 104 - inset:
                edge = x < inset + 1 or x >= 103 - inset or y in (2, 37)
                slot[y * 104 + x] = 1 if edge else 2
    save("party_slot.png", 104, 40, slot, [(0, 0, 0), (80, 168, 184), (28, 32, 40)])
    # The text's palette: 1 letters, 2 shadow, 3 dim letters, 4-6 the HP bar green, yellow and red, 7 its empty part,
    # 8 and 9 a prestige level's letters and shadow (the party list's plates' gold and black, archive 75's palette 0's
    # 13 and 7)
    save("text.png", 8, 8, bytearray(64), [(0, 0, 0), (248, 248, 248), (40, 40, 48), (160, 160, 168),
                                           (88, 232, 96), (248, 208, 48), (240, 72, 64), (56, 56, 64),
                                           (238, 172, 0), (0, 0, 0)])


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


def template(name, regions):
    mask = bezel_mask()
    colors = [(255, 255, 255), (216, 216, 216), (64, 64, 64)] + [LAYER_COLORS[layer] for layer in
                                                                 (ART_BG, TEXT_BG, OBJ, TOUCH)] + [(0, 0, 0)]
    index = {ART_BG: 3, TEXT_BG: 4, OBJ: 5, TOUCH: 6}
    pixels = bytearray(WIDTH * HEIGHT)
    for y in range(HEIGHT):
        for x in range(WIDTH):
            pixels[y * WIDTH + x] = 2 if mask[y * WIDTH + x] else (1 if x % 8 == 0 or y % 8 == 0 else 0)
    for number, layer, x, y, width, height, _ in sorted(regions, key=lambda r: list(index).index(r[1])):
        for i in range(width):
            for j in (y, y + height - 1):
                if 0 <= x + i < WIDTH and 0 <= j < HEIGHT:
                    pixels[j * WIDTH + x + i] = index[layer]
        for j in range(height):
            for i in (x, x + width - 1):
                if 0 <= i < WIDTH and 0 <= y + j < HEIGHT:
                    pixels[(y + j) * WIDTH + i] = index[layer]
        for k, digit in enumerate(str(number)):
            for b, bit in enumerate(DIGITS[int(digit)]):
                px, py = x + 2 + k * 4 + b % 3, y + 2 + b // 3
                if bit == "1" and 0 <= px < WIDTH and 0 <= py < HEIGHT:
                    pixels[py * WIDTH + px] = 7
    out = ART / "templates"
    out.mkdir(parents=True, exist_ok=True)
    (out / f"{name}.png").write_bytes(write_indexed_png(WIDTH, HEIGHT, bytes(pixels), colors))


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


def templates():
    out = ART / "templates"
    template("home", COMMON + HOME)
    template("dexnav", COMMON + DEXNAV)
    template("party", COMMON + PARTY)
    bezel_templates(out)
    folder = install_folder()
    if folder is not None:
        copy = folder / "c-gear-templates"
        copy.mkdir(exist_ok=True)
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
