#!/usr/bin/env python3
"""Paper White 2's roaming legendaries: the generated header of res/paperwhite2/roamers/.

    roamers.py [DIRECTORY] OUTPUT_HEADER     # writes paperwhite2/roamers_config.h
    roamers.py --check [DIRECTORY]           # only checks the files

DIRECTORY is res/paperwhite2/roamers/: roamers.json (the roamers and how they move) and routes.json (the route graph),
each with its schema beside it (docs/paperwhite2/design/roaming-legendaries.md). The routes are town map places
(res/town_map/, places of type 1 whose zone is a route's), each with its outdoor zones: the zones whose header names
that place and whose map type is 0 (res/field/zones/). Their links are routes.json's, taken both ways. A roamer roams
the routes it lists (all when it lists none) on which one of its methods has a step rate in some season in the wild
encounters' data (res/paperwhite2/encounters/areas/, by the zone's encounters constant): Route 17 and 21 are water
only, so only a roamer that surfs is met there.

The header has only #defines, since the scripts include it as well as the C: the ROAMER_* and ROAMER_GROUP_* IDs, the
counts and the movement's settings, and three initializers, ROAMERS_DATA (paperwhite2/roamers.h's RoamerData, one per
roamer), ROAMERS_ROUTES (RoamerRoute, one per route) and ROAMERS_VISITED_ROUTE_ZONES (the zone of each town map place
of type 1, a route, in res/town_map/order.json's order: the save's visited routes, for the C-Gear's Map, have a bit for
each by that index; tools/paperwhite2/cgear_routes.py numbers them the same) and ROAMERS_VISITED_PLACE_ZONES (each
other place with no arrival flag: the save's visited places, which the Map's connectors' ends use), for
src/paperwhite2/ov012/paperwhite2_roamers.c. ROAMERS_HINTS and ROAMERS_HINT_CHANCE are the gates' boards' hints, for
src/paperwhite2/ov104/paperwhite2_gate_hints.c: each roamer's "hints" in roamers.json are the text bank roamer_hints's
messages (res/text/system/roamer_hints.txt is \\from{roamers.hints}, which tools/text/text_sources.py takes from
hint_lines() here), {route} in them the route's name. Only the hack's build runs this (configure.py --hack).
"""
import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.data import datajson  # noqa: E402

SOURCE = ROOT / "res" / "paperwhite2" / "roamers"
ZONES = ROOT / "res" / "field" / "zones"
TOWN_MAP = ROOT / "res" / "town_map"
AREAS = ROOT / "res" / "paperwhite2" / "encounters" / "areas"
GUARD = "POKEBW2_PAPERWHITE2_ROAMERS_CONFIG_H"
# The save's slots (paperwhite2/roamers.h's ROAMERS_SAVE_SLOTS), and a route's zones in RoamerRoute
SAVE_SLOTS = 8
ROUTE_ZONES = 2
ZONE_NONE = 0xFFFF
# paperwhite2/roamers.h's ROAMER_METHOD_* bits, and the encounter rates of each method
METHODS = {"walk": 1, "surf": 2, "fish": 4}
METHOD_RATES = {"walk": ("grass", "dark_grass"), "surf": ("surf",), "fish": ("fishing",)}
# The field weathers of the file's names (include/system/zone_weather.h)
WEATHERS = {"none": "WEATHER_NONE", "rain": "WEATHER_RAIN", "gusty_rain": "WEATHER_GUSTY_RAIN",
            "thunderstorm": "WEATHER_THUNDERSTORM", "snow": "WEATHER_FLAKE", "hail": "WEATHER_BLIZZARD",
            "harsh_sun": "WEATHER_HARSH_SUN", "dry_thunderstorm": "WEATHER_DRY_THUNDERSTORM"}
TOWN_MAP_ROUTE_TYPE = 1
# The save's visited routes, a bit each (paperwhite2/roamers.h's RoamersSave visitedRoutes, a u32), and its visited
# places, the town map's other places with no arrival flag (visitedPlaces, a u32)
VISITED_ROUTES_MAX = 32
VISITED_PLACES_MAX = 32
# A hint's route token, and the control code the text bank has for it: the WordSet's word 0, which the gate's board
# sets to the roamer's route's place name (src/paperwhite2/ov104/paperwhite2_gate_hints.c), as the original's swarm
# news has it
ROUTE_TOKEN = "{route}"
ROUTE_CODE = "{0105:0}"
# A control code of the text files (tools/text/text_data.py): {TTTT} or {TTTT:a,b}
CONTROL_CODE = re.compile(r"\{[0-9a-fA-F]{4}(:[0-9]+(,[0-9]+)*)?\}")
# The bank of the hints (res/text/system/roamer_hints.txt's \from{roamers.hints}) holds at most this many, so that a
# hint's message fits RoamerHints' u8
HINTS_MAX = 255


def route_places(town_map: Path = TOWN_MAP) -> dict[str, dict]:
    """The town map's route places, by their zone's constant: {zone: place file data}."""
    places = {}
    for path in sorted(town_map.glob("*.json")):
        if path.name.endswith(".schema.json"):
            continue
        data = json.loads(path.read_text())
        if isinstance(data, dict) and data.get("type") == TOWN_MAP_ROUTE_TYPE:
            places[data["zone"]] = data
    return places


def visited_routes(town_map: Path = TOWN_MAP) -> list[str]:
    """The zones of the town map's routes (places of type 1) in order.json's order: the save's visited routes' bits,
    at most VISITED_ROUTES_MAX."""
    routes = route_places(town_map)
    ids = datajson.constants()
    order = json.loads((town_map / "order.json").read_text())
    visited = [zone for zone in order if zone in routes]
    unknown = [zone for zone in visited if zone not in ids]
    if unknown:
        raise datajson.DataError(f"{datajson.label(town_map / 'order.json')}: {', '.join(unknown)} not in "
                                 "generated/zones.txt")
    if len(visited) > VISITED_ROUTES_MAX:
        raise datajson.DataError(f"{datajson.label(town_map)}: {len(visited)} routes, {VISITED_ROUTES_MAX} at most "
                                 "(the save's visitedRoutes is a u32)")
    return visited


def visited_places(town_map: Path = TOWN_MAP) -> list[str]:
    """The zones of the town map's places that aren't routes and have no arrival flag (the dungeons, Anville Town and
    the places a flag shows), in order.json's order: the save's visited places' bits (RoamersSave's visitedPlaces), at
    most VISITED_PLACES_MAX. The C-Gear Map's connectors (tools/paperwhite2/cgear_routes.py) light when both their
    ends are visited, and a place like these has no flag to say so."""
    ids = datajson.constants()
    order = json.loads((town_map / "order.json").read_text())
    visited = []
    for zone in order:
        data = json.loads((town_map / (zone.removeprefix("ZONE_").lower() + ".json")).read_text())
        if data["type"] != TOWN_MAP_ROUTE_TYPE and data.get("arrival_flag") is None:
            visited.append(zone)
    unknown = [zone for zone in visited if zone not in ids]
    if unknown:
        raise datajson.DataError(f"{datajson.label(town_map / 'order.json')}: {', '.join(unknown)} not in "
                                 "generated/zones.txt")
    if len(visited) > VISITED_PLACES_MAX:
        raise datajson.DataError(f"{datajson.label(town_map)}: {len(visited)} places with no arrival flag, "
                                 f"{VISITED_PLACES_MAX} at most (the save's visitedPlaces is a u32)")
    return visited


def outdoor_zones(zones: Path = ZONES) -> dict[str, list[tuple[int, dict]]]:
    """Every place's outdoor zones (map type 0), by the place's constant: {place: [(zone ID, header)]}, by zone ID."""
    ids = datajson.constants()
    found: dict[str, list[tuple[int, dict]]] = {}
    for path in sorted(zones.glob("*.json")):
        if path.name.endswith(".schema.json"):
            continue
        data = json.loads(path.read_text())
        if data.get("map_type") == 0 and "place" in data:
            zone = "ZONE_" + path.stem.upper()
            if zone not in ids:
                raise datajson.DataError(f"{datajson.label(path)}: {zone} is not in generated/zones.txt")
            found.setdefault(data["place"], []).append((ids[zone], data))
    for entries in found.values():
        entries.sort(key=lambda entry: entry[0])
    return found


def zone_methods(header: dict, areas: Path = AREAS) -> int:
    """The ROAMER_METHOD_* bits of the methods with a step rate in some season in the zone's encounters."""
    encounters = header.get("encounters")
    if not encounters or encounters == "ENCOUNTERS_NONE":
        return 0
    path = areas / (encounters.removeprefix("ENCOUNTERS_").lower() + ".json")
    if not path.exists():
        return 0
    rates = json.loads(path.read_text())["rates"]
    bits = 0
    for season in rates.values():
        for method, keys in METHOD_RATES.items():
            if any(season.get(key, 0) for key in keys):
                bits |= METHODS[method]
    return bits


def graph(directory: Path = SOURCE, zones: Path = ZONES, town_map: Path = TOWN_MAP, areas: Path = AREAS) -> list[dict]:
    """The routes in routes.json's order, each {place, zones, links (indices), methods (bits), position}."""
    path = directory / "routes.json"
    data = datajson.load(path, datajson.load_schema(directory / "routes.schema.json"))
    where = datajson.label(path)
    places = route_places(town_map)
    by_place = outdoor_zones(zones)
    ids = datajson.constants()
    routes = []
    index = {}
    for entry in data["routes"]:
        place = entry["place"]
        if place in index:
            raise datajson.DataError(f"{where}: {place} is listed twice")
        zone_list = by_place.get(place, [])
        if not zone_list:
            raise datajson.DataError(f"{where}: no outdoor zone's header names {place}")
        if len(zone_list) > ROUTE_ZONES:
            raise datajson.DataError(f"{where}: {place} has {len(zone_list)} outdoor zones, more than {ROUTE_ZONES}")
        zone_names = {ids[name]: name for name in ids if name.startswith("ZONE_")}
        town = next((places[zone_names[zone_id]] for zone_id, _ in zone_list if zone_names.get(zone_id) in places),
                    None)
        if town is None:
            raise datajson.DataError(f"{where}: {place} is not a route place of the town map (res/town_map/)")
        methods = 0
        for _, header in zone_list:
            methods |= zone_methods(header, areas)
        index[place] = len(routes)
        routes.append({"place": place, "zones": [zone_id for zone_id, _ in zone_list], "links": set(),
                       "methods": methods, "position": (town["position"]["x"], town["position"]["y"]),
                       "names": [zone_names[zone_id] for zone_id, _ in zone_list]})
    for entry in data["routes"]:
        for link in entry["links"]:
            if link not in index:
                raise datajson.DataError(f"{where}: {entry['place']} links to {link}, which isn't one of its routes")
            if link == entry["place"]:
                raise datajson.DataError(f"{where}: {link} links to itself")
            routes[index[entry["place"]]]["links"].add(index[link])
            routes[index[link]]["links"].add(index[entry["place"]])
    reached = {0}
    pending = [0]
    while pending:
        for link in routes[pending.pop()]["links"]:
            if link not in reached:
                reached.add(link)
                pending.append(link)
    if len(reached) != len(routes):
        lost = [routes[i]["place"] for i in range(len(routes)) if i not in reached]
        raise datajson.DataError(f"{where}: {', '.join(lost)} can't be reached from {routes[0]['place']}")
    return routes


def roamers(directory: Path = SOURCE, routes: list[dict] | None = None) -> tuple[dict, list[dict]]:
    """The settings and the roamers, each {name, species, form, level, group, odds, methods, weather, routes (bits)}."""
    path = directory / "roamers.json"
    data = datajson.load(path, datajson.load_schema(directory / "roamers.schema.json"))
    where = datajson.label(path)
    routes = graph(directory) if routes is None else routes
    by_place = {route["place"]: i for i, route in enumerate(routes)}
    if len(set(data["groups"])) != len(data["groups"]):
        raise datajson.DataError(f"{where}: a group is listed twice")
    if len(data["roamers"]) > SAVE_SLOTS:
        raise datajson.DataError(f"{where}: {len(data['roamers'])} roamers, more than the save's {SAVE_SLOTS}")
    names = set()
    result = []
    for i, entry in enumerate(data["roamers"]):
        at = f"{where}: roamers[{i}] ({entry['name']})"
        if entry["name"] in names:
            raise datajson.DataError(f"{at}: the name is used twice")
        names.add(entry["name"])
        if entry["group"] not in data["groups"]:
            raise datajson.DataError(f"{at}: {entry['group']} is not one of groups")
        if len(set(entry["methods"])) != len(entry["methods"]):
            raise datajson.DataError(f"{at}: a method is listed twice")
        methods = sum(METHODS[method] for method in entry["methods"])
        listed = entry.get("routes", [route["place"] for route in routes])
        bits = 0
        for place in listed:
            if place not in by_place:
                raise datajson.DataError(f"{at}: {place} is not a route of routes.json")
            if routes[by_place[place]]["methods"] & methods:
                bits |= 1 << by_place[place]
        if bin(bits).count("1") < 2:
            raise datajson.DataError(f"{at}: fewer than 2 of its routes have a step rate for its methods")
        result.append({"name": entry["name"], "species": datajson.value(entry["species"], at),
                       "species_name": entry["species"], "form": entry.get("form", 0), "level": entry["level"],
                       "group": data["groups"].index(entry["group"]), "odds": entry["odds"], "methods": methods,
                       "weather": WEATHERS[entry["weather"]], "weather_name": entry["weather"], "routes": bits})
    settings = {"move_seconds": data["move_minutes"] * 60, "offline_moves_max": data["offline_moves_max"],
                "scatter_links": data["scatter_links"], "hint_chance": data["hint_chance"], "groups": data["groups"]}
    if len(result) >= len(routes):
        raise datajson.DataError(f"{where}: {len(result)} roamers for {len(routes)} routes leave no room to move")
    return settings, result


def hint_line(text: str, where: str) -> str:
    """A hint of roamers.json as a line of the text bank: its {route} the WordSet's word 0. Other braces must be the
    text files' control codes, and a hint is one line (the board scrolls it)."""
    if "\n" in text:
        raise datajson.DataError(f"{where}: a hint is one line (the board scrolls it), without line breaks")
    for part in re.findall(r"\\.|\{[^}]*\}|[{}]", text):
        if part != ROUTE_TOKEN and not part.startswith("\\") and not CONTROL_CODE.fullmatch(part):
            raise datajson.DataError(f"{where}: {part} is neither {ROUTE_TOKEN} nor a control code ({{TTTT:a,b}})")
    return text.replace(ROUTE_TOKEN, ROUTE_CODE)


def hints(directory: Path = SOURCE) -> tuple[list[str], list[tuple[int, int]]]:
    """The gates' boards' hints: the text bank's lines (every roamer's in order) and each roamer's (first, count)."""
    path = directory / "roamers.json"
    data = datajson.load(path, datajson.load_schema(directory / "roamers.schema.json"))
    lines = []
    ranges = []
    for i, entry in enumerate(data["roamers"]):
        texts = entry.get("hints", [])
        ranges.append((len(lines), len(texts)))
        lines += [hint_line(text, f"{datajson.label(path)}: roamers[{i}] ({entry['name']}) hints[{j}]")
                  for j, text in enumerate(texts)]
    if len(lines) > HINTS_MAX:
        raise datajson.DataError(f"{datajson.label(path)}: {len(lines)} hints in all, {HINTS_MAX} at most")
    return lines, ranges


def hint_lines(directory: Path = SOURCE) -> list[str]:
    """The text bank roamer_hints (res/text/system/roamer_hints.txt's \\from{roamers.hints}): every roamer's hints,
    in the roamers' order. A bank with no message gets an empty one, which nothing shows."""
    return hints(directory)[0] or [""]


def header(directory: Path = SOURCE, zones: Path = ZONES, town_map: Path = TOWN_MAP, areas: Path = AREAS) -> str:
    routes = graph(directory, zones, town_map, areas)
    settings, entries = roamers(directory, routes)
    _, hint_ranges = hints(directory)
    lines = [f"#ifndef {GUARD}", f"#define {GUARD}", "",
             f"// Generated by tools/paperwhite2/roamers.py from {datajson.label(directory)}, edit that instead. Only",
             "// #defines: the scripts include it too", "",
             f"#define ROAMERS_COUNT {len(entries)}"]
    lines += [f"#define ROAMER_{entry['name'].upper()} {i}" for i, entry in enumerate(entries)]
    lines += ["", f"#define ROAMERS_GROUP_COUNT {len(settings['groups'])}"]
    lines += [f"#define ROAMER_GROUP_{group.upper()} {i}" for i, group in enumerate(settings["groups"])]
    lines += ["", f"#define ROAMERS_ROUTE_COUNT {len(routes)}",
              "// The real-time seconds a roamer stays on a route, the most moves counted at once, and how many links",
              "// away it scatters after a battle it leaves",
              f"#define ROAMERS_MOVE_SECONDS {settings['move_seconds']}",
              f"#define ROAMERS_OFFLINE_MOVES_MAX {settings['offline_moves_max']}",
              f"#define ROAMERS_SCATTER_LINKS {settings['scatter_links']}", "",
              "// Each roamer: species, form, level, group, odds (percent), methods (ROAMER_METHOD_* bits), weather and",
              "// its routes (a bit per ROAMERS_ROUTES entry)",
              "#define ROAMERS_DATA { \\"]
    for entry in entries:
        lines.append(f"    {{ {entry['species']}, {entry['form']}, {entry['level']}, {entry['group']}, {entry['odds']}, "
                     f"{entry['methods']}, {entry['weather']}, 0x{entry['routes']:08x} }}, /* {entry['species_name']}, "
                     f"{entry['weather_name']} */ \\")
    lines += ["}", "",
              "// The percent of the gates' boards that show a roaming roamer's hint, and each roamer's hints: the first",
              "// message of TEXT_BANK_ROAMER_HINTS and how many (paperwhite2/gate_hints.h's RoamerHints)",
              f"#define ROAMERS_HINT_CHANCE {settings['hint_chance']}",
              "#define ROAMERS_HINTS { \\"]
    for entry, (first, count) in zip(entries, hint_ranges):
        lines.append(f"    {{ {first}, {count} }}, /* {entry['name']} */ \\")
    lines += ["}", "",
              "// Each route: its outdoor zones (0xffff for none) and its links (a bit per entry)",
              "#define ROAMERS_ROUTES { \\"]
    for route in routes:
        zone_ids = route["zones"] + [ZONE_NONE] * (ROUTE_ZONES - len(route["zones"]))
        links = sum(1 << link for link in route["links"])
        lines.append(f"    {{ {{ {', '.join(f'0x{z:04x}' for z in zone_ids)} }}, 0x{links:08x} }}, "
                     f"/* {route['place']}: {', '.join(route['names'])} */ \\")
    visited = visited_routes(town_map)
    ids = datajson.constants()
    lines += ["}", "",
              "// Each town map place that is a route (type 1), by its zone (TownMap_GetMapZone's), in the town map's",
              "// order: the save's visited routes (RoamersSave's visitedRoutes) have a bit for each, by this index",
              f"#define ROAMERS_VISITED_ROUTE_COUNT {len(visited)}",
              "#define ROAMERS_VISITED_ROUTE_ZONES { \\"]
    for start in range(0, len(visited), 8):
        lines.append("    " + " ".join(f"0x{ids[zone]:04x}," for zone in visited[start:start + 8]) + " \\")
    places = visited_places(town_map)
    lines += ["}", "",
              "// Each other town map place with no arrival flag, by its zone, in the town map's order: the save's",
              "// visited places (RoamersSave's visitedPlaces) have a bit for each, by this index",
              f"#define ROAMERS_VISITED_PLACE_COUNT {len(places)}",
              "#define ROAMERS_VISITED_PLACE_ZONES { \\"]
    for start in range(0, len(places), 8):
        lines.append("    " + " ".join(f"0x{ids[zone]:04x}," for zone in places[start:start + 8]) + " \\")
    lines += ["}", "", f"#endif // {GUARD}", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("paths", type=Path, nargs="*")
    parser.add_argument("--check", action="store_true", help="only check the files")
    args = parser.parse_args()
    try:
        if args.check:
            directory = args.paths[0] if args.paths else SOURCE
            header(directory)
            print(f"{datajson.label(directory)} is fine")
            return
        if not args.paths:
            parser.error("give the output header")
        directory, output = (args.paths if len(args.paths) == 2 else [SOURCE, args.paths[0]])
        text = header(directory)
        if not output.exists() or output.read_text() != text:
            output.parent.mkdir(parents=True, exist_ok=True)
            output.write_text(text)
    except datajson.DataError as error:
        sys.exit(f"error: {error}")


if __name__ == "__main__":
    main()
