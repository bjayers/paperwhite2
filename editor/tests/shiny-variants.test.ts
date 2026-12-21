// The alternate shiny palettes' pick (shared/shinyVariants.ts) gives tools/paperwhite2/shiny_variants.py's results on
// its vectors, and the editor's plan of a group's files (add, remove with renumbering, save) on fixtures.
import { test } from "node:test";
import assert from "node:assert/strict";
import { removable } from "../server/weather.ts";
import { addAlternate, limits, mix, pick, planSave, removeAlternate, schemaRef, shares, variantsText, weightsProblem,
  type VariantFiles } from "../shared/shinyVariants.ts";

const PIDS = [0x00000000, 0x00001200, 0x0000ab00, 0x1234ff56, 0xdeadbeef];

test("the mix matches the reference", () => {
  assert.deepEqual([0, 1, 0x4a, 0x7f, 0x80, 0xff].map(mix), [122, 192, 0, 161, 218, 1]);
  assert.equal(new Set(Array.from({ length: 256 }, (_, b) => mix(b))).size, 256);
});

test("limits, shares and picks match the reference", () => {
  const cases: [number[], number[], number[], number[]][] = [
    [[3, 1], [192], [192, 64], [1, 2, 2, 1, 1]],
    [[1, 1, 1], [85, 170], [85, 85, 86], [2, 3, 3, 1, 2]],
    [[5, 2, 1, 1], [142, 199, 227], [142, 57, 28, 29], [1, 2, 2, 1, 1]],
  ];
  for (const [weights, groupLimits, groupShares, picks] of cases) {
    assert.deepEqual(limits(weights), groupLimits, `limits of ${weights}`);
    assert.deepEqual(shares(groupLimits), groupShares, `shares of ${weights}`);
    assert.deepEqual(PIDS.map((pid) => pick(pid, groupLimits)), picks, `picks of ${weights}`);
  }
});

test("weights the build refuses are found", () => {
  assert.equal(weightsProblem([3, 1]), null);
  assert.match(weightsProblem([1])!, /2 to 4/);
  assert.match(weightsProblem([1, 1, 1, 1, 1])!, /2 to 4/);
  assert.match(weightsProblem([0, 1])!, /shiny\.pal/);
  assert.match(weightsProblem([1, 256])!, /shiny_2\.pal/);
  assert.match(weightsProblem([1.5, 1])!, /whole number/);
  // 1 against 765: shiny.pal's limit rounds down to 0, so it gets none of the byte's values
  assert.match(weightsProblem([1, 255, 255, 255])!, /shiny\.pal gets none/);
  assert.equal(weightsProblem([255, 1]), null);
});

test("the json is written as the data tools write it, its schema relative to the folder", () => {
  assert.equal(schemaRef("res/pokemon/pikachu"), "../shiny_variants.schema.json");
  assert.equal(schemaRef("res/pokemon/arceus/form_3"), "../../shiny_variants.schema.json");
  assert.equal(variantsText("res/pokemon/pikachu", [3, 1]),
    '{\n    "$schema": "../shiny_variants.schema.json",\n    "weights": [ 3, 1 ]\n}\n');
});

const F = "res/pokemon/fixture";
const pal = (n: number) => `JASC-PAL\n0100\n16\n${Array.from({ length: 16 }, (_, i) => `${n} ${i} 0\n`).join("")}`;

test("adding copies shiny.pal, up to four variants", () => {
  let state: VariantFiles = { palettes: [pal(1)], weights: null };
  state = addAlternate(state);
  assert.deepEqual(state, { palettes: [pal(1), pal(1)], weights: [1, 1] });
  state = addAlternate(addAlternate(state));
  assert.equal(state.palettes.length, 4);
  assert.deepEqual(addAlternate(state), state);
});

test("removing a middle alternate renumbers the later ones with their weights", () => {
  const state: VariantFiles = { palettes: [pal(1), pal(2), pal(3), pal(4)], weights: [5, 2, 1, 3] };
  const after = removeAlternate(state, 2);
  assert.deepEqual(after, { palettes: [pal(1), pal(3), pal(4)], weights: [5, 1, 3] });
  const plan = planSave(F, { ...state, json: variantsText(F, state.weights!) }, after);
  assert.deepEqual(plan.write.map((w) => w.path), [`${F}/shiny_2.pal`, `${F}/shiny_3.pal`, `${F}/shiny_variants.json`]);
  assert.equal(plan.write[0].text, pal(3));
  assert.equal(plan.write[1].text, pal(4));
  assert.equal(plan.write[2].text, variantsText(F, [5, 1, 3]));
  assert.deepEqual(plan.remove, [`${F}/shiny_4.pal`]);
  // shiny.pal can't be removed here
  assert.deepEqual(removeAlternate(state, 1), state);
});

test("removing the last alternate removes the json too", () => {
  const state: VariantFiles = { palettes: [pal(1), pal(2)], weights: [3, 1] };
  const after = removeAlternate(state, 2);
  assert.deepEqual(after, { palettes: [pal(1)], weights: null });
  const plan = planSave(F, { ...state, json: variantsText(F, [3, 1]) }, after);
  assert.deepEqual(plan, { write: [], remove: [`${F}/shiny_variants.json`, `${F}/shiny_2.pal`] });
});

test("saving writes only what changed, and nothing for an unchanged group", () => {
  const disk = { palettes: [pal(1), pal(2)], weights: [3, 1], json: variantsText(F, [3, 1]) };
  assert.deepEqual(planSave(F, disk, { palettes: disk.palettes, weights: disk.weights }), { write: [], remove: [] });
  assert.deepEqual(planSave(F, disk, { palettes: disk.palettes, weights: [1, 1] }).write.map((w) => w.path), [`${F}/shiny_variants.json`]);
  assert.deepEqual(planSave(F, { palettes: [pal(1)], weights: null, json: null }, { palettes: [pal(1)], weights: null }), { write: [], remove: [] });
  // A first alternate: its palette, then the json
  const first = planSave(F, { palettes: [pal(1)], weights: null, json: null }, addAlternate({ palettes: [pal(1)], weights: null }));
  assert.deepEqual(first.write.map((w) => w.path), [`${F}/shiny_2.pal`, `${F}/shiny_variants.json`]);
});

test("the server removes alternates and the json, never normal.pal or shiny.pal", () => {
  assert.ok(removable("res/pokemon/pikachu/shiny_2.pal"));
  assert.ok(removable("res/pokemon/pikachu/shiny_4.pal"));
  assert.ok(removable("res/pokemon/arceus/form_3/shiny_variants.json"));
  assert.ok(!removable("res/pokemon/pikachu/shiny.pal"));
  assert.ok(!removable("res/pokemon/pikachu/normal.pal"));
  assert.ok(!removable("res/pokemon/shiny_variants.schema.json"));
  assert.ok(!removable("res/pokemon/pikachu/musical/shiny_2.pal"));
});
