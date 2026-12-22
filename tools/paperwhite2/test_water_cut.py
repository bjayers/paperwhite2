"""Tests of tools/paperwhite2/encounters.py's wanderer water cut (version 5): the overworld block's water_cut packed by
facing, a fixture's rows, and only validity on the real data."""
import sys
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.paperwhite2 import encounters  # noqa: E402

DEFAULT = encounters.WATER_CUT_DEFAULT


def test_water_cut_by_facing():
    assert encounters.water_cut({}) == [DEFAULT] * 4
    assert encounters.water_cut({"water_cut": 5}) == [5] * 4
    # (packed up, down, left, right, the field's order; a facing left out takes the default)
    assert encounters.water_cut({"water_cut": {"down": 2, "up": 4, "right": 0}}) == [4, 2, DEFAULT, 0]


def test_sprite_table_rows():
    data = SimpleNamespace(
        species={"a": {"overworld": {"water_cut": {"left": 3}}}, "b": {"overworld": {"grass": False}},
                 "c": {"overworld": {"sprite": "OBJ_CODE_POKEMON_PIDOVE", "water_cut": 6}}},
        species_number={"a": 30, "b": 20, "c": 10}.get)
    table = encounters.sprite_table(data)
    rows = [encounters.SPRITES.unpack_from(table, i) for i in range(0, len(table), encounters.SPRITES.size)]
    pidove = encounters.constants()["OBJ_CODE_POKEMON_PIDOVE"]
    # (b has neither, so no row; sorted by number)
    assert rows == [(10, pidove, 0, 6, 6, 6, 6), (30, 0, 0, DEFAULT, DEFAULT, 3, DEFAULT)]


def test_real_data_packs():
    table = encounters.sprite_table(encounters.Data())
    assert len(table) % encounters.SPRITES.size == 0
    assert len(table) // encounters.SPRITES.size <= encounters.SPRITES_MAX
