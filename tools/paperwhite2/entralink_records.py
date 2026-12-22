#!/usr/bin/env python3
"""Paper White 2's Entralink roguelike records: the generated header of res/paperwhite2/entralink/records.json.

    entralink_records.py OUTPUT_HEADER     # writes paperwhite2/entralink_records_config.h
    entralink_records.py --check           # only checks the data

The Nightmare codex (docs/paperwhite2/design/entralink-roguelike-prototype.md, "Records") is made from the rooms'
enemies (rooms/ and templates/), so it follows the rooms the editor saves: the Nightmares, the species that never
enter the Pokédex that a room has, each counted in every form: the added ones with "pokedex": false in their data.json
(not retired) and the PokéStar Studios' (the movies' monsters and props, 652-684, species_list.pokestar_species()); and
the special forms, the hack's own forms of the other species (a form past the original game's count, from the
extracted personal archive) that a room has, each alone. The header's ENTRALINK_RECORDS_CODEX lists them for
src/paperwhite2/ov012/paperwhite2_entralink_records.c and the Entree's lists: a species as its number, a special
form as ENTRALINK_RECORDS_CODEX_KEY(species, form) with ENTRALINK_RECORDS_CODEX_SPECIAL. The save holds at most
CODEX_MAX entries (ENTRALINK_RECORDS_CODEX_MAX) and an Entree list LIST_MAX (ENTREE_LIST_MAX), both read from
include/constants/entralink.h, as the editor's Entree page reads them. Only the hack's build runs this.
"""
import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.data import datajson, form_groups, species_list  # noqa: E402

SOURCE = ROOT / "res" / "paperwhite2" / "entralink"
# The rooms and templates the codex is made from (the same folder; apart for the tests)
ENTRALINK = SOURCE
POKEMON = ROOT / "res" / "pokemon"
GUARD = "POKEBW2_PAPERWHITE2_ENTRALINK_RECORDS_CONFIG_H"
# The save's codex entries and an Entree list's most (include/constants/entralink.h), and a key's parts
# (include/paperwhite2/entralink_records.h)
CODEX_MAX = datajson.constants()["ENTRALINK_RECORDS_CODEX_MAX"]
LIST_MAX = datajson.constants()["ENTREE_LIST_MAX"]
SPECIES_BITS = 10
SPECIAL = 0x8000
# The White Tree's milestones, in the order of their bits (ENTREE_MILESTONE_*, include/paperwhite2/entralink_ranks.h)
MILESTONES = ["beat_final", "catch_all", "fill_codex", "shop_cap", "all_rooms"]
# The ranks' rewards, in ENTRALINK_REWARD_* order (include/paperwhite2/entralink_ranks.h), and the trees
# (ENTRALINK_TREE_*): a reward packs as its tree << 4 | its rank
REWARDS = ["reserve_box", "hub_shop", "buff_room", "dust_bonus", "shard_bonus",
           "difficulty", "fog", "shard_shop", "skip_round", "form_change"]
TREES = ["black", "white"]


def nightmares(pokemon: Path = POKEMON) -> list[int]:
    """The species that can be Nightmares, in ID order: the PokéStar Studios' (never in the Pokédex), then the added
    species with "pokedex": false that aren't retired."""
    return [*species_list.pokestar_species(),
            *(number for number in range(species_list.FIRST_ADDED, species_list.last_species() + 1)
              if (data := species_list.species_data(number, pokemon)).get("pokedex") is False
              and data.get("retired") is not True)]


def form_count(number: int, pokemon: Path = POKEMON) -> int:
    return species_list.species_data(number, pokemon).get("forms", {}).get("count", 1)


def original_form_count(number: int) -> int:
    """A species' forms in the original game (1 for an added species): the forms from this one on are the hack's."""
    if number >= species_list.FIRST_ADDED:
        return 1
    return form_groups.original_form_counts().get(form_groups.species_names()[number], 1)


def room_enemies(entralink: Path = ENTRALINK) -> list[tuple[int, int]]:
    """Every enemy of the rooms of rooms/ (and the templates, which have none today) as (species, form), each once, in
    the rooms' ID order and their battles' order."""
    constants = datajson.constants()
    files = sorted((entralink / "rooms").glob("*.json")) + sorted((entralink / "templates").glob("*.json"))
    found = []
    for path in files:
        room = json.loads(path.read_text())
        for battle in room.get("battles", []):
            for enemy in battle.get("enemies", []):
                key = (constants[enemy["species"]], enemy.get("form", 0))
                if key not in found:
                    found.append(key)
    return found


def load(directory: Path = SOURCE) -> dict:
    return datajson.load(directory / "records.json", datajson.load_schema(directory / "records.schema.json"))


def black_ranks(records: dict) -> list[int]:
    """The Black Tree's thresholds, each above the one before, or a datajson.DataError."""
    ranks = records["black_ranks"]
    for before, after in zip(ranks, ranks[1:]):
        if after <= before:
            raise datajson.DataError(f"records.json: black_ranks must rise: {after} follows {before}")
    return ranks


def white_milestones(records: dict) -> int:
    """The White Tree's milestones that count, a bit each in MILESTONES' order."""
    return sum(1 << MILESTONES.index(milestone) for milestone in records["white_milestones"])


def rewards(records: dict) -> list[tuple[str, int]]:
    """Each reward's (name, tree << 4 | rank) in REWARDS' order, or a datajson.DataError for a White Tree rank past
    the milestones that count (which the tree never reaches)."""
    white = len(records["white_milestones"])
    packed = []
    for reward in REWARDS:
        unlock = records["rewards"][reward]
        if unlock["tree"] == "white" and unlock["rank"] > white:
            raise datajson.DataError(f"records.json: {reward} needs White Tree rank {unlock['rank']}, but only {white} "
                                     f"milestones count")
        packed.append((reward, TREES.index(unlock["tree"]) << 4 | unlock["rank"]))
    return packed


def shard_shop(records: dict) -> list[tuple[str, int, int]]:
    """The shard shop's goods: (item name, item, price), or a datajson.DataError for an item listed twice."""
    constants = datajson.constants()
    goods = []
    for entry in records["shard_shop"]:
        if any(name == entry["item"] for name, _, _ in goods):
            raise datajson.DataError(f"records.json: shard_shop lists {entry['item']} twice")
        goods.append((entry["item"], constants[entry["item"]], entry["price"]))
    return goods


def codex(entralink: Path = ENTRALINK, pokemon: Path = POKEMON) -> list[tuple[str, int]]:
    """The codex's entries: (a name for the header's comment, the entry), or a datajson.DataError. Both kinds come
    from the rooms' enemies, so that every entry can be met and the lists follow the rooms as they change: the
    Nightmares (nightmares(): the PokéStar Studios' species and the added ones with "pokedex": false, not retired)
    that a room has, in ID order, in every form under their
    number; then the special forms, the hack's own forms of the other species (a form past the original game's count)
    that a room has, in the rooms' order."""
    hidden = set(nightmares(pokemon))
    enemies = room_enemies(entralink)
    met = {species for species, _ in enemies}
    entries = [(datajson.name("SPECIES_", number), number) for number in sorted(hidden & met)]
    for species, form in enemies:
        if species in hidden or form < original_form_count(species):
            continue
        if form >= form_count(species, pokemon):
            raise datajson.DataError(f"a room's {datajson.name('SPECIES_', species)} has no form {form} "
                                     f"(its forms: {form_count(species, pokemon)})")
        entries.append((f"{datajson.name('SPECIES_', species)}, form {form}",
                        species | form << SPECIES_BITS | SPECIAL))
    if len(entries) > CODEX_MAX:
        raise datajson.DataError(f"the rooms have {len(entries)} Nightmare species and special forms, more than "
                                 f"the save's codex holds ({CODEX_MAX})")
    # Each kind is a list of the Entree's (with the codex's 64, never reached today)
    special = sum(1 for _, entry in entries if entry & SPECIAL)
    for kind, count in (("Nightmares", len(entries) - special), ("Special", special)):
        if count > LIST_MAX:
            raise datajson.DataError(f"the rooms have {count} {kind}, more than the Entree's list shows ({LIST_MAX})")
    return entries


def header(directory: Path = SOURCE, pokemon: Path = POKEMON, entralink: Path = ENTRALINK) -> str:
    entries = codex(entralink, pokemon)
    records = load(directory)
    ranks = black_ranks(records)
    rows = [f"    0x{entry:04x}, /* {name} */ \\" for name, entry in entries] or ["    0, \\"]
    return "\n".join([
        f"#ifndef {GUARD}", f"#define {GUARD}", "",
        f"// Generated by tools/paperwhite2/entralink_records.py from {datajson.label(directory / 'records.json')}",
        "// the rooms' enemies and the species' data, edit those instead", "",
        "// The Nightmare codex, from the rooms' enemies: its Nightmare species (a number), then the special forms",
        f"#define ENTRALINK_RECORDS_CODEX_COUNT {max(len(entries), 1)}",
        "#define ENTRALINK_RECORDS_CODEX { \\", *rows, "}",
        "",
        "// The Entree's Black Tree: the Dream Shards earned that reach each rank",
        f"#define ENTRALINK_RECORDS_BLACK_RANK_COUNT {len(ranks)}",
        f"#define ENTRALINK_RECORDS_BLACK_RANKS {{ {', '.join(str(rank) for rank in ranks)} }}",
        "// The Entree's White Tree: the milestones that count, a bit each (ENTREE_MILESTONE_*)",
        f"#define ENTRALINK_RECORDS_WHITE_MILESTONES 0x{white_milestones(records):02x} "
        f"/* {', '.join(records['white_milestones']) or 'none'} */",
        "",
        "// The ranks' rewards (ENTRALINK_REWARD_* order): each one's tree (ENTRALINK_TREE_*) << 4 | its rank",
        f"#define ENTRALINK_RECORDS_REWARD_COUNT {len(REWARDS)}",
        "#define ENTRALINK_RECORDS_REWARDS { \\",
        *[f"    0x{value:02x}, /* {name}: {TREES[value >> 4]} {value & 0xf} */ \\" for name, value in rewards(records)],
        "}",
        "// dust_bonus: the percent more Dream Dust a battle gives; shard_bonus: the run's Dream Shards times this",
        f"#define ENTRALINK_RECORDS_DUST_BONUS {records['dust_bonus']}",
        f"#define ENTRALINK_RECORDS_SHARD_MULTIPLIER {records['shard_multiplier']}",
        "// skip_round: the head start's buff picks and Dream Dust",
        f"#define ENTRALINK_RECORDS_SKIP_PICKS {records['skip_round']['picks']}",
        f"#define ENTRALINK_RECORDS_SKIP_DUST {records['skip_round']['dust']}",
        "// shard_shop: its goods, { item, price in Dream Shards }",
        f"#define ENTRALINK_RECORDS_SHOP_ITEM_COUNT {len(records['shard_shop'])}",
        "#define ENTRALINK_RECORDS_SHOP_ITEMS { \\",
        *[f"    {{ {item}, {price} }}, /* {name} */ \\" for name, item, price in shard_shop(records)],
        "}",
        "", f"#endif // {GUARD}", "",
    ])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("output", type=Path, nargs="?")
    parser.add_argument("--check", action="store_true", help="only check the data")
    args = parser.parse_args()
    try:
        if args.check:
            header()
            print("records.json is fine")
            return
        if args.output is None:
            parser.error("give the output header")
        text = header()
        if not args.output.exists() or args.output.read_text() != text:
            args.output.parent.mkdir(parents=True, exist_ok=True)
            args.output.write_text(text)
    except datajson.DataError as error_:
        sys.exit(f"error: {error_}")


if __name__ == "__main__":
    main()
