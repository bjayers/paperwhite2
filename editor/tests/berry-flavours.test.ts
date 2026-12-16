// The berry flavour data's rules: the chart's scale, a species' entry, and the rule the schema can't say.

import assert from "node:assert/strict";
import { test } from "node:test";
import { parseJson } from "../shared/json.ts";
import { radiusShare, speciesEntry, speciesFileProblem, speciesFlavours, speciesProblem } from "../shared/berryFlavours.ts";

test("the chart's scale", () => {
  assert.equal(radiusShare(0), 0.2);
  assert.equal(radiusShare(10), 0.5);
  assert.equal(radiusShare(15), 0.6);
  assert.equal(radiusShare(20), 0.7);
  assert.equal(radiusShare(30), 0.85);
  assert.equal(radiusShare(40), 1);
  assert.equal(radiusShare(99), 1);
});

test("an empty species has no entry", () => {
  assert.equal(speciesEntry({ liked: [], disliked: null, favourite: null }), undefined);
  assert.ok(speciesEntry({ liked: ["sweet"], disliked: null, favourite: null }) instanceof Map);
});

test("the disliked flavour is not a liked one", () => {
  assert.ok(speciesProblem({ liked: ["sweet"], disliked: "sweet", favourite: null }));
  assert.equal(speciesProblem({ liked: ["sweet"], disliked: "sour", favourite: null }), null);
  const bad = parseJson('{"species": {"SPECIES_PATRAT": {"liked": ["sweet"], "disliked": "sweet"}}}');
  assert.match(speciesFileProblem(bad) ?? "", /SPECIES_PATRAT/);
  const good = parseJson('{"species": {"SPECIES_PATRAT": {"liked": ["sweet"], "disliked": "sour", "favourite": "ITEM_ORAN_BERRY"}}}');
  assert.equal(speciesFileProblem(good), null);
  assert.equal(speciesFlavours(good, "SPECIES_PATRAT").favourite, "ITEM_ORAN_BERRY");
});
