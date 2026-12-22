#!/usr/bin/env python3
"""Paper White 2: the wild encounters (docs/paperwhite2/encounters.md), packed from res/paperwhite2/encounters/.

    encounters.py archive ARCHIVE_IN ARCHIVE_OUT    # the wild encounters' archive (a/1/2/7) with the data after it
    encounters.py member OUTPUT                     # the member alone
    encounters.py check                             # validate the data and print its sizes
    encounters.py odds AREA METHOD SEASON PERIOD WEATHER SCALED [PARTY]   # one place's odds from the packed member
    encounters.py habitats OUTPUT_DIR               # the Pokédex's Habitat List (res/pokedex/habitats/) from this data
    encounters.py area-index [SPECIES ...]          # the Pokédex Info page's Area index: its size, and species' rows

The odds and the Area index (area_index, which tools/paperwhite2/pokedex_evo.py packs into the Pokédex's graphics
archive) build each method's slots with the same functions (method_candidates, slot_shares), as the runtime does.

The sources, each checked against its schema beside it: settings.json, groups.json, areas/<area>.json (an area is an
original table, ENCOUNTERS_<AREA>) and species/<species>.json, with the scaled level's percent, cap and spread from
res/paperwhite2/level_scaling.json (the conditions engine's). The member follows the archive's tables, so the zone
headers' ENCOUNTERS_* numbers still name the areas, and src/paperwhite2/main/paperwhite2_encounters.c reads the
current area's block when the field loads its table. Its layout (include/paperwhite2/encounters.h):

- a 56-byte header (HEADER, then HEADER_SPECIES): the magic "PENC", the version, the area count, the outbreak entry
  count and the number of outbreaks, the tier count and each tier's share in tenths of a percent, the level gate, the
  hidden ability's chance, the outbreak share, the rustling spots' tiers (a bit each) and species with its levels, the
  three kinds of spots' fixed shares, the methods the spots draw from (a bit each), the offsets of the outbreaks and
  the index, and the species table's offset and count;
- the outbreaks (OUTBREAK), one entry for each area of each outbreak, with the outbreak's number;
- the index: each area's block offset and size (0 for an area without a file);
- each area's block: its rates (AREA: four seasons of seven methods), its kind of spots, its candidate count and the
  offset of its ConditionTable, then the candidates (CANDIDATE), then the table of their extra conditions;
- the species table: a byte for each species by its number, its wanderer settings (species/<species>.json's
  overworld block): where it's met (APPEARS), how it wanders (WANDERS, from bit 2), NO_GRASS and how fast it runs off
  (FLEE, from bit 5; by default slow from FLEE_SLOW_WEIGHT, flee_default); then (version 3) a
  byte for each species, its ways of going (LEAVES, a bit each) and of coming (ARRIVES, a bit each from bit 4), each
  list its default where the block has none (style_defaults); then (version 4), from the table's end rounded up to 4
  bytes, the species with their own wanderer sprites or water cut (SPRITES: the species, its walking sprite or 0 for
  its follower sprite, its flying sprite or 0, and (version 5) the pixels the water cuts off it facing up, down, left
  and right, WATER_CUT_DEFAULT for the default), as many as the header's last count.

A candidate is one habitat in one area for one season or for all of its seasons: the species and its family's base
species, the weathers (a bit each, 0 for any), its rule in the area's table (0xffff for none), the form, the tier, the
methods, seasons and periods (a bit each, in the order of ENCTYPE_*, SEASON_* and DAY_PERIOD_*), its levels, its
hidden ability's chance and its battle styles (single, double, triple, then 0 for family partners or 1 for any).
"""
import argparse
import json
import re
import struct
import sys
from functools import cache
from typing import NamedTuple
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.data.datajson import DataError, constants, label, load_schema, validate  # noqa: E402
from tools.data.narc import read_narc, write_narc  # noqa: E402
from tools.paperwhite2 import conditions, wanderer_ripple  # noqa: E402
from tools.data import species_list  # noqa: E402

SOURCE = ROOT / "res" / "paperwhite2" / "encounters"
LEVEL_SCALING = ROOT / "res" / "paperwhite2" / "level_scaling.json"
SPECIES = ROOT / "res" / "pokemon"
ZONES = ROOT / "res" / "field" / "zones"

MAGIC = b"PENC"
VERSION = 5
HEADER = struct.Struct("<4sHHHBB8HBBBBHBB3BBII")
# The header's tail since version 2: the species table's offset and count, and (version 4) the sprites' count
HEADER_SPECIES = struct.Struct("<IHH")
# A species' own wanderer sprites and water cut (include/paperwhite2/encounters.h's EncountersSprites), and the runtime's
# most; the water cut's facings in the field's order (DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT), and its default's mark
SPRITES = struct.Struct("<HHH4Bxx")
SPRITES_MAX = 96
WATER_CUT_FACINGS = ["up", "down", "left", "right"]
WATER_CUT_DEFAULT = 0xff
# A species' wanderer settings (SPECIES_OVERWORLD's byte, include/paperwhite2/encounters.h): where it's met, how it
# wanders, and a bit for no grass
APPEARS = {"both": 0, "steps": 1, "overworld": 2}
WANDERS = {"random": 0, "aggressive": 1, "passive": 2}
WANDERS_SHIFT = 2
NO_GRASS = 0x10
# How fast a wanderer runs off (ENCOUNTERS_FLEE_*): normal (a little faster than the bicycle), fast, or slow, a lumber
# of a tile or two; by default slow from this weight (in tenths of a kilogram, res/pokemon/<species>/data.json's weight:
# 200 kg, Mamoswine's 291 and Onix's 210 but not Arcanine's 155)
FLEE = {"normal": 0, "fast": 1, "slow": 2}
FLEE_SHIFT = 5
FLEE_SLOW_WEIGHT = 2000
# A species' ways of going and coming as a wanderer (the styles' byte, include/paperwhite2/encounters.h's
# ENCOUNTERS_LEAVES_* and ENCOUNTERS_ARRIVES_*): a bit each, one picked at random where several are set
LEAVES = ["run", "fly", "teleport", "burrow"]
ARRIVES = ["rise", "land", "appear"]
ARRIVES_SHIFT = 4
# The runtime's species table's most entries
SPECIES_MAX = 1024
OUTBREAK = struct.Struct("<HHHBBBBBBBx")
INDEX = struct.Struct("<II")
AREA = struct.Struct("<28BBxHHxx")
CANDIDATE = struct.Struct("<HHHH8B4B")
# The runtime's limits (include/paperwhite2/encounters.h): tiers, an area's block, the candidates one method can have
# in one area, and the outbreak entries
TIER_MAX = 8
BLOCK_MAX = 0x1000
SLOT_MAX = 64
OUTBREAK_MAX = 128
NO_RULE = 0xFFFF
# The game's step settings that a walking or surfing rate names (field_encount.c's ENCOUNT_RATE_CONFIGS)
RATE_CONFIGS = 12

METHODS = ["grass", "dark_grass", "rustling", "surf", "rippling_surf", "fishing", "rippling_fishing"]
SEASONS = ["spring", "summer", "autumn", "winter"]
TIMES = ["morning", "day", "evening", "night", "late_night"]
SPOTS = ["grass", "dust", "shadow"]
GATES = ["party", "scaled"]
PARTNERS = ["family", "area"]


def bits(names, order, where: str) -> int:
    mask = 0
    for name in names:
        if name not in order:
            raise DataError(f"{where}: {name!r} isn't one of {', '.join(order)}")
        mask |= 1 << order.index(name)
    return mask


@cache
def schema(name: str) -> dict:
    # A habitat's "when" is the conditions engine's condition, which load_schema brings in from its schema
    return load_schema(SOURCE / name)


def load(path: Path, schema_name: str) -> dict:
    try:
        data = json.loads(path.read_text())
    except json.JSONDecodeError as error:
        raise DataError(f"{label(path)}: {error}") from None
    validate(data, schema(schema_name), f"{label(path)}: ", schema(schema_name))
    return data


@cache
def species_numbers() -> dict[str, int]:
    return {name: number for name, number in constants().items() if name.startswith("SPECIES_")}


@cache
def families() -> dict[int, int]:
    """Each species' family base species (its data's baby_species), by number."""
    numbers = species_numbers()
    found = {}
    for path in SPECIES.glob("*/data.json"):
        data = json.loads(path.read_text())
        number = numbers.get(f"SPECIES_{path.parent.name.upper()}")
        if number is not None:
            found[number] = numbers.get(data.get("baby_species", ""), number)
    return found


@cache
def area_numbers() -> dict[str, int]:
    return {name.removeprefix("ENCOUNTERS_").lower(): number for name, number in constants().items()
            if name.startswith("ENCOUNTERS_")}


@cache
def first_zones() -> dict[str, int]:
    """Each area's first zone by number, for the gate's bulletin board of the day's outbreak."""
    zones = constants()
    found: dict[str, int] = {}
    for path in sorted(ZONES.glob("*.json")):
        if path.name.endswith(".schema.json"):
            continue
        encounters = json.loads(path.read_text()).get("encounters")
        zone = zones.get(f"ZONE_{path.stem.upper()}")
        if isinstance(encounters, str) and encounters.startswith("ENCOUNTERS_") and zone is not None:
            area = encounters.removeprefix("ENCOUNTERS_").lower()
            found[area] = min(found.get(area, zone), zone)
    return found


class Data:
    """Every source, read and checked."""

    def __init__(self, source: Path = SOURCE):
        self.settings = load(source / "settings.json", "settings.schema.json")
        self.scaling = json.loads(LEVEL_SCALING.read_text())
        groups = load(source / "groups.json", "groups.schema.json")["groups"]
        self.groups = {f"group:{g['id']}": g["areas"] for g in groups}
        self.areas = {p.stem: load(p, "area.schema.json") for p in sorted((source / "areas").glob("*.json"))}
        self.species = {p.stem: load(p, "species.schema.json") for p in sorted((source / "species").glob("*.json"))}
        self.tiers = [t["id"] for t in self.settings["tiers"]]
        if len(self.tiers) > TIER_MAX:
            raise DataError(f"{label(source / 'settings.json')}: more than {TIER_MAX} tiers")
        for area in self.areas:
            if area not in area_numbers():
                raise DataError(f"{label(source / 'areas' / (area + '.json'))}: no ENCOUNTERS_{area.upper()} table")
        for group, areas in self.groups.items():
            for area in areas:
                if area not in self.areas:
                    raise DataError(f"{label(source / 'groups.json')}: {group} names {area!r}, which has no area file")

    def places(self, places: list[str], where: str) -> list[str]:
        found = []
        for place in places:
            areas = self.groups.get(place, [place]) if place.startswith("group:") else [place]
            if place.startswith("group:") and place not in self.groups:
                raise DataError(f"{where}: no group {place}")
            for area in areas:
                if area not in self.areas:
                    raise DataError(f"{where}: no area {area!r}")
                if area not in found:
                    found.append(area)
        return found

    def species_number(self, folder: str) -> int:
        number = species_numbers().get(f"SPECIES_{folder.upper()}")
        if number is None:
            raise DataError(f"{label(SOURCE / 'species' / (folder + '.json'))}: no SPECIES_{folder.upper()}")
        return number


def candidates(data: Data) -> dict[str, list[tuple[tuple, dict | None]]]:
    """Each area's candidates: the CANDIDATE fields but the rule, and the habitat's extra condition."""
    by_area: dict[str, list[tuple[tuple, dict | None]]] = {area: [] for area in data.areas}
    defaults = data.settings["battles"]
    for folder, entry in data.species.items():
        where = label(SOURCE / "species" / f"{folder}.json")
        number = data.species_number(folder)
        family = families().get(number, number)
        levels = entry["levels"]
        if levels["min"] > levels["max"]:
            raise DataError(f"{where}: levels: min is above max")
        hidden = entry.get("hidden_ability", data.settings["hidden_ability"])
        battles = entry.get("battles", defaults)
        styles = (battles["single"], battles["double"], battles["triple"], PARTNERS.index(battles["partners"]))
        for index, habitat in enumerate(entry["habitats"]):
            at = f"{where}: habitats[{index}]"
            if "by_season" in habitat:
                slots = [([season], slot) for season, slot in habitat["by_season"].items()]
            else:
                if any(key not in habitat for key in ("seasons", "methods", "rarity", "times")):
                    raise DataError(f"{at}: needs seasons, methods, rarity and times, or by_season")
                slots = [(habitat["seasons"], habitat)] if habitat["seasons"] else []
            for seasons, slot in slots:
                if slot["rarity"] not in data.tiers:
                    raise DataError(f"{at}: no tier {slot['rarity']!r}")
                # A weather stands for its group (conditions.weather_mask); the 16 bits hold every weather but the
                # hack's tints, which the game counts as clear (paperwhite2_conditions_context.c)
                weather = conditions.weather_mask(slot.get("weather", []), f"{at}: weather") & 0xFFFF
                fields = (number, family, weather, habitat.get("form", 0), data.tiers.index(slot["rarity"]),
                          bits(slot["methods"], METHODS, at), bits(seasons, SEASONS, at), bits(slot["times"], TIMES, at),
                          levels["min"], levels["max"], hidden, *styles)
                for area in data.places(habitat["places"], at):
                    by_area[area].append((fields, habitat.get("when")))
    return by_area


def area_block(data: Data, area: str, entries: list[tuple[tuple, dict | None]]) -> bytes:
    where = label(SOURCE / "areas" / f"{area}.json")
    source = data.areas[area]
    rates = []
    for season in SEASONS:
        season_rates = source["rates"].get("all_year", source["rates"].get(season, {}))
        rates += [season_rates.get(method, 0) for method in METHODS]
        # A walking or surfing rate picks one of the game's 12 step settings (ENCOUNT_RATE_CONFIGS), and a higher one
        # quietly gets the first; fishing's is a percent
        for method in METHODS[:5]:
            if season_rates.get(method, 0) > RATE_CONFIGS:
                raise DataError(f"{where}: {method}'s rate {season_rates[method]} is above the game's {RATE_CONFIGS} settings")
    compiler = conditions.Compiler()
    rules = []
    body = bytearray()
    for fields, when in entries:
        rule = NO_RULE
        if when:
            rule = len(rules)
            rules.append((compiler.compile(when, where), 0, 1, b"\0"))
        number, family, weather, *rest = fields
        body += CANDIDATE.pack(number, family, weather, rule, *rest)
    head_size = AREA.size + len(body)
    table = conditions.pack_table(rules, compiler.lists) if rules else b""
    offset = len(conditions.align(bytes(head_size))) if rules else 0
    block = conditions.align(AREA.pack(*rates, SPOTS.index(source["spots"]), len(entries), offset) + bytes(body)) + table
    if len(block) > BLOCK_MAX:
        raise DataError(f"{where}: its block is {len(block)} bytes, more than the runtime's {BLOCK_MAX}")
    for method in range(len(METHODS)):
        count, moment = busiest(entries, method)
        if count > SLOT_MAX:
            raise DataError(f"{where}: {count} candidates for {METHODS[method]} at once ({moment}), more than the "
                            f"runtime's {SLOT_MAX}")
    return block


def busiest(entries: list[tuple[tuple, dict | None]], method: int) -> tuple[int, str]:
    """The most candidates of a method that can be in the game's slots at one moment, and that moment. The runtime
    takes up to SLOT_MAX of those that fit the season, the time and the weather (IsCandidateNow), so the count is the
    largest over every season, time and weather group; level gates and rules can only lower it."""
    weather_bits = conditions.weathers()
    best = (0, "")
    for season in range(len(SEASONS)):
        for time in range(len(TIMES)):
            for group, names in conditions.weather_groups().items():
                bit = 1 << weather_bits[names[0]]
                count = sum(1 for fields, _ in entries
                            if fields[5] & (1 << method) and fields[6] & (1 << season) and fields[7] & (1 << time)
                            and (fields[2] == 0 or fields[2] & bit))
                if count > best[0]:
                    best = (count, f"{SEASONS[season]}, {TIMES[time]}, {group}")
    return best


def outbreaks(data: Data) -> tuple[list[bytes], int]:
    entries = []
    number = 0
    for folder, entry in data.species.items():
        where = label(SOURCE / "species" / f"{folder}.json")
        species = data.species_number(folder)
        for index, outbreak in enumerate(entry.get("outbreaks", [])):
            at = f"{where}: outbreaks[{index}]"
            for area in data.places(outbreak["places"], at):
                entries.append(OUTBREAK.pack(area_numbers()[area], first_zones().get(area, 0), species, number,
                                             outbreak.get("form", 0), bits(outbreak["methods"], METHODS, at),
                                             bits(outbreak["seasons"], SEASONS, at), bits(outbreak["times"], TIMES, at),
                                             entry["levels"]["min"], entry["levels"]["max"]))
            number += 1
    if len(entries) > OUTBREAK_MAX or number > 255:
        raise DataError(f"{len(entries)} outbreak entries, more than the runtime's {OUTBREAK_MAX}")
    return entries, number


def member(source: Path = SOURCE) -> bytes:
    data = Data(source)
    settings = data.settings
    by_area = candidates(data)
    count = max(area_numbers().values()) + 1
    blocks = {area_numbers()[area]: area_block(data, area, entries) for area, entries in by_area.items()}
    outbreak_entries, outbreak_count = outbreaks(data)
    rustling = settings["rustling"]
    special = rustling["grass"]["species"]
    special_file = data.species.get(special.removeprefix("SPECIES_").lower(), {"levels": {"min": 1, "max": 100}})
    shares = [round(t["share"] * 10) for t in settings["tiers"]] + [0] * (TIER_MAX - len(data.tiers))
    outbreak_offset = HEADER.size + HEADER_SPECIES.size
    index_offset = outbreak_offset + len(conditions.align(b"".join(outbreak_entries)))
    body_offset = index_offset + INDEX.size * count
    index, body = [], bytearray()
    for area in range(count):
        block = blocks.get(area, b"")
        index.append(INDEX.pack(body_offset + len(body) if block else 0, len(block)))
        body += block
    header = HEADER.pack(MAGIC, VERSION, count, len(outbreak_entries), outbreak_count, len(data.tiers), *shares,
                         GATES.index(settings["level_gate"]), settings["hidden_ability"], settings["outbreak_share"],
                         bits(rustling["tiers"], data.tiers, "rustling tiers"), species_numbers()[special],
                         special_file["levels"]["min"], special_file["levels"]["max"],
                         rustling["grass"]["share"], rustling["dust"]["share"], rustling["shadow"]["share"],
                         bits(rustling["from"], METHODS, "rustling from"), outbreak_offset, index_offset)
    species = species_table(data)
    species_offset = body_offset + len(conditions.align(bytes(body)))
    sprites = sprite_table(data)
    header += HEADER_SPECIES.pack(species_offset, len(species) // 2, len(sprites) // SPRITES.size)
    return (header + conditions.align(b"".join(outbreak_entries)) + b"".join(index) + conditions.align(bytes(body))
            + conditions.align(species) + sprites)


def species_table(data: Data) -> bytes:
    """Each species' wanderer settings, a byte by its number: its overworld block's appears, wanders and grass; then
    each species' styles, a byte by its number: its ways of going and coming, as set or by default."""
    table = bytearray(max(species_numbers().values()) + 1)
    if len(table) > SPECIES_MAX:
        raise DataError(f"{len(table)} species, past the runtime's {SPECIES_MAX}")
    styles = bytearray(len(table))
    flying = flying_species()
    for number in range(len(table)):
        leaves, arrives = style_defaults(number in flying, True)
        styles[number] = bits(leaves, LEAVES, "") | bits(arrives, ARRIVES, "") << ARRIVES_SHIFT
    for folder, species in data.species.items():
        overworld = species.get("overworld", {})
        number = data.species_number(folder)
        where = label(SOURCE / "species" / f"{folder}.json")
        grass = overworld.get("grass", True)
        table[number] = (APPEARS[overworld.get("appears", "both")]
                         | WANDERS[overworld.get("wanders", "random")] << WANDERS_SHIFT
                         | (0 if grass else NO_GRASS)
                         | FLEE[overworld.get("flee_speed", flee_default(folder))] << FLEE_SHIFT)
        leaves, arrives = style_defaults(number in flying, grass)
        leaves = overworld.get("leaves", leaves)
        arrives = overworld.get("arrives", arrives)
        for name, chosen in (("leaves", leaves), ("arrives", arrives)):
            if len(set(chosen)) != len(chosen):
                raise DataError(f"{where}: overworld {name} lists a style twice")
        styles[number] = (bits(leaves, LEAVES, f"{where}: overworld leaves")
                          | bits(arrives, ARRIVES, f"{where}: overworld arrives") << ARRIVES_SHIFT)
    return bytes(table) + bytes(styles)


def water_cut(overworld: dict) -> list[int]:
    """A species' water cut by facing (WATER_CUT_FACINGS), in pixels, WATER_CUT_DEFAULT where it takes the default."""
    cut = overworld.get("water_cut")
    if cut is None:
        return [WATER_CUT_DEFAULT] * 4
    if isinstance(cut, int):
        return [cut] * 4
    return [cut.get(facing, WATER_CUT_DEFAULT) for facing in WATER_CUT_FACINGS]


def sprite_table(data: Data) -> bytes:
    """The species with their own wanderer sprites or water cut (their overworld block's sprite, fly_sprite, OBJ_CODE_*
    names, and water_cut), by number: each its walking sprite (0 for its follower sprite), its flying sprite (0 for
    none) and its water cut by facing."""
    names = constants()
    rows = []
    for folder, species in data.species.items():
        overworld = species.get("overworld", {})
        if "sprite" not in overworld and "fly_sprite" not in overworld and "water_cut" not in overworld:
            continue
        where = label(SOURCE / "species" / f"{folder}.json")
        codes = []
        for key in ("sprite", "fly_sprite"):
            name = overworld.get(key)
            if name is not None and name not in names:
                raise DataError(f"{where}: overworld {key} {name} is no object code")
            codes.append(names[name] if name is not None else 0)
        rows.append((data.species_number(folder), *codes, *water_cut(overworld)))
    if len(rows) > SPRITES_MAX:
        raise DataError(f"{len(rows)} species with their own wanderer sprites or water cut, past the runtime's "
                        f"{SPRITES_MAX}")
    return b"".join(SPRITES.pack(*row) for row in sorted(rows))


def flee_default(folder: str) -> str:
    """A species' flee speed where its overworld block gives none: slow from FLEE_SLOW_WEIGHT, else normal."""
    path = SPECIES / folder / "data.json"
    weight = json.loads(path.read_text()).get("weight", 0) if path.exists() else 0
    return "slow" if weight >= FLEE_SLOW_WEIGHT else "normal"


def style_defaults(flies: bool, grass: bool) -> tuple[list[str], list[str]]:
    """A species' ways of going and coming where its overworld block gives none: one of the Flying type, or one that
    floats over its grass, flies off and swoops in to land; any other runs off and rises out of its grass."""
    return (["fly"], ["land"]) if flies or not grass else (["run"], ["rise"])


@cache
def flying_species() -> frozenset[int]:
    """The species numbers of those of the Flying type (res/pokemon/<species>/data.json's types)."""
    numbers = species_numbers()
    found = set()
    for path in SPECIES.glob("*/data.json"):
        number = numbers.get(f"SPECIES_{path.parent.name.upper()}")
        if number is not None and "TYPE_FLYING" in json.loads(path.read_text()).get("types", []):
            found.add(number)
    return frozenset(found)


def archive(source: Path, output: Path):
    files = read_narc(source.read_bytes())
    count = max(area_numbers().values()) + 1
    if len(files) != count:
        raise DataError(f"{source}: {len(files)} files, not the {count} encounter tables")
    # (the wanderers' ring's own models, indoors and outdoors, then the member, which stays the last)
    files.extend(wanderer_ripple.members())
    files.append(member())
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(write_narc(files))


def check():
    data = Data()
    by_area = candidates(data)
    blocks = {area: area_block(data, area, entries) for area, entries in by_area.items()}
    largest = max(blocks, key=lambda a: len(blocks[a]))
    most = max(((busiest(e, m)[0], a, METHODS[m]) for a, e in by_area.items() for m in range(len(METHODS))))
    entries, number = outbreaks(data)
    print(f"{len(data.species)} species, {len(data.areas)} areas, {sum(len(e) for e in by_area.values())} candidates, "
          f"{number} outbreaks ({len(entries)} entries); the member is {len(member())} bytes")
    print(f"largest block: {largest}, {len(blocks[largest])} of {BLOCK_MAX} bytes; most candidates: {most[1]} "
          f"{most[2]}, {most[0]} of {SLOT_MAX}")


class Rules(NamedTuple):
    """The settings that a method's slots are built by, as the member's header has them: the tier count and shares
    (tenths of a percent), the tiers and methods that rustling spots draw from (a bit each), shaking grass's own
    species with its levels, and the three kinds of spots' shares."""
    tier_count: int
    shares: tuple
    rustling_tiers: int
    rustling_from: int
    special: int
    special_min: int
    special_max: int
    spot_shares: tuple


def rules_from_header(header: tuple) -> Rules:
    return Rules(header[5], header[6:14], header[17], header[24], header[18], header[19], header[20], header[21:24])


def rules_from_data(data: Data) -> Rules:
    """The same from the sources, as member() packs them."""
    rustling = data.settings["rustling"]
    special = rustling["grass"]["species"]
    special_file = data.species.get(special.removeprefix("SPECIES_").lower(), {"levels": {"min": 1, "max": 100}})
    shares = tuple(round(t["share"] * 10) for t in data.settings["tiers"]) + (0,) * (TIER_MAX - len(data.tiers))
    return Rules(len(data.tiers), shares, bits(rustling["tiers"], data.tiers, "rustling tiers"),
                 bits(rustling["from"], METHODS, "rustling from"), species_numbers()[special],
                 special_file["levels"]["min"], special_file["levels"]["max"],
                 (rustling["grass"]["share"], rustling["dust"]["share"], rustling["shadow"]["share"]))


def method_candidates(entries, method: int, season: int, period: int, weather: int, rules: Rules) -> list[tuple]:
    """The candidates of one method (an ENCTYPE_*) in one area at a season, a period (DAY_PERIOD_*) and a weather
    (WEATHER_*), as BuildSlots in src/paperwhite2/main/paperwhite2_encounters.c takes them, without extra conditions:
    its own, then for rustling those of the methods it draws from in its tiers. entries are (number, weathers, form,
    tier, methods, seasons, times, minimum, maximum); each result is (pooled, number, form, tier, minimum, maximum)."""
    found = []
    rustling = method == METHODS.index("rustling")
    for wanted in (False, True):
        for number, weathers, form, tier, methods, seasons, times, minimum, maximum in entries:
            own = bool(methods & (1 << method))
            pooled = (rustling and not own and bool(methods & rules.rustling_from)
                      and bool(rules.rustling_tiers & (1 << tier)))
            if not (own or pooled) or pooled != wanted or not seasons & (1 << season) or not times & (1 << period):
                continue
            if weathers and not weathers & (1 << weather):
                continue
            if tier < rules.tier_count:
                found.append((pooled, number, form, tier, minimum, maximum))
    return found


def slot_shares(found: list[tuple], method: int, spots: int, level: int, low: int, high: int,
                rules: Rules) -> list[tuple]:
    """A method's slots from its candidates (method_candidates) in an area with spots of the kind spots (SPOTS), as
    BuildSlots builds them for the gate's level and the scaled level's range low to high: each slot's species number,
    form, level range and share in percent. The tiers present split their shares among their slots, rescaled to the
    whole, and shaking grass's own species takes its spots' share on top."""
    # Where the gate would leave the method with none, the lowest minimum of its own candidates lets theirs in
    # (LevelForGate)
    own_minimums = [c[4] for c in found if not c[0]]
    if own_minimums and all(level < m for m in own_minimums):
        level = min(own_minimums)
    rustling = method == METHODS.index("rustling")
    slots = []
    for pooled, number, form, tier, minimum, maximum in found:
        if level < minimum:
            continue
        if rustling and spots == 0 and number == rules.special:
            continue
        if pooled and any(s[0] == number and s[1] == form for s in slots):
            continue
        slots.append([number, form, tier, min(max(low, minimum), maximum), min(max(high, minimum), maximum)])
    counts = {t: sum(1 for s in slots if s[2] == t) for t in range(rules.tier_count)}
    total_share = sum(rules.shares[t] for t, n in counts.items() if n)
    weights = [rules.shares[s[2]] * 1024 // counts[s[2]] if total_share else 0 for s in slots]
    result = [(s[0], s[1], s[3], s[4]) for s in slots]
    if rustling and spots == 0 and rules.special:
        share = rules.spot_shares[0] if slots else 100
        total = sum(weights)
        weights.append(1024 if share >= 100 or not total else total * share // (100 - share))
        result.append((rules.special, 0, min(max(low, rules.special_min), rules.special_max),
                       min(max(high, rules.special_min), rules.special_max)))
    total = sum(weights) or 1
    return [(*r, 100 * w / total) for r, w in zip(result, weights)]


def odds(area: str, method: str, season: str, period: str, weather: str, scaled: int, party: int) -> list[tuple]:
    """A place's odds as the runtime computes them from the packed member (BuildSlots in
    src/paperwhite2/main/paperwhite2_encounters.c), without extra conditions, outbreaks or the spot's kind (its
    area's): each slot's species number, form, share in percent and level range."""
    data = member()
    header = HEADER.unpack_from(data, 0)
    rules = rules_from_header(header)
    gate, index_offset = header[14], header[26]
    offset, size = INDEX.unpack_from(data, index_offset + INDEX.size * area_numbers()[area])
    area_fields = AREA.unpack_from(data, offset)
    spots, count = area_fields[28], area_fields[29]
    level = scaled if gate == GATES.index("scaled") else party
    # The spread is a share of the party's level (Conditions_WildSpread); without it, of the scaled level
    scaling = json.loads(LEVEL_SCALING.read_text())
    spread = ((party or scaled) * scaling["spread_percent"] + 50) // 100
    spread = min(scaling["spread_max"], max(scaling["spread_min"], spread))
    low, high = max(1, scaled - spread), min(100, scaled + spread)
    entries = []
    for i in range(count):
        number, _, weathers, _, form, tier, methods, seasons, times, minimum, maximum = \
            CANDIDATE.unpack_from(data, offset + AREA.size + CANDIDATE.size * i)[:11]
        entries.append((number, weathers, form, tier, methods, seasons, times, minimum, maximum))
    method_bit = METHODS.index(method)
    found = method_candidates(entries, method_bit, SEASONS.index(season), TIMES.index(period),
                              conditions.weathers()[weather], rules)
    return slot_shares(found, method_bit, spots, level, low, high, rules)


# The Pokédex Info page's Area sub-page's index (src/paperwhite2/ov298/paperwhite2_pokedex_info_area.c), a member of
# the Pokédex's graphics archive (tools/paperwhite2/pokedex_evo.py): each species' places on the town map with their
# seasons, and its rows with their levels, rarities, rates, seasons, times and weathers
AREA_INDEX_MAGIC = b"PARE"
AREA_INDEX_VERSION = 3
AREA_INDEX_HEADER = struct.Struct("<4sHHHxxII")
AREA_INDEX_PLACE = struct.Struct("<HhhBBBx")
AREA_INDEX_SPECIES = struct.Struct("<10B")
AREA_INDEX_ROW = struct.Struct("<4BHH6B")
# The page's rows (AREA_ROW_* in the C file), in this order, each from a normal method and its special version
# (AREA_SOURCES: each method's row, and whether it is the special version): walking, by grass or by an area's
# rustling spots (shaking grass, dust clouds or bridge shadows); dark grass, which has none; surfing, by plain or
# rippling water; fishing, by plain or rippling water
AREA_ROWS = ["walking", "dark_grass", "surf", "fishing"]
AREA_SOURCES = {"grass": (0, False), "dark_grass": (1, False), "rustling": (0, True), "surf": (2, False),
                "rippling_surf": (2, True), "fishing": (3, False), "rippling_fishing": (3, True)}
AREA_INDEX_ROWS = len(AREA_ROWS)
# A walking row's terrain (AREA_TERRAIN_* in the C file), its icon: that of all the areas it is met in by walking or
# by their rustling spots, "walking" when they differ. An area's terrain (area_terrain): a bridge where it has only
# bridge shadows to walk in, sand in AREA_SAND's areas, puddles in AREA_PUDDLES', cave floor in a cave (dust clouds)
# or in AREA_FLOORS' buildings, else grass. The lists name an area and its numbered ones (route_4 and route_4_2), as
# the encounter tiles of the maps of the areas' zones have them (checked 2026-11-09): Route 4 and the Desert Resort
# walk on deep sand; Icirrus City, the Moor of Icirrus and Route 8 on swamp puddles alone, without grass; the
# buildings on floors (Relic Castle's on floors and some sand, shown as floor)
AREA_TERRAINS = ["grass", "cave_floor", "sand", "puddle", "bridge", "walking"]
AREA_SAND = ["route_4", "desert_resort"]
AREA_PUDDLES = ["icirrus_city", "moor_of_icirrus", "route_8"]
AREA_FLOORS = ["castelia_sewers", "celestial_tower", "dragonspiral_tower_3", "dragonspiral_tower_4", "relic_castle",
               "strange_house"]
# The weather groups (include/paperwhite2/weather_groups.h, as the Habitat Dex's filters and the Area page have them),
# each its weathers; each is computed in its first weather, which a habitat's weathers match as the whole group
AREA_WEATHERS = conditions.weather_groups()
# A row's tier for an outbreak's or shaking grass's own species, which have none
AREA_TIER_NONE = 0xFF
# A row's flags: met in outbreaks, under a rule, wandering the overworld, met by the row's special version too, and
# met only by it; and a species' block's own: met in the wild only in areas without a place on the town map, so the
# page says "Not found on the map" rather than "Not found in the wild"
AREA_FLAG_OUTBREAK, AREA_FLAG_RULE, AREA_FLAG_WANDERER, AREA_FLAG_SPECIAL, AREA_FLAG_SPECIAL_ONLY = 1, 2, 4, 8, 16
AREA_FLAG_OFF_MAP = 32
# The most bytes a species' block has, the page's buffer, and the most places it has, the page's OBJs
# (AREA_BLOCK_MAX and AREA_PLACE_MAX in the C file)
AREA_BLOCK_MAX = 512
AREA_PLACE_MAX = 40
# Shares this close (in percent) are the same, for the preferred times and weathers
AREA_SAME_SHARE = 0.05
TOWN_MAP = ROOT / "res" / "town_map"


def area_places() -> tuple[list[dict], dict[str, list[int]]]:
    """The town map's places in its table's order, and each encounter area's places: those of its zones' parents."""
    order = json.loads((TOWN_MAP / "order.json").read_text())
    places = [json.loads((TOWN_MAP / f"{zone.removeprefix('ZONE_').lower()}.json").read_text()) for zone in order]
    by_zone = {zone: i for i, zone in enumerate(order)}
    found: dict[str, list[int]] = {}
    for path in sorted(ZONES.glob("*.json")):
        if path.name.endswith(".schema.json"):
            continue
        zone = json.loads(path.read_text())
        encounters = zone.get("encounters")
        if not (isinstance(encounters, str) and encounters.startswith("ENCOUNTERS_")):
            continue
        place = by_zone.get(zone.get("parent"), by_zone.get(f"ZONE_{path.stem.upper()}"))
        area = encounters.removeprefix("ENCOUNTERS_").lower()
        if place is not None and place not in found.setdefault(area, []):
            found[area].append(place)
    return places, found


def area_in(area: str, names: list[str]) -> bool:
    """Whether an area is one of names or a numbered one of them (route_4_2 of route_4)."""
    return any(area == name or re.fullmatch(rf"{name}_\d+", area) for name in names)


def area_terrain(area: str, source: dict) -> str:
    """An area's walking terrain (AREA_TERRAINS; the lists above say how)."""
    walks = any(rates.get(method, 0) for rates in source["rates"].values() for method in ("grass", "dark_grass"))
    if source["spots"] == "shadow" and not walks:
        return "bridge"
    if area_in(area, AREA_SAND):
        return "sand"
    if area_in(area, AREA_PUDDLES):
        return "puddle"
    if source["spots"] == "dust" or area_in(area, AREA_FLOORS):
        return "cave_floor"
    return "grass"


def area_rows(data: Data, off_map: dict[str, set[int]] | None = None) -> dict[int, dict]:
    """Each species' places (a season mask by place) and its sources (AREA_SOURCES' row and special flag): for each,
    every context it appears in (area, season, period, weather group, its share there in percent), its tiers, flags
    and the terrains of its areas. The level gate is ignored, as for a party high enough; outbreaks are contexts of
    their own methods, at the outbreak share. Areas without a place on the town map (area_places) count for nothing,
    as the page's map can't show them (the user chose this on 2026-11-09); off_map gets each of them with the species
    met there."""
    rules = rules_from_data(data)
    weathers = conditions.weathers()
    groups = [weathers[names[0]] for names in AREA_WEATHERS.values()]
    _, places = area_places()
    found: dict[int, dict] = {}

    def note(number, area, method, season, period, group, share, tiers, flags):
        if not places.get(area):
            if off_map is not None:
                off_map.setdefault(area, set()).add(number)
            return
        entry = found.setdefault(number, {"places": {}, "rows": {}})
        for place in places.get(area, []):
            entry["places"][place] = entry["places"].get(place, 0) | 1 << season
        row = entry["rows"].setdefault(AREA_SOURCES[method], {"contexts": [], "tiers": set(), "flags": 0,
                                                              "terrains": set()})
        row["contexts"].append((area, season, period, group, share))
        row["tiers"] |= tiers
        row["flags"] |= flags
        row["terrains"].add(area_terrain(area, data.areas[area]))

    for area, entries in candidates(data).items():
        source = data.areas[area]
        spots = SPOTS.index(source["spots"])
        plain = [(f[0], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9]) for f, _ in entries]
        ruled = {f[0] for f, when in entries if when}
        # Without a weather in its candidates, an area's slots are the same in every weather
        weathered = any(e[1] for e in plain)
        for method in range(len(METHODS)):
            for season, name in enumerate(SEASONS):
                if not source["rates"].get("all_year", source["rates"].get(name, {})).get(METHODS[method], 0):
                    continue
                for period in range(len(TIMES)):
                    by_group = []
                    for weather in groups if weathered else groups[:1]:
                        taken = method_candidates(plain, method, season, period, weather, rules)
                        shares, tiers = {}, {}
                        for number, _, _, _, share in slot_shares(taken, method, spots, 100, 1, 100, rules):
                            shares[number] = shares.get(number, 0) + share
                        for _, number, _, tier, _, _ in taken:
                            tiers.setdefault(number, set()).add(tier)
                        by_group.append((shares, tiers))
                    for group in range(len(groups)):
                        shares, tiers = by_group[group if weathered else 0]
                        for number, share in shares.items():
                            if share > 0:
                                note(number, area, METHODS[method], season, period, group, share,
                                     tiers.get(number, {AREA_TIER_NONE}), AREA_FLAG_RULE if number in ruled else 0)
    share = data.settings["outbreak_share"]
    for folder, entry in data.species.items():
        where = label(SOURCE / "species" / f"{folder}.json")
        number = data.species_number(folder)
        for index, outbreak in enumerate(entry.get("outbreaks", [])):
            at = f"{where}: outbreaks[{index}]"
            for area in data.places(outbreak["places"], at):
                for method in outbreak["methods"]:
                    for season in outbreak["seasons"]:
                        for period in outbreak["times"]:
                            for group in range(len(groups)):
                                note(number, area, method, SEASONS.index(season), TIMES.index(period), group, share,
                                     {AREA_TIER_NONE}, AREA_FLAG_OUTBREAK)
        if "overworld" in entry and number in found:
            for row in found[number]["rows"].values():
                row["flags"] |= AREA_FLAG_WANDERER
    return found


def preferred(best: list[float], available: int) -> int:
    """The bits of the available contexts whose best share is the highest."""
    top = max(best)
    return sum(1 << i for i, value in enumerate(best) if available >> i & 1 and value > top - AREA_SAME_SHARE)


def area_shown_rows(entry: dict) -> list[dict]:
    """A species' rows as the page shows them, in AREA_ROWS' order: each its row, its terrain (AREA_TERRAINS, for
    walking), its flags (AREA_FLAG_SPECIAL where the special version applies, AREA_FLAG_SPECIAL_ONLY where only it
    does), and the contexts and tiers of the normal method, or of the special version's where only it applies."""
    shown = []
    for row in range(len(AREA_ROWS)):
        normal, special = entry["rows"].get((row, False)), entry["rows"].get((row, True))
        if normal is None and special is None:
            continue
        flags = (normal or special)["flags"]
        if special is not None:
            flags |= AREA_FLAG_SPECIAL | (AREA_FLAG_SPECIAL_ONLY if normal is None else 0)
        terrains = set().union(*(r["terrains"] for r in (normal, special) if r is not None))
        terrain = terrains.pop() if len(terrains) == 1 else "walking"
        source = normal or special
        shown.append({"row": row, "terrain": terrain if AREA_ROWS[row] == "walking" else "grass", "flags": flags,
                      "contexts": source["contexts"], "tiers": source["tiers"],
                      "all": [c for r in (normal, special) if r is not None for c in r["contexts"]]})
    return shown


def area_species_block(entry: dict, levels: dict, flags: int = 0) -> bytes:
    """A species' block of the index (area_index), with flags added to its rows'."""
    rows = area_shown_rows(entry)
    packed = []
    best_times = [0.0] * len(TIMES)
    best_weathers = [0.0] * len(AREA_WEATHERS)
    seasons_all = times_all = weathers_all = 0
    flags_all = flags
    for row in rows:
        contexts = row["contexts"]
        seasons = sum({1 << c[1] for c in contexts})
        times = sum({1 << c[2] for c in contexts})
        weathers = sum({1 << c[3] for c in contexts})
        row_times = [max([c[4] for c in contexts if c[2] == t], default=0) for t in range(len(TIMES))]
        row_weathers = [max([c[4] for c in contexts if c[3] == g], default=0) for g in range(len(AREA_WEATHERS))]
        # The species' conditions are those of every context, the special versions' too
        every = row["all"]
        best_times = [a + max([c[4] for c in every if c[2] == t], default=0) for t, a in enumerate(best_times)]
        best_weathers = [a + max([c[4] for c in every if c[3] == g], default=0) for g, a in enumerate(best_weathers)]
        tiers = sorted(row["tiers"])
        rates = [c[4] for c in contexts]
        packed.append(AREA_INDEX_ROW.pack(row["row"], tiers[0], tiers[-1], seasons, max(1, round(min(rates) * 10)),
                                          max(1, round(max(rates) * 10)), times, preferred(row_times, times),
                                          weathers, preferred(row_weathers, weathers), row["flags"],
                                          AREA_TERRAINS.index(row["terrain"])))
        seasons_all |= sum({1 << c[1] for c in every})
        times_all |= sum({1 << c[2] for c in every})
        weathers_all |= sum({1 << c[3] for c in every})
        flags_all |= row["flags"]
    places = sorted(entry["places"].items())
    head = AREA_INDEX_SPECIES.pack(len(places), len(packed), levels["min"], levels["max"], seasons_all, times_all,
                                   preferred(best_times, times_all), weathers_all,
                                   preferred(best_weathers, weathers_all), flags_all)
    return head + b"".join(struct.pack("<BB", place, mask) for place, mask in places) + b"".join(packed)


def area_index(data: Data | None = None) -> bytes:
    """The Area sub-page's index: a header (AREA_INDEX_HEADER: the magic, the version, the species and place counts,
    the offsets of the species' offsets and of the places), each species' block offset by its number with the end's
    after them, the town map's places in its table's order (AREA_INDEX_PLACE: the zone, the area's position and
    animation on the Pokédex's map, and the place's position, for the player's marker), then each species' block:
    AREA_INDEX_SPECIES (its place and row counts, its levels, the seasons, times and weather groups of all its rows with
    the preferred ones, and their flags), its places (the place and a season mask each) and its rows (AREA_INDEX_ROW:
    the method, its tiers, seasons, rates in tenths of a percent, times and weather groups with the preferred ones,
    and flags). A species never met in the wild has an empty block, and one met only in areas without a place on the
    map a block without places or rows, flagged AREA_FLAG_OFF_MAP."""
    data = data or Data()
    places, _ = area_places()
    off_map: dict[str, set[int]] = {}
    rows = area_rows(data, off_map)
    unplaced = set().union(*off_map.values()) - set(rows)
    names = constants()
    count = species_list.last_real_species() + 1
    levels = {data.species_number(folder): entry["levels"] for folder, entry in data.species.items()}
    rules = rules_from_data(data)
    levels.setdefault(rules.special, {"min": rules.special_min, "max": rules.special_max})
    place_table = b"".join(AREA_INDEX_PLACE.pack(names[p["zone"]], p["area"]["x"], p["area"]["y"],
                                                 p["area"]["animation"], p["position"]["x"], p["position"]["y"])
                           for p in places)
    offsets_offset = AREA_INDEX_HEADER.size
    places_offset = offsets_offset + 4 * (count + 1)
    body_offset = places_offset + len(place_table)
    offsets, body = [], bytearray()
    for number in range(count):
        offsets.append(body_offset + len(body))
        if number in rows:
            block = area_species_block(rows[number], levels.get(number, {"min": 1, "max": 100}))
            if len(block) > AREA_BLOCK_MAX:
                raise DataError(f"species {number}'s Area block is {len(block)} bytes, more than the page's "
                                f"{AREA_BLOCK_MAX}")
            if len(rows[number]["places"]) > AREA_PLACE_MAX:
                raise DataError(f"species {number} is at {len(rows[number]['places'])} of the map's places, more "
                                f"than the page's {AREA_PLACE_MAX}")
            body += block
        elif number in unplaced:
            body += area_species_block({"places": {}, "rows": {}}, levels.get(number, {"min": 1, "max": 100}),
                                       AREA_FLAG_OFF_MAP)
    offsets.append(body_offset + len(body))
    header = AREA_INDEX_HEADER.pack(AREA_INDEX_MAGIC, AREA_INDEX_VERSION, count, len(places), offsets_offset,
                                    places_offset)
    return header + struct.pack(f"<{count + 1}I", *offsets) + place_table + bytes(body)


def area_index_check(names: list[str]):
    """Prints the index's size, each area's terrain, the areas without a place on the town map with the species met
    there (those met nowhere else marked *), and the blocks of the species named (SPECIES_* or folder names)."""
    data = Data()
    index = area_index(data)
    numbers = species_numbers()
    species_names = {number: name.removeprefix("SPECIES_").lower() for name, number in numbers.items()}
    off_map: dict[str, set[int]] = {}
    rows = area_rows(data, off_map)
    print("areas without a place on the town map (* met only in such areas, \"Not found on the map\"):")
    for area in sorted(off_map):
        print(f"  {area}: " + ", ".join(species_names.get(n, str(n)) + ("*" if n not in rows else "")
                                        for n in sorted(off_map[area])))
    only = sorted(set().union(*off_map.values()) - set(rows))
    print(f"not found on the map: {', '.join(species_names.get(n, str(n)) for n in only) or 'none'}")
    count = AREA_INDEX_HEADER.unpack_from(index, 0)[2]
    offsets = struct.unpack_from(f"<{count + 1}I", index, AREA_INDEX_HEADER.size)
    print(f"area index: {len(index)} bytes, {sum(1 for i in range(count) if offsets[i + 1] > offsets[i])} species, "
          f"largest block {max(offsets[i + 1] - offsets[i] for i in range(count))} bytes")
    terrains: dict[str, list[str]] = {}
    for area, source in data.areas.items():
        terrains.setdefault(area_terrain(area, source), []).append(area)
    for terrain in AREA_TERRAINS:
        if terrain in terrains and terrain != "grass":
            print(f"{terrain}: {', '.join(sorted(terrains[terrain]))}")
    for name in names:
        number = numbers.get(name if name.startswith("SPECIES_") else f"SPECIES_{name.upper()}")
        if number is None:
            print(f"{name}: no such species")
            continue
        start, end = offsets[number], offsets[number + 1]
        if start == end:
            print(f"{name}: not in the wild")
            continue
        head = AREA_INDEX_SPECIES.unpack_from(index, start)
        if head[9] & AREA_FLAG_OFF_MAP:
            print(f"{name}: not found on the map")
            continue
        print(f"{name}: Lv. {head[2]}-{head[3]}, seasons {head[4]:04b}, times {head[5]:05b} (preferred {head[6]:05b}), "
              f"weathers {head[7]:05b} (preferred {head[8]:05b}), flags {head[9]}")
        cursor = start + AREA_INDEX_SPECIES.size
        found = [struct.unpack_from("<BB", index, cursor + 2 * i) for i in range(head[0])]
        print("  places:", ", ".join(f"{place}:{mask:04b}" for place, mask in found))
        cursor += 2 * head[0]
        for i in range(head[1]):
            r = AREA_INDEX_ROW.unpack_from(index, cursor + AREA_INDEX_ROW.size * i)
            tiers = "-".join(dict.fromkeys(data.tiers[t] if t < len(data.tiers) else "none" for t in (r[1], r[2])))
            special = ("only special" if r[10] & AREA_FLAG_SPECIAL_ONLY else
                       "special" if r[10] & AREA_FLAG_SPECIAL else "")
            shown = AREA_TERRAINS[r[11]] if AREA_ROWS[r[0]] == "walking" else AREA_ROWS[r[0]]
            print(f"  {shown:12} {special:12} {tiers:18} {r[4] / 10:.1f}-{r[5] / 10:.1f}%  seasons {r[3]:04b}  "
                  f"times {r[6]:05b}/{r[7]:05b}  weathers {r[8]:05b}/{r[9]:05b}  flags {r[10]}")


HABITATS = ROOT / "res" / "pokedex" / "habitats"
# The Habitat List's kinds of habitat and the methods of each; a list holds at most 30 species, so an area with more
# keeps its first 30 there. Nothing counts on the list for completion: the stamps, the area list's marks and the
# habitat NPCs' script command count the Habitat Dex's lists (PaperWhite2_HabitatDex_GetStates), which hold them all
HABITAT_KINDS = {"land": ["grass", "dark_grass", "rustling"], "water": ["surf", "rippling_surf"],
                 "fishing": ["fishing", "rippling_fishing"]}
HABITAT_SPECIES_MAX = 30


def habitats(output: Path):
    """Writes the Pokédex's Habitat List from the encounter data, for the hack's build to pack (habitat_data.py) in
    place of res/pokedex/habitats/, which stays the template: each area's other fields, its file's name (a zone), and
    the order of the species still there, with the others after them by number. An area's encounter areas are its
    zone's and those of the zones whose parent it is. A species is in a kind of habitat in the seasons of its habitats
    and outbreaks there by that kind's methods; shaking grass's own species is on land where the area has rustling
    spots in shaking grass. The list has seasons only, not times, weather or levels."""
    data = Data()
    zones = {p.stem: json.loads(p.read_text()) for p in ZONES.glob("*.json") if not p.name.endswith(".schema.json")}
    numbers = species_numbers()
    special = data.settings["rustling"]["grass"]["species"]
    output.mkdir(parents=True, exist_ok=True)
    (output / "habitat.schema.json").write_text((HABITATS / "habitat.schema.json").read_text())
    cut = []
    # Each area's species (numbers) by kind of habitat, all of them, for habitat_dex_check
    uncut: dict[str, dict[str, set[int]]] = {}
    for path in sorted(HABITATS.glob("*.json")):
        if path.name.endswith(".schema.json"):
            continue
        template = json.loads(path.read_text())
        zone = f"ZONE_{path.stem.upper()}"
        areas = {z["encounters"].removeprefix("ENCOUNTERS_").lower() for name, z in zones.items()
                 if isinstance(z.get("encounters"), str) and z["encounters"].startswith("ENCOUNTERS_")
                 and (f"ZONE_{name.upper()}" == zone or z.get("parent") == zone)} & set(data.areas)
        found: dict[str, dict[str, set]] = {}

        def add(species: str, kind: str, seasons):
            found.setdefault(species, {k: set() for k in HABITAT_KINDS})[kind].update(seasons)

        for folder, entry in data.species.items():
            species = f"SPECIES_{folder.upper()}"
            where = label(SOURCE / "species" / f"{folder}.json")
            for habitat in entry["habitats"]:
                named = set(data.places(habitat["places"], where)) & areas
                if not named:
                    continue
                slots = habitat["by_season"].items() if "by_season" in habitat else \
                    [(season, habitat) for season in habitat.get("seasons", [])]
                for season, slot in slots:
                    for kind, methods in HABITAT_KINDS.items():
                        if set(slot["methods"]) & set(methods):
                            add(species, kind, [season])
            for outbreak in entry.get("outbreaks", []):
                if set(data.places(outbreak["places"], where)) & areas:
                    for kind, methods in HABITAT_KINDS.items():
                        if set(outbreak["methods"]) & set(methods):
                            add(species, kind, outbreak["seasons"])
        for area in areas:
            if data.areas[area]["spots"] != "grass":
                continue
            rates = data.areas[area]["rates"]
            add(special, "land", [s for s in SEASONS if rates.get("all_year", rates.get(s, {})).get("rustling", 0)])
        found = {species: kinds for species, kinds in found.items() if any(kinds.values())}
        order = [s["species"] for s in template["species"]]
        ranked = sorted(found, key=lambda s: (order.index(s), 0) if s in order else (len(order), numbers.get(s, 0)))
        # The kinds of habitat the area has, from all its species: a kind whose species were all cut is still shown
        kinds = {kind: any(found[s][kind] for s in ranked) for kind in HABITAT_KINDS}
        uncut[path.stem] = {kind: {numbers[s] for s in ranked if found[s][kind]} for kind in HABITAT_KINDS}
        if len(ranked) > HABITAT_SPECIES_MAX:
            cut.append(f"{path.stem} ({len(ranked)})")
            ranked = ranked[:HABITAT_SPECIES_MAX]
        species_list = [{"species": s, **{kind: [season for season in SEASONS if season in found[s][kind]]
                                          for kind in HABITAT_KINDS}} for s in ranked]
        result = {**template, "species": species_list, "habitats": kinds}
        (output / path.name).write_text(json.dumps(result, ensure_ascii=False, indent=4) + "\n")
    if cut:
        # A note, not a problem: completion counts the Habitat Dex's lists, which have every species
        print(f"encounters.py habitats: the original Habitat List keeps {HABITAT_SPECIES_MAX} species of "
              f"{len(cut)} areas with more ({', '.join(cut)}); the Habitat Dex, its stamps and the habitat NPCs "
              f"count them all")
    dex = habitat_dex(data, zones)
    habitat_dex_check(dex, uncut)
    (output / HABITAT_DEX_FILE).write_bytes(dex)


# The Habitat Dex grid's methods (HABITAT_DEX_METHOD_* and sMethodTypes in src/paperwhite2/ov303/
# paperwhite2_habitat_dex.c): the encounter methods each lists, walking, surfing and fishing with their special
# versions, and its kind of habitat (all's are each entry's own)
HABITAT_DEX_METHODS = {"all": (METHODS, None), "walking": (["grass", "rustling"], "land"),
                       "dark_grass": (["dark_grass"], "land"), "surf": (["surf", "rippling_surf"], "water"),
                       "fishing": (["fishing", "rippling_fishing"], "fishing")}
# The most Pokémon of one list (HABITAT_DEX_LIST_MAX in include/paperwhite2/habitat_dex.h)
HABITAT_DEX_LIST_MAX = 160


def habitat_dex_check(dex: bytes, uncut: dict[str, dict[str, set[int]]]):
    """Checks that the Habitat Dex's grid lists exactly the Pokémon that completion counts, in every area: by each kind
    of habitat, the species of the grid's methods of that kind (with no filter; the grid leaves out an entry with no
    season, as PaperWhite2_HabitatDex_GetStates does) are those of its entries of that kind's methods
    (HABITAT_KINDS, as GetStates counts them) and those of the Habitat List's uncut list; all of them lists every
    one; and no list is longer than the grid holds."""
    from tools.data.habitat_data import AREAS
    for shown, (methods, kind) in HABITAT_DEX_METHODS.items():
        if kind is not None and not set(methods) <= set(HABITAT_KINDS[kind]):
            raise DataError(f"habitat dex: the grid's {shown} lists methods of another kind of habitat")
    if {m for methods, kind in HABITAT_DEX_METHODS.values() if kind is not None for m in methods} != set(METHODS):
        raise DataError("habitat dex: the grid's methods don't list every method that completion counts")
    count = struct.unpack_from("<IHH", dex)[2]
    offsets = struct.unpack_from(f"<{count + 1}I", dex, 8)
    for index, name in enumerate(AREAS):
        entries = [HABITAT_DEX_ENTRY.unpack_from(dex, offset)
                   for offset in range(offsets[index], offsets[index + 1], HABITAT_DEX_ENTRY.size)]
        # species, form, method, seasons
        entries = [(e[0], e[1], METHODS[e[2]], e[3]) for e in entries if e[2] < len(METHODS) and e[3]]
        counted = {kind: {e[0] for e in entries if e[2] in methods} for kind, methods in HABITAT_KINDS.items()}
        grid = {kind: set() for kind in HABITAT_KINDS}
        for shown, (methods, kind) in HABITAT_DEX_METHODS.items():
            if kind is not None:
                grid[kind] |= {e[0] for e in entries if e[2] in methods}
        listed_all = {e[0] for e in entries if e[2] in HABITAT_DEX_METHODS["all"][0]}
        expected = uncut.get(name, {kind: set() for kind in HABITAT_KINDS})
        for kind in HABITAT_KINDS:
            if not counted[kind] == grid[kind] == expected[kind]:
                raise DataError(f"habitat dex: {name}'s {kind} Pokémon differ between completion "
                                f"({sorted(counted[kind])}), the grid ({sorted(grid[kind])}) and the Habitat List "
                                f"({sorted(expected[kind])})")
        if listed_all != set().union(*counted.values()):
            raise DataError(f"habitat dex: {name}'s list of all methods differs from completion's")
        if len({(e[0], e[1]) for e in entries}) > HABITAT_DEX_LIST_MAX:
            raise DataError(f"habitat dex: {name} has more Pokémon than the grid's list holds "
                            f"({HABITAT_DEX_LIST_MAX})")


# The Habitat Dex's lists (include/paperwhite2/habitat_dex.h): a header, each Habitat List area's offset in the order
# of its archive (habitat_data.AREAS) and the end's, each area's walking terrain (habitat_terrain) as a byte, padded to
# 4 bytes, then the areas' entries, each a species by one method
HABITAT_DEX_FILE = "paperwhite2_habitat_dex.bin"
HABITAT_DEX_MAGIC = 0x58444850  # "PHDX"
HABITAT_DEX_VERSION = 3
HABITAT_DEX_ENTRY = struct.Struct("<HBBBBBBI")
HABITAT_DEX_OUTBREAK, HABITAT_DEX_RULE, HABITAT_DEX_SPOTS = 1, 2, 4
# An outbreak's entries sort after the tiers'
HABITAT_DEX_OUTBREAK_TIER = 0xFF


def habitat_dex(data: Data, zones: dict) -> bytes:
    """Every Pokémon an area of the Habitat List can have, one entry for each method of each of its habitats there,
    with the habitat's seasons, times and weathers, so the Pokédex can filter them: its candidates, its outbreaks and
    shaking grass's own species. Sorted by method, then rarity, then number. A habitat with extra conditions (\"when\")
    is marked, as the Pokédex can't tell when they hold."""
    from tools.data.habitat_data import AREAS
    by_area = candidates(data)
    special = data.settings["rustling"]["grass"]["species"]
    blocks = []
    terrains = []
    for name in AREAS:
        zone = f"ZONE_{name.upper()}"
        areas = {z["encounters"].removeprefix("ENCOUNTERS_").lower() for zname, z in zones.items()
                 if isinstance(z.get("encounters"), str) and z["encounters"].startswith("ENCOUNTERS_")
                 and (f"ZONE_{zname.upper()}" == zone or z.get("parent") == zone)} & set(data.areas)
        entries = set()
        for area in sorted(areas):
            for fields, when in by_area[area]:
                number, _, weather, form, tier, methods, seasons, times = fields[:8]
                for method in range(len(METHODS)):
                    if methods >> method & 1:
                        entries.add((method, tier, number, form, seasons, times,
                                     HABITAT_DEX_RULE if when else 0, weather))
            if data.areas[area]["spots"] == "grass":
                rates = data.areas[area]["rates"]
                seasons = [s for s in SEASONS if rates.get("all_year", rates.get(s, {})).get("rustling", 0)]
                if seasons:
                    entries.add((METHODS.index("rustling"), 0, species_numbers()[special], 0,
                                 bits(seasons, SEASONS, area), (1 << len(TIMES)) - 1, HABITAT_DEX_SPOTS, 0))
        for folder, entry in data.species.items():
            where = label(SOURCE / "species" / f"{folder}.json")
            for index, outbreak in enumerate(entry.get("outbreaks", [])):
                at = f"{where}: outbreaks[{index}]"
                if set(data.places(outbreak["places"], at)) & areas:
                    methods = bits(outbreak["methods"], METHODS, at)
                    for method in range(len(METHODS)):
                        if methods >> method & 1:
                            entries.add((method, HABITAT_DEX_OUTBREAK_TIER, data.species_number(folder),
                                         outbreak.get("form", 0), bits(outbreak["seasons"], SEASONS, at),
                                         bits(outbreak["times"], TIMES, at), HABITAT_DEX_OUTBREAK, 0))
        blocks.append(b"".join(HABITAT_DEX_ENTRY.pack(number, form, method, seasons, times, tier, flags, weather)
                               for method, tier, number, form, seasons, times, flags, weather in sorted(entries)))
        terrains.append(AREA_TERRAINS.index(habitat_terrain(data, areas)))
    header = struct.pack("<IHH", HABITAT_DEX_MAGIC, HABITAT_DEX_VERSION, len(blocks))
    terrain_bytes = bytes(terrains) + bytes(-len(terrains) % 4)
    offset = len(header) + 4 * (len(blocks) + 1) + len(terrain_bytes)
    offsets = []
    for block in blocks:
        offsets.append(offset)
        offset += len(block)
    offsets.append(offset)
    return header + struct.pack(f"<{len(offsets)}I", *offsets) + terrain_bytes + b"".join(blocks)


def habitat_terrain(data: Data, areas: set[str]) -> str:
    """A Habitat List area's walking terrain, for its walking icon: the terrain (area_terrain) of most of its encounter
    areas that have walking Pokémon (grass or dark grass), the first of AREA_TERRAINS on a tie, or of all of them
    where none has (a bridge's shadows); grass for an area without any."""
    walking = [area for area in sorted(areas)
               if any(rates.get(method, 0) for rates in data.areas[area]["rates"].values()
                      for method in ("grass", "dark_grass"))] or sorted(areas)
    counts = [sum(area_terrain(area, data.areas[area]) == terrain for area in walking) for terrain in AREA_TERRAINS]
    return AREA_TERRAINS[counts.index(max(counts))] if walking else "grass"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    command = commands.add_parser("archive")
    command.add_argument("source", type=Path)
    command.add_argument("output", type=Path)
    commands.add_parser("member").add_argument("output", type=Path)
    commands.add_parser("check")
    command = commands.add_parser("odds")
    for name in ("area", "method", "season", "period", "weather"):
        command.add_argument(name)
    command.add_argument("scaled", type=int)
    command.add_argument("party", type=int, nargs="?", default=0)
    commands.add_parser("habitats").add_argument("output", type=Path)
    commands.add_parser("area-index").add_argument("species", nargs="*")
    args = parser.parse_args()
    try:
        if args.command == "area-index":
            area_index_check(args.species)
        elif args.command == "archive":
            archive(args.source, args.output)
        elif args.command == "member":
            args.output.write_bytes(member())
        elif args.command == "habitats":
            habitats(args.output)
        elif args.command == "odds":
            names = {number: name for name, number in species_numbers().items()}
            for number, form, low, high, share in odds(args.area, args.method, args.season, args.period, args.weather,
                                                       args.scaled, args.party):
                print(f"{names.get(number, number):24} form {form}  Lv. {low}-{high}  {share:.2f}%")
        else:
            check()
    except DataError as error:
        sys.exit(f"encounters.py: {error}")


if __name__ == "__main__":
    main()
