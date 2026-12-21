#!/usr/bin/env python3
"""Paper White 2: alternate shiny palettes, up to four a battle group (docs/paperwhite2/design/shiny-palettes.md).

    shiny_variants.py header OUTPUT     # writes paperwhite2/shiny_variants_config.h
    shiny_variants.py check             # only checks the files
    shiny_variants.py list              # the groups with alternates, their weights and each variant's share

A battle group's folder (res/pokemon/<species>, <species>/form_<n>, an Arceus palette-only form's
arceus/form_<n>) may have, beside normal.pal and shiny.pal:

    shiny_2.pal ... shiny_4.pal     the alternates, 16 colours each with normal.pal's index roles
    shiny_variants.json             {"weights": [shiny.pal's, shiny_2.pal's, ...]} (shiny_variants.schema.json)

Without shiny_variants.json the group's shinies show shiny.pal, as before. A shiny_<k>.pal that the weights don't
name, or a weight without its file, stops the build.

**The pick.** A shiny individual's variant (1 for shiny.pal, k for shiny_<k>.pal) is fixed for life by its PID's
second byte, b = (PID >> 8) & 0xff, which nothing in game rewrites (the Shiny Candy keeps it; Gen 5 keeps the nature
apart). Palette variation reads the same byte (its low nibble the hue, bits 4-5 the brightness, 6-7 the saturation),
so it is mixed first, to keep a variant from always taking one end of the variation:

    m = ((b ^ 0x4a) * 157) & 0xff
    m ^= m >> 2

Both steps are bijections of the byte, so m takes each of the 256 values once, and the weights hold exactly (to the
rounding of 256 into shares). The limits are L_i = 256 * (w_1 + ... + w_i) // (w_1 + ... + w_N) for i = 1 .. N - 1,
and the variant is 1 + the number of limits at or below m. The C (src/paperwhite2/main/paperwhite2_shiny_variants.c)
and the editor (editor/shared/shinyVariants.ts) follow this; test_shiny_variants.py and the editor's test pin it.

**Where the alternates go** (written by other tools, from this module):
- this header: the groups with alternates, by their shiny palette's member of the battle sprites' archive (a/0/0/4,
  what GetPokemonPaletteDataNo gives for a shiny), with their variant count, limits and first battle alternate;
- the icon archive's ICON_BATTLE_VARIANTS_MEMBER (tools/paperwhite2/poke_icons.py): the battle alternates' colours,
  then each icon entry's alternate icon colours (toned as its shiny ones are);
- the model table's followers' palettes (FOLLOWING_PALETTES_FILE, tools/paperwhite2/overworld_palettes.py): each
  follower row's alternates with its group's limits.

Standard library only (the build's python3).
"""
import sys
from functools import lru_cache
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "tools" / "data"))
from tools.data import datajson  # noqa: E402
from tools.data.nitro_2d import read_palette  # noqa: E402

POKEMON = ROOT / "res" / "pokemon"
FILE = "shiny_variants.json"
SCHEMA = POKEMON / "shiny_variants.schema.json"
GUARD = "POKEBW2_PAPERWHITE2_SHINY_VARIANTS_CONFIG_H"
# At most four shinies a group: shiny.pal and three alternates
MAX_VARIANTS = 4
ALTERNATES = range(2, MAX_VARIANTS + 1)
# The pick's mixing of the PID's second byte
MIX_XOR = 0x4A
MIX_MULTIPLIER = 157
MIX_SHIFT = 2


def alternate_name(variant: int) -> str:
    return f"shiny_{variant}.pal"


def mix(byte: int) -> int:
    """The PID's second byte mixed, a bijection of the 256 values."""
    m = ((byte ^ MIX_XOR) * MIX_MULTIPLIER) & 0xFF
    return m ^ (m >> MIX_SHIFT)


def limits(weights: list[int]) -> list[int]:
    """The limits of the mixed byte between the variants: N - 1 of them, each below 256."""
    total = sum(weights)
    result = []
    running = 0
    for weight in weights[:-1]:
        running += weight
        result.append(256 * running // total)
    return result


def pick(personality: int, group_limits: list[int]) -> int:
    """The variant (1 for shiny.pal, k for shiny_<k>.pal) a shiny individual with this PID shows."""
    m = mix((personality >> 8) & 0xFF)
    return 1 + sum(1 for limit in group_limits if limit <= m)


def shares(group_limits: list[int]) -> list[int]:
    """How many of the 256 byte values each variant gets."""
    edges = [0, *group_limits, 256]
    return [edges[i + 1] - edges[i] for i in range(len(edges) - 1)]


def read_weights(folder: Path) -> list[int] | None:
    """A group folder's weights, checked against its files, or None where it has no alternates. Raises
    datajson.DataError for a bad file, a missing alternate, a stray one or a variant that the weights leave none of the
    byte's values."""
    path = folder / FILE
    strays = [variant for variant in ALTERNATES if (folder / alternate_name(variant)).is_file()]
    if not path.is_file():
        if strays:
            raise datajson.DataError(f"{datajson.label(folder / alternate_name(strays[0]))}: an alternate shiny "
                                     f"palette without {FILE} to give the weights")
        return None
    data = datajson.load(path, datajson.load_schema(SCHEMA))
    weights = data["weights"]
    count = len(weights)
    for variant in ALTERNATES:
        named = variant <= count
        if named and variant not in strays:
            raise datajson.DataError(f"{datajson.label(path)}: {count} weights, but there is no "
                                     f"{alternate_name(variant)}")
        if not named and variant in strays:
            raise datajson.DataError(f"{datajson.label(path)}: {count} weights, but there is a "
                                     f"{alternate_name(variant)}: give it a weight or remove it")
    if not (folder / "shiny.pal").is_file():
        raise datajson.DataError(f"{datajson.label(path)}: the group has no shiny.pal")
    if 0 in shares(limits(weights)):
        raise datajson.DataError(f"{datajson.label(path)}: the weights {weights} leave a variant none of the PID "
                                 "byte's 256 values; raise its weight")
    return weights


def alternates(folder: Path) -> tuple[list[int], list[list]] | None:
    """A group folder's limits and its alternates' colours (shiny_2.pal on, 8-bit RGB), or None without any."""
    weights = read_weights(folder)
    if weights is None:
        return None
    palettes = []
    for variant in range(2, len(weights) + 1):
        path = folder / alternate_name(variant)
        colours = read_palette(path)
        if len(colours) != 16:
            raise datajson.DataError(f"{datajson.label(path)}: {len(colours)} colours, not 16")
        palettes.append(colours)
    return limits(weights), palettes


def variant_folders(root: Path = POKEMON) -> list[Path]:
    """Every group folder with alternates or with a stray alternate file (the musical sprites' folders aside)."""
    found = {path.parent for pattern in (FILE, "shiny_[0-9].pal") for path in root.rglob(pattern)
             if path.parent.name != "musical"}
    return sorted(found)


@lru_cache(maxsize=1)
def shiny_members() -> dict[Path, int]:
    """Each battle group folder's shiny palette member of the battle sprites' archive (a/0/0/4), as the game's
    GetPokemonPaletteDataNo gives it for a shiny of the group."""
    from tools.data import pokemon_graphics as graphics
    graphics.EXTRACTED = ROOT / "extract" / "w2_us" / "files"
    members = {}
    end = graphics.added_palette_files() + 2 * len(graphics.added_palette_forms())
    for index in range(end):
        if graphics.battle_group(index, False) is not None and graphics.battle_group(index, False)[1] != 19:
            continue
        try:
            path, kind, _ = graphics.battle_file(POKEMON, index, False)
        except (ValueError, IndexError):
            continue
        if kind == "palette" and path.name == "shiny.pal":
            members.setdefault(path.parent.resolve(), index)
    return members


def groups(root: Path = POKEMON) -> list[tuple[int, Path, list[int], list[list]]]:
    """The groups with alternates as (shiny member, folder, limits, alternates' colours), by shiny member: the
    header's order, which the battle alternates in the icon archive follow."""
    result = []
    members = shiny_members() if root == POKEMON else None
    for folder in variant_folders(root):
        found = alternates(folder)
        if found is None:
            continue
        if members is not None:
            member = members.get(folder.resolve())
            if member is None:
                raise datajson.DataError(f"{datajson.label(folder / FILE)}: the folder is no battle group with a shiny "
                                         "palette of its own (a form without its own sprite shares its species')")
        else:
            member = len(result)
        result.append((member, folder, *found))
    result.sort(key=lambda group: group[0])
    return result


def header() -> str:
    table = groups()
    rows = []
    first = 0
    for member, folder, group_limits, palettes in table:
        padded = [*group_limits, *([0] * (MAX_VARIANTS - 1 - len(group_limits)))]
        rows.append(f"    {{ {member}, {len(palettes) + 1}, {{ {', '.join(map(str, padded))} }}, {first} }}, "
                    f"/* {folder.relative_to(POKEMON).as_posix()} */")
        first += len(palettes)
    return "\n".join([
        f"#ifndef {GUARD}", f"#define {GUARD}", "",
        "// Generated by tools/paperwhite2/shiny_variants.py from res/pokemon/**/shiny_variants.json, edit those instead",
        "",
        f"#define PAPERWHITE2_SHINY_VARIANT_GROUPS {len(table)}",
        f"#define PAPERWHITE2_SHINY_VARIANT_ALTERNATES {first}",
        "// The battle groups with alternate shiny palettes, by their shiny palette's member of the battle sprites'",
        "// archive, as { member, variants, limits, first alternate }, then an end",
        "#define PAPERWHITE2_SHINY_VARIANT_TABLE { \\",
        *(row + " \\" for row in rows),
        "    { 0xffff, 1, { 0, 0, 0 }, 0 }, \\",
        "}", "", f"#endif // {GUARD}", "",
    ])


def main():
    args = sys.argv[1:]
    try:
        if args[:1] == ["header"] and len(args) == 2:
            output = Path(args[1])
            text = header()
            if not output.is_file() or output.read_text() != text:
                output.parent.mkdir(parents=True, exist_ok=True)
                output.write_text(text)
        elif args == ["check"]:
            groups()
        elif args == ["list"]:
            for member, folder, group_limits, _ in groups():
                print(f"{folder.relative_to(POKEMON).as_posix()}: member {member}, shares of 256 "
                      f"{shares(group_limits)}")
        else:
            sys.exit(__doc__)
    except datajson.DataError as error:
        sys.exit(f"shiny_variants.py: {error}")


if __name__ == "__main__":
    main()
