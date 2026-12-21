// The script cards' second round (docs/paperwhite2/design/script-blocks.md): the flags' and variables' usage index
// (server/refs.ts) over a scratch checkout and the real one, the counts of the cards on screen (slots.ts), the next
// free flag and variable (refs.ts), the templates (templates.ts: every one in templates.json fills, reads and
// compiles; cards made a template and dropped again), and the NPCs (npcs.ts).
import { test } from "node:test";
import assert from "node:assert/strict";
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { parseScript, type Script } from "../shared/scriptlang/lang.ts";
import { Names, compileScript, macroNames, type RefCommand, type RefGlobal, type RefMovement } from "../shared/scriptlang/translate.ts";
import { valueContext } from "../shared/scriptlang/values.ts";
import { Python } from "../server/python.ts";
import { RefIndex, codeFileRefs, eventFileRefs, scriptFileRefs } from "../server/refs.ts";
import { fromDoc, newId, toDoc, type Card, type Doc } from "../src/modules/scripts/cards.ts";
import { countDocRefs, countRefs, fillActor, mapSlots, ownSlots, speciesIn } from "../src/modules/scripts/slots.ts";
import { NEW_FLAG_RANGES, NEW_VAR_RANGES, nextFree } from "../src/modules/scripts/refs.ts";
import { chosenCards, fillTemplate, fitInto, placeholders, templateText, type Fill, type Template } from "../src/modules/scripts/templates.ts";
import { genderOfModel, modelName, selfOf, speciesOfModel } from "../src/modules/scripts/npcs.ts";

const ROOT = join(import.meta.dirname, "../..");
const constants = new Map(Object.entries(new Python(ROOT).constants()));
const json = (path: string) => JSON.parse(readFileSync(join(ROOT, path), "utf8"));
const reference = json("res/paperwhite2/scripts/commands.json").commands as RefCommand[];
const names = new Names(macroNames(readFileSync(join(ROOT, "include/asm/field_script.inc"), "utf8")), reference,
  json("res/paperwhite2/scripts/globals.json").globals as RefGlobal[], json("res/paperwhite2/scripts/movements.json").movements as RefMovement[]);
const ctx = valueContext(constants, []);
const commands = new Map(reference.map((c) => [c.macro, c]));

const FILE = `ScriptEntry Script_1
ScriptEntry Script_2
ScriptEntryEnd

Script_1:
    FlagSet 100
    FlagReset EVENT_FLAG_0x0065 // a comment after it
    VMStackPushFlag 102
    FlagSet 0x4060
    WorkSetConst 0x4061, 0x4062
    WorkSet 0x8000, 0x4063
    VMHalt

Script_2:
    WorkCmpConst 0x4061, 1
    VMHalt
`;

test("a script file's flags and variables: each argument by its kind, in its script", () => {
  const found = scriptFileRefs("res/field/scripts/x.s", FILE, commands, constants);
  const row = (kind: string, n: number) => found.filter((f) => f.kind === kind && f.n === n).map((f) => `${f.use.script}:${f.use.line}:${f.use.how}:${f.use.command}`);
  assert.deepEqual(row("flag", 100), ["1:6:set:set_flag"]);
  assert.deepEqual(row("flag", 101), ["1:7:clear:clear_flag"]);
  assert.deepEqual(row("flag", 102), ["1:8:read:store_flag"]);
  // (a flag argument from 0x4000 is the variable holding the flag)
  assert.deepEqual(row("flag", 0x4060), []);
  assert.deepEqual(row("var", 0x4060), ["1:9:read:set_flag"]);
  // (WorkSetConst writes its variable; its value, a u16, is a number even in the variables' range)
  assert.deepEqual(row("var", 0x4061), ["1:10:write:set_var_eq_val", "2:15:read:compare"]);
  assert.deepEqual(row("var", 0x4062), []);
  // (WorkSet's value may be a variable: type any)
  assert.deepEqual(row("var", 0x4063), ["1:11:read:set_var_eq_var2"]);
  assert.deepEqual(row("var", 0x8000), ["1:11:write:set_var_eq_var2"]);
});

test("the zones' events and the hack's code: NPCs' flags, triggers' variables, the constants' names", () => {
  const events = eventFileRefs("res/field/events/x.json", JSON.stringify({ npcs: [{ id: 3, flag: 200 }, { id: 4, flag: 0 }, { id: 5, flag: "EVENT_FLAG_0x00c9" }],
    triggers: [{ var: "EVENT_WORK_0x4001" }, { var: 0 }] }), constants);
  assert.deepEqual(events.map((f) => `${f.kind}:${f.n}`), ["flag:200", "flag:201", "var:16385"]);
  const code = codeFileRefs("src/paperwhite2/x.c", "x = EventWork_FlagGet(w, EVENT_FLAG_EXP_SHARE_OFF);\n#define FLAG_MAX (EVENT_FLAG_SAVED_COUNT - 1)\n", constants);
  assert.deepEqual(code.map((f) => `${f.kind}:${f.n}:${f.use.line}`), [`flag:${constants.get("EVENT_FLAG_EXP_SHARE_OFF")}:1`]);
});

test("the index: counts without the script being edited, a use's list, and a file read again when it changes", () => {
  const root = mkdtempSync(join(tmpdir(), "refs-"));
  try {
    mkdirSync(join(root, "res/field/scripts"), { recursive: true });
    mkdirSync(join(root, "res/paperwhite2/scripts"), { recursive: true });
    writeFileSync(join(root, "res/paperwhite2/scripts/commands.json"), JSON.stringify({ commands: reference }));
    writeFileSync(join(root, "res/field/scripts/x.s"), FILE);
    const index = new RefIndex(root, () => constants);
    assert.equal(index.summary().vars[0x4061], 2);
    assert.equal(index.summary({ file: "res/field/scripts/x.s", script: 1 }).vars[0x4061], 1);
    assert.equal(index.summary({ file: "res/field/scripts/x.s", script: 1 }).flags[100], undefined);
    assert.deepEqual(index.uses("flag", 101).map((u) => u.line), [7]);
    writeFileSync(join(root, "res/field/scripts/x.s"), FILE.replace("FlagSet 100", "FlagSet 103"));
    index.touched("res/field/scripts/x.s");
    assert.equal(index.summary().flags[100], undefined);
    assert.equal(index.summary().flags[103], 1);
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});

test("the index over the checkout: built in a moment, answered at once", () => {
  const index = new RefIndex(ROOT, () => constants);
  const start = performance.now();
  const all = index.summary();
  const built = performance.now() - start;
  assert.ok(Object.keys(all.flags).length > 1000, "the scripts' flags");
  assert.ok(Object.keys(all.vars).length > 200, "the scripts' variables");
  // Keldeo's flag (the hack's, 1051) is set in Pledge Grove's script and hides its NPC
  const keldeo = index.uses("flag", 1051);
  assert.ok(keldeo.some((u) => u.file === "res/field/scripts/pledge_grove.s" && u.how === "set"));
  assert.ok(keldeo.some((u) => u.how === "event"));
  const again = performance.now();
  index.summary({ file: "res/field/scripts/route_19.s", script: 3 });
  assert.ok(performance.now() - again < 50, "a question after the first is answered from memory");
  assert.ok(built < 5000, `built in ${built} ms`);
});

/** A script's doc from its text. */
const docOf = (text: string): Doc => toDoc(parseScript(text));

test("the cards' own counts: flags in conditions and commands, variables wherever they're written", () => {
  const doc = docOf(`script 1 {
    if (flag(16) == 0) {
        set_flag(16);
        var(0x4060) += 1;
    }
    if (var(0x4060) == var(0x8000)) {
        clear_flag(17);
    }
    yes_no_box(var(0x8010));
    end();
}`);
  const counts = countDocRefs(doc, names, ctx);
  assert.deepEqual(Object.fromEntries(counts), { "flag:16": 2, "var:16480": 2, "var:32768": 1, "flag:17": 1, "var:32784": 1 });
  // (an NPC, a text and a species are slots too)
  const card = docOf("script 1 {\n    say_npc(4, 12);\n}").body[0];
  assert.deepEqual(ownSlots(card, names), [{ kind: "message", text: "12" }, { kind: "actor", text: "4" }]);
});

test("a new flag and variable: the first free one in the hack's ranges, never a used, noted or taken one", () => {
  const summary = { flags: { [NEW_FLAG_RANGES[0][0]]: 3 }, vars: {} as Record<number, number> };
  const local = new Map([[`flag:${NEW_FLAG_RANGES[0][0] + 1}`, 1]]);
  const noted = { [String(NEW_FLAG_RANGES[0][0] + 2)]: "mine" };
  assert.equal(nextFree("flag", summary, local, noted), NEW_FLAG_RANGES[0][0] + 3);
  assert.equal(nextFree("flag", summary, local, noted, new Set([NEW_FLAG_RANGES[0][0] + 3])), NEW_FLAG_RANGES[0][0] + 4);
  assert.equal(nextFree("var", summary, new Map(), {}), NEW_VAR_RANGES[0][0]);
  for (const [a, b] of NEW_VAR_RANGES) assert.ok(a >= 0x4020 && b <= 0x41ae, "saved variables, past the map-local ones, never the script's own");
  // (saved flags: past the map-local ones, none a trainer's, a day's or a hidden item's, the ranges flag_usage.py prints)
  for (const [a, b] of NEW_FLAG_RANGES) {
    assert.ok(a > 0x63 && b < 0x4000, "saved, not map-local");
    for (const [x, y] of [[0x5f0, 0x91d], [0xaa0, 0xb03], [0xb04, 0xbd8]]) assert.ok(b < x || a > y, `${a.toString(16)}-${b.toString(16)} clear of ${x.toString(16)}-${y.toString(16)}`);
  }
  // Over the real index: the first free flag is one nothing uses
  const index = new RefIndex(ROOT, () => constants);
  const all = index.summary();
  const flag = nextFree("flag", all, new Map(), {})!;
  assert.equal(index.uses("flag", flag).length, 0);
});

const fill = (o: Partial<Fill> = {}): Fill => {
  let next = 2400;
  let nextVar = 0x405b;
  return { npc: 8, species: 504, newFlag: (taken) => { while (taken.has(next)) next++; return next; }, newVar: (taken) => { while (taken.has(nextVar)) nextVar++; return nextVar; }, ...o };
};
const script = (cards: Card[]): Script => fromDoc({ number: 1, body: cards, subs: [] });

test("every template of templates.json fills in, reads as cards and compiles", () => {
  const { templates } = json("res/paperwhite2/scripts/templates.json") as { templates: Template[] };
  assert.ok(templates.length >= 3);
  for (const t of templates) {
    const cards = fillTemplate(t, fill());
    assert.ok(!(cards instanceof Error), `${t.name}: ${cards instanceof Error ? cards.message : ""}`);
    // (a fragment, such as a movement, as the end of a script)
    const end: Card = { id: newId(), t: "call", name: "end", args: [] };
    assert.doesNotThrow(() => compileScript(script([...(cards as Card[]), end]), "Script_1", names, new Set(), ctx), t.name);
  }
  // A placeholder that can't be filled leaves its slot empty
  const gift = templates.find((t) => t.name === "Item gift once")!;
  const cards = fillTemplate(gift, fill({ newFlag: () => null })) as Card[];
  assert.ok(JSON.stringify(cards).includes(`"arg":""`), "the If's flag left to fill");
  assert.deepEqual(placeholders(gift.script), ["new_flag", "text"]);
});

test("cards made a template and dropped again: the NPC, the species, the texts and new flags fill in", () => {
  const doc = docOf(`script 1 {
    cry(504, 0);
    say_npc(8, 12);
    if (flag(2000) == 0) {
        set_flag(2000);
        set_flag(2001);
        var(0x4100) = 1;
    }
    apply_movement(3, [walk_up]);
}`);
  const text = templateText(doc.body, names, ctx, { npc: 8, species: 504, texts: true, flags: new Set([2000, 2001]), vars: new Set([0x4100]) });
  assert.match(text, /cry\(\$species, 0\)/);
  assert.match(text, /say_npc\(\$npc, \$text\)/);
  assert.match(text, /flag\(\$new_flag\) == 0/);
  assert.match(text, /set_flag\(\$new_flag2\)/);
  assert.match(text, /var\(\$new_var\) = 1/);
  // (another NPC stays itself)
  assert.match(text, /apply_movement\(3,/);
  const back = fillTemplate({ name: "x", script: text }, fill({ npc: 5, species: 25 })) as Card[];
  const counts = countRefs(back, names, ctx);
  assert.equal(counts.get("flag:2400"), 2);
  assert.equal(counts.get("flag:2401"), 1);
  assert.equal(counts.get("var:16475"), 1);
  const said = back.find((c) => c.t === "msgbox")!;
  assert.deepEqual(ownSlots(said, names), [{ kind: "message", text: "" }, { kind: "actor", text: "5" }]);
});

test("the cards chosen, a template fitted into a script, a new card's NPC", () => {
  const doc = docOf("script 1 {\n    lock_all();\n    face_player();\n    if (flag(1) == 0) {\n        set_flag(1);\n    }\n    unlock_all();\n    end();\n}");
  const ifCard = doc.body[1];
  const inner = (ifCard as { then: Card[] }).then[0];
  // (a block chosen with a card inside it: the block, once)
  assert.deepEqual(chosenCards(doc, new Set([inner.id, ifCard.id])).map((c) => c.id), [ifCard.id]);
  const template = fillTemplate({ name: "t", script: "lock_all();\nface_player();\nsay(1);\nunlock_all();\nend();" }, fill()) as Card[];
  // Before the script's closing cards, after its Lock: the message alone
  assert.deepEqual(fitInto(doc.body, 2, template).map((c) => c.t), ["msgbox"]);
  // In an empty script: all of it
  assert.equal(fitInto([], 0, template), template);
  // A new Move takes the NPC whose script it is; a filled one stays
  const moves: Card[] = [{ id: newId(), t: "move", name: "apply_movement", args: ["", "[]"], steps: [] }, { id: newId(), t: "move", name: "apply_movement", args: ["4", "[]"], steps: [] }];
  assert.deepEqual(fillActor(moves, names, 8).map((c) => (c as { args: string[] }).args[0]), ["8", "4"]);
  // A new interaction takes the NPC and its species (a walking Pokémon's); a species already there, or none known, stays
  const meet = (species: string): Card => ({ id: newId(), t: "interaction", actor: "", species, options: [], entries: [] });
  const met = fillActor([meet(""), meet("25")], names, 8, 504) as Extract<Card, { t: "interaction" }>[];
  assert.deepEqual(met.map((c) => [c.actor, c.species]), [["8", "504"], ["8", "25"]]);
  assert.equal((fillActor([meet("")], names, 8, null)[0] as { species: string }).species, "");
  assert.equal(mapSlots(moves, names, () => undefined), moves, "nothing changed: the same cards");
});

test("the NPCs: a model's name and species, the NPC whose script it is, a species the script gives it", () => {
  assert.equal(modelName("OBJ_CODE_YOUNGSTER"), "Youngster");
  assert.equal(modelName("OBJ_CODE_128"), "Model 128");
  assert.equal(speciesOfModel("OBJ_CODE_POKEMON_PATRAT", constants), constants.get("SPECIES_PATRAT"));
  assert.equal(speciesOfModel("OBJ_CODE_FOLLOWER_PIDOVE_FEMALE_SHINY", constants), constants.get("SPECIES_PIDOVE"));
  assert.equal(speciesOfModel("OBJ_CODE_YOUNGSTER", constants), null);
  const npcs = [{ id: 3, model: "a", zone: "z", script: 7 }, { id: 4, model: "b", zone: "z", script: 7 }];
  assert.equal(selfOf(npcs, 7, 4), 4);
  assert.equal(selfOf(npcs, 7, null), 3);
  assert.equal(selfOf(npcs, 9, 4), null);
  assert.equal(speciesIn(docOf("script 1 {\n    interaction(8, 504) {\n        entry(1) {\n            pet();\n        }\n    }\n}"), 8, ctx), 504);
  assert.equal(speciesIn(docOf("script 1 {\n    cry(25, 0);\n}"), 8, ctx), 25);
});

test("a gendered sprite's gender: a new interaction's joining gender, and a template's $gender", () => {
  assert.equal(genderOfModel("OBJ_CODE_POKEMON_VENUSAUR_FEMALE"), "female");
  assert.equal(genderOfModel("OBJ_CODE_POKEMON_GIBLE_MALE"), "male");
  assert.equal(genderOfModel("OBJ_CODE_FOLLOWER_PIDOVE_FEMALE_SHINY"), "female");
  assert.equal(genderOfModel("OBJ_CODE_POKEMON_PATRAT"), null);
  assert.equal(genderOfModel("OBJ_CODE_YOUNGSTER"), null);
  // A new interaction filled from the sprite takes its gender; one that names a gender, or a filled one, keeps its own
  const meet = (species: string, options: string[] = []): Card => ({ id: newId(), t: "interaction", actor: "", species, options, entries: [] });
  const met = fillActor([meet(""), meet("", ["stay", "male"]), meet("25")], names, 8, 3, "female") as Extract<Card, { t: "interaction" }>[];
  assert.deepEqual(met.map((c) => c.options), [["female"], ["stay", "male"], []]);
  assert.deepEqual((fillActor([meet("")], names, 8, 3, null)[0] as { options: string[] }).options, []);
  // A template: $species's interaction takes the gender, or none where the sprite has none
  const t: Template = { name: "t", script: "interaction($npc, $species, stay) {\n    entry(1) {\n        pet();\n    }\n}\nend();" };
  const female = fillTemplate(t, fill({ species: 3, gender: "female" })) as Card[];
  assert.deepEqual((female[0] as { options: string[] }).options, ["stay", "female"]);
  const plain = fillTemplate(t, fill({ species: 3, gender: null })) as Card[];
  assert.deepEqual((plain[0] as { options: string[] }).options, ["stay"]);
  // (one that names its gender keeps it)
  const named = fillTemplate({ name: "t", script: t.script.replace("stay", "male") }, fill({ gender: "female" })) as Card[];
  assert.deepEqual((named[0] as { options: string[] }).options, ["male"]);
  // Saved as a template: the sprite's gender becomes $gender, and fills back in
  const doc = docOf("script 1 {\n    interaction(8, 3, female) {\n    }\n    end();\n}");
  const text = templateText(doc.body, names, ctx, { npc: 8, species: 3, gender: "female", texts: false, flags: new Set(), vars: new Set() });
  assert.match(text, /interaction\(\$npc, \$species, \$gender\)/);
  assert.deepEqual(placeholders(text), ["npc", "species", "gender"]);
  assert.deepEqual(((fillTemplate({ name: "x", script: text }, fill({ gender: "male" })) as Card[])[0] as { options: string[] }).options, ["male"]);
  assert.deepEqual(((fillTemplate({ name: "x", script: text }, fill({ gender: null })) as Card[])[0] as { options: string[] }).options, []);
});
