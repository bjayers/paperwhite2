#!/usr/bin/env python3
"""The C-Gear's pages' art: packs res/paperwhite2/cgear/'s indexed PNGs into one member of the C-Gear's archive.

The C-Gear's touch screen has pages (Home, DexNav, Party; src/ov079/c_gear_sw.c and src/paperwhite2/ov082/), each
with a status bar at the top and a tab bar at the bottom. Their art is a piece per PNG, each one 16-color palette
(color 0 transparent) drawn as 8 by 8 tiles: res/paperwhite2/cgear/README.md lists each piece with its size, its
palette row and its tile budget. cgear_pictures.py's archive puts the member at PAGES_MEMBER (31), before the
pictures. The editor's Graphics & Palettes lists the pieces on its Sprite sheets page (`list`, `check`).

    cgear_pages.py member OUT     # the packed member, for checking
    cgear_pages.py tiles          # reads every piece and prints its tiles against its budget
    cgear_pages.py list           # the pieces as the editor's Sprite sheets page lists them (JSON)
    cgear_pages.py check PNG --piece NAME [--preview OUT]   # whether a PNG can be the piece (the editor's check)

The member: "CGPG", the version, the piece count, then each piece's offset; a piece is its width and height in
tiles, its tile count, its 16 colors, its map (a u16 a cell: the tile, 0 for none, with the screen's flip bits 10 and
11), padded to 4 bytes, and its tiles (32 bytes each, tile 0 blank), each tile and its flips stored once.
"""

import argparse
import json
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.nitro_2d import read_indexed_png, write_indexed_png  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "res" / "paperwhite2" / "cgear"
TOOL = "tools/paperwhite2/cgear_pages.py"
MAGIC = b"CGPG"
VERSION = 1
# The C-Gear archive's member the art is (CGEAR_ART_MEMBER in include/paperwhite2/cgear_bars.h)
PAGES_MEMBER = 31

# The pieces in the member's order (CGEAR_ART_* in include/paperwhite2/cgear_bars.h): file, width, height, the most
# different tiles (a tile and its flips count once, the clear tile not at all), title and what it is. The sizes are
# fixed: the code places each piece by its tiles. The budgets share the touch screen's BG characters (the README)
PIECES = [
    ("status_bar.png", 256, 24, 60, "Status bar",
     "Every page's top bar, under the time (x 40), the season, time of day and weather icons (x 80, 113, 146) and the "
     "date (x 190), and under the bezel, which covers its ends: draw it to the screen's edges. Colors 15 and 14 are "
     "the time's and the date's letters and shadow."),
    ("tab_bar.png", 256, 48, 96, "Tab bar",
     "Every page's bottom bar at y 168: the top half the tabs as they look when not shown, the bottom half the shown "
     "tab's look, under the bezel, which covers its ends. Tabs: Home x 0-71, DexNav 72-127, Party 128-183, a fourth "
     "(no page yet) 184-255; their touch areas are x 16-239."),
    ("grid.png", 256, 256, 64, "Pages' grid",
     "The DexNav and Party pages' background, which drifts a pixel right and down every 4 frames and wraps: it must "
     "repeat across and down with a period that divides 256."),
    ("dexnav_bar.png", 256, 24, 64, "DexNav info bar",
     "The DexNav page's bar at y 24, under the area's name (from x 19) and the chosen Pokémon's ball, name, share "
     "and levels, or with none chosen the chain (right-aligned to x 236); the text's letters at y 33-42."),
    ("dexnav_methods.png", 256, 24, 64, "DexNav method bar",
     "The DexNav page's bar at y 144, under the area's method icons (32 by 16 at y 148, from x 16, 40 apart, with "
     "no gaps) and the star after the last (16 by 16)."),
    ("dexnav_marks.png", 64, 32, 32, "DexNav marks",
     "The cursor behind the chosen icon (32 by 32 at 0, 0), the arrows (8 by 16 at 32, 0 and 40, 0), the star "
     "disabled (16 by 16 at 32, 16), off (48, 0) and on (48, 16)."),
    ("party_slot.png", 104, 40, 65, "Party slot",
     "A Party page slot, at x 24 and 128, y 32, 72 and 112, under the icon (its art centred at the slot's 22, 13), "
     "nickname (41, 7), HP bar (41, 19) and numbers (y 27). Keep 2 pixels clear at its edges, so that the slots part."),
    ("text.png", 8, 8, 0, "Pages' text colors",
     "Only its palette counts: 1 letters, 2 shadow, 3 dim letters, 4-6 the HP bar's green, yellow and red, 7 its "
     "empty part, 8 and 9 a prestige level's gold and its shadow (the party list's)."),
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


def pack_piece(piece, path=None):
    """A piece's bytes in the member, and its tile count."""
    name, width, height, max_tiles = piece[:4]
    path = path or ART / name
    png_width, png_height, pixels, colors = read_indexed_png(path)
    if (png_width, png_height) != (width, height):
        raise ArtError(f"{path.name}: must be {width} by {height}, not {png_width} by {png_height}")
    if max(pixels) >= 16:
        raise ArtError(f"{path.name}: must use palette indices 0-15 only (16 colors, 0 transparent)")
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
    if len(tiles) - 1 > max_tiles:
        raise ArtError(f"{path.name}: {len(tiles) - 1} different tiles, {max_tiles} at most")
    data = struct.pack("<BBH16H", width // 8, height // 8, len(tiles), *palette)
    data += struct.pack(f"<{len(cells)}H", *cells)
    data += b"\0" * (-len(data) % 4)
    for tile in tiles:
        data += bytes(tile[i] | tile[i + 1] << 4 for i in range(0, 64, 2))
    return data, len(tiles) - 1


def member():
    pieces = [pack_piece(piece)[0] for piece in PIECES]
    offset = 8 + 4 * len(pieces)
    offsets = []
    for data in pieces:
        offsets.append(offset)
        offset += len(data)
    return MAGIC + struct.pack("<HH", VERSION, len(pieces)) + struct.pack(f"<{len(pieces)}I", *offsets) + b"".join(
        pieces)


def sheets():
    """The pieces as the editor's Sprite sheets page lists them."""
    return [{"name": f"cgear_{name[:-4]}", "title": f"C-Gear: {title}", "path": f"res/paperwhite2/cgear/{name}",
             "tool": TOOL, "toolArgs": ["--piece", name[:-4]], "width": width, "height": height,
             "description": f"{about} At most {limit} different tiles (a tile and its flips count once)."}
            for name, width, height, limit, title, about in PIECES]


def check(png, piece_name, preview):
    piece = next((p for p in PIECES if p[0] == f"{piece_name}.png"), None)
    if piece is None:
        raise ArtError(f"no piece {piece_name}")
    try:
        _, tiles = pack_piece(piece, png)
    except ValueError:
        raise ArtError("the PNG must be indexed, colors 0-15 with 0 transparent") from None
    if preview is not None:
        width, height, pixels, colors = read_indexed_png(png)
        preview.write_bytes(write_indexed_png(width, height, bytes(pixels), (list(colors) + [(0, 0, 0)] * 16)[:16]))
    print(f"{piece[4]}: {tiles} of {piece[3]} tiles; it packs")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("member").add_argument("output", type=Path)
    commands.add_parser("tiles")
    commands.add_parser("list")
    command = commands.add_parser("check")
    command.add_argument("png", type=Path)
    command.add_argument("--piece", required=True)
    command.add_argument("--preview", type=Path)
    args = parser.parse_args()
    try:
        if args.command == "member":
            args.output.write_bytes(member())
        elif args.command == "list":
            print(json.dumps(sheets()))
        elif args.command == "check":
            check(args.png, args.piece, args.preview)
        else:
            for piece in PIECES:
                print(f"{piece[0]}: {pack_piece(piece)[1]} of {piece[3]} tiles")
    except (ArtError, ValueError) as error:
        sys.exit(f"cgear_pages.py: {error}")


if __name__ == "__main__":
    main()
