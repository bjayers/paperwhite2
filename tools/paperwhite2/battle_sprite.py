#!/usr/bin/env python3
"""Paper White 2: export a battle sprite's art to edit, and import it back, keeping its rig (the editor's Pokémon page,
Art; docs/paperwhite2/design/battle-sprites.md section 14).

    battle_sprite.py export SPECIES [--form N] OUT.zip
    battle_sprite.py check SPECIES [--form N] [FILE...] [--stills-from-sheets]
    battle_sprite.py import SPECIES [--form N] FILE... [--stills-from-sheets]
    battle_sprite.py walking-check|walking-import SPECIES [--form N] [--sheet OBJ_CODE] [--rows ROW,...] PNG [PAL]
    battle_sprite.py walking-check|walking-import SPECIES [--form N] --female PNG [PAL]   (a female row of her own)
    battle_sprite.py walking-new SPECIES [--form N] [--frames 6|8] [--template current|blank] [--write]
        a walking sheet of its own, to draw in the Sprite Editor, for a species whose followers show another's
        (plan_new_sheet): the code, the sheet on its battle palette, and the rows pointed at it

SPECIES is a species' directory in res/pokemon (pichu) or its constant (SPECIES_PICHU); --form N takes its form_<N>/
art. The art is a group's images, all in one 16-colour palette (index 0 transparent): the 256 by 128 sheets that MCSS
draws the animated sprite from (front.png, back.png, and front_female.png, back_female.png where the group has them),
the 96 by 96 stills of the 2D screens (front_single.png, back_single.png and their _female ones), normal.pal and
shiny.pal, which recolours the same indices. The rig (the cells' rectangles, the parts, poses and animations:
front_rig.json and back_rig.json, mcss_rig.py) is kept as it is.

export writes a zip of a folder: the images as they are in res/ (indexed PNGs whose palette is normal.pal), a
shiny-coloured copy of each (<image>_shiny.png: the same pixels, shiny.pal as its palette), normal.pal and shiny.pal,
guide/<sheet>.png (the sheet three times its size with each cell's rectangle outlined and numbered, and a legend of
the parts), preview/<side>.png (the assembled first frame, normal and shiny) and README.txt with the rules.

check reads FILEs (PNGs, .pal files or a zip of them, named as export names them; guide/ and preview/ are ignored)
and prints one line of JSON: "errors" (it can't be imported), "warnings", "notes", the files it would change, and a
preview (the animation of each side in the new art, normal and shiny, and the new stills and sheets). import does the
same and writes the files when there are no errors; with no change it writes nothing, so importing an export
unchanged leaves res/ byte for byte as it was. --stills-from-sheets draws the stills from the sheets: the first frame
of the "stay" animation, with its visible pixels where the current still has them when it is the same size, else in the
middle (the originals are this frame, for about half of them with a few pixels touched up).

Colours: a pixel's colour comes from its PNG's palette. An indexed PNG keeps its indices where its colours are the
palette's; where an index below 16 has a colour the palette doesn't, that index is recoloured (the PNGs' palette is
the sprite's palette); a colour at another index, or in an RGB(A) PNG, takes the palette's index of that colour, or a
free one (an index no image of the group uses). Transparent pixels (index 0, a tRNS-transparent index, alpha under
128, or in an RGB PNG the colour of the palette's index 0) are index 0. Front and back share the palette, so their
recolourings must agree. A shiny copy gives the shiny colour of each index under its pixels.
"""
import argparse
import base64
import io
import json
import struct
import sys
import tempfile
import zipfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.data.datajson import DataError, dumps  # noqa: E402
from tools.data.nitro_2d import (color5, palette_indices, read_indexed_png, read_palette, unfilter_png,  # noqa: E402
                                 write_indexed_png, write_palette, write_rgba_png)
from tools.paperwhite2 import mcss, mcss_rig, overworld_palettes, palette_remap, pokemon_form, shiny_variants  # noqa: E402

POKEMON = ROOT / "res" / "pokemon"
SHEETS = ("front", "back", "front_female", "back_female")
STILLS = ("front_single", "back_single", "front_single_female", "back_single_female")
IMAGES = SHEETS + STILLS
SIZES = {**{name: mcss.SHEET_SIZE for name in SHEETS}, **{name: (96, 96) for name in STILLS}}
COLOURS = 16
# The guide's scale, and its legend's width
GUIDE_SCALE = 3
LEGEND_WIDTH = 300
# Words of Game Freak's part names (romaji) and the English the guide adds after them
GLOSSES = {"atama": "head", "ashi": "leg", "asi": "leg", "te": "hand", "karada": "body", "o": "tail", "ude": "arm",
           "mimi": "ear", "hane": "wing", "hi": "fire", "hige": "whiskers", "kubi": "neck", "kuchi": "mouth",
           "kuti": "mouth", "hire": "fin", "momo": "thigh", "kata": "shoulder", "kemuri": "smoke", "kemu": "smoke",
           "tuno": "horn", "tsuno": "horn", "toge": "spike", "ke": "fur", "kami": "hair", "tsume": "claw",
           "tume": "claw", "kao": "face", "tosaka": "crest", "ago": "jaw", "hiza": "knee", "sebire": "dorsal fin",
           "yubi": "finger", "migi": "right", "hidari": "left", "senaka": "back", "kara": "shell", "me": "eye"}

README = """Battle sprite art: {name}
==========================================

These are the pictures the game draws {name}'s battle sprite from. Edit them in a pixel-art
editor (Aseprite, LibreSprite, GIMP) and import them on the Pokemon editor's page (Art, Battle
sprite, Import). You can import any of them: one sheet, both, the stills, the shiny palette.

The files
---------
{files}
normal.pal, shiny.pal     the palettes (JASC, which Aseprite's Load Palette and GIMP read)
*_shiny.png               the same pictures in the shiny colours
guide/*.png               each sheet 3x with every piece's rectangle outlined and numbered,
                          and a list of the pieces (the parts they belong to): not imported
preview/*.png             the assembled sprite (first frame), normal and shiny, the icon 2x and
                          the follower sheets 3x: not imported
icon.png, icon_palette.pal  the party and box icon and its bank's colours (see below)
follower/*.png, *.pal     the follower's walking sprite sheets, when it has followers (see
                          below): imported, re-indexed onto the battle palette

How the sprite is built
-----------------------
The animated sprite (battle, summary, Pokedex, trade, evolution) is cut from the 256x128 sheets:
each numbered rectangle on the guide is a piece (a head, an ear, a foot...) that the game cuts out,
moves, turns and layers to make every frame. The rig (where the pieces go and how they move) is kept
as it is, so:

- Keep every piece inside its rectangle. Pixels outside all rectangles are never shown (the
  importer warns about changed ones). A rectangle's edges can be drawn to, but the piece turns
  about its pivot, so stay close to the original's shape and size.
- Keep the sheets 256x128 and the stills 96x96.
- 16 colours at most, and index 0 is transparent. All the pictures of a sprite (front, back,
  female, stills) share one palette: change a colour in one and it changes in all.
- To recolour, change the palette (Aseprite: the palette's colour; GIMP: Colours > Map > Palette)
  and keep the PNG indexed; drawing with a new colour in an indexed PNG at an unused index works
  too. RGB(A) PNGs are fine as long as their colours fit the palette (16 at most).
- The shiny palette recolours the same indices: edit shiny.pal, or the colours of a *_shiny.png
  (the importer reads each index's shiny colour from under its pixels). It must keep 16 colours.
- The 96x96 stills (front_single, back_single) are what the PC boxes, Pokedex list and other 2D
  screens show. The importer can draw them from the sheets (the first frame, centred), or import
  your own. The originals are that first frame, often with a few pixels touched up.
{female}{spinda}
Sizes: sheets {sheet_w}x{sheet_h}, stills 96x96. The guide's legend gives each piece's rectangle as
x,y width x height on the sheet.
"""


class ArtError(Exception):
    pass


def folder_of(species: str, form: int) -> Path:
    """The art folder of a species (its directory or constant) or of its form."""
    name = species.removeprefix("SPECIES_").lower() if species.startswith("SPECIES_") else species
    folder = (POKEMON / name).resolve()
    if POKEMON.resolve() not in folder.parents or not (folder / "data.json").is_file():
        raise ArtError(f"{species} isn't a species of res/pokemon")
    if form:
        folder = folder / f"form_{form}"
        if not (folder / "front.png").is_file():
            raise ArtError(f"{name}'s form {form} has no art of its own (form_{form}/): it is drawn as its species")
    if not all((folder / f"{side}.png").is_file() and mcss_rig.rig_path(folder, side).is_file() for side in mcss.SIDES):
        raise ArtError(f"{folder.relative_to(POKEMON.parent.parent)} has no battle sprite")
    return folder


def rel(path: Path) -> str:
    try:
        return path.resolve().relative_to(ROOT.resolve()).as_posix()
    except ValueError:
        return path.as_posix()


# --- reading PNGs and palettes ------------------------------------------------------------------------------------

class Picture:
    """A PNG as its pixels: for an indexed one its indices and palette, else colours. transparent marks the pixels
    shown as nothing."""

    def __init__(self, width, height, indices=None, palette=None, colours=None, transparent=None):
        self.width, self.height = width, height
        self.indices, self.palette, self.colours = indices, palette, colours
        self.transparent = transparent

    def colour(self, i):
        """A pixel's colour as the DS's 5-bit one, or None where transparent."""
        if self.transparent[i]:
            return None
        if self.indices is not None:
            index = self.indices[i]
            return color5(self.palette[index]) if index < len(self.palette) else None
        return self.colours[i]


def read_png(data: bytes, label: str) -> Picture:
    """Any non-interlaced PNG: indexed (1, 2, 4 or 8 bits, with tRNS), grey, RGB or RGBA (8 or 16 bits)."""
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise ArtError(f"{label}: not a PNG")
    cursor, image, palette, alpha = 8, bytearray(), [], b""
    header = None
    while cursor + 8 <= len(data):
        size, kind = struct.unpack_from(">I4s", data, cursor)
        payload = data[cursor + 8:cursor + 8 + size]
        cursor += 12 + size
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", payload)
        elif kind == b"PLTE":
            palette = [tuple(payload[i:i + 3]) for i in range(0, len(payload) - 2, 3)]
        elif kind == b"tRNS":
            alpha = payload
        elif kind == b"IDAT":
            image.extend(payload)
        elif kind == b"IEND":
            break
    if header is None:
        raise ArtError(f"{label}: a PNG without its header")
    width, height, depth, kind, _, _, interlace = header
    if interlace:
        raise ArtError(f"{label}: an interlaced PNG; save it without interlacing")
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(kind)
    if channels is None:
        raise ArtError(f"{label}: an unknown PNG colour type {kind}")
    try:
        raw = zlib.decompress(bytes(image))
    except zlib.error as error:
        raise ArtError(f"{label}: its image data is damaged ({error})") from error
    if depth < 8:
        stride = (width * depth + 7) // 8
        rows = unfilter_png(raw, stride, height, 1, label)
        values = []
        per = 8 // depth
        for y in range(height):
            row = rows[y * stride:(y + 1) * stride]
            for x in range(width):
                byte = row[x // per]
                values.append(byte >> (8 - depth * (x % per + 1)) & ((1 << depth) - 1))
    else:
        size = depth // 8
        rows = unfilter_png(raw, width, height, channels * size, label)
        values = list(rows[::size]) if size == 2 else list(rows)
        if size == 2 and kind == 3:
            raise ArtError(f"{label}: a 16-bit indexed PNG isn't possible")
    count = width * height
    if kind == 3:
        indices = bytes(values[:count])
        if not palette:
            raise ArtError(f"{label}: an indexed PNG without its palette")
        clear = {i for i, a in enumerate(alpha) if a < 128}
        return Picture(width, height, indices=indices, palette=palette,
                       transparent=[i == 0 or i in clear for i in indices])
    colours, transparent = [], []
    key = None
    if alpha and kind in (0, 2):
        key = tuple(struct.unpack(">" + "H" * (len(alpha) // 2), alpha))
    for i in range(count):
        pixel = values[i * channels:(i + 1) * channels]
        if kind in (0, 4):
            rgb = (pixel[0],) * 3
        else:
            rgb = tuple(pixel[:3])
        a = pixel[-1] if kind in (4, 6) else 255
        if key is not None and (tuple(pixel[:len(key)]) == key if depth == 8 else False):
            a = 0
        colours.append(color5(rgb))
        transparent.append(a < 128)
    return Picture(width, height, colours=colours, transparent=transparent)


def read_jasc(data: bytes, label: str) -> list:
    lines = data.decode("ascii", "replace").splitlines()
    if lines[:2] != ["JASC-PAL", "0100"] or len(lines) < 3:
        raise ArtError(f"{label}: not a JASC palette (JASC-PAL, 0100, a count, then a colour a line)")
    try:
        colours = [tuple(int(v) for v in line.split()[:3]) for line in lines[3:3 + int(lines[2])] if line.strip()]
    except ValueError as error:
        raise ArtError(f"{label}: a colour that isn't three numbers") from error
    if any(len(c) != 3 or not all(0 <= v <= 255 for v in c) for c in colours):
        raise ArtError(f"{label}: a colour outside 0 to 255")
    return colours


def expand(colour5) -> tuple:
    """A 5-bit colour as res/'s palettes write it (nitro_2d.palette_colors)."""
    return tuple(v * 255 // 31 for v in colour5)


# --- the group as it is -------------------------------------------------------------------------------------------

class Group:
    """A species' or form's art as it is in res/."""

    def __init__(self, folder: Path):
        self.folder = folder
        self.normal = read_palette(folder / "normal.pal")
        self.shiny = read_palette(folder / "shiny.pal")
        if len(self.normal) != COLOURS or len(self.shiny) != COLOURS:
            raise ArtError(f"{rel(folder)}: normal.pal and shiny.pal must have {COLOURS} colours")
        self.images = {}
        for name in IMAGES:
            path = folder / f"{name}.png"
            if path.is_file():
                width, height, pixels, _ = read_indexed_png(path)
                self.images[name] = pixels
        self.rigs = {side: mcss.read_rig(folder, side) for side in mcss.SIDES}

    def sides(self):
        return [name for name in SHEETS if name in self.images]


def side_of(name: str) -> str:
    return "front" if name.startswith("front") else "back"


def sheet_of_still(still: str) -> str:
    return still.replace("_single", "")


# --- the guide and previews ---------------------------------------------------------------------------------------

FONT = {
    "0": "111101101101111", "1": "010110010010111", "2": "111001111100111", "3": "111001111001111",
    "4": "101101111001001", "5": "111100111001111", "6": "111100111101111", "7": "111001010010010",
    "8": "111101111101111", "9": "111101111001111", "a": "010101111101101", "b": "110101110101110",
    "c": "011100100100011", "d": "110101101101110", "e": "111100110100111", "f": "111100110100100",
    "g": "011100101101011", "h": "101101111101101", "i": "111010010010111", "j": "001001001101010",
    "k": "101101110101101", "l": "100100100100111", "m": "101111111101101", "n": "110101101101101",
    "o": "010101101101010", "p": "110101110100100", "q": "010101101110011", "r": "110101110101101",
    "s": "011100010001110", "t": "111010010010010", "u": "101101101101111", "v": "101101101101010",
    "w": "101101111111101", "x": "101101010101101", "y": "101101010010010", "z": "111001010100111",
    "_": "000000000000111", "-": "000000111000000", "+": "000010111010000", "(": "010100100100010",
    ")": "010001001001010", ",": "000000000010100", ".": "000000000000010", ":": "000010000010000",
    "/": "001001010100100", "=": "000111000111000", " ": "000000000000000", "?": "111001010000010",
}


class Canvas:
    def __init__(self, width, height, colour=(0, 0, 0, 0)):
        self.width, self.height = width, height
        self.pixels = bytearray(bytes(colour) * width * height)

    def put(self, x, y, colour):
        if 0 <= x < self.width and 0 <= y < self.height:
            self.pixels[(y * self.width + x) * 4:(y * self.width + x) * 4 + 4] = bytes(colour)

    def rect(self, x0, y0, x1, y1, colour):
        for x in range(x0, x1 + 1):
            self.put(x, y0, colour)
            self.put(x, y1, colour)
        for y in range(y0, y1 + 1):
            self.put(x0, y, colour)
            self.put(x1, y, colour)

    def fill(self, x0, y0, x1, y1, colour):
        for y in range(max(y0, 0), min(y1, self.height - 1) + 1):
            for x in range(max(x0, 0), min(x1, self.width - 1) + 1):
                self.put(x, y, colour)

    def text(self, x, y, text, colour, scale=2, background=None):
        width = len(text) * 4 * scale
        if background:
            self.fill(x - 1, y - 1, x + width - scale, y + 5 * scale, background)
        for k, char in enumerate(text.lower()):
            glyph = FONT.get(char, FONT["?"])
            for bit, on in enumerate(glyph):
                if on == "1":
                    gx, gy = bit % 3, bit // 3
                    for dy in range(scale):
                        for dx in range(scale):
                            self.put(x + k * 4 * scale + gx * scale + dx, y + gy * scale + dy, colour)

    def png(self) -> bytes:
        return write_rgba_png(self.width, self.height, bytes(self.pixels))


def hue(k: int) -> tuple:
    """A bright colour per cell, for the guide's outlines."""
    h = (k * 0.618034) % 1.0
    i, f = int(h * 6), h * 6 % 1
    q, t = 1 - f, f
    r, g, b = [(1, t, 0), (q, 1, 0), (0, 1, t), (0, q, 1), (t, 0, 1), (1, 0, q)][i]
    return (int(r * 255), int(g * 255), int(b * 255), 255)


def gloss(name: str) -> str:
    words = [w for w in name.split("_") if w]
    english = [GLOSSES[w] for w in words if w in GLOSSES]
    return f"{name} ({' '.join(english)})" if english else name


def guide(rig: dict, pixels: bytes, palette: list, title: str) -> bytes:
    """The sheet GUIDE_SCALE times its size, each cell's rectangles outlined in its colour and numbered (a cell's
    second quad, drawn over its first, marked with a +), beside a legend of the cells and their parts."""
    width, height = mcss.SHEET_SIZE
    scale = GUIDE_SCALE
    rows = [(number, quads, names) for number, (quads, names) in enumerate(zip(rig["cells"], rig["parts"]))]
    legend_height = 34 + 13 * sum(len(quads) for _, quads, _ in rows)
    canvas = Canvas(width * scale + LEGEND_WIDTH, max(height * scale, legend_height), (40, 40, 48, 255))
    for y in range(height):
        for x in range(width):
            index = pixels[y * width + x]
            colour = (*expand(color5(palette[index])), 255) if index else (
                (205, 205, 210, 255) if (x // 4 + y // 4) % 2 else (225, 225, 230, 255))
            canvas.fill(x * scale, y * scale, x * scale + scale - 1, y * scale + scale - 1, colour)
    for number, quads, _ in rows:
        colour = hue(number)
        for k, quad in enumerate(quads):
            x0, y0 = int(quad["s"]) * scale, int(quad["t"]) * scale
            x1, y1 = x0 + int(quad["w"]) * scale - 1, y0 + int(quad["h"]) * scale - 1
            canvas.rect(x0, y0, x1, y1, colour)
            if k:
                canvas.rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, colour)
    for number, quads, _ in rows:
        for k, quad in enumerate(quads):
            label = f"{number}{'+' if k else ''}"
            x0, y0 = int(quad["s"]) * scale + 2, int(quad["t"]) * scale + 2
            canvas.text(x0, y0, label, (255, 255, 255, 255), 2 if quad["w"] * scale >= len(label) * 8 + 4 else 1,
                        (0, 0, 0, 255))
    x = width * scale + 8
    canvas.text(x, 6, title[:36], (255, 255, 255, 255), 2)
    canvas.text(x, 20, "piece  x,y  w x h   parts", (170, 170, 180, 255), 1)
    y = 30
    for number, quads, names in rows:
        for k, quad in enumerate(quads):
            parts = ", ".join(gloss(n) for n in names) or "unused"
            line = (f"{number}{'+' if k else ''} {int(quad['s'])},{int(quad['t'])} "
                    f"{int(quad['w'])}x{int(quad['h'])} {'(over ' + str(number) + ')' if k else parts}")
            canvas.fill(x, y + 1, x + 7, y + 8, hue(number))
            canvas.text(x + 12, y, line[:70], (235, 235, 240, 255), 1 if len(line) > 36 else 2)
            y += 13
    return canvas.png()


def colourise(width, height, pixels, palette, background=None) -> bytes:
    """Indices as an RGBA PNG in a palette of 5-bit colours."""
    rgba = bytearray()
    for index in pixels:
        if index:
            rgba += bytes((*expand(palette[index]), 255))
        else:
            rgba += bytes(background or (0, 0, 0, 0))
    return write_rgba_png(width, height, bytes(rgba))


def b64(data: bytes) -> str:
    return base64.b64encode(data).decode()


def scaled(width, height, pixels, scale) -> tuple[int, int, bytes]:
    """Indices with each pixel made a square of scale by scale."""
    out = bytearray()
    for y in range(height):
        row = bytes(pixels[y * width + x] for x in range(width) for _ in range(scale))
        out += row * scale
    return width * scale, height * scale, bytes(out)


# --- the icon and the followers, which the zip carries too ---------------------------------------------------------

ICONS = ("icon", "icon_female")
ACTORS = ROOT / "res" / "field" / "actors"
FOLLOWERS = ACTORS / "followers"
# The groups of object codes that have a directory of their own (field_actor_data.directory)
ACTOR_GROUPS = (("POKEMON_", "pokemon"), ("MODEL_", "models"), ("FOLLOWER_", "followers"))


def identity(folder: Path) -> tuple[str, int]:
    """A group's species directory and form: from its place in res/pokemon (pichu/form_1), or from a copy's name
    (pichu_form_1)."""
    try:
        parts = folder.resolve().relative_to(POKEMON.resolve()).parts
    except ValueError:
        parts = tuple(folder.name.rsplit("_form_", 1)) if "_form_" in folder.name else (folder.name,)
        return (parts[0], int(parts[1])) if len(parts) == 2 else (parts[0], 0)
    return (parts[0], int(parts[1][5:])) if len(parts) == 2 and parts[1].startswith("form_") else (parts[0], 0)


def actor_directory(code: str) -> Path:
    """An object code's directory in res/field/actors (tools/data/field_actor_data.py's directory)."""
    name = code.removeprefix("OBJ_CODE_")
    for prefix, group in ACTOR_GROUPS:
        if name.startswith(prefix):
            return ACTORS / group / name.removeprefix(prefix).lower()
    return ACTORS / name.lower()


def followers_of(species: str, form: int) -> list[dict]:
    """The follower rows of a species' form (res/field/actors/followers/*/data.json), each with the object code
    whose sprite.png it shows: its own (OBJ_CODE_FOLLOWER_<row>) or the one its "sprite" names."""
    constant = f"SPECIES_{species.upper()}"
    rows = []
    for path in sorted(FOLLOWERS.glob("*/data.json")):
        try:
            data = json.loads(path.read_text())
        except (OSError, ValueError) as error:
            raise ArtError(f"{rel(path)}: a follower's data.json that can't be read ({error})") from error
        follower = data.get("follower") or {}
        if follower.get("species") != constant or follower.get("form", 0) != form:
            continue
        code = data.get("sprite") or f"OBJ_CODE_FOLLOWER_{path.parent.name.upper()}"
        rows.append({"row": path.parent.name, "sex": follower.get("sex"), "shiny": bool(follower.get("shiny")),
                     "placeholder": bool(follower.get("placeholder")),
                     "profile": follower.get("animation_profile"), "code": code})
    return rows


def follower_stem(code: str) -> str:
    """The zip's name of a follower sheet: its object code without OBJ_CODE_, in lower case (pokemon_pichu_form_1)."""
    return code.removeprefix("OBJ_CODE_").lower()


def is_follower_file(name: str) -> bool:
    lower = name.lower()
    return lower.endswith((".png", ".pal")) and lower.startswith(("pokemon_", "follower_"))


ICON_TEXT = """
The party and box icon
----------------------
icon.png{female_icon} is the 32x64 icon the party, the PC boxes and other menus show: two 32x32
frames, one above the other, that it swaps between (preview/icon.png is it twice its size).
It has 16 colours (index 0 transparent) from ONE bank of res/pokemon/shared/icon_palettes.pal, the
icon palettes every Pokemon shares: change a colour there and every icon of that bank changes, so
an icon can only use the colours of a bank, not new ones. icon_palette.pal is its bank's 16
colours, to draw with (not imported).
{icon_bank}
Import icon.png{female_icon} back with the rest; the importer checks it is 32x64 and in {bank_rule}.
"""

FOLLOWER_TEXT = """
The follower (walking) sprite
-----------------------------
The overworld sprite that follows the player when {name} leads the party, as its follower rows
(res/field/actors/followers/) give it:
{rows}
follower/<code>.png is each sheet as it is in res/ (res/field/actors/.../sprite.png), and
follower/<code>.pal its 16 colours (JASC; index 0 transparent). A sheet's pixels are indices of the
battle palette: normal.pal colours it, and shiny.pal colours a shiny follower or wanderer, so this .pal
is normal.pal (docs/paperwhite2/design/follower-palette-remap.md). A few sheets opt out and keep a
palette of their own. A sheet is one row of square frames, 32x32 (or 64x64 for a large Pokemon): up,
up step, down, down step, left, left step, and for an 8-frame sheet right, right step (6 frames: the
game mirrors the left ones to face right). preview/follower_<code>.png is it three times its size.
A walking sprite (POKEMON_...) is also what the field shows when a map puts that Pokemon there.

Import them back with the rest (the zip, or follower/<code>.png alone): each replaces the sheet its name
says. A sheet keeps its size and frame count; keep 16 colours at most with index 0 transparent. Draw in
any colours: a sheet in colours other than the battle palette's is re-indexed onto it (method F), and
the import says where the result needs a look. To recolour a sheet, edit the battle normal.pal (every
overworld sheet of the Pokemon follows). A sheet that other species' followers show too (a stand-in
such as Budew's for a new species) is not changed from here: use the Follower card's "Import a walking
sprite..." to give the species one of its own, which makes a new object code and points its follower
rows at it. Frame layout: 6 frames (32x32 or 64x64) mirror the left-facing ones to face right, 8 frames
(32x32) have their own.
"""


def icon_files(folder: Path) -> dict[str, bytes]:
    """The icon's files of the zip: icon.png (and icon_female.png) as they are, a 2x preview and its bank's colours."""
    files = {}
    banks = pokemon_form.original_icon_banks()
    for name in ICONS:
        path = folder / f"{name}.png"
        if not path.is_file():
            continue
        data = path.read_bytes()
        files[f"{name}.png"] = data
        width, height, pixels, colours = read_indexed_png(path)
        big = scaled(width, height, pixels, 2)
        files[f"preview/{name}.png"] = colourise(*big, [color5(c) for c in colours[:COLOURS]])
        if name == "icon":
            bank = banks.get(path.resolve())
            if bank is None:
                bank = icon_bank_of(path)
            palette = read_palette(pokemon_form.ICON_PALETTES)
            files["icon_palette.pal"] = write_palette(palette[bank * COLOURS:(bank + 1) * COLOURS]).encode()
    return files


def icon_bank_of(path: Path) -> int:
    """The bank of shared/icon_palettes.pal an icon's PNG is drawn in (pokemon_graphics.icon_bank's rule)."""
    _, _, pixels, colours = read_indexed_png(path)
    palette = read_palette(pokemon_form.ICON_PALETTES)
    used = sorted(set(pixels) - {0})
    for bank in range(len(palette) // COLOURS):
        if all(i < len(colours) and i < COLOURS and color5(colours[i]) == color5(palette[bank * COLOURS + i])
               for i in used):
            return bank
    return 0


def icon_readme(folder: Path) -> str:
    path = folder / "icon.png"
    if not path.is_file():
        return ""
    fixed = pokemon_form.original_icon_banks().get(path.resolve())
    bank = fixed if fixed is not None else icon_bank_of(path)
    if fixed is not None:
        text = (f"This icon is in bank {bank}, which the game's own table gives it (an original Pokemon's\n"
                f"icon keeps its bank): use bank {bank}'s colours only.\n")
        rule = f"bank {bank}'s colours"
    else:
        text = (f"This icon is in bank {bank}. The build gives this Paper White 2 form or species the bank its\n"
                "icon's colours are in, so another bank works too, as long as every colour is from that one.\n")
        rule = "one bank's colours"
    female = " (and icon_female.png)" if (folder / "icon_female.png").is_file() else ""
    return ICON_TEXT.format(female_icon=female, icon_bank=text, bank_rule=rule)


def follower_files(folder: Path) -> tuple[dict[str, bytes], str]:
    """The follower sheets of the zip (each sheet the group's follower rows show, once) and the README's part."""
    species, form = identity(folder)
    rows = followers_of(species, form)
    if not rows:
        return {}, ""
    files, lines = {}, []
    sheets = walking_sheets(species, form)
    for row in rows:
        directory = actor_directory(row["code"])
        stem = follower_stem(row["code"])
        sheet = directory / "sprite.png"
        kind = ", ".join(filter(None, ["female" if row["sex"] == "GENDER_FEMALE" else "",
                                       "shiny" if row["shiny"] else ""])) or "normal"
        if not sheet.is_file():
            lines.append(f"  {row['row']:28} ({kind}): {row['code']}, which has no sheet of its own")
            continue
        width, height, pixels, colours = read_indexed_png(sheet)
        lines.append(f"  {row['row']:28} ({kind}{', placeholder' if row['placeholder'] else ''}): "
                     f"follower/{stem}.png, {width // height} frames of {height}x{height}"
                     + (", another species' sheet too: not changed from here" if sheets.get(row["code"], {}).get("others")
                        else ""))
        if f"follower/{stem}.png" in files:
            continue
        files[f"follower/{stem}.png"] = sheet.read_bytes()
        if (directory / "sprite.pal").is_file():
            files[f"follower/{stem}.pal"] = (directory / "sprite.pal").read_bytes()
            colours = read_palette(directory / "sprite.pal")
        elif sheet_group(directory):
            # (a sheet on its battle palette: the group's normal.pal colours it)
            files[f"follower/{stem}.pal"] = (POKEMON / sheet_group(directory) / "normal.pal").read_bytes()
            colours = read_palette(POKEMON / sheet_group(directory) / "normal.pal")
        big = scaled(width, height, pixels, 3)
        files[f"preview/follower_{stem}.png"] = colourise(*big, [color5(c) for c in colours[:COLOURS]],
                                                          (255, 255, 255, 255))
    return files, FOLLOWER_TEXT.format(name=display_name(folder), rows="\n".join(lines))


def resolve_icons(folder: Path, uploads: list[tuple[str, bytes]]):
    """The icons among the uploads checked as pokemon_form.py's icon import checks them: 32x64, in one bank of the
    icon palettes (an original Pokémon's in the bank the game gives it). The files to write, the errors and notes,
    and a preview of each."""
    writes, errors, notes, previews = {}, [], [], {}
    for name, data in uploads:
        stem = name.lower().removesuffix(".png")
        target = folder / f"{stem}.png"
        if not target.is_file():
            errors.append(f"{name}: {rel(folder)} has no {stem.replace('_', ' ')} (the game has no slot to add one "
                          "here)")
            continue
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "icon.png"
            path.write_bytes(data)
            try:
                width, height, pixels = pokemon_form.image_colors(path)
            except (ValueError, IndexError, KeyError, zlib.error) as error:
                errors.append(f"{name}: not a PNG this can read ({error})")
                continue
        if (width, height) != pokemon_form.ICON_SIZE:
            errors.append(f"{name}: {width} by {height} pixels, not 32 by 64 (its two frames, one above the other)")
            continue
        try:
            bank, indices, colours = pokemon_form.fit_icon(pixels, pokemon_form.original_icon_banks().get(
                target.resolve()))
        except pokemon_form.FormError as error:
            errors.append(f"{name}: {error}")
            continue
        _, _, current, current_colours = read_indexed_png(target)
        same = list(current) == indices and icon_bank_of(target) == bank
        if not same:
            writes[target] = write_indexed_png(width, height, bytes(indices), colours)
            notes.append(f"{name}: in palette bank {bank} of shared/icon_palettes.pal")
        previews[stem] = {"image": b64(colourise(*scaled(width, height, indices, 2),
                                                 [color5(c) for c in colours])),
                          "changed": not same, "bank": bank}
    return writes, errors, notes, previews


def shiny_alternates(folder: Path) -> list[list]:
    """The group's alternate shiny palettes (shiny_2.pal on) as 5-bit colours, for the preview; none while its files
    don't agree (the build says why)."""
    try:
        found = shiny_variants.alternates(folder)
    except DataError:
        return []
    return [[color5(c) for c in palette] for palette in found[1]] if found else []


def animation_preview(rig: dict, sheets: dict[str, bytes], normal: list, shiny: list, current: dict[str, bytes],
                      current_normal: list, alternates: list[list] = ()) -> dict:
    """A side's animation (the "stay" sequence, a frame every 4 game frames) in each of its sheets, as strips of
    frames on one canvas, normal and shiny (and in each alternate shiny palette, shiny_2.pal on), with the current
    art's first frame for comparison."""
    times = mcss.frame_times(rig, 0, 4, 90)
    # Each frame drawn once on its own canvas; the strip's canvas is the union of their visible pixels (not of the
    # quads, which a part hidden far away or a sheet's empty corners would stretch)
    frames = {name: [mcss.render(rig, sheet, 0, time) for time in times] for name, sheet in sheets.items()}
    frames[None] = [mcss.render(rig, sheet, 0, 0) for sheet in current.values()]
    left = top = right = bottom = None
    for drawn in frames.values():
        for width, _, origin_x, origin_y, pixels in drawn:
            for i, index in enumerate(pixels):
                if index:
                    x, y = i % width - origin_x, i // width - origin_y
                    left = x if left is None else min(left, x)
                    right = x if right is None else max(right, x)
                    top = y if top is None else min(top, y)
                    bottom = y if bottom is None else max(bottom, y)
    if left is None:
        left = top = right = bottom = 0
    left, top, right, bottom = left - 2, top - 2, right + 3, bottom + 3
    width, height = right - left, bottom - top

    def blit(target, target_width, offset, drawn):
        frame_width, frame_height, origin_x, origin_y, pixels = drawn
        for y in range(frame_height):
            ty = y - origin_y - top
            if not 0 <= ty < height:
                continue
            for x in range(frame_width):
                index = pixels[y * frame_width + x]
                tx = x - origin_x - left
                if index and 0 <= tx < width:
                    target[ty * target_width + offset + tx] = index

    out = {"width": width, "height": height, "origin": [-left, -top], "frames": len(times), "step": 4, "sheets": {}}
    for number, (name, sheet) in enumerate(sheets.items()):
        strip = bytearray(width * len(times) * height)
        for k, drawn in enumerate(frames[name]):
            blit(strip, width * len(times), k * width, drawn)
        before = bytearray(width * height)
        blit(before, width, 0, frames[None][number])
        out["sheets"][name] = {"normal": b64(colourise(width * len(times), height, strip, normal)),
                               "shiny": b64(colourise(width * len(times), height, strip, shiny)),
                               "alternates": [b64(colourise(width * len(times), height, strip, alternate))
                                              for alternate in alternates],
                               "current": b64(colourise(width, height, before, current_normal))}
    return out


def still_from_sheet(rig: dict, sheet: bytes, current: bytes | None) -> tuple[bytes, bool]:
    """The 96 by 96 still drawn from a sheet: the first frame's visible pixels where the current still has its own
    when they are the same size, else centred. Returns the pixels and whether it had to be cut to fit."""
    width, height, _, _, pixels = mcss.render(rig, sheet, 0, 0)
    shown = [(i % width, i // width) for i, v in enumerate(pixels) if v]
    out = bytearray(96 * 96)
    if not shown:
        return bytes(out), False
    x0, y0 = min(p[0] for p in shown), min(p[1] for p in shown)
    x1, y1 = max(p[0] for p in shown), max(p[1] for p in shown)
    box_w, box_h = x1 - x0 + 1, y1 - y0 + 1
    at = None
    if current is not None:
        old = [(i % 96, i // 96) for i, v in enumerate(current) if v]
        if old:
            ox0, oy0 = min(p[0] for p in old), min(p[1] for p in old)
            ox1, oy1 = max(p[0] for p in old), max(p[1] for p in old)
            if (ox1 - ox0 + 1, oy1 - oy0 + 1) == (box_w, box_h):
                at = (ox0, oy0)
    if at is None:
        at = ((96 - box_w) // 2, (96 - box_h) // 2)
    cut = False
    for x, y in shown:
        tx, ty = at[0] + x - x0, at[1] + y - y0
        if 0 <= tx < 96 and 0 <= ty < 96:
            out[ty * 96 + tx] = pixels[y * width + x]
        else:
            cut = True
    return bytes(out), cut


# --- export -------------------------------------------------------------------------------------------------------

IMAGE_TEXT = {"front": "the front sheet, 256x128", "back": "the back sheet, 256x128",
              "front_female": "the female's front sheet, 256x128", "back_female": "the female's back sheet, 256x128",
              "front_single": "the front still, 96x96", "back_single": "the back still, 96x96",
              "front_single_female": "the female's front still, 96x96",
              "back_single_female": "the female's back still, 96x96"}


def display_name(folder: Path) -> str:
    """A group's name for people: its species' name, and its form's Pokédex name (Pichu (Spiky-eared))."""
    species = folder.parent if folder.name.startswith("form_") else folder
    try:
        data = json.loads((species / "data.json").read_text())
    except (OSError, ValueError):
        return folder.name
    name = str(data.get("name") or species.name)
    if species != folder:
        form = int(folder.name[5:])
        forms = data.get("pokedex", {}).get("forms", [])
        name += f" ({forms[form - 1].get('name', f'form {form}')})" if form <= len(forms) else f" (form {form})"
    return name


def export(folder: Path, out: Path) -> dict:
    group = Group(folder)
    name = display_name(folder)
    stem = f"{folder.parent.name}_{folder.name}" if folder.name.startswith("form_") else folder.name
    files = {}
    for image in IMAGES:
        if image not in group.images:
            continue
        files[f"{image}.png"] = (folder / f"{image}.png").read_bytes()
        width, height = SIZES[image]
        files[f"{image}_shiny.png"] = write_indexed_png(width, height, group.images[image], group.shiny)
    files["normal.pal"] = (folder / "normal.pal").read_bytes()
    files["shiny.pal"] = (folder / "shiny.pal").read_bytes()
    for sheet in group.sides():
        rig = group.rigs[side_of(sheet)]
        files[f"guide/{sheet}.png"] = guide(rig, group.images[sheet], group.normal, f"{name} {sheet.replace('_', ' ')}")
        width, height, _, _, pixels = mcss.render(rig, group.images[sheet], 0, 0)
        preview_normal = colourise(width, height, pixels, [color5(c) for c in group.normal], (255, 255, 255, 255))
        preview_shiny = colourise(width, height, pixels, [color5(c) for c in group.shiny], (255, 255, 255, 255))
        files[f"preview/{sheet}.png"] = preview_normal
        files[f"preview/{sheet}_shiny.png"] = preview_shiny
    listing = "\n".join(f"{n + '.png':26}{IMAGE_TEXT[n]}" for n in IMAGES if n in group.images)
    female = ("- The female pictures use the same rig and palette as the male ones: keep their pieces in the\n"
              "  same rectangles.\n") if "front_female" in group.images else ""
    spinda = ("- Spinda: the game paints its spots onto the front sheet's head at fixed pixels, so keep the\n"
              "  head where it is.\n") if folder.name == "spinda" else ""
    files.update(icon_files(folder))
    followers, follower_text = follower_files(folder)
    files.update(followers)
    if not followers:
        follower_text = (f"\nThe follower (walking) sprite\n-----------------------------\n{name} has no follower rows "
                         "(res/field/actors/followers/): while it leads, the\nnext party member follows.\n")
    files["README.txt"] = (README.format(name=name, files=listing, female=female, spinda=spinda,
                                         sheet_w=mcss.SHEET_SIZE[0], sheet_h=mcss.SHEET_SIZE[1])
                           + icon_readme(folder) + follower_text).encode()
    out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as archive:
        for path, data in files.items():
            info = zipfile.ZipInfo(f"{stem}_battle_sprite/{path}", date_time=(2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(info, data)
    return {"ok": True, "message": f"Exported {len(files)} files of {rel(folder)}", "zip": str(out),
            "name": f"{stem}_battle_sprite.zip", "files": sorted(files)}


# --- check and import ---------------------------------------------------------------------------------------------

def gather(paths: list[Path]) -> tuple[list[tuple[str, bytes]], list[str]]:
    """The files to import, a zip's members among them, by their names, and what was ignored."""
    out, ignored = [], []
    for path in paths:
        data = path.read_bytes()
        if data.startswith(b"PK"):
            try:
                with zipfile.ZipFile(io.BytesIO(data)) as archive:
                    for member in archive.infolist():
                        if member.is_dir():
                            continue
                        parts = member.filename.replace("\\", "/").split("/")
                        if any(p in ("guide", "preview", "__MACOSX") for p in parts[:-1]) \
                                or parts[-1].startswith("."):
                            ignored.append(member.filename)
                            continue
                        out.append((parts[-1], archive.read(member)))
            except zipfile.BadZipFile as error:
                raise ArtError(f"{path.name}: not a zip ({error})") from error
        else:
            out.append((path.name, data))
    return out, ignored


def role(name: str) -> tuple[str, str] | None:
    """What a file is: ("image", name), ("shiny", image), ("pal", normal|shiny), or None."""
    lower = name.lower()
    if lower in ("normal.pal", "shiny.pal"):
        return "pal", lower[:-4]
    if not lower.endswith(".png"):
        return None
    stem = lower[:-4]
    if stem in IMAGES:
        return "image", stem
    if stem.endswith("_shiny") and stem[:-6] in IMAGES:
        return "shiny", stem[:-6]
    return None


def resolve(group: Group, uploads: list[tuple[str, bytes]], stills_from_sheets: bool):
    """The art after the uploads: images (indices), the normal and shiny palettes, and the errors, warnings and
    notes about it."""
    errors, warnings, notes = [], [], []
    images, shinies, palettes = {}, {}, {}
    new_indices = set()
    for name, data in uploads:
        what = role(name)
        if what is None:
            if name.lower() != "readme.txt":
                warnings.append(f"{name}: not one of the sprite's files, ignored (name them as the export does)")
            continue
        kind, target = what
        bucket = {"image": images, "shiny": shinies, "pal": palettes}[kind]
        if target in bucket:
            errors.append(f"{name}: given twice")
            continue
        try:
            bucket[target] = read_jasc(data, name) if kind == "pal" else read_png(data, name)
        except ArtError as error:
            errors.append(str(error))
    for target in list(images) + list(shinies):
        if target not in group.images:
            errors.append(f"{target}.png: {rel(group.folder)} has no {target.replace('_', ' ')} "
                          f"(its group has no file for it in the game, so the build can't add one)")
            images.pop(target, None)
            shinies.pop(target, None)
    for target, picture in list(images.items()) + [(f"{t}_shiny", p) for t, p in shinies.items()]:
        size = SIZES[target.removesuffix("_shiny")]
        if (picture.width, picture.height) != size:
            errors.append(f"{target}.png: {picture.width} by {picture.height} pixels, not {size[0]} by {size[1]}")
            images.pop(target, None)
            shinies.pop(target.removesuffix("_shiny"), None)
    if stills_from_sheets:
        for still in STILLS:
            if still in images:
                errors.append(f"{still}.png: given, and the stills are to be drawn from the sheets: choose one")

    # The normal palette: normal.pal's, then the recolourings of indexed PNGs (an index below 16 in a colour the
    # palette doesn't have)
    normal = [color5(c) for c in group.normal]
    if "normal" in palettes:
        given = palettes["normal"]
        if len(given) < COLOURS:
            errors.append(f"normal.pal: {len(given)} colours, not {COLOURS}")
        else:
            if len(given) > COLOURS:
                notes.append(f"normal.pal: {len(given)} colours; the first {COLOURS} are used")
            normal = [color5(c) for c in given[:COLOURS]]
    recolour: dict[int, tuple] = {}
    recolour_from: dict[int, str] = {}
    for target, picture in images.items():
        if picture.indices is None:
            continue
        used = sorted({picture.indices[i] for i in range(len(picture.indices)) if not picture.transparent[i]})
        for index in used:
            colour = color5(picture.palette[index]) if index < len(picture.palette) else None
            if colour is None:
                errors.append(f"{target}.png: index {index} is past its palette")
                continue
            if index < COLOURS and normal[index] != colour and colour not in normal[1:]:
                if index in recolour and recolour[index] != colour:
                    errors.append(f"{recolour_from[index]}.png and {target}.png give colour {index} different colours: "
                                  "the front, back and stills share one palette")
                    continue
                recolour[index] = colour
                recolour_from[index] = target
    for index, colour in recolour.items():
        normal[index] = colour

    # Every image's pixels as indices of the palette
    resolved = {name: pixels for name, pixels in group.images.items()}
    pending = {}
    for target, picture in images.items():
        out = bytearray(picture.width * picture.height)
        unmatched = {}
        reordered = False
        for i in range(len(out)):
            if picture.transparent[i]:
                continue
            colour = picture.colour(i)
            if colour is None:
                continue
            if picture.indices is not None and picture.indices[i] < COLOURS and normal[picture.indices[i]] == colour:
                out[i] = picture.indices[i]
                continue
            if picture.indices is None and colour == normal[0]:
                continue
            if colour in normal[1:]:
                out[i] = normal.index(colour, 1)
                reordered = reordered or picture.indices is not None
                continue
            unmatched.setdefault(colour, []).append(i)
        if reordered:
            notes.append(f"{target}.png: its palette's order isn't the sprite's; its colours were matched to the "
                         "sprite's indices")
        pending[target] = (out, unmatched)
        resolved[target] = bytes(out)
    # New colours take indices no image uses
    new_colours = {}
    for target, (_, unmatched) in pending.items():
        for colour in unmatched:
            new_colours.setdefault(colour, []).append(target)
    if new_colours:
        used = set()
        for pixels in resolved.values():
            used |= set(pixels)
        free = [i for i in range(1, COLOURS) if i not in used and i not in recolour]
        if len(new_colours) > len(free):
            errors.append(f"{len(new_colours)} colours aren't in the palette and only {len(free)} indices are free: "
                          f"the sprite would have more than {COLOURS - 1} colours besides transparent (as 5-bit RGB: "
                          f"{', '.join(str(c) for c in list(new_colours)[:6])})")
        else:
            for colour, index in zip(new_colours, free):
                normal[index] = colour
                new_indices.add(index)
                warnings.append(f"Colour {colour_text(colour)} is new: it takes the free index {index} "
                                f"({', '.join(t + '.png' for t in new_colours[colour])}); set its shiny colour")
                for target in new_colours[colour]:
                    out, unmatched = pending[target]
                    for i in unmatched[colour]:
                        out[i] = index
                    resolved[target] = bytes(out)

    # The stills drawn from the sheets
    if stills_from_sheets and not errors:
        for still in STILLS:
            if still not in group.images:
                continue
            sheet = sheet_of_still(still)
            pixels, cut = still_from_sheet(group.rigs[side_of(sheet)], resolved[sheet], group.images[still])
            resolved[still] = pixels
            if cut:
                warnings.append(f"{still}.png: the first frame is bigger than 96 by 96, so its edges were cut")

    # The shiny palette: shiny.pal's, then each shiny copy's colour under each index
    shiny = [color5(c) for c in group.shiny]
    if "shiny" in palettes:
        given = palettes["shiny"]
        if len(given) < COLOURS:
            errors.append(f"shiny.pal: {len(given)} colours, not the {COLOURS} of the normal palette")
        else:
            if len(given) > COLOURS:
                notes.append(f"shiny.pal: {len(given)} colours; the first {COLOURS} are used")
            shiny = [color5(c) for c in given[:COLOURS]]
    # Each copy gives the shiny colours it changes; two copies changing one colour must agree
    base_shiny = list(shiny)
    shiny_from: dict[int, tuple[tuple, str]] = {}
    for target, picture in shinies.items():
        found, problem = shiny_copy_colours(picture, group.images[target], resolved[target])
        if problem:
            errors.append(f"{target}_shiny.png: {problem}")
            continue
        for index, colour in found.items():
            if colour == base_shiny[index]:
                continue
            if index in shiny_from and shiny_from[index][0] != colour:
                errors.append(f"{shiny_from[index][1]} and {target}_shiny.png give shiny colour {index} different "
                              "colours")
                continue
            shiny_from[index] = (colour, f"{target}_shiny.png")
    for index, (colour, _) in shiny_from.items():
        shiny[index] = colour
    return resolved, normal, shiny, new_indices, errors, warnings, notes


def shiny_copy_colours(picture: Picture, current: bytes, new: bytes) -> tuple[dict[int, tuple], str | None]:
    """The shiny colour of each index from a shiny copy: an indexed copy with the pixels' indices (of the art as it
    was exported, or as imported) gives its palette's colours; any other, the colour under each index's pixels, which
    must be one colour per index."""
    count = picture.width * picture.height
    if picture.indices is not None and len(picture.palette) >= 2:
        for base in (current, new):
            shown = [i for i in range(count) if base[i]]
            if shown and sum(picture.indices[i] == base[i] for i in shown) >= 0.95 * len(shown):
                used = {base[i] for i in shown}
                return {index: color5(picture.palette[index]) for index in used if index < len(picture.palette)}, None
    problem = None
    for base in (current, new):
        found: dict[int, tuple] = {}
        problem = None
        for i in range(count):
            colour = picture.colour(i)
            if not base[i] or colour is None:
                continue
            if found.setdefault(base[i], colour) != colour:
                problem = (f"colour {base[i]}'s pixels aren't one colour ({colour_text(found[base[i]])} and "
                           f"{colour_text(colour)} at {i % picture.width},{i // picture.width}); recolour its palette, "
                           "not its pixels")
                break
        if problem is None:
            return found, None
    return {}, problem


def colour_text(colour) -> str:
    return "#" + "".join(f"{v:02x}" for v in expand(colour))


def changes(group: Group, resolved: dict, normal: list, shiny: list) -> dict[Path, bytes]:
    """The files to write: each image whose pixels changed, and, when the palette changed, normal.pal and every image
    (their PNGs carry the palette, which the build reads them by); shiny.pal if it changed."""
    writes = {}
    old_normal = [color5(c) for c in group.normal]
    palette_changed = normal != old_normal
    colours = [group.normal[i] if normal[i] == old_normal[i] else expand(normal[i]) for i in range(COLOURS)]
    for name, pixels in resolved.items():
        if pixels != group.images[name] or palette_changed:
            width, height = SIZES[name]
            writes[group.folder / f"{name}.png"] = write_indexed_png(width, height, pixels, colours)
    if palette_changed:
        writes[group.folder / "normal.pal"] = write_palette(colours).encode()
    old_shiny = [color5(c) for c in group.shiny]
    if shiny != old_shiny:
        shiny_colours = [group.shiny[i] if shiny[i] == old_shiny[i] else expand(shiny[i]) for i in range(COLOURS)]
        writes[group.folder / "shiny.pal"] = write_palette(shiny_colours).encode()
    return {path: data for path, data in writes.items()
            if (path.is_file() if data is None else not path.is_file() or path.read_bytes() != data)}


def outside_pixels(rig: dict, before: bytes, after: bytes) -> tuple[int, tuple | None]:
    """The changed pixels that no cell's rectangle covers, which the game never shows: their count and box."""
    width, height = mcss.SHEET_SIZE
    inside = bytearray(width * height)
    for _, _, s, t, w, h in mcss.quad_rectangles(rig):
        for y in range(max(t, 0), min(t + h, height)):
            inside[y * width + max(s, 0):y * width + min(s + w, width)] = b"\x01" * (min(s + w, width) - max(s, 0))
    found = [i for i in range(width * height) if before[i] != after[i] and not inside[i]]
    if not found:
        return 0, None
    xs, ys = [i % width for i in found], [i // width for i in found]
    return len(found), (min(xs), min(ys), max(xs), max(ys))


def sheet_preview(rig: dict, before: bytes, after: bytes, palette: list) -> bytes:
    """A sheet in its colours, the cells' rectangles outlined, and the changed pixels outside them in red."""
    width, height = mcss.SHEET_SIZE
    canvas = Canvas(width, height, (0, 0, 0, 0))
    for i, index in enumerate(after):
        if index:
            canvas.pixels[i * 4:i * 4 + 4] = bytes((*expand(palette[index]), 255))
    for number, _, s, t, w, h in mcss.quad_rectangles(rig):
        colour = hue(number)
        canvas.rect(s, t, s + w - 1, t + h - 1, (colour[0], colour[1], colour[2], 150))
    count, _ = outside_pixels(rig, before, after)
    if count:
        inside = set()
        for _, _, s, t, w, h in mcss.quad_rectangles(rig):
            inside |= {y * width + x for y in range(t, t + h) for x in range(s, s + w)}
        for i in range(width * height):
            if before[i] != after[i] and i not in inside:
                canvas.pixels[i * 4:i * 4 + 4] = bytes((255, 0, 0, 255))
    return canvas.png()


def check(folder: Path, paths: list[Path], stills_from_sheets: bool, write: bool, preview: bool = True) -> dict:
    group = Group(folder)
    uploads, ignored = gather(paths)
    # The icons are checked apart (they are in the icon palettes' colours, not the sprite's), and so are the follower
    # sheets (each in its own 16 colours, walking_uploads); the icon's bank colours are the export's for reference only
    icons = [(n, d) for n, d in uploads if n.lower().removesuffix(".png") in ICONS and n.lower().endswith(".png")]
    follower_given = [(n, d) for n, d in uploads if is_follower_file(n)]
    uploads = [(n, d) for n, d in uploads if (n, d) not in icons and (n, d) not in follower_given
               and n.lower() != "icon_palette.pal"]
    resolved, normal, shiny, new_indices, errors, warnings, notes = resolve(group, uploads, stills_from_sheets)
    icon_writes, icon_errors, icon_notes, icon_previews = resolve_icons(folder, icons)
    errors += icon_errors
    notes += icon_notes
    walking = {"errors": [], "warnings": [], "notes": [], "writes": {}, "items": []}
    if follower_given:
        species, form = identity(folder)
        walking = walking_uploads(species, form, follower_given)
        errors += walking["errors"]
        warnings += walking["warnings"]
        notes += walking["notes"]
    if ignored:
        notes.append(f"Ignored {len(ignored)} files of guide/ and preview/ (they're for reading, not importing)")
    given = sorted({role(n)[1] + ("_shiny" if role(n)[0] == "shiny" else "") if role(n) and role(n)[0] != "pal"
                    else n.lower() for n, _ in uploads if role(n)} | {n.lower().removesuffix(".png") for n, _ in icons}
                   | {n.lower() for n, _ in follower_given})
    for sheet in group.sides():
        count, box = outside_pixels(group.rigs[side_of(sheet)], group.images[sheet], resolved[sheet])
        if count:
            warnings.append(f"{sheet}.png: {count} changed pixels are outside every piece's rectangle (in {box[0]},"
                            f"{box[1]} to {box[2]},{box[3]}), where the game never shows them: keep each piece "
                            "inside its rectangle (the export's guide)")
        if not any(resolved[sheet]):
            warnings.append(f"{sheet}.png: it is empty (every pixel transparent)")
    old_normal = [color5(c) for c in group.normal]
    old_shiny = [color5(c) for c in group.shiny]
    for index in range(1, COLOURS):
        if normal[index] != old_normal[index]:
            notes.append(f"Colour {index}: {colour_text(old_normal[index])} to {colour_text(normal[index])}, in every "
                         "picture of the sprite")
            if shiny[index] == old_shiny[index] and index not in new_indices:
                warnings.append(f"Colour {index} changed in the normal palette but not in the shiny one")
        if shiny[index] != old_shiny[index]:
            notes.append(f"Shiny colour {index}: {colour_text(old_shiny[index])} to {colour_text(shiny[index])}")
    used = set()
    for pixels in resolved.values():
        used |= set(pixels)
    used.discard(0)
    notes.append(f"The sprite uses {len(used)} of its {COLOURS - 1} colours besides transparent")
    if folder.name == "spinda" and resolved["front"] != group.images["front"]:
        warnings.append("Spinda: the game paints its spots onto the front sheet at fixed pixels (mcss_tool.c), so "
                        "keep its head where it is")
    writes = {} if errors else {**changes(group, resolved, normal, shiny), **icon_writes, **walking['writes']}
    if write and not errors:
        write_files(writes)
    result = {"ok": not errors, "check": not write, "folder": rel(folder), "given": given, "errors": errors,
              "warnings": warnings, "notes": notes, "changed": sorted(rel(p) for p in writes)}
    if errors:
        result["message"] = f"Can't import: {errors[0]}" + (f" (and {len(errors) - 1} more)" if len(errors) > 1 else "")
    elif not writes:
        result["message"] = "Nothing changes: the art is the same as the sprite's"
    else:
        result["message"] = f"{'Wrote' if write else 'Writes'} {len(writes)} files"
    if walking["items"]:
        result["walking"] = walking["items"]
    if preview and not errors:
        palette_normal, palette_shiny = normal, shiny
        sides = {}
        alternates = shiny_alternates(folder)
        for side in mcss.SIDES:
            sheets = {name: resolved[name] for name in group.sides() if side_of(name) == side}
            sides[side] = animation_preview(group.rigs[side], sheets, palette_normal, palette_shiny,
                                            {name: group.images[name] for name in sheets},
                                            [color5(c) for c in group.normal], alternates)
        result["preview"] = {
            "sides": sides,
            "stills": {name: {"normal": b64(colourise(96, 96, resolved[name], palette_normal)),
                              "shiny": b64(colourise(96, 96, resolved[name], palette_shiny)),
                              "changed": resolved[name] != group.images[name]}
                       for name in STILLS if name in resolved},
            "sheets": {name: {"image": b64(sheet_preview(group.rigs[side_of(name)], group.images[name],
                                                         resolved[name], palette_normal)),
                              "changed": resolved[name] != group.images[name]}
                       for name in group.sides()},
            "palettes": {"normal": [colour_text(c) for c in palette_normal],
                         "shiny": [colour_text(c) for c in palette_shiny]},
            "icons": icon_previews,
        }
    return result


# --- the walking sprites: checked import and new sheets -------------------------------------------------------------

def write_files(writes: dict):
    """The files of an import written, each whole or not at all; None removes a file (a sheet's sprite.pal, once the
    sheet is on its battle palette)."""
    for path, data in writes.items():
        if data is None:
            path.unlink(missing_ok=True)
            continue
        path.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as temporary:
            temporary.write(data)
        Path(temporary.name).replace(path)


OBJ_CODES = ROOT / "generated" / "obj_codes.txt"
# A sheet's layout, (frames, size), and the record fields its actor has (all 990 sheets of res/field/actors are one of
# these): sprite_controller_type, sprite_atlas_size, billboard_size, scene_node_type. 6 frames mirror the left-facing
# ones to face right (the "mirrored" follower profile), 8 have their own right-facing ones ("asymmetric")
LAYOUTS = {(6, 32): (13, 21, 0, 10), (8, 32): (14, 21, 0, 10), (6, 64): (13, 30, 2, 11)}
PROFILES = {6: "mirrored", 8: "asymmetric"}
# Each direction's standing frame; the stepping one follows it
FACING = {"down": 2, "up": 0, "left": 4, "right": 6}
WALKING_CODE = "OBJ_CODE_POKEMON_"


def species_names(species: str) -> tuple[str, str]:
    """A species' directory in res/pokemon and its constant, from either."""
    name = species.removeprefix("SPECIES_").lower() if species.startswith("SPECIES_") else species
    return name, "SPECIES_" + name.upper()


def follower_rows() -> list[dict]:
    """Every follower row (res/field/actors/followers/*/data.json): its species and form, its data, and the object code
    whose sprite.png it shows (its own, or the one its "sprite" names)."""
    rows = []
    for path in sorted(FOLLOWERS.glob("*/data.json")):
        try:
            data = json.loads(path.read_text())
        except (OSError, ValueError) as error:
            raise ArtError(f"{rel(path)}: a follower's data.json that can't be read ({error})") from error
        follower = data.get("follower")
        if not follower:
            continue
        rows.append({"row": path.parent.name, "path": path, "data": data, "species": follower.get("species"),
                     "form": follower.get("form", 0), "shiny": bool(follower.get("shiny")),
                     "code": data.get("sprite") or f"OBJ_CODE_FOLLOWER_{path.parent.name.upper()}",
                     "own": (path.parent / "sprite.png").is_file()})
    return rows


def walking_sheets(species: str, form: int) -> dict[str, dict]:
    """The sheets the group's follower rows show, by object code: its directory, the group's rows that show it and
    the other species' rows that show it (a sheet shared with another species isn't the group's own)."""
    _, constant = species_names(species)
    everyone = follower_rows()
    sheets: dict[str, dict] = {}
    for row in everyone:
        if row["species"] != constant or row["form"] != form:
            continue
        directory = actor_directory(row["code"])
        if not (directory / "sprite.png").is_file():
            continue
        sheet = sheets.setdefault(row["code"], {"code": row["code"], "stem": follower_stem(row["code"]),
                                                "directory": directory, "rows": [], "others": []})
        sheet["rows"].append(row["row"])
    for sheet in sheets.values():
        sheet["others"] = sorted(r["row"] for r in everyone if r["code"] == sheet["code"] and r["species"] != constant)
    return sheets


def sheet_group(directory: Path) -> str | None:
    """The battle group a sheet is on (its data.json's "palette"), None for an opted-out one or one of its own."""
    try:
        return json.loads((directory / "data.json").read_text()).get("palette", {}).get("pokemon")
    except (OSError, ValueError):
        return None


def read_sheet(directory: Path) -> tuple[int, int, bytes, list]:
    """A sheet as the packer reads it: its size, its pixels as indices of its palette (its battle group's normal.pal
    or its own sprite.pal), and its 16 colours (5-bit)."""
    group = sheet_group(directory)
    width, height, pixels, png_colours = read_indexed_png(directory / "sprite.png")
    if group is not None:
        return width, height, pixels, [color5(c) for c in overworld_palettes.group_palettes(group)[0]]
    colours = read_palette(directory / "sprite.pal")
    return width, height, palette_indices(directory / "sprite.png", pixels, png_colours, colours), \
        [color5(c) for c in colours]


def onto_battle_palette(width: int, height: int, pixels: bytes, palette: list, group: str,
                        female: bool) -> tuple[bytes, list, list]:
    """New art (pixels in its own 16 colours, 5-bit) re-indexed onto GROUP's battle palette with method F
    (tools/paperwhite2/palette_remap.py): its pixels as battle indices, the battle normal colours (5-bit), and the
    needs-a-look reasons. Art already on the battle palette (each index it uses in the battle normal colour, as an
    exported sheet comes back) keeps its indices."""
    normal = [color5(c) for c in overworld_palettes.group_palettes(group)[0]]
    if all(palette[i] == normal[i] for i in set(pixels) - {0}):
        return pixels, normal, []
    sheet = palette_remap.Sheet(width, height, pixels, [expand(c) for c in palette])
    sexes = "f" if female and overworld_palettes.has_female_art(group) else "m"
    art = palette_remap.BattleArt.load(POKEMON / group, overworld_palettes.art_directory(group), sexes)
    remapped, mapping = palette_remap.remap(sheet, art)
    return remapped, [color5(c) for c in art.normal], palette_remap.report(sheet, art, mapping)


def fit_sheet(picture: Picture, base: list | None, label: str, recolour: bool) -> tuple[bytes, list, list, list]:
    """A picture as a sheet's pixels in a 16-colour palette: (pixels, palette, errors, notes).

    base is the palette to keep (16 colours of 5 bits), or None for a new sheet: then an indexed PNG whose used
    indices are below 16 keeps them, and any other picture's colours take indices in the order they appear. With
    recolour an indexed PNG's index below 16 in a colour the palette lacks recolours that index. A colour that fits
    nowhere takes an index no pixel uses, or is an error."""
    errors, notes = [], []
    count = picture.width * picture.height
    palette = list(base) if base else [None] * COLOURS
    if palette[0] is None:
        palette[0] = color5(picture.palette[0]) if picture.indices is not None and picture.palette else (0, 0, 0)
    if base is None and picture.indices is not None:
        used = {picture.indices[i] for i in range(count) if not picture.transparent[i]}
        if used and max(used) < COLOURS and all(i < len(picture.palette) for i in used):
            for i in used:
                palette[i] = color5(picture.palette[i])
    elif base is not None and recolour and picture.indices is not None:
        for index in sorted({picture.indices[i] for i in range(count) if not picture.transparent[i]}):
            colour = color5(picture.palette[index]) if index < len(picture.palette) else None
            if index < COLOURS and colour is not None and palette[index] != colour and colour not in palette[1:]:
                notes.append(f"Colour {index}: {colour_text(palette[index])} to {colour_text(colour)}")
                palette[index] = colour
    out = bytearray(count)
    unmatched: dict[tuple, list[int]] = {}
    reordered = False
    for i in range(count):
        if picture.transparent[i]:
            continue
        colour = picture.colour(i)
        if colour is None:
            continue
        if picture.indices is not None and picture.indices[i] < COLOURS and palette[picture.indices[i]] == colour:
            out[i] = picture.indices[i]
        elif colour in palette[1:]:
            out[i] = palette.index(colour, 1)
            reordered = reordered or picture.indices is not None
        else:
            unmatched.setdefault(colour, []).append(i)
    if reordered:
        notes.append(f"{label}: its palette's order isn't the sheet's; its colours were matched to the sheet's indices")
    if unmatched:
        taken = set(out)
        free = sorted((i for i in range(1, COLOURS) if i not in taken), key=lambda i: (palette[i] is not None, i))
        if len(unmatched) > len(free):
            errors.append(f"{label}: {len(taken - {0}) + len(unmatched)} colours besides transparent, and a walking "
                          f"sprite has {COLOURS - 1} (16 with the transparent index 0)")
        else:
            for (colour, places), index in zip(unmatched.items(), free):
                palette[index] = colour
                for i in places:
                    out[i] = index
                if base is not None:
                    notes.append(f"Colour {colour_text(colour)} is new: it takes the free index {index}")
    return bytes(out), [colour or (0, 0, 0) for colour in palette], errors, notes


def walking_strips(pixels: bytes, width: int, size: int, palette: list) -> dict[str, str]:
    """Each direction's two frames (standing, stepping) side by side, as RGBA PNGs in base64: on a 6-frame sheet the
    right-facing ones are the left-facing ones mirrored."""
    strips = {}
    for direction, frame in FACING.items():
        mirror = direction == "right" and width // size < 8
        first = 4 if mirror else frame
        both = []
        for k in range(2):
            rows = [pixels[y * width + (first + k) * size:y * width + (first + k + 1) * size] for y in range(size)]
            both.append([row[::-1] if mirror else row for row in rows])
        joined = b"".join(both[0][y] + both[1][y] for y in range(size))
        strips[direction] = b64(colourise(size * 2, size, joined, palette))
    return strips


def object_code_text(text: str, code: str) -> str:
    """generated/obj_codes.txt with a walking Pokémon's code after the last of its block (the one that starts at
    OBJ_CODE_POKEMON_PURRLOIN = 0x4000: the table's rows after the followers', GetIndexOfObjID)."""
    lines = text.splitlines(keepends=True)
    last = max((i for i, line in enumerate(lines) if line.split("#")[0].split("=")[0].strip().startswith(WALKING_CODE)),
               default=None)
    if last is None:
        raise ArtError("generated/obj_codes.txt has no OBJ_CODE_POKEMON_ codes to follow")
    if not lines[last].endswith("\n"):
        lines[last] += "\n"
    return "".join(lines[:last + 1] + [f"{code}\n"] + lines[last + 1:])


def json_text(data) -> bytes:
    return (json.dumps(data, indent=4, ensure_ascii=False) + "\n").encode()


def code_names() -> set[str]:
    return {line.split("#")[0].split("=")[0].strip() for line in OBJ_CODES.read_text().splitlines()
            if line.split("#")[0].strip()}


def new_sheet_writes(code: str, folder: Path, width: int, height: int, pixels: bytes, colours: list, group: str,
                     rows: list[dict]) -> dict:
    """The files of a new walking sheet: its actor (data.json with the layout's record fields, on GROUP's battle
    palette), its sprite.png (pixels as GROUP's battle indices, colours its normal.pal's), the code after the walking
    Pokémon's in generated/obj_codes.txt, and ROWS (follower rows) pointed at it with the layout's record fields and
    profile. A row that played another group's sheet through a "map" (Flapple's on Budew's) loses its "palette": its
    own group's sheet needs none."""
    frames = width // height
    record = LAYOUTS[(frames, height)]
    writes = {folder / "data.json": data_text({
        "$schema": "field_actor.schema.json", "type": "sprite", "scene_node_type": record[3], "shadow": True,
        "footprint_type": 0, "reflections": True, "billboard_size": record[2], "sprite_atlas_size": record[1],
        "sprite_controller_type": record[0], "gender": None, "collision": {"width": 1, "height": 1},
        "offset": {"x": 0, "y": 0, "z": 0}, "palette": {"pokemon": group}})}
    writes[folder / "sprite.png"] = write_indexed_png(width, height, pixels, colours)
    writes[OBJ_CODES] = object_code_text(OBJ_CODES.read_text(), code).encode()
    for row in rows:
        data = dict(row["data"])
        data.update(sprite_atlas_size=record[1], sprite_controller_type=record[0], billboard_size=record[2],
                    scene_node_type=record[3], sprite=code)
        data["follower"] = {**data["follower"], "animation_profile": PROFILES[frames]}
        if "map" in (data.get("palette") or {}):
            del data["palette"]
        writes[row["path"]] = data_text(data)
    return writes


def data_text(data) -> bytes:
    """JSON as the data tools write it (datajson.dumps)."""
    return (dumps(data) + "\n").encode()


SHEET_TEMPLATES = ("current", "blank")


def plan_new_sheet(species: str, form: int, frames: int | None = None, template: str = "current") -> dict:
    """A walking sheet of its own, to draw in the Sprite Editor, for a species whose follower rows show another's
    sheet (Flapple's and Appletun's show Budew's): a new object code after the walking Pokémon's, its directory under
    res/field/actors/pokemon/ on the group's battle palette, and the group's rows that show another's sheet pointed at
    it, as an import of a new walking sprite does (plan_walking) but with no art to give. TEMPLATE "current" starts
    from the sheet the rows show now, in the colours they show it in (through the row's "map", or re-indexed with
    method F from an opted-out sheet's own colours); "blank" from a transparent sheet. FRAMES (6 or 8; by default the
    current sheet's, 8 for a blank one) sets the layout: 8 from a 6-frame sheet mirrors its left-facing frames to face
    right, 6 from an 8-frame one drops the right-facing ones.

    Returns the errors, warnings, notes, the files to write ({Path: bytes}, none with errors) and the item (the code,
    the folder, the rows, the layout and where it started from)."""
    warnings, notes = [], []
    name, constant = species_names(species)
    label = display_name(POKEMON / name / f"form_{form}" if form else POKEMON / name)
    code = f"{WALKING_CODE}{name.upper()}{f'_FORM_{form}' if form else ''}"
    folder = ACTORS / "pokemon" / (f"{name}_form_{form}" if form else name)
    item = {"code": code, "folder": rel(folder), "template": template, "rows": [], "current": None}
    fail = lambda message: {"errors": [message], "warnings": [], "notes": [], "writes": {}, "item": item}  # noqa: E731
    if template not in SHEET_TEMPLATES:
        return fail(f"a template is {' or '.join(SHEET_TEMPLATES)}, not {template}")
    if frames is not None and frames not in PROFILES:
        return fail(f"a walking sheet has 6 or 8 frames, not {frames}")
    if code in code_names() or folder.exists():
        return fail(f"{code} exists already: {label} has a walking sheet of its own")
    group = [r for r in follower_rows() if r["species"] == constant and r["form"] == form]
    if not group:
        return fail(f"{label} has no follower rows to show a walking sheet: add its follower first")
    wanted = [r for r in group if not r["own"]]
    if not wanted:
        return fail(f"every follower row of {label} has a sheet of its own (followers/<row>/sprite.png)")
    group_dir = overworld_palettes.group_name(constant, form)
    if not (POKEMON / group_dir / "normal.pal").is_file():
        return fail(f"res/pokemon/{group_dir} has no normal.pal: the sheet goes on its battle palette")
    normal = [color5(c) for c in overworld_palettes.group_palettes(group_dir)[0]]
    # What the first row shows now
    first = wanted[0]
    directory = actor_directory(first["code"])
    current = None
    if (directory / "sprite.png").is_file() and ((directory / "sprite.pal").is_file() or sheet_group(directory)):
        current = read_sheet(directory)
    item.update(rows=[r["row"] for r in wanted], current=first["code"] if current else None)
    if template == "current" and current is None:
        return fail(f"{first['row']} shows no sheet to start from ({first['code']}): start from a blank sheet")
    if template == "current":
        width, height, pixels, colours = current
        palette = first["data"].get("palette") or {}
        if "map" in palette:
            # The colours the row shows it in: its own group's battle indices, through the map
            pixels = bytes(palette["map"][v] for v in pixels)
            notes.append(f"From {first['code']}, as {first['row']} shows it (its palette map onto {group_dir}'s "
                         "battle indices)")
        elif sheet_group(directory) is None:
            pixels, _, reasons = onto_battle_palette(width, height, pixels, colours, group_dir, False)
            notes.append(f"From {first['code']}, re-indexed from its own colours onto {group_dir}'s battle palette "
                         "(method F)")
            warnings += [f"the copy needs a look after the re-index: {r}" for r in reasons]
        else:
            notes.append(f"From {first['code']}, its indices as {group_dir}'s battle indices")
        frames_now = width // height
        frames = frames or frames_now
        if frames != frames_now:
            pixels, width = relayout(pixels, width, height, frames)
            notes.append("The left-facing frames mirrored to face right" if frames == 8 else
                         "The right-facing frames dropped: the game mirrors the left-facing ones")
    else:
        frames = frames or 8
        width, height = frames * 32, 32
        pixels = bytes(width * height)
        notes.append("A blank sheet: every pixel transparent")
    if (frames, height) not in LAYOUTS:
        return fail(f"{frames} frames of {height}x{height} is no walking sheet's layout")
    writes = new_sheet_writes(code, folder, width, height, pixels, [expand(c) for c in normal], group_dir, wanted)
    notes.append(f"A new object code, {code} ({frames} frames of {height}x{height}, {PROFILES[frames]}), after the "
                 f"walking Pokémon's; {len(wanted)} follower row{'s' if len(wanted) != 1 else ''} "
                 f"({', '.join(r['row'] for r in wanted)}) {'point' if len(wanted) != 1 else 'points'} at it")
    # The sheet it starts as, twice its size, in its normal colours (the page shows it)
    item.update(frames=frames, size=height, layout=PROFILES[frames],
                sheet=b64(colourise(*scaled(width, height, pixels, 2), normal)))
    return {"errors": [], "warnings": warnings, "notes": notes, "writes": writes, "item": item}


def relayout(pixels: bytes, width: int, height: int, frames: int) -> tuple[bytes, int]:
    """A sheet's frames as FRAMES: 8 from 6 adds right-facing frames, the left-facing ones (4 and 5) mirrored; 6 from
    8 keeps the first six."""
    size = height
    rows = [pixels[y * width:(y + 1) * width] for y in range(height)]
    frame = lambda row, i: row[i * size:(i + 1) * size]  # noqa: E731
    if frames == 6:
        out = [b"".join(frame(row, i) for i in range(6)) for row in rows]
    else:
        out = [b"".join(frame(row, i) for i in range(6)) + frame(row, 4)[::-1] + frame(row, 5)[::-1] for row in rows]
    return b"".join(out), frames * size


def new_sheet(species: str, form: int, frames: int | None, template: str, write: bool) -> dict:
    """walking-new: plan_new_sheet's check, or with write its files written; one line of JSON's shape."""
    plan = plan_new_sheet(species, form, frames, template)
    ok = not plan["errors"]
    if ok and write:
        write_files(plan["writes"])
    return {"ok": ok, "errors": plan["errors"], "warnings": plan["warnings"], "notes": plan["notes"],
            "item": plan["item"], "files": sorted(rel(p) for p in plan["writes"]), "written": ok and write}


def plan_walking(species: str, form: int, sheet: str | None, png: bytes | None, pal: bytes | None,
                 rows: list[str] | None = None, preview: bool = True) -> dict:
    """An import of a walking sprite: of the sheet an existing object code shows (its PNG, its palette, or both), or,
    with sheet None, a new one for a species that has none of its own: a new object code after the walking Pokémon's,
    its directory, and the group's follower rows (rows, by default those that show another's sheet) pointed at it.

    Returns the errors, warnings, notes, the files to write ({Path: bytes}, none with errors) and the preview item
    (None when there are errors before a sheet)."""
    errors, warnings, notes, writes = [], [], [], {}
    name, constant = species_names(species)
    label = display_name(POKEMON / name / f"form_{form}" if form else POKEMON / name)
    fail = lambda message: {"errors": [message], "warnings": [], "notes": [], "writes": {}, "item": None}  # noqa: E731
    try:
        picture = read_png(png, "the walking sprite's PNG") if png is not None else None
        given = read_jasc(pal, "the walking sprite's palette") if pal is not None else None
    except ArtError as error:
        return fail(str(error))
    base = None
    if given is not None:
        if len(given) < COLOURS:
            errors.append(f"the palette has {len(given)} colours, not {COLOURS} (JASC; index 0 is transparent)")
        else:
            base = [color5(c) for c in given[:COLOURS]]
            if len(given) > COLOURS:
                notes.append(f"The palette has {len(given)} colours; the first {COLOURS} are used")
    sheets = walking_sheets(name, form)
    item = {"new": sheet is None}
    if sheet is not None:
        # A sheet that exists: its size stays
        if sheet not in sheets:
            return fail(f"{sheet} isn't a sheet {label}'s follower rows show")
        target = sheets[sheet]
        width, height, current, colours = read_sheet(target["directory"])
        group = sheet_group(target["directory"])
        pixels, palette = current, base or colours
        if group is not None and picture is None and base is not None and base[1:] != colours[1:]:
            errors.append(f"{target['stem']}.png is on {group}'s battle palette: recolour it in res/pokemon/{group}/"
                          "normal.pal (every overworld sheet of the group follows), or import a new PNG")
        if picture is not None:
            if (picture.width, picture.height) != (width, height):
                errors.append(f"{target['stem']}.png is {picture.width} by {picture.height} pixels, not {width} by "
                              f"{height} (this sheet has {width // height} frames of {height}x{height})")
            elif group is not None:
                # New art in its own colours, re-indexed onto the battle palette (method F)
                pixels, palette, found, more = fit_sheet(picture, base, f"{target['stem']}.png", False)
                errors += found
                notes += more
                if not found:
                    pixels, palette, reasons = onto_battle_palette(width, height, pixels, palette, group,
                                                                   target["stem"].endswith("_female"))
                    notes.append(f"Re-indexed onto {group}'s battle palette (method F)")
                    warnings += [f"{target['stem']}.png needs a look after the re-index: {r}" for r in reasons]
            else:
                pixels, palette, found, more = fit_sheet(picture, base or colours, f"{target['stem']}.png", True)
                errors += found
                notes += more
        palette = [colours[0], *palette[1:]]
        item.update(code=sheet, stem=target["stem"], rows=target["rows"], shared=target["others"])
        before = (current, colours, width, height, sheet)
        if pixels != current or palette[1:] != colours[1:]:
            if target["others"] and not errors:
                shown = ", ".join(target["others"][:4]) + ("..." if len(target["others"]) > 4 else "")
                errors.append(f"{target['stem']}.png is also the walking sprite of other species' followers ({shown}): "
                              f"changing it would change theirs. Give {label} a walking sprite of its own instead")
            if not errors:
                colour_list = [expand(c) for c in palette]
                writes[target["directory"] / "sprite.png"] = write_indexed_png(width, height, pixels, colour_list)
                # (a sheet on a battle palette has none of its own: the build writes the group's normal.pal)
                if group is None:
                    writes[target["directory"] / "sprite.pal"] = write_palette(colour_list).encode()
                elif (target["directory"] / "sprite.pal").is_file():
                    writes[target["directory"] / "sprite.pal"] = None
    else:
        if picture is None:
            return fail("Give the new walking sprite's PNG")
        width, height = picture.width, picture.height
        frames = width // height if height and width % height == 0 else 0
        code = f"{WALKING_CODE}{name.upper()}{f'_FORM_{form}' if form else ''}"
        folder = ACTORS / "pokemon" / (f"{name}_form_{form}" if form else name)
        if (frames, height) not in LAYOUTS:
            errors.append(f"the PNG is {width} by {height} pixels: a walking sprite is one row of 6 or 8 square frames, "
                          "32x32 (or 6 of 64x64): up, up step, down, down step, left, left step, and for 8 frames "
                          "right, right step")
        if code in code_names() or folder.exists():
            errors.append(f"{code} exists already: pick its sheet on the Follower card instead")
        group = [r for r in follower_rows() if r["species"] == constant and r["form"] == form]
        if not group:
            errors.append(f"{label} has no follower rows to show a walking sprite")
        for requested in rows or []:
            if requested not in {r["row"] for r in group}:
                errors.append(f"{requested} is no follower row of {label}")
        wanted = [r for r in group if (not r["own"] if rows is None else r["row"] in rows)]
        for row in wanted:
            if row["own"]:
                errors.append(f"{row['row']} has a sheet of its own (followers/{row['row']}/sprite.png): replace that "
                              "sheet instead")
        if group and not wanted and not errors:
            errors.append(f"every follower row of {label} has a sheet of its own: replace one instead")
        pixels, palette, found, more = fit_sheet(picture, base, "the walking sprite", False)
        errors += found
        notes += more
        group_dir = overworld_palettes.group_name(constant, form)
        if not errors:
            # Re-indexed onto the group's battle palette (method F): the battle palettes colour every overworld sheet
            pixels, palette, reasons = onto_battle_palette(width, height, pixels, palette, group_dir, False)
            notes.append(f"Re-indexed onto {group_dir}'s battle palette (method F)")
            warnings += [f"the new walking sprite needs a look after the re-index: {r}" for r in reasons]
        item.update(code=code, stem=follower_stem(code), rows=[r["row"] for r in wanted], shared=[])
        # What the first row shows now, for comparison
        before = None
        for row in wanted[:1]:
            directory = actor_directory(row["code"])
            if (directory / "sprite.png").is_file() and ((directory / "sprite.pal").is_file() or
                                                         sheet_group(directory)):
                old = read_sheet(directory)
                before = (old[2], old[3], old[0], old[1], row["code"])
        if not errors:
            writes.update(new_sheet_writes(code, folder, width, height, pixels, [expand(c) for c in palette], group_dir,
                                           wanted))
            notes.append(f"A new object code, {code} ({frames} frames of {height}x{height}, {PROFILES[frames]}), after "
                         f"the walking Pokémon's; {len(wanted)} follower rows point at it")
    frames = width // height
    for index in range(frames):
        if not any(pixels[y * width + index * height + x] for y in range(height) for x in range(height)):
            warnings.append(f"Frame {index + 1} is empty (every pixel transparent)")
    used = set(pixels) - {0}
    notes.append(f"The sheet uses {len(used)} of its {COLOURS - 1} colours besides transparent")
    drawable = preview and width % height == 0 and (frames, height) in LAYOUTS
    item.update(changed=bool(writes), size=height, frames=frames, layout=PROFILES.get(frames, "?"), colours=len(used),
                palette=[colour_text(c) for c in palette], currentCode=before[4] if before else None)
    if drawable:
        item.update(strips=walking_strips(pixels, width, height, palette),
                    sheet=b64(colourise(*scaled(width, height, pixels, 2), palette)),
                    current=walking_strips(before[0], before[2], before[3], before[1]) if before else None)
    return {"errors": errors, "warnings": warnings, "notes": notes, "writes": writes, "item": item}


def follower_code_text(text: str, after: str, code: str) -> str:
    """generated/obj_codes.txt with a follower code right after another (the female's after the male's)."""
    lines = text.splitlines(keepends=True)
    index = next((i for i, line in enumerate(lines) if line.split("#")[0].split("=")[0].strip() == after), None)
    if index is None:
        raise ArtError(f"generated/obj_codes.txt has no {after}")
    if not lines[index].endswith("\n"):
        lines[index] += "\n"
    return "".join(lines[:index + 1] + [f"{code}\n"] + lines[index + 1:])


def plan_female(species: str, form: int, png: bytes | None, pal: bytes | None, preview: bool = True) -> dict:
    """"Add a female sprite" on the Follower card (follower_sexes.py): a female follower row of her own for a species'
    or form whose male row shows both sexes, with her sheet in her folder (followers/<male row>_female/sprite.png),
    re-indexed onto the group's battle palette with F from the female battle art where the group has it. Her code,
    OBJ_CODE_FOLLOWER_<MALE ROW>_FEMALE, goes right after the male's (the codes after it renumber); her row copies
    the male's settings (offsets, gaps), with the profile of her sheet's frames."""
    errors, warnings, notes, writes = [], [], [], {}
    name, constant = species_names(species)
    label = display_name(POKEMON / name / f"form_{form}" if form else POKEMON / name)
    fail = lambda message: {"errors": [message], "warnings": [], "notes": [], "writes": {}, "item": None}  # noqa: E731
    if png is None:
        return fail("Give the female's walking sprite PNG")
    try:
        picture = read_png(png, "the female's walking sprite PNG")
        given = read_jasc(pal, "the female's walking sprite palette") if pal is not None else None
    except ArtError as error:
        return fail(str(error))
    base = [color5(c) for c in given[:COLOURS]] if given is not None and len(given) >= COLOURS else None
    if given is not None and base is None:
        errors.append(f"the palette has {len(given)} colours, not {COLOURS} (JASC; index 0 is transparent)")
    group = [r for r in follower_rows() if r["species"] == constant and r["form"] == form and not r["shiny"]]
    sexes = {r["data"]["follower"].get("sex"): r for r in group}
    if "GENDER_FEMALE" in sexes:
        return fail(f"{label} has a female follower row already ({sexes['GENDER_FEMALE']['row']}): import onto it")
    male = sexes.get("GENDER_MALE")
    if male is None:
        return fail(f"{label} has no male follower row (a female is added to a species whose male's row shows both)")
    row = f"{male['row']}_female"
    code = f"OBJ_CODE_FOLLOWER_{row.upper()}"
    folder = FOLLOWERS / row
    if code in code_names() or folder.exists():
        return fail(f"{code} exists already")
    width, height = picture.width, picture.height
    frames = width // height if height and width % height == 0 else 0
    if (frames, height) not in LAYOUTS:
        errors.append(f"the PNG is {width} by {height} pixels: a walking sprite is one row of 6 or 8 square frames, "
                      "32x32 (or 6 of 64x64): up, up step, down, down step, left, left step, and for 8 frames "
                      "right, right step")
    pixels, palette, found, more = fit_sheet(picture, base, "the female's walking sprite", False)
    errors += found
    notes += more
    group_dir = overworld_palettes.group_name(constant, form)
    if not errors:
        pixels, palette, reasons = onto_battle_palette(width, height, pixels, palette, group_dir, True)
        female_art = overworld_palettes.has_female_art(group_dir)
        notes.append(f"Re-indexed onto {group_dir}'s battle palette (method F{', from the female battle art' if female_art else ''})")
        warnings += [f"the female's sprite needs a look after the re-index: {r}" for r in reasons]
    before = None
    directory = actor_directory(male["code"])
    if (directory / "sprite.png").is_file() and ((directory / "sprite.pal").is_file() or sheet_group(directory)):
        old = read_sheet(directory)
        before = (old[2], old[3], old[0], old[1], male["code"])
    item = {"new": True, "code": code, "stem": follower_stem(code), "rows": [row], "shared": []}
    if not errors:
        record = LAYOUTS[(frames, height)]
        data = {k: v for k, v in male["data"].items() if k not in ("sprite", "palette", "texture_set_format",
                                                                     "sprite_batch")}
        data.update(sprite_atlas_size=record[1], sprite_controller_type=record[0], billboard_size=record[2],
                    scene_node_type=record[3])
        data["follower"] = {**data["follower"], "sex": "GENDER_FEMALE", "animation_profile": PROFILES[frames]}
        data["palette"] = {"pokemon": group_dir}
        writes[folder / "data.json"] = json_text(data)
        writes[folder / "sprite.png"] = write_indexed_png(width, height, pixels, [expand(c) for c in palette])
        writes[OBJ_CODES] = follower_code_text(OBJ_CODES.read_text(), f"OBJ_CODE_FOLLOWER_{male['row'].upper()}",
                                               code).encode()
        notes.append(f"A female follower row, {row} ({code}, {frames} frames of {height}x{height}, "
                     f"{PROFILES[frames]}), after the male's; the follower codes after it renumber")
    if frames:
        for index in range(frames):
            if not any(pixels[y * width + index * height + x] for y in range(height) for x in range(height)):
                warnings.append(f"Frame {index + 1} is empty (every pixel transparent)")
    used = set(pixels) - {0}
    drawable = preview and frames and (frames, height) in LAYOUTS
    item.update(changed=bool(writes), size=height, frames=frames, layout=PROFILES.get(frames, "?"), colours=len(used),
                palette=[colour_text(c) for c in palette], currentCode=before[4] if before else None)
    if drawable:
        item.update(strips=walking_strips(pixels, width, height, palette),
                    sheet=b64(colourise(*scaled(width, height, pixels, 2), palette)),
                    current=walking_strips(before[0], before[2], before[3], before[1]) if before else None)
    return {"errors": errors, "warnings": warnings, "notes": notes, "writes": writes, "item": item}


def walking_uploads(species: str, form: int, uploads: list[tuple[str, bytes]]) -> dict:
    """The follower sheets in an import's files (follower/<code>.png and .pal, loose or in the zip): each replaces the
    sheet its name says, if the group's follower rows show it."""
    errors, warnings, notes, writes, items = [], [], [], {}, []
    name, _ = species_names(species)
    sheets = walking_sheets(name, form)
    by_stem: dict[str, dict[str, bytes]] = {}
    for file, data in uploads:
        stem, _, extension = file.lower().rpartition(".")
        slot = by_stem.setdefault(stem, {})
        if extension in slot:
            errors.append(f"{file}: given twice")
        slot[extension] = data
    known = {sheet["stem"]: code for code, sheet in sheets.items()}
    for stem, files in by_stem.items():
        if stem not in known:
            warnings.append(f"{stem}: not a walking sprite of this group's follower rows "
                            f"({', '.join(sorted(known)) or 'it has none'}), ignored")
            continue
        plan = plan_walking(name, form, known[stem], files.get("png"), files.get("pal"))
        errors += [f"{stem}: {e}" for e in plan["errors"]]
        warnings += [f"{stem}: {w}" for w in plan["warnings"]]
        notes += [f"{stem}: {n}" for n in plan["notes"]]
        writes.update(plan["writes"])
        if plan["item"]:
            items.append(plan["item"])
    return {"errors": errors, "warnings": warnings, "notes": notes, "writes": writes, "items": items}


def walking_check(species: str, form: int, sheet: str | None, files: list[Path], rows: list[str] | None,
                  write: bool, female: bool = False) -> dict:
    """The dedicated import of the Follower card: a PNG and/or a palette for the sheet an object code shows, or for
    a new one (sheet None), or with female a female follower row of her own (plan_female); the result is battle
    sprite's check shape with the preview item in "walking"."""
    uploads, _ = gather(files)
    png = next((d for n, d in uploads if n.lower().endswith(".png")), None)
    pal = next((d for n, d in uploads if n.lower().endswith(".pal")), None)
    plan = plan_female(species, form, png, pal) if female else plan_walking(species, form, sheet, png, pal, rows)
    errors, writes = plan["errors"], plan["writes"]
    if write and not errors:
        write_files(writes)
    result = {"ok": not errors, "check": not write, "errors": errors, "warnings": plan["warnings"],
              "notes": plan["notes"], "changed": sorted(rel(p) for p in writes),
              "walking": [plan["item"]] if plan["item"] else []}
    if errors:
        result["message"] = f"Can't import: {errors[0]}" + (f" (and {len(errors) - 1} more)" if len(errors) > 1 else "")
    elif not writes:
        result["message"] = "Nothing changes: the sheet is the same as the walking sprite's"
    else:
        result["message"] = f"{'Wrote' if write else 'Writes'} {len(writes)} files"
    return result


def info(folder: Path) -> dict:
    """What the group has, and whether its sheets are another group's (a form's copy of its species')."""
    group = Group(folder)
    out = {"ok": True, "folder": rel(folder), "images": [n for n in IMAGES if n in group.images],
           "cells": {side: len(group.rigs[side]["cells"]) for side in mcss.SIDES}}
    if folder.name.startswith("form_"):
        species = folder.parent
        out["copyOfSpecies"] = all((folder / f"{side}.png").read_bytes() == (species / f"{side}.png").read_bytes()
                                   for side in mcss.SIDES if (species / f"{side}.png").is_file())
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    for name in ("walking-check", "walking-import"):
        p = commands.add_parser(name)
        p.add_argument("species")
        p.add_argument("--form", type=int, default=0)
        p.add_argument("--sheet", help="the object code whose sheet to replace; without it a new walking sprite")
        p.add_argument("--rows", help="the follower rows (comma separated) a new walking sprite is for")
        p.add_argument("--female", action="store_true", help="a female follower row of her own, with this sheet")
        p.add_argument("files", type=Path, nargs="*")
    p = commands.add_parser("walking-new")
    p.add_argument("species")
    p.add_argument("--form", type=int, default=0)
    p.add_argument("--frames", type=int, choices=sorted(PROFILES), help="6 (mirrored) or 8 (asymmetric)")
    p.add_argument("--template", choices=SHEET_TEMPLATES, default="current")
    p.add_argument("--write", action="store_true", help="write the files (without it, only the check)")
    for name in ("export", "check", "import", "info"):
        p = commands.add_parser(name)
        p.add_argument("species")
        p.add_argument("--form", type=int, default=0)
        if name == "export":
            p.add_argument("out", type=Path)
        elif name != "info":
            p.add_argument("files", type=Path, nargs="*")
            p.add_argument("--stills-from-sheets", action="store_true")
            p.add_argument("--no-preview", action="store_true")
    args = parser.parse_args()
    try:
        if args.command == "walking-new":
            result = new_sheet(args.species, args.form, args.frames, args.template, args.write)
            print(json.dumps(result, ensure_ascii=False))
            sys.exit(0 if result["ok"] or not args.write else 1)
        if args.command.startswith("walking-"):
            rows = [r for r in (args.rows or "").split(",") if r] if args.rows is not None else None
            result = walking_check(args.species, args.form, args.sheet, args.files, rows, args.command == "walking-import",
                                   args.female)
            print(json.dumps(result, ensure_ascii=False))
            sys.exit(0 if result["ok"] or args.command == "walking-check" else 1)
        folder = folder_of(args.species, args.form)
        if args.command == "export":
            result = export(folder, args.out)
        elif args.command == "info":
            result = info(folder)
        else:
            result = check(folder, args.files, args.stills_from_sheets, args.command == "import", not args.no_preview)
    except (ArtError, mcss.RigError, ValueError, OSError) as error:
        print(json.dumps({"ok": False, "message": str(error), "errors": [str(error)]}))
        sys.exit(1)
    print(json.dumps(result, ensure_ascii=False))
    if args.command == "import" and not result["ok"]:
        sys.exit(1)


if __name__ == "__main__":
    main()
