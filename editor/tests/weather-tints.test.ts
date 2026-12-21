// The Weather Editor's Tints page logic (src/modules/weather/tints.ts) on the real res/paperwhite2/field_tints/tints.json
// and the real sources, read only: the list writes back byte for byte, a fog's settings and a flat tint's lack of them,
// the slots after a move or a removal, the references in data files that follow a tint, and which lines of code name
// one tint (not the ranges and the definitions).
import { test } from "node:test";
import assert from "node:assert/strict";
import { globSync, readFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { detectLayout, fileText, parseJson, setIn, type JsonValue } from "../shared/json.ts";
import {
  TINTS, codeUses, dsColour, moveSlots, readTints, removeSlots, tintRefs, tintSlot, tintWeather, tinted, tintsValue, type Tint,
} from "../src/modules/weather/tints.ts";

const ROOT = resolve(import.meta.dirname, "../..");

test("the tints read and write back byte for byte, as the data tools write them", () => {
  const text = readFileSync(join(ROOT, TINTS), "utf8");
  const data = parseJson(text);
  const tints = readTints(data);
  assert.ok(tints.length > 0);
  const layout = detectLayout(text, data);
  assert.ok(layout, "a known layout");
  assert.equal(fileText(setIn(data, ["tints"], tintsValue(tints)), layout!), text);
});

test("a flat tint drops a fog's settings; a fog keeps them only when set", () => {
  const fog: Tint = { name: "f", color: [1, 2, 3], strength: 50, style: "fog", fog_shift: 6, fog_offset: 100 };
  const plain = (t: Tint) => JSON.parse(fileText(tintsValue([t])))[0];
  assert.deepEqual(Object.keys(plain(fog)), ["name", "color", "strength", "style", "fog_shift", "fog_offset"]);
  assert.deepEqual(Object.keys(plain({ ...fog, style: "flat" })), ["name", "color", "strength", "style"]);
  assert.deepEqual(Object.keys(plain({ ...fog, fog_shift: undefined })), ["name", "color", "strength", "style", "fog_offset"]);
});

test("a move and a removal give each tint its new slot", () => {
  assert.deepEqual([...moveSlots(4, 2, 3)].sort((a, b) => a[0] - b[0]), [[1, 1], [2, 3], [3, 2], [4, 4]]);
  assert.deepEqual([...moveSlots(4, 4, 1)].sort((a, b) => a[0] - b[0]), [[1, 2], [2, 3], [3, 4], [4, 1]]);
  assert.deepEqual([...removeSlots(4, 2)], [[1, 1], [2, null], [3, 2], [4, 3]]);
  assert.equal(tintSlot(tintWeather(9)), 9);
  assert.equal(tintSlot("WEATHER_TINT_9"), null, "the Entralink's own tints aren't custom ones");
});

test("references in data: every tint constant, and a zone header's number", () => {
  const run = parseJson(readFileSync(join(ROOT, "res/paperwhite2/entralink/run.json"), "utf8"));
  const refs = tintRefs(run);
  assert.ok(refs.length >= 3);
  for (const r of refs) {
    let v: JsonValue = run;
    for (const k of r.at) v = (v instanceof Map ? v.get(k as string) : (v as JsonValue[])[k as number]) as JsonValue;
    assert.equal(v, tintWeather(r.slot));
  }
  const zone = parseJson('{ "weather": 21, "other": 21, "list": [ "WEATHER_CUSTOM_TINT_2" ] }');
  assert.deepEqual(tintRefs(zone, { key: "weather", first: 19, count: 12 }),
    [{ at: ["weather"], slot: 3, numeric: true }, { at: ["list", 0], slot: 2, numeric: false }]);
  assert.deepEqual(tintRefs(parseJson('{ "weather": 3 }'), { key: "weather", first: 19, count: 12 }), []);
});

test("code: only the lines that name one tint count, not ranges, comments or the list of every slot", () => {
  const matches = ["src", "include"].flatMap((dir) => globSync(`${dir}/**/*.{c,h}`, { cwd: ROOT })).flatMap((path) =>
    readFileSync(join(ROOT, path), "utf8").split("\n").flatMap((text, i) => (/WEATHER_CUSTOM_TINT_\d+/.test(text) ? [{ path, line: i + 1, text }] : [])));
  assert.ok(matches.length > 5, "the scan found the sources");
  const uses = codeUses(matches);
  // The Entralink hub's fogs name tints 7 to 9 by slot; the rest are ranges, comments and definitions
  assert.ok(uses.length > 0 && uses.every((u) => u.path.endsWith("paperwhite2_entralink_progress.c")), JSON.stringify(uses));
  assert.deepEqual([...new Set(uses.flatMap((u) => u.slots))].sort(), [7, 8, 9]);
  assert.deepEqual(codeUses([{ path: "a.c", line: 1, text: "if (w >= WEATHER_CUSTOM_TINT_1) // WEATHER_CUSTOM_TINT_4" }]), []);
});

test("the preview rounds the colour as the DS does and mixes it in by strength", () => {
  assert.deepEqual(dsColour([216, 56, 144]), [213, 57, 148]);
  const flat: Tint = { name: "", color: [0, 0, 0], strength: 50, style: "flat" };
  assert.deepEqual(tinted([200, 100, 0], flat, 0), [100, 50, 0]);
  assert.deepEqual(tinted([200, 100, 0], flat, 1), [100, 50, 0], "flat: every depth alike");
  const fog = { ...flat, style: "fog", strength: 100 };
  assert.deepEqual(tinted([200, 100, 0], fog, 0), [100, 50, 0], "fog: half at the player");
  assert.deepEqual(tinted([200, 100, 0], fog, 1), [0, 0, 0], "the whole far off");
});
