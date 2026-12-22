#!/usr/bin/env python3
"""Paper White 2's Entralink roguelike: the buff catalogue, res/paperwhite2/entralink/buffs.json.

    entralink_buffs.py OUTPUT_HEADER      # checks the catalogue, writes paperwhite2/entralink_buffs_config.h
    entralink_buffs.py --check            # only checks it, and prints the balance meter

The catalogue (docs/paperwhite2/design/entralink-buffs.md, buffs.schema.json beside it) holds every buff card: its
tier (blue, purple, gold), its offer (weight, rounds, price, pools), its numbers (a blue's or purple's step, soft limit
and cap; a gold's ranks), the damage bucket it adds to and its effect, one of the effect kinds that the schema's
effect_* definitions list, so the game implements kinds, not entries. Beside them: the icon categories, the gold
themes, the buckets with their caps, the offers' settings and the balance meter's inputs.

Icons: a card names a category, not a picture. Each category is one icon, buff_icons/<category>.png, 16 by 16, its
pixels palette indices (0 clear); each tier is one palette, buff_icons/tier_<tier>.png, a 16 by 16 swatch whose PNG
palette is the tier's 16 colors (color i in the 4 by 4 cell i). The game will load each icon as one 16-color texture
and draw it with the card's tier's palette, so one picture serves the three tiers. The icons' own PNG palettes are
only a preview.

The header gives the game its numbers: the buffs', categories', themes', effect kinds' and tiers' IDs and the settings,
as ENTRALINK_BUFF_* values, and since phase 2 (the offers) the cards' table, ENTRALINK_BUFF_TABLE (each card's tier,
theme, related themes, pools, rounds, weight, price, highest level, type card and its text's messages), which overlay
12's offers read (src/paperwhite2/ov012/paperwhite2_entralink_buff_offers.c). The cards' text is the script text bank
entralink_buffs (text_lines(), res/text/script/entralink_buffs.txt's \\from{entralink.buffs}): each card's title
colored by its tier (a gold's one per rank, with its numeral; a type card's with its type's word) and its descriptions,
wrapped for the description window's two lines.

The checks beyond the schema's: at most CARDS_MAX cards (the save's compendium) and LIST_MAX (the Entree's list);
unique IDs; each card's category, each gold's theme and each purple's related themes exist, one core gold a theme; a
bucket where the effect kind needs one (and none where it doesn't), on the right side;
a gold's ranks and rank lines agree and fit max_rank; a step within its cap; each description fits the description
window's two lines; each category's icon and each tier's palette is a 16 by 16 PNG of 16 colors; every source's tier
odds add up to 100. The balance meter (ceiling(), example_hit(); the editor's buffs.ts is the same arithmetic, the
doc's section 5) warns when the strongest possible hit on the reference passes the damage cap.
"""
import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.data import datajson  # noqa: E402
from tools.data.nitro_2d import read_indexed_png  # noqa: E402

SOURCE = ROOT / "res" / "paperwhite2" / "entralink"
GUARD = "POKEBW2_PAPERWHITE2_ENTRALINK_BUFFS_CONFIG_H"
TIERS = ["blue", "purple", "gold"]
# The tier odds' sources: after a battle (an enemy or enemy-choice room, a challenge, a boss), a gift NPC, a buff room
# and a shop
SOURCES = ["enemy", "challenge", "boss", "gift", "buff_room", "shop"]
# The pools a card can be offered in, bits of EntralinkBuff's pools in this order
POOLS = ["after_battle", "gift", "buff_room", "shop"]
# The cards' text colors by tier, in the field's system and list windows (the font palette: 1 and 2 the black and its
# gray shadow, 5 and 6 blue, 11 and 12 gold, 13 and 14 magenta): {ff00:2} is the palette's blue pair, and a color of
# 256 or more is 256 + letter * 16 + shadow (GFL_TextRndExecColorCmd, src/system/printsys.c); {ff00:0} goes back to
# the window's text color, as the game's messages do after an item's name ({ff00:255}, the renderer's "default", is the
# last color set)
TIER_COLORS = {"blue": "{ff00:2}", "purple": "{ff00:478}", "gold": "{ff00:444}"}
COLOR_RESET = "{ff00:0}"
RANK_NUMERALS = ["I", "II", "III"]
# The script word set's words the cards' text uses (ScriptWork's, 28 of 64 characters): a type card's type, then the
# two words of the list lines' templates (a title and a number)
WORD_TYPE = 20
WORD_TITLE = 21
WORD_NUMBER = 22
# The viewer's multipliers (fixes 9): the words of the buckets' values, from this one (the word set's 23 to 27)
WORD_VALUE = 23
# A type card's text names its type where the catalogue says "the card's type"
CARD_TYPE = "the card's type"
TYPE_WORD = "{0100:%d}" % WORD_TYPE
# The description window (the system window under the list) shows two lines; a line of this many characters fits
DESCRIPTION_WIDTH = 32
# The fixed messages at the start of the text bank entralink_buffs, before the cards' titles and descriptions: an empty
# one, so that no card's is 0; a title alone; a title and a price; a title and a count; an item card's description;
# the viewer's two lines of multipliers (fixes 9), each a title and its buckets' values (words from WORD_VALUE)
_V = ["{0100:%d}" % (WORD_VALUE + i) for i in range(5)]
FIXED_MESSAGES = ["", "{0100:%d}" % WORD_TITLE, "{0100:%d} ({0100:%d})" % (WORD_TITLE, WORD_NUMBER),
                  "{0100:%d} x{0100:%d}" % (WORD_TITLE, WORD_NUMBER), "An item for the run's bag.",
                  "{ff00:2}Damage multipliers{ff00:0}",
                  f"ATK ×{_V[0]} POW ×{_V[1]} STAB ×{_V[2]}\\nMATCH ×{_V[3]} FINAL ×{_V[4]}",
                  "{ff00:2}Other multipliers{ff00:0}",
                  f"COND ×{_V[0]} CRIT ×{_V[1]}\\nDEF ×{_V[2]} GUARD -{_V[3]}% (+ varies)",
                  "{0100:%d} x{0100:%d} ({0100:%d})" % (WORD_TITLE, WORD_NUMBER, WORD_VALUE),
                  "{0100:%d} x{0100:%d} (max)" % (WORD_TITLE, WORD_NUMBER)]
# ... and the hub shop's lines (section 19): a title with the picks bought and the next one's price, and a title at
# its highest
FIXED_NAMES = ["NONE", "TITLE", "PRICE", "COUNT", "ITEM", "DAMAGE_TITLE", "DAMAGE", "OTHER_TITLE", "OTHER",
               "SHOP_BOUGHT", "SHOP_MAX"]
# The types a type card rolls, by their slots (paperwhite2/type_chart.h's TYPE_SLOT_COUNT): TYPE_NORMAL to TYPE_DARK
# and TYPE_FAIRY (decision 9: any of the 18)
CARD_TYPES = 18
# A stack's count is a byte
MAX_STACKS = 255
ICON_SIZE = 16
ICON_COLORS = 16
# The cards the save's buff compendium keeps and the most entries the Entree's Buffs list shows, from the game's header
# (include/constants/entralink.h), as the editor's Buffs page reads them
CARDS_MAX = datajson.constants()["ENTRALINK_RECORDS_CARDS_MAX"]
LIST_MAX = datajson.constants()["ENTREE_LIST_MAX"]
# The effect kinds that add to a bucket, and must name one; every other kind is "not damage" and names none.
# stat_ratio adds to one only for the attacking and defending stats (Speed is outside the buckets)
BUCKET_KINDS = {"damage_ratio", "stab_bonus", "crit_damage"}
ATTACK_STATS = {"attack", "sp_attack", "attacking"}
DEFENSE_STATS = {"defense", "sp_defense", "defending"}
# The band a typical late build's factor should land in, when balance.typical_factor leaves it out (rebalance 2)
DEFAULT_TYPICAL_FACTOR = (15, 20)


def error(where: str, message: str):
    raise datajson.DataError(f"{where}: {message}")


def load(directory: Path = SOURCE) -> dict:
    return datajson.load(directory / "buffs.json", datajson.load_schema(directory / "buffs.schema.json"))


def effect_kinds(directory: Path = SOURCE) -> list[str]:
    """The effect kinds in the schema's order (its effect's anyOf), which the header numbers."""
    schema = datajson.load_schema(directory / "buffs.schema.json")
    return [option["$ref"].removeprefix("#/$defs/effect_") for option in schema["$defs"]["effect"]["anyOf"]]


# ---- The balance meter (the doc's section 5; editor/src/modules/entree/buffs.ts mirrors it) -------------------------

def picked_value(step: int, soft_limit: int | None, cap: int, picks: int) -> int | float:
    """What a blue's or purple's picks add up to: the full step up to the soft limit, half a step after, at most the
    cap (toward zero for a negative step)."""
    full = picks if soft_limit is None else min(picks, soft_limit)
    total = step * full + step / 2 * (picks - full)
    return min(total, cap) if step >= 0 else max(total, cap)


def strongest(entry: dict) -> int:
    """An entry's most: a blue's or purple's cap, a gold's highest rank."""
    return max(entry["ranks"]) if entry["tier"] == "gold" else entry["cap"]


def in_strongest_hit(entry: dict) -> bool:
    """Whether an entry counts toward the strongest hit, which is super effective, with STAB, on a boss: not the
    resisted-only bonuses, the ones exempt from the cap or the STAB for non-STAB moves."""
    effect = entry["effect"]
    return not (effect.get("condition", {}).get("resisted") or effect.get("exempt_from_bucket_cap")
                or effect.get("non_stab"))


def factor(bucket: dict, total: float) -> float:
    """A bucket's factor on the reference hit for the sum of its entries, at most its cap: (vanilla + sum) / vanilla,
    or / 100 for a critical-only bucket (the reference has no critical hit); a reducing one's (100 - sum) / 100."""
    total = min(total, bucket["cap"])
    vanilla = bucket.get("vanilla", 100)
    if bucket.get("reduces"):
        return (100 - total) / 100
    return (vanilla + total) / (100 if bucket.get("critical_only") else vanilla)


def effect_entries(data: dict) -> list[dict]:
    """Every effect of the catalogue as an entry: each card itself (its first effect), then each card's more_effects
    (the condense: merged cards), each as {"id": "<card>.<n>", "card": the card's index, "tier", "effect", "bucket",
    "step", "soft_limit", "cap"}, the game's effect rows past ENTRALINK_BUFF_COUNT."""
    extras = []
    for i, entry in enumerate(data["buffs"]):
        for n, more in enumerate(entry.get("more_effects", []), 2):
            extras.append({"id": f"{entry['id']}.{n}", "card": i, "tier": entry["tier"], **more})
    return list(data["buffs"]) + extras


def bucket_sums(data: dict, values: dict[str, float]) -> dict[str, float]:
    sums = {bucket["id"]: 0.0 for bucket in data["buckets"]}
    for entry in effect_entries(data):
        if entry["id"] in values and entry.get("bucket") in sums:
            sums[entry["bucket"]] += values[entry["id"]]
    return sums


def hit(data: dict, sums: dict[str, float], reference: int) -> dict:
    """The attack-side buckets' product on a reference hit, without and with a critical hit."""
    buckets = [b for b in data["buckets"] if b["side"] == "attack"]
    plain = 1.0
    critical = 1.0
    for bucket in buckets:
        f = factor(bucket, sums[bucket["id"]])
        critical *= f
        if not bucket.get("critical_only"):
            plain *= f
    if not any(b.get("critical_only") for b in buckets):
        critical *= 2  # vanilla's critical hit, when no bucket carries it
    return {"factor": plain, "critical_factor": critical, "hit": reference * plain,
            "critical_hit": reference * critical}


def ceiling(data: dict, reference: int | None = None) -> dict:
    """The strongest possible single hit from the data: every entry at its most, each bucket's sum at its cap."""
    reference = reference or data.get("balance", {}).get("reference_hit", 600)
    values = {e["id"]: strongest(e) for e in effect_entries(data) if in_strongest_hit(e)}
    sums = bucket_sums(data, values)
    return {"sums": sums, **hit(data, sums, reference)}


def typical_band(data: dict) -> tuple[int, int]:
    """The band a typical late build's factor should land in (balance.typical_factor; rebalance 2's x15-20)."""
    low, high = data.get("balance", {}).get("typical_factor", DEFAULT_TYPICAL_FACTOR)
    return low, high


def example_hit(data: dict, reference: int | None = None) -> dict:
    """The balance section's typical build: each pick's value (a gold at its rank), each bucket's sum at its cap."""
    reference = reference or data.get("balance", {}).get("reference_hit", 600)
    entries = {e["id"]: e for e in effect_entries(data)}
    values = {}
    for pick in data.get("balance", {}).get("example", []):
        entry = entries[pick["buff"]]
        if entry["tier"] == "gold":
            values[entry["id"]] = entry["ranks"][min(pick["count"], len(entry["ranks"])) - 1]
        else:
            values[entry["id"]] = picked_value(entry["step"], entry.get("soft_limit"), entry["cap"], pick["count"])
            for n, more in enumerate(entry.get("more_effects", []), 2):
                values[f"{entry['id']}.{n}"] = picked_value(more["step"], more.get("soft_limit"), more["cap"],
                                                           pick["count"])
    values = {k: v for k, v in values.items() if in_strongest_hit(entries[k])}
    sums = bucket_sums(data, values)
    return {"sums": sums, **hit(data, sums, reference)}


# ---- The game's table and text (phase 2) ----------------------------------------------------------------------------

def max_level(entry: dict) -> int:
    """A card's highest level in a run: a gold's ranks; for a blue or purple, the picks that reach its cap (more add
    nothing, so it isn't offered after them), at most MAX_STACKS."""
    if entry["tier"] == "gold":
        return len(entry["ranks"])
    picks = 1
    while picks < MAX_STACKS and picked_value(entry["step"], entry.get("soft_limit"), entry["cap"], picks) != \
            entry["cap"]:
        picks += 1
    return picks


def shown_length(text: str) -> int:
    """A line's length as the game shows it, a type card's type counted as its longest name's, Electric."""
    return len(text.replace(TYPE_WORD, "Electric"))


def wrap(text: str, width: int = DESCRIPTION_WIDTH) -> str:
    """A description in lines of at most width characters, broken at spaces (the editor's descriptionLines() is the
    same)."""
    lines = []
    for word in text.split(" "):
        if lines and shown_length(lines[-1] + " " + word) <= width:
            lines[-1] += " " + word
        else:
            lines.append(word)
    return "\\n".join(lines)


def card_text(entry: dict, text: str) -> str:
    return text.replace(CARD_TYPE, f"the {TYPE_WORD} type") if entry.get("type_card") else text


def messages(data: dict) -> tuple[list[str], list[int], list[int]]:
    """The text bank entralink_buffs: FIXED_MESSAGES, then each card's titles (a gold's one per rank, with its
    numeral; a type card's with its type), then each card's descriptions (a gold's one per rank), wrapped for the
    description window. Returns the lines and each card's first title and first description."""
    lines = list(FIXED_MESSAGES)
    titles = []
    for entry in data["buffs"]:
        titles.append(len(lines))
        color = TIER_COLORS[entry["tier"]]
        if entry["tier"] == "gold":
            lines += [f"{color}{entry['name']} {RANK_NUMERALS[r]}{COLOR_RESET}" for r in range(len(entry["ranks"]))]
        elif entry.get("type_card"):
            lines.append(f"{color}{entry['name']} ({TYPE_WORD}){COLOR_RESET}")
        else:
            lines.append(f"{color}{entry['name']}{COLOR_RESET}")
    descriptions = []
    for entry in data["buffs"]:
        descriptions.append(len(lines))
        texts = entry["description"] if isinstance(entry["description"], list) else [entry["description"]]
        lines += [wrap(card_text(entry, text)) for text in texts]
    return lines, titles, descriptions


def text_lines(directory: Path = SOURCE) -> list[str]:
    """The text bank entralink_buffs (res/text/script/entralink_buffs.txt's \\from{entralink.buffs})."""
    return messages(load(directory))[0]


def card_key(card_id: str) -> int:
    """A card's key in the save (the hub shop's bought picks, section 19): its ID's 32-bit FNV-1a hash folded to 16
    bits, never 0, so that bought picks stay with their card whatever the catalogue's order."""
    value = 0x811C9DC5
    for byte in card_id.encode():
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return ((value >> 16) ^ (value & 0xFFFF)) or 1


def table(data: dict) -> list[str]:
    """ENTRALINK_BUFF_TABLE, EntralinkBuff's initializer (include/paperwhite2/entralink_buffs.h)."""
    _, titles, descriptions = messages(data)
    themes = {t["id"]: i for i, t in enumerate(data["themes"])}
    type_cards = [e["id"] for e in data["buffs"] if e.get("type_card")]
    rows = []
    for i, entry in enumerate(data["buffs"]):
        tier = entry["tier"]
        price = entry.get("price", data["settings"]["prices"][tier])
        related = sum(1 << themes[t] for t in entry.get("related", []))
        pools = sum(1 << POOLS.index(p) for p in entry["pools"])
        rounds = sum(1 << (r - 1) for r in entry.get("rounds", []))
        theme = f"ENTRALINK_BUFF_THEME_{macro(entry['theme'])}" if tier == "gold" else "ENTRALINK_BUFF_THEME_NONE"
        type_card = type_cards.index(entry["id"]) if entry["id"] in type_cards else "ENTRALINK_BUFF_TYPE_CARD_NONE"
        rows.append(f"    {{ {titles[i]}, {descriptions[i]}, {price}, {card_key(entry['id']):#06x}, {related:#x}, "
                    f"ENTRALINK_BUFF_TIER_{macro(tier)}, "
                    f"{theme}, {max_level(entry)}, {pools:#x}, {rounds:#x}, {entry['weight']}, {type_card} }}, "
                    f"/* {entry['id']} */")
    return rows


# ---- The battle's tables (phase 3) ----------------------------------------------------------------------------------

# The enumerations of the effects' parameters, numbered in the schema's order: (the header's prefix, the definition and
# its property, whether the enum is of an array's items)
EFFECT_ENUMS = [
    ("STAT", "effect_stat_ratio", "stat", False),
    ("STATUS", "condition", "defender_status", True),
    ("SCALE", "effect_damage_ratio", "scale", False),
    ("WEATHER", "condition", "weather", True),
    ("MOVE_CATEGORY", "condition", "category", False),
    ("RESIDUAL", "effect_residual_ratio", "source", False),
    ("FRACTION", "effect_residual_fraction", "source", False),
    ("HEAL", "effect_heal_ratio", "source", False),
    ("ROLL", "effect_status_roll", "roll", False),
    ("WEATHER_MODE", "effect_weather_turns", "mode", False),
    ("DURATION", "effect_status_duration", "target", False),
]
# The condition's fields that hold a value beside their test bit
CONDITION_VALUES = {"defender_status", "attacker_status", "move_type", "category", "attacker_hp_below",
                    "power_at_most", "weather", "first_turns"}
# The effects' flags, bits of EntralinkBuffEffect's flags
EFFECT_FLAGS = ["exempt_from_bucket_cap", "ignore_burn_drop", "team_immune", "non_stab", "overrides_immunity",
                "replaces_freeze", "at_least_move_chance", "foes_moves"]
# The effects' "from this rank on" parameter, EntralinkBuffEffect's rankParam
RANK_PARAMS = ["halves_recoil_at_rank", "ignores_immunity_at_rank", "spreads_at_rank"]


def effect_enums(directory: Path = SOURCE) -> dict[str, list[str]]:
    """Each parameter enumeration's names, from the schema."""
    defs = datajson.load_schema(directory / "buffs.schema.json")["$defs"]
    enums = {}
    for prefix, definition, field, items in EFFECT_ENUMS:
        prop = defs[definition]["properties"][field]
        enums[prefix] = (prop["items"] if items else prop)["enum"]
    return enums


def condition_tests(directory: Path = SOURCE) -> list[str]:
    """The condition's tests in the schema's order (any is the list of alternatives, not a test)."""
    defs = datajson.load_schema(directory / "buffs.schema.json")["$defs"]
    return [name for name in defs["condition"]["properties"] if name != "any"]


# The custom handlers the game implements (src/paperwhite2/ov167/paperwhite2_entralink_battle.c), numbered in this
# order whatever the catalogue holds, so the game's code always finds its ENTRALINK_BUFF_HANDLER_* names
GAME_HANDLERS = ["block_stat_drops", "extra_stage_chance", "magnetised", "sandman", "corrosion", "contagion",
                 "permafrost", "confusion_self_hit_power", "forecast", "baton", "first_strike", "quick_draw", "focus",
                 "follow_through", "shattering_blow", "overheal_damage", "protect_thorns"]


def custom_handlers(data: dict) -> list[str]:
    """The custom effects' handlers: the game's (GAME_HANDLERS), then any other the catalogue names, in the order it
    first names them (a handler the game doesn't have yet does nothing in battle)."""
    names = list(GAME_HANDLERS)
    for entry in effect_entries(data):
        handler = entry["effect"].get("handler")
        if handler is not None and handler not in names:
            names.append(handler)
    return names


def bits(names, enum: list[str]) -> int:
    return sum(1 << enum.index(n) for n in names)


def effects_table(data: dict, directory: Path = SOURCE) -> list[str]:
    """ENTRALINK_BUFF_EFFECTS, EntralinkBuffEffect's initializer (paperwhite2/entralink_buffs.h): each card's kind,
    bucket, condition (the tests that must all hold, the tests of which one must hold, and their values), scale,
    parameter, flags, rank parameter, statuses, stats a rank, HP cost and first turns; the cards' rows, then their
    more_effects' (effect_entries)."""
    enums = effect_enums(directory)
    tests = condition_tests(directory)
    handlers = custom_handlers(data)
    kinds = effect_kinds(directory)
    buckets = [b["id"] for b in data["buckets"]]
    rows = []
    for entry in effect_entries(data):
        where = f"buffs.{entry['id']}"
        effect = entry["effect"]
        kind = effect["kind"]
        values = {"move_type": "TYPE_NULL", "defender_status": 0, "attacker_status": 0, "category": 0,
                  "attacker_hp_below": 0, "power_at_most": 0, "weather": 0, "first_turns": 0}

        def take(condition: dict, alternatives: bool) -> int:
            mask = 0
            for name, value in condition.items():
                if name == "any":
                    continue
                mask |= 1 << tests.index(name)
                if name not in CONDITION_VALUES:
                    continue
                if name in ("defender_status", "attacker_status"):
                    value = bits(value, enums["STATUS"])
                elif name == "weather":
                    value = bits(value, enums["WEATHER"])
                elif name == "category":
                    value = enums["MOVE_CATEGORY"].index(value)
                elif name == "move_type":
                    value = value
                old = values[name]
                if old not in (0, "TYPE_NULL") and old != value:
                    error(where, f"its condition gives {name} two values; the game keeps one")
                values[name] = value
            if alternatives and bin(mask).count("1") != len([n for n in condition if n != "any"]):
                error(where, "a condition of any is one test")
            return mask

        condition = effect.get("condition", {})
        all_mask = take(condition, False)
        any_mask = 0
        for alternative in condition.get("any", []):
            if len(alternative) != 1 or "any" in alternative:
                error(where, "each condition of any is one test (the game ORs single tests)")
            any_mask |= take(alternative, True)
        param = 0
        if kind == "stat_ratio":
            param = enums["STAT"].index(effect["stat"])
        elif kind == "residual_ratio":
            param = enums["RESIDUAL"].index(effect["source"])
        elif kind == "residual_fraction":
            param = enums["FRACTION"].index(effect["source"])
        elif kind == "heal_ratio":
            param = enums["HEAL"].index(effect["source"])
        elif kind == "status_chance_on_hit":
            param = enums["STATUS"].index(effect["status"])
        elif kind == "status_roll":
            param = enums["ROLL"].index(effect["roll"])
        elif kind == "weather_turns":
            param = enums["WEATHER_MODE"].index(effect["mode"])
        elif kind == "status_duration":
            param = enums["DURATION"].index(effect["target"])
        elif kind == "custom":
            param = f"ENTRALINK_BUFF_HANDLER_{macro(effect['handler'])}"
        statuses = bits(effect.get("statuses", []) + effect.get("immune_to", []), enums["STATUS"])
        flags = sum(1 << i for i, f in enumerate(EFFECT_FLAGS) if effect.get(f))
        rank_param = max([effect.get(p, 0) for p in RANK_PARAMS])
        stats = [bits(s, enums["STAT"]) for s in effect.get("stats_by_rank", [])]
        stats = (stats + [stats[-1] if stats else 0] * 3)[:3]
        scale = enums["SCALE"].index(effect["scale"]) + 1 if "scale" in effect else 0
        bucket = f"ENTRALINK_BUFF_BUCKET_{macro(entry['bucket'])}" if entry.get("bucket") in buckets \
            else "ENTRALINK_BUFF_NONE"
        ability = effect.get("ability", "ABILITY_NONE")
        rows.append(f"    {{ {all_mask:#x}, {any_mask:#x}, {ability}, ENTRALINK_BUFF_KIND_{macro(kind)}, {bucket}, "
                    f"{values['defender_status']:#x}, {values['attacker_status']:#x}, {values['move_type']}, "
                    f"{values['category']}, {values['attacker_hp_below']}, {values['power_at_most']}, "
                    f"{values['weather']:#x}, {scale}, {param}, {flags:#x}, {rank_param}, {statuses:#x}, "
                    f"{{ {stats[0]:#x}, {stats[1]:#x}, {stats[2]:#x} }}, {effect.get('hp_cost', 0)}, {values['first_turns']} }}, "
                    f"/* {entry['id']} */")
        assert kinds.index(kind) >= 0
    return rows


def values_table(data: dict) -> list[str]:
    """ENTRALINK_BUFF_VALUES, EntralinkBuffValue's initializer: a blue's or purple's step, soft limit (0 for none) and
    cap, or a gold's value at each rank (its last repeated); whether it is a gold, and its effect's kind (for the run's
    own effects outside the battle, Vigor's); the cards' rows, then their more_effects' (effect_entries)."""
    rows = []
    for entry in effect_entries(data):
        if entry["tier"] == "gold":
            ranks = entry["ranks"]
            numbers = (ranks + [ranks[-1]] * 3)[:3]
        else:
            numbers = [entry["step"], entry.get("soft_limit", 0), entry["cap"]]
        kind = f"ENTRALINK_BUFF_KIND_{macro(entry['effect']['kind'])}"
        rows.append(f"    {{ {{ {numbers[0]}, {numbers[1]}, {numbers[2]} }}, {int(entry['tier'] == 'gold')}, {kind} }}, "
                    f"/* {entry['id']} */")
    return rows


def weather_choice_cards(data: dict) -> list[int]:
    """The IDs of the cards whose effect is the forecast handler: taking one asks for the weather it starts battles in
    (an empty list gives the game a placeholder 0xff)."""
    cards = [i for i, b in enumerate(data["buffs"]) if b["effect"].get("handler") == "forecast"]
    return cards or [0xff]


DEFAULT_BAR_COLORS = ["#3890f8", "#b060f0", "#f89830", "#30d0e8", "#f050b0", "#f0d820", "#6868f8", "#20b8a0",
                      "#f0f0f0"]
# A bar's dark rows (its top and bottom) are its colour at this share, as vanilla's green bar's are
BAR_DARK_SHARE = 0.55


def bar_colors(settings: dict) -> list[tuple[int, int]]:
    """The health bars' colours from bar 2 up as RGB555 (light, dark)."""
    out = []
    for text in settings.get("bar_colors", DEFAULT_BAR_COLORS):
        rgb = [int(text[i:i + 2], 16) for i in (1, 3, 5)]
        light = rgb[0] >> 3 | (rgb[1] >> 3) << 5 | (rgb[2] >> 3) << 10
        dark = [int(c * BAR_DARK_SHARE) >> 3 for c in rgb]
        out.append((light, dark[0] | dark[1] << 5 | dark[2] << 10))
    return out


def max_hp_limit(data: dict) -> int:
    """The highest max HP the max_hp kind's cards allow (the smallest of their limits; 999 without one): the game's
    gauge shows three digits."""
    limits = [b["effect"].get("limit", 999) for b in data["buffs"] if b["effect"]["kind"] == "max_hp"]
    return min(limits) if limits else 999


# The damage numbers (phase 6, settings' damage_numbers): what a setting left out is, and the battles they show in
DAMAGE_NUMBER_BATTLES = ["off", "run", "all"]
DAMAGE_NUMBER_SHINES = ["off", "critical", "always"]
DEFAULT_DAMAGE_NUMBERS = {
    "battles": "run",
    # The digits' outline (palette entry 1, every tier's) and each tier's entries 2-5: the dark shadow, the light
    # shadow, the main colour and the shine (tools/paperwhite2/damage_digits.py makes a palette of each tier)
    "outline": "#151515",
    "tiers": [{"from": 0, "colors": ["#777777", "#b9b9b9", "#efefef", "#ffffff"]},
              {"from": 1000, "colors": ["#1c3c94", "#3878e0", "#70b8ff", "#d0ecff"]},
              {"from": 5000, "colors": ["#4c1c88", "#8840d8", "#c084ff", "#f0d8ff"]},
              {"from": 10000, "colors": ["#8c4c00", "#d09000", "#ffd030", "#fff6b8"]},
              {"from": 40000, "colors": ["#780c0c", "#d02418", "#ff5844", "#ffd0c4"]}],
    # Pixels each digit's glyph overlaps the one before (the digits are spaced by their glyphs' widths in the sheet),
    # and the gap before the thousands
    "overlap": 2,
    "group_space": 4,
    "start_scale": 300,
    "start_alpha": 8,
    "shrink_frames": 5,
    "hold_frames": 30,
    "fade_frames": 12,
    "rise": 10,
    "height": 48,
    "shine": "critical",
    "shine_frame_time": 2,
    "shine_delay": 2,
    "hp_numbers": True,
}


def damage_numbers(settings: dict) -> dict:
    """settings' damage_numbers with the defaults of what it leaves out."""
    return {**DEFAULT_DAMAGE_NUMBERS, **settings.get("damage_numbers", {})}


def damage_number_lines(settings: dict) -> list[str]:
    numbers = damage_numbers(settings)
    tiers = numbers["tiers"]
    return [
        "// The damage numbers (phase 6): the battles they show in (0 none, 1 the run's, 2 all but link battles), the",
        "// tiers' thresholds (each tier's palette is in the digits' member, damage_digits.py), the pixels each",
        "// digit's glyph overlaps the one before and the thousands' gap, the pop-up's start (scale in percent,",
        "// alpha of 31) and its frames, its rise while it fades and its height over the Pokémon's feet in pixels, the shine (0 none, 1 critical hits",
        "// and capped ones, 2 every hit), its frames' length and its delay from one digit to the next, and whether",
        "// a foe's gauge shows its HP in the run's battles",
        f"#define ENTRALINK_DAMAGE_NUMBERS_BATTLES {DAMAGE_NUMBER_BATTLES.index(numbers['battles'])}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_TIER_COUNT {len(tiers)}",
        "#define ENTRALINK_DAMAGE_NUMBERS_TIER_FROM { " + ", ".join(str(t["from"]) for t in tiers) + " }",
        f"#define ENTRALINK_DAMAGE_NUMBERS_OVERLAP {numbers['overlap']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_GROUP_SPACE {numbers['group_space']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_START_SCALE {numbers['start_scale']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_START_ALPHA {numbers['start_alpha']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_SHRINK_FRAMES {numbers['shrink_frames']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_HOLD_FRAMES {numbers['hold_frames']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_FADE_FRAMES {numbers['fade_frames']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_RISE {numbers['rise']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_HEIGHT {numbers['height']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_SHINE {DAMAGE_NUMBER_SHINES.index(numbers['shine'])}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_SHINE_FRAME_TIME {numbers['shine_frame_time']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_SHINE_DELAY {numbers['shine_delay']}",
        f"#define ENTRALINK_DAMAGE_NUMBERS_HP_NUMBERS {int(numbers['hp_numbers'])}",
    ]


def effect_lines(data: dict, directory: Path = SOURCE) -> list[str]:
    enums = effect_enums(directory)
    lines = ["// The effects' parameters (phase 3, buffs.schema.json's enums in their order): stats, statuses (bits),",
             "// scales (from 1; 0 for none), weathers (bits), move categories, residual sources, fractions' sources,",
             "// heals' sources, rolls, weather modes, durations' targets"]
    for prefix, _, _, _ in EFFECT_ENUMS:
        lines += [f"#define ENTRALINK_BUFF_{prefix}_{macro(name)} {i + (prefix == 'SCALE')}"
                  for i, name in enumerate(enums[prefix])]
    lines += ["// The condition's tests, bits of EntralinkBuffEffect's condition and anyCondition"]
    lines += [f"#define ENTRALINK_BUFF_COND_{macro(name)} (1 << {i})" for i, name in enumerate(condition_tests(directory))]
    lines += ["// The effects' flags", *[f"#define ENTRALINK_BUFF_FLAG_{macro(f)} (1 << {i})"
                                       for i, f in enumerate(EFFECT_FLAGS)]]
    lines += ["// The custom effects' handlers", *[f"#define ENTRALINK_BUFF_HANDLER_{macro(h)} {i}"
                                                for i, h in enumerate(custom_handlers(data))]]
    lines += ["// Each card's effect (EntralinkBuffEffect, paperwhite2/entralink_buffs.h): condition, any condition,",
              "// ability, kind, bucket, defender's and attacker's statuses, move type, category, HP below, power at",
              "// most, weathers, scale, parameter, flags, rank parameter, statuses, stats a rank, HP cost, first turns;",
              "// the cards' rows, then the rows of their further effects (more_effects, from ENTRALINK_BUFF_COUNT)",
              "#define ENTRALINK_BUFF_EFFECTS { \\", *[row + " \\" for row in effects_table(data, directory)], "}",
              "// Each card's numbers (EntralinkBuffValue): step, soft limit and cap, or the ranks; whether a gold; its",
              "// effect's kind",
              "#define ENTRALINK_BUFF_VALUES { \\", *[row + " \\" for row in values_table(data)], "}"]
    cards = stat_cards(data)
    lines += ["// Rebalance 2: the cards that raise a stat whatever the hit (stat_ratio with no condition or scale), which",
              "// the summary shows on the run's copies: card, ENTRALINK_BUFF_STAT_*, bucket (ENTRALINK_BUFF_NONE for none)",
              f"#define ENTRALINK_BUFF_STAT_CARD_COUNT {max(1, len(cards))}",
              "#define ENTRALINK_BUFF_STAT_CARDS { " + (", ".join(
                  f"{{ ENTRALINK_BUFF_{macro(e['id'])}, ENTRALINK_BUFF_STAT_{macro(e['effect']['stat'])}, "
                  + (f"ENTRALINK_BUFF_BUCKET_{macro(e['bucket'])}" if e.get("bucket") else "ENTRALINK_BUFF_NONE")
                  + " }" for e in cards) or "{ ENTRALINK_BUFF_NONE, 0, ENTRALINK_BUFF_NONE }") + " }"]
    held = bucket_cards(data)
    lines += ["// Fixes 9: the cards that add to a damage bucket, for the viewer's multipliers: card, bucket, whether its",
              "// value holds on every hit of the bucket (no condition or scale)",
              f"#define ENTRALINK_BUFF_BUCKET_CARD_COUNT {max(1, len(held))}",
              "#define ENTRALINK_BUFF_BUCKET_CARDS { " + (", ".join(
                  f"{{ ENTRALINK_BUFF_{macro(e['id'])}, ENTRALINK_BUFF_BUCKET_{macro(e['bucket'])}, "
                  f"{int(is_plain(e))} }}" for e in held) or "{ ENTRALINK_BUFF_NONE, 0, 0 }") + " }"]
    return lines


def is_plain(entry: dict) -> bool:
    """Whether a bucket card's value holds on every hit of its bucket (the viewer's plain part, fixes 9): no condition,
    no scale, not Coverage's non-STAB bonus nor a cap-exempt one, and a stat card's stat both attacking or defending
    stats."""
    effect = entry["effect"]
    if effect.get("condition") or effect.get("scale") or effect.get("non_stab") or effect.get("exempt_from_bucket_cap"):
        return False
    return effect["kind"] != "stat_ratio" or effect["stat"] in ("attacking", "defending")


def bucket_cards(data: dict) -> list[dict]:
    """The cards that add to a damage bucket (the viewer's multipliers)."""
    buckets = [b["id"] for b in data["buckets"]]
    return [e for e in data["buffs"] if e.get("bucket") in buckets]


def stat_cards(data: dict) -> list[dict]:
    """The cards that raise a stat on every hit: stat_ratio effects with no condition and no scale (the blues Offense,
    Bulwark and Speed today)."""
    return [e for e in data["buffs"] if e["effect"]["kind"] == "stat_ratio" and not e["effect"].get("condition")
            and not e["effect"].get("scale")]


# ---- The checks -----------------------------------------------------------------------------------------------------

def check_icon(directory: Path, name: str, where: str):
    """A category's icon or a tier's palette: a 16 by 16 indexed PNG of at most 16 colors."""
    path = directory / "buff_icons" / name
    if not path.is_file():
        error(where, f"buff_icons/{name} doesn't exist")
    width, height, pixels, _ = read_indexed_png(path)
    if (width, height) != (ICON_SIZE, ICON_SIZE) or (pixels and max(pixels) >= ICON_COLORS):
        error(where, f"buff_icons/{name} isn't a {ICON_SIZE} by {ICON_SIZE} picture of {ICON_COLORS} colors")


def tier_palette(directory: Path, tier: str) -> list[tuple[int, int, int]]:
    """A tier's 16 colors, the palette of buff_icons/tier_<tier>.png, which the game draws every icon of the tier in."""
    _, _, _, colors = read_indexed_png(directory / "buff_icons" / f"tier_{tier}.png")
    return (list(colors) + [(0, 0, 0)] * ICON_COLORS)[:ICON_COLORS]


def check_bucket(where: str, effect: dict, bucket: str | None, buckets: dict, warnings: list[str]):
    """An effect's bucket: named where its kind adds to one, of the stat's side."""
    kind = effect["kind"]
    needs = kind in BUCKET_KINDS or (kind == "stat_ratio" and effect["stat"] != "speed")
    if bucket is not None and bucket not in buckets:
        error(where, f"its bucket {bucket!r} isn't one of buckets'")
    if needs and bucket is None:
        error(where, f"a {kind} effect adds to a bucket: name it")
    if not needs and bucket is not None:
        error(where, f"a {kind} effect isn't damage: it names no bucket")
    if kind == "stat_ratio" and bucket is not None:
        side = "attack" if effect["stat"] in ATTACK_STATS else "defense"
        if buckets[bucket]["side"] != side:
            error(where, f"the {effect['stat']} stat goes in a bucket of the {side} side")
    if kind == "stab_bonus" and bucket is not None and buckets[bucket].get("vanilla", 100) == 100:
        warnings.append(f"{where}: a stab_bonus in {bucket}, a bucket with no vanilla factor")


def problems(data: dict, directory: Path = SOURCE) -> list[str]:
    """Raises on the first error; returns the warnings."""
    warnings = []
    settings = data["settings"]
    for source in SOURCES:
        odds = settings["tier_odds"][source]
        if sum(odds[t] for t in TIERS) != 100:
            error(f"settings.tier_odds.{source}", "the tiers' percents don't add up to 100")
    # Every card has an entry of the save's compendium and of the Entree's Buffs list
    for limit, what in ((CARDS_MAX, "the save's buff compendium keeps"), (LIST_MAX, "the Entree's Buffs list shows")):
        if len(data["buffs"]) > limit:
            error("buffs", f"{len(data['buffs'])} cards, more than the {limit} {what}")
    keys = {}
    for entry in data["buffs"]:
        key = card_key(entry["id"])
        if key in keys and keys[key] != entry["id"]:
            error(f"buffs.{entry['id']}", f"its save key ({key:#06x}) is {keys[key]}'s too: rename one of the IDs")
        keys[key] = entry["id"]
    buckets = {}
    for bucket in data["buckets"]:
        if bucket["id"] in buckets:
            error(f"buckets.{bucket['id']}", "a bucket ID is used twice")
        if bucket.get("reduces") and bucket["cap"] > 99:
            error(f"buckets.{bucket['id']}", "a reducing bucket's cap must stay under 100 (never immunity)")
        buckets[bucket["id"]] = bucket
    themes = {}
    for theme in data["themes"]:
        if theme["id"] in themes:
            error(f"themes.{theme['id']}", "a theme ID is used twice")
        themes[theme["id"]] = theme
    categories = set()
    for category in data["categories"]:
        if category["id"] in categories:
            error(f"categories.{category['id']}", "a category ID is used twice")
        categories.add(category["id"])
        check_icon(directory, f"{category['id']}.png", f"categories.{category['id']}")
    for tier in TIERS:
        check_icon(directory, f"tier_{tier}.png", f"the {tier} tier's palette")
    ids = set()
    cores = {}
    for entry in data["buffs"]:
        where = f"buffs.{entry['id']}"
        if entry["id"] in ids:
            error(where, "a buff ID is used twice")
        ids.add(entry["id"])
        effect = entry["effect"]
        kind = effect["kind"]
        if entry["category"] not in categories:
            error(where, f"its category {entry['category']!r} isn't one of categories'")
        if entry["tier"] == "gold":
            if entry["theme"] not in themes:
                error(where, f"its theme {entry['theme']!r} isn't one of themes'")
            if len(entry["ranks"]) > settings["max_rank"]:
                error(where, f"{len(entry['ranks'])} ranks, past max_rank {settings['max_rank']}")
            if len(entry["description"]) != len(entry["ranks"]):
                error(where, "its description has a line per rank: as many lines as ranks")
            if entry.get("core"):
                if entry["theme"] in cores:
                    error(where, f"the theme {entry['theme']} already has a core gold, {cores[entry['theme']]}")
                cores[entry["theme"]] = entry["id"]
        else:
            if (entry["step"] < 0) != (entry["cap"] < 0) or abs(entry["step"]) > abs(entry["cap"]):
                error(where, "the step must be within the cap, of the same sign")
            for theme in entry.get("related", []):
                if theme not in themes:
                    error(where, f"related theme {theme!r} isn't one of themes'")
            if entry["tier"] == "blue" and ("related" in entry or "type_card" in entry):
                error(where, "related and type_card are for purples")
        check_bucket(where, effect, entry.get("bucket"), buckets, warnings)
        if entry.get("more_effects") and entry["tier"] == "gold":
            error(where, "more_effects are for blues and purples")
        for n, more in enumerate(entry.get("more_effects", []), 2):
            if (more["step"] < 0) != (more["cap"] < 0) or abs(more["step"]) > abs(more["cap"]):
                error(f"{where}.{n}", "the step must be within the cap, of the same sign")
            check_bucket(f"{where}.{n}", more["effect"], more.get("bucket"), buckets, warnings)
        for text in entry["description"] if isinstance(entry["description"], list) else [entry["description"]]:
            if wrap(card_text(entry, text)).count("\\n") > 1:
                error(where, f"{text!r} takes more than the description window's two lines of about "
                             f"{DESCRIPTION_WIDTH} characters")
        if kind == "stat_stage_on_entry" and entry["tier"] == "gold" and \
                len(effect["stats_by_rank"]) != len(entry["ranks"]):
            error(where, "stats_by_rank has a list per rank")
    for theme in themes:
        if theme not in cores:
            warnings.append(f"themes.{theme}: no core gold")
    entries = {e["id"]: e for e in data["buffs"]}
    for pick in data.get("balance", {}).get("example", []):
        if pick["buff"] not in entries:
            error("balance.example", f"{pick['buff']!r} isn't a buff's ID")
        if entries[pick["buff"]]["tier"] == "gold" and pick["count"] > len(entries[pick["buff"]]["ranks"]):
            error("balance.example", f"{pick['buff']} has {len(entries[pick['buff']]['ranks'])} ranks")
    thresholds = [tier["from"] for tier in damage_numbers(settings)["tiers"]]
    if thresholds[0] != 0 or thresholds != sorted(set(thresholds)):
        error("settings.damage_numbers.tiers", "the tiers' thresholds must start at 0 and rise")
    # Rebalance 2: an extreme build past the clamp is fine (decision 3); a typical one there, or outside its band, isn't
    typical = example_hit(data)
    if data.get("balance", {}).get("example") and typical["hit"] > settings["damage_cap"]:
        warnings.append(f"balance: the example build's hit on the reference ({typical['hit']:,.0f}) passes the damage "
                        f"cap ({settings['damage_cap']:,}): a typical build shouldn't reach it")
    low, high = typical_band(data)
    if data.get("balance", {}).get("example") and not low <= typical["factor"] <= high:
        warnings.append(f"balance: the example build's factor x{typical['factor']:.1f} is outside the typical band "
                        f"x{low}-{high}")
    return warnings


# ---- The team's themes (rebalance 2, decision 6) ---------------------------------------------------------------------

def team_tags(data: dict) -> dict[str, list[int]]:
    """The themes' team tags as the game reads them: every theme's moves and abilities (numbers) in one list each,
    with each theme's start in it (and the end), and a bit for each theme whose own-type damaging moves count."""
    constants = datajson.constants()
    out = {"moves": [], "move_starts": [], "abilities": [], "ability_starts": [], "stab": 0}
    for i, theme in enumerate(data["themes"]):
        tags = theme.get("team_tags", {})
        out["move_starts"].append(len(out["moves"]))
        out["ability_starts"].append(len(out["abilities"]))
        out["moves"].extend(constants[m] for m in tags.get("moves", []))
        out["abilities"].extend(constants[a] for a in tags.get("abilities", []))
        if tags.get("stab_moves"):
            out["stab"] |= 1 << i
    out["move_starts"].append(len(out["moves"]))
    out["ability_starts"].append(len(out["abilities"]))
    return out


def team_tag_lines(data: dict) -> list[str]:
    settings = data["settings"]
    tags = team_tags(data)

    def array(values: list[int]) -> str:
        return "{ " + (", ".join(str(v) for v in values) or "0") + " }"

    return [
        "// Team-aware offers (rebalance 2): the percent a theme's golds and related purples weigh more for each",
        "// Pokémon of the team that plays it, at most the max; the themes' tags, each theme's moves (abilities) from its",
        "// start to the next theme's, and the themes whose own-type damaging moves count",
        f"#define ENTRALINK_BUFF_TEAM_THEME_WEIGHT {settings.get('team_theme_weight', 0)}",
        f"#define ENTRALINK_BUFF_TEAM_THEME_MAX {settings.get('team_theme_max', 100)}",
        f"#define ENTRALINK_BUFF_TEAM_MOVE_COUNT {max(1, len(tags['moves']))}",
        f"#define ENTRALINK_BUFF_TEAM_ABILITY_COUNT {max(1, len(tags['abilities']))}",
        f"#define ENTRALINK_BUFF_TEAM_MOVES {array(tags['moves'])}",
        f"#define ENTRALINK_BUFF_TEAM_MOVE_STARTS {array(tags['move_starts'])}",
        f"#define ENTRALINK_BUFF_TEAM_ABILITIES {array(tags['abilities'])}",
        f"#define ENTRALINK_BUFF_TEAM_ABILITY_STARTS {array(tags['ability_starts'])}",
        f"#define ENTRALINK_BUFF_TEAM_STAB_THEMES 0x{tags['stab']:x}",
    ]


# ---- The header -----------------------------------------------------------------------------------------------------

def macro(name: str) -> str:
    return name.upper()


def header(data: dict, kinds: list[str], directory: Path = SOURCE) -> str:
    settings = data["settings"]
    type_cards = [e["id"] for e in data["buffs"] if e.get("type_card")]
    lines = [
        "// Generated by tools/paperwhite2/entralink_buffs.py from res/paperwhite2/entralink/buffs.json; don't edit.",
        f"#ifndef {GUARD}", f"#define {GUARD}", "",
        f"#define ENTRALINK_BUFF_COUNT {len(data['buffs'])}",
        f"#define ENTRALINK_BUFF_THEME_COUNT {len(data['themes'])}",
        f"#define ENTRALINK_BUFF_KIND_COUNT {len(kinds)}",
        f"#define ENTRALINK_BUFF_BUCKET_COUNT {len(data['buckets'])}",
        "// The condense: every effect row (the cards', then their more_effects'), and each further effect's card",
        f"#define ENTRALINK_BUFF_EFFECT_COUNT {len(effect_entries(data))}",
        f"#define ENTRALINK_BUFF_EXTRA_COUNT {len(effect_entries(data)) - len(data['buffs'])}",
        "#define ENTRALINK_BUFF_EXTRA_CARDS { " + (", ".join(
            str(e["card"]) for e in effect_entries(data)[len(data["buffs"]):]) or "ENTRALINK_BUFF_NONE") + " }", "",
        "// Tiers",
        *[f"#define ENTRALINK_BUFF_TIER_{macro(t)} {i}" for i, t in enumerate(TIERS)], "",
        "// Effect kinds (buffs.schema.json's effect_* definitions)",
        *[f"#define ENTRALINK_BUFF_KIND_{macro(k)} {i}" for i, k in enumerate(kinds)], "",
        "// Damage buckets, with their caps in hundredths",
        *[f"#define ENTRALINK_BUFF_BUCKET_{macro(b['id'])} {i}" for i, b in enumerate(data["buckets"])],
        *[f"#define ENTRALINK_BUFF_BUCKET_{macro(b['id'])}_CAP {b['cap']}" for b in data["buckets"]],
        "// Each bucket's cap and the vanilla factor its sum adds to (hundredths), in the buckets' order (phase 3)",
        "#define ENTRALINK_BUFF_BUCKET_CAPS { " + ", ".join(str(b["cap"]) for b in data["buckets"]) + " }",
        "#define ENTRALINK_BUFF_BUCKET_VANILLAS { " + ", ".join(str(b.get("vanilla", 100)) for b in data["buckets"])
        + " }", "",
        "// Icon categories (buff_icons/<category>.png, drawn in buff_icons/tier_<tier>.png's palette)",
        f"#define ENTRALINK_BUFF_CATEGORY_COUNT {len(data['categories'])}",
        *[f"#define ENTRALINK_BUFF_CATEGORY_{macro(c['id'])} {i}" for i, c in enumerate(data["categories"])], "",
        "// Gold themes",
        *[f"#define ENTRALINK_BUFF_THEME_{macro(t['id'])} {i}" for i, t in enumerate(data["themes"])], "",
        "// Buffs",
        *[f"#define ENTRALINK_BUFF_{macro(e['id'])} {i}" for i, e in enumerate(data["buffs"])], "",
        "// Settings",
        f"#define ENTRALINK_BUFF_OFFERS {settings['offers']}",
        *[f"#define ENTRALINK_BUFF_ODDS_{macro(s)}_{macro(t)} {settings['tier_odds'][s][t]}"
          for s in SOURCES for t in TIERS],
        f"#define ENTRALINK_BUFF_BOSS_GUARANTEED_GOLD {int(settings['boss_guaranteed_gold'])}",
        f"#define ENTRALINK_BUFF_SHOP_GOLD_WEIGHT {settings.get('shop_gold_weight', 100)}",
        f"#define ENTRALINK_BUFF_HELD_THEME_WEIGHT {settings.get('held_theme_weight', 100)}",
        f"#define ENTRALINK_BUFF_RANK_UP_WEIGHT {settings.get('rank_up_weight', 100)}",
        f"#define ENTRALINK_BUFF_GIFT_BUFF_CHANCE {settings.get('gift_buff_chance', 0)}",
        f"#define ENTRALINK_BUFF_SHOP_BUFFS {settings.get('shop_buffs', 0)}",
        f"#define ENTRALINK_BUFF_GOLD_SLOTS {settings['gold_slots']}",
        f"#define ENTRALINK_BUFF_MAX_RANK {settings['max_rank']}",
        f"#define ENTRALINK_BUFF_DAMAGE_CAP {settings['damage_cap']}",
        f"#define ENTRALINK_BUFF_BOSS_BAR_HP {settings.get('boss_bar_hp', 6000)}",
        "// The health bars (phase 5): the most a foe shows, and the colours of bars 2 up as RGB555 { light, dark }",
        f"#define ENTRALINK_BUFF_BAR_MAX {len(bar_colors(settings)) + 1}",
        "#define ENTRALINK_BUFF_BAR_COLORS { " + ", ".join(
            f"{{ 0x{light:04x}, 0x{dark:04x} }}" for light, dark in bar_colors(settings)) + " }",
        f"#define ENTRALINK_BUFF_MAX_HP_LIMIT {max_hp_limit(data)}",
        *damage_number_lines(settings),
        "// The cards that choose the battles' weather when taken (handler forecast, phase 4)",
        f"#define ENTRALINK_BUFF_WEATHER_CHOICE_COUNT {len(weather_choice_cards(data))}",
        "#define ENTRALINK_BUFF_WEATHER_CHOICE { " + ", ".join(str(i) for i in weather_choice_cards(data)) + " }",
        f"#define ENTRALINK_BUFF_BOSS_SLEEP_TURNS {settings.get('boss_sleep_turns', 2)}",
        f"#define ENTRALINK_BUFF_BOSS_TOXIC_CAP {settings.get('boss_toxic_cap', 4)}",
        f"#define ENTRALINK_BUFF_BOSS_FULL_PARALYSIS {settings.get('boss_full_paralysis', 50)}",
        f"#define ENTRALINK_BUFF_BOSS_FIXED_DAMAGE {settings.get('boss_fixed_damage', 50)}",
        f"#define ENTRALINK_BUFF_SKIP_DUST {settings.get('skip_dust', 0)}",
        f"#define ENTRALINK_BUFF_TYPE_CARD_TEAM_WEIGHT {settings.get('type_card_team_weight', 100)}",
        f"#define ENTRALINK_BUFF_TYPE_CARD_OTHER_WEIGHT {settings.get('type_card_other_weight', 100)}",
        *team_tag_lines(data),
        *[f"#define ENTRALINK_BUFF_PRICE_{macro(t)} {settings['prices'][t]}" for t in TIERS], "",
        "// The offers' sources, rows of ENTRALINK_BUFF_ODDS (blue, purple, gold percents)",
        *[f"#define ENTRALINK_BUFF_SOURCE_{macro(s)} {i}" for i, s in enumerate(SOURCES)],
        f"#define ENTRALINK_BUFF_SOURCE_COUNT {len(SOURCES)}",
        "#define ENTRALINK_BUFF_ODDS { " + ", ".join(
            "{ " + ", ".join(str(settings["tier_odds"][s][t]) for t in TIERS) + " }" for s in SOURCES) + " }",
        "// The pools, bits of EntralinkBuff's pools",
        *[f"#define ENTRALINK_BUFF_POOL_{macro(p)} {i}" for i, p in enumerate(POOLS)], "",
        "// The type cards (a stack a type) and the types they roll, TYPE_NORMAL up to this",
        f"#define ENTRALINK_BUFF_TYPE_CARD_COUNT {len(type_cards)}",
        f"#define ENTRALINK_BUFF_TYPE_CARD_SLOTS {max(1, len(type_cards))}",
        "#define ENTRALINK_BUFF_TYPE_CARDS { " + (", ".join(f"ENTRALINK_BUFF_{macro(i)}" for i in type_cards)
                                                  or "ENTRALINK_BUFF_NONE") + " }",
        f"#define ENTRALINK_BUFF_CARD_TYPES {CARD_TYPES}", "",
        "// The text bank SCRIPT_TEXT_ENTRALINK_BUFFS: its fixed messages, and the words they and the cards' titles use",
        *[f"#define ENTRALINK_BUFF_MSG_{n} {i}" for i, n in enumerate(FIXED_NAMES)],
        f"#define ENTRALINK_BUFF_WORD_TYPE {WORD_TYPE}",
        f"#define ENTRALINK_BUFF_WORD_TITLE {WORD_TITLE}",
        f"#define ENTRALINK_BUFF_WORD_NUMBER {WORD_NUMBER}",
        f"#define ENTRALINK_BUFF_WORD_VALUE {WORD_VALUE}", "",
        "// The cards (EntralinkBuff, paperwhite2/entralink_buffs.h): title, description, price, key, related themes, tier,",
        "// theme, highest level, pools, rounds, weight, type card",
        "#define ENTRALINK_BUFF_TABLE { \\",
        *[row + " \\" for row in table(data)],
        "}", "",
        *effect_lines(data, directory),
        "", f"#endif // {GUARD}", "",
    ]
    # A buff's, category's or theme's ID can spell another value's name (a buff "stat_speed")
    names = [line.split()[1] for line in lines if line.startswith("#define ")]
    for name in names:
        if names.count(name) > 1:
            error("buffs", f"{name} is defined twice: rename the ID that spells it")
    return "\n".join(lines)


def meter_lines(data: dict) -> list[str]:
    top, typical = ceiling(data), example_hit(data)
    reference = data.get("balance", {}).get("reference_hit", 600)
    cap = data["settings"]["damage_cap"]
    low, high = typical_band(data)
    sums = ", ".join(f"{b['name']} {top['sums'][b['id']]:g}/{b['cap']}" for b in data["buckets"] if b["side"] == "attack")
    past = " (past the clamp: fine for an extreme build)" if top["critical_hit"] > cap else ""
    return [f"buckets at most: {sums}",
            f"strongest hit on {reference}: x{top['factor']:.2f} = {top['hit']:,.0f}; critical x{top['critical_factor']:.2f}"
            f" = {top['critical_hit']:,.0f} (cap {cap:,}){past}",
            f"example build: x{typical['factor']:.2f} = {typical['hit']:,.0f} (typical band x{low}-{high})"]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("output", type=Path, nargs="?")
    parser.add_argument("--check", action="store_true", help="only check the catalogue, and print the meter")
    parser.add_argument("--source", type=Path, default=SOURCE, help="the data's directory")
    args = parser.parse_args()
    try:
        data = load(args.source)
        for warning in problems(data, args.source):
            print(f"warning: buffs.json: {warning}", file=sys.stderr)
        if args.check:
            print("\n".join(meter_lines(data)))
            return
        if args.output is None:
            parser.error("give the output header")
        text = header(data, effect_kinds(args.source), args.source)
        if not args.output.exists() or args.output.read_text() != text:
            args.output.parent.mkdir(parents=True, exist_ok=True)
            args.output.write_text(text)
    except datajson.DataError as error_:
        sys.exit(f"error: {error_}")


if __name__ == "__main__":
    main()
