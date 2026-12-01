"""Home's rings and vignette merged into one layer, for cgear_pages.py's member.

The C-Gear's touch screen (src/ov079/c_gear_sw.c) has the rings on one BG (res/graphics/c_gear/11.nscr with the C-Gear
on, 10.nscr off, palette row 1 or 2: five panels of three colours, which the player recolours one panel at a time) and
the vignette under them on another (12.nscr, row 3). Paper White 2's Home needs the rings' BG for its art, above the
background picture, so the two become one layer on the vignette's BG: in each 8 by 8 cell the ring's pixel where it has
one, the vignette's elsewhere. Every cell of the rings' screens has one panel's colours, so each panel gets a palette of
its own, the vignette's colours with the panel's three in 1-3 (the vignette's 1-3 moved to colours it doesn't use): five
palettes, which the game puts in BG rows 8-12 (HOME_ROW_RINGS) and gives each panel's colours as the player sets them.
The palettes' colours are the male C-Gear's (04.pal); the game fills the panels' (and, off, the off screen's grey) from
its own.
"""

import struct
from pathlib import Path

from tools.data.nitro_2d import read_indexed_png, read_palette

C_GEAR = Path(__file__).resolve().parents[2] / "res" / "graphics" / "c_gear"
WIDTH, HEIGHT = 256, 192
PANELS = 5
RINGS_ON_ROW, RINGS_OFF_ROW, VIGNETTE_ROW = 1, 2, 3
# The characters the merged layer may have: the C-Gear's sheet's after the bezel's (CGEAR_HOME_SHEET_TILES less
# CGEAR_BEZEL_TILES: the characters from HOME_RINGS_FIRST_CHAR to Home's art, c_gear_sw.c)
MAX_TILES = 307 - 40


def nscr(path):
    data = path.read_bytes()
    size = struct.unpack_from("<I", data, 0x20)[0]
    return struct.unpack_from(f"<{size // 2}H", data, 0x24)


def merged(off):
    """The merged layer as a piece of cgear_pages.py: (piece, pixels, colours), each pixel its palette * 16 + colour."""
    width, _, sheet, _ = read_indexed_png(C_GEAR / "08.png")
    across = width // 8

    def cell(entry, x, y):
        tile = entry & 0x3FF
        x = 7 - x if entry & 0x400 else x
        y = 7 - y if entry & 0x800 else y
        return sheet[((tile // across) * 8 + y) * width + (tile % across) * 8 + x]

    rings = nscr(C_GEAR / ("10.nscr" if off else "11.nscr"))
    vignette = nscr(C_GEAR / "12.nscr")
    # The vignette's colours: those 1-3 that it uses move to the first it doesn't
    used = {cell(vignette[i], x, y) for i in range(32 * 24) for y in range(8) for x in range(8)} - {0}
    free = [c for c in range(4, 16) if c not in used]
    slots = {c: c for c in used if c > 3}
    for c in sorted(used - set(slots)):
        if not free:
            raise ValueError("the vignette uses more colours than a merged palette has beside a panel's")
        slots[c] = free.pop(0)
    pixels = bytearray(WIDTH * HEIGHT)
    for i in range(32 * 24):
        cx, cy = i % 32 * 8, i // 32 * 8
        panels = {(cell(rings[i], x, y) - 1) // 3 for y in range(8) for x in range(8) if cell(rings[i], x, y)}
        if len(panels) > 1:
            raise ValueError(f"the rings' cell at ({cx}, {cy}) has the colours of panels {sorted(panels)}")
        block = panels.pop() if panels else 0
        for y in range(8):
            for x in range(8):
                ring = cell(rings[i], x, y)
                if ring:
                    colour = (ring - 1) % 3 + 1
                else:
                    shade = cell(vignette[i], x, y)
                    colour = slots[shade] if shade else 0
                pixels[(cy + y) * WIDTH + cx + x] = block * 16 + colour if colour else 0
    source = read_palette(C_GEAR / "04.pal")
    ring_row = RINGS_OFF_ROW if off else RINGS_ON_ROW
    colours = []
    for panel in range(PANELS):
        row = [source[VIGNETTE_ROW * 16]] * 16
        for shade, slot in slots.items():
            row[slot] = source[VIGNETTE_ROW * 16 + shade]
        row[1:4] = source[ring_row * 16 + 1 + panel * 3:ring_row * 16 + 4 + panel * 3]
        colours += row
    name = "rings_off" if off else "rings_on"
    return (name, WIDTH, HEIGHT, MAX_TILES, PANELS), pixels, colours
