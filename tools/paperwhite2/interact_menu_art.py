#!/usr/bin/env python3
"""Paper White 2's Pokémon interaction menu art (docs/paperwhite2/design/pokemon-interaction.md, section 8.1): the
user's sheet, res/paperwhite2/interact/menu.png, as the item graphics archive's last member (ARCID_ITEMGRA, a/0/2/5).

    interact_menu_art.py archive IN OUT    # the build: the archive with the menu's art after its members
    interact_menu_art.py check [PNG]       # whether PNG (the sheet by default) can be the sheet

The sheet is an indexed PNG of 16 colours, index 0 clear, 240 by 80. Its top row is five cells of 48 by 48, the
hexagon in its five looks: still, the white flash, the two selected looks the cursor's hexagon pulses between, and
greyed. Each look must be the still hexagon recoloured: the same pixels drawn, each of the still one's colours one
colour in each look, so that the game draws one hexagon and changes its colours (and fades between them). Under them,
cells of 32 by 32 from the left: the Feed, Battle and Interact icons, drawn over the hexagons' middles, and the lists'
up and down arrows, one over the other with a clear row between. The icons and arrows change colours by look too, as
ICON_LOOKS says (the user, 2026-12-18: the light colour, 5, dark in the flash, so the grey edge dots, 6, don't show on
the white; in the greyed look 5 grey and the grey dots, 6, the darker 12). The hexagon must be symmetric left to right about its cell's middle (between
columns 23 and 24): the lists' wide hexagon is its left half, column 23 repeated, and the left half mirrored, 96 wide.

The member, little-endian: the looks' palettes, five rows of 16 RGB555 colours (0 clear, 1 to SLOTS the hexagon's
colours in that look, the icons' colours after them, the same in every look), the text's BG palette row (0 clear, 1
the letters, 2 their shadow, 3 the rows before and after the shown one's letters, 4 the shadow behind the list), then the pieces, each a 32 by 32 sprite of 4 bits a pixel
in 8 by 8 tiles row by row (the left pixel in the low nibble): the hexagon's four quarters (its cell in the top left
of 64 by 64: top left, top right, bottom left, bottom right), the wide hexagon's left end and middle (top and bottom
each; the right end is the left one flipped), the three icons and the two arrows, each centred in its piece.
src/paperwhite2/ov012/paperwhite2_interact_commands.c reads it (INTERACT_ART_* there follow this layout). Only the
hack's build runs this (configure.py --hack).
"""
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.data.narc import read_narc, write_narc  # noqa: E402
from tools.data.nitro_2d import color5, read_indexed_png  # noqa: E402

SHEET = ROOT / "res" / "paperwhite2" / "interact" / "menu.png"
WIDTH, HEIGHT = 240, 80
CELL = 48
LOOKS = 5
ICON = 32
ICONS = 3
ARROWS_CELL = 3
# The icons' colours by look: a sheet index drawn in another's colour (the looks' order: still, flash, selected A,
# selected B, greyed)
# The user's trial of the flash's (2026-12-18): 5 as 7 and 6 as 8 (before, 5 as 3)
ICON_LOOKS = {1: {5: 7, 6: 8}, 4: {5: 6, 6: 12}}
PIECE = 32
# The hexagon's colours: at most this many, the icons' after them
SLOTS = 4
# The lists' text, over the hexagon's fill: its letters and their shadow, the rows before and after the shown one in
# dimmer letters, and the shadow behind the list (blended over the map)
TEXT_LETTER = (255, 255, 255)
TEXT_SHADOW = (57, 65, 82)
NEIGHBOUR_LETTER = (222, 222, 222)
LIST_SHADOW = (0, 0, 0)


def to555(color: tuple[int, int, int]) -> int:
    r, g, b = color5(color)
    return r | g << 5 | b << 10


def read_sheet(path: Path) -> tuple[bytes, list[tuple[int, int, int]]]:
    """The sheet's pixels and colours, or a ValueError that says why it can't be the sheet."""
    try:
        width, height, pixels, colors = read_indexed_png(path)
    except ValueError:
        raise ValueError("The sheet must be an indexed PNG of 16 colours (index 0 clear).") from None
    if (width, height) != (WIDTH, HEIGHT):
        raise ValueError(f"The sheet is {width}×{height}; it must be {WIDTH}×{HEIGHT}.")
    if pixels and max(pixels) >= 16:
        raise ValueError(f"The sheet uses colour index {max(pixels)}; it has 16 colours, 0-15.")
    return bytes(pixels), (list(colors[:16]) + [(0, 0, 0)] * 16)[:16]


def crop(pixels: bytes, x: int, y: int, width: int, height: int) -> list[list[int]]:
    return [list(pixels[(y + row) * WIDTH + x:(y + row) * WIDTH + x + width]) for row in range(height)]


def looks(pixels: bytes, colors) -> tuple[list[int], list[list[tuple[int, int, int]]]]:
    """The still hexagon's colour indices (its slots, in order) and each look's colour for each slot."""
    cells = [crop(pixels, look * CELL, 0, CELL, CELL) for look in range(LOOKS)]
    still = cells[0]
    slots = sorted({value for row in still for value in row if value})
    if not slots:
        raise ValueError("The still hexagon (the first cell) is empty.")
    if len(slots) > SLOTS:
        raise ValueError(f"The still hexagon uses {len(slots)} colours; it may use {SLOTS}.")
    for y in range(CELL):
        for x in range(CELL // 2):
            if still[y][x] != still[y][CELL - 1 - x]:
                raise ValueError(f"The still hexagon isn't symmetric: ({x}, {y}) and ({CELL - 1 - x}, {y}) differ, "
                                 "and the wide hexagon is its left half mirrored.")
    result = []
    for look, cell in enumerate(cells):
        mapping = {}
        for y in range(CELL):
            for x in range(CELL):
                source, value = still[y][x], cell[y][x]
                if (source == 0) != (value == 0) or mapping.setdefault(source, value) != value:
                    raise ValueError(f"Look {look + 1} isn't the still hexagon recoloured: at ({x}, {y}) of its cell "
                                     "(the same pixels must be drawn, each of the still one's colours one colour).")
        result.append([colors[mapping[slot]] for slot in slots])
    return slots, result


def icon_colours(pixels: bytes) -> list[int]:
    used = sorted({value for icon in range(ICONS + 1) for row in crop(pixels, icon * ICON, CELL, ICON, ICON)
                   for value in row if value})
    if SLOTS + len(used) > 15:
        raise ValueError(f"The icons use {len(used)} colours; with the hexagon's they may use {15 - SLOTS}.")
    return used


def piece(rows: list[list[int]]) -> bytes:
    """A 32 by 32 sprite piece (rows padded with clear) as 8 by 8 tiles, row by row, 4 bits a pixel."""
    rows = [(row + [0] * PIECE)[:PIECE] for row in rows] + [[0] * PIECE] * PIECE
    out = bytearray()
    for tile_y in range(0, PIECE, 8):
        for tile_x in range(0, PIECE, 8):
            for y in range(tile_y, tile_y + 8):
                line = rows[y][tile_x:tile_x + 8]
                out += bytes(line[x] | line[x + 1] << 4 for x in range(0, 8, 2))
    return bytes(out)


def arrows(pixels: bytes) -> list[list[list[int]]]:
    """The up and down arrows, each cropped to what it draws: the arrows' cell's two shapes, split at a clear row."""
    cell = crop(pixels, ARROWS_CELL * ICON, CELL, ICON, ICON)
    rows = [y for y in range(ICON) if any(cell[y])]
    if not rows:
        raise ValueError("The arrows' cell (the fourth under the hexagons) is empty.")
    gap = next((y for y in range(rows[0], rows[-1]) if not any(cell[y])), None)
    if gap is None:
        raise ValueError("The arrows' cell must hold the up arrow over the down one, with a clear row between.")
    shapes = []
    for top, bottom in ((rows[0], gap), (next(y for y in rows if y > gap), rows[-1] + 1)):
        part = cell[top:bottom]
        columns = [x for x in range(ICON) if any(row[x] for row in part)]
        shapes.append([row[columns[0]:columns[-1] + 1] for row in part])
    return shapes


def centred(shape: list[list[int]]) -> list[list[int]]:
    """A shape in the middle of a 32 by 32 piece."""
    top, left = (PIECE - len(shape)) // 2, (PIECE - len(shape[0])) // 2
    rows = [[0] * PIECE for _ in range(PIECE)]
    for y, row in enumerate(shape):
        rows[top + y][left:left + len(row)] = row
    return rows


def member(path: Path) -> bytes:
    pixels, colors = read_sheet(path)
    slots, look_colours = looks(pixels, colors)
    icons = icon_colours(pixels)
    # The sheet's indices as the member's: the hexagon's slots, then the icons' colours
    remap = {0: 0, **{value: 1 + i for i, value in enumerate(slots)},
             **{value: 1 + SLOTS + i for i, value in enumerate(icons)}}
    out = bytearray()
    for look, colours in enumerate(look_colours):
        row = [0] * 16
        for i, colour in enumerate(colours):
            row[1 + i] = to555(colour)
        for i, value in enumerate(icons):
            row[1 + SLOTS + i] = to555(colors[ICON_LOOKS.get(look, {}).get(value, value)])
        out += struct.pack("<16H", *row)
    out += struct.pack("<16H", 0, to555(TEXT_LETTER), to555(TEXT_SHADOW), to555(NEIGHBOUR_LETTER), to555(LIST_SHADOW),
                       *[0] * 11)
    still = [[remap[value] for value in row] for row in crop(pixels, 0, 0, CELL, CELL)]
    # The hexagon's quarters, its cell in the top left of 64 by 64
    for top in (0, PIECE):
        for left in (0, PIECE):
            out += piece([row[left:left + PIECE] for row in still[top:top + PIECE]])
    # The wide hexagon: its left half and 8 columns of its middle, then 32 of its middle
    middle = CELL // 2 - 1
    wide_left = [row[:CELL // 2] + [row[middle]] * (PIECE - CELL // 2) for row in still]
    wide_middle = [[row[middle]] * PIECE for row in still]
    for rows in (wide_left, wide_middle):
        out += piece(rows[:PIECE])
        out += piece(rows[PIECE:])
    for icon in range(ICONS):
        out += piece([[remap[value] for value in row] for row in crop(pixels, icon * ICON, CELL, ICON, ICON)])
    for shape in arrows(pixels):
        out += piece(centred([[remap[value] for value in row] for row in shape]))
    return bytes(out)


def main():
    args = sys.argv[1:]
    try:
        if len(args) == 3 and args[0] == "archive":
            members = read_narc(Path(args[1]).read_bytes())
            members.append(member(SHEET))
            Path(args[2]).write_bytes(write_narc(members))
        elif args and args[0] == "check" and len(args) <= 2:
            member(Path(args[1]) if len(args) == 2 else SHEET)
            print("ok")
        else:
            sys.exit(__doc__)
    except ValueError as error:
        sys.exit(f"{SHEET if len(args) < 2 else args[-1]}: {error}")


if __name__ == "__main__":
    main()
