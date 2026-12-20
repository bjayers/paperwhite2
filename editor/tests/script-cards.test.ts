// The card editor's model (src/modules/scripts/cards.ts, docs/paperwhite2/design/script-blocks.md): every script of
// the game read as cards and put back is the same statements, printed the same, and its slots all read as filled; and
// the rules of the cards: what folds while a card is dragged, where a card may be dropped, the slots' checks.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { parseScript, printScript, type Script } from "../shared/scriptlang/lang.ts";
import { scriptBlocks, parseS } from "../shared/scriptlang/sfile.ts";
import { Names, compileScript, decompileBlock, labelUses, macroNames, replaceBlock, type RefCommand, type RefGlobal, type RefMovement } from "../shared/scriptlang/translate.ts";
import { messageIds, messageTexts, scriptBank, valueContext } from "../shared/scriptlang/values.ts";
import { Python } from "../server/python.ts";
import { afterOf, canDrop, containersOf, dragFolds, findCard, fromDoc, insertCard, moveCard, printDoc, probeWords, problems, slotOk, toDoc, withAfter, withStyle, type Card, type Doc } from "../src/modules/scripts/cards.ts";
import { INTERACT_ACTIONS, defOf, movementGroups, palette, withAction } from "../src/modules/scripts/cardLabels.ts";
import { UNDO_LIMIT, newHistory, record, travel } from "../src/modules/scripts/undo.ts";
import { highlightLang } from "../src/modules/scripts/lang.ts";
import { SHORTCUT_NAMES } from "../shared/scriptlang/shortcuts.ts";

const ROOT = join(import.meta.dirname, "../..");
const SCRIPTS = join(ROOT, "res/field/scripts");
const constants = new Map(Object.entries(new Python(ROOT).constants()));
const json = (path: string) => JSON.parse(readFileSync(join(ROOT, path), "utf8"));
const names = new Names(macroNames(readFileSync(join(ROOT, "include/asm/field_script.inc"), "utf8")),
  json("res/paperwhite2/scripts/commands.json").commands as RefCommand[], json("res/paperwhite2/scripts/globals.json").globals as RefGlobal[],
  json("res/paperwhite2/scripts/movements.json").movements as RefMovement[]);

test("every script reads as cards and back the same, and has no slot to fill", () => {
  const failures: string[] = [];
  const unfilled = new Map<string, number>();
  let count = 0;
  let cards = 0;
  for (const file of readdirSync(SCRIPTS).filter((f) => f.endsWith(".s")).sort()) {
    const text = readFileSync(join(SCRIPTS, file), "utf8");
    const lines = parseS(text);
    const uses = labelUses(lines);
    const bank = scriptBank(text);
    const bankText = bank ? readFileSync(join(ROOT, `res/text/script/${bank}.txt`), "utf8") : "";
    const ids = messageIds(bankText);
    const ctx = valueContext(constants, ids, messageTexts(bankText));
    for (const block of scriptBlocks(lines)) {
      const where = `${file} script ${block.number}`;
      let script: Script;
      try {
        script = decompileBlock(lines, block.start, block.end, block.number, names, uses, ctx);
      } catch {
        continue;
      }
      count++;
      const doc = toDoc(script);
      cards += doc.body.length;
      const back = fromDoc(doc);
      try {
        // (as plain data: the translation leaves an if's else undefined where it has none)
        assert.deepEqual(back, JSON.parse(JSON.stringify(script)));
      } catch {
        failures.push(`${where}: the cards' statements differ`);
        continue;
      }
      if (printDoc(doc) !== printScript(script)) failures.push(`${where}: the cards print differently`);
      for (const p of problems(doc, names, ids.length)) {
        const card = findCard(doc, p.id)?.card;
        const key = `${card?.t === "call" ? card.name : card?.t}: ${p.what}`;
        unfilled.set(key, (unfilled.get(key) ?? 0) + 1);
      }
    }
  }
  assert.ok(count > 3000, `only ${count} scripts`);
  assert.ok(cards > 30000, `only ${cards} cards`);
  assert.deepEqual(failures.slice(0, 20), []);
  assert.deepEqual([...unfilled].sort((a, b) => b[1] - a[1]).slice(0, 30), []);
});

/** A script's doc from its text. */
const docOf = (text: string): Doc => toDoc(parseScript(text));
const idOf = (doc: Doc, pick: (c: Card) => boolean): string => {
  const walk = (cards: Card[]): string | null => {
    for (const c of cards) {
      if (pick(c)) return c.id;
      for (const l of Object.values(c)) if (Array.isArray(l)) { const found = walk(l.filter((x) => x && typeof x === "object" && "t" in x)); if (found) return found; }
      if (c.t === "interaction") for (const e of c.entries) { const found = walk(e.body); if (found) return found; }
    }
    return null;
  };
  return walk(doc.body)!;
};

const SAMPLE = `script 1 {
    lock_all();
    face_player();
    if (flag(510) == 1) {
        say(1);
    }
    if (var(0x4060) == 2) {
        say(2);
    }
    message(MSGFILE_SCRIPT, 3, 8, 0, 0);
    wait_message();
    close_all_message_boxes();
    interaction(8, 504) {
        entry(46) {
            pet();
        }
    }
    apply_movement(2, [walk_left(2), face_right]);
    wait_movement();
    interaction(9, 505) {
        entry(47) {
            talk();
        }
    }
    unlock_all();
    end();
}
`;

test("the cards put runs together and print them back", () => {
  const doc = docOf(SAMPLE);
  assert.deepEqual(doc.body.map((c) => c.t), ["talk", "if", "if", "msgbox", "interaction", "move", "call", "interaction", "call", "call"]);
  assert.equal(printDoc(doc), SAMPLE);
});

test("while a card is dragged, only the large blocks below it fold, and never one it's in", () => {
  const doc = docOf(SAMPLE);
  const interactions = doc.body.filter((c) => c.t === "interaction").map((c) => c.id);
  const ifs = doc.body.filter((c) => c.t === "if").map((c) => c.id);
  // The first If held: both interactions are below it and fold; the Ifs never do
  assert.deepEqual([...dragFolds(doc, ifs[0])], interactions);
  // The message card held: the interaction after it folds, nothing above it does
  const message = doc.body.find((c) => c.t === "msgbox")!.id;
  assert.deepEqual([...dragFolds(doc, message)], interactions);
  // The Move (between the two) held: only the second folds
  const move = doc.body.find((c) => c.t === "move")!.id;
  assert.deepEqual([...dragFolds(doc, move)], [interactions[1]]);
  // A card inside the first interaction: its own block stays open, the second folds
  const pet = idOf(doc, (c) => c.t === "call" && c.name === "pet");
  assert.deepEqual(containersOf(doc, pet), [interactions[0]]);
  assert.deepEqual([...dragFolds(doc, pet)], [interactions[1]]);
});

test("cards move between lists, steps only between movements, and no block into itself", () => {
  let doc = docOf(SAMPLE);
  const [first] = doc.body.filter((c) => c.t === "if");
  const say2 = idOf(doc, (c) => c.t === "msgbox" && c.args[1] === "2");
  // Into the first If's branch, after its say
  doc = moveCard(doc, say2, `${first.id}/then`, 1);
  assert.equal(printDoc(doc).includes("        say(1);\n        say(2);\n"), true);
  // A step can't leave its Move, and a card can't go into a Move
  const move = doc.body.find((c) => c.t === "move")!;
  const step = (move as Extract<Card, { t: "move" }>).steps[0].id;
  assert.equal(canDrop(doc, step, "body"), false);
  assert.equal(canDrop(doc, say2, `${move.id}/steps`), false);
  // Reordered steps print in their new order
  doc = moveCard(doc, step, `${move.id}/steps`, 2);
  assert.match(printDoc(doc), /apply_movement\(2, \[face_right, walk_left\(2\)\]\);/);
  // An If can't go into its own branch
  assert.equal(canDrop(doc, first.id, `${first.id}/then`), false);
  // Moving down within a list counts the place before the move
  const ids = doc.body.map((c) => c.id);
  doc = moveCard(doc, ids[0], "body", 2);
  assert.deepEqual(doc.body.map((c) => c.id).slice(0, 3), [ids[1], ids[0], ids[2]]);
});

test("slots: flags, variables, values and lines", () => {
  assert.equal(slotOk("", "flag"), false);
  assert.equal(slotOk("510", "flag"), true);
  assert.equal(slotOk("EVENT_FLAG_0x01ec", "flag"), true);
  assert.equal(slotOk("0x4060", "var"), true);
  assert.equal(slotOk("var(0x8061)", "var"), true);
  assert.equal(slotOk("0x8062", "var"), false);
  assert.equal(slotOk("0x41ae", "var"), true);
  assert.equal(slotOk("0x41af", "var"), false);
  assert.equal(slotOk("hiker_talks", "var"), true);
  assert.equal(slotOk("12", "value"), true);
  assert.equal(slotOk("var(0x4060)", "value"), true);
  assert.equal(slotOk("1 2", "value"), false);
  assert.equal(slotOk("51", "message", 52), true);
  assert.equal(slotOk("52", "message", 52), false);
  // Empty and bad slots are problems; a Script text that doesn't parse is one too
  const doc = docOf("script 1 {\n    set_flag();\n    0x9000 = 1;\n    say(1);\n}\n");
  assert.deepEqual(problems(doc, names, 2).map((p) => p.what), ["value", "variable"]);
  const text: Doc = { ...doc, body: [...doc.body, { id: "x", t: "text", text: "asm {" }] };
  assert.equal(problems(text, names, 2).length, 3);
  // and it prints as written, so the Text view shows it
  assert.match(printDoc(text), /\n {4}asm \{\n\}/);
});

test("cards added from the search, once filled, save through the language and reopen as written", () => {
  const file = readFileSync(join(SCRIPTS, "route_19.s"), "utf8");
  const lines = parseS(file);
  const bank = scriptBank(file)!;
  const bankText = readFileSync(join(ROOT, `res/text/script/${bank}.txt`), "utf8");
  const ctx = valueContext(constants, messageIds(bankText), messageTexts(bankText));
  const block = scriptBlocks(lines).find((b) => b.number === 11)!;
  let doc = toDoc(decompileBlock(lines, block.start, block.end, 11, names, labelUses(lines), ctx));
  const items = new Map(palette(names, false).flatMap((g) => g.items).map((it) => [it.key, it]));
  // Before the script's last card (its return), a Var, an If on a flag, a message and a Move
  const at = doc.body.length - 1;
  for (const key of ["move", "msgbox:npc", "if:flag", "var"]) doc = insertCard(doc, "body", at, items.get(key)!.make());
  assert.ok(problems(doc, names, ctx.messages.length).length >= 4, "the new cards' slots are to fill");
  const fill = (c: Card): Card => {
    switch (c.t) {
      case "move": return { ...c, args: ["0", c.args[1]] };
      case "msgbox": return withAfter({ ...c, args: c.args.map((a, i) => (i === 1 ? "3" : i === 2 ? "0" : a)) }, "keep");
      case "if": return { ...c, cond: { k: "cmp", op: "==", l: { k: "flag", arg: "510" }, r: { k: "const", text: "1" } }, then: [{ ...items.get("msgbox:talk")!.make(), args: ["MSGFILE_SCRIPT", "2", "0", "0"] } as Card] };
      case "assign": return { ...c, target: "0x4060", op: "+=", value: "1" };
      default: return c;
    }
  };
  doc = { ...doc, body: doc.body.map((c, i) => (i >= at && i < at + 4 ? fill(c) : c)) };
  assert.deepEqual(problems(doc, names, ctx.messages.length), []);
  const text = printDoc(doc);
  const taken = new Set(lines.flatMap((l, i) => (l.kind === "label" && (i < block.start || i >= block.end) ? [l.name] : [])));
  const rewritten = replaceBlock(file, block.start, block.end, compileScript(parseScript(text), block.label, names, taken, ctx));
  const newLines = parseS(rewritten);
  const newBlock = scriptBlocks(newLines).find((b) => b.number === 11)!;
  assert.equal(printScript(decompileBlock(newLines, newBlock.start, newBlock.end, 11, names, labelUses(newLines), ctx)), text);
  assert.match(text, /\n {4}var\(0x4060\) \+= 1;\n {4}if \(flag\(510\) == 1\) \{\n {8}say\(2\);\n {4}\}\n {4}message\(MSGFILE_SCRIPT, 3, 0, 0, 0\);\n {4}wait_for_button\(\);\n {4}apply_movement\(0, \[walk_up\]\);\n/);
});

const bodyOf = (lines: string) => `script 1 {\n${lines.split("\n").map((l) => `    ${l}`).join("\n")}\n}\n`;
const box = (doc: Doc, n = 0) => doc.body.filter((c) => c.t === "msgbox")[n] as Extract<Card, { t: "msgbox" }>;

test("message boxes: every style, its shortcut or its command with what follows, as one card and back", () => {
  const sample = bodyOf([
    "say(3);", "say(4, 1);", "say_npc(8, 5);", "say_event(6, 1);", "say_sign(7);",
    "message2(MSGFILE_SCRIPT, 8, 0, 0);", "wait_message();", "close_all_message_boxes();",
    "message(MSGFILE_SCRIPT, 9, 3, 0, 0);", "close_all_message_boxes();",
    "angry_message(10, 2);", "wait_message();",
    "show_message_at(11, 2, 3, 4);", "close_show_message_at(4);",
    "bubble_message(12, 2);", "yes_no_box(var(0x8000));", "end();",
  ].join("\n"));
  const doc = docOf(sample);
  assert.equal(printDoc(doc), sample);
  assert.deepEqual(doc.body.map((c) => (c.t === "msgbox" ? `${c.style}:${afterOf(c)}` : c.t)),
    ["talk:close", "talk:close", "npc:close", "event:close", "sign:close", "talk:close", "npc:closenow", "shout:keep", "at:closenow", "info:none", "call", "call"]);
  // A style changed keeps its line (and its NPC or place), and is the new style's shortcut where it has one
  assert.deepEqual(fromDoc({ ...doc, body: [withStyle(box(doc), "event")] }).body, [{ k: "call", name: "say_event", args: ["3"] }]);
  assert.deepEqual(fromDoc({ ...doc, body: [withStyle(box(doc, 2), "talk")] }).body, [{ k: "call", name: "say", args: ["5"] }]);
  // What follows chosen: the commands written out where the shortcut no longer says it
  assert.deepEqual(fromDoc({ ...doc, body: [withAfter(box(doc), "keep")] }).body,
    [{ k: "call", name: "message2", args: ["MSGFILE_SCRIPT", "3", "0", "0"] }, { k: "call", name: "wait_for_button", args: [] }]);
  assert.deepEqual(fromDoc({ ...doc, body: [withAfter(withAfter(box(doc), "none"), "close")] }).body, [{ k: "call", name: "say", args: ["3"] }]);
  // A sign waits itself: kept open is no close; a box at a place's close names its window
  assert.deepEqual(fromDoc({ ...doc, body: [withAfter(box(doc, 4), "keep")] }).body, [{ k: "call", name: "bordered_message", args: ["7", "2"] }]);
  assert.deepEqual(fromDoc({ ...doc, body: [withAfter(box(doc, 8), "close")] }).body.map((s) => (s as { name: string }).name), ["show_message_at", "wait_message", "close_show_message_at"]);
});

test("run script, wild battles and the Interact actions read as their own cards", () => {
  const sample = bodyOf([
    "Script_8();", "goto Script_2;", "wild(504, four_fifths_lead) {", "    on caught {", "        set_flag(513);", "    }", "}",
    "interact(INTERACT_ACTION_EMOTE, 8, INTERACT_EMOTE_HAPPY, var(0x800c));", "get_pokemon_param(var(0x8009), 0, 158);", "end();",
  ].join("\n"));
  const doc = docOf(sample);
  assert.equal(printDoc(doc), sample);
  assert.deepEqual(doc.body.slice(0, 2).map((c) => c.t === "run" && `${c.label}:${c.jump}`), ["Script_8:false", "Script_2:true"]);
  const wild = doc.body[2] as Extract<Card, { t: "wild" }>;
  assert.deepEqual([wild.species, wild.level, wild.flags, wild.won.length, wild.caught.length, wild.ran.length], ["504", "four_fifths_lead", "1", 0, 1, 0]);
  assert.deepEqual([...dragFolds(doc, doc.body[0].id)], [wild.id]);
  assert.equal(defOf(doc.body[3]), INTERACT_ACTIONS.INTERACT_ACTION_EMOTE);
  // Another action keeps the NPC, the rest its usual values
  assert.deepEqual(withAction((doc.body[3] as { args: string[] }).args, "INTERACT_ACTION_GET_MOOD"), ["INTERACT_ACTION_GET_MOOD", "8", "0", ""]);
  assert.ok(defOf(doc.body[4])?.slots?.[2]);
  // A new run card's script and a wild battle's species are slots to fill
  const items = new Map(palette(names, false).flatMap((g) => g.items).map((it) => [it.key, it]));
  const blank = insertCard(insertCard(doc, "body", 0, items.get("run")!.make()), "body", 0, items.get("wild")!.make());
  assert.deepEqual(problems(blank, names).map((p) => p.what).sort(), ["script", "species"]);
});

test("the movement steps' picker has every action of the reference, grouped", () => {
  const groups = movementGroups(names);
  assert.equal(groups.flatMap((g) => g.items).length, names.movements.size);
  const titles = groups.map((g) => g.title);
  for (const t of ["Walk", "Run", "Face", "Jump and hop", "Emotes", "Pauses"]) assert.ok(titles.includes(t), t);
  assert.ok(groups.find((g) => g.title === "Emotes")!.items.some((m) => m.value === "emote_exclamation"));
  assert.equal(titles[titles.length - 1], "Unnamed");
});

test("the Text view knows the blocks' words: none of an interaction's or a wild battle's is unknown", () => {
  const known = (name: string) => names.toMacro.has(name) || names.globals.has(name) || SHORTCUT_NAMES.has(name);
  const text = `script 1 {
    interaction(8, 504, stay, like_talk) {
        entry(46) {
            pet();
            leave;
        }
        on feed {
            feed();
            run_off();
            battle();
            talk();
        }
    }
    wild(504, four_fifths_lead) {
        on won {
            end();
        }
        on ran {
            no_such_command();
        }
    }
}`;
  const unknown = text.split("\n").flatMap((l) => highlightLang(l, known).filter((s) => s.kind === "unknown").map((s) => s.text));
  assert.deepEqual(unknown, ["no_such_command"]);
  const kinds = new Map(highlightLang("        on caught {", known).map((s) => [s.text, s.kind]));
  assert.equal(kinds.get("caught"), "directive");
  const keyword = highlightLang("    wild(1, 2) {", known)[1].kind;
  for (const word of ["trainer", "item_gift", "pokemon_gift"]) assert.equal(highlightLang(`    ${word}(1, 2);`, known)[1].kind, keyword, word);
});

test("Ask, choice lists, conditions in words, trainer battles and gifts: the game's statements read as their cards and back", () => {
  const sample = bodyOf([
    "message(MSGFILE_SCRIPT, 3, 8, 0, 0);", "yes_no_box(var(0x8010));", "if (var(0x8010) == 0) {", "    say(4);", "} else {", "    say(5);", "}",
    "event_grey_message(6, 2);", "yes_no_box(var(0x8020));", "close_event_grey_message();", "if (var(0x8020) == 1) {", "    say(7);", "}",
    "menu(31, 1, 0, 1, var(0x8021)) {", "    option(8, 0);", "    option(9, 1);", "    option(10, 2);", "}",
    "switch (var(0x8021)) {", "    case 0 {", "        say(4);", "    }", "    case 2 {", "        say(5);", "    }", "    else {", "        say(6);", "    }", "}",
    "check_item_bag_number(ITEM_POTION, 2, var(0x8010));", "if (var(0x8010) == 1) {", "    say(4);", "}",
    "poke_party_get_count_by_species(25, var(0x8010));", "if (var(0x8010) == 0) {", "    say(5);", "}",
    "store0x_d2(var(0x8009));", "if (var(0x8009) != 3) {", "    say(6);", "}",
    "trainer(TRAINER_RIVAL) {", "    on won {", "        set_flag(513);", "    }", "}",
    "item_gift(638, 1);", "pokemon_gift(133, 10, 0, 2);", "end();",
  ].join("\n"));
  const doc = docOf(sample);
  assert.equal(printDoc(doc), sample);
  assert.deepEqual(doc.body.map((c) => c.t), ["ask", "ask", "choice", "if", "if", "if", "trainer", "item_gift", "pokemon_gift", "call"]);
  const [first, second] = doc.body as Extract<Card, { t: "ask" }>[];
  assert.equal(first.question?.style, "npc");
  assert.deepEqual([first.yes.length, first.no.length, first.close], [1, 1, undefined]);
  // (an if on 1 is No's: its else, had it one, would be Yes)
  assert.deepEqual([second.question?.style, second.close?.name, second.test, second.yes.length, second.no.length], ["event", "close_event_grey_message", "==1", 0, 1]);
  const choice = doc.body[2] as Extract<Card, { t: "choice" }>;
  assert.deepEqual(choice.options.map((o) => [o.value, o.body.length, !!o.noCase]), [["0", 1, false], ["1", 0, true], ["2", 1, false]]);
  assert.deepEqual(doc.body.slice(3, 6).map((c) => { const i = c as Extract<Card, { t: "if" }>; return probeWords(i.probe!, i.cond); }),
    [{ key: "item", holds: true }, { key: "species", holds: false }, { key: "season", holds: false, season: "3" }]);
  // An option given cards gets its own case; Yes given cards on the second Ask makes the if's else
  const edited = { ...doc, body: doc.body.map((c, i) => (i === 1 ? { ...second, yes: docOf(bodyOf("say(9);")).body } : i === 2 ? { ...choice, options: choice.options.map((o) => ({ ...o, body: docOf(bodyOf("say(9);")).body })) } : c)) };
  const text = printDoc(edited);
  assert.match(text, /if \(var\(0x8020\) == 1\) \{\n {8}say\(7\);\n {4}\} else \{\n {8}say\(9\);\n {4}\}/);
  assert.match(text, /case 1 \{\n {12}say\(9\);/);
  assert.deepEqual(docOf(text).body.map((c) => c.t), doc.body.map((c) => c.t));
});

test("the new blocks from the search, once filled, save through the language and reopen as the same cards", () => {
  const items = new Map(palette(names, false).flatMap((g) => g.items).map((it) => [it.key, it]));
  const keys = ["ask", "choice", "trainer", "gift:item", "gift:pokemon", "if:item", "if:species", "if:season"];
  let doc: Doc = { number: 1, body: [docOf(bodyOf("end();")).body[0]], subs: [] };
  for (const key of [...keys].reverse()) doc = insertCard(doc, "body", 0, items.get(key)!.make());
  assert.deepEqual(problems(doc, names, 20).map((p) => p.what).sort(),
    ["item", "item_id", "line_number", "option's text", "option's text", "species", "trainer", "value"]);
  const say = (n: number) => docOf(bodyOf(`say(${n});`)).body;
  const fill = (c: Card): Card => {
    switch (c.t) {
      case "ask": return { ...c, question: { ...c.question!, args: ["MSGFILE_SCRIPT", "3", "0", "0"] }, no: say(4) };
      case "choice": return { ...c, options: c.options.map((o, n) => ({ ...o, line: String(5 + n), body: n ? say(7) : [] })), else: say(8) };
      case "trainer": return { ...c, trainer: "TRAINER_RIVAL", won: say(9) };
      case "item_gift": return { ...c, item: "ITEM_POTION", noRoom: say(10) };
      case "pokemon_gift": return { ...c, args: c.args.map((a, n) => (n === 0 ? "133" : a)) };
      case "if": return { ...c, probe: { ...c.probe!, args: c.probe!.args.map((a, n) => (a === "" ? (c.probe!.name === "store0x_d2" ? a : n === 0 ? (c.probe!.name === "check_item_bag_number" ? "ITEM_POTION" : "25") : a) : a)) }, then: say(11) };
      default: return c;
    }
  };
  doc = { ...doc, body: doc.body.map(fill) };
  assert.deepEqual(problems(doc, names, 20), []);
  const text = printDoc(doc);
  const ctx = valueContext(constants, Array.from({ length: 20 }, (_, i) => `Text_${i}`));
  const out = compileScript(parseScript(text), "Script_1", names, new Set(), ctx);
  const lines = parseS(["    ScriptEntry Script_1", "", ...out].join("\n"));
  const back = decompileBlock(lines, 2, lines.length, 1, names, labelUses(lines), ctx);
  assert.equal(printScript(back), text);
  assert.deepEqual(toDoc(back).body.map((c) => c.t), ["ask", "choice", "trainer", "item_gift", "pokemon_gift", "if", "if", "if", "call"]);
  // (a new Ask whose Yes is empty tests No first, so it has no empty part)
  assert.match(text, /yes_no_box\(var\(0x800c\)\);\n {4}close_message_box\(\);\n {4}if \(var\(0x800c\) != 0\) \{\n {8}say\(4\);/);
});

test("the bank's short labels: each command by its name in the script language", () => {
  const items = palette(names, false).flatMap((g) => g.items);
  for (const it of items) assert.ok(it.code.trim(), `${it.key}: no name`);
  const code = new Map(items.map((it) => [it.key, it.code]));
  assert.equal(code.get("set_flag"), "set_flag");
  assert.equal(code.get("msgbox:talk"), "say");
  assert.equal(code.get("move"), "apply_movement");
  assert.equal(code.get("gift:item"), "item_gift");
  assert.equal(code.get("interaction"), "interaction");
  // (a command or a global by its own name, as the Text view writes it)
  for (const it of items) { const c = it.make(); if (c.t === "call" && c.name === it.key) assert.equal(it.code, it.key); }
});

test("undo: each edit a step with the cards chosen then, one typing or drag one step, redo gone after an edit", () => {
  const h = newHistory<string>("a");
  assert.equal(record(h, "a", ["x"], null), true);
  // (a typing in one field: one step, however many edits)
  assert.equal(record(h, "b", [], "field:1:c"), true);
  assert.equal(record(h, "bb", [], "field:1:c"), false);
  assert.equal(record(h, "bbb", [], "field:1:c"), false);
  // (the field again after leaving it: a new step)
  assert.equal(record(h, "bbbb", [], "field:2:c"), true);
  assert.deepEqual(h.undo.map((s) => s.doc), ["a", "b", "bbbb"]);
  const back = travel(h, "now", ["y"], true)!;
  assert.deepEqual(back, { doc: "bbbb", selected: [] });
  assert.deepEqual(h.redo, [{ doc: "now", selected: ["y"] }]);
  assert.deepEqual(travel(h, "bbbb", [], false), { doc: "now", selected: ["y"] });
  travel(h, "now", [], true);
  // An edit after an undo: nothing to redo
  record(h, "bbbb", [], null);
  assert.deepEqual(h.redo, []);
  assert.equal(travel(newHistory<string>(""), "x", [], true), null);
  // (the oldest steps go past the limit)
  const long = newHistory<number>("");
  for (let i = 0; i < UNDO_LIMIT + 5; i++) record(long, i, [], null);
  assert.equal(long.undo.length, UNDO_LIMIT);
  assert.equal(long.undo[0].doc, 5);
});
