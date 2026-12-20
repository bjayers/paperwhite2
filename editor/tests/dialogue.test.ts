// A message's fit to the talk window (src/modules/text/message.ts, checkMessage and fitMessage, which DialogueField
// shows): lines too wide for the window, lines that scroll away before a wait, and fitting a message by breaking its
// lines at spaces and adding waits, its codes kept. (Over the game's script banks, the scroll check flags 226 of 13776
// messages, most of them shown in windows other than the talk window.)
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { parseBank } from "../src/modules/text/banks.ts";
import { TEXT_WIDTH, checkMessage, fitMessage, fromCodeEditable, parseMessage, toCodeEditable } from "../src/modules/text/message.ts";

/** A font of 6-pixel letters: 38 to a line. */
const font = { glyph: () => ({ advance: 6 }) };
const lineWidth = (line: string) => parseMessage(line).filter((t) => t.kind === "char").length * 6;

test("lines that scroll away unread", () => {
  assert.deepEqual(checkMessage("One\nTwo\nThree", font).map((p) => p.message),
    ["Line 1 scrolls away before the player presses A: end line 1 or 2 with a wait ({be00})."]);
  // The game's way: a wait that scrolls on ({be00}) at the end of every second line, then two lines that scroll in
  assert.deepEqual(checkMessage("One\nTwo{be00}\nThree\nFour{be00}\nFive", font), []);
  // A new page ({be01}) empties the window
  assert.deepEqual(checkMessage("One\nTwo{be01}\nThree\nFour", font), []);
  assert.deepEqual(checkMessage("One{be01}\nTwo\nThree", font), []);
});

test("lines too wide for the window", () => {
  const long = "x".repeat(40);
  assert.equal(TEXT_WIDTH, 232);
  assert.deepEqual(checkMessage(`Hi\n${long}`, font).map((p) => p.message), ["Line 2 runs 8 pixels past the window's edge, which cuts it off."]);
  // Codes have no width; a word placeholder its sample's
  assert.deepEqual(checkMessage(`${"x".repeat(38)}{be01}`, font), []);
  assert.equal(checkMessage(`${"x".repeat(35)}{0100:0}`, font, { 0: "Rosa" }).length, 1);
  // No font: only the scrolling
  assert.deepEqual(checkMessage(long, null), []);
});

test("fitting a message to the window", () => {
  const text = "The nightmare grows stronger with every room you clear, and the forest remembers who you are. Turn back while you still can!";
  const fitted = fitMessage(text, font);
  assert.deepEqual(checkMessage(fitted, font), []);
  const lines = fitted.split("\n");
  assert.ok(lines.length > 2);
  for (const line of lines) assert.ok(lineWidth(line) <= TEXT_WIDTH, line);
  assert.equal(fitted.replace(/\{be00\}/g, "").replace(/\n/g, " "), text);
  // Codes and the waits already there are kept; a fitting message is left as it is
  assert.equal(fitMessage("One\nTwo{be00}\nThree", font), "One\nTwo{be00}\nThree");
  assert.equal(fitMessage("One\nTwo\nThree", font), "One\nTwo{be00}\nThree");
  assert.equal(fitMessage("{ff00:1}Red{ff00:0} words\nTwo\nThree", font), "{ff00:1}Red{ff00:0} words\nTwo{be00}\nThree");
  // The text files' form stays in it
  assert.equal(fitMessage("One\\nTwo\\nThree", font), "One\\nTwo{be00}\\nThree");
});

test("the page breaks as \\l and \\c in the text boxes, the files keeping their codes", () => {
  const stored = "Hey, Trainer!\\nThe move I recommend{be00}\\nis Skill Swap!{be01}\\nIt switches \\{be00\\} Abilities.";
  const shown = toCodeEditable(stored);
  assert.equal(shown, "Hey, Trainer!\nThe move I recommend\\l\nis Skill Swap!\\c\nIt switches \\{be00\\} Abilities.");
  assert.equal(fromCodeEditable(shown, stored), stored);
  // Typed in: \l and \c become the codes, a line break \n
  assert.equal(fromCodeEditable("One\nTwo\\l\nThree\\c", ""), "One\\nTwo{be00}\\nThree{be01}");
  // In the preview, {be00} scrolls and {be01} clears (STRCMD_STREAM_PAGE_SCROLL and _CLEAR)
  assert.deepEqual(parseMessage("{be00}{be01}").map((t) => t.kind), ["scroll", "clear"]);
  // A compressed message (stored with \c first) keeps its codes, so its \c stays the mark
  const packed = "\\cCheren{be01}";
  assert.equal(toCodeEditable(packed), "\\cCheren{be01}");
  assert.equal(fromCodeEditable(toCodeEditable(packed), packed), packed);
  // Every message of every text file comes back as it was
  const root = join(import.meta.dirname, "../../res/text");
  let count = 0;
  for (const dir of readdirSync(root)) {
    for (const file of readdirSync(join(root, dir)).filter((f) => f.endsWith(".txt"))) {
      for (const m of parseBank(readFileSync(join(root, dir, file), "utf8"))) {
        if (!m.id) continue;
        count++;
        if (fromCodeEditable(toCodeEditable(m.text), m.text) !== m.text) assert.fail(`${dir}/${file} line ${m.line}`);
      }
    }
  }
  assert.ok(count > 10000, `only ${count} messages`);
});
