#!/usr/bin/env python3
"""The C-Gear's pages' art: packs res/paperwhite2/cgear/'s indexed PNGs into one member of the C-Gear's archive.

The C-Gear's touch screen has pages (Home, DexNav, Party, Pocket, Map; src/ov079/c_gear_sw.c, src/paperwhite2/ov082/,
ov084/ and ov085/). Each page's static art is one whole 256 by 192 picture (home_art.png, dexnav_art.png, party_art.png,
pocket_art.png, map_art.png) with its own tab lit, shown under the bezel, over the grid (the Map page over its vignette,
blended over its still bottom layer: its land mixed over its background, map_bottom()); Party's slot frame is a piece of
its own, party_slot.png, which the page puts at each slot with a Pokemon, blended over the grid, and Pocket's hexagons
are pocket_marks.png's (with its arrows); loading.png shows while the touch screen changes pages.
res/paperwhite2/cgear/README.md has the rules: the palette laid out in blocks of 16 colors (one block a tile, index 0 of
a block transparent), the theme slots 13-15 the game fills from the bezel's colors, the text's colors 1 (letters) and 2
(shadow), and each piece's budget of different tiles (Party's art and slot share one budget, PARTY_BUDGET; the Map
page's art, vignette and bottom layer share MAP_BUDGET, each with a default share that any split within it may
pass). Art for a page not built yet would be checked and listed but not packed (FUTURE_PIECES, empty now).
cgear_pictures.py's archive puts the member at PAGES_MEMBER (31), before the pictures. The editor's Graphics &
Palettes lists the pieces on its Sprite sheets page (`list`, `check`).

    cgear_pages.py member OUT     # the packed member, for checking
    cgear_pages.py tiles          # reads every piece and prints its tiles and palettes against its limits
    cgear_pages.py list           # the pieces as the editor's Sprite sheets page lists them (JSON)
    cgear_pages.py check PNG --piece NAME [--preview OUT]   # whether a PNG can be the piece (the editor's check)

After the PNGs' pieces come two the tool makes from the C-Gear's own graphics (cgear_pages_rings.py): Home's rings
and vignette merged into one layer, with the C-Gear on and off; then the pieces added after them (LATE_PIECES: the
Pocket page's art, the Map page's, Pocket's marks, the Map page's vignette), the Map page's sprites as OBJ frames
(SPRITES: map_marks.png with the round buttons of map_buttons.png, map_roamers.png) and its places (places_blob():
map_anchors.json with res/town_map/'s kinds, flags and fly), then the Map page's bottom layer (map_bottom():
map_land.png mixed over map_bg.png) and its routes' cells (cgear_routes.py's routes_blob(): the lines drawn in index 12
of map_art.png, which light up once visited), then the Party page's menu (FINAL_PIECES: party_menu.png) and last
the Party slot's selected looks (party_slot_looks_blob(): party_slot.png is four frames, the slot and its three
selected looks, the same shape recoloured; the slot's frame packs, and each look as the index each of its colours
takes, so that the theme's slots follow the bezel in every look), and Pocket's hexagons' looks the same way
(pocket_mark_looks_blob(): pocket_marks.png's rows after the first are the X focus's hover look and the tap look).

The berry page's art (berry_page.png, BERRY_PAGE_PIECE) is the last piece.

The member: "CGPG", the version (19: the berry page's art last; 18: Pocket's hexagons' looks last, pocket_marks.png 96 high, the meeting cells in
three versions; 17: the Party slot's looks last, party_slot.png's selected palette gone;
16: the Party page's menu 64 by 32 with no panel, its pressed button's palette second; 15: the Party page's menu last, party_slot.png's selected palette; 12:the Map page's routes after its bottom layer; 11: the Map page's vignette in the land's place, its bottom layer the land mixed over
the background, the round buttons' frames and palettes in the marks; 10: the Map page's background after its places;
9: the Map page's land, sprites and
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
from tools.paperwhite2 import cgear_pages_rings, cgear_routes, cgear_sprites  # noqa: E402
from tools.paperwhite2.roamers import visited_places  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "res" / "paperwhite2" / "cgear"
TOOL = "tools/paperwhite2/cgear_pages.py"
MAGIC = b"CGPG"
VERSION = 19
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
    ("party_slot.png", 104, 160, 65, 1, "Party slot",
     "A Party slot's frame (the slot is 104 by 40), put at each slot that has a Pokemon, under party_art.png and "
     "blended over the grid as the summary screen's panels are (the grid adds to them); the text, icons and HP bars "
     "over it stay solid. Four frames down, one palette: the slot (y 0-39), then its selected looks, the bright flash "
     "(y 40-79) and the two pulse states (y 80-119 and 120-159), each the slot's shape recoloured (every index of the "
     "slot one index in each look); a selected slot flashes to the bright look, then pulses between the other two."),
]
# The pieces after the merged rings, in the member's order (CGEAR_ART_POCKET on): the later pages' pictures in the
# pages' order (CGearArt_GetPagePiece), then Pocket's marks
LATE_PIECES = [
    ("pocket_art.png", 256, 192, 206, 2, "Pocket art",
     "The Pocket page (the bag's Free Space), Pocket's tab lit, under the bezel: the bars; the hexagons "
     "(pocket_marks.png) and then the grid show where it is transparent. At most 2 palettes: the X focus's "
     "highlights take the two rows after them. The pockets' bar (y 144-167) draws its six icons in colours 5 (the "
     "icon), 6 (its details) and 9 (its edge) over the bar's grey 8, each icon within its own cells (columns 5-7, "
     "9-10, 13-14, 17-18, 21-22 and 24-25 of the bar's three rows), which hold nothing else but the bar's lines 2 "
     "and 7: "
     "the focus's highlight recolours those cells (the icon the theme's darkest, the grey its brightest)."),
    ("map_art.png", 256, 192, 296, 3, "Map art",
     "The Map page, Map's tab lit, under the bezel: the routes and circles; the land (map_land.png) and the "
     "background (map_bg.png) show where it is transparent. The routes' lines in index 12 of the first palette and "
     "nothing else there (the same colour as the circles' 6 if they should look alike): a visited route's line shows "
     "in the theme's highlight (cgear_routes.py). At most 3 palettes: the highlight's copy takes the row after them."),
    ("pocket_marks.png", 120, 96, 88, 1, "Pocket marks",
     "The Pocket page's pieces: the wide hexagon of an item with a count (64 by 32 at 0, 0) and the short one of a key "
     "item, TM or HM (40 by 32 at 64, 0), placed edge to edge (draw the spacing inside them) and blended over the "
     "grid; the arrows (8 by 16 at 104, 0 and 112, 0), solid. Below them the two hexagons' looks, each the same shape "
     "recoloured (every index of the hexagons one index in each look): the X focus's hover look (y 32-63), which the "
     "highlighted item's hexagon fades to and back, and the tap look (y 64-95), shown while an item is pressed; x "
     "104-119 of those rows clear. The tool adds the hexagons' copies 4 pixels right (for rows centred between the 8 "
     "pixel grid's columns), which count in the tiles."),
    ("map_vignette.png", 256, 192, 140, 4, "Map vignette",
     "The Map page's vignette (Home's rings and dark corners, cgear_templates.py map-vignette), under map_art.png and "
     "blended over the bottom layer (the land over the background) at 8/16 each, so it darkens the corners and shows "
     "the rings through the land. Every pixel drawn (index 0 shows the bottom layer unblended); 13-15 are the theme's. "
     "The cells map_art.png covers with opaque pixels (its bars) are left out when it packs, so they cost no tiles."),
]
# The Map page's bottom layer after its places (CGEAR_ART_MAP_BG): the land (map_land.png) over the background
# (map_bg.png), which the build mixes into one picture of one palette (map_bottom()), in place of the other pages' grid
# and still. Its entry is the packed piece's; the two PNGs are checked as MAP_SOURCE_PIECES
MAP_BOTTOM = "map_bottom"
MAP_BOTTOM_PIECE = (MAP_BOTTOM, 256, 192, 144, 1, "Map bottom layer",
                    "The land over the background, mixed by the build")
# The pieces after the Map's routes (CGEAR_ART_PARTY_MENU): the Party page's menu (paperwhite2_cgear_party.c)
PARTY_MENU = "party_menu.png"
FINAL_PIECES = [
    (PARTY_MENU, 64, 32, 32, 2, "Party menu",
     "The Party page's menu, which a touched Pokemon opens: its button (64 by 16 at 0, 0; pressed at 0, 16, which may "
     "use the second palette, indices 16-31), the small font's label centred on it in colours 1 (letters) and 3 "
     "(shadow) of each palette, which the game fills with the page text's white and shadow (keep 1 and 3 out of the "
     "art), the buttons edge to edge in one column over the other column's slots (draw the spacing inside the "
     "button), with no panel round them: clear pixels show the page."),
]
# party_menu.png's label slots in each palette (MENU_LABEL_LETTER and _SHADOW in paperwhite2_cgear_party.c): the game
# fills them with the page text's colours, so the art leaves them out
PARTY_MENU_LABEL_SLOTS = (1, 3)
# party_slot.png: the slot's frame and its selected looks down the sheet (the bright flash, the two pulse states), each
# PARTY_SLOT_HEIGHT high (CGEAR_PARTY_SLOT_LOOKS in include/paperwhite2/cgear_bars.h)
PARTY_SLOT = "party_slot.png"
PARTY_SLOT_HEIGHT = 40
PARTY_SLOT_LOOK_NAMES = ("the bright flash", "the first pulse state", "the second pulse state")
# The Map page's land and background as the user draws them: not packed themselves, but mixed into its bottom layer
# (map_bottom()); their tile limits are the Map's shared budget's, which the bottom layer counts against
MAP_SOURCE_PIECES = [
    ("map_land.png", 256, 192, 0, 4, "Map land",
     "The Map page's land and sea, under map_art.png and the vignette: the build mixes it over map_bg.png (14/16 of "
     "the land plus 4/16 of the background, as the DS blends) into the page's bottom layer, one palette of at most 12 "
     "colours; index 0 shows the background unmixed. No theme colours (13-15): the mix is fixed when it builds."),
    ("map_bg.png", 256, 192, 0, 1, "Map background",
     "The Map page's background (the scanlines), under map_land.png, which the build mixes over it into the page's "
     "bottom layer (still, in place of the other pages' grid): one palette, every pixel drawn (index 0 is the "
     "backdrop's colour), no theme colours (13-15)."),
]
# The Map page's sprites, packed as OBJ frames of 32 by 32 (each sprite at its frame's top left, in the order given),
# not as BG cells: file, width, height, palettes, title, what it is, and each sprite's (x, y, width, height). The
# page (src/paperwhite2/ov082/paperwhite2_cgear_map.c, MAP_FRAME_*) shows them by their frames. map_marks.png has the
# art's one palette (the theme in 13-15). map_roamers.png (the user's roamers.png) has a shape for each roamer in cells
# of 16 by 16 or 8 by 8 (ROAMER_ICONS, roamer_layout()), drawn in index 1, and the roamers' colours in its palette's 2-7:
# the tool makes a frame for each roamer (its shape's cell, centred on the frame's (7, 7)) and a palette for each, the
# PNG's with the roamer's colour in index 1
SPRITES = [
    ("map_marks.png", 128, 48, 1, "Map marks",
     "The Map page's sprites, one palette (13-15 the theme's): the player marker (16 by 24 at 64, 0), its pixel "
     "(7, 23) on the place; the visited fills, a big circle's (16 by 16 at 80, 0) and a small one's (8 by 8 at 96, "
     "0), their pixels (7, 7) and (3, 3) on the place's middle; a minor place's visited marker (8 by 8 at 96, 8), "
     "its pixel (3, 3) on the place's middle. The rest is unused: the old Fly button's places (0, 0) and (32, 0), "
     "x 104-127 and rows 24-47. The round Fly button is Home's circle with map_buttons.png's icon. A sheet 24 high "
     "(the first layout) is taken.",
     ["fly", (64, 0, 16, 24), (80, 0, 16, 16), (96, 0, 8, 8), (96, 8, 8, 8)]),
    ("map_roamers.png", 144, 16, 8, "Map roamers",
     "The roamers' icons on the Map page: one cell for each trio, left to right the birds' (Articuno, Zapdos, "
     "Moltres), the beasts' (Raikou, Entei, Suicune) and the forces of nature's (Tornadus, Thundurus, Landorus): "
     "8 by 8 cells in a sheet 8 high (24 wide, the game's) or 16 by 16 in one 16 high (48 wide); a cell for each "
     "roamer is still taken (ROAMER_ICONS names the cell of each: 72, 64, 144 or 128 wide). Each shape is drawn in "
     "index 1 (0 clear) and centred in its cell; the palette's 2-7 are the roamers' colours: 2 Zapdos and Raikou, 3 "
     "Moltres and Entei, 4 Articuno and Suicune, 5 Tornadus, 6 Thundurus, 7 Landorus; 8-15 are outlines and shading "
     "every roamer shares. Each roamer shows its trio's cell in its colour, the cell's middle on its route. The "
     "user's roamers.png (64 by 32: the old 16 by 16 silhouettes in the top row, the trio's 8 by 8 shapes at y 16-23, "
     "x 0-7, 8-15 and 16-23) is taken as it is, and the editor's import cuts it to the 24 by 8 sheet; without the 8 "
     "by 8 shapes the sheet gives the old silhouettes.",
     []),
]
# map_roamers.png's colour of each roamer, in roamers.json's order (Articuno, Zapdos, Moltres, Raikou, Entei, Suicune,
# Tornadus, Thundurus): the palette index whose colour its silhouette's index 1 takes. Landorus's is 7, for when it
# roams. Every other index the silhouettes use (8-15 for outlines or shading) is shared, the same on every roamer
ROAMERS_PNG = "map_roamers.png"
# A sprite sheet's older, shorter layouts that are still taken: map_marks.png was 128 by 24 before the user added rows
# 24-47 (MAP_MARKS_RESERVED), which such a sheet has empty
SPRITE_OLD_HEIGHTS = {"map_marks.png": (24,)}
# The Map page's round side button, as Home's (cgear_sprites.py's BUTTONS): Home's 32 by 32 circle with the Fly icon,
# 16 by 16, from map_buttons.png (in Home's buttons' palette row 0), packed as map_marks.png's first frame; its colours
# are four palettes after the marks' (the boy's buttons' rows 0 and 1 of 14.pal, normal and pressed, then the girl's of
# 15.pal), with any colour in 13-15 moved to a free entry, since the page fills 13-15 of every palette with the theme.
# The page (paperwhite2_cgear_map.c, BUTTON_*) puts its middle at Home's Trainer Card's (19, 70). (A Local/Regional
# toggle was planned beside it until 2026-12-04, when the user dropped the Local mode: design/cgear.md)
MAP_BUTTONS = "map_buttons.png"
MAP_BUTTON_ICONS = {"fly": (0, 0)}
MAP_BUTTON_ICON = 16
MAP_BUTTON_CENTRES = {"fly": (19, 70)}
# The cell of Home's Trainer Card button, whose second object is the circle all the side buttons share
HOME_BUTTON_CELL = 69
# The roamers' icons: each roamer by its name in roamers.json, its colour (the palette index of map_roamers.png that
# its shape's index 1 takes) and its shape (the cell of map_roamers.png it shows: several roamers may share one).
# Landorus's is for when it roams. Every other index a shape uses (8-15 for outlines or shading) is shared, the same on
# every roamer
# (the user's 8 by 8 shapes: a cell for each trio, 0 the birds', 1 the beasts' and 2 the forces of nature's)
ROAMER_ICONS = {
    "articuno": (4, 0), "zapdos": (2, 0), "moltres": (3, 0), "raikou": (2, 1), "entei": (3, 1), "suicune": (4, 1),
    "tornadus": (5, 2), "thundurus": (6, 2), "landorus": (7, 2),
}
ROAMER_COLOURS = sorted({colour for colour, _ in ROAMER_ICONS.values()})
ROAMER_SILHOUETTE = 1
# map_roamers.png's cells: 16 by 16 in a sheet 16 high, 8 by 8 in one 8 high, at most one a roamer of ROAMER_ICONS; a
# smaller cell is put in its frame so that its middle is where a 16 by 16 one's is (the page puts the frame's (7, 7)
# on the route)
ROAMER_CELL_SIZES = (16, 8)
ROAMER_CELLS_MAX = len(ROAMER_ICONS)
# The old sheet, 64 by 32: three 16 by 16 silhouettes at y 0, each roamer its group's (roamers.json's groups' order)
ROAMER_OLD_SIZE = (64, 32)
# The user's roamers.png since 2026-12-04 is that sheet with three 8 by 8 shapes added in its second row, at y 16-23,
# the bird at x 0-7, the beast at 8-15 and the force of nature at 16-23: when any of them has a pixel, the sheet gives
# the trio's cells in place of the old silhouettes, 8 by 8 (a sheet 24 by 8 cut from them is the same)
ROAMER_TRIO_ROW = (16, 8, 3)
ROAMERS_JSON = ROOT / "res" / "paperwhite2" / "roamers" / "roamers.json"


def roamers():
    """roamers.json's roamers: [(name, group index)], in its order (the page's ROAMER_* IDs)."""
    data = json.loads(ROAMERS_JSON.read_text())
    return [(roamer["name"], data["groups"].index(roamer["group"])) for roamer in data["roamers"]]


def roamer_trio(width, height, pixels):
    """Whether a sheet of the old size (64 by 32) has the trio's 8 by 8 shapes in its second row (ROAMER_TRIO_ROW)."""
    if (width, height) != ROAMER_OLD_SIZE or pixels is None:
        return False
    top, size, count = ROAMER_TRIO_ROW
    return any(pixels[y * width + x] % 16 for y in range(top, top + size) for x in range(size * count))


def roamer_layout(width, height, pixels=None):
    """map_roamers.png's layout by its size: (cell size, cell count, each roamer's cell in roamers.json's order); an
    ArtError if the size isn't one. For the old size, its pixels say whether the trio's 8 by 8 shapes are there."""
    listed = roamers()
    unknown = [name for name, _ in listed if name not in ROAMER_ICONS]
    if unknown:
        raise ArtError(f"roamers.json: {', '.join(unknown)} have no icon (cgear_pages.py's ROAMER_ICONS)")
    if (width, height) == ROAMER_OLD_SIZE:
        if roamer_trio(width, height, pixels):
            return ROAMER_TRIO_ROW[1], ROAMER_TRIO_ROW[2], [ROAMER_ICONS[name][1] for name, _ in listed]
        return 16, 3, [group for _, group in listed]
    shapes = [ROAMER_ICONS[name][1] for name, _ in listed]
    needed = max(shapes) + 1
    if height not in ROAMER_CELL_SIZES or width % height or not needed <= width // height <= ROAMER_CELLS_MAX:
        sizes = " or ".join(f"{size * needed}" + (f" to {size * ROAMER_CELLS_MAX}" if needed < ROAMER_CELLS_MAX else "")
                            + f" by {size}" for size in ROAMER_CELL_SIZES)
        raise ArtError(f"map_roamers.png: must be {sizes} (a cell for each roamer, 16 by 16 or 8 by 8), or the old "
                       f"{ROAMER_OLD_SIZE[0]} by {ROAMER_OLD_SIZE[1]}; not {width} by {height}")
    return height, width // height, shapes


def roamer_sizes():
    """Every size map_roamers.png can be, as roamer_layout() takes them: [(width, height)], the old size last."""
    shapes = [ROAMER_ICONS[name][1] for name, _ in roamers() if name in ROAMER_ICONS]
    needed = max(shapes) + 1 if shapes else 1
    return [(size * cells, size) for size in ROAMER_CELL_SIZES for cells in range(needed, ROAMER_CELLS_MAX + 1)] + \
        [ROAMER_OLD_SIZE]


def roamer_rects(width, height, pixels=None):
    """Each roamer's frame's source in map_roamers.png, in roamers.json's order: (left, top, width, height, offset), the
    offset where its cell goes in the frame (both ways) so that the cell's middle is a 16 by 16 cell's."""
    size, _, shapes = roamer_layout(width, height, pixels)
    offset = (16 - size) // 2
    top = ROAMER_TRIO_ROW[0] if roamer_trio(width, height, pixels) else 0
    return [(shape * size, top, size, size, offset) for shape in shapes]
MAP_ART = "map_art.png"
MAP_LAND = "map_land.png"
MAP_BG = "map_bg.png"
MAP_VIGNETTE = "map_vignette.png"
# The Map page's art, vignette and bottom layer (the land over the background) share the characters the page has after
# the bezel's 40 and before the page change's (CGEAR_MAP_TILES_MAX in include/paperwhite2/cgear_bars.h: 620 - 40):
# each piece's limit in its entry (296, 140, 144) is a default share, and any split passes whose total fits; the page
# takes its characters by the sizes
MAP_PIECES = (MAP_ART, MAP_VIGNETTE, MAP_BOTTOM)
MAP_SOURCES = (MAP_LAND, MAP_BG)
MAP_BUDGET = 580
# The land over the background in the bottom layer: MAP_LAND_MIX sixteenths of the land plus those of the background,
# each channel in 5 bits and rounded down as the DS blends (the page showed them so, blended, until 2026-12-03, when the
# vignette took the blend: map_current.png); a transparent land pixel shows the background, a background's index 0 the
# backdrop's colour
MAP_LAND_MIX = (14, 4)
BACKDROP = (16, 16, 16)
# The bottom layer's colours: 1-12 of its one palette (0 is the backdrop, 13-15 the theme's, which the page fills)
MAP_BOTTOM_COLOURS = 12
# The Map page's anchors (map_anchors.json, by zone) and the town map's places (res/town_map/, in order.json's order)
ANCHORS = ART / "map_anchors.json"
TOWN_MAP = ROOT / "res" / "town_map"
# A place's kind of visited mark: none (the routes), a big circle's fill (the towns and cities), a small one's (the other
# places the player can fly to) or a minor place's marker (every other place: the dungeons, forests, Anville Town and
# the places a flag shows, none of which has an arrival flag, so the roamers' save's visitedPlaces says whether the
# player has been there: roamers.py's visited_places()); CGEAR_MAP_KIND_* in include/paperwhite2/cgear_pages.h
KIND_NONE, KIND_BIG, KIND_SMALL, KIND_MINOR = 0, 1, 2, 3
# Join Avenue is flown to from Route 4, as the town map flies (townmap.c)
FLY_ZONES = {"ZONE_JOIN_AVENUE": "ZONE_ROUTE_4"}
# Pocket's marks as packed: the user's 120 by 32, then the hexagons' copies 4 pixels right, for the rows whose centred
# left edge is 4 pixels off the 8 pixel grid (a BG cell is on it): the wide one in 9 cells (72 pixels), the short one in
# 6 (48), each with clear pixels in its first cell's left half and its last cell's right half; then the cells where two
# such copies meet in a row, the first one's last 4 columns beside the second one's first 4: wide then wide, wide then
# short, short then wide, short then short. The page (src/paperwhite2/ov084/paperwhite2_cgear_pocket.c, MARK_*_X) puts
# a row's copies in order and the meeting cells over the shared columns
#
# Each meeting cell is packed three times (POCKET_JOIN_VERSIONS): as drawn, with the first hexagon's half in spare
# indices (for the second one lit), and with the second's half in them (for the first one lit). A lit hexagon's cells
# take a palette row of their own with its look's colours, and its spare indices the normal colours of the indices
# they stand for (CGearPocketMarkLooks' spare), so a meeting cell shows the lit hexagon's half lit and its neighbour's
# half as it is. A pixel whose index a look colours differently from that index's other pixels gets an index of its
# own (an alias, whose normal colour the game copies from the index drawn)
POCKET_MARKS = "pocket_marks.png"
POCKET_HEXAGONS = ((0, 64), (64, 40))
POCKET_SHIFT = 4
POCKET_JOIN_VERSIONS = 3
POCKET_MARKS_WIDTH = 120 + (64 + 8) + (40 + 8) + 4 * 8 * POCKET_JOIN_VERSIONS
# pocket_marks.png's rows: the pieces, then the hexagons' looks (CGEAR_POCKET_LOOK_* in include/paperwhite2/cgear_bars.h)
POCKET_MARKS_HEIGHT = 32
POCKET_HEXAGONS_WIDTH = 104
POCKET_MARK_LOOK_NAMES = ("the hover look", "the tap look")


# Pocket's bar of the pockets (pocket_art.png): its cell rows, each icon's cell columns (sPocketIconCells in
# src/paperwhite2/ov084/paperwhite2_cgear_pocket.c) and the colours the X focus's highlight recolours there (the icon's
# 5, 6 and 9); any other colour may share the cells and keeps its own (the highlight's row is a copy of the bar's with
# only those three changed); the bar's slanted ends are outside the columns checked
POCKET_ART = "pocket_art.png"
POCKET_BAR_ROWS = (18, 21)
POCKET_ICON_CELLS = ((5, 3), (9, 2), (13, 2), (17, 2), (21, 2), (24, 2))
POCKET_ICON_COLOURS = {5, 6, 9}
POCKET_BAR_COLUMNS = (5, 27)


def pocket_bar_check(pixels, name, width=256):
    """Raises an ArtError where a pocket icon's colour (POCKET_ICON_COLOURS) is outside the icons' cells
    (POCKET_ICON_CELLS): the X focus's highlight recolours those colours only in the icons' cells."""
    icon_columns = {column for first, count in POCKET_ICON_CELLS for column in range(first, first + count)}
    for y in range(POCKET_BAR_ROWS[0] * 8, POCKET_BAR_ROWS[1] * 8):
        for x in range(POCKET_BAR_COLUMNS[0] * 8, POCKET_BAR_COLUMNS[1] * 8):
            v = pixels[y * width + x] % 16
            if x // 8 not in icon_columns and v in POCKET_ICON_COLOURS:
                raise ArtError(f"{name}: an icon's colour {v} at ({x}, {y}) outside the pocket icons' cells (columns "
                               "5-7, 9-10, 13-14, 17-18, 21-22 and 24-25 of the bar's rows 18-20)")


def pocket_marks_packed(pixels, colors, width=120, name=POCKET_MARKS):
    """Pocket's marks' pixels and colours as packed: the pieces' row (its hexagons' indices split where a look gives
    one two colours, pocket_mark_looks()) with the shifted hexagons and their meeting cells (each in its
    POCKET_JOIN_VERSIONS) added at the right (POCKET_MARKS); an ArtError where the looks' rows break a rule."""
    looks = pocket_mark_looks(pixels, width, name)
    spare = looks["spare"]
    colors = list(colors) + [(0, 0, 0)] * 16
    for index, alias in enumerate(looks["alias"]):
        if alias:
            colors[index] = colors[alias]
    rows = []
    for y in range(POCKET_MARKS_HEIGHT):
        row = list(looks["normal"][y * width:(y + 1) * width])
        for left, size in POCKET_HEXAGONS:
            row += [0] * POCKET_SHIFT + row[left:left + size] + [0] * (8 - POCKET_SHIFT)
        joins = []
        for first_left, first_size in POCKET_HEXAGONS:
            for second_left, _ in POCKET_HEXAGONS:
                joins.append((row[first_left + first_size - (8 - POCKET_SHIFT):first_left + first_size],
                              row[second_left:second_left + POCKET_SHIFT]))
        for first, second in joins:
            row += first + second
        for first, second in joins:
            row += [spare[v] for v in first] + second
        for first, second in joins:
            row += first + [spare[v] for v in second]
        rows += row
    return rows, colors


def pocket_mark_looks(pixels, width=120, name=POCKET_MARKS):
    """pocket_marks.png's looks (its rows after the first, CGearPocketMarkLooks), or an ArtError where a look isn't the
    hexagons' shape, draws beside them or the spare indices run out. A dict: "looks", for each look the index of its
    colour at each of the hexagons' indices (16 a look); "alias", the indices the tool gives the hexagons' pixels whose
    index a look shows in another colour than at its other pixels (each the index whose normal colour it shows, 0 for
    none); "spare", the index that stands for each of the hexagons' indices in a meeting cell's other half (0 for
    none); "normal", the first row's pixels with those indices. Spare and split indices are ones the sheet doesn't use,
    no theme slot."""
    size = width * POCKET_MARKS_HEIGHT
    normal = list(pixels[:size])
    frames = []
    for look, title in enumerate(POCKET_MARK_LOOK_NAMES, 1):
        frame = pixels[look * size:(look + 1) * size]
        top = look * POCKET_MARKS_HEIGHT
        for i, (a, b) in enumerate(zip(normal, frame)):
            x, y = i % width, top + i // width
            if b >= 16:
                raise ArtError(f"{name}: {title} (y {top}-{top + POCKET_MARKS_HEIGHT - 1}) uses index {b} at ({x}, "
                               f"{y}); the marks have one palette (indices 0-15)")
            if x >= POCKET_HEXAGONS_WIDTH:
                if b != 0:
                    raise ArtError(f"{name}: {title} draws at ({x}, {y}); x {POCKET_HEXAGONS_WIDTH}-{width - 1} of "
                                   "the looks' rows must be clear (the arrows have no looks)")
            elif (a == 0) != (b == 0):
                raise ArtError(f"{name}: {title} (y {top}-{top + POCKET_MARKS_HEIGHT - 1}) isn't the hexagons' shape: "
                               f"({x}, {y}) is {'clear' if b == 0 else 'drawn'} there and "
                               f"{'clear' if a == 0 else 'drawn'} in the first row (y {i // width}); each look must "
                               "be the hexagons recoloured")
        frames.append(frame)
    free = [v for v in range(1, 16) if v not in set(pixels) and v not in THEME_SLOTS]

    def take(why):
        if not free:
            raise ArtError(f"{name}: no unused index left for {why}; the game needs one (of 1-12, unused in the "
                           "sheet) for each of the hexagons' colours in the cells where two hexagons meet, and for "
                           "each pixel whose index a look shows in another colour than elsewhere: use fewer colours")
        return free.pop(0)

    # Each of the hexagons' indices as its pixels most often look; the others' pixels get an index of their own
    kinds = {}
    for i, a in enumerate(normal):
        if a and i % width < POCKET_HEXAGONS_WIDTH:
            kind = (a,) + tuple(frame[i] for frame in frames)
            kinds.setdefault(a, {}).setdefault(kind, []).append(i)
    looks = [list(range(16)) for _ in frames]
    alias = [0] * 16
    for a, found in sorted(kinds.items()):
        ordered = sorted(found.items(), key=lambda item: -len(item[1]))
        for n, (kind, places) in enumerate(ordered):
            index = a
            if n:
                x, y = places[0] % width, places[0] // width
                index = take(f"index {a} at ({x}, {y}), which a look colours differently from its other pixels")
                alias[index] = a
                for i in places:
                    normal[i] = index
            for look, value in enumerate(kind[1:]):
                looks[look][index] = value
    # The indices in the meeting cells' halves: each hexagon's first and last POCKET_SHIFT columns
    columns = {left + x for left, size in POCKET_HEXAGONS for x in [*range(POCKET_SHIFT),
                                                                     *range(size - POCKET_SHIFT, size)]}
    spare = [0] * 16
    for v in sorted({normal[y * width + x] for y in range(POCKET_MARKS_HEIGHT) for x in columns} - {0}):
        spare[v] = take(f"the meeting cells' index {v}")
    return {"looks": looks, "alias": alias, "spare": spare, "normal": normal}


def pocket_mark_looks_blob(path=None):
    """Pocket's hexagons' looks (CGearPocketMarkLooks): 16 indices a look, then the 16 spare indices and the 16
    aliases, after the Party slot's looks."""
    path = Path(path or ART / POCKET_MARKS)
    width, _, pixels, _ = read_indexed_png(path)
    looks = pocket_mark_looks(pixels, width, path.name)
    return bytes(v for look in looks["looks"] for v in look) + bytes(looks["spare"]) + bytes(looks["alias"])


def packed(piece):
    """The piece as packed: Pocket's marks wider and their first row (pocket_marks_packed()), Party's slot its first
    frame, the others as drawn."""
    if piece[0] == PARTY_SLOT:
        return (piece[0], piece[1], PARTY_SLOT_HEIGHT) + piece[3:]
    if piece[0] == POCKET_MARKS:
        return (piece[0], POCKET_MARKS_WIDTH, POCKET_MARKS_HEIGHT) + piece[3:]
    return piece


def party_slot_looks(pixels, width=104, name=PARTY_SLOT):
    """party_slot.png's selected looks (its frames after the first): for each, the index of the look's colour at each
    of the slot's indices (16 a look), or an ArtError where a look isn't the slot's shape recoloured."""
    size = width * PARTY_SLOT_HEIGHT
    slot = pixels[:size]
    looks = []
    for look, title in enumerate(PARTY_SLOT_LOOK_NAMES, 1):
        frame = pixels[look * size:(look + 1) * size]
        top = look * PARTY_SLOT_HEIGHT
        index = list(range(16))
        seen = {}
        for i, (a, b) in enumerate(zip(slot, frame)):
            x, y = i % width, top + i // width
            if b >= 16:
                raise ArtError(f"{name}: {title} (y {top}-{top + PARTY_SLOT_HEIGHT - 1}) uses index {b} at ({x}, {y}); "
                               "the slot has one palette (indices 0-15)")
            if (a == 0) != (b == 0):
                raise ArtError(f"{name}: {title} (y {top}-{top + PARTY_SLOT_HEIGHT - 1}) isn't the slot's shape: "
                               f"({x}, {y}) is {'clear' if b == 0 else 'drawn'} there and "
                               f"{'clear' if a == 0 else 'drawn'} in the slot (y {i // width}); each look must be the "
                               "slot recoloured")
            if a in seen and seen[a][0] != b:
                raise ArtError(f"{name}: {title} gives the slot's index {a} two colours, {seen[a][0]} at "
                               f"{seen[a][1]} and {b} at ({x}, {y}); each of the slot's colours must be one colour in "
                               "each look (use another index in the slot where they should differ)")
            seen.setdefault(a, (b, (x, y)))
            index[a] = b
        looks.append(index)
    return looks


def party_slot_looks_blob(path=None):
    """The Party slot's looks (CGearPartySlotLooks): 16 indices a look, after the menu."""
    path = Path(path or ART / PARTY_SLOT)
    width, _, pixels, _ = read_indexed_png(path)
    return bytes(v for look in party_slot_looks(pixels, width, path.name) for v in look)
# Art for pages not built yet: checked against the rules and listed for the editor, not packed
FUTURE_PIECES = []
# The berry page's art, last (CGEAR_ART_BERRY_PAGE, after Pocket's hexagons' looks): the user's frame for the berry
# page's text (src/paperwhite2/ov082/paperwhite2_cgear_berry_page.c), over the loading screen's grid in the middle of
# the screen (BERRY_CANVAS); clear by default. Each of its cells is drawn over the grid's tile (loading.png's commonest
# in the middle) into a character of the characters the page shown lends, which the chart and the berry's text share:
# BERRY_PAGE_BUDGET different cells at most (as drawn over the grid: flips aren't the same tile). Its palettes are
# shown in BG rows 1 and 2, with 1 and 2 the text's letters and shadow and the grid's indices (3 and 4 in loading.png)
# the loading screen's, so that its cells show the grid under it and the text over it
BERRY_PAGE = "berry_page.png"
BERRY_PAGE_BUDGET = 96
BERRY_PAGE_PIECE = (
    BERRY_PAGE, 256, 192, BERRY_PAGE_BUDGET, 2, "Berry page art",
    "The berry page's frame (the touch screen while the interaction menu's berry list is open): drawn over the "
    "loading screen's grid in the middle (x 16-239, y 32-167, clear everywhere else) and under the berry's name, "
    "count, likes, description and chart's labels; clear over the chart (x 136-215, y 48-119). The text's boxes: the "
    "name x 24-135, y 38-53 (the field's font); the count y 56-69; Likes and Dislikes x 24-135, y 84-109; the "
    "description x 24-231, y 132-163; the labels round the chart x 108-239, y 38-125. Colours 1 and 2 of each "
    "palette are the text's and 3 and 4 the grid's (the loading screen's, whatever the file has), 5-12 yours, 13-15 "
    "the theme's.")
# The middle of the screen the art may draw in (the berry page's canvas, CANVAS_* in paperwhite2_cgear_berry_page.c),
# and the chart's cells in it (its CHART_CELL_*), which it must leave clear: x, y, width, height
BERRY_CANVAS = (16, 32, 224, 136)
BERRY_CHART = (136, 48, 80, 72)
# The indices the game fills in its palettes from the loading screen's: the text's letters and shadow, the grid's
BERRY_PAGE_LOADING_SLOTS = (1, 2, 3, 4)
ALL_PIECES = PIECES + LATE_PIECES + FINAL_PIECES + MAP_SOURCE_PIECES + FUTURE_PIECES + [BERRY_PAGE_PIECE]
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
    page's vignette leaves out the cells map_art.png (art_path, else res/'s) covers; its land and background are
    checked as drawn (their bottom layer, map_bottom(), is what packs)."""
    name, width, height = piece[:3]
    path = Path(path or ART / name)
    try:
        png_width, png_height, pixels, colors = read_indexed_png(path)
    except ValueError:
        raise ArtError(f"{path.name}: must be an indexed PNG") from None
    if (png_width, png_height) != (width, height):
        raise ArtError(f"{path.name}: must be {width} by {height}, not {png_width} by {png_height}")
    if name == POCKET_MARKS:
        pixels, colors = pocket_marks_packed(pixels, colors, width, path.name)
    if name == POCKET_ART:
        pocket_bar_check(pixels, path.name, width)
    if name == MAP_VIGNETTE:
        pixels = map_land_packed(pixels, art_path)
    if name == PARTY_SLOT:
        party_slot_looks(pixels, width, path.name)
        pixels = pixels[:width * PARTY_SLOT_HEIGHT]
    if name == PARTY_MENU:
        for i, v in enumerate(pixels):
            if v % 16 in PARTY_MENU_LABEL_SLOTS:
                raise ArtError(f"{path.name}: index {v} at ({i % width}, {i // width}); colours "
                               f"{' and '.join(str(v) for v in PARTY_MENU_LABEL_SLOTS)} of each palette are the "
                               "label's letters and shadow (the game fills them): draw the button in others")
    if name in MAP_SOURCES:
        theme_pixels(path, pixels)
    if name == BERRY_PAGE:
        berry_page_check(pixels, path.name)
    return analyse_pixels(packed(piece), path, pixels, colors)


def berry_grid_tile():
    """The loading screen's grid tile as the berry page has it: loading.png's commonest cell in the berry page's
    middle (the game's majority vote, CGearBerryPage_InitScreens), as 64 indices."""
    width, _, pixels, _ = read_indexed_png(ART / "loading.png")
    x0, y0, w, h = BERRY_CANVAS
    counts = {}
    for ty in range(y0 // 8, (y0 + h) // 8):
        for tx in range(x0 // 8, (x0 + w) // 8):
            tile = tuple(pixels[(ty * 8 + y) * width + tx * 8 + x] % 16 for y in range(8) for x in range(8))
            counts[tile] = counts.get(tile, 0) + 1
    return max(counts, key=counts.get)


def berry_page_cells(pixels, width=256):
    """The berry page art's cells as the game draws them, over the grid's tile: each different one (the cells it draws
    nothing in are the grid's own)."""
    grid = berry_grid_tile()
    x0, y0, w, h = BERRY_CANVAS
    cells = {}
    for ty in range(y0 // 8, (y0 + h) // 8):
        for tx in range(x0 // 8, (x0 + w) // 8):
            art = [pixels[(ty * 8 + y) * width + tx * 8 + x] % 16 for y in range(8) for x in range(8)]
            if any(art):
                tile = tuple(a or g for a, g in zip(art, grid))
                cells.setdefault(tile, (tx * 8, ty * 8))
    return cells


def berry_page_check(pixels, name, width=256):
    """The berry page art's rules: clear outside the middle and over the chart, and its cells over the grid within the
    budget."""
    x0, y0, w, h = BERRY_CANVAS
    cx, cy, cw, ch = BERRY_CHART
    outside = [(i % width, i // width) for i, v in enumerate(pixels) if v % 16 and not (
        x0 <= i % width < x0 + w and y0 <= i // width < y0 + h)]
    if outside:
        raise ArtError(f"{name}: {len(outside)} opaque pixels outside the berry page's middle (x {x0}-{x0 + w - 1}, y "
                       f"{y0}-{y0 + h - 1}), the first at {outside[0]}: the bars and the bezel are there; keep it clear")
    chart = [(x, y) for y in range(cy, cy + ch) for x in range(cx, cx + cw) if pixels[y * width + x] % 16]
    if chart:
        raise ArtError(f"{name}: {len(chart)} opaque pixels over the chart (x {cx}-{cx + cw - 1}, y {cy}-{cy + ch - 1}), "
                       f"the first at {chart[0]}: the chart's cells have its own colours; keep it clear")
    cells = berry_page_cells(pixels, width)
    if len(cells) > BERRY_PAGE_BUDGET:
        extra = list(cells.values())[BERRY_PAGE_BUDGET:]
        shown = ", ".join(str(c) for c in extra[:12]) + (f" and {len(extra) - 12} more" if len(extra) > 12 else "")
        raise ArtError(f"{name}: {len(cells)} different cells drawn over the grid, {BERRY_PAGE_BUDGET} at most (a cell "
                       f"and its flips are different here: the grid under them isn't flipped); the cells past the "
                       f"budget, reading across from the top left, first appear at {shown}")


def map_land_packed(pixels, art_path=None):
    """The Map page's vignette (or bottom layer) without the cells that map_art.png (above it) covers with opaque
    pixels: they never show."""
    width, height, art, _ = read_indexed_png(Path(art_path or ART / MAP_ART))
    out = list(pixels)
    for ty in range(height // 8):
        for tx in range(width // 8):
            cell = [(ty * 8 + y) * width + tx * 8 + x for y in range(8) for x in range(8)]
            if all(art[i] % 16 for i in cell):
                for i in cell:
                    out[i] = 0
    return out


def mix(top, under, eva, evb):
    """Two colours (8 bits a channel) mixed as the DS blends: each channel in 5 bits, eva sixteenths of top plus evb of
    under, rounded down and held at 31; the result in 8 bits (the 5 shifted up)."""
    return tuple(min(31, ((a >> 3) * eva + (b >> 3) * evb) >> 4) << 3 for a, b in zip(top, under))


def theme_pixels(path, pixels):
    """An ArtError when a picture the build mixes (the Map's land or background) uses a theme slot (13-15 of a
    block): the page fills those from the bezel's colours, which a mix made when it builds can't follow."""
    places = [i for i, v in enumerate(pixels) if v % 16 in THEME_SLOTS]
    if places:
        width = 256
        shown = ", ".join(f"({i % width}, {i // width})" for i in places[:6])
        raise ArtError(f"{path.name}: {len(places)} pixels in the theme's colours 13-15 (first at {shown}): the build "
                       "mixes the Map's land over its background into one picture, so they can't follow the C-Gear's "
                       "colour; use 1-12")


def map_bottom(land_path=None, bg_path=None):
    """The Map page's bottom layer: the land (map_land.png, or land_path) over the background (map_bg.png, or bg_path)
    mixed as the page showed them blended (MAP_LAND_MIX), in one palette: its pixels (1-12), its 16 colours and notes
    (what was reduced). Over MAP_BOTTOM_COLOURS colours, the least used ones merge into their nearest until they fit."""
    land_path = Path(land_path or ART / MAP_LAND)
    bg_path = Path(bg_path or ART / MAP_BG)
    pictures = []
    for path, piece in ((land_path, MAP_SOURCE_PIECES[0]), (bg_path, MAP_SOURCE_PIECES[1])):
        try:
            width, height, pixels, colours = read_indexed_png(path)
        except ValueError:
            raise ArtError(f"{path.name}: must be an indexed PNG") from None
        if (width, height) != piece[1:3]:
            raise ArtError(f"{path.name}: must be {piece[1]} by {piece[2]}, not {width} by {height}")
        if pixels and max(pixels) >= piece[4] * 16:
            raise ArtError(f"{path.name}: uses palette index {max(pixels)}; {piece[4]} palette"
                           f"{'s' if piece[4] > 1 else ''} of 16 at most")
        theme_pixels(path, pixels)
        pictures.append((pixels, list(colours) + [(0, 0, 0)] * 256))
    (land, land_colours), (bg, bg_colours) = pictures
    out = []
    for i in range(len(land)):
        under = BACKDROP if bg[i] % 16 == 0 else tuple(bg_colours[bg[i]][:3])
        under = tuple(c & 0xF8 for c in under)
        out.append(under if land[i] % 16 == 0 else mix(land_colours[land[i]][:3], under, *MAP_LAND_MIX))
    counts = {}
    for colour in out:
        counts[colour] = counts.get(colour, 0) + 1
    notes = []
    merged = {}
    while len(counts) > MAP_BOTTOM_COLOURS:
        rare = min(counts, key=lambda c: (counts[c], c))
        nearest = min((c for c in counts if c != rare), key=lambda c: sum((a - b) ** 2 for a, b in zip(c, rare)))
        notes.append(f"{rare} ({counts[rare]} pixels) shown as {nearest}")
        counts[nearest] += counts.pop(rare)
        merged[rare] = nearest
        for old, new in merged.items():
            if new == rare:
                merged[old] = nearest
    if notes:
        notes.insert(0, f"the land over the background makes {len(counts) + len(merged)} colours, "
                        f"{MAP_BOTTOM_COLOURS} at most: the least used merged into their nearest")
    order = sorted(counts, key=lambda c: (-counts[c], c))
    index = {c: i + 1 for i, c in enumerate(order)}
    pixels = [index[merged.get(c, c)] for c in out]
    colours = [BACKDROP] + order + [(0, 0, 0)] * (15 - len(order))
    return pixels, colours, notes


def pack_map_bottom(land_path=None, bg_path=None, art_path=None):
    """The bottom layer's bytes in the member, its tile count and its palette count (pack_piece()'s), without the
    cells map_art.png covers."""
    pixels, colours, _ = map_bottom(land_path, bg_path)
    path = Path(f"{MAP_LAND} over {MAP_BG}")
    return pack_analysed(MAP_BOTTOM_PIECE,
                         analyse_pixels(MAP_BOTTOM_PIECE, path, map_land_packed(pixels, art_path), colours))


def map_buttons(path=None):
    """The Map page's round button (MAP_BUTTONS) as map_marks.png's first frame: {name: 32 by 32 pixels} (the circle
    and the icon at (8, 8), as Home's cells have them) and their four palettes (the boy's normal and pressed, the
    girl's), with any colour in 13-15 moved to an entry the buttons don't use."""
    path = Path(path or ART / MAP_BUTTONS)
    try:
        width, height, icons, _ = read_indexed_png(path)
    except ValueError:
        raise ArtError(f"{path.name}: must be an indexed PNG") from None
    if (width, height) != (MAP_BUTTON_ICON, MAP_BUTTON_ICON):
        raise ArtError(f"{path.name}: must be {MAP_BUTTON_ICON} by {MAP_BUTTON_ICON}, not {width} by {height}")
    if icons and max(icons) > 15:
        raise ArtError(f"{path.name}: uses palette index {max(icons)}; one palette of 16 (the buttons' row)")
    sheet = cgear_sprites.Sheet(cgear_sprites.GRAPHICS / "16.png")
    circle = cgear_sprites.cell_pixels(sheet, cgear_sprites.read_cells(cgear_sprites.GRAPHICS / "17.ncer")
                                       [HOME_BUTTON_CELL][1:])
    frames = {}
    for name, (left, top) in MAP_BUTTON_ICONS.items():
        frame = bytearray(circle)
        for y in range(MAP_BUTTON_ICON):
            for x in range(MAP_BUTTON_ICON):
                value = icons[(top + y) * width + left + x]
                if value:
                    frame[(8 + y) * 32 + 8 + x] = value
        frames[name] = frame
    used = sorted({v for frame in frames.values() for v in frame} - {0})
    free = [i for i in range(1, 13) if i not in used]
    moves = {}
    for value in used:
        if value in THEME_SLOTS:
            if not free:
                raise ArtError(f"{path.name}: the buttons use more than 12 colours of their row with the circle")
            moves[value] = free.pop(0)
    for frame in frames.values():
        for i, value in enumerate(frame):
            frame[i] = moves.get(value, value)
    palettes = []
    for pal in ("14.pal", "15.pal"):
        source = cgear_sprites.read_palette(cgear_sprites.GRAPHICS / pal)
        for row in (0, 1):
            colours = list(source[row * 16:row * 16 + 16])
            for old, new in moves.items():
                colours[new] = colours[old]
            palettes += colours
    return {name: bytes(frame) for name, frame in frames.items()}, palettes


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
    if name == ROAMERS_PNG:
        roamer_layout(png_width, png_height, pixels)
    elif png_width != width or (png_height != height and png_height not in old):
        allowed = " or ".join(f"{width} by {h}" for h in (height, *old))
        raise ArtError(f"{path.name}: must be {allowed}, not {png_width} by {png_height}")
    if name != ROAMERS_PNG and png_height != height:
        # An older layout: the rows added since are empty
        pixels = bytes(pixels) + bytes(width * (height - png_height))
    if pixels and max(pixels) > 15:
        raise ArtError(f"{path.name}: uses palette index {max(pixels)}; one palette of 16 (indices 0-15)")
    colors = (list(colors) + [(0, 0, 0)] * 16)[:16]
    if name != ROAMERS_PNG:
        return pixels, colors
    if len(read_indexed_png(path)[3]) <= max(ROAMER_COLOURS):
        raise ArtError(f"{path.name}: its palette must have the roamers' colours in indices 2-{max(ROAMER_COLOURS)} "
                       f"(2 Zapdos and Raikou, 3 Moltres and Entei, 4 Articuno and Suicune, 5 Tornadus, 6 Thundurus, "
                       f"7 Landorus)")
    # Index 1 is each roamer's colour; any other index is a colour every roamer shares (an outline, shading), kept as
    # the PNG has it; the roamers' colour entries themselves would show the same on every roamer
    shared = sorted({v for v in pixels if v in ROAMER_COLOURS})
    if shared:
        print(f"{path.name}: warning: the silhouettes use indices {shared}, which are roamers' colours: they show "
              f"that colour on every roamer (draw in 1 for each roamer's own colour, or in "
              f"{max(ROAMER_COLOURS) + 1}-15 for shared outlines and shading)", file=sys.stderr)
    out = []
    for name, _ in roamers():
        palette = list(colors)
        palette[ROAMER_SILHOUETTE] = colors[ROAMER_ICONS[name][0]]
        out += palette
    return pixels, out


def pack_sprites(sprite, path=None, buttons_path=None):
    """A sprite sheet's bytes in the member, as a piece of 32 by 32 frames (4 tiles across, a frame's 16 tiles in rows,
    after the blank tile 0, its map each tile in order) that the page sends to OBJ VRAM; and its frame count."""
    width, palettes, rects = sprite[1], sprite[3], sprite[6]
    pixels, colors = analyse_sprites(sprite, path)
    if sprite[0] == ROAMERS_PNG:
        width, height, sheet = read_indexed_png(Path(path or ART / sprite[0]))[:3]
        rects = roamer_rects(width, height, sheet)
    tiles = [(0,) * 64]
    if any(isinstance(rect, str) for rect in rects):
        # map_marks.png: the round button first, its palettes after the marks'
        buttons, button_colours = map_buttons(buttons_path)
        colors = list(colors) + button_colours
        palettes += len(button_colours) // 16
    for rect in rects:
        if isinstance(rect, str):
            frame = buttons[rect]
            for ty in range(4):
                for tx in range(4):
                    tiles.append(tuple(frame[(ty * 8 + y) * 32 + tx * 8 + x] for y in range(8) for x in range(8)))
            continue
        left, top, w, h, offset = rect if len(rect) == 5 else (*rect, 0)
        for ty in range(4):
            for tx in range(4):
                tiles.append(tuple(pixels[(top + ty * 8 + y - offset) * width + left + tx * 8 + x - offset] % 16
                                   if 0 <= tx * 8 + x - offset < w and 0 <= ty * 8 + y - offset < h else 0
                                   for y in range(8) for x in range(8)))
    cells = list(range(1, len(tiles)))
    return pack_analysed(("frames", 32, 32 * len(rects)), (tiles, cells, [to_555(c) for c in colors],
                                                          palettes))[0], len(rects)


def places_blob():
    """The Map page's places: each town map place with an anchor (map_anchors.json), in order.json's order: its zone,
    the zone a flight to it goes to, its arrival flag and the flag that shows it (0xffff for none), its anchor, its
    kind of visited mark (KIND_*: the places the player can fly to a fill, the minor places a marker) and, for a minor
    place, its bit in the save's visited places (roamers.py's visited_places()). A u16 count first."""
    try:
        anchors = load(ANCHORS, load_schema(ART / "map_anchors.schema.json"))["anchors"]
        order = json.loads((TOWN_MAP / "order.json").read_text())
        unknown = sorted(set(anchors) - set(order))
        if unknown:
            raise ArtError(f"map_anchors.json: {', '.join(unknown)} are no town map places (res/town_map/order.json)")
        place_schema = load_schema(TOWN_MAP / "place.schema.json")
        visited = visited_places(TOWN_MAP)
        entries = b""
        count = 0
        for zone in order:
            if zone not in anchors:
                continue
            place = load(TOWN_MAP / (zone.removeprefix("ZONE_").lower() + ".json"), place_schema)
            if place["fly"]:
                kind = KIND_BIG if place["type"] == 0 else KIND_SMALL
            else:
                kind = KIND_MINOR if zone in visited else KIND_NONE
            bit = visited.index(zone) if kind == KIND_MINOR else 0
            flags = [0xFFFF if place[key] is None else value(place[key], zone) for key in ("arrival_flag", "shown_by")]
            x, y = anchors[zone]
            entries += struct.pack("<HHHHBBBB", value(zone, zone), value(FLY_ZONES.get(zone, zone), zone), *flags, x, y,
                                   kind, bit)
            count += 1
    except DataError as error:
        raise ArtError(str(error)) from None
    return struct.pack("<HH", count, 0) + entries


def analyse_pixels(piece, path, pixels, colors):
    """analyse() of a piece's pixels (palette indices) and colors; path names it in the messages."""
    width, height, max_tiles, max_palettes = piece[1:5]
    # The Map page's pieces: any split of the page's budget (map_total() checks them together); its land and
    # background aren't packed themselves (their bottom layer is)
    if piece[0] in MAP_PIECES:
        max_tiles = MAP_BUDGET
    elif piece[0] in MAP_SOURCES:
        max_tiles = (width // 8) * (height // 8)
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
    # The Map page's bottom layer (the land over the background), after its places; its art, vignette and bottom layer
    # within the page's budget together
    pieces.append(pack_map_bottom()[0])
    map_total(strict=True)
    # The Map page's routes' cells (the lines in index 12 of its art), after its bottom layer
    try:
        pieces.append(cgear_routes.routes_blob())
    except cgear_routes.RoutesError as error:
        raise ArtError(str(error)) from None
    # The Party page's menu, after the routes
    pieces += [pack_piece(piece)[0] for piece in FINAL_PIECES]
    # The Party slot's selected looks, after the menu, then Pocket's hexagons' looks
    pieces.append(party_slot_looks_blob())
    pieces.append(pocket_mark_looks_blob())
    # The berry page's art, last
    pieces.append(pack_piece(BERRY_PAGE_PIECE)[0])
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
        if name in MAP_SOURCES:
            rules = (f" {palettes} palette{'s' if palettes > 1 else ''} of 16 colors; mixed into the Map's bottom "
                     f"layer (at most {MAP_BOTTOM_COLOURS} colours), which shares the Map page's {MAP_BUDGET} tiles "
                     "with map_art.png and map_vignette.png")
            limit = 1
        elif name.endswith("_art.png") or name in ("loading.png", "grid.png", "dexnav_marks.png", "party_slot.png",
                                                   "pocket_marks.png", "map_vignette.png", PARTY_MENU):
            rules += "; colors 13-15 of each palette are the theme's, filled from the bezel's colors"
        if name.endswith("_art.png"):
            rules += "; colors 1 and 2 are the text's letters and shadow"
        if name in PARTY_PIECES:
            rules += f"; party_art.png and party_slot.png share Party's {PARTY_BUDGET} tiles"
        if name == BERRY_PAGE:
            rules = (f" At most {limit} different cells as drawn over the grid (flips count apart) and {palettes} "
                     "palettes of 16 colors (index 0 of each transparent, each tile in one palette); 1-4 of each are "
                     "the loading screen's, 13-15 the theme's")
        if name in MAP_PIECES:
            rules = rules.replace(f"At most {limit} different tiles", f"{limit} different tiles by default")
            rules += (f"; map_art.png, map_vignette.png and the bottom layer (map_land.png over map_bg.png) share the "
                      f"Map page's {MAP_BUDGET} tiles, in any split")
        out.append({"name": f"cgear_{name[:-4]}", "title": f"C-Gear: {title}", "path": f"res/paperwhite2/cgear/{name}",
                    "tool": TOOL, "toolArgs": ["--piece", name[:-4]], "width": width, "height": height,
                    "description": about + (rules + "." if limit else "")})
    for name, width, height, palettes, title, about, _ in SPRITES:
        entry = {"name": f"cgear_{name[:-4]}", "title": f"C-Gear: {title}", "path": f"res/paperwhite2/cgear/{name}",
                 "tool": TOOL, "toolArgs": ["--piece", name[:-4]], "width": width, "height": height,
                 "description": about}
        if name == ROAMERS_PNG:
            # Every size the import takes (cgear_import.py, roamer_layout()), the sheet's own first
            if (ART / name).exists():
                entry["width"], entry["height"] = read_indexed_png(ART / name)[:2]
            own = (entry["width"], entry["height"])
            entry["sizes"] = [list(own)] + [list(size) for size in roamer_sizes() if size != own]
        out.append(entry)
    return out


def sprite_summary(sprite, width, height, pixels=None):
    """What a sprite sheet of that size gives: (its sprites' count, the line that says so with its palettes, and for
    map_roamers.png its cells)."""
    if sprite[0] != ROAMERS_PNG:
        return len(sprite[6]), f"{len(sprite[6])} sprites, {sprite[3]} palette{'s' if sprite[3] > 1 else ''}"
    size, cells, shapes = roamer_layout(width, height, pixels)
    kind = ("the old sheet's three silhouettes" if (width, height) == ROAMER_OLD_SIZE and size == 16 else
            "the old sheet's three 8 by 8 shapes (second row)" if (width, height) == ROAMER_OLD_SIZE else
            f"{cells} cells")
    return len(shapes), f"{len(shapes)} roamers' icons from {kind} of {size} by {size}, {len(shapes)} palettes"


def check(png, piece_name, preview):
    sprite = next((s for s in SPRITES if s[0] == f"{piece_name}.png"), None)
    if sprite is not None:
        pixels, colors = analyse_sprites(sprite, png)
        width, height = read_indexed_png(png)[:2]
        if preview is not None:
            preview.write_bytes(write_indexed_png(width, height, bytes(pixels),
                                                  (list(read_indexed_png(png)[3]) + [(0, 0, 0)] * 16)[:16]))
        print(f"{sprite[4]}: {sprite_summary(sprite, width, height, read_indexed_png(png)[2])[1]}; it packs")
        return
    piece = next((p for p in ALL_PIECES if p[0] == f"{piece_name}.png"), None)
    if piece is None:
        raise ArtError(f"no piece {piece_name}")
    if piece[0] in MAP_SOURCES:
        _, _, palettes = pack_piece(piece, png)
        paths = {piece[0]: png}
        bottom, notes = map_bottom_report(paths)
        print(f"{piece[5]}: {palettes} of {piece[4]} palettes; the bottom layer (the land over the background): "
              f"{bottom}")
        for note in notes:
            print(f"note: {note}")
        print(map_total(paths, strict=True))
        print("it packs")
        if preview is not None:
            width, height, pixels, colors = read_indexed_png(png)
            preview.write_bytes(write_indexed_png(width, height, bytes(pixels),
                                                  (list(colors) + [(0, 0, 0)] * 256)[:max(16, palettes * 16)]))
        return
    _, tiles, palettes = pack_piece(piece, png)
    if preview is not None:
        width, height, pixels, colors = read_indexed_png(png)
        preview.write_bytes(write_indexed_png(width, height, bytes(pixels),
                                              (list(colors) + [(0, 0, 0)] * 256)[:max(16, palettes * 16)]))
    if piece[0] in MAP_PIECES:
        print(f"{piece[5]}: {tiles} tiles ({piece[3]} by default), {palettes} of {piece[4]} palettes")
        print(map_total({piece[0]: png}, strict=True))
        print("it packs")
    elif piece[0] == BERRY_PAGE:
        cells = len(berry_page_cells(read_indexed_png(png)[2]))
        print(f"{piece[5]}: {cells} of {piece[3]} cells over the grid, {palettes} of {piece[4]} palettes; it packs")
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
    """The Map page's art's, vignette's and bottom layer's tiles, from the PNGs in paths (file -> path: the art, the
    vignette, the land, the background) or else res/'s: the vignette and the bottom layer without the cells the art
    (the one in paths, if any) covers."""
    paths = dict(paths or {})
    art = paths.get(MAP_ART)
    counts = {piece[0]: pack_piece(piece, paths.get(piece[0]), art)[1] for piece in ALL_PIECES
              if piece[0] in MAP_PIECES}
    counts[MAP_BOTTOM] = pack_map_bottom(paths.get(MAP_LAND), paths.get(MAP_BG), art)[1]
    return counts


def map_bottom_report(paths=None):
    """The bottom layer's tiles and colours as a line, and the notes of its colours' reduction."""
    paths = dict(paths or {})
    pixels, _, notes = map_bottom(paths.get(MAP_LAND), paths.get(MAP_BG))
    tiles = pack_map_bottom(paths.get(MAP_LAND), paths.get(MAP_BG), paths.get(MAP_ART))[1]
    return f"{tiles} tiles, {len(set(pixels))} of {MAP_BOTTOM_COLOURS} colours", notes


def map_total(paths=None, strict=False, counts=None):
    """The Map page's art, vignette and bottom layer against their shared budget (MAP_BUDGET), each against its default
    share, as a line to print; strict raises an ArtError with it when they are over."""
    counts = counts or map_counts(paths)
    defaults = {piece[0]: piece[3] for piece in ALL_PIECES + [MAP_BOTTOM_PIECE] if piece[0] in MAP_PIECES}
    over = {name: f", over its default {defaults[name]}" if counts[name] > defaults[name] else "" for name in MAP_PIECES}
    titles = {MAP_BOTTOM: f"{MAP_LAND} over {MAP_BG}"}
    shown = " + ".join(f"{counts[name]} ({titles.get(name, name)}{over[name]})" for name in MAP_PIECES)
    total = sum(counts.values())
    line = f"Map together: {shown} = {total} of {MAP_BUDGET} tiles"
    if total > MAP_BUDGET:
        line += (f"; {total - MAP_BUDGET} too many: the art, the vignette and the land over the background share "
                 f"{MAP_BUDGET} (fewer different tiles in any of them)")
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
            bottom, notes = map_bottom_report()
            print(f"the Map's bottom layer ({MAP_LAND} over {MAP_BG}, mixed): {bottom}")
            for note in notes:
                print(f"  note: {note}")
            print(map_total())
            for sprite in SPRITES:
                buttons = (" and the round buttons' 4 (normal and pressed, boy and girl)"
                           if sprite[0] == "map_marks.png" else "")
                width, height, sheet = read_indexed_png(ART / sprite[0])[:3]
                print(f"{sprite[0]}: {sprite_summary(sprite, width, height, sheet)[1]}{buttons}")
            print(f"map_anchors.json: {struct.unpack_from('<H', places_blob())[0]} places with an anchor")
            _, _, palettes = pack_piece(BERRY_PAGE_PIECE)
            cells = len(berry_page_cells(read_indexed_png(ART / BERRY_PAGE)[2]))
            print(f"{BERRY_PAGE}: {cells} of {BERRY_PAGE_BUDGET} cells over the grid, {palettes} of "
                  f"{BERRY_PAGE_PIECE[4]} palettes")
    except (ArtError, ValueError) as error:
        sys.exit(f"cgear_pages.py: {error}")


if __name__ == "__main__":
    main()
