"""Tests of tools/paperwhite2/entralink_records.py: the records' settings from records.json, and the codex's entries
from the rooms' enemies and the species' data."""
import json
import shutil
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data import datajson, species_list  # noqa: E402
from tools.paperwhite2 import entralink_records  # noqa: E402


def records_dir(tmp_path: Path, black: list[int] | None = None,
                white: list[str] | None = None, rewards: dict | None = None, shop: list[dict] | None = None) -> Path:
    """The real schema with a records.json of the test's own: every reward at Black rank 1 unless given."""
    directory = tmp_path / "entralink"
    directory.mkdir()
    shutil.copy(entralink_records.SOURCE / "records.schema.json", directory)
    unlocks = {reward: {"tree": "black", "rank": 1} for reward in entralink_records.REWARDS}
    unlocks.update(rewards or {})
    (directory / "records.json").write_text(json.dumps({
        "$schema": "records.schema.json",
        "black_ranks": black if black is not None else [1, 2, 3, 4, 5],
        "white_milestones": white if white is not None else ["beat_final"],
        "rewards": unlocks, "dust_bonus": 25, "shard_multiplier": 3, "skip_round": {"picks": 4, "dust": 120},
        "shard_shop": shop if shop is not None else [{"item": "ITEM_POKE_BALL", "price": 7}],
    }))
    return directory


def test_real_data_packs():
    # (validity only: the entries are the user's data)
    text = entralink_records.header()
    assert "#define ENTRALINK_RECORDS_CODEX {" in text and "ENTRALINK_RECORDS_CODEX_COUNT" in text
    assert "#define ENTRALINK_RECORDS_BLACK_RANK_COUNT 5" in text
    assert "#define ENTRALINK_RECORDS_WHITE_MILESTONES 0x" in text
    assert f"#define ENTRALINK_RECORDS_REWARD_COUNT {len(entralink_records.REWARDS)}" in text
    assert "#define ENTRALINK_RECORDS_SHOP_ITEMS {" in text


def test_the_entree_ranks(tmp_path):
    """The Black Tree's thresholds in order, and the White Tree's milestones that count as a bit each in MILESTONES'
    order (include/paperwhite2/entree_menu.h's ENTREE_MILESTONE_*), whatever records.json's order."""
    directory = records_dir(tmp_path, black=[3, 10, 30, 90, 270], white=["all_rooms", "catch_all"])
    text = entralink_records.header(directory)
    assert "#define ENTRALINK_RECORDS_BLACK_RANKS { 3, 10, 30, 90, 270 }" in text
    assert "#define ENTRALINK_RECORDS_WHITE_MILESTONES 0x12 /* all_rooms, catch_all */" in text
    assert entralink_records.MILESTONES == ["beat_final", "catch_all", "fill_codex", "shop_cap", "all_rooms"]


def test_no_milestone_counts(tmp_path):
    text = entralink_records.header(records_dir(tmp_path, white=[]))
    assert "#define ENTRALINK_RECORDS_WHITE_MILESTONES 0x00 /* none */" in text


def test_black_ranks_must_rise(tmp_path):
    with pytest.raises(datajson.DataError, match="must rise: 20 follows 20"):
        entralink_records.header(records_dir(tmp_path, black=[5, 20, 20, 60, 90]))


@pytest.mark.parametrize("black", [[5, 20, 60, 180], [0, 1, 2, 3, 4]])
def test_black_ranks_are_five_positive_numbers(tmp_path, black):
    with pytest.raises(datajson.DataError):
        entralink_records.header(records_dir(tmp_path, black=black))


def rooms_dir(tmp_path: Path, battles: list[list[tuple[str, int]]]) -> Path:
    """A folder of rooms of the test's own, a room a battle of (species, form) enemies (only the enemies count)."""
    directory = tmp_path / "rooms_data"
    (directory / "rooms").mkdir(parents=True)
    for i, enemies in enumerate(battles):
        room = {"battles": [{"enemies": [{"species": species, "form": form} for species, form in enemies]}]}
        (directory / "rooms" / f"room_{i}.json").write_text(json.dumps(room))
    return directory


def test_special_forms_are_the_hacks_forms_the_rooms_have(tmp_path):
    """A room's form past the original game's forms is a special form, a key with the special bit, each once; an
    original form (Giratina's Origin) and a first form aren't."""
    constants = datajson.constants()
    dialga = constants["SPECIES_DIALGA"]
    rooms = rooms_dir(tmp_path, [[("SPECIES_DIALGA", 1), ("SPECIES_GIRATINA", 1)], [("SPECIES_PIKACHU", 0)],
                                 [("SPECIES_DIALGA", 1)]])
    assert entralink_records.original_form_count(constants["SPECIES_GIRATINA"]) == 2
    entries = [entry for _, entry in entralink_records.codex(rooms)]
    assert entries == [dialga | 1 << 10 | 0x8000]
    text = entralink_records.header(entralink=rooms)
    assert f"0x{dialga | 1 << 10 | 0x8000:04x}, /* SPECIES_DIALGA, form 1 */" in text


def test_no_room_no_codex(tmp_path):
    text = entralink_records.header(entralink=rooms_dir(tmp_path, []))
    assert "#define ENTRALINK_RECORDS_CODEX_COUNT 1" in text and "    0, \\" in text


def test_a_form_past_the_species_forms_is_refused(tmp_path):
    rooms = rooms_dir(tmp_path, [[("SPECIES_PIKACHU", 31)]])
    with pytest.raises(datajson.DataError, match="no form 31"):
        entralink_records.codex(rooms)


def test_nightmares_are_the_hidden_species_not_retired(tmp_path):
    """The PokéStar Studios' species, then an added species with "pokedex": false (in every form, its number alone);
    a retired one isn't."""
    real = species_list.species_data
    first = species_list.FIRST_ADDED
    fake = {first: {"pokedex": False}, first + 1: {"pokedex": False, "retired": True}, first + 2: {}}
    last = species_list.last_species
    species_list.species_data = lambda number, root=None: fake.get(number, {})
    species_list.last_species = lambda: first + 2
    try:
        assert entralink_records.nightmares() == [*range(652, 685), first]
    finally:
        species_list.species_data = real
        species_list.last_species = last


def test_nightmares_are_those_the_rooms_have(tmp_path, monkeypatch):
    """A Nightmare counts once whatever its forms in the rooms, before the special forms; one no room has isn't
    listed (it couldn't be met)."""
    constants = datajson.constants()
    hidden = [constants["SPECIES_BULBASAUR"], constants["SPECIES_IVYSAUR"]]
    monkeypatch.setattr(entralink_records, "nightmares", lambda pokemon=None: hidden)
    monkeypatch.setattr(entralink_records, "form_count", lambda number, pokemon=None: 4)
    rooms = rooms_dir(tmp_path, [[("SPECIES_DIALGA", 1)], [("SPECIES_IVYSAUR", 0), ("SPECIES_IVYSAUR", 2)]])
    entries = [entry for _, entry in entralink_records.codex(rooms)]
    assert entries == [hidden[1], constants["SPECIES_DIALGA"] | 1 << 10 | 0x8000]


def test_pokestar_species_the_rooms_have_are_nightmares(tmp_path):
    """A PokéStar Studios species a room has (the giant woman) is a Nightmare, by its number, before the special
    forms; one no room has isn't listed."""
    constants = datajson.constants()
    giant = constants["SPECIES_POKESTAR_GIANT_F"]
    rooms = rooms_dir(tmp_path, [[("SPECIES_DIALGA", 1)], [("SPECIES_POKESTAR_GIANT_F", 0)]])
    entries = [entry for _, entry in entralink_records.codex(rooms)]
    assert entries == [giant, constants["SPECIES_DIALGA"] | 1 << 10 | 0x8000]
    assert constants["SPECIES_POKESTAR_UFO"] not in entries


def test_the_saves_limits_come_from_the_games_header():
    """The packers read the save's sizes where the game and the editor do (include/constants/entralink.h)."""
    constants = datajson.constants()
    assert entralink_records.CODEX_MAX == constants["ENTRALINK_RECORDS_CODEX_MAX"] == 64
    assert entralink_records.LIST_MAX == constants["ENTREE_LIST_MAX"] == 160


def test_the_codex_is_at_most_the_saves(tmp_path, monkeypatch):
    numbers = list(range(1, 66))
    monkeypatch.setattr(entralink_records, "nightmares", lambda pokemon=None: numbers)
    rooms = rooms_dir(tmp_path, [[(datajson.name("SPECIES_", number), 0)] for number in numbers])
    with pytest.raises(datajson.DataError, match=r"more than the save's codex holds \(64\)"):
        entralink_records.codex(rooms)


def test_the_rewards_pack_as_tree_and_rank(tmp_path):
    """Each reward packs as its tree << 4 | its rank, in REWARDS' order (include/paperwhite2/entralink_ranks.h's
    ENTRALINK_REWARD_*), with the bonuses, the head start and the item shop's goods."""
    directory = records_dir(tmp_path, white=["beat_final", "catch_all"],
                            rewards={"fog": {"tree": "white", "rank": 2}, "dust_bonus": {"tree": "black", "rank": 0}},
                            shop=[{"item": "ITEM_POKE_BALL", "price": 7}, {"item": "ITEM_POTION", "price": 3}])
    text = entralink_records.header(directory)
    rows = [line.split(",")[0].strip() for line in text.splitlines() if ": black " in line or ": white " in line]
    assert len(rows) == len(entralink_records.REWARDS)
    assert rows[entralink_records.REWARDS.index("fog")] == "0x12"
    assert rows[entralink_records.REWARDS.index("dust_bonus")] == "0x00"
    assert rows[entralink_records.REWARDS.index("reserve_box")] == "0x01"
    assert "#define ENTRALINK_RECORDS_DUST_BONUS 25" in text
    assert "#define ENTRALINK_RECORDS_SHARD_MULTIPLIER 3" in text
    assert "#define ENTRALINK_RECORDS_SKIP_PICKS 4" in text and "#define ENTRALINK_RECORDS_SKIP_DUST 120" in text
    constants = datajson.constants()
    assert "#define ENTRALINK_RECORDS_SHOP_ITEM_COUNT 2" in text
    assert f"{{ {constants['ITEM_POTION']}, 3 }}, /* ITEM_POTION */" in text
    assert entralink_records.REWARDS[:5] == ["reserve_box", "hub_shop", "buff_room", "dust_bonus", "shard_bonus"]


def test_a_white_rank_past_the_milestones_is_refused(tmp_path):
    directory = records_dir(tmp_path, white=["beat_final"], rewards={"skip_round": {"tree": "white", "rank": 2}})
    with pytest.raises(datajson.DataError, match="skip_round needs White Tree rank 2, but only 1 milestones count"):
        entralink_records.header(directory)


def test_an_item_sold_twice_is_refused(tmp_path):
    directory = records_dir(tmp_path, shop=[{"item": "ITEM_POKE_BALL", "price": 7},
                                                {"item": "ITEM_POKE_BALL", "price": 9}])
    with pytest.raises(datajson.DataError, match="ITEM_POKE_BALL twice"):
        entralink_records.header(directory)


def test_every_reward_is_required(tmp_path):
    directory = records_dir(tmp_path)
    data = json.loads((directory / "records.json").read_text())
    del data["rewards"]["form_change"]
    (directory / "records.json").write_text(json.dumps(data))
    with pytest.raises(datajson.DataError):
        entralink_records.header(directory)
