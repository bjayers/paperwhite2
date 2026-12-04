#!/usr/bin/env python3
"""The C-Gear Map page's visited routes: which cells of map_art.png each route's line is in.

The user draws the routes' lines on map_art.png in index 12 (ROUTE_INDEX) and nothing else in it: the same colour as
the circles' index 6, so the art looks the same, but 12 marks the pixels the page lights once the player has been on
that route (docs/paperwhite2/plugins.md, C-Gear, "Map"). Dotted cave lines and everything else stay in other indices
and never light up. The page shows a visited route's cells in a second palette, a copy of the art's with index 12 in
the theme's highlight (colour 13), so only the line's pixels change: the circles and shadows in the same cells don't.

Which pixels belong to which route: each route place (town map type 1, res/town_map/, with an anchor in
map_anchors.json) starts from its anchor, moved to the nearest index 12 pixel within SNAP_RADIUS; from all of them at
once the line is filled, 8-connected, each pixel going to the route it is nearest to along the line. A line between
two circles is one route's alone (the circles are index 6, so the fill stops at them); where two routes' lines meet
with no circle between them, the pixels split at the point halfway along the line between the two anchors. A route's
cells are the 8 by 8 cells its pixels touch. map_routes.json (with its schema) takes a route's cells added or removed
by hand, for where the split isn't the one wanted; the packer applies it.

A piece of line that no route's fill reaches (it runs between two circles, with no route's anchor on it: Victory Road
to the Pokémon League, either side of Reversal Mountain) is a connector: its two ends are the places whose circles it
touches (the circles' pixels, CIRCLE_INDICES, within CONTACT_REACH pixels of the piece, each circle the place whose
anchor is nearest its middle), or a route whose line it touches. It lights when both ends are visited: a route by the
save's visited routes, a place with an arrival flag by that flag (as the visited fills), any other place by the
save's visited places (tools/paperwhite2/roamers.py's visited_places()). map_routes.json's "connectors" give a
connector by hand (its cells and its two ends), in place of a found one that has any of its cells.

    cgear_routes.py check [--art PNG] [--out PNG]   # the routes found and the problems (JSON); --out the check image

The check image is map_art.png 3 times as large, each route's pixels in a colour of its own, its cells outlined in a
lighter shade and its name at its anchor; each connector's pixels in a pale colour of its own, its cells outlined and
its two ends' names under it; the pixels nothing takes are red. cgear_templates.py's templates writes it as
map_routes_check.png. cgear_pages.py packs the routes and connectors as the member's CGEAR_ART_MAP_ROUTES
(routes_blob()).
"""

import argparse
import colorsys
import json
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from tools.data.datajson import DataError, load, load_schema  # noqa: E402
from tools.data.nitro_2d import read_indexed_png, write_rgba_png  # noqa: E402
from tools.paperwhite2.roamers import visited_places  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "res" / "paperwhite2" / "cgear"
TOWN_MAP = ROOT / "res" / "town_map"
MAP_ART = ART / "map_art.png"
ANCHORS = ART / "map_anchors.json"
OVERRIDES = ART / "map_routes.json"
# The routes' lines' palette index in map_art.png (CGEAR_MAP_ROUTE_INDEX in include/paperwhite2/cgear_pages.h)
ROUTE_INDEX = 12
# How far from its anchor a route's line may start, in pixels
SNAP_RADIUS = 8
# A town map place's type for a route (res/town_map/'s "type")
TYPE_ROUTE = 1
CELL = 8
WIDTH, HEIGHT = 256, 192
# The circles' palette indices in map_art.png (their outline and inside), and how near a connector's piece must come
# to a circle for it to be an end, in pixels (either way and diagonally)
CIRCLE_INDICES = (5, 6)
CONTACT_REACH = 2
# A line's ends in the packed data (CGEAR_MAP_END_* in include/paperwhite2/cgear_pages.h): a route's visited bit (its
# index), a place with no arrival flag's (END_VISITED_PLACE plus its index in the save's visited places) or a place
# with an arrival flag (END_PLACE plus its index among the places with anchors, places_blob()'s order)
END_VISITED_PLACE = 0x40
END_PLACE = 0x80
# The most lines (routes and connectors) the page keeps track of (CGEAR_MAP_LINES_MAX)
LINES_MAX = 64
# The check image's scale, and its labels' (a 3 by 5 font)
SCALE = 3
LABEL_SCALE = 2


class RoutesError(Exception):
    pass


def route_places(anchors=None):
    """The town map's routes with an anchor: (route index, zone, (x, y)). A route's index is its place's among the
    places of type 1 in order.json's order, the save's bit for it (ROAMERS_VISITED_ROUTE_ZONES, which
    tools/paperwhite2/roamers.py makes the same way)."""
    if anchors is None:
        anchors = load(ANCHORS, load_schema(ART / "map_anchors.schema.json"))["anchors"]
    order = json.loads((TOWN_MAP / "order.json").read_text())
    schema = load_schema(TOWN_MAP / "place.schema.json")
    places = []
    route = 0
    for zone in order:
        place = load(TOWN_MAP / (zone.removeprefix("ZONE_").lower() + ".json"), schema)
        if place["type"] != TYPE_ROUTE:
            continue
        if zone in anchors:
            places.append((route, zone, tuple(anchors[zone])))
        route += 1
    return places


def load_overrides(path=OVERRIDES):
    """map_routes.json's cells added and removed by hand, by zone: {zone: (added, removed)}, each a set of (x, y), and
    its connectors: [(cells, ends)], the cells a set of (x, y) and the ends two zones."""
    if not Path(path).exists():
        return {}, []
    data = load(Path(path), load_schema(ART / "map_routes.schema.json"))
    routes = {zone: ({tuple(c) for c in entry.get("add", [])}, {tuple(c) for c in entry.get("remove", [])})
              for zone, entry in data["routes"].items()}
    connectors = [({tuple(c) for c in entry["cells"]}, list(entry["ends"])) for entry in data.get("connectors", [])]
    return routes, connectors


def town_map_places(anchors=None):
    """Every town map place: {zone: (type, arrival flag or None, anchor or None)}, in order.json's order."""
    if anchors is None:
        anchors = load(ANCHORS, load_schema(ART / "map_anchors.schema.json"))["anchors"]
    order = json.loads((TOWN_MAP / "order.json").read_text())
    schema = load_schema(TOWN_MAP / "place.schema.json")
    places = {}
    for zone in order:
        place = load(TOWN_MAP / (zone.removeprefix("ZONE_").lower() + ".json"), schema)
        places[zone] = (place["type"], place["arrival_flag"], tuple(anchors[zone]) if zone in anchors else None)
    return places


def end_code(zone, places, routes):
    """A line's end's code (END_*) for the zone of a town map place; RoutesError if it can't be one."""
    if zone not in places:
        raise RoutesError(f"{zone} is no town map place (res/town_map/order.json)")
    kind, flag, anchor = places[zone]
    if kind == TYPE_ROUTE:
        return routes.index(zone)
    if flag is None:
        return END_VISITED_PLACE + visited_places(TOWN_MAP).index(zone)
    if anchor is None:
        raise RoutesError(f"{zone} has no anchor in map_anchors.json")
    return END_PLACE + [z for z, (_, _, a) in places.items() if a is not None].index(zone)


def pixel_groups(pixels):
    """Pixels in their 8-connected groups, each sorted, the groups in reading order of their first pixel."""
    left = set(map(tuple, pixels))
    groups = []
    while left:
        seed = left.pop()
        group = [seed]
        stack = [seed]
        while stack:
            x, y = stack.pop()
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    pixel = (x + dx, y + dy)
                    if pixel in left:
                        left.remove(pixel)
                        group.append(pixel)
                        stack.append(pixel)
        groups.append(sorted(group, key=lambda p: (p[1], p[0])))
    return sorted(groups, key=lambda g: (g[0][1], g[0][0]))


def connector_ends(piece, pixels, owner, places):
    """The places at a piece's ends: the circles it comes within CONTACT_REACH of, each the place (not a route) whose
    anchor is nearest the circle's middle, and the routes whose lines it touches; the two nearest, in the town map's
    order, or fewer if it has fewer."""
    reach = {}
    circles = [(zone, anchor) for zone, (kind, _, anchor) in places.items() if kind != TYPE_ROUTE and anchor]
    seen = set()
    for x, y in piece:
        for dy in range(-CONTACT_REACH, CONTACT_REACH + 1):
            for dx in range(-CONTACT_REACH, CONTACT_REACH + 1):
                px, py = x + dx, y + dy
                if not (0 <= px < WIDTH and 0 <= py < HEIGHT):
                    continue
                distance = max(abs(dx), abs(dy))
                zone = owner.get((px, py))
                if zone is not None and distance <= 1:
                    reach[zone] = min(reach.get(zone, distance), distance)
                if pixels[py * WIDTH + px] not in CIRCLE_INDICES or (px, py) in seen:
                    continue
                # The whole circle, its middle and the place there
                circle = {(px, py)}
                stack = [(px, py)]
                while stack:
                    cx, cy = stack.pop()
                    for ny in (cy - 1, cy, cy + 1):
                        for nx in (cx - 1, cx, cx + 1):
                            if (0 <= nx < WIDTH and 0 <= ny < HEIGHT and (nx, ny) not in circle
                                    and pixels[ny * WIDTH + nx] in CIRCLE_INDICES):
                                circle.add((nx, ny))
                                stack.append((nx, ny))
                seen |= circle
                mx = sum(c[0] for c in circle) / len(circle)
                my = sum(c[1] for c in circle) / len(circle)
                zone = min(circles, key=lambda c: (c[1][0] - mx) ** 2 + (c[1][1] - my) ** 2)[0]
                near = min(max(abs(cx - qx), abs(cy - qy)) for cx, cy in circle for qx, qy in piece)
                reach[zone] = min(reach.get(zone, near), near)
    order = list(places)
    nearest = sorted(reach, key=lambda zone: (reach[zone], order.index(zone)))[:2]
    return sorted(nearest, key=order.index)


def find_routes(art_path=None, anchors=None, overrides_path=OVERRIDES):
    """The routes of map_art.png: {"routes": [{route, zone, anchor, start, pixels, cells}], "unanchored": [zones whose
    anchor has no index 12 pixel near], "unclaimed": [index 12 pixels no route takes], "overrides": notes}, the routes
    in order.json's order. RoutesError if the art isn't a 256 by 192 indexed PNG or draws index 12 outside palette 0's
    block (the page's second palette is a copy of the first's)."""
    path = Path(art_path or MAP_ART)
    try:
        width, height, pixels, _ = read_indexed_png(path)
    except ValueError:
        raise RoutesError(f"{path.name}: must be an indexed PNG") from None
    if (width, height) != (WIDTH, HEIGHT):
        raise RoutesError(f"{path.name}: must be {WIDTH} by {HEIGHT}, not {width} by {height}")
    try:
        places = route_places(anchors)
        overrides, connector_overrides = load_overrides(overrides_path)
        all_places = town_map_places(anchors)
    except DataError as error:
        raise RoutesError(str(error)) from None
    elsewhere = [i for i, v in enumerate(pixels) if v > 15 and v % 16 == ROUTE_INDEX]
    if elsewhere:
        x, y = elsewhere[0] % WIDTH, elsewhere[0] // WIDTH
        raise RoutesError(f"{path.name}: {len(elsewhere)} pixels in index {ROUTE_INDEX} of a later palette (first at "
                          f"({x}, {y})): the routes' lines are index {ROUTE_INDEX} of the first")
    line = {(i % WIDTH, i // WIDTH) for i, v in enumerate(pixels) if v == ROUTE_INDEX}

    # Each route's start: the line's pixel nearest its anchor (the first in reading order of the nearest)
    starts = {}
    unanchored = []
    for index, zone, (ax, ay) in places:
        near = [((x - ax) ** 2 + (y - ay) ** 2, y, x) for x in range(ax - SNAP_RADIUS, ax + SNAP_RADIUS + 1)
                for y in range(ay - SNAP_RADIUS, ay + SNAP_RADIUS + 1) if (x, y) in line]
        near = [n for n in near if n[0] <= SNAP_RADIUS ** 2]
        if near:
            _, y, x = min(near)
            starts[zone] = (x, y)
        else:
            unanchored.append(zone)

    # From every start at once, each pixel to the route nearest along the line (ties to the earlier place)
    owner = {}
    frontier = []
    for index, zone, _ in places:
        start = starts.get(zone)
        if start is not None and start not in owner:
            owner[start] = zone
            frontier.append(start)
    while frontier:
        following = []
        for x, y in frontier:
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    pixel = (x + dx, y + dy)
                    if pixel in line and pixel not in owner:
                        owner[pixel] = owner[(x, y)]
                        following.append(pixel)
        frontier = following

    routes = []
    notes = []
    known = {zone for _, zone, _ in places}
    for zone in sorted(set(overrides) - known):
        notes.append(f"map_routes.json: {zone} is no route with an anchor; ignored")
    for index, zone, anchor in places:
        mine = sorted((y, x) for (x, y), z in owner.items() if z == zone)
        cells = {(x // CELL, y // CELL) for y, x in mine}
        added, removed = overrides.get(zone, (set(), set()))
        for cell in sorted(added | removed):
            if not (0 <= cell[0] < WIDTH // CELL and 0 <= cell[1] < HEIGHT // CELL):
                raise RoutesError(f"map_routes.json: {zone}'s cell {list(cell)} is off the screen (32 by 24 cells)")
        cells = (cells | added) - removed
        if added or removed:
            notes.append(f"{zone}: {len(added)} cells added and {len(removed)} removed by map_routes.json")
        routes.append({"route": index, "zone": zone, "anchor": list(anchor),
                       "start": list(starts[zone]) if zone in starts else None,
                       "pixels": len(mine), "cells": sorted(cells, key=lambda c: (c[1], c[0]))})
    free = sorted(((x, y) for x, y in line if (x, y) not in owner), key=lambda p: (p[1], p[0]))

    # The pieces no route takes: connectors between the places at their ends, or by hand
    connectors = []
    unclaimed = []
    for piece in pixel_groups(free):
        ends = connector_ends(piece, pixels, owner, all_places)
        if len(ends) < 2:
            unclaimed += piece
            continue
        connectors.append({"ends": ends, "pixels": piece, "cells": sorted({(x // CELL, y // CELL) for x, y in piece},
                                                                          key=lambda c: (c[1], c[0])),
                           "by_hand": False})
    for cells, ends in connector_overrides:
        for zone in ends:
            if zone not in all_places:
                raise RoutesError(f"map_routes.json: a connector's end {zone} is no town map place")
        for cell in cells:
            if not (0 <= cell[0] < WIDTH // CELL and 0 <= cell[1] < HEIGHT // CELL):
                raise RoutesError(f"map_routes.json: a connector's cell {list(cell)} is off the screen (32 by 24 "
                                  "cells)")
        replaced = [c for c in connectors if cells & set(c["cells"])]
        connectors = [c for c in connectors if c not in replaced]
        piece = sorted({p for c in replaced for p in c["pixels"]} |
                       {p for p in free if (p[0] // CELL, p[1] // CELL) in cells}, key=lambda p: (p[1], p[0]))
        unclaimed = [p for p in unclaimed if p not in piece]
        connectors.append({"ends": ends, "pixels": piece, "cells": sorted(cells, key=lambda c: (c[1], c[0])),
                           "by_hand": True})
        plural = "" if len(cells) == 1 else "s"
        notes.append(f"map_routes.json: a connector of {ends[0]} and {ends[1]}, {len(cells)} cell{plural}"
                     + (f", in place of {len(replaced)} found" if replaced else ""))
    connectors.sort(key=lambda c: (min(c["cells"], key=lambda cell: (cell[1], cell[0]))[1],
                                   min(c["cells"], key=lambda cell: (cell[1], cell[0]))[0]))
    return {"routes": routes, "connectors": connectors, "unanchored": unanchored, "unclaimed": unclaimed,
            "overrides": notes, "owner": owner, "pixels": pixels, "places": all_places}


def box(pixels):
    """The pixels' (left, top, right, bottom)."""
    xs = [p[0] for p in pixels]
    ys = [p[1] for p in pixels]
    return min(xs), min(ys), max(xs), max(ys)


def unclaimed_groups(unclaimed):
    """The pixels nothing takes, in their 8-connected groups: [(count, (left, top, right, bottom))]."""
    return [(len(group), box(group)) for group in pixel_groups(unclaimed)]


def routes_blob(art_path=None):
    """The member's CGEAR_ART_MAP_ROUTES (CGearMapLines, paperwhite2/cgear_pages.h): a u16 count of lines, a u16 0,
    then each line, the routes with cells and then the connectors: its two ends (u8 each, END_*: a route's are its own
    index among the town map's routes, route_places(), twice), its cell count (u8) and its cells, x and y (u8 each)."""
    found = find_routes(art_path)
    routes = [zone for zone, (kind, _, _) in found["places"].items() if kind == TYPE_ROUTE]
    lines = [((route["route"], route["route"]), route["zone"], route["cells"]) for route in found["routes"]
             if route["cells"]]
    for connector in found["connectors"]:
        try:
            ends = tuple(end_code(zone, found["places"], routes) for zone in connector["ends"])
        except (RoutesError, DataError) as error:
            raise RoutesError(f"a connector of {' and '.join(connector['ends'])}: {error}") from None
        lines.append((ends, " and ".join(connector["ends"]), connector["cells"]))
    if len(lines) > LINES_MAX:
        raise RoutesError(f"{len(lines)} routes and connectors with cells, {LINES_MAX} at most")
    data = b""
    for ends, name, cells in lines:
        if len(cells) > 255:
            raise RoutesError(f"{name}: {len(cells)} cells, 255 at most")
        data += struct.pack("<BBB", *ends, len(cells)) + b"".join(struct.pack("<BB", x, y) for x, y in cells)
    return struct.pack("<HH", len(lines), 0) + data


def short_name(zone):
    """A route's label on the check image: R and its number, or its name's first letters."""
    name = zone.removeprefix("ZONE_")
    if name.startswith("ROUTE_"):
        return "R" + name.removeprefix("ROUTE_")
    words = name.split("_")
    return "".join(word[:4] if i == 0 else word[0] for i, word in enumerate(words))


# A 3 by 5 font for the labels: each glyph's rows, top first, as 3 bits (4 the left column)
FONT = {
    "0": (7, 5, 5, 5, 7), "1": (2, 6, 2, 2, 7), "2": (7, 1, 7, 4, 7), "3": (7, 1, 7, 1, 7), "4": (5, 5, 7, 1, 1),
    "5": (7, 4, 7, 1, 7), "6": (7, 4, 7, 5, 7), "7": (7, 1, 1, 2, 2), "8": (7, 5, 7, 5, 7), "9": (7, 5, 7, 1, 7),
    "A": (2, 5, 7, 5, 5), "B": (6, 5, 6, 5, 6), "C": (3, 4, 4, 4, 3), "D": (6, 5, 5, 5, 6), "E": (7, 4, 6, 4, 7),
    "F": (7, 4, 6, 4, 4), "G": (3, 4, 5, 5, 3), "H": (5, 5, 7, 5, 5), "I": (7, 2, 2, 2, 7), "J": (1, 1, 1, 5, 2),
    "K": (5, 5, 6, 5, 5), "L": (4, 4, 4, 4, 7), "M": (5, 7, 7, 5, 5), "N": (6, 5, 5, 5, 5), "O": (2, 5, 5, 5, 2),
    "P": (6, 5, 6, 4, 4), "Q": (2, 5, 5, 6, 3), "R": (6, 5, 6, 5, 5), "S": (3, 4, 2, 1, 6), "T": (7, 2, 2, 2, 2),
    "U": (5, 5, 5, 5, 7), "V": (5, 5, 5, 5, 2), "W": (5, 5, 7, 7, 5), "X": (5, 5, 2, 5, 5), "Y": (5, 5, 2, 2, 2),
    "Z": (7, 1, 2, 4, 7), "+": (0, 2, 7, 2, 0),
}


def route_colours(count):
    """count colours far apart: hues round the circle, alternating two lightnesses."""
    colours = []
    for i in range(count):
        hue = (i * 0.61803398875) % 1.0
        light = 0.55 if i % 2 == 0 else 0.7
        r, g, b = colorsys.hls_to_rgb(hue, light, 0.9)
        colours.append((int(r * 255), int(g * 255), int(b * 255)))
    return colours


def connector_colours(count):
    """count pale colours far apart, for the connectors: hues round the circle from a quarter turn."""
    colours = []
    for i in range(count):
        r, g, b = colorsys.hls_to_rgb((0.25 + i * 0.61803398875) % 1.0, 0.85, 1.0)
        colours.append((int(r * 255), int(g * 255), int(b * 255)))
    return colours


def check_image(found, art_path=None):
    """The check image (RGBA bytes, its width and height): the art at SCALE, the art's colours dimmed, each route's
    pixels in its colour, its cells outlined in a lighter shade, its label at its anchor; each connector's pixels in a
    pale colour, its cells outlined in it and its ends' names under it; unclaimed pixels red."""
    width, height, pixels, colours = read_indexed_png(Path(art_path or MAP_ART))
    colours = list(colours) + [(0, 0, 0)] * 256
    out_w, out_h = width * SCALE, height * SCALE
    image = bytearray(out_w * out_h * 4)

    def put(x, y, colour):
        if 0 <= x < out_w and 0 <= y < out_h:
            image[(y * out_w + x) * 4:(y * out_w + x) * 4 + 4] = bytes(colour[:3]) + b"\xff"

    def block(x, y, colour):
        for dy in range(SCALE):
            for dx in range(SCALE):
                put(x * SCALE + dx, y * SCALE + dy, colour)

    def outline(cx, cy, colour):
        left, top = cx * CELL * SCALE, cy * CELL * SCALE
        size = CELL * SCALE
        for k in range(size):
            if k % 2 == 0:
                for x, y in ((left + k, top), (left + k, top + size - 1), (left, top + k), (left + size - 1, top + k)):
                    put(x, y, colour)

    def label(text, middle, top, colour):
        # A dark box behind the label, then its letters
        glyph_w = 4 * LABEL_SCALE
        left = middle - len(text) * glyph_w // 2
        for y in range(top - 1, top + 5 * LABEL_SCALE + 1):
            for x in range(left - 1, left + len(text) * glyph_w):
                put(x, y, (0, 0, 0))
        for n, char in enumerate(text):
            rows = FONT.get(char)
            if rows is None:
                continue
            for ry, bits in enumerate(rows):
                for rx in range(3):
                    if bits & (4 >> rx):
                        for sy in range(LABEL_SCALE):
                            for sx in range(LABEL_SCALE):
                                put(left + n * glyph_w + rx * LABEL_SCALE + sx, top + ry * LABEL_SCALE + sy, colour)

    for i, value in enumerate(pixels):
        base = (24, 24, 32) if value % 16 == 0 else tuple(c // 2 for c in colours[value][:3])
        block(i % width, i // width, base)
    zones = [route["zone"] for route in found["routes"]]
    palette = dict(zip(zones, route_colours(len(zones))))
    for route in found["routes"]:
        light = tuple((c + 255 * 2) // 3 for c in palette[route["zone"]])
        for cx, cy in route["cells"]:
            outline(cx, cy, light)
    pale = connector_colours(len(found["connectors"]))
    for connector, colour in zip(found["connectors"], pale):
        for cx, cy in connector["cells"]:
            outline(cx, cy, colour)
    for (x, y), zone in found["owner"].items():
        block(x, y, palette[zone])
    for connector, colour in zip(found["connectors"], pale):
        for x, y in connector["pixels"]:
            block(x, y, colour)
    for x, y in found["unclaimed"]:
        block(x, y, (255, 0, 0))
    for route in found["routes"]:
        ax, ay = route["start"] or route["anchor"]
        # In the route's colour (white for one with no line)
        label(short_name(route["zone"]), ax * SCALE, ay * SCALE - 7 * LABEL_SCALE - 2,
              palette[route["zone"]] if route["start"] else (255, 255, 255))
        # The anchor itself: a white pixel
        block(route["anchor"][0], route["anchor"][1], (255, 255, 255))
    # Under its cells, lower while it would cover another connector's
    taken = []
    for connector, colour in zip(found["connectors"], pale):
        left, top, right, bottom = box([(c[0] * CELL, c[1] * CELL) for c in connector["cells"]])
        text = "+".join(short_name(zone) for zone in connector["ends"])
        middle = (left + right + CELL) * SCALE // 2
        half = len(text) * 4 * LABEL_SCALE // 2 + 1
        y = (bottom + CELL) * SCALE + 2
        while any(middle - half < r and l < middle + half and y - 2 < b and t < y + 5 * LABEL_SCALE + 2
                  for l, t, r, b in taken):
            y += 5 * LABEL_SCALE + 3
        taken.append((middle - half, y - 2, middle + half, y + 5 * LABEL_SCALE + 2))
        label(text, middle, y, colour)
    return bytes(image), out_w, out_h


def report(found):
    """The JSON report of find_routes()."""
    return {
        "routes": [{"zone": r["zone"], "route": r["route"], "anchor": r["anchor"], "start": r["start"],
                    "pixels": r["pixels"], "cells": len(r["cells"])} for r in found["routes"]],
        "found": sum(1 for r in found["routes"] if r["cells"]),
        "connectors": [{"ends": c["ends"], "pixels": len(c["pixels"]), "box": list(box(c["pixels"])) if c["pixels"]
                        else None, "cells": [list(cell) for cell in c["cells"]], "by_hand": c["by_hand"]}
                       for c in found["connectors"]],
        "unanchored": found["unanchored"],
        "unclaimed": [{"pixels": count, "box": list(box)} for count, box in unclaimed_groups(found["unclaimed"])],
        "overrides": found["overrides"],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    check = commands.add_parser("check")
    check.add_argument("--art", type=Path)
    check.add_argument("--out", type=Path)
    args = parser.parse_args()
    try:
        found = find_routes(args.art)
    except RoutesError as error:
        print(json.dumps({"ok": False, "error": str(error)}, indent=1))
        return 1
    if args.out:
        data, width, height = check_image(found, args.art)
        args.out.write_bytes(write_rgba_png(width, height, data))
    print(json.dumps({"ok": True, **report(found)}, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
