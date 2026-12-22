"""Tests of tools/paperwhite2/shiny_variants.py (alternate shiny palettes) on made-up groups, and of the members that
carry them (poke_icons.py's variants member, overworld_palettes.py's followers' palettes)."""
import json
import struct
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.datajson import DataError  # noqa: E402
from tools.data.nitro_2d import write_palette  # noqa: E402
from tools.paperwhite2 import overworld_palettes, poke_icons, shiny_variants  # noqa: E402

NORMAL = [(i * 16, 0, 0) for i in range(16)]
SHINY = [(0, i * 16, 0) for i in range(16)]
SECOND = [(0, 0, i * 16) for i in range(16)]
THIRD = [(i * 16, i * 16, 0) for i in range(16)]


def group(tmp_path, name="testmon", weights=None, alternates=()):
    folder = tmp_path / name
    folder.mkdir(parents=True)
    (folder / "normal.pal").write_text(write_palette(NORMAL))
    (folder / "shiny.pal").write_text(write_palette(SHINY))
    for variant, colours in enumerate(alternates, 2):
        (folder / f"shiny_{variant}.pal").write_text(write_palette(colours))
    if weights is not None:
        (folder / "shiny_variants.json").write_text(json.dumps({"weights": weights}))
    return folder


def test_mix_is_a_bijection():
    assert sorted(shiny_variants.mix(b) for b in range(256)) == list(range(256))


def test_the_vectors():
    # The editor's test (editor/tests/shiny-variants.test.ts) and the C follow these
    assert [shiny_variants.mix(b) for b in (0, 1, 0x4A, 0x7F, 0x80, 0xFF)] == [122, 192, 0, 161, 218, 1]
    pids = (0x00000000, 0x00001200, 0x0000AB00, 0x1234FF56, 0xDEADBEEF)
    for weights, limits, shares, picks in (([3, 1], [192], [192, 64], [1, 2, 2, 1, 1]),
                                           ([1, 1, 1], [85, 170], [85, 85, 86], [2, 3, 3, 1, 2]),
                                           ([5, 2, 1, 1], [142, 199, 227], [142, 57, 28, 29], [1, 2, 2, 1, 1])):
        assert shiny_variants.limits(weights) == limits
        assert shiny_variants.shares(limits) == shares
        assert [shiny_variants.pick(pid, limits) for pid in pids] == picks


def test_the_weights_hold():
    limits = shiny_variants.limits([3, 1])
    counts = [0, 0]
    for byte in range(256):
        counts[shiny_variants.pick(byte << 8, limits) - 1] += 1
    assert counts == [192, 64]


def test_the_variant_is_apart_from_the_hue():
    # Palette variation's hue is the byte's low nibble: each variant of a 1:1 group takes every hue about as often
    limits = shiny_variants.limits([1, 1])
    for variant in (1, 2):
        hues = [0] * 16
        for byte in range(256):
            if shiny_variants.pick(byte << 8, limits) == variant:
                hues[byte & 0xF] += 1
        assert min(hues) >= 6 and max(hues) <= 10


def test_a_group_without_the_file_has_none(tmp_path):
    assert shiny_variants.alternates(group(tmp_path)) is None


def test_a_group_with_alternates(tmp_path):
    limits, palettes = shiny_variants.alternates(group(tmp_path, weights=[1, 1, 2], alternates=(SECOND, THIRD)))
    assert limits == [64, 128]
    assert palettes == [SECOND, THIRD]


def test_checks(tmp_path):
    with pytest.raises(DataError, match="no shiny_3.pal"):
        shiny_variants.alternates(group(tmp_path, "a", weights=[1, 1, 1], alternates=(SECOND,)))
    with pytest.raises(DataError, match="give it a weight"):
        shiny_variants.alternates(group(tmp_path, "b", weights=[1, 1], alternates=(SECOND, THIRD)))
    with pytest.raises(DataError, match="without shiny_variants.json"):
        shiny_variants.alternates(group(tmp_path, "c", alternates=(SECOND,)))
    with pytest.raises(DataError, match="none of the PID"):
        shiny_variants.alternates(group(tmp_path, "d", weights=[255, 1, 255, 255], alternates=(SECOND, THIRD, THIRD)))
    with pytest.raises(DataError):
        shiny_variants.alternates(group(tmp_path, "e", weights=[1], alternates=()))


def test_the_real_groups_check():
    shiny_variants.groups()


def test_the_shiny_members_follow_the_game():
    members = shiny_variants.shiny_members()
    # A species' group: its 20 files from species * 20, the shiny palette the last (GetPokemonDataIDBase)
    assert members[(shiny_variants.POKEMON / "pikachu").resolve()] == 25 * 20 + 19
    # Arceus' palette-only forms: their pairs from POKEGRA_FORM_PALETTES (15033)
    assert members[(shiny_variants.POKEMON / "arceus" / "form_1").resolve()] == 15033 + 1


def test_the_icon_variants_member(tmp_path):
    folder = group(tmp_path, weights=[3, 1], alternates=(SECOND,))
    slots = [1, 2]
    greys = ["#62625a", "#414141"]
    block = poke_icons.variant_block(bytes(32 * 64), slots, greys, folder, None)
    rows = [block[i:i + 32] for i in range(0, len(block), 32)]
    assert len(rows) == 3
    assert rows[0] == poke_icons.rgb555(poke_icons.icon_colours(slots, greys, SECOND))
    # The rows past the group's alternates are its shiny ones
    assert rows[1] == rows[2] == poke_icons.rgb555(poke_icons.icon_colours(slots, greys, SHINY))
    member = poke_icons.variants_member([None, block, block], tmp_path)
    battle, entries = struct.unpack_from("<II", member)
    assert (battle, entries) == (1, 3)
    assert member[8:40] == poke_icons.rgb555(SECOND)
    assert struct.unpack_from("<3H", member, 40) == (0xFFFF, 0, 0)
    assert member[46:] == block


def test_the_followers_palettes_member(tmp_path):
    found = ([192], [SECOND])
    member = overworld_palettes.palette_member([(0x3000, (NORMAL, SHINY), found), (0x3001, None, None),
                                                (0x3002, (NORMAL, SHINY), None)], 0x3000)
    magic, version, count, pairs = struct.unpack_from("<4sHHH", member)
    assert (magic, version, count, pairs) == (b"FWCL", 3, 3, 2)
    assert struct.unpack_from("<3H", member, 12) == (0, 0xFFFF, 1)
    assert struct.unpack_from("<2H", member, 18) == (0, 0xFFFF)
    block = member[22 + 2 * 64:]
    assert block[:4] == bytes([2, 192, 0, 0])
    assert block[4:36] == overworld_palettes.palette_bytes(SECOND)
    assert block[36:68] == block[68:100] == overworld_palettes.palette_bytes(SHINY)
