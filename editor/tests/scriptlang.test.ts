// The script language's round trip over every script of the game (editor/shared/scriptlang/,
// docs/paperwhite2/design/script-language.md): each block of each res/field/scripts/*.s translated to the language,
// printed and parsed back the same, translated back and put in its file's place, must run as the original does
// (equiv.ts). And conditions and blocks written by hand translate as written.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { parseScript, printScript } from "../shared/scriptlang/lang.ts";
import { scriptBlocks, parseS } from "../shared/scriptlang/sfile.ts";
import { Names, compileScript, decompileBlock, endAligned, labelUses, macroNames, replaceBlock, type RefCommand, type RefGlobal, type RefMovement, withIncludes } from "../shared/scriptlang/translate.ts";
import { scriptDifference } from "../shared/scriptlang/equiv.ts";
import { messageIds, messageTexts, scriptBank, valueContext } from "../shared/scriptlang/values.ts";
import { Python } from "../server/python.ts";

const ROOT = join(import.meta.dirname, "../..");
const SCRIPTS = join(ROOT, "res/field/scripts");
const constants = new Map(Object.entries(new Python(ROOT).constants()));
/** A file's values' context: the constants and its text bank's messages. */
const contextOf = (text: string) => {
  const bank = scriptBank(text);
  const bankText = bank ? readFileSync(join(ROOT, `res/text/script/${bank}.txt`), "utf8") : "";
  return valueContext(constants, messageIds(bankText), messageTexts(bankText));
};
const json = (path: string) => JSON.parse(readFileSync(join(ROOT, path), "utf8"));
const names = new Names(macroNames(readFileSync(join(ROOT, "include/asm/field_script.inc"), "utf8")),
  json("res/paperwhite2/scripts/commands.json").commands as RefCommand[], json("res/paperwhite2/scripts/globals.json").globals as RefGlobal[],
  json("res/paperwhite2/scripts/movements.json").movements as RefMovement[]);

/** The first line two texts differ at, each's. */
function firstDifference(a: string, b: string): string {
  const la = a.split("\n");
  const lb = b.split("\n");
  const at = la.findIndex((l, i) => l !== lb[i]);
  return `line ${at + 1}: ${JSON.stringify(la[at])} / ${JSON.stringify(lb[at])}`;
}

test("each language name names one command", () => {
  const seen = new Map<string, string>();
  for (const [macro, name] of names.toLang) {
    assert.ok(!seen.has(name), `${name}: ${macro} and ${seen.get(name)}`);
    seen.set(name, macro);
    assert.equal(names.toMacro.get(name), macro);
  }
});

test("every script translates to the language and back, runs the same and reopens the same", () => {
  const failures: string[] = [];
  let count = 0;
  for (const file of readdirSync(SCRIPTS).filter((f) => f.endsWith(".s")).sort()) {
    const text = readFileSync(join(SCRIPTS, file), "utf8");
    const lines = parseS(text);
    const uses = labelUses(lines);
    const ctx = contextOf(text);
    for (const block of scriptBlocks(lines)) {
      // (the labels outside the block, as the editor's Apply gives them)
      const taken = new Set(lines.flatMap((l, i) => (l.kind === "label" && (i < block.start || i >= block.end) ? [l.name] : [])));
      count++;
      const where = `${file} script ${block.number}`;
      try {
        const script = decompileBlock(lines, block.start, block.end, block.number, names, uses, ctx);
        const printed = printScript(script);
        const parsed = parseScript(printed);
        const again = printScript(parsed);
        if (again !== printed) { failures.push(`${where}: prints differently once parsed`); continue; }
        const back = compileScript(parsed, block.label, names, new Set(taken), ctx);
        // (the file's last script ends it with its closing alignment, as Apply writes it)
        const put = replaceBlock(text, block.start, block.end, back);
        const rewritten = block.end >= lines.length ? endAligned(put) : put;
        const difference = scriptDifference(text, rewritten, block.label, names, ctx);
        if (difference) { failures.push(`${where}: ${difference.message} (${JSON.stringify(difference.a)} / ${JSON.stringify(difference.b)})`); continue; }
        // (and reopened, it reads as it did)
        const newLines = parseS(rewritten);
        const newBlock = scriptBlocks(newLines).find((b) => b.number === block.number)!;
        const reopened = printScript(decompileBlock(newLines, newBlock.start, newBlock.end, block.number, names, labelUses(newLines), ctx));
        if (reopened !== printed) failures.push(`${where}: reopens differently: ${firstDifference(printed, reopened)}`);
      } catch (e) {
        failures.push(`${where}: ${(e as Error).message}`);
      }
    }
  }
  assert.ok(count > 3000, `only ${count} scripts`);
  assert.deepEqual(failures.slice(0, 10), [], `${failures.length} of ${count} scripts`);
});

test("the file's closing alignment: left out of its last script, and written back at the file's end", () => {
  let closed = 0;
  for (const file of readdirSync(SCRIPTS).filter((f) => f.endsWith(".s")).sort()) {
    const text = readFileSync(join(SCRIPTS, file), "utf8");
    const lines = parseS(text);
    const last = scriptBlocks(lines).sort((a, b) => b.end - a.end)[0];
    if (!last || !/\.balign 4, 0\s*$/.test(text)) continue;
    closed++;
    const ctx = contextOf(text);
    const script = decompileBlock(lines, last.start, last.end, last.number, names, labelUses(lines), ctx);
    const printed = printScript(script);
    assert.ok(!/\.balign 4, 0\s*\}\s*\}\s*$/.test(printed), `${file}: its last script still shows the closing alignment`);
    const taken = new Set(lines.flatMap((l, i) => (l.kind === "label" && i < last.start ? [l.name] : [])));
    const put = endAligned(replaceBlock(text, last.start, last.end, compileScript(parseScript(printed), last.label, names, taken, ctx)));
    assert.match(put, /\n {4}\.balign 4, 0\n*$/, `${file}: the file doesn't end aligned`);
  }
  assert.ok(closed > 250, `only ${closed} files end their last script with the alignment`);
  // (once only; one inside an #ifdef, or before more of the file, stays)
  assert.equal(endAligned("a:\n    VMHalt\n    .balign 4, 0\n"), "a:\n    VMHalt\n    .balign 4, 0\n");
  assert.equal(endAligned("a:\n    VMHalt\n"), "a:\n    VMHalt\n    .balign 4, 0\n");
  const kept = "    .short 0\nScript_1:\n    VMHalt\n#ifdef X\n    .balign 4, 0\n#endif\n";
  const kl = parseS(`    ScriptEntry Script_1\n${kept}`);
  const kb = scriptBlocks(kl)[0];
  assert.match(printScript(decompileBlock(kl, kb.start, kb.end, kb.number, names, labelUses(kl))), /\.balign 4, 0/);
  const before = parseS("    ScriptEntry Script_1\nScript_1:\n    VMHalt\n    .balign 4, 0\nData_1:\n    .byte 1\n");
  const bb = scriptBlocks(before)[0];
  assert.match(printScript(decompileBlock(before, bb.start, bb.end, bb.number, names, labelUses(before))), /\.balign 4, 0/);
});

test("conditions and blocks written by hand translate as written", () => {
  const script = parseScript(`script 1 {
    lock_all();
    if (flag(513)) {
        se_play(SEQ_SE_MESSAGE);
    } else if (var(0x4060) >= 2 && flag(EVENT_FLAG_0x01ec) == 0 || 0x4061 == 1) {
        vm_halt();
    } else {
        goto L_x;
    }
L_x:
    unlock_all();
    var(0x4060) += 1;
    0x4061 = var(0x8000);
    wild_battle(74);
    random_item(5, ITEM_POTION);
    say(VirbankCity_Text_Hello);
    say_npc(2, VirbankCity_Text_Hello, 4);
}
`);
  assert.equal(script.body.length, 10);
  const out = compileScript(script, "Script_1", names, new Set());
  assert.deepEqual(out.slice(0, 7), ["Script_1:", "    ActorsPauseAll", "    VMStackPushFlag 513", "    VMStackPushConst 1",
    "    VMStackCmp CMP_EQ", "    VMJumpIf CMP_STACK, L_Script_1_1", "    SEPlay SEQ_SE_MESSAGE"]);
  assert.ok(out.includes("    VMStackCmp CMP_AND") && out.includes("    VMStackCmp CMP_OR"));
  assert.deepEqual(out.slice(-15), ["L_x:", "    ActorsUnpauseAll", "    WorkAdd 0x4060, 1", "    WorkGet 0x4061, 0x8000",
    "    WorkSetConst 0x8010, 74", "    RTCallGlobal 10854", "    WorkSetConst 0x8010, 5", "    WorkSetConst 0x8011, ITEM_POTION",
    "    RTCallGlobal 10853", "    ParentActorMsg MSGFILE_SCRIPT, VirbankCity_Text_Hello, 0, 0", "    LastKeyWait", "    ActorMsgClose",
    "    ActorMsg MSGFILE_SCRIPT, VirbankCity_Text_Hello, 2, 4, 0", "    LastKeyWait", "    ActorMsgClose"]);
  // (as it prints: variables and flags as functions, a flag's test with its value)
  assert.match(printScript(script), /if \(flag\(513\) == 1\) \{/);
  assert.match(printScript(script), /var\(0x4060\) >= 2 && flag\(EVENT_FLAG_0x01ec\) == 0 \|\| var\(0x4061\) == 1/);
});

test("lines, flags, species and variables written as numbers are stored by name, and show as numbers", () => {
  const text = readFileSync(join(SCRIPTS, "virbank_city.s"), "utf8");
  const ctx = contextOf(text);
  const script = parseScript(`script 1 {
    say(2);
    set_flag(492);
    if (flag(492) == 0 && var(0x40ac) == 1) {
        wild_battle(74);
    }
}
`);
  const out = compileScript(script, "Script_1", names, new Set(), ctx);
  assert.ok(out.includes("    ParentActorMsg MSGFILE_SCRIPT, VirbankCity_Text_CaptainOhDearDaughter, 0, 0"));
  // (with the message's text over it, as a comment)
  assert.ok(out.some((l) => l.startsWith('    // "Captain: Oh, dear daughter.')));
  assert.ok(out.includes("    FlagSet EVENT_FLAG_0x01ec"));
  assert.ok(out.includes("    VMStackPushFlag EVENT_FLAG_0x01ec"));
  assert.ok(out.includes("    VMStackPush EVENT_WORK_0x40ac"));
  assert.ok(out.includes("    WorkSetConst 0x8010, SPECIES_GEODUDE"));
  // And back as the numbers
  const lines = parseS(["#include \"asm/field_script.inc\"", "    ScriptEntry Script_1", ...out].join("\n"));
  const back = decompileBlock(lines, 2, lines.length, 1, names, labelUses(lines), ctx);
  assert.match(printScript(back), /say\(2\);\n {4}set_flag\(492\);\n {4}if \(flag\(492\) == 0 && var\(0x40ac\) == 1\) \{\n {8}wild_battle\(74\);/);
});

test("movements: one a command alone runs goes in it, a shared one is named, and both go back as Move lines", () => {
  const script = parseScript(`script 1 {
    apply_movement(1, [walk_left(3), face_up]);
    wait_movement();
    apply_movement(2, Shared);
    apply_movement(3, Shared);
    end();
    movement Shared = [
        jump_in_place_down,
        emote_exclamation,
    ];
}
`);
  const out = compileScript(script, "Script_1", names, new Set());
  assert.ok(out.includes("    ActorCmdExec 1, Movement_Script_1_1"));
  assert.deepEqual(out.slice(out.indexOf("Shared:"), out.indexOf("Shared:") + 4), ["Shared:", "    Move 49, 1", "    Move 75, 1", "    MoveEnd"]);
  const at = out.indexOf("Movement_Script_1_1:");
  assert.deepEqual(out.slice(at - 1, at + 4), ["    .balign 4, 0", "Movement_Script_1_1:", "    Move 14, 3", "    Move 0, 1", "    MoveEnd"]);
  // (no pad after data, which is an even length: one goes straight after the script's end)
  assert.equal(out[out.length - 1], "    MoveEnd");
  // And back
  const lines = parseS(["#include \"asm/field_script.inc\"", "    ScriptEntry Script_1", ...out].join("\n"));
  const printed = printScript(decompileBlock(lines, 2, lines.length, 1, names, labelUses(lines)));
  assert.match(printed, /apply_movement\(1, \[walk_left\(3\), face_up\]\);/);
  assert.match(printed, /movement Shared = \[jump_in_place_down, emote_exclamation\];/);
  assert.throws(() => compileScript(parseScript("script 1 {\n    apply_movement(1, [fly_backwards]);\n    end();\n}\n"), "Script_1", names, new Set()), /no movement fly_backwards/);
});

test("subs and aliases: a routine by its name after the script, a variable and a flag named for the file", () => {
  const written = `script 1 {
    alias talked = var(0x4060);
    alias got_it = flag(510);
    if (got_it == 0) {
        talked += 1;
        step_aside();
    }
    end();
}

sub step_aside {
    apply_movement(2, [walk_left, face_right]);
    wait_movement();
    return();
}
`;
  const script = parseScript(written);
  assert.equal(printScript(script), written);
  const out = compileScript(script, "Script_1", names, new Set());
  for (const line of ["    //@ alias talked = var(0x4060)", "    VMStackPushFlag 510", "    WorkAdd 0x4060, 1", "    VMCall step_aside", "step_aside:", "    VMReturn"]) {
    assert.ok(out.includes(line), line);
  }
  // Read back from the .s: the same script
  const lines = parseS(["    ScriptEntry Script_1", "", ...out].join("\n"));
  assert.equal(printScript(decompileBlock(lines, 2, lines.length, 1, names, labelUses(lines))), written);
  // (an alias another script of the file wrote names its variable here too)
  const other = compileScript(parseScript("script 2 {\n    talked = 3;\n    end();\n}\n"), "Script_2", names, new Set(), undefined, new Map([["talked", "var(0x4060)"]]));
  assert.ok(other.includes("    WorkSetConst 0x4060, 3"));
  assert.throws(() => compileScript(parseScript("script 1 {\n    goto L;\n}\n\nsub x {\n    end();\n}\n"), "Script_1", names, new Set(["x"])), /label of that name/);
  assert.throws(() => compileScript(parseScript("script 1 {\n    lock_all();\n}\n\nsub x {\n    end();\n}\n"), "Script_1", names, new Set()), /must end/);
});

test("menus and switches: a menu's setup, options and show, and an if's else ifs on one variable, as written", () => {
  const written = `script 1 {
    menu(31, 1, 0, 1, var(0x8010)) {
        option(39, 0);
        option(40, 41, 1);
    }
    switch (var(0x8010)) {
        case 0 {
            set_flag(513);
        }
        case 1 {
        }
        else {
            unlock_all();
        }
    }
    end();
}
`;
  const script = parseScript(written);
  assert.equal(printScript(script), written);
  const ctx = valueContext(constants, []);
  const out = compileScript(script, "Script_1", names, new Set(), ctx);
  assert.deepEqual(out.slice(1, 5), ["    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8010", "    ListMenuAdd 39, 65535, 0", "    ListMenuAdd 40, 41, 1", "    ListMenuShow"]);
  // Read back from the .s: the same script, the empty case and all
  const lines = parseS(["    ScriptEntry Script_1", "", ...out].join("\n"));
  assert.equal(printScript(decompileBlock(lines, 2, lines.length, 1, names, labelUses(lines), ctx)), written);
  assert.throws(() => parseScript("script 1 {\n    switch (var(0x8010)) {\n    }\n}\n"), /a case at least/);
});

test("interactions: the menu for an actor and a species, its entries and sections, standard where left out, as written", () => {
  const written = `script 1 {
    lock_all();
    interaction(8, 504, stay, no_battle) {
        entry(46) {
            pet();
        }
        entry(47) {
            if (var(0x8003) >= 2) {
                leave;
            }
            talk();
        }
        on feed {
            feed();
            set_flag(513);
        }
        on run {
            run_off();
        }
    }
    unlock_all();
    end();
}
`;
  const script = parseScript(written);
  assert.equal(printScript(script), written);
  const ctx = valueContext(constants, []);
  const out = compileScript(script, "Script_1", names, new Set(), ctx);
  assert.ok(out.includes("    Interact INTERACT_ACTION_MENU_OPEN, 8, INTERACT_MASK_FEED | INTERACT_MASK_INTERACT | INTERACT_MENU_STAY, 0x800c"));
  // The standard battle where it's left out: global 10253, with the jump to the end after it
  assert.ok(out.join("\n").includes("    WorkSetConst 0x8013, 8\n    RTCallGlobal 10253\n    WorkCmpConst 0x8012, 1"));
  // Read back: the same script, on run's standard left out
  const lines = parseS(["    ScriptEntry Script_1", "", ...out].join("\n"));
  assert.equal(printScript(decompileBlock(lines, 2, lines.length, 1, names, labelUses(lines), ctx)), written.replace(/        on run \{\n            run_off\(\);\n        \}\n/, ""));
  // An interaction without entries, and one of each section
  const bare = "script 1 {\n    interaction(3, 25) {\n    }\n    end();\n}\n";
  const bareOut = compileScript(parseScript(bare), "Script_1", names, new Set(), ctx);
  const bareLines = parseS(["    ScriptEntry Script_1", "", ...bareOut].join("\n"));
  assert.equal(printScript(decompileBlock(bareLines, 2, bareLines.length, 1, names, labelUses(bareLines), ctx)), bare);
  assert.throws(() => compileScript(parseScript("script 1 {\n    leave;\n    end();\n}\n"), "Script_1", names, new Set(), ctx), /goes inside one/);
  assert.throws(() => compileScript(parseScript("script 1 {\n    pet();\n    end();\n}\n"), "Script_1", names, new Set(), ctx), /inside an interaction/);
  assert.throws(() => parseScript("script 1 {\n    interaction(8, 504, fast) {\n    }\n}\n"), /no option fast/);
});

test("interactions: the joining Pokémon's ability and gender at the choice, its species marked seen at the start", () => {
  const ctx = valueContext(constants, []);
  const compileRead = (text: string) => {
    const out = compileScript(parseScript(text), "Script_1", names, new Set(), ctx);
    const lines = parseS(["    ScriptEntry Script_1", "", ...out].join("\n"));
    return { out: out.join("\n"), back: printScript(decompileBlock(lines, 2, lines.length, 1, names, labelUses(lines), ctx)) };
  };
  // The usual: marked seen, either ability, the gender by the species' ratio
  const usual = "script 1 {\n    interaction(8, 504) {\n        entry(1) {\n            pet();\n        }\n    }\n    end();\n}\n";
  const a = compileRead(usual);
  assert.ok(a.out.includes("Script_1:\n    PokeDexRegist 0, SPECIES_PATRAT\n    Interact INTERACT_ACTION_LIST_CLEAR"), a.out.slice(0, 120));
  assert.match(a.out, /:\n    WorkSetConst 0x8017, 2\n    WorkSetConst 0x8018, 2\n    Interact INTERACT_ACTION_MENU_CHOOSE/);
  assert.equal(a.back, usual);
  // Each option, the menu's beside them, in their order
  for (const [options, ability, gender] of [["first_ability, male", "0", "0"], ["second_ability, female", "1", "1"], ["stay, no_battle, hidden_ability, no_dex", "3", "2"]]) {
    const written = usual.replace("interaction(8, 504)", `interaction(8, 504, ${options})`);
    const b = compileRead(written);
    assert.match(b.out, new RegExp(`WorkSetConst 0x8017, ${ability}\\n    WorkSetConst 0x8018, ${gender}\\n`));
    assert.equal(b.out.includes("PokeDexRegist"), !options.includes("no_dex"));
    assert.equal(b.back, written);
  }
  // no_dex doesn't change the menu's mask
  assert.match(compileRead(usual.replace("(8, 504)", "(8, 504, no_dex)")).out, /MENU_OPEN, 8, INTERACT_MASK_ALL, 0x800c/);
  assert.throws(() => parseScript(usual.replace("(8, 504)", "(8, 504, male, female)")), /male and female both/);
  // An interaction written before them (route_19.s's Patrat, before 2026-12-20): no_dex, the usual joining; recompiled,
  // the joining's values added
  const old = a.out.replace("    PokeDexRegist 0, SPECIES_PATRAT\n", "").replace("    WorkSetConst 0x8017, 2\n    WorkSetConst 0x8018, 2\n", "");
  const oldLines = parseS(["    ScriptEntry Script_1", "", old].join("\n"));
  const read = printScript(decompileBlock(oldLines, 2, oldLines.length, 1, names, labelUses(oldLines), ctx));
  assert.equal(read, usual.replace("(8, 504)", "(8, 504, no_dex)"));
  assert.match(compileScript(parseScript(read), "Script_1", names, new Set(), ctx).join("\n"), /WorkSetConst 0x8017, 2\n    WorkSetConst 0x8018, 2\n/);
  // A Pokédex mark for another species before it is its own command
  const other = a.out.replace("PokeDexRegist 0, SPECIES_PATRAT", "PokeDexRegist 0, SPECIES_PIKACHU");
  const otherLines = parseS(["    ScriptEntry Script_1", "", other].join("\n"));
  assert.match(printScript(decompileBlock(otherLines, 2, otherLines.length, 1, names, labelUses(otherLines), ctx)), /pokedex_mark_seen\(0, 25\);\n    interaction\(8, 504, no_dex\)/);
});

test("interactions: Feed and each entry once a meeting, repeat_feed and entry(line, repeat) again and again", () => {
  const ctx = valueContext(constants, []);
  const written = "script 1 {\n    interaction(8, 504, stay, repeat_feed) {\n        entry(1) {\n            pet();\n        }\n        entry(2, repeat) {\n            talk();\n        }\n    }\n    end();\n}\n";
  const script = parseScript(written);
  assert.equal(printScript(script), written);
  const out = compileScript(script, "Script_1", names, new Set(), ctx);
  assert.ok(out.includes("    Interact INTERACT_ACTION_LIST_ADD, 1, 1, 0x800c"));
  assert.ok(out.includes("    Interact INTERACT_ACTION_LIST_ADD, 2, 2 | INTERACT_ENTRY_REPEAT, 0x800c"));
  assert.ok(out.includes("    Interact INTERACT_ACTION_MENU_OPEN, 8, INTERACT_MASK_ALL | INTERACT_MENU_STAY | INTERACT_MENU_REPEAT_FEED, 0x800c"));
  const lines = parseS(["    ScriptEntry Script_1", "", ...out].join("\n"));
  assert.equal(printScript(decompileBlock(lines, 2, lines.length, 1, names, labelUses(lines), ctx)), written);
  // The usual, without the words: once (an interaction written before 2026-12-21 reads so)
  const once = written.replace(", repeat_feed", "").replace("entry(2, repeat)", "entry(2)");
  const onceOut = compileScript(parseScript(once), "Script_1", names, new Set(), ctx);
  assert.ok(!onceOut.join("\n").includes("REPEAT"));
  const onceLines = parseS(["    ScriptEntry Script_1", "", ...onceOut].join("\n"));
  assert.equal(printScript(decompileBlock(onceLines, 2, onceLines.length, 1, names, labelUses(onceLines), ctx)), once);
  assert.throws(() => parseScript(written.replace("entry(2, repeat)", "entry(2, twice)")), /entry\(line\) or entry\(line, repeat\)/);
});

test("wild battles: the battle and what follows each end, the loss's blackout and the lead's level laid out, as written", () => {
  const written = `script 1 {
    lock_all();
    wild(504, four_fifths_lead) {
        on won {
            set_flag(513);
        }
        on caught {
            set_flag(514);
            if (var(0x4060) == 1) {
                say(3);
            }
        }
    }
    wild(25, 12, var(0x8023)) {
    }
    unlock_all();
    end();
}
`;
  const script = parseScript(written);
  assert.equal(printScript(script), written);
  const ctx = valueContext(constants, []);
  const out = compileScript(script, "Script_1", names, new Set(), ctx);
  // The hack's global's sequence (global_10850.s, Script_5): the level, the battle, the result's jumps
  assert.deepEqual(out.slice(2, 14), ["    PokePartyGetParam 0x8009, 0, 158", "    WorkDiv 0x8009, 5", "    WorkMul 0x8009, 4",
    "    CallWildBattle SPECIES_PATRAT, 0x8009, 1", "    WildBattleGetResult 0x8008", "    PokePartyGetCount 0x8009, 2",
    "    WorkCmpConst 0x8008, 0", "    VMJumpIf CMP_EQ, L_Script_1_1", "    WorkCmpConst 0x8009, 0", "    VMJumpIf CMP_EQ, L_Script_1_3",
    "    WorkCmpConst 0x8008, 2", "    VMJumpIf CMP_EQ, L_Script_1_2"]);
  assert.ok(out.join("\n").includes("L_Script_1_3:\n    CallWildLose\n    ActorsUnpauseAll\n    VMHalt\nL_Script_1_4:"));
  assert.ok(out.includes("    CallWildBattle SPECIES_PIKACHU, 12, 0x8023"));
  const lines = parseS(["    ScriptEntry Script_1", "", ...out].join("\n"));
  assert.equal(printScript(decompileBlock(lines, 2, lines.length, 1, names, labelUses(lines), ctx)), written);
  assert.throws(() => parseScript("script 1 {\n    wild(25) {\n    }\n}\n"), /a species and a level/);
  assert.throws(() => parseScript("script 1 {\n    wild(25, 5) {\n        on lost {\n        }\n    }\n}\n"), /on won, on caught or on ran/);
});

test("trainer battles and gifts: the game's statements as blocks, with their sections, as written", () => {
  const written = `script 1 {
    lock_all();
    trainer(TRAINER_RIVAL) {
        on won {
            set_flag(513);
        }
    }
    trainer(TRAINER_RIVAL_2, 0, 1) {
        on won {
            say(3);
        }
        on lost {
            heal_pokemon();
        }
    }
    item_gift(ITEM_POTION, 2);
    item_gift(638, 1) {
        on no_room {
            unlock_all();
            end();
        }
    }
    pokemon_gift(133, 10);
    pokemon_gift(133, 10, 0, 2, 0, 4, 3) {
        on no_room {
            say(4);
        }
    }
    unlock_all();
    end();
}
`;
  const script = parseScript(written);
  assert.equal(printScript(script), written);
  const ctx = valueContext(constants, []);
  const out = compileScript(script, "Script_1", names, new Set(), ctx);
  const text = out.join("\n");
  // The game's own layouts: the trainer battle's result in 0x8010 and the blackout; 0x8000 and 0x8001 kept around 2805
  assert.ok(text.includes("    CallTrainerBattle TRAINER_RIVAL, 0, 0\n    TrainerBattleIsVictory 0x8010\n"), text);
  assert.ok(text.includes("    CallTrainerLose\n"));
  assert.ok(text.includes("    VMStackPush 0x8000\n    VMStackPush 0x8001\n    WorkSet 0x8000, ITEM_POTION\n    WorkSet 0x8001, 2\n    RTCallGlobal 2805\n    VMStackPop 0x8001\n    VMStackPop 0x8000"));
  assert.ok(text.includes("    ItemCheckSpace 638, 1, 0x800c\n"));
  // (the Pokémon gift: its named global, every input set)
  assert.ok(text.includes("    WorkSetConst 0x8010, SPECIES_EEVEE\n    WorkSetConst 0x8011, 10\n    WorkSetConst 0x8014, 0\n    WorkSetConst 0x8015, 0"));
  assert.ok(text.includes("    WorkSetConst 0x8017, 3\n    WorkSetConst 0x8018, 2\n    RTCallGlobal 10256"));
  const lines = parseS(["    ScriptEntry Script_1", "", ...out].join("\n"));
  assert.equal(printScript(decompileBlock(lines, 2, lines.length, 1, names, labelUses(lines), ctx)), written);
  // A loss's section only where the flags let the player lose
  assert.throws(() => compileScript(parseScript("script 1 {\n    trainer(TRAINER_RIVAL) {\n        on lost {\n            heal_pokemon();\n        }\n    }\n    end();\n}\n"),
    "Script_1", names, new Set(), ctx), /on lost needs flags/);
  assert.throws(() => parseScript("script 1 {\n    trainer(TRAINER_RIVAL) {\n        on caught {\n        }\n    }\n}\n"), /on won or on lost/);
  assert.throws(() => parseScript("script 1 {\n    item_gift(ITEM_POTION);\n}\n"), /an item and how many/);
  assert.throws(() => parseScript("script 1 {\n    pokemon_gift(133) {\n    }\n}\n"), /a species and a level/);
  assert.throws(() => parseScript("script 1 {\n    item_gift(ITEM_POTION, 1) {\n        on full {\n        }\n    }\n}\n"), /on no_room/);
  // The game's own read as the blocks: its item gifts and its trainer battles laid out so
  let gifts = 0, battles = 0;
  for (const file of readdirSync(SCRIPTS).filter((f) => f.endsWith(".s"))) {
    const t = readFileSync(join(SCRIPTS, file), "utf8");
    const l = parseS(t);
    const c = contextOf(t);
    for (const b of scriptBlocks(l)) {
      let printed: string;
      try { printed = printScript(decompileBlock(l, b.start, b.end, b.number, names, labelUses(l), c)); } catch { continue; }
      gifts += printed.match(/^ *item_gift\(/gm)?.length ?? 0;
      battles += printed.match(/^ *trainer\(/gm)?.length ?? 0;
    }
  }
  assert.ok(gifts > 150, `${gifts} item gifts`);
  assert.ok(battles > 30, `${battles} trainer battles`);
});

test("withIncludes adds the hack's headers a script's names need, once, after the last #include", () => {
  const defines = new Map([["INTERACT_ACTION_EMOTE", "paperwhite2/interact_actions.h"], ["ENTRALINK_RUN_ACTION_WARP_IN", "paperwhite2/entralink_run_actions.h"]]);
  const file = ['#include "asm/field_script.inc"', '#include "text/script/route_19.h"', "", "Script_1:",
                "    Interact INTERACT_ACTION_EMOTE, 8, 0, 0x800c", "    // ENTRALINK_RUN_ACTION_WARP_IN in a comment needs nothing", "    End"].join("\n");
  const out = withIncludes(file, defines).split("\n");
  assert.deepEqual(out.slice(0, 3), ['#include "asm/field_script.inc"', '#include "text/script/route_19.h"', '#include "paperwhite2/interact_actions.h"']);
  assert.equal(withIncludes(out.join("\n"), defines), out.join("\n"));
});
