// The Roamers page, the Conditions page and the follower camera fixes in the zone header: their files round-trip and
// validate after an edit, the roamers' icons read map_roamers.png as tools/paperwhite2/cgear_pages.py does (the cells,
// a palette a roamer with its colour in index 1), the route graph's checks match roamers.py's, the conditions' names
// match the build's (conditions.py's script header and tile names, its zone groups), and the camera fixes' rules
// match following_camera_fixes.py's. res/ is only read; the build's tools write only to a scratch folder.
import { test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtempSync, readFileSync, readdirSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { detectLayout, fileText, parseJson, setIn, toPlain, fromPlain } from "../shared/json.ts";
import { schemaPart, validate, type Schema } from "../shared/schema.ts";
import { Python } from "../server/python.ts";
import { readIndexedPng } from "../src/modules/palettes/png.ts";
import {
  ROAMERS_PATH, ROUTES_PATH, ROUTE_TOKEN, SHEET_PATH, cellRect, cellRgba, graphProblems, hintLengthMax, hintParts, hintProblems,
  iconProblems, linked, roamerCell, roamerPalette,
  setLink, sheetLayout, withoutRoute, type RoamerInfo, type RouteEntry,
} from "../src/modules/roamers/model.ts";
import {
  FIELD_MAP_HEADER, SCRIPT_CONDITIONS_PATH, ZONE_GROUPS_PATH, groupZones, renameInRules, renameKey, scriptConstant, tileNames,
} from "../src/modules/conditions/model.ts";
import { CAMERAS_PATH, FIXES_PATH, fixProblems, zonesUsing, type CameraFix, type CameraSetup } from "../src/modules/overworld/cameraFixes.ts";

const ROOT = resolve(import.meta.dirname, "../..");
const read = (path: string) => readFileSync(join(ROOT, path), "utf8");
const constants = new Map(Object.entries(new Python(ROOT).constants()));
const python = (code: string) => execFileSync("python3", ["-c", `import sys; sys.path.insert(0, ${JSON.stringify(ROOT)})\n${code}`], { cwd: ROOT, encoding: "utf8" });

const roamersSchema = JSON.parse(read("res/paperwhite2/roamers/roamers.schema.json")) as Schema;
const roamersText = read(ROAMERS_PATH);
const roamers = parseJson(roamersText);
const errorsOf = (data: ReturnType<typeof parseJson>, schema: Schema) => validate(data, schema, constants).map((e) => `${e.path.join(".")}: ${e.message}`);

async function sheet() {
  const bytes = readFileSync(join(ROOT, SHEET_PATH));
  return readIndexedPng(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength) as ArrayBuffer);
}

const infos = (): RoamerInfo[] => (toPlain(roamers) as { roamers: { name: string; species: string; group: string; icon?: { cell: number; colour: number } }[] })
  .roamers.map((r) => ({ name: r.name, species: r.species, group: r.group, icon: r.icon ?? null }));

test("roamers.json and routes.json are written back as they are, and an icon edit validates", () => {
  assert.ok(detectLayout(roamersText, roamers));
  assert.deepEqual(errorsOf(roamers, roamersSchema), []);
  const edited = setIn(roamers, ["roamers", 0, "icon", "colour"], 6);
  assert.deepEqual(errorsOf(edited, roamersSchema), []);
  assert.equal(fileText(edited).split("\n").filter((l, i) => l !== fileText(roamers).split("\n")[i]).length, 1);
  assert.notDeepEqual(errorsOf(setIn(roamers, ["roamers", 0, "icon", "colour"], 1), roamersSchema), [], "index 1 is the shape, not a colour");
  assert.notDeepEqual(errorsOf(setIn(roamers, ["roamers", 0, "icon"], undefined), roamersSchema), [], "every roamer has an icon");
  const routesText = read(ROUTES_PATH);
  const routes = parseJson(routesText);
  assert.ok(detectLayout(routesText, routes));
  assert.deepEqual(errorsOf(routes, JSON.parse(read("res/paperwhite2/roamers/routes.schema.json")) as Schema), []);
});

test("the gates' boards' hints: an edit validates, and the page's checks and chips are roamers.py's", () => {
  const edited = setIn(roamers, ["roamers", 0, "hints", 0], `◆ Hail on ${ROUTE_TOKEN}!`);
  assert.deepEqual(errorsOf(edited, roamersSchema), []);
  const pattern = schemaPart(roamersSchema, "/$defs/roamer/properties/hints/items").pattern;
  assert.equal(hintLengthMax(pattern), 100);
  assert.notDeepEqual(errorsOf(setIn(roamers, ["roamers", 0, "hints", 0], "x".repeat(101)), roamersSchema), [], "too long");
  assert.notDeepEqual(errorsOf(setIn(roamers, ["roamers", 0, "hints", 0], ""), roamersSchema), [], "empty");
  assert.deepEqual(hintParts(`On ${ROUTE_TOKEN}, then ${ROUTE_TOKEN}`),
    [{ kind: "text", text: "On " }, { kind: "route" }, { kind: "text", text: ", then " }, { kind: "route" }]);
  const samples = ["On {route}!", "{0100:1} and \\{route\\}", "On {place}", "On {route", "Two\nlines"];
  const built = JSON.parse(python(`import json\nfrom tools.paperwhite2 import roamers\nfrom tools.data.datajson import DataError
out = []
for text in json.loads(${JSON.stringify(JSON.stringify(samples))}):
    try:
        roamers.hint_line(text, "test"); out.append(True)
    except DataError:
        out.append(False)
print(json.dumps(out))`));
  assert.deepEqual(samples.map((s) => hintProblems(s).length === 0), built);
});

test("the roamers' icons read map_roamers.png as the build does", async () => {
  const image = await sheet();
  const layout = sheetLayout(image);
  assert.ok(layout);
  // The build's own layout of the sheet and each roamer's colour (cgear_pages.py's roamer_layout and roamer_icons)
  const built = JSON.parse(python([
    "from tools.paperwhite2 import cgear_pages as c",
    "from tools.data.nitro_2d import read_indexed_png",
    "w, h, px, _ = read_indexed_png(c.ART / c.ROAMERS_PNG)",
    "size, cells, shapes = c.roamer_layout(w, h, px)",
    "icons = c.roamer_icons()",
    "import json; print(json.dumps({'size': size, 'cells': cells, 'shapes': shapes, 'colours': [icons[n][0] for n, _ in c.roamers()]}))",
  ].join("\n"))) as { size: number; cells: number; shapes: number[]; colours: number[] };
  assert.equal(layout.size, built.size);
  assert.equal(layout.cells, built.cells);
  const list = infos();
  const groups = (toPlain(roamers) as { groups: string[] }).groups;
  assert.deepEqual(list.map((r) => roamerCell(layout, r.icon, groups.indexOf(r.group))), built.shapes);
  assert.deepEqual(list.map((r) => r.icon!.colour), built.colours);
  assert.deepEqual(iconProblems(layout, list), []);
  // A roamer's palette is the sheet's with its colour in index 1, and its cell has pixels
  const palette = roamerPalette(image.colors, 6);
  assert.deepEqual(palette[1], image.colors[6]);
  assert.deepEqual(palette[8], image.colors[8]);
  assert.ok(cellRgba(image, cellRect(layout, 0), palette).some((v, i) => i % 4 === 3 && v === 255));
  // A cell past the sheet's is the build's error
  const far = list.map((r, i) => (i ? r : { ...r, icon: { cell: 8, colour: 2 } }));
  assert.match(iconProblems(layout, far).join(" "), /cell 8 isn't in the sheet/);
  // The old 64 by 32 sheet without its second row gives each roamer its group's silhouette; other sizes are refused
  const old = { width: 64, height: 32, depth: 8, pixels: new Uint8Array(64 * 32), colors: image.colors };
  assert.equal(sheetLayout(old)?.byGroup, true);
  old.pixels[16 * 64 + 3] = 1;
  assert.deepEqual([sheetLayout(old)?.byGroup, sheetLayout(old)?.size, sheetLayout(old)?.top], [false, 8, 16]);
  assert.equal(sheetLayout({ ...old, width: 30, height: 8 }), null);
});

test("the route graph's checks match roamers.py's, and its edits keep links on one side", () => {
  const routes = (toPlain(parseJson(read(ROUTES_PATH))) as { routes: RouteEntry[] }).routes;
  assert.deepEqual(graphProblems(routes), []);
  python("from tools.paperwhite2 import roamers as r; r.graph()");
  const [a, b] = [routes[0].place, routes[routes.length - 1].place];
  const added = setLink(routes, a, b, true);
  assert.ok(linked(added, a, b));
  assert.equal(added.filter((r) => r.links.includes(a) || r.links.includes(b)).length >= 1, true);
  assert.deepEqual(setLink(added, a, b, true), added, "a link is listed once");
  assert.ok(!linked(setLink(added, b, a, false), a, b));
  // Cutting a route out leaves the ones beyond it unreachable when it was their only way in
  const chain: RouteEntry[] = [{ place: "A", links: ["B"] }, { place: "B", links: ["C"] }, { place: "C", links: [] }];
  assert.deepEqual(graphProblems(chain), []);
  assert.match(graphProblems(withoutRoute(chain, "B")).join(" "), /C can't be reached from A/);
  assert.match(graphProblems([...chain, { place: "D", links: ["E"] }]).join(" "), /isn't one of the routes/);
});

test("the conditions' names are the build's", () => {
  const scratch = mkdtempSync(join(tmpdir(), "conditions-test-"));
  const header = join(scratch, "script_conditions.h");
  execFileSync("python3", ["tools/paperwhite2/conditions.py", "script-header", header], { cwd: ROOT });
  const built = [...readFileSync(header, "utf8").matchAll(/#define (SCRIPT_CONDITION_\w+) \d+/g)].map((m) => m[1]).filter((n) => n !== "SCRIPT_CONDITION_COUNT");
  const rules = (toPlain(parseJson(read(SCRIPT_CONDITIONS_PATH))) as { rules: { name: string }[] }).rules;
  assert.deepEqual(rules.map((r) => scriptConstant(r.name)), built);
  assert.equal(scriptConstant("Lead Lv 20+"), "SCRIPT_CONDITION_LEAD_LV_20");
  // The tile classes and flags, as conditions.py's tile_names() reads field_map.h
  const names = tileNames(read(FIELD_MAP_HEADER).split("\n"));
  const fromBuild = JSON.parse(python("from tools.paperwhite2 import conditions as c; import json; cl, fl = c.tile_names(); print(json.dumps([sorted(cl), sorted(fl)]))")) as [string[], string[]];
  assert.deepEqual([[...names.classes].sort(), [...names.flags].sort()], fromBuild);
});

test("a zone group's zones are the build's, and renames keep the file's order", () => {
  const schema = schemaPart(JSON.parse(read("res/paperwhite2/conditions/condition.schema.json")) as Schema, "/$defs/zone_groups");
  const text = read(ZONE_GROUPS_PATH);
  const data = parseJson(text);
  assert.ok(detectLayout(text, data));
  assert.deepEqual(errorsOf(data, schema), []);
  const parents = new Map<string, string>();
  for (const name of readdirSync(join(ROOT, "res/field/zones")).filter((n) => n.endsWith(".json") && !n.endsWith(".schema.json"))) {
    const header = JSON.parse(read(`res/field/zones/${name}`)) as { parent?: unknown };
    if (typeof header.parent === "string") parents.set(`ZONE_${name.replace(/\.json$/, "").toUpperCase()}`, header.parent);
  }
  const groups = toPlain(data) as { groups: Record<string, { parent?: string[]; zones?: string[] }> };
  const built = JSON.parse(python("from tools.paperwhite2 import conditions as c; import json; print(json.dumps({k: len(v) for k, v in c.zone_groups().items()}))")) as Record<string, number>;
  for (const [name, group] of Object.entries(groups.groups)) assert.equal(groupZones(group, parents).length, built[name], name);
  const renamed = renameKey(new Map([["a", 1], ["b", 2], ["c", 3]]), "b", "x");
  assert.deepEqual([...renamed.keys()], ["a", "x", "c"]);
  const rules = [{ name: "r", when: { zone_group: ["castelia", "other"] } }, { name: "s", when: { season: ["spring"] } }];
  const next = renameInRules(rules, "zone_group", "castelia", "castelia_city");
  assert.deepEqual(next[0].when.zone_group, ["castelia_city", "other"]);
  assert.equal(next[1], rules[1], "an untouched rule stays the same object");
  assert.deepEqual(errorsOf(setIn(data, ["groups", "new_group"], fromPlain({ zones: ["ZONE_ROUTE_1"] })), schema), []);
});

test("the follower camera fixes' rules are the packer's", () => {
  const text = read(FIXES_PATH);
  const data = parseJson(text);
  assert.ok(detectLayout(text, data));
  const fixes = (toPlain(data) as { fixes: CameraFix[] }).fixes;
  const cameras = (JSON.parse(read(CAMERAS_PATH)) as { cameras: CameraSetup[] }).cameras;
  for (const fix of fixes) assert.deepEqual(fixProblems(fix, cameras[fix.setup], cameras.length), [], `setup ${fix.setup}`);
  execFileSync("python3", ["tools/paperwhite2/following_camera_fixes.py", "--check"], { cwd: ROOT });
  const zBuffered = fixes.find((f) => f.z_buffer)!;
  assert.match(fixProblems({ ...zBuffered, w_pull: 0.01 }, cameras[zBuffered.setup], cameras.length).join(" "), /stays W-buffered/);
  assert.match(fixProblems({ ...zBuffered, scale_offset: false, offset_scale: 0.5 }, cameras[zBuffered.setup], cameras.length).join(" "), /needs scale_offset/);
  assert.match(fixProblems({ setup: cameras.length, z_buffer: false, near: null, scale_offset: false }, undefined, cameras.length).join(" "), /isn't in/);
  assert.deepEqual(zonesUsing([{ zone: "ZONE_B", camera: 3 }, { zone: "ZONE_A", camera: 3 }, { zone: "ZONE_C", camera: 4 }], 3), ["ZONE_A", "ZONE_B"]);
});
