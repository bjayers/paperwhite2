#!/usr/bin/env python3
"""Imports the user's C-Gear art as it comes from the image editor: a page's working file, a marks sheet or a Home side
button's 16 by 16 icon, into the files of res/ the build packs (the editor's Graphics & Palettes → C-Gear page).

Each target (TARGETS) takes one PNG and does the mechanical steps the files need: Party's working file holds the slot's
hexagon, which the game takes as party_slot.png (cut out of x 24-127, y 32-71 and cleared from the art); the user's
pocket_marks.png may be 160 wide, of which the game's is the left 120. Then it runs the build's own checks
(cgear_pages.py: the palette blocks, the theme and text slots, each piece's tile budget) and the places the README asks
to keep clear, and writes previews: the page as the touch screen shows it (over the grid or Home's rings, Party's
slots blended over the grid, the Map's land over its background, the bezel on top) and the pieces at 1:1. A Home
button's icon goes through cgear_sprites.py's mapping onto the buttons' palette row, with the button normal and pressed
in the boy's and the girl's palettes.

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
# Where the game puts the slots' frames on the screen (x 24 and 128, y 37, 77 and 117)
PARTY_SLOTS = [(x, 37 + row * 40) for row in range(3) for x in (24, 128)]
POCKET_MARKS_WIDTH = 120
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
     "The Party page with one slot's hexagon drawn at x 24-127, y 32-71: the hexagon becomes party_slot.png (put at "
     "each slot, blended over the grid) and is cleared from the art."),
    ("pocket", "Pocket", "page", [(256, 192)], ["pocket_art.png"], ["c-gear-pocket", "pocket_art", "pocket"],
     "The Pocket page, its tab lit, with the pockets' buttons; the hexagons and the grid show where it is "
     "transparent."),
    ("map", "Map", "page", [(256, 192)], ["map_art.png"], ["c-gear-map", "map_art", "map"],
     "The Map page, its tab lit, with the map's routes and circles; the land (map_land.png) and the background "
     "(map_bg.png) show where it is transparent."),
    ("map_land", "Map land", "page", [(256, 192)], ["map_land.png"], ["c-gear-map-bkg", "map_land", "map-land"],
     "The Map page's land and sea, under the map's art and blended over its background; the cells the art's opaque "
     "bars cover are left out when it packs."),
    ("map_bg", "Map background", "page", [(256, 192)], ["map_bg.png"], ["c-gear-map-bg", "map_bg", "map-bg"],
     "The Map page's still background (in place of the other pages' grid), under the land, which is blended over it: "
     "one palette, every pixel drawn; the cells the art's opaque bars cover are left out when it packs."),
    ("map_button", "Map's Fly button", "page", [(256, 192)], ["map_marks.png"],
     ["c-gear-map-button", "map-button", "map_button"],
     "The Fly button drawn at its place on the screen, normal at x 0-31 and in the fly mode at x 32-63, y 83-106: "
     "both are cut into map_marks.png's first 64 by 24 (the sheet takes this file's palette)."),
    ("loading", "Loading", "page", [(256, 192)], ["loading.png"], ["c-gear-loading", "c-gear-load", "loading"],
     "Shown over the next page's art while the pages change; keep it transparent over the status bar."),
    ("dexnav_marks", "DexNav marks", "piece", [(64, 32)], ["dexnav_marks.png"], ["dexnav_marks", "dexnav-marks"],
     "The DexNav's cursor, arrows and star."),
    ("pocket_marks", "Pocket marks", "piece", [(120, 32), (160, 32)], ["pocket_marks.png"],
     ["pocket_marks", "pocket-marks"],
     "Pocket's two hexagons and arrows; a sheet 160 wide is cut to its left 120 (the game's)."),
    ("grid", "Pages' grid", "piece", [(256, 256)], ["grid.png"], ["grid"],
     "The scrolling background of DexNav, Party, Pocket and Map; it must repeat with a period that divides 256."),
    ("map_marks", "Map marks", "piece", [(128, 56), (128, 24)], ["map_marks.png"], ["map_marks", "map-marks"],
     "The Map page's sprites: the Fly button and its fly mode look, the player marker and the visited fills; rows "
     "24-55 are reserved for the Local/Regional map toggle (not used yet). A sheet 24 high is made 56 with them empty."),
    ("map_roamers", "Map roamers", "piece", [(64, 32)], ["map_roamers.png"], ["roamers", "map_roamers", "map-roamers"],
     "The roamers' three silhouettes in index 1 (bird, beast, force of nature) and their colours in the palette's "
     "2-7; indices 8-15 are free for outlines and shading every roamer shares."),
]
# The Fly button in the user's working file (C-Gear-Map-button.png): normal and in the fly mode side by side at its
# place on the screen, cut into map_marks.png's (0, 0)
MAP_BUTTON = (0, 83, 64, 24)
# The Map page's targets: the art over the land (blended) over the background, the Fly button at its place
MAP_TARGETS = ("map", "map_land", "map_bg", "map_button")
# map_marks.png's height (cgear_pages.py's SPRITES): rows 24 on are reserved for the Local/Regional map toggle
MAP_MARKS_HEIGHT = 56
# The Map page's land over its background (MAP_LAND_EVA and MAP_LAND_EVB in
# src/paperwhite2/ov082/paperwhite2_cgear_pages.c): 14 sixteenths of the land and 4 of the background
MAP_LAND_BLEND = (14, 4)
BUTTON_TARGETS = [(f"button_{name}", title, place) for name, title, place, _, _ in cgear_sprites.BUTTONS]
BUTTON_HINTS = {"edit": ["edit"], "wallpaper": ["wallpaper", "help", "picture"], "save": ["save", "power"],
                "trainer_card": ["trainerid", "trainer_card", "trainer-card", "trainercard"],
                "follower": ["follower"], "options": ["settings", "options"]}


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


def page_preview(target, pieces, sheet=None):
    """The page as the touch screen shows it, from the pieces (file -> (width, height, pixels, colors)), the others
    from res/; Home with its side buttons (from sheet, else 16.png as it is)."""
    def get(file):
        return pieces[file] if file in pieces else read(ART / file)

    canvas = Canvas(256, 192)
    if target in MAP_TARGETS:
        canvas.draw(*get("map_bg.png"))
        width, height, pixels, colors = get("map_land.png")
        art = pieces.get("map_art.png")
        covered = cgear_pages.map_land_packed(pixels, None if art is None else art_png(art))
        canvas.draw(width, height, covered, colors, blend=MAP_LAND_BLEND)
        canvas.draw(*get("map_art.png"))
        width, height, pixels, colors = get("map_marks.png")
        button = [pixels[y * width + x] for y in range(24) for x in range(32)]
        canvas.draw(32, 24, button, colors, MAP_BUTTON[0], MAP_BUTTON[1])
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
    else:
        canvas.draw(*get("grid.png"))
    if target == "party":
        width, height, pixels, colors = get("party_slot.png")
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


def art_png(piece):
    """A piece (width, height, pixels, colors) as a PNG file in a scratch folder, for the build's readers."""
    width, height, pixels, colors = piece
    path = Path(tempfile.mkdtemp(prefix="cgear-import-")) / "map_art.png"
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
        except (cgear_pages.ArtError, ValueError) as error:
            report["errors"].append(str(error))
            return None
        report["checks"].append(f"{file}: {len(piece[6])} sprites, {piece[3]} palette{'s' if piece[3] > 1 else ''}")
        return len(piece[6])
    try:
        _, tiles, palettes = cgear_pages.pack_piece(piece, path, art_path)
    except (cgear_pages.ArtError, ValueError) as error:
        report["errors"].append(str(error).replace(path.name, file) if path.name != file else str(error))
        return None
    if file in cgear_pages.MAP_PIECES:
        report["checks"].append(f"{file}: {tiles} tiles ({piece[3]} by default, any split of the Map's "
                                f"{cgear_pages.MAP_BUDGET}), {palettes} of {piece[4]} palettes")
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
            x0, y0, w, h = PARTY_SLOT
            slot = [pixels[(y0 + y) * width + x0 + x] for y in range(h) for x in range(w)]
            art = list(pixels)
            for y in range(y0, y0 + h):
                for x in range(x0, x0 + w):
                    art[y * width + x] = 0
            made["party_art.png"] = (width, height, art, colors)
            made["party_slot.png"] = (w, h, slot, colors)
            report["steps"].append(f"Cut the slot's hexagon out of x {x0}-{x0 + w - 1}, y {y0}-{y0 + h - 1} into "
                                   "party_slot.png (104 by 40) and cleared it from the art")
            if not any(v % 16 for v in slot):
                report["notes"].append("the slot's place (x 24-127, y 32-71) is empty: party_slot.png would be "
                                       "blank, so a Pokémon's slot shows no frame")
        elif target == "pocket_marks" and width != POCKET_MARKS_WIDTH:
            dropped = sum(1 for y in range(height) for x in range(POCKET_MARKS_WIDTH, width) if pixels[y * width + x] % 16)
            cut = [pixels[y * width + x] for y in range(height) for x in range(POCKET_MARKS_WIDTH)]
            made["pocket_marks.png"] = (POCKET_MARKS_WIDTH, height, cut, colors)
            report["steps"].append(f"Cut to its left {POCKET_MARKS_WIDTH} by {height} (the game's sheet)"
                                   + (f"; x {POCKET_MARKS_WIDTH}-{width - 1} had {dropped} opaque pixels, left out"
                                      if dropped else ""))
        elif target == "map_marks" and height != MAP_MARKS_HEIGHT:
            made["map_marks.png"] = (width, MAP_MARKS_HEIGHT,
                                     list(pixels) + [0] * (width * (MAP_MARKS_HEIGHT - height)), colors)
            report["steps"].append(f"Made {MAP_MARKS_HEIGHT} high: rows {height}-{MAP_MARKS_HEIGHT - 1} (the "
                                   "Local/Regional map toggle's, reserved) left empty")
        elif target == "map_button":
            x0, y0, w, h = MAP_BUTTON
            sheet_width, sheet_height, sheet, _ = read(ART / "map_marks.png")
            # A sheet of the first layout (24 high) gets the reserved toggle's rows, empty
            sheet = list(sheet) + [0] * (sheet_width * max(0, MAP_MARKS_HEIGHT - sheet_height))
            sheet_height = max(sheet_height, MAP_MARKS_HEIGHT)
            for y in range(h):
                for x in range(w):
                    sheet[y * sheet_width + x] = pixels[(y0 + y) * width + x0 + x]
            outside = sum(1 for y in range(height) for x in range(width)
                          if pixels[y * width + x] % 16 and not (x0 <= x < x0 + w and y0 <= y < y0 + h))
            made["map_marks.png"] = (sheet_width, sheet_height, sheet, colors)
            report["steps"].append(f"Cut x {x0}-{x0 + w - 1}, y {y0}-{y0 + h - 1} (the button normal and in the fly "
                                   "mode) into map_marks.png's first 64 by 24, with this file's palette"
                                   + (f"; {outside} opaque pixels outside it, left out" if outside else ""))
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
    # The Map's art, land and background share the page's budget: the three, the new file in place of res/'s (a new art
    # changes which of the land's and the background's cells it covers)
    if target in MAP_TARGETS and target != "map_button" and None not in tiles.values():
        try:
            line = cgear_pages.map_total(paths)
        except (cgear_pages.ArtError, ValueError) as error:
            report["errors"].append(str(error))
        else:
            (report["errors"] if "too many" in line else report["checks"]).append(line)
    if preview is not None:
        preview.mkdir(parents=True, exist_ok=True)
        if entry[2] == "page":
            (preview / "page.png").write_bytes(page_preview(target, made))
            if target == "map_button":
                width, height, pixels, colors = made["map_marks.png"]
                name = "map_marks_piece.png"
                (preview / name).write_bytes(piece_preview(width, height, pixels, colors))
                report["previews"].append({"file": str(preview / name), "caption": "map_marks.png", "width": width,
                                           "height": height})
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
    command.add_argument("--sheet", type=Path, help="a Home button's icon from this sheet instead of res/'s 16.png")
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
    else:
        report = check_page(args.target, args.png, args.out, args.preview)
    print(json.dumps(report))


if __name__ == "__main__":
    main()
