#!/usr/bin/env python3
"""Imports the user's C-Gear art as it comes from the image editor: a page's working file, a marks sheet, a Home side
button's 16 by 16 icon, a Map round button's or a Home marker's label, into the files of res/ the build packs (the editor's Graphics &
Palettes → C-Gear page).

Each target (TARGETS) takes one PNG and does the mechanical steps the files need: Party's working file holds the slot's
hexagon (at x 24-127, y 32-71) and its three selected looks (the bright flash below it, the two pulse states right of
the two), which the game takes as party_slot.png's four frames, cut out and cleared from the art; the user's
pocket_marks.png (the pieces, then the hexagons' hover and tap looks, 96 high) may be 128 or 160 wide, of which
the game's is the left 120. Then it runs the build's own checks
(cgear_pages.py: the palette blocks, the theme and text slots, each piece's tile budget) and the places the README asks
to keep clear, and writes previews: the page as the touch screen shows it (over the grid or Home's rings, Party's
slots blended over the grid, the Map's vignette blended over its bottom layer, the land mixed over the background as
the build mixes it, the bezel on top) and the pieces at 1:1. A Home button's icon, or one of the Map's round buttons'
(map_buttons.png), goes through cgear_sprites.py's mapping onto the buttons' palette row, with the button normal and
pressed in the boy's and the girl's palettes.

    cgear_import.py targets                                     # the targets as JSON
    cgear_import.py check TARGET [--png PNG] [--out DIR] [--preview DIR]

check prints a JSON report: ok, the steps done, notes (warnings), errors, the previews written (file, caption) and,
with --out, the files to write (path under the checkout, the file in DIR). Without --png it reports the files in res/
as they are. It exits 0 with a report, ok or not; 2 for a bad command.
"""

import argparse
import json
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.nitro_2d import read_indexed_png, write_indexed_png, write_rgba_png  # noqa: E402
from tools.paperwhite2 import cgear_pages, cgear_pages_rings, cgear_sprites  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "res" / "paperwhite2" / "cgear"
ART_PATH = "res/paperwhite2/cgear"
SHEET_PATH = "res/graphics/c_gear/16.png"

# Party's slot in the user's working file (C-Gear-Party.png): one slot's frame, 104 by 40, at the first slot's place
# before the frames' layer scrolls 5 pixels down (src/paperwhite2/ov082/paperwhite2_cgear_pages.c, SLOT_TOP)
PARTY_SLOT = (24, 32, 104, 40)
# Where the selected looks may be drawn in it: between the bars (the status bar's art to y 25, the lit tab's from 167)
PARTY_MIDDLE = (26, 167)
# Where the game puts the slots' frames on the screen: x 24 and 128, the left column at y 33, 73 and 113 and the right
# 8 lower (paperwhite2_cgear_party.c's SLOT_TOP and SLOT_STAGGER, the party screen's stagger)
PARTY_SLOTS = [(x, 33 + row * 40 + (8 if x == 128 else 0)) for row in range(3) for x in (24, 128)]
POCKET_MARKS_WIDTH = 120
# party_menu.png's width: an old sheet 88 wide (its panel's place at x 64-87) is cut to it
PARTY_MENU_WIDTH = 64
# Places the README asks to keep transparent: (x, y, width, height, what)
CLEAR_PLACES = {
    "loading": [(0, 0, 256, 24, "the status bar (y 0-23), where the next page's bar, time, date and icons show")],
    "dexnav_marks": [(40, 16, 8, 16, "x 40-47 of the bottom half, unused")],
    "pocket_marks": [(104, 16, 16, 16, "x 104-119 of y 16-31, unused")],
}

# name, title, group, the sizes the PNG may be, the pieces it makes, what the file names look like, what it is
TARGETS = [
    ("home", "Home", "page", [(256, 192)], ["home_art.png"], ["c-gear-home", "home_art", "home"],
     "Home's page: the bars, Home's tab lit, over the background picture and the rings."),
    ("dexnav", "DexNav", "page", [(256, 192)], ["dexnav_art.png"], ["c-gear-dexnav", "dexnav_art", "dexnav"],
     "The DexNav page, its tab lit; the grid shows where it is transparent."),
    ("party", "Party (art and slot)", "page", [(256, 192)], ["party_art.png", "party_slot.png"],
     ["c-gear-party", "party_art", "party"],
     "The Party page with one slot's hexagon drawn at x 24-127, y 32-71, its bright flash below it and its two "
     "pulse states right of the two (the same shape recoloured): the four become party_slot.png's frames (put at "
     "each slot, blended over the grid) and is cleared from the art."),
    ("pocket", "Pocket", "page", [(256, 192)], ["pocket_art.png"], ["c-gear-pocket", "pocket_art", "pocket"],
     "The Pocket page, its tab lit, with the pockets' buttons; the hexagons and the grid show where it is "
     "transparent."),
    ("map", "Map", "page", [(256, 192)], ["map_art.png"], ["c-gear-map", "map_art", "map"],
     "The Map page, its tab lit, with the map's routes and circles; the vignette over the land shows where it is "
     "transparent."),
    ("map_land", "Map land (bottom layer)", "page", [(256, 192)], ["map_land.png"],
     ["c-gear-map-bkg", "map_land", "map-land"],
     "The Map page's land and sea: the build mixes it over the background (14/16 of the land, 4/16 of the "
     "background) into the page's bottom layer, one palette of at most 12 colours; no theme colours (13-15)."),
    ("map_bg", "Map background (scanlines, under the land)", "page", [(256, 192)], ["map_bg.png"],
     ["c-gear-map-bg", "map_bg", "map-bg"],
     "The Map page's background, the scanlines: the land is mixed over it into the bottom layer (still, in place of "
     "the other pages' grid). One palette, every pixel drawn, no theme colours."),
    ("map_vignette", "Map vignette (blended over the land)", "page", [(256, 192)], ["map_vignette.png"],
     ["c-gear-map-vignette", "map_vignette", "map-vignette", "vignette"],
     "The Map page's vignette (Home's rings and dark corners), blended at 8/16 over the bottom layer (the land over "
     "the background) under the map's art; every pixel drawn, 13-15 the theme's."),
    ("loading", "Loading", "page", [(256, 192)], ["loading.png"], ["c-gear-loading", "c-gear-load", "loading"],
     "Shown over the next page's art while the pages change; keep it transparent over the status bar."),
    ("berry_page", "Berry page", "page", [(256, 192)], ["berry_page.png"],
     ["c-gear-berry", "berry_page", "berry-page"],
     "The berry page's frame, under its text, over the loading screen's grid: only x 16-239, y 32-167, clear over "
     "the chart (x 136-215, y 48-119); colours 1-4 show the loading screen's (the text's and the grid's)."),
    ("dexnav_marks", "DexNav marks", "piece", [(64, 32)], ["dexnav_marks.png"], ["dexnav_marks", "dexnav-marks"],
     "The DexNav's cursor, arrows and star."),
    ("pocket_marks", "Pocket marks", "piece", [(120, 96), (128, 96), (160, 96)], ["pocket_marks.png"],
     ["pocket_marks", "pocket-marks"],
     "Pocket's two hexagons and arrows (y 0-31), then the hexagons' hover look (y 32-63, the X focus's highlight) "
     "and tap look (y 64-95), each the same shape recoloured; a sheet 128 or 160 wide is cut to its left 120 (the "
     "game's)."),
    ("party_menu", "Party menu", "piece", [(64, 32), (88, 32)], ["party_menu.png"],
     ["party_menu", "party-menu", "c-gear-party-menu", "party_menu_layout"],
     "Party's menu: the button (64 by 16 at 0, 0) and the button pressed (0, 16, in the first or the second palette); "
     "the labels in colours 1 and 2. A sheet 88 wide (the old one, with the panel's place) is cut to its left 64."),
    ("grid", "Pages' grid", "piece", [(256, 256)], ["grid.png"], ["grid"],
     "The scrolling background of DexNav, Party, Pocket and Map; it must repeat with a period that divides 256."),
    ("map_marks", "Map marks", "piece", [(128, 48), (128, 24)], ["map_marks.png"], ["map_marks", "map-marks"],
     "The Map page's sprites: the player marker, the visited fills (big at 80, 0; small at 96, 0) and the minor "
     "places' visited marker (8 by 8 at 96, 8); the old Fly button's places (0, 0) and (32, 0), x 104-127 and rows "
     "24-47 are unused (the Fly button is a round side button, map_buttons.png). A sheet 24 high is made 48 with "
     "those rows empty."),
    ("map_roamers", "Map roamers", "piece", [(24, 8), (48, 16), (144, 16), (128, 16), (72, 8), (64, 8), (64, 32)],
     ["map_roamers.png"],
     ["roamers", "map_roamers", "map-roamers"],
     "The roamers' icons, a cell for each trio, left to right the birds' (Articuno, Zapdos, Moltres), the beasts' "
     "(Raikou, Entei, Suicune) and the forces of nature's (Tornadus, Thundurus, Landorus): 8 by 8 cells in a sheet 24 "
     "by 8, or 16 by 16 in one 48 by 16 (a cell for each roamer is still taken), each shape in index 1 and centred "
     "in its cell; the roamers' colours in the palette's 2-7, indices 8-15 free for outlines and shading every "
     "roamer shares. Your roamers.png (64 by 32) works as it is: its second row's 8 by 8 shapes (y 16-23, x 0-7, "
     "8-15, 16-23) are cut into the 24 by 8 sheet; with that row empty, its old 16 by 16 silhouettes (top row) are "
     "the icons."),
]
# The Map page's targets: the art over the vignette, blended over the bottom layer (the land mixed over the background)
MAP_TARGETS = ("map", "map_land", "map_bg", "map_vignette")
# map_marks.png's height (cgear_pages.py's SPRITES): rows 24-47 the user added, unused
MAP_MARKS_HEIGHT = 48
# The Map page's vignette over its bottom layer (MAP_VIGNETTE_EVA and MAP_VIGNETTE_EVB in
# src/paperwhite2/ov082/paperwhite2_cgear_pages.c): 8 sixteenths of each; the bottom layer's own mix of the land over
# the background is the build's (cgear_pages.py's MAP_LAND_MIX)
MAP_VIGNETTE_BLEND = (8, 8)
# The Map page's round button (cgear_pages.py's MAP_BUTTONS): its icon in map_buttons.png, the target's place there
MAP_BUTTON_TARGETS = [
    ("map_button_fly", "Map's Fly button", "fly", ["c-gear-map-fly", "map-fly", "fly"],
     "the Map page's round Fly button, left, top (19, 70), Home's Trainer Card's place; pressed in the fly mode"),
]
MAP_BUTTONS_PATH = f"{ART_PATH}/{cgear_pages.MAP_BUTTONS}"
BUTTON_TARGETS = [(f"button_{name}", title, place) for name, title, place, _, _ in cgear_sprites.BUTTONS]
# Home's markers' labels (cgear_sprites.py's LABELS), the same in every skin's sheet (19-28.png)
LABEL_TARGETS = [(f"label_{name}", title, opens) for name, title, opens in cgear_sprites.LABELS]
SKIN_SHEET_PATHS = [f"res/graphics/c_gear/{19 + i}.png" for i in range(2 * cgear_sprites.SKIN_COUNT)]
LABEL_HINTS = {"red": ["pokedex-label"], "yellow": ["bag-label"], "blue": ["party-label"],
               "green": ["medals-label", "medal-label", "medal-box-label"], "purple": ["map-label", "town-map-label"]}
BUTTON_HINTS = {"edit": ["edit"], "wallpaper": ["wallpaper", "help", "picture"], "save": ["save", "power"],
                "trainer_card": ["trainerid", "trainer_card", "trainer-card", "trainercard"],
                "xtransceiver": ["xtransceiver", "x-transceiver"], "options": ["settings", "options"]}


def piece_of(file):
    return next(p for p in cgear_pages.ALL_PIECES + cgear_pages.SPRITES if p[0] == file)


def targets():
    out = []
    for name, title, group, sizes, pieces, hints, about in TARGETS:
        out.append({"name": name, "title": title, "group": group, "sizes": [list(s) for s in sizes],
                    "files": [f"{ART_PATH}/{p}" for p in pieces], "hints": hints, "description": about})
    for name, title, place in BUTTON_TARGETS:
        button = name[len("button_"):]
        out.append({"name": name, "title": f"{title} button", "group": "button", "sizes": [[16, 16]],
                    "files": [SHEET_PATH], "hints": BUTTON_HINTS[button],
                    "description": f"Home's {title} button, {place}: a 16 by 16 icon centred on the buttons' circle, "
                                   "in the buttons' palette row; pressed, the same icon in the pressed row."})
    for name, title, opens in LABEL_TARGETS:
        label = name[len("label_"):]
        size = [48, 16] if label == "red" else [32, 16]
        out.append({"name": name, "title": f"{title}'s label", "group": "label", "sizes": [size],
                    "files": SKIN_SHEET_PATHS, "hints": [f"{label}-label", f"{label}_label"] + LABEL_HINTS[label],
                    "description": f"The label under Home's {title.lower()}, which opens {opens}: {size[0]} by 16, "
                                   "the same in all ten skins, in the label's palette row (its own colours 9-15; "
                                   "1-3 follow the ring's colour)."})
    for name, title, _, hints, about in MAP_BUTTON_TARGETS:
        out.append({"name": name, "title": title, "group": "button", "sizes": [[16, 16]], "files": [MAP_BUTTONS_PATH],
                    "hints": hints, "description": f"The icon of {about}: 16 by 16 on Home's buttons' circle, in the "
                                                   "buttons' palette row; pressed, the same in the pressed row."})
    return out


# Previews


def rgba(colors, value):
    if value % 16 == 0:
        return None
    r, g, b = colors[value][:3] if value < len(colors) else (0, 0, 0)
    return (r & 0xF8, g & 0xF8, b & 0xF8)


class Canvas:
    def __init__(self, width, height, fill=(16, 16, 16)):
        self.width, self.height = width, height
        self.pixels = [fill] * (width * height)

    def draw(self, width, height, pixels, colors, x0=0, y0=0, blend=None):
        """Draws an indexed picture, index 0 of each block clear; blend (EVA, EVB) adds it to what is under it."""
        for y in range(height):
            sy = y0 + y
            if not 0 <= sy < self.height:
                continue
            for x in range(width):
                sx = x0 + x
                if not 0 <= sx < self.width:
                    continue
                color = rgba(colors, pixels[y * width + x])
                if color is None:
                    continue
                if blend:
                    under = self.pixels[sy * self.width + sx]
                    color = tuple(min(248, (a * blend[0] + b * blend[1]) // 16) & 0xF8 for a, b in zip(color, under))
                self.pixels[sy * self.width + sx] = color

    def png(self):
        return write_rgba_png(self.width, self.height, bytes(v for c in self.pixels for v in (*c, 255)))


def checker(width, height):
    canvas = Canvas(width, height)
    canvas.pixels = [(204, 204, 204) if (x // 4 + y // 4) % 2 else (240, 240, 240)
                     for y in range(height) for x in range(width)]
    return canvas


def read(path):
    width, height, pixels, colors = read_indexed_png(path)
    return width, height, list(pixels), list(colors) + [(0, 0, 0)] * (256 - len(colors))


def draw_buttons(canvas, sheet=None):
    """Home's six side buttons over the canvas, from sheet (a cgear_sprites.Sheet, else 16.png as it is), in the
    boy's palette."""
    sheet = sheet or cgear_sprites.Sheet(cgear_sprites.GRAPHICS / "16.png")
    cells = cgear_sprites.read_cells(cgear_sprites.GRAPHICS / "17.ncer")
    colors = cgear_sprites.read_palette(cgear_sprites.GRAPHICS / "14.pal") + [(0, 0, 0)] * 256
    for name, _, _, cell, _ in cgear_sprites.BUTTONS:
        x, y = cgear_sprites.BUTTON_CENTRES[name]
        canvas.draw(32, 32, cgear_sprites.cell_pixels(sheet, cells[cell]), colors, x - 16, y - 16)


def map_paths(pieces):
    """The Map's pieces among pieces as PNG files in a scratch folder (file -> path), for the build's readers."""
    return {file: piece_png(file, pieces[file]) for file in ("map_art.png", "map_land.png", "map_bg.png",
                                                             "map_vignette.png") if file in pieces}


def page_preview(target, pieces, sheet=None, buttons=None):
    """The page as the touch screen shows it, from the pieces (file -> (width, height, pixels, colors)), the others
    from res/; Home with its side buttons (from sheet, else 16.png as it is); the Map with its round Fly button (from
    buttons, a map_buttons.png, else res/'s)."""
    def get(file):
        return pieces[file] if file in pieces else read(ART / file)

    canvas = Canvas(256, 192)
    if target in MAP_TARGETS or target.startswith("map_button"):
        paths = map_paths(pieces)
        # The bottom layer as the build mixes it, then the vignette blended over it, as the page blends them
        pixels, colors, _ = cgear_pages.map_bottom(paths.get("map_land.png"), paths.get("map_bg.png"))
        canvas.draw(256, 192, pixels, colors)
        width, height, pixels, colors = get("map_vignette.png")
        covered = cgear_pages.map_land_packed(pixels, paths.get("map_art.png"))
        canvas.draw(width, height, covered, colors, blend=MAP_VIGNETTE_BLEND)
        canvas.draw(*get("map_art.png"))
        frames, colours = cgear_pages.map_buttons(buttons)
        x, y = cgear_pages.MAP_BUTTON_CENTRES["fly"]
        canvas.draw(32, 32, frames["fly"], colours, x - 16, y - 16)
        bezel = ART / "templates" / "bezel.png"
        if bezel.exists():
            canvas.draw(*read(bezel))
        return canvas.png()
    if target == "home":
        piece, pixels, colors = cgear_pages_rings.merged(False)
        canvas.draw(piece[1], piece[2], pixels, list(colors) + [(0, 0, 0)] * 256)
    elif target == "loading":
        # Over the next page's art (DexNav's, over the grid)
        canvas.draw(*get("grid.png"))
        canvas.draw(*get("dexnav_art.png"))
    elif target == "berry_page":
        # The loading screen with its grid's tile in every cell of the middle (no centre animation), the art over it
        # with the loading screen's colours in its 1-4 (cgear_pages.py's BERRY_PAGE_LOADING_SLOTS)
        width, height, pixels, colors = get("loading.png")
        canvas.draw(width, height, pixels, colors)
        grid = cgear_pages.berry_grid_tile()
        x0, y0, w, h = cgear_pages.BERRY_CANVAS
        middle = [grid[(y % 8) * 8 + x % 8] for y in range(h) for x in range(w)]
        canvas.draw(w, h, middle, colors, x0, y0)
        width, height, pixels, art_colors = get("berry_page.png")
        art_colors = list(art_colors)
        for block in range(0, len(art_colors), 16):
            for slot in cgear_pages.BERRY_PAGE_LOADING_SLOTS:
                if block + slot < len(art_colors):
                    art_colors[block + slot] = colors[slot]
        canvas.draw(width, height, pixels, art_colors)
        bezel = ART / "templates" / "bezel.png"
        if bezel.exists():
            canvas.draw(*read(bezel))
        return canvas.png()
    else:
        canvas.draw(*get("grid.png"))
    if target == "party":
        width, _, pixels, colors = get("party_slot.png")
        height = cgear_pages.PARTY_SLOT_HEIGHT
        for x, y in PARTY_SLOTS:
            # 13/16 of the frame plus all of the grid (PANEL_EVA, PANEL_EVB)
            canvas.draw(width, height, pixels, colors, x, y, blend=(13, 16))
    art = {"home": "home_art.png", "dexnav": "dexnav_art.png", "party": "party_art.png", "pocket": "pocket_art.png",
           "map": "map_art.png", "loading": "loading.png"}[target]
    width, height, pixels, colors = get(art)
    # Party's art, like every page's, is solid; the slots' frames are under it
    canvas.draw(width, height, pixels, colors)
    if target == "home":
        draw_buttons(canvas, sheet)
    bezel = ART / "templates" / "bezel.png"
    if bezel.exists():
        canvas.draw(*read(bezel))
    return canvas.png()


def piece_png(file, piece):
    """A piece (width, height, pixels, colors) as a PNG file in a scratch folder, for the build's readers."""
    width, height, pixels, colors = piece
    path = Path(tempfile.mkdtemp(prefix="cgear-import-")) / file
    path.write_bytes(write_indexed_png(width, height, bytes(pixels), colors[:max(16, (max(pixels) // 16 + 1) * 16)]))
    return path


def piece_preview(width, height, pixels, colors):
    canvas = checker(width, height)
    canvas.draw(width, height, pixels, colors)
    return canvas.png()


# Checks


def check_piece(file, path, report, art_path=None):
    """cgear_pages.py's check of one piece (its PNG at path, the Map's land and background with the art at art_path);
    returns its tile count or None after an error."""
    piece = piece_of(file)
    if piece in cgear_pages.SPRITES:
        try:
            cgear_pages.analyse_sprites(piece, path)
            width, height = read(path)[:2]
            count, summary = cgear_pages.sprite_summary(piece, width, height, read(path)[2])
        except (cgear_pages.ArtError, ValueError) as error:
            report["errors"].append(str(error))
            return None
        report["checks"].append(f"{file}: {summary}")
        return count
    try:
        _, tiles, palettes = cgear_pages.pack_piece(piece, path, art_path)
    except (cgear_pages.ArtError, ValueError) as error:
        report["errors"].append(str(error).replace(path.name, file) if path.name != file else str(error))
        return None
    if file in cgear_pages.MAP_SOURCES:
        report["checks"].append(f"{file}: {palettes} of {piece[4]} palettes; the build mixes the land over the "
                                "background into the bottom layer")
    elif file in cgear_pages.MAP_PIECES:
        report["checks"].append(f"{file}: {tiles} tiles ({piece[3]} by default, any split of the Map's "
                                f"{cgear_pages.MAP_BUDGET}), {palettes} of {piece[4]} palettes")
    elif file == cgear_pages.BERRY_PAGE:
        cells = len(cgear_pages.berry_page_cells(read(path)[2]))
        report["checks"].append(f"{file}: {cells} of {piece[3]} cells as drawn over the grid, {palettes} of {piece[4]} "
                                "palettes")
    else:
        report["checks"].append(f"{file}: {tiles} of {piece[3]} tiles, {palettes} of {piece[4]} palettes")
    return tiles


def same_as_res(file, width, height, pixels, palette):
    """Whether a piece is the file in res/ already: the same pixels and the same colors (to the DS's 5 bits)."""
    try:
        old_width, old_height, old_pixels, old_colors = read(ART / file)
    except (OSError, ValueError):
        return False
    used = range(max(16, (max(pixels) // 16 + 1) * 16))
    return ((old_width, old_height) == (width, height) and list(old_pixels) == list(pixels) and
            all(cgear_pages.to_555(old_colors[i]) == cgear_pages.to_555(palette[i]) for i in used if i < len(palette)))


def clear_places(target, width, pixels):
    notes = []
    for x0, y0, w, h, what in CLEAR_PLACES.get(target, []):
        count = sum(1 for y in range(y0, y0 + h) for x in range(x0, x0 + w) if pixels[y * width + x] % 16)
        if count:
            notes.append(f"{count} opaque pixels in {what}: keep it transparent")
    return notes


def shapes(width, pixels, top, bottom):
    """The drawn shapes (8-connected opaque pixels) between rows top and bottom: each its pixels' places."""
    seen = set()
    found = []
    for start in range(top * width, bottom * width):
        if pixels[start] % 16 == 0 or start in seen:
            continue
        seen.add(start)
        stack, shape = [start], []
        while stack:
            i = stack.pop()
            shape.append(i)
            x, y = i % width, i // width
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    nx, ny = x + dx, y + dy
                    j = ny * width + nx
                    if 0 <= nx < width and top <= ny < bottom and j not in seen and pixels[j] % 16:
                        seen.add(j)
                        stack.append(j)
        found.append(shape)
    return found


def party_slot_sheet(width, pixels):
    """Party's working file cut: the art without the hexagons, party_slot.png's frames (the slot at PARTY_SLOT, then
    its looks: the shape below it in its column, then the right column's top and bottom), the steps and notes."""
    x0, y0, w, h = PARTY_SLOT
    found = shapes(width, pixels, *PARTY_MIDDLE)

    def box(shape):
        xs = [i % width for i in shape]
        ys = [i // width for i in shape]
        return min(xs), min(ys), max(xs), max(ys)

    inside = [s for s in found if all(x0 <= i % width < x0 + w and y0 <= i // width < y0 + h for i in s)]
    others = [s for s in found if s not in inside]
    art = list(pixels)
    slot = [pixels[(y0 + y) * width + x0 + x] for y in range(h) for x in range(w)]
    for y in range(y0, y0 + h):
        for x in range(x0, x0 + w):
            art[y * width + x] = 0
    steps = [f"Cut the slot's hexagon out of x {x0}-{x0 + w - 1}, y {y0}-{y0 + h - 1} into party_slot.png's first "
             "frame and cleared it from the art"]
    notes = []
    if not any(v % 16 for v in slot):
        notes.append("the slot's place (x 24-127, y 32-71) is empty: party_slot.png would be blank, so a Pokémon's "
                     "slot shows no frame")
    if not inside or not others:
        notes.append("no selected looks drawn (the bright flash below the slot, the two pulse states right of the "
                     "two): a selected slot shows the slot as it is")
        return art, slot * 4, steps, notes
    left, top, right, bottom = box([i for s in inside for i in s])
    # The looks: the left column's shape below the slot, then the right column's from the top
    lefts = sorted((s for s in others if box(s)[0] < 128), key=lambda s: box(s)[1])
    rights = sorted((s for s in others if box(s)[0] >= 128), key=lambda s: box(s)[1])
    looks = lefts[:1] + rights[:2]
    if len(looks) != 3 or len(others) != 3:
        notes.append(f"{len(others)} shapes besides the slot between the bars, not the three looks (the bright flash "
                     "below the slot, the two pulse states right of the two): left in the art, and a selected slot "
                     "shows the slot as it is")
        return art, slot * 4, steps, notes
    sheet = list(slot)
    for shape, title in zip(looks, ("the bright flash", "the first pulse state", "the second pulse state")):
        l, t, r, b = box(shape)
        if (r - l, b - t) != (right - left, bottom - top):
            notes.append(f"{title} (x {l}-{r}, y {t}-{b}) isn't the slot's size ({right - left + 1} by "
                         f"{bottom - top + 1}): left in the art, and a selected slot shows the slot as it is")
            return art, slot * 4, steps, notes
        fx, fy = l - (left - x0), t - (top - y0)
        frame = [0] * (w * h)
        for i in shape:
            frame[(i // width - fy) * w + i % width - fx] = pixels[i]
            art[i] = 0
        sheet += frame
        steps.append(f"Cut {title} (x {l}-{r}, y {t}-{b}) into party_slot.png's next frame and cleared it from the "
                     "art")
    return art, sheet, steps, notes


def check_page(target, png, out, preview):
    entry = next(t for t in TARGETS if t[0] == target)
    _, title, _, sizes, files, _, _ = entry
    report = {"target": target, "title": title, "steps": [], "checks": [], "notes": [], "errors": [], "previews": [],
              "files": [], "unchanged": []}
    source = Path(png) if png else None
    if source is None:
        made = {file: read(ART / file) for file in files}
    else:
        try:
            width, height, pixels, colors = read(source)
        except (OSError, ValueError):
            report["errors"].append(f"{source.name} must be an indexed PNG (Aseprite: Sprite → Color Mode → Indexed), "
                                    "palette index 0 transparent")
            return finish(report)
        if (width, height) not in sizes:
            shown = " or ".join(f"{w} by {h}" for w, h in sizes)
            report["errors"].append(f"{source.name} is {width} by {height}; {title} must be {shown}")
            return finish(report)
        made = {}
        if target == "party":
            art, slot, steps, notes = party_slot_sheet(width, pixels)
            made["party_art.png"] = (width, height, art, colors)
            made["party_slot.png"] = (PARTY_SLOT[2], len(slot) // PARTY_SLOT[2], slot, colors)
            report["steps"] += steps
            report["notes"] += notes
        elif target == "pocket_marks" and width != POCKET_MARKS_WIDTH:
            dropped = sum(1 for y in range(height) for x in range(POCKET_MARKS_WIDTH, width) if pixels[y * width + x] % 16)
            cut = [pixels[y * width + x] for y in range(height) for x in range(POCKET_MARKS_WIDTH)]
            made["pocket_marks.png"] = (POCKET_MARKS_WIDTH, height, cut, colors)
            report["steps"].append(f"Cut to its left {POCKET_MARKS_WIDTH} by {height} (the game's sheet)"
                                   + (f"; x {POCKET_MARKS_WIDTH}-{width - 1} had {dropped} opaque pixels, left out"
                                      if dropped else ""))
        elif target == "party_menu" and width != PARTY_MENU_WIDTH:
            dropped = sum(1 for y in range(height) for x in range(PARTY_MENU_WIDTH, width)
                          if pixels[y * width + x] % 16)
            cut = [pixels[y * width + x] for y in range(height) for x in range(PARTY_MENU_WIDTH)]
            made["party_menu.png"] = (PARTY_MENU_WIDTH, height, cut, colors)
            report["steps"].append(f"Cut to its left {PARTY_MENU_WIDTH} by {height} (the button and the button "
                                   "pressed; the menu has no panel)"
                                   + (f"; x {PARTY_MENU_WIDTH}-{width - 1} had {dropped} opaque pixels, left out"
                                      if dropped else ""))
        elif target == "map_roamers" and cgear_pages.roamer_trio(width, height, pixels):
            top, size, count = cgear_pages.ROAMER_TRIO_ROW
            cut = [pixels[(top + y) * width + x] for y in range(size) for x in range(size * count)]
            dropped = sum(1 for v in pixels if v % 16) - sum(1 for v in cut if v % 16)
            made["map_roamers.png"] = (size * count, size, cut, colors)
            report["steps"].append(f"Cut its second row's {count} shapes ({size} by {size}, x 0-{size * count - 1}, y "
                                   f"{top}-{top + size - 1}) into the {size * count} by {size} sheet"
                                   + (f"; the {dropped} opaque pixels of the old silhouettes are left out"
                                      if dropped else ""))
        elif target == "map_marks" and height != MAP_MARKS_HEIGHT:
            made["map_marks.png"] = (width, MAP_MARKS_HEIGHT,
                                     list(pixels) + [0] * (width * (MAP_MARKS_HEIGHT - height)), colors)
            report["steps"].append(f"Made {MAP_MARKS_HEIGHT} high: rows {height}-{MAP_MARKS_HEIGHT - 1} (unused) "
                                   "left empty")
        else:
            made[files[0]] = (width, height, pixels, colors)
    temp = Path(tempfile.mkdtemp(prefix="cgear-import-"))
    tiles = {}
    paths = {}
    for file, (width, height, pixels, colors) in made.items():
        # The palette as the user's file has it, cut to the blocks of 16 the pixels use (at least one)
        used = max(pixels) // 16 + 1 if pixels else 1
        palette = colors[:max(16, used * 16)]
        data = write_indexed_png(width, height, bytes(pixels), palette)
        path = temp / file
        path.write_bytes(data)
        tiles[file] = check_piece(file, path, report)
        paths[file] = path
        report["notes"] += [f"{file}: {note}" for note in clear_places(target, width, pixels)]
        if source is not None and same_as_res(file, width, height, pixels, palette):
            report["unchanged"].append(file)
        elif out is not None and source is not None:
            out.mkdir(parents=True, exist_ok=True)
            (out / file).write_bytes(data)
            report["files"].append({"path": f"{ART_PATH}/{file}", "file": str(out / file)})
        made[file] = (width, height, pixels, palette + [(0, 0, 0)] * (256 - len(palette)))
    if target == "party" and None not in tiles.values():
        report["checks"].append(cgear_pages.party_total(tiles))
    # The Map's art, vignette and bottom layer share the page's budget: the three, the new file in place of res/'s (a
    # new art changes which cells of the others it covers; a new land or background, the bottom layer)
    if target in MAP_TARGETS and None not in tiles.values():
        try:
            bottom, notes = cgear_pages.map_bottom_report(paths)
            report["checks"].append(f"The bottom layer ({cgear_pages.MAP_LAND} mixed over {cgear_pages.MAP_BG}): "
                                    f"{bottom}")
            report["notes"] += notes
            line = cgear_pages.map_total(paths)
        except (cgear_pages.ArtError, ValueError) as error:
            report["errors"].append(str(error))
        else:
            (report["errors"] if "too many" in line else report["checks"]).append(line)
    if preview is not None:
        preview.mkdir(parents=True, exist_ok=True)
        if entry[2] == "page":
            try:
                (preview / "page.png").write_bytes(page_preview(target, made))
            except (cgear_pages.ArtError, ValueError) as error:
                report["errors"].append(str(error))
                return finish(report)
            report["previews"].append({"file": str(preview / "page.png"), "caption": "The touch screen",
                                       "width": 256, "height": 192})
        for file, (width, height, pixels, colors) in made.items():
            if entry[2] == "page" and file != "party_slot.png":
                continue
            name = file.replace(".png", "_piece.png")
            (preview / name).write_bytes(piece_preview(width, height, pixels, colors))
            report["previews"].append({"file": str(preview / name), "caption": file, "width": width,
                                       "height": height})
    return finish(report)


def check_button(target, png, out, preview, sheet=None):
    name = target[len("button_"):]
    report = {"target": target, "steps": [], "checks": [], "notes": [], "errors": [], "previews": [], "files": [],
              "unchanged": []}
    try:
        result, new_sheet = cgear_sprites.button_report(name, png, preview, sheet)
    except cgear_sprites.SpriteError as error:
        report["errors"].append(str(error))
        return finish(report)
    report["title"] = f"{result['title']} button"
    report["notes"] += result["notes"]
    if png is not None:
        report["steps"].append("Matched the icon's colors to the buttons' palette row (14.pal/15.pal row 0): "
                               + (", ".join(result["mapping"]) or "no colors"))
    report["checks"].append(result["message"])
    if preview is not None:
        for file, caption in (("boy.png", "Boy"), ("boy_pressed.png", "Boy, pressed"), ("girl.png", "Girl"),
                              ("girl_pressed.png", "Girl, pressed")):
            report["previews"].append({"file": str(preview / file), "caption": caption, "width": 32, "height": 32})
        (preview / "home.png").write_bytes(page_preview("home", {}, new_sheet))
        report["previews"].append({"file": str(preview / "home.png"), "caption": "On Home (the boy's colors)",
                                   "width": 256, "height": 192})
    if (png is not None or sheet is not None) and not result["changed"]:
        report["unchanged"].append(Path(SHEET_PATH).name)
    if out is not None and (png is not None or sheet is not None) and result["changed"]:
        out.mkdir(parents=True, exist_ok=True)
        new_sheet.save(out / "16.png")
        report["files"].append({"path": SHEET_PATH, "file": str(out / "16.png")})
    return finish(report)


def check_label(target, png, out, preview, sheets=None):
    """A marker's label (LABEL_TARGETS): matched to the label's palette row, written into every skin's sheet (from
    sheets, a folder with 19.png: that sheet's label, such as the last commit's)."""
    name = target[len("label_"):]
    report = {"target": target, "steps": [], "checks": [], "notes": [], "errors": [], "previews": [], "files": [],
              "unchanged": []}
    try:
        result, new_sheets = cgear_sprites.label_report(name, png, preview, sheets)
    except cgear_sprites.SpriteError as error:
        report["errors"].append(str(error))
        return finish(report)
    report["title"] = f"{result['title']}'s label"
    report["notes"] += result["notes"]
    if png is not None:
        report["steps"].append("Matched the label's colors to its palette row (14.pal/15.pal): "
                               + (", ".join(result["mapping"]) or "no colors"))
    report["checks"].append(result["message"])
    if preview is not None:
        width = result["size"][0]
        for file, caption, size in (("boy.png", "Boy (first skin)", 64), ("girl.png", "Girl (first skin)", 64),
                                    ("label.png", "The label", width)):
            report["previews"].append({"file": str(preview / file), "caption": caption, "width": size,
                                       "height": 64 if size == 64 else 16})
    if (png is not None or sheets is not None) and not result["changed"]:
        report["unchanged"] += [Path(path).name for path in SKIN_SHEET_PATHS]
    if out is not None and result["changed"]:
        out.mkdir(parents=True, exist_ok=True)
        for path, sheet in zip(SKIN_SHEET_PATHS, new_sheets):
            if bytes(sheet.pixels) != sheet.original:
                sheet.save(out / Path(path).name)
                report["files"].append({"path": path, "file": str(out / Path(path).name)})
    return finish(report)


def check_map_button(target, png, out, preview, sheet=None):
    """A Map round button's icon (MAP_BUTTON_TARGETS): matched to the buttons' palette row as Home's are, written into
    map_buttons.png at its place (from sheet: that file's icon, such as the last commit's)."""
    _, title, icon_name, _, _ = next(t for t in MAP_BUTTON_TARGETS if t[0] == target)
    report = {"target": target, "title": title, "steps": [], "checks": [], "notes": [], "errors": [], "previews": [],
              "files": [], "unchanged": []}
    size = cgear_pages.MAP_BUTTON_ICON
    left, top = cgear_pages.MAP_BUTTON_ICONS[icon_name]
    try:
        width, height, icons, colors = read(ART / cgear_pages.MAP_BUTTONS)
    except (OSError, ValueError):
        report["errors"].append(f"{cgear_pages.MAP_BUTTONS} can't be read")
        return finish(report)
    boy = cgear_sprites.read_palette(cgear_sprites.GRAPHICS / "14.pal")
    icon = None
    if png is not None:
        try:
            w, h, pixels, png_colors = read_indexed_png(png)
        except (OSError, ValueError):
            report["errors"].append("the icon must be an indexed PNG (Aseprite: Sprite → Color Mode → Indexed), index "
                                    "0 transparent")
            return finish(report)
        if (w, h) != (size, size):
            report["errors"].append(f"the icon must be {size} by {size}, not {w} by {h}")
            return finish(report)
        icon, mapping, notes = cgear_sprites.map_icon(pixels, png_colors, boy[:16])
        report["notes"] += notes
        report["steps"].append("Matched the icon's colors to the buttons' palette row (14.pal/15.pal row 0): "
                               + (", ".join(mapping) or "no colors"))
    elif sheet is not None:
        try:
            other_width, _, other, _ = read(sheet)
        except (OSError, ValueError):
            report["errors"].append(f"{Path(sheet).name} can't be read")
            return finish(report)
        icon = bytes(other[(top + y) * other_width + left + x] for y in range(size) for x in range(size))
    new = list(icons)
    if icon is not None:
        for y in range(size):
            for x in range(size):
                new[(top + y) * width + left + x] = icon[y * size + x]
        if not any(icon):
            report["notes"].append("the icon is all transparent: the button shows its plain circle")
    temp = Path(tempfile.mkdtemp(prefix="cgear-import-")) / cgear_pages.MAP_BUTTONS
    data = write_indexed_png(width, height, bytes(new), boy[:16])
    temp.write_bytes(data)
    try:
        frames, colours = cgear_pages.map_buttons(temp)
    except cgear_pages.ArtError as error:
        report["errors"].append(str(error))
        return finish(report)
    changed = new != list(icons)
    report["checks"].append(f"{title}: fits; it goes in {cgear_pages.MAP_BUTTONS} at ({left}, {top}), the pressed "
                            "button the same icon in the pressed row" if changed else f"{title}: as it is")
    if (png is not None or sheet is not None) and not changed:
        report["unchanged"].append(cgear_pages.MAP_BUTTONS)
    if out is not None and changed:
        out.mkdir(parents=True, exist_ok=True)
        (out / cgear_pages.MAP_BUTTONS).write_bytes(data)
        report["files"].append({"path": MAP_BUTTONS_PATH, "file": str(out / cgear_pages.MAP_BUTTONS)})
    if preview is not None:
        preview.mkdir(parents=True, exist_ok=True)
        for index, (file, caption) in enumerate((("boy.png", "Boy"), ("boy_pressed.png", "Boy, pressed"),
                                                 ("girl.png", "Girl"), ("girl_pressed.png", "Girl, pressed"))):
            (preview / file).write_bytes(write_indexed_png(32, 32, frames[icon_name],
                                                           colours[index * 16:index * 16 + 16]))
            report["previews"].append({"file": str(preview / file), "caption": caption, "width": 32, "height": 32})
        (preview / "map.png").write_bytes(page_preview("map", {}, buttons=temp))
        report["previews"].append({"file": str(preview / "map.png"), "caption": "On the Map page (the boy's colors)",
                                   "width": 256, "height": 192})
    return finish(report)


def finish(report):
    report["ok"] = not report["errors"]
    if report["errors"]:
        # Nothing is written from art that doesn't pass
        report["files"] = []
    if (report["ok"] and report["unchanged"] and not report["files"] and
            not any("nothing to write" in line for line in report["checks"])):
        report["checks"].append("The same as the game's files: nothing to write")
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("targets")
    command = commands.add_parser("check")
    command.add_argument("target")
    command.add_argument("--png", type=Path)
    command.add_argument("--out", type=Path)
    command.add_argument("--preview", type=Path)
    command.add_argument("--sheet", type=Path, help="a button's icon from this sheet instead of res/'s (16.png, or "
                         "map_buttons.png for a Map button; for a marker's label, a folder with 19.png)")
    args = parser.parse_args()
    if args.command == "targets":
        print(json.dumps(targets()))
        return
    names = [t["name"] for t in targets()]
    if args.target not in names:
        print(f"cgear_import.py: no target {args.target} (one of {', '.join(names)})", file=sys.stderr)
        sys.exit(2)
    if args.target.startswith("button_"):
        report = check_button(args.target, args.png, args.out, args.preview, args.sheet)
    elif args.target.startswith("label_"):
        report = check_label(args.target, args.png, args.out, args.preview, args.sheet)
    elif args.target.startswith("map_button_"):
        report = check_map_button(args.target, args.png, args.out, args.preview, args.sheet)
    else:
        report = check_page(args.target, args.png, args.out, args.preview)
    print(json.dumps(report))


if __name__ == "__main__":
    main()
