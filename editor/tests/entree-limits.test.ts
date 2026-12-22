// The Entree page's save limits (model.ts, saveLimits): the sizes read from include/constants/entralink.h as the build
// reads them, the Nightmare codex counted as tools/paperwhite2/entralink_records.py's codex() makes it (PokéStar
// Studios' species among the Nightmares), each count flagged at and past its limit, and the buff catalogue's cards.

import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { parseJson } from "../shared/json.ts";
import { isPokestarSpecies, speciesFolder } from "../shared/species.ts";
import { Python } from "../server/python.ts";
import { BUFFS, checkBuffs, readCatalogue } from "../src/modules/entree/buffs.ts";
import {
  DEFAULT_SAVE_SIZES, codexEntries, limitProblems, saveLimits, saveSizes, speciesFacts, type Enemy, type Room, type SpeciesFacts,
} from "../src/modules/entree/model.ts";

const ROOT = resolve(import.meta.dirname, "../..");
const constants = new Map(Object.entries(new Python(ROOT).constants()));

const room = (role: Room["role"], enemies: Enemy[]): Room => ({ name: "", rounds: [], role, battles: [{ id: "b", format: "single", enemies }], npcs: [] });

test("the sizes are the game's header's (include/constants/entralink.h)", () => {
  assert.deepEqual(saveSizes(constants), { battles: 1024, catches: 512, rooms: 128, bosses: 16, codex: 64, cards: 128, list: 160 });
  assert.deepEqual(saveSizes(new Map()), DEFAULT_SAVE_SIZES);
});

test("PokéStar Studios' species are 652 to 684, in pokestar/", () => {
  const giant = constants.get("SPECIES_POKESTAR_GIANT_F")!;
  assert.ok(isPokestarSpecies(giant, constants));
  assert.ok(isPokestarSpecies(constants.get("SPECIES_POKESTAR_UFO")!, constants) && isPokestarSpecies(constants.get("SPECIES_POKESTAR_SMEARGLE_2")!, constants));
  assert.ok(!isPokestarSpecies(constants.get("SPECIES_BAD_EGG")!, constants) && !isPokestarSpecies(constants.get("SPECIES_GENESECT")!, constants));
  assert.ok(!isPokestarSpecies(685, constants) && !isPokestarSpecies(687, constants));
  assert.equal(speciesFolder("SPECIES_POKESTAR_GIANT_F"), "pokestar/giant_f");
  assert.equal(speciesFolder("SPECIES_PIKACHU"), "pikachu");
  const data = JSON.parse(readFileSync(join(ROOT, "res/pokemon", speciesFolder("SPECIES_POKESTAR_GIANT_F"), "data.json"), "utf8"));
  assert.deepEqual(speciesFacts(giant, data, 1, constants), { nightmare: true, forms: 1, originalForms: 1 });
});

test("an added species is a Nightmare with pokedex false, not retired; an original one's forms past the game's are special", () => {
  assert.equal(speciesFacts(700, { pokedex: false }, 1, constants).nightmare, true);
  assert.equal(speciesFacts(700, { pokedex: false, retired: true }, 1, constants).nightmare, false);
  assert.equal(speciesFacts(700, {}, 1, constants).nightmare, false);
  assert.deepEqual(speciesFacts(483, { forms: { count: 2 } }, 1, constants), { nightmare: false, forms: 2, originalForms: 1 });
});

test("the codex: each Nightmare once whatever its forms, each special form once, the templates' too", () => {
  const facts: Record<string, SpeciesFacts> = {
    SPECIES_POKESTAR_GIANT_F: { nightmare: true, forms: 1, originalForms: 1 },
    SPECIES_DIALGA: { nightmare: false, forms: 2, originalForms: 1 },
    SPECIES_GIRATINA: { nightmare: false, forms: 2, originalForms: 2 },
    SPECIES_PIKACHU: { nightmare: false, forms: 1, originalForms: 1 },
  };
  const rooms = [room("room", [{ species: "SPECIES_POKESTAR_GIANT_F" }, { species: "SPECIES_DIALGA", form: 1 }]),
    room("boss", [{ species: "SPECIES_GIRATINA", form: 1 }, { species: "SPECIES_PIKACHU" }, { species: "SPECIES_DIALGA", form: 1 }])];
  const templates = [room("room", [{ species: "SPECIES_POKESTAR_GIANT_F" }, { species: "SPECIES_UNKNOWN_YET" }])];
  assert.deepEqual(codexEntries([...rooms, ...templates], (s) => facts[s]), { nightmares: ["SPECIES_POKESTAR_GIANT_F"], special: ["SPECIES_DIALGA form 1"] });
  const limits = saveLimits(rooms, templates, (s) => facts[s], DEFAULT_SAVE_SIZES);
  assert.deepEqual(limits.map((l) => [l.label, l.count, l.max]), [
    ["Rooms", 2, 128], ["Boss and final rooms", 1, 16], ["Nightmares and special forms", 2, 64], ["Catchable list", 0, 160]]);
});

test("each limit flagged at it and refused past it, as the build refuses", () => {
  const facts = (s: string): SpeciesFacts => ({ nightmare: s.startsWith("SPECIES_N"), forms: 1, originalForms: 1 });
  const catchable = (i: number): Enemy => ({ species: "SPECIES_PIKACHU", catch: { after: [], once: true }, progressId: i });
  const sizes = { ...DEFAULT_SAVE_SIZES, rooms: 3, bosses: 1, codex: 2, list: 2 };
  const rooms = [room("boss", [{ species: "SPECIES_N1" }, catchable(0)]), room("final", [{ species: "SPECIES_N2" }, catchable(1), catchable(1)]),
    room("room", [{ species: "SPECIES_N3" }, catchable(2)])];
  const problems = limitProblems(saveLimits(rooms, [], facts, sizes));
  assert.deepEqual(problems.map((p) => `${p.severity}: ${p.message}`), [
    "warning: Rooms: 3 of 3, the most the save holds: no more can be added.",
    "error: Boss and final rooms: 2 of 1, more than the save holds: the build refuses it.",
    "error: Nightmares and special forms: 3 of 2, more than the save holds: the build refuses it.",
    "error: Catchable list: 3 of 2, more than the save holds: the build refuses it.",
  ]);
  assert.deepEqual(limitProblems(saveLimits(rooms.slice(0, 1), [], facts, DEFAULT_SAVE_SIZES)), []);
});

test("the buff catalogue's cards against the save's compendium", () => {
  const cat = readCatalogue(parseJson(readFileSync(join(ROOT, BUFFS), "utf8")));
  const n = cat.buffs.length;
  assert.ok(!checkBuffs(cat).some((p) => /compendium/.test(p.message)));
  assert.ok(checkBuffs(cat, n).some((p) => p.severity === "warning" && p.message === `${n} cards, the most the save's buff compendium keeps: no more can be added.`));
  assert.ok(checkBuffs(cat, n - 1).some((p) => p.severity === "error" && p.message.startsWith(`${n} cards, more than the ${n - 1}`)));
});
