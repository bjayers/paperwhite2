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
import { canDrop, containersOf, dragFolds, findCard, fromDoc, insertCard, moveCard, printDoc, problems, slotOk, toDoc, type Card, type Doc } from "../src/modules/scripts/cards.ts";
import { palette } from "../src/modules/scripts/cardLabels.ts";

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
  assert.deepEqual(doc.body.map((c) => c.t), ["talk", "if", "if", "message", "interaction", "move", "call", "interaction", "call", "call"]);
  assert.equal(printDoc(doc), SAMPLE);
});

test("while a card is dragged, only the large blocks below it fold, and never one it's in", () => {
  const doc = docOf(SAMPLE);
  const interactions = doc.body.filter((c) => c.t === "interaction").map((c) => c.id);
  const ifs = doc.body.filter((c) => c.t === "if").map((c) => c.id);
  // The first If held: both interactions are below it and fold; the Ifs never do
  assert.deepEqual([...dragFolds(doc, ifs[0])], interactions);
  // The message card held: the interaction after it folds, nothing above it does
  const message = doc.body.find((c) => c.t === "message")!.id;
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
  const say2 = idOf(doc, (c) => c.t === "call" && c.name === "say" && c.args[0] === "2");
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
  for (const key of ["move", "message:close", "if:flag", "var"]) doc = insertCard(doc, "body", at, items.get(key)!.make());
  assert.ok(problems(doc, names, ctx.messages.length).length >= 4, "the new cards' slots are to fill");
  const fill = (c: Card): Card => {
    switch (c.t) {
      case "move": return { ...c, args: ["0", c.args[1]] };
      case "message": return { ...c, args: c.args.map((a, i) => (i === 1 ? "3" : i === 2 ? "0" : a)) };
      case "if": return { ...c, cond: { k: "cmp", op: "==", l: { k: "flag", arg: "510" }, r: { k: "const", text: "1" } }, then: [{ ...items.get("say")!.make(), args: ["2"] } as Card] };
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
  assert.match(text, /\n {4}var\(0x4060\) \+= 1;\n {4}if \(flag\(510\) == 1\) \{\n {8}say\(2\);\n {4}\}\n {4}message\(MSGFILE_SCRIPT, 3, 0, 0, 0\);\n {4}wait_message\(\);\n {4}close_all_message_boxes\(\);\n {4}apply_movement\(0, \[walk_up\]\);\n/);
});
