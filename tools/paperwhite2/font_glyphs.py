#!/usr/bin/env python3
"""Paper White 2's font glyphs: redraw glyphs of the game's fonts (ARCID_FONT, a/0/2/3) from PNGs.

    font_glyphs.py dump FONT_ARCHIVE FONT TEXT OUTPUT_PNG     # the glyphs of TEXT's characters in font FONT
    font_glyphs.py patch FONT_ARCHIVE GLYPH_DIR OUTPUT        # the archive with GLYPH_DIR's glyphs in place
    font_glyphs.py preview FONT_ARCHIVE GLYPH_DIR FONT TEXT OUTPUT_PNG   # TEXT as the font draws it, with them

The fonts are Nitro fonts (src/system/gf_font.c's reading of them): each glyph a cell of 3 bytes (its x, width and
advance) and then its pixels, 2 bits each, row after row. A glyph's PNG is its pixels, the cell's size, in 4 colours
by the glyph's values: 0 the background (white), 1 the letter (black), 2 its shadow (grey), 3 the third shade (light
grey), as `dump` writes them; a pixel is read as the value whose colour it is nearest. GLYPH_DIR
(res/paperwhite2/fonts/) holds one PNG a glyph, named font<FONT>_<character's hex code>.png (font1_00e9.png is the
small font's é). Its widths stay the old glyph's unless a JSON of the same name gives them: "x" (the pixels before
the glyph), "width" (its drawn width) and "advance" (how far the next character starts), the cell's three bytes. The
font also keeps each glyph's advance in a packed table of its own (gf_font.c's GFL_FontGetCharWidthDynamic: a 2-bit
class a glyph, the first three classes the font's three common widths), which measures strings; a new advance must be
one of those three (`dump` prints them), so the glyph's class is set to it. A glyph the font doesn't have, or a PNG that isn't its
cell's size, is an error. Only the hack's build patches (configure.py --hack).
"""
import argparse
import json
import re
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.data.narc import read_narc, write_narc  # noqa: E402
from tools.data.nitro_2d import read_indexed_png, write_indexed_png  # noqa: E402

COLOURS = [(255, 255, 255), (0, 0, 0), (128, 128, 128), (200, 200, 200)]
NAME = re.compile(r"^font(\d+)_([0-9a-f]{4})\.png$")


class FontError(Exception):
    pass


def blocks(data: bytes) -> dict[bytes, list[int]]:
    """Each block's offsets in the file, after its 8-byte header, by its magic as the file stores it."""
    found: dict[bytes, list[int]] = {}
    header_size = struct.unpack_from("<H", data, 0x0c)[0]
    count = struct.unpack_from("<H", data, 0x0e)[0]
    offset = header_size
    for _ in range(count):
        magic = data[offset:offset + 4]
        size = struct.unpack_from("<I", data, offset + 4)[0]
        found.setdefault(magic, []).append(offset + 8)
        offset += size
    return found


class Font:
    def __init__(self, data: bytes):
        self.data = bytearray(data)
        found = blocks(data)
        if b"FNIF" not in found or b"PLGC" not in found:
            raise FontError("not a Nitro font")
        self.glyphs = found[b"PLGC"][0]
        self.cell_width, self.cell_height, self.cell_size = struct.unpack_from("<BBH", data, self.glyphs)
        self.bpp = data[self.glyphs + 6]
        if self.bpp != 2:
            raise FontError(f"{self.bpp} bits a pixel, not 2")
        self.maps = found.get(b"PAMC", [])
        # The packed widths (FINF's width offset): three common widths, then the offset of the 2-bit classes
        self.widths = struct.unpack_from("<I", data, found[b"FNIF"][0] + 0x0c)[0]
        self.common = list(data[self.widths:self.widths + 3])

    def set_advance(self, index: int, advance: int):
        """A glyph's measured advance, one of the common widths, by its class."""
        if advance not in self.common:
            raise FontError(f"an advance of {advance}: the font's measured widths take only {self.common}")
        classes = self.widths + struct.unpack_from("<I", self.data, self.widths + 4)[0]
        bit = index * 2
        shift = 6 - (bit & 7)
        byte = classes + (bit >> 3)
        self.data[byte] = (self.data[byte] & ~(3 << shift)) | (self.common.index(advance) << shift)

    def index(self, code: int) -> int | None:
        for offset in self.maps:
            first, last, method = struct.unpack_from("<HHH", self.data, offset)
            if not first <= code <= last:
                continue
            body = offset + 12
            if method == 0:
                return struct.unpack_from("<H", self.data, body)[0] + code - first
            if method == 1:
                value = struct.unpack_from("<H", self.data, body + 2 * (code - first))[0]
                return None if value == 0xffff else value
            pairs = struct.unpack_from("<H", self.data, body)[0]
            for i in range(pairs):
                char, glyph = struct.unpack_from("<HH", self.data, body + 2 + 4 * i)
                if char == code:
                    return glyph
        return None

    def pixel_bytes(self, index: int) -> tuple[int, int]:
        """Where a glyph's pixels start in the file, after its cell's three bytes, and how many bytes they take."""
        return self.glyphs + 8 + index * self.cell_size + 3, self.cell_size - 3

    def glyph_pixels(self, index: int) -> list[int]:
        start, size = self.pixel_bytes(index)
        bits = int.from_bytes(self.data[start:start + size], "big")
        return [(bits >> (size * 8 - 2 * (i + 1))) & 3 for i in range(self.cell_width * self.cell_height)]

    def set_glyph_pixels(self, index: int, pixels: list[int]):
        start, size = self.pixel_bytes(index)
        bits = 0
        for value in pixels:
            bits = (bits << 2) | value
        bits <<= size * 8 - 2 * len(pixels)
        self.data[start:start + size] = bits.to_bytes(size, "big")

    def set_metrics(self, index: int, x: int, width: int, advance: int):
        start = self.glyphs + 8 + index * self.cell_size
        self.data[start:start + 3] = bytes((x, width, advance))
        self.set_advance(index, advance)

    def metrics(self, index: int) -> tuple[int, int, int]:
        """A glyph's x, width and advance, its cell's first three bytes."""
        start = self.glyphs + 8 + index * self.cell_size
        return tuple(self.data[start:start + 3])


def dump(archive: Path, font: int, text: str, output: Path):
    fonts = read_narc(archive.read_bytes())
    f = Font(fonts[font])
    gap = 2
    width = len(text) * (f.cell_width + gap)
    pixels = [0] * (width * f.cell_height)
    for n, char in enumerate(text):
        index = f.index(ord(char))
        if index is None:
            raise FontError(f"font {font} has no {char!r} (U+{ord(char):04X})")
        for y in range(f.cell_height):
            for x in range(f.cell_width):
                pixels[y * width + n * (f.cell_width + gap) + x] = f.glyph_pixels(index)[y * f.cell_width + x]
    output.write_bytes(write_indexed_png(width, f.cell_height, bytes(pixels), COLOURS))
    for char in text:
        x, glyph, advance = f.metrics(f.index(ord(char)))
        print(f"U+{ord(char):04X} {char}: cell {f.cell_width}x{f.cell_height}, x {x}, width {glyph}, advance {advance}")
    print(f"font {font}'s common widths: {f.common}")


def nearest(colour) -> int:
    return min(range(4), key=lambda i: sum((a - b) ** 2 for a, b in zip(COLOURS[i], colour[:3])))


def patch(archive: Path, glyph_dir: Path, output: Path):
    fonts = read_narc(archive.read_bytes())
    changed: dict[int, Font] = {}
    for path in sorted(glyph_dir.glob("*.png")) if glyph_dir.is_dir() else []:
        match = NAME.match(path.name)
        if not match:
            raise FontError(f"{path}: not named font<N>_<hex code>.png")
        number, code = int(match[1]), int(match[2], 16)
        if number >= len(fonts):
            raise FontError(f"{path}: there is no font {number}")
        f = changed.setdefault(number, Font(fonts[number]))
        index = f.index(code)
        if index is None:
            raise FontError(f"{path}: font {number} has no U+{code:04X}")
        width, height, pixels, colours = read_indexed_png(path)
        if (width, height) != (f.cell_width, f.cell_height):
            raise FontError(f"{path}: {width}x{height}, not the font's cell, {f.cell_width}x{f.cell_height}")
        f.set_glyph_pixels(index, [nearest(colours[p]) for p in pixels])
        metrics = path.with_suffix(".json")
        if metrics.exists():
            values = json.loads(metrics.read_text())
            x, glyph, advance = f.metrics(index)
            try:
                f.set_metrics(index, values.get("x", x), values.get("width", glyph), values.get("advance", advance))
            except FontError as error:
                raise FontError(f"{metrics}: {error}") from None
    for number, f in changed.items():
        fonts[number] = bytes(f.data)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(write_narc(fonts))


def preview(archive: Path, glyph_dir: Path, font: int, text: str, output: Path, scale: int = 4):
    """TEXT laid out by each glyph's x and advance, as the game prints a line, in the patched font."""
    tmp = output.with_suffix(".narc")
    patch(archive, glyph_dir, tmp)
    f = Font(read_narc(tmp.read_bytes())[font])
    tmp.unlink()
    indices = []
    for char in text:
        index = f.index(ord(char))
        if index is None:
            raise FontError(f"font {font} has no {char!r}")
        indices.append(index)
    width = sum(f.metrics(i)[2] for i in indices) + f.cell_width
    pixels = [0] * (width * f.cell_height)
    pen = 0
    for index in indices:
        x0, _, advance = f.metrics(index)
        cell = f.glyph_pixels(index)
        for y in range(f.cell_height):
            for x in range(f.cell_width):
                value = cell[y * f.cell_width + x]
                if value and 0 <= pen + x < width:
                    pixels[y * width + pen + x] = value
        pen += advance
    big = bytes(pixels[(y // scale) * width + x // scale] for y in range(f.cell_height * scale)
                for x in range(width * scale))
    output.write_bytes(write_indexed_png(width * scale, f.cell_height * scale, big, COLOURS))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    d = sub.add_parser("dump")
    d.add_argument("archive", type=Path)
    d.add_argument("font", type=int)
    d.add_argument("text")
    d.add_argument("output", type=Path)
    p = sub.add_parser("patch")
    p.add_argument("archive", type=Path)
    p.add_argument("glyphs", type=Path)
    p.add_argument("output", type=Path)
    v = sub.add_parser("preview")
    v.add_argument("archive", type=Path)
    v.add_argument("glyphs", type=Path)
    v.add_argument("font", type=int)
    v.add_argument("text")
    v.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        if args.command == "dump":
            dump(args.archive, args.font, args.text, args.output)
        elif args.command == "preview":
            preview(args.archive, args.glyphs, args.font, args.text, args.output)
        else:
            patch(args.archive, args.glyphs, args.output)
    except FontError as error:
        sys.exit(f"error: {error}")


if __name__ == "__main__":
    main()
