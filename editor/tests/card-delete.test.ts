// Delete on the cards chosen (src/modules/scripts/cards.ts's removeCards): every chosen card out, a block's cards with
// it, as one step of the undo (undo.ts).

import { test } from "node:test";
import assert from "node:assert/strict";
import { parseScript } from "../shared/scriptlang/lang.ts";
import { findCard, printDoc, removeCards, toDoc, type Card, type Doc } from "../src/modules/scripts/cards.ts";
import { newHistory, record, travel } from "../src/modules/scripts/undo.ts";

const SAMPLE = `script 1 {
    lock_all();
    if (flag(510) == 1) {
        say(1);
    }
    apply_movement(2, [walk_left(2), face_right, walk_up]);
    wait_movement();
    release_all();
}
`;

const docOf = (text: string): Doc => toDoc(parseScript(text));
const idOf = (doc: Doc, pick: (c: Card) => boolean): string => {
  let found: string | undefined;
  const walk = (cards: Card[]) => { for (const c of cards) { if (pick(c)) found ??= c.id; for (const v of Object.values(c)) if (Array.isArray(v)) walk(v as Card[]); } };
  walk(doc.body);
  return found!;
};

test("Delete takes every card chosen out: a block with its cards, a card chosen inside it too, a Move's step", () => {
  const doc = docOf(SAMPLE);
  const block = doc.body.find((c) => c.t === "if")!.id;
  const inside = idOf(doc, (c) => c.t === "call" && c.name === "say");
  const wait = idOf(doc, (c) => c.t === "call" && c.name === "wait_movement");
  const step = idOf(doc, (c) => c.t === "step" && c.name === "face_right");
  // (the block first, then a card inside it, already gone with it)
  const next = removeCards(doc, [block, inside, wait, step]);
  for (const id of [block, inside, wait, step]) assert.equal(findCard(next, id), null);
  assert.equal(printDoc(next), "script 1 {\n    lock_all();\n    apply_movement(2, [walk_left(2), walk_up]);\n    release_all();\n}\n");
  // One card alone, and none: the rest as it was
  assert.equal(printDoc(removeCards(doc, [wait])), SAMPLE.replace("    wait_movement();\n", ""));
  assert.equal(removeCards(doc, []), doc);
});

test("Delete on several cards is one step to undo, the cards chosen coming back with them", () => {
  const doc = docOf(SAMPLE);
  const chosen = [doc.body.find((c) => c.t === "if")!.id, idOf(doc, (c) => c.t === "call" && c.name === "wait_movement")];
  const h = newHistory<Doc>(printDoc(doc));
  const next = removeCards(doc, chosen);
  assert.equal(record(h, doc, chosen, null), true);
  assert.equal(h.undo.length, 1);
  const back = travel(h, next, [], true)!;
  assert.equal(back.doc, doc);
  assert.deepEqual(back.selected, chosen);
});
