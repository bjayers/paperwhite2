#!/usr/bin/env python3
"""The C-Gear's pages' art: packs res/paperwhite2/cgear/'s indexed PNGs into one member of the C-Gear's archive.

The C-Gear's touch screen has pages (Home, DexNav, Party, Pocket, Map; src/ov079/c_gear_sw.c, src/paperwhite2/ov082/ and
ov084/). Each page's static art is one whole 256 by 192 picture (home_art.png, dexnav_art.png, party_art.png,
pocket_art.png, map_art.png) with its own tab lit, shown under the bezel, over the grid (the Map page over its land and
its still background, map_bg.png); Party's slot frame is a piece of its own,
party_slot.png, which the page puts at each slot with a Pokemon, blended over the grid, and Pocket's hexagons are
pocket_marks.png's (with its arrows); loading.png shows while the touch screen changes pages.
res/paperwhite2/cgear/README.md has the rules: the palette laid out in blocks of 16 colors (one block a tile, index 0 of
a block transparent), the theme slots 13-15 the game fills from the bezel's colors, the text's colors 1 (letters) and 2
(shadow), and each piece's budget of different tiles (Party's art and slot share one budget, PARTY_BUDGET; the Map
page's art, land and background share MAP_BUDGET, each with a default share that any split within it may pass). Art
for a
page not built yet would be checked and listed but not packed (FUTURE_PIECES, empty now). cgear_pictures.py's archive
puts the member at PAGES_MEMBER (31), before the pictures. The editor's Graphics & Palettes lists the pieces on its
Sprite sheets page (`list`, `check`).

    cgear_pages.py member OUT     # the packed member, for checking
    cgear_pages.py tiles          # reads every piece and prints its tiles and palettes against its limits
    cgear_pages.py list           # the pieces as the editor's Sprite sheets page lists them (JSON)
    cgear_pages.py check PNG --piece NAME [--preview OUT]   # whether a PNG can be the piece (the editor's check)

After the PNGs' pieces come two the tool makes from the C-Gear's own graphics (cgear_pages_rings.py): Home's rings
and vignette merged into one layer, with the C-Gear on and off; then the pieces added after them (LATE_PIECES: the
Pocket page's art, the Map page's, Pocket's marks, the Map page's land), the Map page's sprites as OBJ frames
(SPRITES: map_marks.png, map_roamers.png) and its places (places_blob(): map_anchors.json with res/town_map/'s kinds,
flags and fly), then the Map page's background (FINAL_PIECES: map_bg.png).

The member: "CGPG", the version (10: the Map page's background after its places; 9: the Map page's land, sprites and
places; 8: Pocket's marks with their hexagons'
copies 4 pixels right, pocket_marks_packed();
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
from tools.data.datajson import DataError, load, load_schema, value  # noqa: E402
from tools.data.nitro_2d import read_indexed_png, write_indexed_png  # noqa: E402
from tools.paperwhite2 import cgear_pages_rings  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "res" / "paperwhite2" / "cgear"
TOOL = "tools/paperwhite2/cgear_pages.py"
MAGIC = b"CGPG"
VERSION = 10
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
     "The DexNav, Party and Pocket pages' background, which drifts a pixel right and down every 4 frames and wraps: it "
     "must repeat across and down with a period that divides 256 (the Map page has map_bg.png, still)."),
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
     "The Map page, Map's tab lit, under the bezel: the routes and circles; the land (map_land.png) and the "
     "background (map_bg.png) show where it is transparent."),
    ("pocket_marks.png", 120, 32, 88, 1, "Pocket marks",
     "The Pocket page's pieces: the wide hexagon of an item with a count (64 by 32 at 0, 0) and the short one of a key "
     "item, TM or HM (40 by 32 at 64, 0), placed edge to edge (draw the spacing inside them) and blended over the "
     "grid; the arrows (8 by 16 at 104, 0 and 112, 0), solid. The tool adds the hexagons' copies 4 pixels right "
     "(for rows centred between the 8 pixel grid's columns), which count in the tiles."),
    ("map_land.png", 256, 192, 200, 4, "Map land",
     "The Map page's land and sea, under map_art.png and blended over map_bg.png as Party's frames are over the grid. "
     "The cells map_art.png covers with opaque pixels (its bars) are left out when it packs, so they cost no tiles."),
]
# The pieces after the Map page's places (CGEAR_ART_MAP_BG on): the Map page's background, under its land (the land is
# blended over it), in place of the other pages' grid and still
FINAL_PIECES = [
    ("map_bg.png", 256, 192, 64, 1, "Map background",
     "The Map page's background, under map_land.png (blended over it, so it shows through the land) and map_art.png, "
     "in place of the other pages' grid and still: one palette, index 0 the backdrop's colour (draw every pixel). "
     "The cells map_art.png covers with opaque pixels are left out when it packs, so they cost no tiles."),
]
# The Map page's sprites, packed as OBJ frames of 32 by 32 (each sprite at its frame's top left, in the order given),
# not as BG cells: file, width, height, palettes, title, what it is, and each sprite's (x, y, width, height). The
# page (src/paperwhite2/ov084/paperwhite2_cgear_map.c, MAP_FRAME_*) shows them by their frames. map_marks.png has the
# art's one palette (the theme in 13-15). map_roamers.png (the user's roamers.png) has three silhouettes in index 1 and
# the roamers' colours in its palette's 2-7 (ROAMER_COLOURS): the tool makes a palette for each roamer, the PNG's with
# its colour in index 1, so the silhouettes' tiles are shared and each roamer's OBJ row colours its trio's
SPRITES = [
    ("map_marks.png", 128, 56, 1, "Map marks",
     "The Map page's sprites, one palette (13-15 the theme's): the Fly button (31 by 24 in 32 by 24 at 0, 0; in the "
     "fly mode at 32, 0), shown at (0, 83); the player marker (16 by 24 at 64, 0), its pixel (7, 23) on the place; "
     "the visited fills, a big circle's (16 by 16 at 80, 0) and a small one's (8 by 8 at 96, 0), their pixels (7, 7) "
     "and (3, 3) on the place's middle. x 104-127 is unused. Rows 24-55 are reserved for the Local/Regional map toggle "
     "(32 by 24 at 0, 24 and its other state at 32, 24), not used by the game yet; a sheet 24 high (the first layout) "
     "is taken with them empty.",
     [(0, 0, 32, 24), (32, 0, 32, 24), (64, 0, 16, 24), (80, 0, 16, 16), (96, 0, 8, 8)]),
    ("map_roamers.png", 64, 32, 8, "Map roamers",
     "The roamers' icons on the Map page: three 16 by 16 silhouettes drawn in index 1 (0 clear), the bird at (0, 0), "
     "the beast at (16, 0) and the force of nature at (32, 0) (the rest unused); the palette's 2-7 are the roamers' "
     "colours: 2 Zapdos and Raikou, 3 Moltres and Entei, 4 Articuno and Suicune, 5 Tornadus, 6 Thundurus, 7 Landorus "
     "(not a roamer yet). Each roamer shows its trio's silhouette in its colour, its pixel (7, 7) on its route.",
     [(0, 0, 16, 16), (16, 0, 16, 16), (32, 0, 16, 16)]),
]
# map_roamers.png's colour of each roamer, in roamers.json's order (Articuno, Zapdos, Moltres, Raikou, Entei, Suicune,
# Tornadus, Thundurus): the palette index whose colour its silhouette's index 1 takes. Landorus's is 7, for when it
# roams. Every other index the silhouettes use (8-15 for outlines or shading) is shared, the same on every roamer
ROAMERS_PNG = "map_roamers.png"
# A sprite sheet's older, shorter layouts that are still taken: map_marks.png was 128 by 24 before rows 24-55 were
# reserved for the Local/Regional map toggle (MAP_MARKS_RESERVED), which such a sheet has empty
SPRITE_OLD_HEIGHTS = {"map_marks.png": (24,)}
# map_marks.png's reserved rows: the Local/Regional map toggle, two states of 32 by 24 at (0, 24) and (32, 24); x 64-127
# of rows 24-55 is free. None of it is packed (the Local mode isn't built)
MAP_MARKS_RESERVED = [(0, 24, 32, 24), (32, 24, 32, 24)]
ROAMER_COLOURS = [4, 2, 3, 2, 3, 4, 5, 6]
ROAMER_SILHOUETTE = 1
MAP_ART = "map_art.png"
MAP_LAND = "map_land.png"
MAP_BG = "map_bg.png"
# The Map page's art, land and background share the characters the page has after the bezel's 40 and before the page
# change's (CGEAR_MAP_TILES_MAX in include/paperwhite2/cgear_bars.h: 620 - 40): each piece's limit in its entry (296,
# 200, 64) is a default share, and any split passes whose total fits; the page takes its characters by the sizes
MAP_PIECES = (MAP_ART, MAP_LAND, MAP_BG)
MAP_BUDGET = 580
# The Map page's anchors (map_anchors.json, by zone) and the town map's places (res/town_map/, in order.json's order)
ANCHORS = ART / "map_anchors.json"
TOWN_MAP = ROOT / "res" / "town_map"
# A place's kind of visited fill: none (routes and landmarks), a big circle's (the towns and cities) or a small one's
# (the other places the player can fly to); CGEAR_MAP_KIND_* in include/paperwhite2/cgear_pages.h
KIND_NONE, KIND_BIG, KIND_SMALL = 0, 1, 2
# Join Avenue is flown to from Route 4, as the town map flies (townmap.c)
FLY_ZONES = {"ZONE_JOIN_AVENUE": "ZONE_ROUTE_4"}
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
ALL_PIECES = PIECES + LATE_PIECES + FINAL_PIECES + FUTURE_PIECES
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


def analyse(piece, path=None, art_path=None):
    """A piece's tiles, map and palettes, or an ArtError naming what breaks a rule (with the cells' places). The Map
    page's land and background leave out the cells map_art.png (art_path, else res/'s) covers."""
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
    if name in (MAP_LAND, MAP_BG):
        pixels = map_land_packed(pixels, art_path)
    return analyse_pixels(packed(piece), path, pixels, colors)


def map_land_packed(pixels, art_path=None):
    """The Map page's land (or background) without the cells that map_art.png (above it) covers with opaque pixels:
    they never show."""
    width, height, art, _ = read_indexed_png(Path(art_path or ART / MAP_ART))
    out = list(pixels)
    for ty in range(height // 8):
        for tx in range(width // 8):
            cell = [(ty * 8 + y) * width + tx * 8 + x for y in range(8) for x in range(8)]
            if all(art[i] % 16 for i in cell):
                for i in cell:
                    out[i] = 0
    return out


def analyse_sprites(sprite, path=None):
    """A sprite sheet's pixels and palettes (16 colours each), or an ArtError naming what breaks its rules: its size,
    one palette of 16 for map_marks.png; for map_roamers.png the roamers' colours (indices 2-7) in its palette, and a
    palette made for each roamer (ROAMER_COLOURS). Warnings (pixels a rule doesn't expect) go to stderr."""
    name, width, height, palettes = sprite[:4]
    path = Path(path or ART / name)
    try:
        png_width, png_height, pixels, colors = read_indexed_png(path)
    except ValueError:
        raise ArtError(f"{path.name}: must be an indexed PNG") from None
    old = SPRITE_OLD_HEIGHTS.get(name, ())
    if png_width != width or (png_height != height and png_height not in old):
        allowed = " or ".join(f"{width} by {h}" for h in (height, *old))
        raise ArtError(f"{path.name}: must be {allowed}, not {png_width} by {png_height}")
    if png_height != height:
        # An older layout: the rows added since are empty
        pixels = bytes(pixels) + bytes(width * (height - png_height))
    if pixels and max(pixels) > 15:
        raise ArtError(f"{path.name}: uses palette index {max(pixels)}; one palette of 16 (indices 0-15)")
    colors = (list(colors) + [(0, 0, 0)] * 16)[:16]
    if name != ROAMERS_PNG:
        return pixels, colors
    if len(read_indexed_png(path)[3]) <= max(ROAMER_COLOURS):
        raise ArtError(f"{path.name}: its palette must have the roamers' colours in indices 2-{max(ROAMER_COLOURS)} "
                       f"(2 Zapdos and Raikou, 3 Moltres and Entei, 4 Articuno and Suicune, 5 Tornadus, 6 Thundurus)")
    # Index 1 is each roamer's colour; any other index is a colour every roamer shares (an outline, shading), kept as
    # the PNG has it; the roamers' colour entries themselves would show the same on every roamer
    shared = sorted({v for v in pixels if v in ROAMER_COLOURS})
    if shared:
        print(f"{path.name}: warning: the silhouettes use indices {shared}, which are roamers' colours: they show "
              f"that colour on every roamer (draw in 1 for each roamer's own colour, or in "
              f"{max(ROAMER_COLOURS) + 2}-15 for shared outlines and shading)", file=sys.stderr)
    out = []
    for index in ROAMER_COLOURS:
        palette = list(colors)
        palette[ROAMER_SILHOUETTE] = colors[index]
        out += palette
    return pixels, out


def pack_sprites(sprite, path=None):
    """A sprite sheet's bytes in the member, as a piece of 32 by 32 frames (4 tiles across, a frame's 16 tiles in rows,
    after the blank tile 0, its map each tile in order) that the page sends to OBJ VRAM; and its frame count."""
    width, palettes, rects = sprite[1], sprite[3], sprite[6]
    pixels, colors = analyse_sprites(sprite, path)
    tiles = [(0,) * 64]
    for left, top, w, h in rects:
        for ty in range(4):
            for tx in range(4):
                tiles.append(tuple(pixels[(top + ty * 8 + y) * width + left + tx * 8 + x] % 16
                                   if tx * 8 + x < w and ty * 8 + y < h else 0 for y in range(8) for x in range(8)))
    cells = list(range(1, len(tiles)))
    return pack_analysed(("frames", 32, 32 * len(rects)), (tiles, cells, [to_555(c) for c in colors],
                                                          palettes))[0], len(rects)


def places_blob():
    """The Map page's places: each town map place with an anchor (map_anchors.json), in order.json's order: its zone,
    the zone a flight to it goes to, its arrival flag and the flag that shows it (0xffff for none), its anchor and its
    kind of visited fill (KIND_*; only places the player can fly to have one). A u16 count first."""
    try:
        anchors = load(ANCHORS, load_schema(ART / "map_anchors.schema.json"))["anchors"]
        order = json.loads((TOWN_MAP / "order.json").read_text())
        unknown = sorted(set(anchors) - set(order))
        if unknown:
            raise ArtError(f"map_anchors.json: {', '.join(unknown)} are no town map places (res/town_map/order.json)")
        place_schema = load_schema(TOWN_MAP / "place.schema.json")
        entries = b""
        count = 0
        for zone in order:
            if zone not in anchors:
                continue
            place = load(TOWN_MAP / (zone.removeprefix("ZONE_").lower() + ".json"), place_schema)
            kind = (KIND_BIG if place["type"] == 0 else KIND_SMALL) if place["fly"] else KIND_NONE
            flags = [0xFFFF if place[key] is None else value(place[key], zone) for key in ("arrival_flag", "shown_by")]
            x, y = anchors[zone]
            entries += struct.pack("<HHHHBBBB", value(zone, zone), value(FLY_ZONES.get(zone, zone), zone), *flags, x, y,
                                   kind, 0)
            count += 1
    except DataError as error:
        raise ArtError(str(error)) from None
    return struct.pack("<HH", count, 0) + entries


def analyse_pixels(piece, path, pixels, colors):
    """analyse() of a piece's pixels (palette indices) and colors; path names it in the messages."""
    width, height, max_tiles, max_palettes = piece[1:5]
    # The Map page's pieces: any split of the page's budget (map_total() checks them together)
    if piece[0] in MAP_PIECES:
        max_tiles = MAP_BUDGET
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


def pack_piece(piece, path=None, art_path=None):
    """A piece's bytes in the member, its tile count and its palette count."""
    return pack_analysed(packed(piece), analyse(piece, path, art_path))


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
    # The Map page's sprites, then its places with their anchors
    pieces += [pack_sprites(sprite)[0] for sprite in SPRITES]
    pieces.append(places_blob())
    # The Map page's background, after its places; its art, land and background within the page's budget together
    pieces += [pack_piece(piece)[0] for piece in FINAL_PIECES]
    map_total(strict=True)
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
                                                 "pocket_marks.png", "map_bg.png"):
            rules += "; colors 13-15 of each palette are the theme's, filled from the bezel's colors"
        if name.endswith("_art.png"):
            rules += "; colors 1 and 2 are the text's letters and shadow"
        if name in PARTY_PIECES:
            rules += f"; party_art.png and party_slot.png share Party's {PARTY_BUDGET} tiles"
        if name in MAP_PIECES:
            rules = rules.replace(f"At most {limit} different tiles", f"{limit} different tiles by default")
            rules += (f"; map_art.png, map_land.png and map_bg.png share the Map page's {MAP_BUDGET} tiles, in any "
                      "split")
        out.append({"name": f"cgear_{name[:-4]}", "title": f"C-Gear: {title}", "path": f"res/paperwhite2/cgear/{name}",
                    "tool": TOOL, "toolArgs": ["--piece", name[:-4]], "width": width, "height": height,
                    "description": about + (rules + "." if limit else "")})
    for name, width, height, palettes, title, about, _ in SPRITES:
        out.append({"name": f"cgear_{name[:-4]}", "title": f"C-Gear: {title}", "path": f"res/paperwhite2/cgear/{name}",
                    "tool": TOOL, "toolArgs": ["--piece", name[:-4]], "width": width, "height": height,
                    "description": about})
    return out


def check(png, piece_name, preview):
    sprite = next((s for s in SPRITES if s[0] == f"{piece_name}.png"), None)
    if sprite is not None:
        pixels, colors = analyse_sprites(sprite, png)
        if preview is not None:
            preview.write_bytes(write_indexed_png(sprite[1], sprite[2], bytes(pixels),
                                                  (list(read_indexed_png(png)[3]) + [(0, 0, 0)] * 16)[:16]))
        print(f"{sprite[4]}: {len(sprite[6])} sprites, {sprite[3]} palette{'s' if sprite[3] > 1 else ''}; it packs")
        return
    piece = next((p for p in ALL_PIECES if p[0] == f"{piece_name}.png"), None)
    if piece is None:
        raise ArtError(f"no piece {piece_name}")
    _, tiles, palettes = pack_piece(piece, png)
    if preview is not None:
        width, height, pixels, colors = read_indexed_png(png)
        preview.write_bytes(write_indexed_png(width, height, bytes(pixels),
                                              (list(colors) + [(0, 0, 0)] * 256)[:max(16, palettes * 16)]))
    if piece[0] in MAP_PIECES:
        print(f"{piece[5]}: {tiles} tiles ({piece[3]} by default), {palettes} of {piece[4]} palettes")
        print(map_total({piece[0]: png}, strict=True))
        print("it packs")
    else:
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


def map_counts(paths=None):
    """The Map page's art's, land's and background's tiles, from the PNGs in paths (file -> path) or else res/'s: the
    land and the background without the cells the art (the one in paths, if any) covers."""
    paths = dict(paths or {})
    art = paths.get(MAP_ART)
    return {piece[0]: pack_piece(piece, paths.get(piece[0]), art)[1] for piece in ALL_PIECES if piece[0] in MAP_PIECES}


def map_total(paths=None, strict=False, counts=None):
    """The Map page's art, land and background against their shared budget (MAP_BUDGET), each against its default
    share, as a line to print; strict raises an ArtError with it when they are over."""
    counts = counts or map_counts(paths)
    defaults = {piece[0]: piece[3] for piece in ALL_PIECES if piece[0] in MAP_PIECES}
    over = {name: f", over its default {defaults[name]}" if counts[name] > defaults[name] else "" for name in MAP_PIECES}
    shown = " + ".join(f"{counts[name]} ({name}{over[name]})" for name in MAP_PIECES)
    total = sum(counts.values())
    line = f"Map together: {shown} = {total} of {MAP_BUDGET} tiles"
    if total > MAP_BUDGET:
        line += (f"; {total - MAP_BUDGET} too many: the art, the land and the background share {MAP_BUDGET} (fewer "
                 "different tiles in any of them)")
        if strict:
            raise ArtError(line)
    elif any(counts[name] > defaults[name] for name in MAP_PIECES):
        line += f"; {MAP_BUDGET - total} left (a piece past its default share is fine while the total fits)"
    else:
        line += f"; {MAP_BUDGET - total} left"
    return line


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
            for piece in LATE_PIECES + FINAL_PIECES + FUTURE_PIECES:
                _, tiles, palettes = pack_piece(piece)
                limit = f"tiles ({piece[3]} by default)" if piece[0] in MAP_PIECES else f"of {piece[3]} tiles"
                print(f"{piece[0]}: {tiles} {limit}, {palettes} of {piece[4]} palettes"
                      + (" (no page yet: not packed)" if piece in FUTURE_PIECES else ""))
            print(map_total())
            for sprite in SPRITES:
                print(f"{sprite[0]}: {pack_sprites(sprite)[1]} sprites, {sprite[3]} palettes")
            print(f"map_anchors.json: {struct.unpack_from('<H', places_blob())[0]} places with an anchor")
    except (ArtError, ValueError) as error:
        sys.exit(f"cgear_pages.py: {error}")


if __name__ == "__main__":
    main()
