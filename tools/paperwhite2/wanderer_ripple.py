#!/usr/bin/env python3
"""The wanderers' own copy of the rippling water phenomenon's model, so that the ring round a wanderer in the water
can be drawn apart from the real rippling spots (docs/paperwhite2/encounters.md, "Wanderers on water", "The ring's
own art").

The phenomenon (ENCOUNT_EFFECT_WATER_0, src/ov036/fldeff_encount.c's spec, mdlId 72) is a model of the field effects'
archive (a/0/7/4), file 72 indoors and 73 outdoors (the same two textures, the models' materials apart): uo_kage01, a
16 by 16 texture of 16 colours (the fish's shadow and its rim), and uo_kage02, 16 by 16 of 4 colours (the ring's
blob); index 0 is clear in both. Its animation (files 119 and 120, a joint animation) scales and fades them, so the
copy keeps the model and swaps only the textures' pixels and colours.

The art is one PNG, RIPPLE (res/paperwhite2/wanderer_ripple/ripple.png), 32 by 16: uo_kage01 on the left, uo_kage02 on
the right, transparent where clear; the left half at most 15 colours besides, the right half at most 3. The build adds
the two models, the copy's textures patched in place, before the encounter data's member of a/1/2/7 (encounters.py's
archive: the tables, these two, then the encounter data, so that member stays the last), which
paperwhite2_wanderers.c loads for its rings.

    wanderer_ripple.py export PNG
        # the original art (from the extracted a/0/7/4) as RIPPLE's PNG, as the repository's default was made
    wanderer_ripple.py list
        # the editor's Sprite sheets entry (a JSON list)
    wanderer_ripple.py check PNG [--preview OUT]
        # whether PNG packs (exit 1 and a last line on stderr where it doesn't); OUT is the art as the game draws it
    wanderer_ripple.py members
        # the two models' sizes, as the build would add them
"""
import argparse
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.data.datajson import DataError  # noqa: E402
from tools.data.narc import read_narc  # noqa: E402
from tools.data.nitro_2d import color5, read_indexed_png, read_rgba_png, write_rgba_png  # noqa: E402

TOOL = "tools/paperwhite2/wanderer_ripple.py"
RIPPLE = ROOT / "res" / "paperwhite2" / "wanderer_ripple" / "ripple.png"
EFFECTS = ROOT / "extract" / "w2_us" / "files" / "a" / "0" / "7" / "4"
# The phenomenon's models, indoors then outdoors (FieldEffects_GetAreaIsExterior adds 1)
MODELS = [72, 73]
SIZE = 16
# Each texture's name in the models, and its colours (a 4-bit texture's 16, a 2-bit one's 4), left to right in RIPPLE
TEXTURES = [("uo_kage01", 16), ("uo_kage02", 4)]
WIDTH, HEIGHT = SIZE * len(TEXTURES), SIZE
ABOUT = (
    "The ring round a wanderer sitting in the water: the wanderers' own copy of the rippling water phenomenon's art, "
    "so that it can look apart from the real rippling spots (which keep the original). Two 16×16 pictures side by "
    "side: on the left the shadow with its rim (up to 15 colors), on the right the ring's blob (up to 3 colors); "
    "transparent pixels are clear. The phenomenon's animation scales and fades them as the original's. The build packs "
    "this PNG into the copy.")


def texture_block(model: bytes) -> int:
    """The offset of a model file's TEX0 block."""
    count = struct.unpack_from("<H", model, 14)[0]
    for offset in struct.unpack_from(f"<{count}I", model, 16):
        if model[offset:offset + 4] == b"TEX0":
            return offset
    raise DataError("the phenomenon's model has no textures")


def dictionary(model: bytes, offset: int) -> list[tuple[str, int]]:
    """A Nitro dictionary's names and their data's offsets."""
    count = model[offset + 1]
    datum = offset + 12 + 4 * count
    size = struct.unpack_from("<H", model, datum)[0]
    names = datum + 4 + size * count
    return [(model[names + 16 * i:names + 16 * (i + 1)].split(b"\0")[0].decode("ascii"), datum + 4 + size * i)
            for i in range(count)]


def textures(model: bytes) -> dict[str, tuple[int, int, int]]:
    """Each texture's texels' offset and its palette's, and its bits a pixel, by name."""
    base = texture_block(model)
    texels = base + struct.unpack_from("<I", model, base + 20)[0]
    palettes = base + struct.unpack_from("<I", model, base + 56)[0]
    by_palette = {name.removesuffix("_pl"): palettes + (struct.unpack_from("<H", model, entry)[0] << 3)
                  for name, entry in dictionary(model, base + struct.unpack_from("<I", model, base + 52)[0])}
    out = {}
    for name, entry in dictionary(model, base + struct.unpack_from("<H", model, base + 14)[0]):
        params = struct.unpack_from("<I", model, entry)[0]
        bits = {2: 2, 3: 4}.get((params >> 26) & 7)
        width, height = 8 << ((params >> 20) & 7), 8 << ((params >> 23) & 7)
        if bits is None or (width, height) != (SIZE, SIZE) or name not in by_palette:
            raise DataError(f"the phenomenon's texture {name} isn't a 16 by 16 texture of 4 or 16 colours")
        out[name] = (texels + ((params & 0xffff) << 3), by_palette[name], bits)
    return out


def originals() -> list[bytes]:
    if not EFFECTS.is_file():
        raise DataError(f"{EFFECTS.relative_to(ROOT)} isn't extracted")
    files = read_narc(EFFECTS.read_bytes())
    return [bytes(files[number]) for number in MODELS]


def to_rgb(color: int) -> tuple[int, int, int]:
    return tuple(((color >> shift) & 31) * 255 // 31 for shift in (0, 5, 10))


def decode(model: bytes) -> bytes:
    """The model's two textures as RIPPLE's RGBA pixels."""
    found = textures(model)
    pixels = bytearray(WIDTH * HEIGHT * 4)
    for column, (name, colors) in enumerate(TEXTURES):
        texels, palette, bits = found[name]
        table = struct.unpack_from(f"<{colors}H", model, palette)
        for i in range(SIZE * SIZE):
            per = 8 // bits
            index = (model[texels + i // per] >> (bits * (i % per))) & (colors - 1)
            if index:
                at = ((i // SIZE) * WIDTH + column * SIZE + i % SIZE) * 4
                pixels[at:at + 4] = bytes((*to_rgb(table[index]), 255))
    return bytes(pixels)


def read_art(path: Path) -> bytes:
    """A PNG's RGBA pixels: an RGB(A) PNG's, or an indexed one's with index 0 clear."""
    try:
        width, height, pixels = read_rgba_png(path)
    except ValueError:
        width, height, indices, colors = read_indexed_png(path)
        pixels = b"".join(bytes((*colors[i][:3], 255)) if i else bytes(4) for i in indices)
    if (width, height) != (WIDTH, HEIGHT):
        raise DataError(f"{path}: {width} by {height}, not {WIDTH} by {HEIGHT}")
    return bytes(pixels)


def patch(model: bytes, pixels: bytes) -> bytes:
    """The model with its textures drawn from RIPPLE's pixels: each half's colours in its palette (index 0 clear, the
    original's index kept for a colour it has, so that the original art packs as it was), its texels from them."""
    out = bytearray(model)
    found = textures(model)
    for column, (name, colors) in enumerate(TEXTURES):
        texels, palette, bits = found[name]
        table = list(struct.unpack_from(f"<{colors}H", model, palette))
        wanted = []
        for i in range(SIZE * SIZE):
            at = ((i // SIZE) * WIDTH + column * SIZE + i % SIZE) * 4
            if pixels[at + 3] >= 128:
                five = color5(pixels[at:at + 3])
                wanted.append(five[0] | five[1] << 5 | five[2] << 10)
            else:
                wanted.append(None)
        distinct = sorted({c for c in wanted if c is not None}, key=wanted.index)
        if len(distinct) > colors - 1:
            side = "left" if column == 0 else "right"
            raise DataError(f"the {side} half has {len(distinct)} colors, more than its {colors - 1}")
        index_of = {}
        spare = [i for i in range(1, colors) if table[i] not in distinct]
        for color in distinct:
            index_of[color] = next((i for i in range(1, colors) if table[i] == color), None)
        for color in distinct:
            if index_of[color] is None:
                index_of[color] = spare.pop(0)
                table[index_of[color]] = color
        struct.pack_into(f"<{colors}H", out, palette, *table)
        per = 8 // bits
        for byte in range(SIZE * SIZE // per):
            value = 0
            for k in range(per):
                color = wanted[byte * per + k]
                value |= (0 if color is None else index_of[color]) << (bits * k)
            out[texels + byte] = value
    return bytes(out)


def members(art: Path = RIPPLE) -> list[bytes]:
    """The two models as the build adds them: the originals where RIPPLE is missing."""
    models = originals()
    if not art.is_file():
        return models
    pixels = read_art(art)
    return [patch(model, pixels) for model in models]


def sheets() -> list[dict]:
    return [{"name": "wanderer_ripple", "title": "Wanderers' ring on the water",
             "path": RIPPLE.relative_to(ROOT).as_posix(), "tool": TOOL, "width": WIDTH, "height": HEIGHT,
             "description": ABOUT}]


def check(path: Path, preview: Path | None):
    pixels = read_art(path)
    model = patch(originals()[0], pixels)
    if preview:
        preview.write_bytes(write_rgba_png(WIDTH, HEIGHT, decode(model)))
    print("packs: the wanderers' ring will show it")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    command = commands.add_parser("export", help="the original art as a PNG")
    command.add_argument("png", type=Path)
    commands.add_parser("list", help="the editor's Sprite sheets entry")
    command = commands.add_parser("check", help="whether a PNG packs")
    command.add_argument("png", type=Path)
    command.add_argument("--preview", type=Path)
    commands.add_parser("members", help="the models' sizes")
    args = parser.parse_args()
    try:
        if args.command == "export":
            args.png.parent.mkdir(parents=True, exist_ok=True)
            args.png.write_bytes(write_rgba_png(WIDTH, HEIGHT, decode(originals()[0])))
        elif args.command == "list":
            print(json.dumps(sheets()))
        elif args.command == "check":
            check(args.png, args.preview)
        else:
            for number, model in zip(MODELS, members()):
                print(f"model {number}: {len(model)} bytes")
    except (DataError, ValueError) as error:
        sys.exit(f"wanderer_ripple.py: {error}")


if __name__ == "__main__":
    main()
