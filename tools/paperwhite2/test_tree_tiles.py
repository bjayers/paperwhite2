"""Tests of tools/paperwhite2/tree_tiles.py's reachable water and spawn tiles, on fixtures: a canal behind a blocked
edge, the sea under a quay, a lake joined across chunks, the matrix's replacements, a chunk's spawn tiles over its
layers and the member's entries for them.

    python3 -m pytest tools/paperwhite2/test_tree_tiles.py
"""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/paperwhite2"))
import tree_tiles  # noqa: E402

SIZE = tree_tiles.SIZE
WALK = 0x80 << 16
SURF = tree_tiles.WATER | tree_tiles.ENCOUNT
EDGE = tree_tiles.WATER | tree_tiles.BLOCKED
WALL = tree_tiles.BLOCKED


def chunk(rows, heights):
    """A chunk's layer from rows of letters (. walked on, S surf, w blocked water, # blocked), a height for each letter,
    and blocked tiles past the rows."""
    kinds = {".": WALK, "S": SURF, "w": EDGE, "#": WALL}
    layer = {(x, z): (WALL, 0.0) for x in range(SIZE) for z in range(SIZE)}
    for z, row in enumerate(rows):
        for x, letter in enumerate(row):
            layer[(x, z)] = (kinds[letter], heights[letter])
    return layer


def reach(layout, chunks):
    return tree_tiles.reachable_water(layout, chunks.__getitem__)


def test_canal_behind_a_blocked_edge():
    # (the walkway 8 units over the water, its edge a blocked water tile between)
    layer = chunk(["..wSSSw#", "..wSSSw#"], {".": -48.0, "S": -56.0, "w": -56.0, "#": 0.0})
    assert reach([["A"]], {"A": layer}) == {(0, 0): {(x, z) for x in (3, 4, 5) for z in (0, 1)}}


def test_sea_under_a_quay():
    # (the quay 24 units over the sea, more than a tile)
    layer = chunk(["..SSSS", "..SSSS"], {".": -32.0, "S": -56.0})
    assert reach([["A"]], {"A": layer}) == {}


def test_water_too_far_from_land():
    # (land 3 tiles off, past blocked tiles: no bank)
    layer = chunk([".###SS"], {".": -56.0, "#": 0.0, "S": -56.0})
    assert reach([["A"]], {"A": layer}) == {}


def test_lake_joined_across_chunks():
    # (a shore in the west chunk; the lake runs on into the east one, which has no land of its own)
    west = chunk(["." + "S" * (SIZE - 1)], {".": -56.0, "S": -56.0})
    east = chunk(["S" * SIZE], {"S": -56.0})
    found = reach([["W", "E"]], {"W": west, "E": east})
    assert found[(0, 0)] == {(x, 0) for x in range(1, SIZE)}
    assert found[(0, 1)] == {(x, 0) for x in range(SIZE)}


def test_layouts_with_replacements():
    data = {"maps": [["A", "B"]]}
    replacements = [
        {"matrix": "M", "kind": "chunk", "condition": "season", "values": ["A", "A", "A", "AW"]},
        {"matrix": "M", "kind": "chunk", "condition": "season", "values": ["B", "BS", "B", "BW"]},
        {"matrix": "N", "kind": "chunk", "condition": "season", "values": ["A", "X"]},
        {"matrix": "M", "kind": "matrix", "condition": "season", "values": ["M", "M2"]},
    ]
    layouts = list(tree_tiles.matrix_layouts("M", data, replacements))
    assert layouts == [[["A", "B"]], [["A", "BS"]], [["A", "B"]], [["AW", "BW"]]]


def terrain(folder, layer, tiles):
    """A collision layer's CSV of (x, z, tile type), flat."""
    folder.mkdir(parents=True, exist_ok=True)
    lines = ["x,z,shape,slope,offset,tile_type,diagonal"] + [f"{x},{z},0,0,0,{tile},0" for x, z, tile in tiles]
    (folder / f"terrain_{layer}.csv").write_text("\n".join(lines) + "\n")


def test_spawn_tiles_over_layers(tmp_path):
    grass = tree_tiles.ENCOUNT | 2
    terrain(tmp_path, 0, [(0, 0, grass), (1, 0, WALK), (2, 0, SURF), (3, 0, grass | tree_tiles.BLOCKED)])
    terrain(tmp_path, 1, [(1, 0, grass)])
    # (grass on either layer, blocked or not; water only where it's reachable)
    assert tree_tiles.spawn_tiles(tmp_path, {(5, 5)}) == {(0, 0), (1, 0), (3, 0), (5, 5)}


def test_spawn_tiles_without_collision(tmp_path):
    assert tree_tiles.spawn_tiles(tmp_path, {(5, 5)}) is None


def test_member_spawn_entries(tmp_path):
    unknown = tmp_path / "unknown"
    unknown.mkdir()
    bare = tmp_path / "bare"
    terrain(bare, 0, [(0, 0, WALK)])
    grassy = tmp_path / "grassy"
    terrain(grassy, 0, [(4, 2, tree_tiles.ENCOUNT)])
    data = tree_tiles.member([unknown, bare, grassy], water={})
    magic, models, count = tree_tiles.HEADER.unpack_from(data)
    index = struct.unpack_from(f"<{tree_tiles.ENTRIES * models}H", data, tree_tiles.HEADER.size)
    start = tree_tiles.HEADER.size + 2 * tree_tiles.ENTRIES * models
    assert (magic, models) == (tree_tiles.MAGIC, 3)
    # (no collision: no bitmap, every tile looked at; none of it grass: an empty bitmap, none looked at)
    assert index[2] == tree_tiles.NONE
    assert index[5] != tree_tiles.NONE and not any(struct.unpack_from(f"<{SIZE}I", data, start + 128 * index[5]))
    rows = struct.unpack_from(f"<{SIZE}I", data, start + 128 * index[8])
    assert rows[2] == 1 << 4 and sum(bin(row).count("1") for row in rows) == 1
