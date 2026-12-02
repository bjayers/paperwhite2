#!/usr/bin/env python3
"""The C-Gear's pages' art: packs res/paperwhite2/cgear/'s indexed PNGs into one member of the C-Gear's archive.

The C-Gear's touch screen has pages (Home, DexNav, Party, Pocket, Map; src/ov079/c_gear_sw.c, src/paperwhite2/ov082/ and
ov084/). Each page's static art is one whole 256 by 192 picture (home_art.png, dexnav_art.png, party_art.png,
pocket_art.png, map_art.png) with its own tab lit, shown under the bezel; Party's slot frame is a piece of its own,
party_slot.png, which the page puts at each slot with a Pokemon, blended over the grid, and Pocket's hexagons are
pocket_marks.png's (with its arrows); loading.png shows while the touch screen changes pages.
res/paperwhite2/cgear/README.md has the rules: the palette laid out in blocks of 16 colors (one block a tile, index 0 of
a block transparent), the theme slots 13-15 the game fills from the bezel's colors, the text's colors 1 (letters) and 2
(shadow), and each piece's budget of different tiles (Party's art and slot share one budget, PARTY_BUDGET). Art for a
page not built yet would be checked and listed but not packed (FUTURE_PIECES, empty now). cgear_pictures.py's archive
puts the member at PAGES_MEMBER (31), before the pictures. The editor's Graphics & Palettes lists the pieces on its
Sprite sheets page (`list`, `check`).

    cgear_pages.py member OUT     # the packed member, for checking
    cgear_pages.py tiles          # reads every piece and prints its tiles and palettes against its limits
    cgear_pages.py list           # the pieces as the editor's Sprite sheets page lists them (JSON)
    cgear_pages.py check PNG --piece NAME [--preview OUT]   # whether a PNG can be the piece (the editor's check)

After the PNGs' pieces come two the tool makes from the C-Gear's own graphics (cgear_pages_rings.py): Home's rings
and vignette merged into one layer, with the C-Gear on and off; then the pieces added after them (LATE_PIECES: the
Pocket page's art, the Map page's, Pocket's marks).

The member: "CGPG", the version (8: Pocket's marks with their hexagons' copies 4 pixels right, pocket_marks_packed();
7 put the Map page's art after Pocket's, before Pocket's marks), the piece count, then
each piece's offset; a piece is its width and height in tiles, its tile count (with the blank tile 0), its palette
count, its palettes (16 colors each), its map (a u16 a cell: the tile, 0 for none, with the screen's flip bits 10 and 11
and the palette in bits 12-15), padded to 4 bytes, and its tiles (32 bytes each, tile 0 blank), each tile and its flips
stored once. """

import argparse
import json
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.nitro_2d import read_indexed_png, write_indexed_png  # noqa: E402
from tools.paperwhite2 import cgear_pages_rings  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "res" / "paperwhite2" / "cgear"
TOOL = "tools/paperwhite2/cgear_pages.py"
MAGIC = b"CGPG"
VERSION = 8
# The C-Gear archive's member the art is (CGEAR_ART_MEMBER in include/paperwhite2/cgear_bars.h)
PAGES_MEMBER = 31
# The theme slots of every palette of the art, the loading image, the grid and the marks, which the game fills from the
# bezel's colors (CGEAR_THEME_FIRST); the text's letters and shadow (CGEAR_TEXT_LETTER, CGEAR_TEXT_SHADOW)
THEME_SLOTS = (13, 14, 15)
TEXT_SLOTS = (1, 2)

# The pieces in the member's order (CGEAR_ART_* in include/paperwhite2/cgear_bars.h): file, width, height, the most
# different tiles (a tile and its flips count once, the clear tile not at all), the most palettes, title and what it
# is. The tile budgets are what the touch screen's BG characters leave each page (CGEAR_*_ART_TILES_MAX in
# include/paperwhite2/cgear_bars.h; the README's "The limits")
PIECES = [
    ("home_art.png", 256, 192, 181, 4, "Home art",
     "Home's whole page, Home's tab lit, under the bezel, over the C-Gear's background picture and rings, which show "
     "where it is transparent, to the pixel."),
    ("dexnav_art.png", 256, 192, 272, 4, "DexNav art",
     "The DexNav page, DexNav's tab lit, under the bezel; the grid shows where it is transparent."),
    ("party_art.png", 256, 192, 85, 4, "Party art",
     "The Party page's solid parts, Party's tab lit, under the bezel: the bars (the slots' frame is "
     "party_slot.png); the slot frames and then the grid show where it is transparent."),
    ("loading.png", 256, 192, 82, 2, "Loading",
     "Shown over the next page's art while the touch screen changes pages: keep it transparent over the bars (the "
     "status bar, with the time, date and icons the game draws, and the tab bar) and where the art should show."),
    ("grid.png", 256, 256, 64, 1, "Pages' grid",
     "The DexNav, Party, Pocket and Map pages' background, which drifts a pixel right and down every 4 frames and "
     "wraps: it must repeat across and down with a period that divides 256."),
    ("dexnav_marks.png", 64, 32, 32, 1, "DexNav marks",
     "The cursor behind the chosen icon (32 by 32 at 0, 0), the arrows (8 by 16 at 32, 0 and 40, 0), the star "
     "disabled (16 by 16 at 32, 16), off (48, 0) and on (48, 16)."),
    ("game_colours.png", 8, 8, 0, 1, "Game colors",
     "Only its palette counts: the game's own colors, drawn over the art in a palette row of their own: 1-4 the "
     "Party HP bar's green, yellow, red and empty part, 5 and 6 a prestige level's gold letters and black shadow "
     "(Pocket's Repel steps in 2 and 3, 6 their shadow)."),
    ("party_slot.png", 104, 40, 65, 4, "Party slot",
     "A Party slot's frame (the slot is 104 by 40), put at each slot that has a Pokemon, under party_art.png and "
     "blended over the grid as the summary screen's panels are (the grid adds to them); the text, icons and HP bars "
     "over it stay solid."),
]
# The pieces after the merged rings, in the member's order (CGEAR_ART_POCKET on): the later pages' pictures in the
# pages' order (CGearArt_GetPagePiece), then Pocket's marks
LATE_PIECES = [
    ("pocket_art.png", 256, 192, 206, 4, "Pocket art",
     "The Pocket page (the bag's Free Space), Pocket's tab lit, under the bezel: the bars; the hexagons "
     "(pocket_marks.png) and then the grid show where it is transparent."),
    ("map_art.png", 256, 192, 296, 4, "Map art",
     "The Map page, Map's tab lit, under the bezel; the grid shows where it is transparent (the page has nothing "
     "else yet)."),
    ("pocket_marks.png", 120, 32, 88, 1, "Pocket marks",
     "The Pocket page's pieces: the wide hexagon of an item with a count (64 by 32 at 0, 0) and the short one of a key "
     "item, TM or HM (40 by 32 at 64, 0), placed edge to edge (draw the spacing inside them) and blended over the "
     "grid; the arrows (8 by 16 at 104, 0 and 112, 0), solid. The tool adds the hexagons' copies 4 pixels right "
     "(for rows centred between the 8 pixel grid's columns), which count in the tiles."),
]
# Pocket's marks as packed: the user's 120 by 32, then the hexagons' copies 4 pixels right, for the rows whose centred
# left edge is 4 pixels off the 8 pixel grid (a BG cell is on it): the wide one in 9 cells (72 pixels), the short one in
# 6 (48), each with clear pixels in its first cell's left half and its last cell's right half; then the cells where two
# such copies meet in a row, the first one's last 4 columns beside the second one's first 4: wide then wide, wide then
# short, short then wide, short then short. The page (src/paperwhite2/ov084/paperwhite2_cgear_pocket.c, MARK_*_X) puts
# a row's copies in order and the meeting cells over the shared columns
POCKET_MARKS = "pocket_marks.png"
POCKET_HEXAGONS = ((0, 64), (64, 40))
POCKET_SHIFT = 4
POCKET_MARKS_WIDTH = 120 + (64 + 8) + (40 + 8) + 4 * 8


def pocket_marks_packed(pixels, width=120, height=32):
    """Pocket's marks' pixels with the shifted hexagons and their meeting cells added at the right (POCKET_MARKS)."""
    rows = []
    for y in range(height):
        row = list(pixels[y * width:(y + 1) * width])
        for left, size in POCKET_HEXAGONS:
            row += [0] * POCKET_SHIFT + row[left:left + size] + [0] * (8 - POCKET_SHIFT)
        for first_left, first_size in POCKET_HEXAGONS:
            for second_left, _ in POCKET_HEXAGONS:
                row += (row[first_left + first_size - (8 - POCKET_SHIFT):first_left + first_size] +
                        row[second_left:second_left + POCKET_SHIFT])
        rows += row
    return rows


def packed(piece):
    """The piece as packed: Pocket's marks wider (pocket_marks_packed()), the others as drawn."""
    return (piece[0], POCKET_MARKS_WIDTH) + piece[2:] if piece[0] == POCKET_MARKS else piece
# Art for pages not built yet: checked against the rules and listed for the editor, not packed
FUTURE_PIECES = []
ALL_PIECES = PIECES + LATE_PIECES + FUTURE_PIECES
# Party's art and slot piece share Party's characters (CGEAR_PARTY_ART_TILES_MAX, 85 since the loading screen took 50
# of its 135, plus CGEAR_PARTY_SLOT_TILES_MAX; the slot's 65 is all its 13 by 5 cells)
PARTY_PIECES = ("party_art.png", "party_slot.png")
PARTY_BUDGET = 150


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


def analyse(piece, path=None):
    """A piece's tiles, map and palettes, or an ArtError naming what breaks a rule (with the cells' places)."""
    name, width, height = piece[:3]
    path = Path(path or ART / name)
    try:
        png_width, png_height, pixels, colors = read_indexed_png(path)
    except ValueError:
        raise ArtError(f"{path.name}: must be an indexed PNG") from None
    if (png_width, png_height) != (width, height):
        raise ArtError(f"{path.name}: must be {width} by {height}, not {png_width} by {png_height}")
    if name == POCKET_MARKS:
        pixels = pocket_marks_packed(pixels, width, height)
    return analyse_pixels(packed(piece), path, pixels, colors)


def analyse_pixels(piece, path, pixels, colors):
    """analyse() of a piece's pixels (palette indices) and colors; path names it in the messages."""
    width, height, max_tiles, max_palettes = piece[1:5]
    used_palettes = (max(pixels) // 16 + 1) if pixels else 1
    if used_palettes > max_palettes:
        raise ArtError(f"{path.name}: uses palette index {max(pixels)}, in palette {used_palettes} (indices "
                       f"{(used_palettes - 1) * 16}-{used_palettes * 16 - 1}); {max_palettes} palette"
                       f"{'s' if max_palettes > 1 else ''} of 16 at most (indices 0-{max_palettes * 16 - 1})")
    palettes = max(used_palettes, 1)
    colors = list(colors) + [(0, 0, 0)] * (palettes * 16)
    palette = [to_555(c) for c in colors[:palettes * 16]]
    blank = (0,) * 64
    found = {blank: 0}
    tiles = [blank]
    cells = []
    mixed = []
    # Where each different tile is first, for the message over the budget
    places = [None]
    for ty in range(height // 8):
        for tx in range(width // 8):
            raw = [pixels[(ty * 8 + y) * width + tx * 8 + x] for y in range(8) for x in range(8)]
            blocks = {v // 16 for v in raw if v % 16}
            if len(blocks) > 1:
                mixed.append(f"({tx * 8}, {ty * 8}) palettes {sorted(b + 1 for b in blocks)}")
                cells.append(0)
                continue
            block = blocks.pop() if blocks else 0
            tile = tuple(v % 16 for v in raw)
            for oriented, flip in flips(tile):
                if oriented in found:
                    cells.append(found[oriented] | (flip if found[oriented] else 0) |
                                 (block << 12 if found[oriented] else 0))
                    break
            else:
                found[tile] = len(tiles)
                tiles.append(tile)
                places.append(f"({tx * 8}, {ty * 8})")
                cells.append(len(tiles) - 1 | block << 12)
    if mixed:
        shown = ", ".join(mixed[:12]) + (f" and {len(mixed) - 12} more" if len(mixed) > 12 else "")
        raise ArtError(f"{path.name}: {len(mixed)} tiles (8 by 8) mix colors of different palettes; each tile must "
                       f"use one palette's colors (a block of 16 indices): the tiles at {shown}")
    if len(tiles) - 1 > max_tiles:
        extra = places[max_tiles + 1:]
        shown = ", ".join(extra[:12]) + (f" and {len(extra) - 12} more" if len(extra) > 12 else "")
        raise ArtError(f"{path.name}: {len(tiles) - 1} different tiles, {max_tiles} at most (a tile and its flips "
                       f"count once, a transparent tile not at all); the tiles past the budget, reading across from "
                       f"the top left, first appear at {shown}")
    return tiles, cells, palette, palettes


def pack_piece(piece, path=None):
    """A piece's bytes in the member, its tile count and its palette count."""
    return pack_analysed(packed(piece), analyse(piece, path))


def pack_analysed(piece, analysed):
    """pack_piece() of what analyse() or analyse_pixels() returned."""
    width, height = piece[1], piece[2]
    tiles, cells, palette, palettes = analysed
    data = struct.pack("<BBHBBH", width // 8, height // 8, len(tiles), palettes, 0, 0)
    data += struct.pack(f"<{len(palette)}H", *palette)
    data += struct.pack(f"<{len(cells)}H", *cells)
    data += b"\0" * (-len(data) % 4)
    for tile in tiles:
        data += bytes(tile[i] | tile[i + 1] << 4 for i in range(0, 64, 2))
    return data, len(tiles) - 1, palettes


def member():
    pieces = [pack_piece(piece)[0] for piece in PIECES]
    # Home's rings and vignette merged, with the C-Gear on and off (cgear_pages_rings.py), after the art's pieces
    for off in (False, True):
        piece, pixels, colors = cgear_pages_rings.merged(off)
        pieces.append(pack_analysed(piece, analyse_pixels(piece, Path(piece[0]), pixels, colors))[0])
    pieces += [pack_piece(piece)[0] for piece in LATE_PIECES]
    offset = 8 + 4 * len(pieces)
    offsets = []
    for data in pieces:
        offsets.append(offset)
        offset += len(data)
    return MAGIC + struct.pack("<HH", VERSION, len(pieces)) + struct.pack(f"<{len(pieces)}I", *offsets) + b"".join(
        pieces)


def sheets():
    """The pieces as the editor's Sprite sheets page lists them."""
    out = []
    for name, width, height, limit, palettes, title, about in ALL_PIECES:
        rules = (f" At most {limit} different tiles (a tile and its flips count once) and {palettes} palette"
                 f"{'s' if palettes > 1 else ''} of 16 colors (index 0 of each transparent, each tile in one palette)")
        if name.endswith("_art.png") or name in ("loading.png", "grid.png", "dexnav_marks.png", "party_slot.png",
                                                 "pocket_marks.png"):
            rules += "; colors 13-15 of each palette are the theme's, filled from the bezel's colors"
        if name.endswith("_art.png"):
            rules += "; colors 1 and 2 are the text's letters and shadow"
        if name in PARTY_PIECES:
            rules += f"; party_art.png and party_slot.png share Party's {PARTY_BUDGET} tiles"
        out.append({"name": f"cgear_{name[:-4]}", "title": f"C-Gear: {title}", "path": f"res/paperwhite2/cgear/{name}",
                    "tool": TOOL, "toolArgs": ["--piece", name[:-4]], "width": width, "height": height,
                    "description": about + (rules + "." if limit else "")})
    return out


def check(png, piece_name, preview):
    piece = next((p for p in ALL_PIECES if p[0] == f"{piece_name}.png"), None)
    if piece is None:
        raise ArtError(f"no piece {piece_name}")
    _, tiles, palettes = pack_piece(piece, png)
    if preview is not None:
        width, height, pixels, colors = read_indexed_png(png)
        preview.write_bytes(write_indexed_png(width, height, bytes(pixels),
                                              (list(colors) + [(0, 0, 0)] * 256)[:max(16, palettes * 16)]))
    print(f"{piece[5]}: {tiles} of {piece[3]} tiles, {palettes} of {piece[4]} palettes; it packs")
    if piece[0] in PARTY_PIECES:
        print(party_total({piece[0]: tiles}))


def party_total(known=None):
    """Party's art's and slot's tiles together against their shared budget, the pieces not in known read from ART."""
    counts = dict(known or {})
    for piece in PIECES:
        if piece[0] in PARTY_PIECES and piece[0] not in counts:
            counts[piece[0]] = pack_piece(piece)[1]
    shown = " + ".join(f"{counts[name]} ({name})" for name in PARTY_PIECES)
    return f"Party together: {shown} = {sum(counts.values())} of {PARTY_BUDGET} tiles"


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
                _, tiles, palettes = pack_piece(piece)
                print(f"{piece[0]}: {tiles} of {piece[3]} tiles, {palettes} of {piece[4]} palettes")
            print(party_total())
            for off in (False, True):
                piece, pixels, colors = cgear_pages_rings.merged(off)
                tiles = len(analyse_pixels(piece, Path(piece[0]), pixels, colors)[0]) - 1
                print(f"{piece[0]} (merged from the C-Gear's graphics): {tiles} of {piece[3]} tiles, {piece[4]} palettes")
            for piece in LATE_PIECES + FUTURE_PIECES:
                _, tiles, palettes = pack_piece(piece)
                print(f"{piece[0]}: {tiles} of {piece[3]} tiles, {palettes} of {piece[4]} palettes"
                      + (" (no page yet: not packed)" if piece in FUTURE_PIECES else ""))
    except (ArtError, ValueError) as error:
        sys.exit(f"cgear_pages.py: {error}")


if __name__ == "__main__":
    main()
