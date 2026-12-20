// The card editor's words (docs/paperwhite2/design/script-blocks.md): the common commands' cards, each a sentence with
// its arguments' slots in it, in the short labels (the default, "Flag on", "Message") and as full sentences (a
// setting); the categories' colours and icons; a movement step's parts (Walk ↑ × 3); and the add-command search's
// groups, the most used first (counted over the hack's own scripts, 2026-12-19). Any other command is a generic card:
// its name and a slot for each argument, typed by the command reference.

import { INTERACTION_CALLS, NO_HINT, type AssignOp, type Expr } from "../../../shared/scriptlang/lang.ts";
import type { Names } from "../../../shared/scriptlang/translate.ts";
import { CLOSE_MESSAGES, MESSAGE, RUN_MOVEMENT, WAIT_MESSAGE, newId, type After, type Card, type Step } from "./cards.ts";

export type Category = "msg" | "flow" | "actor" | "data" | "poke" | "sound" | "interact" | "custom";

/** Each category's icon (16 × 16 paths). */
export const ICONS: Record<Category, string> = {
  msg: "M2 3h12v8H6l-3 3v-3H2z",
  flow: "M4 2v4a3 3 0 0 0 3 3h5M12 9l-2-2M12 9l-2 2M4 6v8",
  actor: "M3 8h9M9 5l3 3-3 3",
  data: "M4 14V2M4 3h8l-2 3 2 3H4",
  poke: "M2.5 8a5.5 5.5 0 1 0 11 0a5.5 5.5 0 1 0-11 0M2.5 8h11",
  sound: "M6 12V3l7-1v9M4.5 12m-1.8 0a1.8 1.8 0 1 0 3.6 0a1.8 1.8 0 1 0-3.6 0",
  interact: "M5 2.5h6l3 5.5-3 5.5H5L2 8z",
  custom: "M5 4L2 8l3 4M11 4l3 4-3 4",
};

export const CATEGORY_NAMES: Record<Category, string> = {
  msg: "Message", flow: "Flow", actor: "Actors", data: "Flags and variables", poke: "Items and Pokémon", sound: "Sound",
  interact: "Interaction", custom: "Script text",
};

/** A common command's card: its category, and its sentence in each style, {N} being argument N's slot ({after}: a
 * message's wait and close). Arguments in quiet show only where they differ from the value given. */
export interface CardDef {
  cat: Category;
  short: string;
  full: string;
  quiet?: Record<number, string>;
}

export const COMMON: Record<string, CardDef> = {
  // Messages
  say: { cat: "msg", short: "Message {0}", full: "Say {0} in the NPC's bubble", quiet: { 1: "0", 2: "0" } },
  say_npc: { cat: "msg", short: "Message {1} NPC {0}", full: "Say {1} in NPC {0}'s bubble", quiet: { 2: "0", 3: "0" } },
  say_event: { cat: "msg", short: "Event box {0}", full: "Show {0} in the grey event box", quiet: { 1: "2" } },
  say_bubble: { cat: "msg", short: "Info box {0}", full: "Show {0} in the info box", quiet: { 1: "2" } },
  say_sign: { cat: "msg", short: "Sign {0}", full: "Show {0} on a sign", quiet: { 1: "2" } },
  [MESSAGE]: { cat: "msg", short: "Message {1} NPC {2} {after}", full: "Show {1} from NPC {2}, then {after}", quiet: { 0: "MSGFILE_SCRIPT", 3: "0", 4: "0" } },
  [WAIT_MESSAGE]: { cat: "msg", short: "Wait for A", full: "Wait for A on the message" },
  [CLOSE_MESSAGES]: { cat: "msg", short: "Close messages", full: "Close every message window" },
  close_message_box: { cat: "msg", short: "Close message", full: "Close the message window" },
  yes_no_box: { cat: "msg", short: "Yes/No → {0}", full: "Ask yes or no, the answer into {0}" },
  option: { cat: "msg", short: "Option {0} → {2}", full: "An option, {0}, giving {2}", quiet: { 1: NO_HINT } },
  // Actors
  talk: { cat: "actor", short: "Talk start", full: "Start talking: pause everyone, face the player" },
  lock_all: { cat: "actor", short: "Pause all", full: "Pause every actor" },
  unlock_all: { cat: "actor", short: "Talk end", full: "End talking: everyone moves again" },
  face_player: { cat: "actor", short: "Face player", full: "Turn the NPC talked to towards the player" },
  [RUN_MOVEMENT]: { cat: "actor", short: "Move {0} {1}", full: "Move actor {0} by {1}" },
  wait_movement: { cat: "actor", short: "Wait: moves", full: "Wait for the movements to end" },
  remove_npc: { cat: "actor", short: "Remove NPC {0}", full: "Remove NPC {0} from the map" },
  add_npc: { cat: "actor", short: "Add NPC {0}", full: "Put NPC {0} on the map" },
  set_npc_position: { cat: "actor", short: "Place NPC {0} {1}, {2}, {3} dir {4}", full: "Put NPC {0} at {1}, {2}, {3}, facing {4}" },
  // Flow
  end: { cat: "flow", short: "End", full: "End the script" },
  return: { cat: "flow", short: "Return", full: "Return from the routine" },
  wait_moment: { cat: "flow", short: "Wait a moment", full: "Wait a moment" },
  return_after_delay: { cat: "flow", short: "Wait {0}", full: "Wait {0} frames" },
  wait_for_button: { cat: "flow", short: "Wait for a button", full: "Wait for a button" },
  call_global_script: { cat: "flow", short: "Global {0}", full: "Run global script {0}" },
  // Flags and variables
  set_flag: { cat: "data", short: "Flag on {0}", full: "Set flag {0}" },
  clear_flag: { cat: "data", short: "Flag off {0}", full: "Clear flag {0}" },
  set_var_flag_status: { cat: "data", short: "Var {1} = flag {0}", full: "Put flag {0}'s state in {1}" },
  set_var_eq_var2: { cat: "data", short: "Var {0} = {1}", full: "Set {0} to {1}" },
  store_random_number: { cat: "data", short: "Random {0} < {1}", full: "Put a random number below {1} in {0}" },
  // Sound
  play_sound: { cat: "sound", short: "Sound {0}", full: "Play sound {0}" },
  wait_sound: { cat: "sound", short: "Wait: sound", full: "Wait for the sound to end" },
  play_fanfare: { cat: "sound", short: "Fanfare {0}", full: "Play fanfare {0}" },
  wait_fanfare: { cat: "sound", short: "Wait: fanfare", full: "Wait for the fanfare to end" },
  cry: { cat: "sound", short: "Cry {0}", full: "Play the cry of {0}", quiet: { 1: "0" } },
  wait_cry: { cat: "sound", short: "Wait: cry", full: "Wait for the cry to end" },
  // Items and Pokémon
  give_item: { cat: "poke", short: "Give {0} ×{1} → {2}", full: "Give {0} × {1}, whether it fit into {2}" },
  take_item: { cat: "poke", short: "Take {0} ×{1} → {2}", full: "Take {0} × {1}, whether it was there into {2}" },
  start_trainer_battle: { cat: "poke", short: "Battle trainer {0}", full: "Battle trainer {0}", quiet: { 1: "0", 2: "0" } },
  wild_battle: { cat: "poke", short: "Wild battle {0}", full: "A wild battle with {0}" },
  random_item: { cat: "poke", short: "Random item ×{0} from {1}", full: "Give {0} random items from {1} on" },
  // The interaction's standard behaviours
  feed: { cat: "interact", short: "Standard feed", full: "Feed: the standard reaction to the berry" },
  pet: { cat: "interact", short: "Standard pet", full: "Pet: the standard welcome, wariness or running off" },
  battle: { cat: "interact", short: "Standard battle", full: "Battle: the standard wild battle with its mood's bonus" },
  run_off: { cat: "interact", short: "Run off", full: "Run off: it runs away and is gone until you leave the area" },
  talk_standard: { cat: "interact", short: "Standard talk", full: "Talk: its cry and its mood as an emote" },
};
// (talk() inside an interaction is the standard talk; the card "talk" is the talk's start)
const INTERACTION_DEF: Record<string, string> = { talk: "talk_standard" };

/** The card's definition: a common command's, or null for a generic card. */
export function defOf(c: Card): CardDef | null {
  if (c.t === "talk") return COMMON.talk;
  if (c.t === "message") return COMMON[MESSAGE];
  if (c.t === "call" || c.t === "move") return COMMON[(c.t === "call" && INTERACTION_DEF[c.name]) || c.name] ?? null;
  return null;
}

/** The category of a command without a card of its own, by the part of the game its handler is in. */
export function categoryOf(name: string, names: Names): Category {
  if (COMMON[name]) return COMMON[name].cat;
  if (INTERACTION_CALLS.includes(name) || /^interact/.test(name)) return "interact";
  if (names.globals.has(name)) return "flow";
  const handler = names.commands.get(names.toMacro.get(name) ?? "")?.handler ?? "";
  const part = /^Scrcmd_([A-Za-z0-9]+)_/.exec(handler)?.[1] ?? "";
  if (/^(Msg|Menu|Word)$/.test(part)) return "msg";
  if (/^(FieldActor|ActorMove|FieldActorAnimation|Camera|Fade)$/.test(part)) return "actor";
  if (/^(Sound)$/.test(part)) return "sound";
  if (/^(Vm)$/.test(part)) return "flow";
  if (/^(Item|Pokemon|PokemonMisc|Trainer|Encount|FldBattle|PokeDisp)$/.test(part)) return "poke";
  if (/^(GameState)$/.test(part)) return "data";
  if (part === "PaperWhite2") return "interact";
  return "custom";
}

export type Token = { word: string } | { slot: number } | { after: true };

/** A sentence's tokens: words, and its slots in their places. */
export function tokens(sentence: string): Token[] {
  const out: Token[] = [];
  for (const part of sentence.split(/(\{\w+\})/)) {
    if (!part) continue;
    const m = /^\{(\w+)\}$/.exec(part);
    if (!m) { if (part.trim()) out.push({ word: part.trim() }); }
    else if (m[1] === "after") out.push({ after: true });
    else out.push({ slot: Number(m[1]) });
  }
  return out;
}

/** A message card's wait and close, as words. */
export const AFTER: { value: After; short: string; full: string }[] = [
  { value: "close", short: "wait, close", full: "wait for A and close it" },
  { value: "keep", short: "wait, keep", full: "wait for A and keep it open" },
  { value: "none", short: "no wait", full: "go on without waiting" },
];

/** A variable's operations, as the Var card shows them. */
export const OPS: { value: AssignOp; label: string }[] = [
  { value: "=", label: "=" }, { value: "+=", label: "+" }, { value: "-=", label: "−" }, { value: "*=", label: "×" },
  { value: "/=", label: "÷" }, { value: "%=", label: "remainder" },
];

export const COMPARISONS = ["==", "!=", "<", "<=", ">", ">="] as const;

/** The interaction's options as the card shows them (scripting.md, Pokémon interactions). */
export const INTERACTION_OPTION_WORDS: Record<string, string> = {
  stay: "menu stays up", below: "menu below", above: "menu above", like_talk: "menu where a talk bubble isn't",
  no_battle: "no Battle", no_feed: "no Feed",
};
export const SECTION_WORDS: Record<string, { label: string; standard: string }> = {
  feed: { label: "Feed", standard: "The berry just chosen, by how much the species likes it: eaten with an emote and a message, or refused; the mood changes" },
  battle: { label: "Battle", standard: "The menu closes, a wild battle with its mood's catch bonus, then it's gone until you leave the area" },
  run: { label: "B (run)", standard: "It runs off away from you and is gone until you leave the area" },
};
/** The standard call a section's Customize puts in. */
export const SECTION_CALL: Record<string, string> = { feed: "feed", battle: "battle", run: "run_off" };

// ---- Movement steps: Walk ↑ × 3, Face ↑, Jump ↑, Pause 8f, or any other action by its name

export const DIRS = ["up", "down", "left", "right"] as const;
export const ARROWS: Record<string, string> = { up: "↑", down: "↓", left: "←", right: "→" };
/** The step kinds with a direction, by the actions' names' first part. */
export const STEP_VERBS: { verb: string; label: string }[] = [
  { verb: "walk", label: "Walk" }, { verb: "walk_in_place", label: "Walk in place" }, { verb: "run", label: "Run" },
  { verb: "jump", label: "Jump" }, { verb: "jump_in_place", label: "Jump in place" }, { verb: "face", label: "Face" },
];

export interface StepParts { verb: string; dir: string; speed: string }

/** A step's parts, where its action is a kind with a direction (walk_up_4f is walk, up, 4f); null for any other. */
export function stepParts(name: string): StepParts | null {
  const m = /^(walk_in_place|jump_in_place|walk|jump|face|run)_(up|down|left|right)(?:_(\w+))?$/.exec(name);
  return m ? { verb: m[1], dir: m[2], speed: m[3] ?? "" } : null;
}

/** A pause's frames, where the step is one (wait_8f), else null. */
export const pauseFrames = (name: string) => /^wait_(\d+)f$/.exec(name)?.[1] ?? null;

export const stepName = (p: StepParts) => `${p.verb}_${p.dir}${p.speed ? `_${p.speed}` : ""}`;

/** The speeds (or distances) a kind of step comes in, by the movement reference's names. */
export function speedsOf(verb: string, dir: string, names: Names): string[] {
  const out: string[] = [];
  for (const name of names.movements.keys()) {
    const p = stepParts(name);
    if (p && p.verb === verb && p.dir === dir) out.push(p.speed);
  }
  return out.sort((a, b) => (a === "" ? -1 : b === "" ? 1 : (parseInt(a) || 0) - (parseInt(b) || 0)));
}

/** The pauses' frames the movement reference has. */
export function pausesOf(names: Names): string[] {
  return [...names.movements.keys()].map(pauseFrames).filter((f): f is string => f !== null).sort((a, b) => Number(a) - Number(b));
}

// ---- The add-command search

export interface PaletteItem {
  key: string;
  label: string;
  sub?: string;
  cat: Category;
  make(): Card;
}

const callCard = (name: string, args: string[] = []): Card => ({ id: newId(), t: "call", name, args });
const flagTest = (set: boolean): Expr => ({ k: "cmp", op: "==", l: { k: "flag", arg: "" }, r: { k: "const", text: set ? "1" : "0" } });
const step = (name: string, count?: string): Step => (count === undefined ? { id: newId(), t: "step", name } : { id: newId(), t: "step", name, count });

/** A command's arguments for a new card: empty where they're needed, the quiet ones their usual value. */
function blankArgs(name: string, names: Names, count?: number): string[] {
  const quiet = COMMON[name]?.quiet ?? {};
  const global = names.globals.get(name);
  const ref = names.commands.get(names.toMacro.get(name) ?? "");
  const n = count ?? global?.inputs.length ?? ref?.args.length ?? 0;
  return Array.from({ length: n }, (_, i) => quiet[i] ?? "");
}

/** The search's groups: the commands the hack's scripts use most first, then each kind; then every command (shown
 * while searching). */
export function palette(names: Names, steps: boolean): { title: string; items: PaletteItem[] }[] {
  if (steps) {
    return [{ title: "Movement steps", items: [
      { key: "walk", label: "Walk", sub: "a tile a step, × count", cat: "actor", make: () => step("walk_up") },
      { key: "face", label: "Face", sub: "turn without moving", cat: "actor", make: () => step("face_up") },
      { key: "jump", label: "Jump", sub: "two tiles", cat: "actor", make: () => step("jump_up") },
      { key: "pause", label: "Pause", sub: "frames", cat: "actor", make: () => step("wait_8f") },
      { key: "emote", label: "Emote !", sub: "a ! over it", cat: "actor", make: () => step("emote_exclamation") },
      { key: "walk_in_place", label: "Walk in place", cat: "actor", make: () => step("walk_in_place_up") },
      { key: "hide", label: "Hide", cat: "actor", make: () => step("hide") },
      { key: "show", label: "Show", cat: "actor", make: () => step("show") },
    ] }, { title: "Every movement action", items: [...names.movements.values()].map((m) => ({
      key: `step:${m.name}`, label: m.name, sub: m.description, cat: "actor" as const, make: () => step(m.name),
    })) }];
  }
  const item = (key: string, label: string, cat: Category, make: () => Card, sub?: string): PaletteItem => ({ key, label, cat, make, sub });
  const cmd = (name: string, sub?: string): PaletteItem => {
    const def = COMMON[name];
    const label = (def?.full ?? name).replace(/\s*\{(\w+)\}/g, " …").replace(/ …(, …)+/g, " …").replace(/\s+/g, " ").trim();
    return item(name, label, def?.cat ?? categoryOf(name, names), () => callCard(name, blankArgs(name, names)), sub);
  };
  const message = (after: After) => item(`message:${after}`, `Message, ${AFTER.find((a) => a.value === after)!.full}`, "msg",
    () => ({ id: newId(), t: "message", args: blankArgs(MESSAGE, names, 5), after }), "message(), the window stays as you choose");
  const talk = item("talk", "Start talking", "actor", () => ({ id: newId(), t: "talk" }), "pause everyone, face the player");
  const move = item("move", "Move an actor", "actor", () => ({ id: newId(), t: "move", name: RUN_MOVEMENT, args: ["", "[]"], steps: [step("walk_up")] }), "its steps as cards");
  const ifFlag = item("if:flag", "If a flag is set", "flow", () => ({ id: newId(), t: "if", cond: flagTest(true), then: [] }));
  const ifElse = item("if:else", "If … otherwise", "flow", () => ({ id: newId(), t: "if", cond: flagTest(true), then: [], else: [] }));
  const ifVar = item("if:var", "If a variable compares", "flow",
    () => ({ id: newId(), t: "if", cond: { k: "cmp", op: "==", l: { k: "var", text: "" }, r: { k: "const", text: "0" } }, then: [] }));
  const assign = item("var", "Variable =, +, −, ×, ÷", "data", () => ({ id: newId(), t: "assign", target: "", op: "=", value: "0" }));
  const switchCard = item("switch", "Switch on a variable", "flow",
    () => ({ id: newId(), t: "switch", on: { k: "var", text: "0x8000" }, cases: [{ id: newId(), value: "0", body: [] }] }));
  const menu = item("menu", "Choice list", "msg", () => ({ id: newId(), t: "menu", name: "menu", args: ["31", "1", "0", "1", "var(0x8000)"],
    body: [callCard("option", ["", NO_HINT, "0"]), callCard("option", ["", NO_HINT, "1"])] }), "options, then a switch on its variable");
  const interaction = item("interaction", "Pokémon interaction", "interact",
    () => ({ id: newId(), t: "interaction", actor: "", species: "", options: [], entries: [{ id: newId(), line: "", body: [callCard("pet")] }] }), "Feed, Battle and Interact");
  const comment = item("comment", "Comment", "custom", () => ({ id: newId(), t: "comment", text: "// " }));
  const text = item("text", "Script text", "custom", () => ({ id: newId(), t: "text", text: "" }), "anything, in the script language");
  const label = item("label", "Label", "flow", () => ({ id: newId(), t: "label", name: "" }));
  const goTo = item("goto", "Go to a label", "flow", () => ({ id: newId(), t: "goto", target: "" }));
  const leave = item("leave", "Leave the interaction", "interact", () => ({ id: newId(), t: "leave" }));
  const globals = [...names.globals.values()].map((g) => cmd(g.name, `global ${g.script}`));
  return [
    { title: "Most used", items: [cmd("say"), message("close"), ifFlag, move, cmd("wait_movement"), cmd("set_flag"), assign, talk, cmd("unlock_all"), cmd("end"), cmd("play_sound"), cmd("give_item")] },
    { title: "Messages", items: [cmd("say"), cmd("say_npc"), cmd("say_event"), cmd("say_bubble"), cmd("say_sign"), message("close"), message("keep"), message("none"),
      cmd(WAIT_MESSAGE), cmd(CLOSE_MESSAGES), cmd("yes_no_box"), menu, cmd("option")] },
    { title: "Flow", items: [ifFlag, ifVar, ifElse, switchCard, cmd("call_global_script"), cmd("wait_moment"), cmd("return_after_delay"), cmd("end"), cmd("return"), label, goTo] },
    { title: "Actors", items: [talk, cmd("unlock_all"), cmd("lock_all"), cmd("face_player"), move, cmd("wait_movement"), cmd("remove_npc"), cmd("add_npc"), cmd("set_npc_position")] },
    { title: "Flags and variables", items: [cmd("set_flag"), cmd("clear_flag"), assign, cmd("set_var_flag_status"), cmd("store_random_number")] },
    { title: "Items and Pokémon", items: [cmd("give_item"), cmd("take_item"), ...globals.filter((g) => /battle|item/.test(g.key) && !/^interact/.test(g.key)), cmd("start_trainer_battle"), cmd("cry")] },
    { title: "Sound", items: [cmd("play_sound"), cmd("wait_sound"), cmd("play_fanfare"), cmd("wait_fanfare"), cmd("cry"), cmd("wait_cry")] },
    { title: "Interaction", items: [interaction, ...INTERACTION_CALLS.map((c) => item(c, COMMON[INTERACTION_DEF[c] ?? c].full, "interact", () => callCard(c), `${c}(), inside an interaction`)), leave, cmd("interact"), ...globals.filter((g) => /^interact/.test(g.key))] },
    { title: "Global scripts", items: globals },
    { title: "Anything else", items: [comment, text] },
    { title: "Every command", items: [...names.commands.values()].map((c) => cmd(c.name, c.description)) },
  ];
}
