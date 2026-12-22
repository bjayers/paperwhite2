#!/usr/bin/env python3
"""The field's actor models in res/field/actors/: dump writes them from the ROM once, and pack builds the model table
(a/0/4/7) and the models' graphics (a/0/4/8) from them, which the build does.

    field_actor_data.py dump extract/b2_us/files res/field/actors
    field_actor_data.py pack res/field/actors TABLE GRAPHICS

Each object code of generated/obj_codes.txt, which zone events and scripts give an actor, is a directory named
after it, hero/ for OBJ_CODE_HERO, pokemon/bulbasaur/ for the walking Pokémon's OBJ_CODE_POKEMON_BULBASAUR and
models/0/ for the 3D models' OBJ_CODE_MODEL_BIGROCK, with its record of the table in data.json, described by
field_actor.schema.json, and its graphics:

- a sprite (type "sprite") has sprite.png, its frames side by side, each a square 32 or 64 pixels wide, and
  sprite.pal, its 16 colors in JASC format, 0 transparent. The PNG's own palette only puts back the indices that an
  image editor reordered on saving; the .pal file sets the colors.
- a 3D model (type "model") has model.nsbmd, a Nitro model, unless data.json's "model" names the object code whose
  model it shows.
- a sprite can show another code's sprite.png instead, which data.json's "sprite" names, as Paper White 2's
  followers (followers/ for OBJ_CODE_FOLLOWER_) do with the walking Pokémon's and with each other's.
- an actor of type "none" has no graphics.

The table has the codes in the list's order. The graphics archive has the models, then the sprites, each in the order
of the codes that have one of their own (a sprite's "sprite_batch", 0 if it has none, puts it after those of a lower
batch), and the packer writes each code's place in it into the table, so a new code is a constant and a directory.
The sprites' texture sets are written from the PNGs, as the game's are, byte for byte, or as Pokeweb's follower
installer wrote them for a sprite whose "texture_set_format" is "pokeweb". When some codes have a "follower", the
table's archive gets the follower registry and positioning table as members 1 and 2
(tools/paperwhite2/following_data.py), and the follower's interactions, contextual dialogues and gifts, emotes,
effects and balls from res/paperwhite2/following/ as members 3 to 23 (tools/paperwhite2/following_assets.py), the
followers' palettes as member 24 (tools/paperwhite2/overworld_palettes.py), and the Entralink run's markers from
res/paperwhite2/entralink/ from member 25 (tools/paperwhite2/entralink_run.py).

Paper White 2: a Pokémon sheet (followers/, pokemon/) is on a battle group's palette: data.json's "palette" names the
group ("pokemon"), whose res/pokemon/<group>/normal.pal the texture set is written with, and the sheet has no
sprite.pal; or it opts out ("opt_out", with the reason) and keeps its sprite.pal
(docs/paperwhite2/design/follower-palette-remap.md, section 9).
"""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.datajson import DataError, label, load, load_schema, write  # noqa: E402
from tools.data.gen_constants import load as load_list  # noqa: E402
from tools.data.narc import read_narc, write_narc  # noqa: E402
from tools.data.nitro_2d import (color5, encode_characters, palette_indices, read_indexed_png,  # noqa: E402
                                 read_palette, write_indexed_png, write_palette)
from tools.data.nitro_btx import texture_set  # noqa: E402
from tools.paperwhite2 import entralink_run, following_assets, overworld_palettes  # noqa: E402
from tools.paperwhite2.following_data import members  # noqa: E402

TABLE = "a/0/4/7"
GRAPHICS = "a/0/4/8"
# A record of the table: FieldActorConfig in include/field/field_actor.h
RECORD = struct.Struct("<HBBBBBBBBBBBbbbHHHHHH")
TYPES = {0: "none", 1: "sprite", 2: "model"}
# A 3D model's resources other than its model, and a sprite's or no model's
NO_RESOURCE = 0xFFFF
COLORS = 16
FRAME_SIZES = (32, 64)
# The sprites' textures: GX_TEXFMT_PLTT16, color 0 transparent
TEXTURE_FORMAT = 3
GENDERS = {0: "GENDER_MALE", 1: "GENDER_FEMALE", 2: None}


def codes() -> list[tuple[str, int]]:
    """Returns the object codes and their values, in value order: the table's order."""
    found: dict[int, str] = {}
    for constant, number in load_list("obj_codes").items():
        found.setdefault(number, constant)
    return [(found[number], number) for number in sorted(found)]


GROUPS = (("POKEMON_", "pokemon"), ("MODEL_", "models"), ("FOLLOWER_", "followers"))


def directory(root: Path, code: str) -> Path:
    """Returns an object code's directory: pokemon/ for the walking Pokémon's, models/ for the 3D models'."""
    name = code.removeprefix("OBJ_CODE_")
    if name.lower() in [group for _, group in GROUPS]:
        raise DataError(f"{code} would be named as the directory of a group of object codes")
    for prefix, group in GROUPS:
        if name.startswith(prefix):
            return root / group / name.removeprefix(prefix).lower()
    return root / name.lower()


def sprite_frames(blob: bytes) -> tuple[int, int, bytes, list]:
    """Returns a sprite's texture set as one strip of its frames: its width, height, pixels and colors."""
    tex0 = 0x14
    texel_start = tex0 + struct.unpack_from("<I", blob, tex0 + 20)[0]
    palette_start = tex0 + struct.unpack_from("<I", blob, tex0 + 56)[0]
    dictionary = tex0 + 0x3C
    count = blob[dictionary + 1]
    records = dictionary + 8 + 4 * (count + 1) + 4
    frames = []
    for index in range(count):
        params, extra = struct.unpack_from("<II", blob, records + 8 * index)
        size = extra & 0x7FF
        if size != extra >> 11 & 0x7FF or (frames and size * size != len(frames[0])):
            raise SystemExit("a sprite's frames aren't squares of one size, which sprite.png can't hold")
        start = texel_start + ((params & 0xFFFF) << 3)
        data = blob[start:start + size * size // 2]
        frames.append(bytes(value for byte in data for value in (byte & 15, byte >> 4)))
    pixels = bytes(frames[index][y * size + x] for y in range(size) for index in range(count) for x in range(size))
    colors = [tuple(((value >> shift) & 31) * 255 // 31 for shift in (0, 5, 10))
              for (value,) in struct.iter_unpack("<H", blob[palette_start:palette_start + 2 * COLORS])]
    return size * count, size, pixels, colors


def sprite_texture_set(width: int, height: int, pixels: bytes, colors: list, texture_set_format: str = "game") -> bytes:
    """Returns the texture set of a strip of frames, named by their size and count as the game's are, or for the
    "pokeweb" format as Pokeweb's Following Pokémon installer wrote them (following0 and on, palette following)."""
    count = width // height
    frames = [bytes(pixels[y * width + index * height + x] for y in range(height) for x in range(height))
              for index in range(count)]
    pokeweb = texture_set_format == "pokeweb"
    base = "following" if pokeweb else f"t{height // 8}x{height // 8}x{count}"
    textures = [(f"{base}{index}" if pokeweb else f"{base}.{index}", height, height, TEXTURE_FORMAT, True,
                 encode_characters(height, height, frame, linear=True)) for index, frame in enumerate(frames)]
    palette = b"".join(struct.pack("<H", r | g << 5 | b << 10) for r, g, b in map(color5, colors))
    return texture_set(textures, [(base, palette)], ndspy=pokeweb)


def record_json(record: tuple, model_owner: str | None) -> dict:
    (_, entity, scene, shadow, footprint, reflections, billboard, atlas, controller, gender, width, height,
     x, y, z, resource, *others) = record
    data = {
        "$schema": "field_actor.schema.json",
        "type": TYPES[entity],
        "scene_node_type": scene,
        "shadow": bool(shadow),
        "footprint_type": footprint,
        "reflections": bool(reflections),
        "billboard_size": billboard,
        "sprite_atlas_size": atlas,
        "sprite_controller_type": controller,
        "gender": GENDERS[gender],
        "collision": {"width": width, "height": height},
        "offset": {"x": x, "y": y, "z": z},
    }
    if model_owner:
        data["model"] = model_owner
    return data


def dump(files: Path, root: Path):
    table = read_narc((files / TABLE).read_bytes())[0]
    graphics = read_narc((files / GRAPHICS).read_bytes())
    count = struct.unpack_from("<I", table, 0)[0]
    records = [RECORD.unpack_from(table, 4 + RECORD.size * index) for index in range(count)]
    code_list = codes()
    if [number for _, number in code_list] != [record[0] for record in records]:
        raise SystemExit("obj_codes.txt doesn't list the table's object codes in its order")
    owners: dict[int, str] = {}
    for (code, _), record in zip(code_list, records):
        entity, resource, others = record[1], record[15], record[16:20]
        expected = (NO_RESOURCE,) * 4 if entity == 2 else (0,) * 4
        if tuple(others) != expected or record[20] or (entity == 0 and resource):
            raise SystemExit(f"{code}: its record has resources the packer can't write again")
        path = directory(root, code)
        path.mkdir(parents=True, exist_ok=True)
        owner = None
        if entity == 2:
            owner = owners.get(resource)
            if owner is None:
                owners[resource] = code
                (path / "model.nsbmd").write_bytes(graphics[resource])
        elif entity == 1:
            width, height, pixels, colors = sprite_frames(graphics[resource])
            (path / "sprite.png").write_bytes(write_indexed_png(width, height, pixels, colors))
            (path / "sprite.pal").write_text(write_palette(colors))
        write(path / "data.json", record_json(record, owner))
    print(f"wrote {len(records)} object codes to {root}")


def check(condition: bool, path: Path, message: str):
    if not condition:
        raise DataError(f"{label(path)}: {message}")


def sprite(path: Path, texture_set_format: str = "game", data: dict | None = None) -> bytes:
    palette = path / "sprite.pal"
    image = path / "sprite.png"
    battle = (data or {}).get("palette", {}).get("pokemon")
    if battle is not None:
        # Paper White 2: a Pokémon sheet on its battle group's palette (tools/paperwhite2/overworld_palettes.py) is
        # written with the group's normal.pal
        check(image.is_file(), path, "a sprite needs sprite.png")
        check(not palette.is_file(), path, "has a sprite.pal although its \"palette\" puts it on "
              f"{battle}'s battle palette: new art is re-indexed with tools/paperwhite2/overworld_palettes.py remap "
              f"{label(path)} {battle}")
        try:
            colors = overworld_palettes.group_palettes(battle)[0]
        except OSError:
            raise DataError(f"{label(path)}: \"palette\" names {battle}, which has no normal.pal and shiny.pal in "
                            "res/pokemon") from None
    else:
        check(palette.is_file() and image.is_file(), path, "a sprite needs sprite.png and sprite.pal")
        colors = read_palette(palette)
    check(len(colors) == COLORS, palette, f"must have {COLORS} colors, not {len(colors)}")
    width, height, pixels, png_colors = read_indexed_png(image)
    check(height in FRAME_SIZES and width % height == 0, image,
          f"must be frames side by side, each square and {' or '.join(map(str, FRAME_SIZES))} pixels wide, "
          f"not {width} by {height}")
    check(width // height <= 255, image, "has more frames than a texture set can name")
    # (a sheet on a battle palette has its PNG's indices as they are: its PNG palette is the one it was re-indexed
    # with, which a later edit of normal.pal leaves behind)
    indices = pixels if battle is not None else palette_indices(image, pixels, png_colors, colors)
    return sprite_texture_set(width, height, indices, colors, texture_set_format)


def check_palette(path: Path, data: dict, own_sprite: bool):
    """Paper White 2: a Pokémon sheet's or follower row's "palette" (tools/paperwhite2/overworld_palettes.py)."""
    palette = data.get("palette")
    pokemon_sheet = own_sprite and path.parent.name in ("followers", "pokemon")
    check(palette is not None or not pokemon_sheet, path,
          "a Pokémon sheet needs a \"palette\": re-index it onto its battle palette with "
          f"tools/paperwhite2/overworld_palettes.py remap {label(path)} GROUP, or give it an \"opt_out\"")
    if palette is None:
        return
    check(data["type"] == "sprite", path, "only a sprite has a \"palette\"")
    check(("opt_out" in palette) != ("pokemon" in palette), path,
          "a \"palette\" has a \"pokemon\" or an \"opt_out\", not both")
    if "opt_out" in palette:
        check(not own_sprite or (path / "sprite.pal").is_file(), path, "an opted-out sheet keeps its sprite.pal")
    if "map" in palette:
        check(not own_sprite and "follower" in data, path,
              "only a follower row that shows another code's sheet has a \"map\"")


def pack(root: Path, table_output: Path, graphics_output: Path):
    schema = load_schema(root / "field_actor.schema.json")
    entries = []
    for code, number in codes():
        path = directory(root, code)
        check(number <= 0xFFFF, path, f"{code} is {number:#x}, more than an object code can be")
        check(path.is_dir(), path, f"{code} has no directory")
        data = load(path / "data.json", schema)
        own_model = (path / "model.nsbmd").is_file()
        check(data["type"] == "model" or "model" not in data and not own_model, path,
              "only a 3D model (type \"model\") has a model.nsbmd or a \"model\"")
        check(not (own_model and "model" in data), path, "a model has its own model.nsbmd or a \"model\", not both")
        own_sprite = (path / "sprite.png").is_file()
        check(data["type"] == "sprite" or not ({"sprite", "sprite_batch", "texture_set_format"} & data.keys()), path,
              "only a sprite (type \"sprite\") has a \"sprite\", \"sprite_batch\" or \"texture_set_format\"")
        check(not (own_sprite and "sprite" in data), path, "a sprite has its own sprite.png or a \"sprite\", not both")
        check("sprite" not in data or not ({"sprite_batch", "texture_set_format"} & data.keys()), path,
              "a sprite that shows another code's sprite.png has no \"sprite_batch\" or \"texture_set_format\"")
        check_palette(path, data, own_sprite)
        entries.append((code, number, path, data))
    models: list[bytes] = []
    model_index: dict[str, int] = {}
    for code, _, path, data in entries:
        if data["type"] == "model" and "model" not in data:
            check((path / "model.nsbmd").is_file(), path, "a model without \"model\" needs model.nsbmd")
            model_index[code] = len(models)
            models.append((path / "model.nsbmd").read_bytes())
    # The sprites in the order of the codes that have one of their own, those of a later "sprite_batch" after them
    sprites: list[bytes] = []
    sprite_index: dict[str, int] = {}
    owners = [(data.get("sprite_batch", 0), position, code, path, data)
              for position, (code, _, path, data) in enumerate(entries)
              if data["type"] == "sprite" and "sprite" not in data]
    sprite_size: dict[str, int] = {}
    for _, _, code, path, data in sorted(owners, key=lambda owner: owner[:2]):
        sprite_index[code] = len(models) + len(sprites)
        sprites.append(sprite(path, data.get("texture_set_format", "game"), data))
        sprite_size[code] = read_indexed_png(path / "sprite.png")[1]
    records = []
    followers = []
    palettes = []
    walking = []
    by_code = {code: data for code, _, _, data in entries}
    for code, number, path, data in entries:
        if "follower" in data:
            owner = data.get("sprite", code)
            check(data["type"] == "sprite" and owner in sprite_index, path, "a follower is a sprite")
            followers.append((number, len(records), sprite_index[owner], sprite_size[owner], data["follower"]))
            try:
                palettes.append((number, overworld_palettes.row_palettes(data, by_code[owner]),
                                 overworld_palettes.row_alternates(data, by_code[owner])))
            except (ValueError, OSError) as error:
                raise DataError(f"{label(path)}: {error}") from None
        elif data["type"] == "sprite":
            # (a walking Pokémon sheet's code, coloured by its battle group as an individual, shiny or varied)
            owner = by_code.get(data.get("sprite", code), {})
            try:
                walking.append((number, overworld_palettes.sheet_palettes(owner),
                                overworld_palettes.sheet_alternates(owner)))
            except OSError as error:
                raise DataError(f"{label(path)}: {error}") from None
        if data["type"] == "sprite":
            owner = data.get("sprite", code)
            check(owner in sprite_index, path,
                  f"{owner} is no sprite with a sprite.png of its own, which a \"sprite\" must name")
            resource = sprite_index[owner]
        elif data["type"] == "model":
            owner = data.get("model", code)
            check(owner in model_index, path, f"{owner} is no 3D model with a model.nsbmd of its own, which a \"model\" "
                  "must name")
            resource = model_index[owner]
        else:
            resource = 0
        others = (NO_RESOURCE,) * 4 if data["type"] == "model" else (0,) * 4
        gender = next(key for key, value in GENDERS.items() if value == data["gender"])
        records.append(RECORD.pack(
            number, {value: key for key, value in TYPES.items()}[data["type"]], data["scene_node_type"],
            data["shadow"], data["footprint_type"], data["reflections"], data["billboard_size"],
            data["sprite_atlas_size"], data["sprite_controller_type"], gender, data["collision"]["width"],
            data["collision"]["height"], data["offset"]["x"], data["offset"]["y"], data["offset"]["z"], resource,
            *others, 0))
    table = [struct.pack("<I", len(records)) + b"".join(records)]
    if followers:
        # Paper White 2: the Following Pokémon's registry and positioning (tools/paperwhite2/following_data.py), then
        # its interactions, contextual dialogues and gifts, emotes, effects and balls
        # (tools/paperwhite2/following_assets.py)
        try:
            table += members(followers, len(records), len(models) + len(sprites), followers[0][0], followers[0][1],
                             load_list("species"))
        except ValueError as error:
            raise DataError(f"{label(root)}: {error}") from error
        table += following_assets.members()
        # Paper White 2: the overworld Pokémon's palettes, each follower row's and walking sheet's normal and shiny
        # colours from its battle group, and its alternate shiny ones (tools/paperwhite2/overworld_palettes.py,
        # paperwhite2_actor_palettes.c)
        try:
            table.append(overworld_palettes.palette_member(palettes, followers[0][0], walking))
        except ValueError as error:
            raise DataError(f"{label(root)}: {error}") from error
        # Paper White 2: the Entralink run's ground and NPC markers (tools/paperwhite2/entralink_run.py), whose
        # members' numbers its header gives the game
        if len(table) != entralink_run.MARKER_FIRST_MEMBER:
            raise DataError(f"{label(root)}: the Entralink markers would start at member {len(table)}, not "
                            f"{entralink_run.MARKER_FIRST_MEMBER} (entralink_run.MARKER_FIRST_MEMBER)")
        table += entralink_run.marker_members()
    table_output.parent.mkdir(parents=True, exist_ok=True)
    table_output.write_bytes(write_narc(table))
    graphics_output.parent.mkdir(parents=True, exist_ok=True)
    graphics_output.write_bytes(write_narc(models + sprites))


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "dump":
        dump(Path(sys.argv[2]), Path(sys.argv[3]))
    elif len(sys.argv) == 5 and sys.argv[1] == "pack":
        try:
            pack(Path(sys.argv[2]), Path(sys.argv[3]), Path(sys.argv[4]))
        except DataError as error:
            sys.exit(f"error: {error}")
    else:
        raise SystemExit(__doc__)
