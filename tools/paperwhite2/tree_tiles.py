#!/usr/bin/env python3
"""Paper White 2's tree tiles, reachable water and spawn tiles: which tiles of each map chunk are a tree a fleeing
wanderer can dash into, which water tiles a wanderer may appear on, and which tiles the wanderers' sweep need look at
(docs/paperwhite2/encounters.md, "Wanderers: into the trees", "Wanderers on water" and "The sweep's spawn tiles";
src/paperwhite2/ov036/paperwhite2_wanderers.c).

    tree_tiles.py archive PACKED OUTPUT     # the map models' archive (a/0/0/8) with the member after its models
    tree_tiles.py check ZONE [ZONE...]      # each of a zone's chunks as a map of letters, for review
    tree_tiles.py dump MEMBER               # what a packed member holds

The game has no tree data: a tree is faces of its chunk's model, on tiles that carry the generic blocked collision
(0x810001, as cliffs and fences). A tile is a tree tile when, in the working tree's chunk (res/field/maps/models/
<model>/model.glb and terrain_0.csv, so that the hack's edited and added chunks count):
- its first collision layer blocks (bit 16 of its tile type);
- faces with a tree's texture (TREE: ki0*, mori*, Castelia's c3_tree; not the seasons' kisetu_* stamps, a tree's
  shadow or a wall's kiwa) lie over it, the lowest within TREE_BASE units of its collision's height, so a tree that
  stands there, not one seen from below a cliff or reaching over from lower ground;
- a tile beside it in the chunk that one walks on (not blocked, not water) is within STEP units of its height, or it
  lies on the chunk's edge (its neighbour is another chunk's): a tree on a cliff's top, over the path below, isn't one.
The field checks again that the runner's ground and the tree's are a step apart.

A water tile is reachable when it's a surf tile (water and encounters, not blocked) joined through surf tiles (side
by side) to a bank: a surf tile within BANK_REACH tiles of a tile one walks on (not blocked, not water) whose ground is
within BANK_HEIGHT units of the water's. A pond or a lake with a shore counts whole, and a city's canal behind its
blocked edge (Virbank's: the walkway 8 units over the water, a tile past the edge); the open sea doesn't, behind a
coast of blocked tiles or a quay well over the water (Virbank's east, the matrix's padding of sea, 24 units under the
dock). Water joins across chunks, so it's worked out on each matrix whole (res/field/matrices), once as it is and
once for each value of its chunk replacements' conditions (map_replacements: the seasons', the versions'), and a
chunk's model gets the tiles reachable in any of them.

A spawn tile is one whose grass or water the sweep could count: a tile of any of its collision layers (terrain_*.csv)
that has encounters and isn't water (the field's grass and rare grass, FieldEncount_DecideTypeByTerrain), or a
reachable water tile. Every tile the field finds grass or reachable water on is one, so the sweep passes the others
over without reading their terrain; a model with no collision in its folder, or a resort chunk ("RD", whose collision
the field patches as it loads, ResortMapCreate_PatchChunk), has no spawn bitmap, and the sweep looks at all its tiles.

Keyed by the chunk model, not the zone: a matrix's chunk, a season's chunk swapped in (map_replacements) and a chunk
the hack adds each have their own.

The member (little-endian): u32 magic "PWT3", u16 the models' count, u16 the bitmaps' count, then for each model by
its number in the archive a u16 for its trees' bitmap, a u16 for its reachable water's and a u16 for its spawn tiles',
each the bitmap's index or 0xffff for none (no trees, no reachable water; for the spawn tiles, unknown: every tile is
looked at), equal bitmaps shared; then the bitmaps, 128 bytes each: 32 rows of u32 from the chunk's north (z 0), bit x
set for a tree tile, a reachable water tile or a spawn tile.
"""
import argparse
import csv
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "tools/data"))
sys.path.insert(0, str(ROOT / "tools/paperwhite2"))
from graphics_paths import directories  # noqa: E402
from map_model_data import accessor_values, read_glb  # noqa: E402
from map_maker import TILE, _tables  # noqa: E402
from narc import read_narc, write_narc  # noqa: E402

MAGIC = b"PWT3"
# The kinds of chunk whose collision the field changes as it loads: the resort's ("RD")
PATCHED = {b"RD"}
# The entries of a model: its trees', its reachable water's and its spawn tiles' bitmaps
ENTRIES = 3
HEADER = struct.Struct("<4sHH")
NONE = 0xffff
SIZE = 32
HALF = SIZE * TILE / 2
BITMAP = SIZE * 4
# A tree's textures: the forests' and routes' ki0* (with a set's prefix: 54ki02c, c8k_ki02bx, out25_ki03, C12_ki02),
# mori* and Pinwheel Forest's d2mori*, Castelia's c3_tree*
TREE = re.compile(r"^(?:[a-z0-9]+_)?(?:54)?ki0\d|^(?:d2)?mori\d|^c3_tree", re.IGNORECASE)
# The lowest of a tree's faces over a tile at most this far from the collision's height (units; a tile is 16)
TREE_BASE = 16
# A neighbour one walks on at most this far from the tree tile's height (units): an actor's step (WANDERER_STEP_HEIGHT)
STEP = 8
BLOCKED = 1 << 16
WATER = 2 << 16
ENCOUNT = 4 << 16
# The tile class of no tile (TILE_CLASS_NONE)
CLASS_NONE = 0xff
# A bank: a surf tile at most this many tiles (either way, and diagonally) from a tile one walks on whose ground is at
# most BANK_HEIGHT units from the water's: a shore, or a canal's walkway past its blocked edge
BANK_REACH = 2
BANK_HEIGHT = 16


def layer_heights(folder):
    """The first collision layer's tiles: (x, z) to (tile type, height at the tile's middle), as map_reader.py's
    collision fact works them out."""
    slopes, offsets = _tables()
    path = folder / "terrain_0.csv"
    if not path.exists():
        return {}
    splits_path = folder / "terrain_0_splits.csv"
    splits = list(csv.DictReader(splits_path.open())) if splits_path.exists() else []
    out = {}
    for row in csv.DictReader(path.open()):
        x, z = int(row["x"]), int(row["z"])
        mx, mz = (x + 0.5) * TILE - HALF, (z + 0.5) * TILE - HALF
        if "shape" not in row:
            nx, ny, nz = (int(row[f"normal0_{a}"]) / 4096 for a in "xyz")
            o = int(row["offset0"]) / 4096
        else:
            slope, offset = int(row["slope"]), int(row["offset"])
            if int(row["shape"]) == 2 and offset < len(splits):
                slope, offset = int(splits[offset]["slope0"]), int(splits[offset]["offset0"])
            nx, ny, nz = slopes[slope] if slope < len(slopes) else (0, 1, 0)
            o = offsets[offset] if offset < len(offsets) else 0
        out[(x, z)] = (int(row["tile_type"]), -(o + nx * mx + nz * mz) / ny if ny else None)
    return out


def tree_triangles(folder):
    """The model's triangles drawn with a tree's texture, as three (x, y, z) each."""
    path = folder / "model.glb"
    if not path.exists():
        return []
    doc, binary = read_glb(path)
    trees = set()
    for number, material in enumerate(doc.get("materials", [])):
        texture = material.get("pbrMetallicRoughness", {}).get("baseColorTexture")
        if texture is None:
            continue
        image = doc["images"][doc["textures"][texture["index"]]["source"]].get("uri", "")
        if TREE.match(Path(image).stem):
            trees.add(number)
    out = []
    for mesh in doc.get("meshes", []):
        for primitive in mesh["primitives"]:
            if primitive.get("material") not in trees or primitive.get("mode", 4) != 4:
                continue
            positions = accessor_values(doc, binary, primitive["attributes"]["POSITION"])
            indices = [i[0] for i in accessor_values(doc, binary, primitive["indices"])]
            out += [tuple(positions[i] for i in indices[t:t + 3]) for t in range(0, len(indices), 3)]
    return out


def _clip(polygon, axis, limit, keep_below):
    out = []
    for i, current in enumerate(polygon):
        previous = polygon[i - 1]
        inside_now = current[axis] <= limit + 1e-6 if keep_below else current[axis] >= limit - 1e-6
        inside_before = previous[axis] <= limit + 1e-6 if keep_below else previous[axis] >= limit - 1e-6
        if inside_now != inside_before:
            t = (limit - previous[axis]) / (current[axis] - previous[axis])
            out.append(tuple(a + (b - a) * t for a, b in zip(previous, current)))
        if inside_now:
            out.append(current)
    return out


def tree_bases(triangles):
    """Each tile with a tree's faces over it, to the lowest height of those faces there."""
    bases = {}
    for triangle in triangles:
        xs, zs = [v[0] for v in triangle], [v[2] for v in triangle]
        for tx in range(max(0, int((min(xs) + HALF) // TILE)), min(SIZE, int(-(-(max(xs) + HALF) // TILE)))):
            x0 = tx * TILE - HALF
            column = _clip(_clip(list(triangle), 0, x0, False), 0, x0 + TILE, True)
            if len(column) < 3:
                continue
            for tz in range(max(0, int((min(zs) + HALF) // TILE)), min(SIZE, int(-(-(max(zs) + HALF) // TILE)))):
                z0 = tz * TILE - HALF
                piece = _clip(_clip(column, 2, z0, False), 2, z0 + TILE, True)
                if len(piece) < 3:
                    continue
                low = min(v[1] for v in piece)
                if (tx, tz) not in bases or low < bases[(tx, tz)]:
                    bases[(tx, tz)] = low
    return bases


def tree_tiles(folder):
    """A chunk's tree tiles, a set of (x, z); and the layer and the tree faces' bases, for check."""
    layer = layer_heights(folder)
    bases = tree_bases(tree_triangles(folder))
    tiles = set()
    for (x, z), low in bases.items():
        tile, height = layer.get((x, z), (None, None))
        if tile is None or height is None or not tile & BLOCKED or abs(low - height) > TREE_BASE:
            continue
        for dx, dz in ((0, -1), (0, 1), (-1, 0), (1, 0)):
            nx, nz = x + dx, z + dz
            if not (0 <= nx < SIZE and 0 <= nz < SIZE):
                tiles.add((x, z))
                break
            other, other_height = layer.get((nx, nz), (None, None))
            if other is not None and other_height is not None and not other & (BLOCKED | WATER) \
                    and abs(other_height - height) <= STEP:
                tiles.add((x, z))
                break
    return tiles, layer, bases


def is_surf(tile):
    return bool(tile & WATER and tile & ENCOUNT and not tile & BLOCKED)


def is_walked(tile):
    return not tile & (BLOCKED | WATER) and tile & 0xffff != CLASS_NONE


def model_folder(model):
    return ROOT / "res/field/maps/models" / model.removeprefix("MAP_MODEL_").lower()


def matrix_layouts(name, data, replacements):
    """A matrix's chunk models as it is, then with each value of each of its chunk replacements' conditions."""
    layout = data["maps"]
    yield layout
    groups = {}
    for entry in replacements:
        if entry["matrix"] == name and entry["kind"] == "chunk":
            groups.setdefault(str(entry["condition"]), []).append(entry["values"])
    for entries in groups.values():
        for k in range(1, max(len(values) for values in entries)):
            swap = {values[0]: values[k] for values in entries if k < len(values)}
            yield [[swap.get(model, model) for model in row] for row in layout]


def reachable_water(layout, layers):
    """The reachable water tiles of a matrix's layout, given each model's layer_heights(): (row, column) to a set of
    (x, z) in that chunk."""
    tiles = {}
    for r, row in enumerate(layout):
        for c, model in enumerate(row):
            if model:
                for (x, z), value in layers(model).items():
                    tiles[(c * SIZE + x, r * SIZE + z)] = value
    surf = {at for at, (tile, height) in tiles.items() if is_surf(tile) and height is not None}
    banks = []
    for x, z in surf:
        height = tiles[(x, z)][1]
        for dx in range(-BANK_REACH, BANK_REACH + 1):
            for dz in range(-BANK_REACH, BANK_REACH + 1):
                tile, ground = tiles.get((x + dx, z + dz), (BLOCKED, None))
                if is_walked(tile) and ground is not None and abs(ground - height) <= BANK_HEIGHT:
                    banks.append((x, z))
                    break
            else:
                continue
            break
    reached = set(banks)
    while banks:
        x, z = banks.pop()
        for at in ((x + 1, z), (x - 1, z), (x, z + 1), (x, z - 1)):
            if at in surf and at not in reached:
                reached.add(at)
                banks.append(at)
    out = {}
    for x, z in reached:
        out.setdefault((z // SIZE, x // SIZE), set()).add((x % SIZE, z % SIZE))
    return out


def water_tiles():
    """Each model's reachable water tiles (its folder's name to a set of (x, z)), from every matrix and replacement."""
    replacements = json.loads((ROOT / "res/field/map_replacements/replacements.json").read_text())["replacements"]
    cache = {}

    def layers(model):
        if model not in cache:
            cache[model] = layer_heights(model_folder(model))
        return cache[model]

    out = {}
    for path in sorted((ROOT / "res/field/matrices").glob("*.json")):
        if path.name.endswith(".schema.json"):
            continue
        data = json.loads(path.read_text())
        name = "MAP_MATRIX_" + path.stem.upper()
        for layout in matrix_layouts(name, data, replacements):
            for (r, c), found in reachable_water(layout, layers).items():
                out.setdefault(model_folder(layout[r][c]).name, set()).update(found)
    return out


def spawn_tiles(folder, water):
    """A chunk's spawn tiles, a set of (x, z): those of any collision layer with encounters that aren't water, and its
    reachable water tiles; None where its folder has no collision (the field then looks at every tile)."""
    layers = sorted(folder.glob("terrain_*.csv"))
    layers = [path for path in layers if re.fullmatch(r"terrain_\d+\.csv", path.name)]
    if not layers:
        return None
    tiles = set(water or ())
    for path in layers:
        for row in csv.DictReader(path.open()):
            tile = int(row["tile_type"])
            if tile & ENCOUNT and not tile & WATER:
                tiles.add((int(row["x"]), int(row["z"])))
    return tiles


def bitmap(tiles):
    rows = [0] * SIZE
    for x, z in tiles:
        rows[z] |= 1 << x
    return struct.pack(f"<{SIZE}I", *rows)


def member(folders, water=None, kinds=None):
    """The member: each model's trees, reachable water (water_tiles(), worked out here unless given) and spawn tiles
    (none for a model of a kind in PATCHED, by kinds, each model's first 2 bytes in the archive, where given)."""
    if water is None:
        water = water_tiles()
    index = []
    bitmaps = []
    shared = {}

    def add(tiles, kept_empty=False):
        if tiles is None or (not tiles and not kept_empty):
            return NONE
        data = bitmap(tiles)
        if data not in shared:
            shared[data] = len(bitmaps)
            bitmaps.append(data)
        return shared[data]

    for number, folder in enumerate(folders):
        patched = kinds is not None and kinds[number] in PATCHED
        index += [add(tree_tiles(folder)[0]), add(water.get(folder.name)),
                  add(None if patched else spawn_tiles(folder, water.get(folder.name)), True)]
    if len(bitmaps) >= NONE:
        raise ValueError("too many bitmaps")
    return HEADER.pack(MAGIC, len(folders), len(bitmaps)) + struct.pack(f"<{len(index)}H", *index) + b"".join(bitmaps)


def archive(packed: Path, output: Path):
    files = read_narc(packed.read_bytes())
    folders = directories("a/0/0/8")
    if len(folders) != len(files):
        raise ValueError(f"{packed} has {len(files)} map models and res/field/maps/models {len(folders)}")
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(write_narc(files + [member(folders, kinds=[data[:2] for data in files])]))


def zone_chunks(zone):
    """A zone's chunks, (row, column, model folder name), by its matrix (the overworld's cells of the zone)."""
    data = json.loads((ROOT / f"res/field/zones/{zone}.json").read_text())
    name = data["matrix"].removeprefix("MAP_MATRIX_").lower()
    matrix = json.loads((ROOT / f"res/field/matrices/{name}.json").read_text())
    constant = "ZONE_" + zone.upper()
    out = []
    for r, row in enumerate(matrix["maps"]):
        for c, model in enumerate(row):
            cell = matrix["zones"][r][c] if matrix.get("zones") else None
            if model and (cell == constant or (cell is None and not name.startswith("overworld"))):
                out.append((r, c, model.removeprefix("MAP_MODEL_").lower()))
    return out


def check(zones):
    """T a tree tile, t tree faces on a blocked tile that isn't one (a cliff's, too high or low), # blocked,
    S reachable water, ~ other water, . walked on."""
    water = water_tiles()
    for zone in zones:
        chunks = zone_chunks(zone)
        print(f"== {zone}: {len(chunks)} chunks")
        for r, c, model in chunks:
            tiles, layer, bases = tree_tiles(ROOT / "res/field/maps/models" / model)
            reachable = water.get(model, set())
            print(f"-- {model} (row {r}, column {c}): {len(tiles)} tree tiles, {len(reachable)} reachable water tiles")
            for z in range(SIZE):
                line = ""
                for x in range(SIZE):
                    tile = layer.get((x, z), (0, None))[0]
                    line += ("T" if (x, z) in tiles else "t" if (x, z) in bases and tile & BLOCKED else
                             "S" if (x, z) in reachable else "#" if tile & BLOCKED else "~" if tile & WATER else ".")
                print(line)


def dump(path: Path):
    data = path.read_bytes()
    magic, models, count = HEADER.unpack_from(data)
    if magic != MAGIC:
        sys.exit(f"{path}: not a tree member")
    index = struct.unpack_from(f"<{ENTRIES * models}H", data, HEADER.size)
    start = HEADER.size + 2 * ENTRIES * models
    folders = directories("a/0/0/8")

    def tiles(entry):
        if entry == NONE:
            return 0
        return sum(bin(row).count("1") for row in struct.unpack_from(f"<{SIZE}I", data, start + BITMAP * entry))

    for number in range(models):
        trees, water = tiles(index[ENTRIES * number]), tiles(index[ENTRIES * number + 1])
        spawn = "unknown" if index[ENTRIES * number + 2] == NONE else tiles(index[ENTRIES * number + 2])
        if trees or water or spawn:
            name = folders[number].name if number < len(folders) else "?"
            print(f"{number} {name}: {trees} tree tiles, {water} reachable water tiles, {spawn} spawn tiles")
    print(f"{models} models, {count} bitmaps, {len(data)} bytes")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    command = commands.add_parser("archive", help="add the tree member to the packed map models' archive")
    command.add_argument("packed", type=Path)
    command.add_argument("output", type=Path)
    command = commands.add_parser("check", help="draw a zone's chunks' tree tiles")
    command.add_argument("zones", nargs="+")
    command = commands.add_parser("dump", help="list what a packed member holds")
    command.add_argument("member", type=Path)
    args = parser.parse_args()
    if args.command == "archive":
        archive(args.packed, args.output)
    elif args.command == "check":
        check(args.zones)
    else:
        dump(args.member)


if __name__ == "__main__":
    main()
