"""Exports the C-Gear's sprite pieces as PNGs to edit, and imports them back into res/graphics/c_gear.

The C-Gear's sprites are tiles in sheets four tiles wide (16.png for the clock, battery, buttons and lamps, and 19-28.png
for the five skins of each gender, which hold the five markers), cut up by cells (17.ncer for 16.png,
29.ncer for the skins). A sheet stores each object's tiles in a row, so an object narrower than the sheet comes out
scrambled. This tool writes each object of the cells as its own PNG, as it shows in game and in its palette row (14.pal,
the boy's; the girl's 15.pal differs in color only), and a preview of each cell with its objects stacked. Importing
writes the edited objects' tiles back into the sheets: only palette indices count, 0 transparent, 1-15 the row's
colors, and an object's PNG must keep its size.

The skins' markers are a 32 by 32 shape, different in each skin (`shape.png` in each skin's folder), under a label,
the same in all ten (`labels/red.png`, 48 by 16, and `yellow.png`, `blue.png`, `green.png` and `purple.png`, 32 by
16), imported into every skin. The red label is two objects, which the tool joins and splits. `label NAME --png PNG`
puts one label's art into all ten skins, its colors matched to the label's palette row as a button's are (the editor's
"Home marker labels"); it prints a JSON report and, with --preview DIR, writes the first skin's marker for each gender
and the label as mapped; --write saves the sheets.

Home's six side buttons (BUTTONS) are each a 16 by 16 icon over the buttons' shared circle, in palette row 0 of
14.pal/15.pal, and the same tiles in row 1 when pressed. `button NAME --png PNG` puts a 16 by 16 indexed PNG into a
button's icon: each color the PNG uses is matched to row 0's colors (to the DS's 5 bits an axis; its own index where
that index already has the color, else the first entry with it, else the nearest, which the report names), index 0
transparent. It prints a JSON report and, with --preview DIR, writes the button as the game shows it (boy.png,
boy_pressed.png, girl.png, girl_pressed.png, 32 by 32) and the icon as mapped (icon.png); --write saves the tiles.
Without --png it previews the button as it is. The editor's Graphics & Palettes → C-Gear page uses it.

    tools/paperwhite2/cgear_sprites.py export DIR
    tools/paperwhite2/cgear_sprites.py import DIR
    tools/paperwhite2/cgear_sprites.py buttons
    tools/paperwhite2/cgear_sprites.py button NAME [--png PNG | --sheet SHEET] [--preview DIR] [--write]
    tools/paperwhite2/cgear_sprites.py label NAME [--png PNG | --sheets DIR] [--preview DIR] [--write]
"""

import argparse
import json
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.nitro_2d import read_indexed_png, write_indexed_png  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
GRAPHICS = ROOT / "res/graphics/c_gear"
OBJ_SIZES = {(0, 0): (8, 8), (0, 1): (16, 16), (0, 2): (32, 32), (0, 3): (64, 64), (1, 0): (16, 8), (1, 1): (32, 8),
             (1, 2): (32, 16), (1, 3): (64, 32), (2, 0): (8, 16), (2, 1): (8, 32), (2, 2): (16, 32), (2, 3): (32, 64)}
SKIN_COUNT = 5

# What each of 16.png's cells is, by the animations of c_gear_sw.c that show it
MAIN_CELLS = {
    1: "title", 2: "notice_connected", 3: "notice_connected", 4: "notice_connected",
    **{c: "notice_mission" for c in range(5, 22)},
    22: "power", 25: "power_pressed", 23: "help", 26: "help_pressed", 24: "edit", 27: "edit_pressed",
    28: "radar", 29: "radar", 30: "radar_pressed",
    31: "battery_dsi", 32: "battery_dsi", 33: "battery_dsi", 34: "battery_dsi", 35: "battery_unused",
    36: "battery_ds", 37: "battery_ds",
    **{c: "clock_digit" for c in range(38, 48)},
    48: "clock_am", 49: "clock_am_blink", 50: "clock_pm", 51: "clock_pm_blink", 52: "log",
    53: "marker_base_ir", 54: "lamp_ir", 55: "lamp_ir", 56: "marker_base_wireless", 57: "lamp_wireless",
    58: "lamp_wireless", 59: "marker_base_online", 60: "lamp_online", 61: "lamp_online", 62: "touch",
    63: "marker_base_green", 64: "lamp_green", 65: "lamp_green", 66: "marker_base_purple", 67: "lamp_purple",
    68: "lamp_purple", 69: "trainer_card", 70: "trainer_card_pressed", 71: "xtransceiver", 72: "xtransceiver_pressed",
    73: "options", 74: "options_pressed",
}
SKIN_CELLS = {1: "red", 2: "yellow", 3: "blue", 4: "green", 5: "purple"}

# Home's side buttons (src/ov079/c_gear_sw.c's sActorData): name, title, where it is, its cell and its pressed cell in
# 17.ncer. A cell's first object is the 16 by 16 icon, its second the 32 by 32 circle all six share; the pressed cell
# is the same objects in palette row 1
BUTTONS = [
    ("edit", "Edit", "right, top (236, 70)", 24, 27),
    ("wallpaper", "Toggle wallpaper", "right, middle (240, 96)", 23, 26),
    ("options", "Options", "right, bottom (236, 121)", 73, 74),
    ("trainer_card", "Trainer Card", "left, top (19, 70)", 69, 70),
    ("xtransceiver", "Xtransceiver", "left, middle (15, 96)", 71, 72),
    ("save", "Save", "left, bottom (19, 121)", 22, 25),
]
# Each button's middle on the screen (SIDE_BUTTON_* in c_gear_sw.c)
BUTTON_CENTRES = {"edit": (236, 70), "wallpaper": (240, 96), "options": (236, 121), "trainer_card": (19, 70),
                  "xtransceiver": (15, 96), "save": (19, 121)}
ICON_SIZE = 16


def read_cells(path):
    """Returns each cell's objects as (x, y, width, height, tile, palette, hflip, vflip)."""
    data = path.read_bytes()
    count, attr, offset = struct.unpack_from("<HHI", data, 0x18)
    base = 0x18 + offset
    entry = 16 if attr & 1 else 8
    oams = base + count * entry
    cells = []
    for cell in range(count):
        n, _, oam = struct.unpack_from("<HHI", data, base + cell * entry)
        objects = []
        for i in range(n):
            a0, a1, a2 = struct.unpack_from("<HHH", data, oams + oam + i * 6)
            y = (a0 & 0xFF) - (256 if a0 & 0x80 else 0)
            x = (a1 & 0x1FF) - (512 if a1 & 0x100 else 0)
            width, height = OBJ_SIZES[(a0 >> 14, a1 >> 14)]
            objects.append((x, y, width, height, a2 & 0x3FF, a2 >> 12, bool(a1 & 0x1000), bool(a1 & 0x2000)))
        cells.append(objects)
    return cells


def read_palette(path):
    values = path.read_text().split()
    return [tuple(int(v) for v in values[3 + i * 3:6 + i * 3]) for i in range(int(values[2]))]


class Sheet:
    """A sheet of 4bpp OBJ tiles, four tiles wide, as its PNG stores them."""

    def __init__(self, path):
        self.path = path
        self.width, self.height, pixels, self.colors = read_indexed_png(path)
        self.pixels = bytearray(pixels)
        self.original = bytes(pixels)

    def _offset(self, tile, x, y):
        across = self.width // 8
        return (tile // across * 8 + y) * self.width + tile % across * 8 + x

    def get(self, tile, x, y):
        return self.pixels[self._offset(tile, x, y)]

    def set(self, tile, x, y, value):
        self.pixels[self._offset(tile, x, y)] = value

    def save(self, path=None):
        """Writes the sheet if it changed (to path, or where it was read from); whether it wrote."""
        if bytes(self.pixels) != self.original:
            (path or self.path).write_bytes(write_indexed_png(self.width, self.height, bytes(self.pixels), self.colors))
            return True
        return False


def object_tile(tile, width, x, y):
    """Returns the tile and the pixel in it of an object's pixel (OBJ tiles are in rows, one-dimensional mapping)."""
    return tile + y // 8 * (width // 8) + x // 8, x % 8, y % 8


def resources():
    """Yields each sheet's folder name, sheet, cells and names of cells."""
    yield "main", GRAPHICS / "16.png", GRAPHICS / "17.ncer", MAIN_CELLS
    for gender, sex in enumerate(("boy", "girl")):
        for skin in range(SKIN_COUNT):
            yield (f"skin_{sex}_{skin + 1}", GRAPHICS / f"{19 + gender * SKIN_COUNT + skin}.png", GRAPHICS / "29.ncer",
                   SKIN_CELLS)


def pieces(folder, cells, names):
    """Returns each distinct piece of the named cells, by first use: where its PNG goes (relative to the export), its
    objects as (x in the piece, width, height, tile), its size and its palette row. A piece is one object, but for the
    skins' labels, which are a cell's objects 16 high side by side, the same in every skin, and their shapes."""
    seen = set()
    found = []
    for cell, objects in enumerate(cells):
        if cell not in names:
            continue
        if folder.startswith("skin_"):
            groups = [(Path("labels") / f"{names[cell]}.png", [o for o in objects if o[3] == 16])]
            groups += [(Path(folder) / "shape.png", [o]) for o in objects if o[3] != 16]
        else:
            groups = [(Path(folder) / f"{names[cell]}_t{o[4]:03d}_{o[2]}x{o[3]}.png", [o]) for o in objects]
        for path, objs in groups:
            key = tuple((o[4], o[2], o[3]) for o in objs)
            if not objs or key in seen:
                continue
            seen.add(key)
            left = min(o[0] for o in objs)
            width = max(o[0] + o[2] for o in objs) - left
            height = max(o[3] for o in objs)
            parts = [(o[0] - left, o[2], o[3], o[4]) for o in objs]
            found.append((path, parts, width, height, objs[0][5]))
    return found


def export(out):
    colors = read_palette(GRAPHICS / "14.pal")
    for folder, sheet_path, cells_path, names in resources():
        sheet = Sheet(sheet_path)
        cells = read_cells(cells_path)
        target = out / folder
        (target / "preview").mkdir(parents=True, exist_ok=True)
        (out / "labels").mkdir(exist_ok=True)
        for path, parts, width, height, palette in pieces(folder, cells, names):
            pixels = bytearray(width * height)
            for left, w, h, tile in parts:
                for y in range(h):
                    for x in range(w):
                        pixels[y * width + left + x] = sheet.get(*object_tile(tile, w, x, y))
            row = colors[palette * 16:palette * 16 + 16]
            (out / path).write_bytes(write_indexed_png(width, height, bytes(pixels), row))
        for cell, objects in enumerate(cells):
            if cell not in names or not objects:
                continue
            left = min(o[0] for o in objects)
            top = min(o[1] for o in objects)
            width = max(o[0] + o[2] for o in objects) - left
            height = max(o[1] + o[3] for o in objects) - top
            pixels = bytearray(width * height)
            # The first object is in front
            for x0, y0, w, h, tile, palette, hflip, vflip in reversed(objects):
                for y in range(h):
                    for x in range(w):
                        value = sheet.get(*object_tile(tile, w, w - 1 - x if hflip else x, h - 1 - y if vflip else y))
                        if value:
                            pixels[(y0 - top + y) * width + x0 - left + x] = palette * 16 + value
            (target / "preview" / f"cell{cell:02d}_{names[cell]}.png").write_bytes(
                write_indexed_png(width, height, bytes(pixels), colors))
    print(f"Exported to {out}")


def import_(source):
    for folder, sheet_path, cells_path, names in resources():
        sheet = Sheet(sheet_path)
        written = {}
        for path, parts, width, height, _ in pieces(folder, read_cells(cells_path), names):
            path = source / path
            if not path.exists():
                continue
            w, h, pixels, _ = read_indexed_png(path)
            if (w, h) != (width, height):
                sys.exit(f"{path}: is {w}x{h}, must stay {width}x{height}")
            # A marker's colors 1-3 are its base ring's, which the C-Gear recolors by the ring the marker is on
            if path.parent.name == "labels" and folder == "skin_boy_1" and any(v & 15 in (1, 2, 3) for v in pixels):
                print(f"Note: {path.name} uses colors 1-3, which follow the ring's color; the label's own are 10-12")
            for left, pw, ph, tile in parts:
                for y in range(ph):
                    for x in range(pw):
                        place = object_tile(tile, pw, x, y)
                        value = pixels[y * width + left + x] & 15
                        if written.get(place, value) != value:
                            sys.exit(f"{path}: tile {place[0]} is shared with another piece and they differ")
                        written[place] = value
                        sheet.set(*place, value)
        if sheet.save():
            print(f"Updated {sheet_path.relative_to(ROOT)}")


def to_5bit(color):
    return tuple(v >> 3 for v in color[:3])


class SpriteError(Exception):
    pass


def map_icon(pixels, colors, row):
    """An icon's pixels as indices of the palette row (16 colors), what each index became, and a note for each color
    with no exact match: index 0 stays transparent; any other color takes its own index where the row has that color
    there, else the row's first entry with the color (1-15, on the DS's 5 bits an axis), else the nearest one."""
    target = [to_5bit(c) for c in row]
    colors = list(colors) + [(0, 0, 0)] * 256
    mapping, shown, notes = {0: 0}, [], []
    for value in sorted(set(pixels) - {0}):
        color = to_5bit(colors[value])
        hex_color = "#%02x%02x%02x" % tuple(colors[value][:3])
        if value < 16 and target[value] == color:
            mapping[value] = value
        else:
            exact = next((i for i in range(1, 16) if target[i] == color), None)
            if exact is not None:
                mapping[value] = exact
            else:
                mapping[value] = min(range(1, 16), key=lambda i: sum((a - b) ** 2 for a, b in zip(target[i], color)))
                notes.append(f"index {value} {hex_color} has no match in the buttons' palette: it takes entry "
                             f"{mapping[value]} (#%02x%02x%02x), the nearest" % tuple(row[mapping[value]][:3]))
        shown.append(f"{value} {hex_color} → {mapping[value]}")
    return bytes(mapping[v] for v in pixels), shown, notes


def button_entry(name):
    entry = next((b for b in BUTTONS if b[0] == name), None)
    if entry is None:
        raise SpriteError(f"no button {name} (one of {', '.join(b[0] for b in BUTTONS)})")
    return entry


def cell_pixels(sheet, objects, size=32):
    """A cell's pixels as the game shows it, size by size from its top left (-size / 2, -size / 2), each its palette
    row * 16 + its color (0 clear); the first object in front."""
    pixels = bytearray(size * size)
    half = size // 2
    for x0, y0, w, h, tile, palette, hflip, vflip in reversed(objects):
        for y in range(h):
            for x in range(w):
                value = sheet.get(*object_tile(tile, w, w - 1 - x if hflip else x, h - 1 - y if vflip else y))
                if value and 0 <= y0 + half + y < size and 0 <= x0 + half + x < size:
                    pixels[(y0 + half + y) * size + x0 + half + x] = palette * 16 + value
    return bytes(pixels)


def render_cell(sheet, objects, colors):
    """A cell as the game shows it, 32 by 32 from its top left (-16, -16), as an indexed PNG in all of colors."""
    return write_indexed_png(32, 32, cell_pixels(sheet, objects), colors)


def button_report(name, png=None, preview=None, source_sheet=None):
    """A side button with a new icon from png (or, from source_sheet, the icon that sheet has, such as the last
    commit's), or as it is: a report (title, the colors' mapping, notes, whether it changes, a message) and the sheet
    with the icon in it. With preview, writes the button normal and pressed in the boy's and the girl's palettes and
    the icon as mapped."""
    _, title, _, cell, pressed = button_entry(name)
    sheet = Sheet(GRAPHICS / "16.png")
    cells = read_cells(GRAPHICS / "17.ncer")
    tile = cells[cell][0][4]
    boy = read_palette(GRAPHICS / "14.pal")
    girl = read_palette(GRAPHICS / "15.pal")
    report = {"button": name, "title": title, "mapping": [], "notes": []}
    icon = None
    if png is not None:
        try:
            width, height, pixels, colors = read_indexed_png(png)
        except (OSError, ValueError):
            raise SpriteError("the icon must be an indexed PNG (Aseprite: Sprite → Color Mode → Indexed), index 0 "
                              "transparent") from None
        if (width, height) != (ICON_SIZE, ICON_SIZE):
            raise SpriteError(f"the icon must be {ICON_SIZE} by {ICON_SIZE}, not {width} by {height}")
        icon, report["mapping"], report["notes"] = map_icon(pixels, colors, boy[:16])
    elif source_sheet is not None:
        other = Sheet(source_sheet)
        if (tile + 4) * 64 > other.width * other.height:
            raise SpriteError(f"{source_sheet.name} has no tiles {tile}-{tile + 3}")
        icon = bytes(other.get(*object_tile(tile, ICON_SIZE, x, y)) for y in range(ICON_SIZE) for x in range(ICON_SIZE))
    if icon is not None:
        for y in range(ICON_SIZE):
            for x in range(ICON_SIZE):
                sheet.set(*object_tile(tile, ICON_SIZE, x, y), icon[y * ICON_SIZE + x])
        if not any(icon):
            report["notes"].append("the icon is all transparent: the button shows its plain circle")
    current = bytes(sheet.get(*object_tile(tile, ICON_SIZE, x, y)) for y in range(ICON_SIZE) for x in range(ICON_SIZE))
    if preview is not None:
        preview.mkdir(parents=True, exist_ok=True)
        for sex, colors in (("boy", boy), ("girl", girl)):
            (preview / f"{sex}.png").write_bytes(render_cell(sheet, cells[cell], colors))
            (preview / f"{sex}_pressed.png").write_bytes(render_cell(sheet, cells[pressed], colors))
        (preview / "icon.png").write_bytes(write_indexed_png(ICON_SIZE, ICON_SIZE, current, boy[:16]))
    others = [b[1] for b in BUTTONS if b[0] != name and cells[b[3]][0][4] == tile]
    if others:
        report["notes"].append(f"its tiles are shared with {', '.join(others)}, which change too")
    report["changed"] = bytes(sheet.pixels) != sheet.original
    if icon is None:
        report["message"] = f"{title}: as it is (16.png's tiles {tile}-{tile + 3})"
    elif not report["changed"]:
        report["message"] = f"{title}: the same as the game's icon; nothing to write"
    else:
        report["message"] = (f"{title}: fits; it goes in res/graphics/c_gear/16.png's tiles {tile}-{tile + 3}, the "
                             "pressed button the same tiles in palette row 1")
    return report, sheet


# The markers' labels (each marker's objects 16 high in 29.ncer's cell), the same in all ten skins: name, title, what
# Home's marker opens (src/ov079/c_gear_sw.c's sMarkerActions)
LABELS = [
    ("red", "Red marker", "the Pokédex"),
    ("yellow", "Yellow marker", "the bag"),
    ("blue", "Blue marker", "the party"),
    ("green", "Green marker", "the Medal Box"),
    ("purple", "Purple marker", "the Town Map"),
]


def label_report(name, png=None, preview=None, source_dir=None):
    """A marker's label with new art from png (or, from source_dir, the label its 19.png has, such as the last
    commit's), or as it is: a report (title, the colors' mapping onto the label's palette row, notes, whether it
    changes, a message) and the ten skins' sheets with the label in them. The label is the same in every skin; its
    colors 1-3 follow the ring's color, its own are 9-15. With preview, writes the marker of the first skin of each
    gender, 64 by 64 around its middle, and the label as mapped."""
    entry = next((label for label in LABELS if label[0] == name), None)
    if entry is None:
        raise SpriteError(f"no label {name} (one of {', '.join(label[0] for label in LABELS)})")
    _, title, opens = entry
    cell = next(c for c, n in SKIN_CELLS.items() if n == name)
    cells = read_cells(GRAPHICS / "29.ncer")
    objects = [o for o in cells[cell] if o[3] == 16]
    left = min(o[0] for o in objects)
    width = max(o[0] + o[2] for o in objects) - left
    palette = objects[0][5]
    boy = read_palette(GRAPHICS / "14.pal")
    girl = read_palette(GRAPHICS / "15.pal")
    row = boy[palette * 16:palette * 16 + 16]
    sheets = [Sheet(sheet_path) for _, sheet_path, _, _ in list(resources())[1:]]
    report = {"label": name, "title": title, "mapping": [], "notes": [], "size": [width, 16]}

    def read_label(sheet):
        pixels = bytearray(width * 16)
        for x0, _, w, h, tile, _, _, _ in objects:
            for y in range(h):
                for x in range(w):
                    pixels[y * width + x0 - left + x] = sheet.get(*object_tile(tile, w, x, y))
        return bytes(pixels)

    label = None
    if png is not None:
        try:
            w, h, pixels, colors = read_indexed_png(png)
        except (OSError, ValueError):
            raise SpriteError("the label must be an indexed PNG (Aseprite: Sprite → Color Mode → Indexed), index 0 "
                              "transparent") from None
        if (w, h) != (width, 16):
            raise SpriteError(f"the label must be {width} by 16, not {w} by {h}")
        label, report["mapping"], report["notes"] = map_icon(pixels, colors, row)
        if any(v in (1, 2, 3) for v in label):
            report["notes"].append("it uses colors 1-3, which follow the ring's color; the label's own are 9-15")
    elif source_dir is not None:
        source = Path(source_dir) / sheets[0].path.name
        if not source.exists():
            raise SpriteError(f"{source} is missing")
        label = read_label(Sheet(source))
    if label is not None:
        for sheet in sheets:
            for x0, _, w, h, tile, _, _, _ in objects:
                for y in range(h):
                    for x in range(w):
                        sheet.set(*object_tile(tile, w, x, y), label[y * width + x0 - left + x])
    current = read_label(sheets[0])
    if preview is not None:
        preview.mkdir(parents=True, exist_ok=True)
        for sex, sheet, colors in (("boy", sheets[0], boy), ("girl", sheets[SKIN_COUNT], girl)):
            (preview / f"{sex}.png").write_bytes(write_indexed_png(64, 64, cell_pixels(sheet, cells[cell], 64), colors))
        (preview / "label.png").write_bytes(write_indexed_png(width, 16, current, row))
    report["changed"] = any(bytes(sheet.pixels) != sheet.original for sheet in sheets)
    tiles = ", ".join(f"{o[4]}-{o[4] + o[2] // 8 * 2 - 1}" for o in objects)
    if label is None:
        report["message"] = f"{title}'s label ({opens}): as it is (tiles {tiles} of 19-28.png)"
    elif not report["changed"]:
        report["message"] = f"{title}'s label: the same as the game's; nothing to write"
    else:
        report["message"] = (f"{title}'s label ({opens}): fits; it goes in tiles {tiles} of every skin's sheet "
                             f"(res/graphics/c_gear/19-28.png), in palette row {palette}")
    return report, sheets


def button(name, png=None, preview=None, write=False, source_sheet=None):
    """button_report() printed as JSON, the sheet saved with write."""
    try:
        report, sheet = button_report(name, png, preview, source_sheet)
    except SpriteError as error:
        sys.exit(f"cgear_sprites.py: {error}")
    report["written"] = bool(write and report["changed"] and sheet.save())
    print(json.dumps(report))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("export").add_argument("dir", type=Path)
    commands.add_parser("import").add_argument("dir", type=Path)
    commands.add_parser("buttons")
    command = commands.add_parser("button")
    command.add_argument("name")
    command.add_argument("--png", type=Path)
    command.add_argument("--preview", type=Path)
    command.add_argument("--write", action="store_true")
    command.add_argument("--sheet", type=Path, help="the button's icon from this sheet (such as the last commit's)")
    command = commands.add_parser("label")
    command.add_argument("name")
    command.add_argument("--png", type=Path)
    command.add_argument("--preview", type=Path)
    command.add_argument("--write", action="store_true")
    command.add_argument("--sheets", type=Path, help="the label from this folder's 19.png (such as the last commit's)")
    args = parser.parse_args()
    if args.action == "export":
        export(args.dir)
    elif args.action == "import":
        import_(args.dir)
    elif args.action == "buttons":
        print(json.dumps([{"name": n, "title": t, "place": p} for n, t, p, _, _ in BUTTONS]))
    elif args.action == "label":
        try:
            report, sheets = label_report(args.name, args.png, args.preview, args.sheets)
        except SpriteError as error:
            sys.exit(f"cgear_sprites.py: {error}")
        report["written"] = bool(args.write and report["changed"] and any([sheet.save() for sheet in sheets]))
        print(json.dumps(report))
    else:
        button(args.name, args.png, args.preview, args.write, args.sheet)


if __name__ == "__main__":
    main()
