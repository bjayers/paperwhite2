#!/usr/bin/env python3
"""The C-Gear's pages' art: packs res/paperwhite2/cgear/'s indexed PNGs into one member of the C-Gear's archive.

The C-Gear's touch screen has pages (Home, DexNav, Party; src/ov079/c_gear_sw.c and src/paperwhite2/ov082/), each
with a status bar at the top and a tab bar at the bottom. Their art is a piece per PNG, each one 16-color palette
(color 0 transparent) drawn as 8 by 8 tiles: res/paperwhite2/cgear/README.md lists each piece with its size, its
palette row and its tile budget. cgear_pictures.py's archive puts the member at PAGES_MEMBER (31), before the
pictures.

    cgear_pages.py member OUT     # the packed member, for checking
    cgear_pages.py check          # reads every piece and prints its tiles

The member: "CGPG", the version, the piece count, then each piece's offset; a piece is its width and height in
tiles, its tile count, its 16 colors, its map (a u16 a cell: the tile, 0 for none, with the screen's flip bits 10 and
11), padded to 4 bytes, and its tiles (32 bytes each, tile 0 blank), each tile and its flips stored once.
"""

import argparse
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.nitro_2d import read_indexed_png  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "res" / "paperwhite2" / "cgear"
MAGIC = b"CGPG"
VERSION = 1
# The C-Gear archive's member the art is (PAGES_MEMBER in paperwhite2/cgear_pages.h)
PAGES_MEMBER = 31

# The pieces in the member's order (CGEAR_ART_* in include/paperwhite2/cgear_bars.h): file, width, height. The sizes
# are fixed: the code places each piece by its tiles
PIECES = [
    ("status_bar.png", 256, 24),
    ("tab_bar.png", 256, 48),
    ("grid.png", 256, 256),
    ("dexnav_bar.png", 256, 24),
    ("dexnav_methods.png", 256, 24),
    ("dexnav_marks.png", 64, 32),
    ("party_slot.png", 104, 40),
    ("text.png", 8, 8),
]


class ArtError(Exception):
    pass


def to_555(color):
    r, g, b = color[:3]
    return (r >> 3) | (g >> 3) << 5 | (b >> 3) << 10


def flips(tile):
    rows = [tile[y * 8:y * 8 + 8] for y in range(8)]
    across = tuple(v for row in rows for v in reversed(row))
    down = tuple(v for row in reversed(rows) for v in row)
    both = tuple(v for row in reversed(rows) for v in reversed(row))
    return [(tile, 0), (across, 0x400), (down, 0x800), (both, 0xC00)]


def pack_piece(name, width, height):
    path = ART / name
    png_width, png_height, pixels, colors = read_indexed_png(path)
    if (png_width, png_height) != (width, height):
        raise ArtError(f"{path}: must be {width} by {height}, not {png_width} by {png_height}")
    if max(pixels) >= 16:
        raise ArtError(f"{path}: must use palette indices 0-15 only (16 colors, 0 transparent)")
    palette = [to_555(c) for c in (list(colors) + [(0, 0, 0)] * 16)[:16]]
    blank = (0,) * 64
    found = {blank: 0}
    tiles = [blank]
    cells = []
    for ty in range(height // 8):
        for tx in range(width // 8):
            tile = tuple(pixels[(ty * 8 + y) * width + tx * 8 + x] for y in range(8) for x in range(8))
            for oriented, flip in flips(tile):
                if oriented in found:
                    cells.append(found[oriented] | (flip if found[oriented] else 0))
                    break
            else:
                found[tile] = len(tiles)
                tiles.append(tile)
                cells.append(len(tiles) - 1)
    data = struct.pack("<BBH16H", width // 8, height // 8, len(tiles), *palette)
    data += struct.pack(f"<{len(cells)}H", *cells)
    data += b"\0" * (-len(data) % 4)
    for tile in tiles:
        data += bytes(tile[i] | tile[i + 1] << 4 for i in range(0, 64, 2))
    return data, len(tiles) - 1


def member():
    pieces = [pack_piece(*piece)[0] for piece in PIECES]
    offset = 8 + 4 * len(pieces)
    offsets = []
    for data in pieces:
        offsets.append(offset)
        offset += len(data)
    return MAGIC + struct.pack("<HH", VERSION, len(pieces)) + struct.pack(f"<{len(pieces)}I", *offsets) + b"".join(
        pieces)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("member").add_argument("output", type=Path)
    commands.add_parser("check")
    args = parser.parse_args()
    try:
        if args.command == "member":
            args.output.write_bytes(member())
        else:
            for piece in PIECES:
                print(f"{piece[0]}: {pack_piece(*piece)[1]} tiles")
    except (ArtError, ValueError) as error:
        sys.exit(f"cgear_pages.py: {error}")


if __name__ == "__main__":
    main()
