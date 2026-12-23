// The card editor's words (docs/paperwhite2/design/script-blocks.md): the common commands' cards, each a sentence with
// its arguments' slots in it, in the short labels (the default, "Flag on", "Message") and as full sentences (a
// setting); the categories' colours and icons; a movement step's parts (Walk ↑ × 3); and the add-command search's
// groups, the most used first (counted over the hack's own scripts, 2026-12-19). Any other command is a generic card:
// its name and a slot for each argument, typed by the command reference.

import { INTERACTION_CALLS, LEAD_LEVEL, NO_HINT, NO_PARTNER, POKEMON_GIFT_ARGS, TRAINER_FLAGS, WILD_FLAGS, type AssignOp, type Expr } from "../../../shared/scriptlang/lang.ts";
import type { Names } from "../../../shared/scriptlang/translate.ts";
import { CLOSE_MESSAGES, MSG_STYLES, RESULT_VAR, RUN_MOVEMENT, WAIT_MESSAGE, newId, newMsgBox, probeOf, type After, type Card, type ProbeKey, type SlotKind, type Step } from "./cards.ts";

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

/** A common command's card: its category, and its sentence in each style, {N} being argument N's slot. Arguments in
 * quiet show only where they differ from the value given; slots: an argument's kind where the card knows better than
 * the command reference (a parameter's number by its name). */
export interface CardDef {
  cat: Category;
  short: string;
  full: string;
  quiet?: Record<number, string>;
  slots?: Record<number, SlotKind>;
}

/** The Pokémon parameters PokePartyGetParam reads (stats_list, src/ov012/scrcmd_pokemon.c); any other gives 0. */
export const POKEMON_PARAMS = ["SPECIES", "ITEM", "ABILITY", "REGION", "FATEFUL_ENCOUNTER", "SEX", "FORM", "NATURE", "IS_NICKNAMED", "ORIGIN_GAME",
  "MET_LEVEL", "OT_GENDER", "LEVEL", "ATTACK", "DEFENSE", "SPEED", "SP_ATTACK", "SP_DEFENSE", "N_POKEMON", "HP"].map((p) => `PKM_PARAM_${p}`);

/** A facing by the game's numbers (include/constants/directions.h). */
const DIR_SLOT: SlotKind = { choices: [["0", "↑ up"], ["1", "↓ down"], ["2", "← left"], ["3", "→ right"]] };

export const COMMON: Record<string, CardDef> = {
  // Messages (the boxes themselves are Message box cards)
  [WAIT_MESSAGE]: { cat: "msg", short: "Wait for A", full: "Wait for A on the message" },
  [CLOSE_MESSAGES]: { cat: "msg", short: "Close messages", full: "Close every message window" },
  close_message_box: { cat: "msg", short: "Close message", full: "Close the message window" },
  yes_no_box: { cat: "msg", short: "Yes/No → {0}", full: "Ask yes or no, the answer into {0}" },
  option: { cat: "msg", short: "Option {0} → {2}", full: "An option, {0}, giving {2}", quiet: { 1: NO_HINT } },
  // Actors
  talk: { cat: "actor", short: "Lock", full: "Lock: pause everyone, the NPC talked to facing the player" },
  lock_all: { cat: "actor", short: "Pause all", full: "Pause every actor" },
  unlock_all: { cat: "actor", short: "Unlock", full: "Unlock: everyone moves again" },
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
  // The event camera (move_camera has a card of its own: CameraSentence)
  start_camera_event: { cat: "actor", short: "Camera: start", full: "Take the camera for the event" },
  stop_camera_event: { cat: "actor", short: "Camera: end", full: "Give the camera back to the field" },
  lock_camera: { cat: "actor", short: "Unbind camera", full: "Unbind the camera from the player" },
  release_camera: { cat: "actor", short: "Bind camera", full: "Bind the camera to the player again" },
  wait_camera: { cat: "actor", short: "Wait: camera", full: "Wait for the camera's move to end" },
  reset_camera: { cat: "actor", short: "Camera to normal in {0} frames", full: "Move the camera to the zone's normal camera in {0} frames" },
  ev_camera_return: { cat: "actor", short: "Camera back in {0} frames", full: "Move the camera back to where it started in {0} frames" },
  // Warps: the zone by name, the tile, the facing (the sidebar picks the tile on the zone's map)
  map_change_warp: { cat: "flow", short: "Warp to {0} at {1}, {2} facing {3}", full: "Warp to {0}, tile {1}, {2}, facing {3}", slots: { 3: DIR_SLOT } },
  warp: { cat: "flow", short: "Warp (no fade) to {0} at {1}, {2} facing {3}", full: "Warp without the map change's fade to {0}, tile {1}, {2}, facing {3}", slots: { 3: DIR_SLOT } },
  teleport_warp: { cat: "flow", short: "Warp pad to {0} at {1}, {2} facing {3}", full: "Warp by the warp pad's effect to {0}, tile {1}, {2}, facing {3}", slots: { 3: DIR_SLOT } },
  teleport_warp2: { cat: "flow", short: "Warp to {0} at {1}, {3} height {2} facing {4}", full: "Warp to {0}, tile {1}, {3} at height {2}, facing {4}", slots: { 4: DIR_SLOT } },
  quicksand_warp: { cat: "flow", short: "Sink to {0} at {1}, {2}", full: "Sink through the quicksand to {0}, tile {1}, {2}" },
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
  get_pokemon_param: { cat: "poke", short: "Get {2} of party slot {1} → {0}", full: "Put the {2} of the Pokémon in party slot {1} in {0}",
                       slots: { 2: { prefix: "PKM_PARAM_", byNumber: true, only: POKEMON_PARAMS } } },
  get_party_count: { cat: "poke", short: "Party count {1} → {0}", full: "Put the party's count of {1} in {0}",
                     slots: { 1: { choices: [["0", "filled slots"], ["1", "Pokémon, not eggs"], ["2", "Pokémon that can battle"], ["3", "eggs"], ["5", "empty slots"]] } } },
  pokedex_mark_seen: { cat: "poke", short: "Pokédex: seen {1}", full: "Mark seen in the Pokédex {1}", quiet: { 0: "0" } },
  // The interaction's standard behaviours
  feed: { cat: "interact", short: "Standard feed", full: "Feed: the standard reaction to the berry" },
  pet: { cat: "interact", short: "Standard pet", full: "Pet: the standard welcome, wariness or running off" },
  battle: { cat: "interact", short: "Standard battle", full: "Battle: the standard wild battle with its mood's bonus" },
  run_off: { cat: "interact", short: "Run off", full: "Run off: it runs away and is gone until you leave the area" },
  talk_standard: { cat: "interact", short: "Standard talk", full: "Talk: its cry and its mood as an emote" },
};
// (talk() inside an interaction is the standard talk; the card "talk" is the talk's start)
const INTERACTION_DEF: Record<string, string> = { talk: "talk_standard" };

// ---- The Interact command's actions (include/paperwhite2/interact_actions.h), each its own card: its arguments are the
// action, arg1, arg2 and the variable for the result ({0} to {3}); the words before the first slot are the action's
// dropdown. The result's variable of an action whose result means nothing is quiet (0x800c, the layout's own).

export const INTERACT = "interact";
/** Where the actions' and their values' constants are, which the editor reads (the header isn't in include/constants). */
export const INTERACT_HEADER = "include/paperwhite2/interact_actions.h";
const NPC: SlotKind = "value";
const UNUSED = "var(0x800c)";
const action = (short: string, full: string, quiet: Record<number, string> = {}, slots: Record<number, SlotKind> = {}): CardDef =>
  ({ cat: "interact", short, full, quiet, slots: { 1: NPC, ...slots } });

export const INTERACT_ACTIONS: Record<string, CardDef> = {
  INTERACT_ACTION_GET_MOOD: action("Get mood of NPC {1} → {3}", "Put NPC {1}'s mood in {3}", { 2: "0" }),
  INTERACT_ACTION_ADD_MOOD: action("Add mood to NPC {1} {2}", "Change NPC {1}'s mood by {2}", { 3: UNUSED }, { 2: "number" }),
  INTERACT_ACTION_FEED_MOOD: action("Mood by berry of NPC {1} {2}", "Change NPC {1}'s mood by a berry's tier, {2}", { 3: UNUSED }, { 2: { prefix: "INTERACT_REACTION_" } }),
  INTERACT_ACTION_EMOTE: action("Show emote {2} over NPC {1}", "Show the {2} bubble over NPC {1} and wait for it", { 3: UNUSED }, { 2: { prefix: "INTERACT_EMOTE_" } }),
  INTERACT_ACTION_RECALL: action("Recall NPC {1} into {2}", "Recall NPC {1} into the {2} as a follower is, and wait for it (delete the NPC after)", { 3: UNUSED }, { 2: "item" }),
  INTERACT_ACTION_JOIN: action("Join as a caught one → {3}", "The Pokémon of the gift work (0x8010-0x8018) joins as a caught one: the Pokédex's page, a nickname, the party or a box; PID {1} (low) and {2} (high), or a new one where both are 0; where it went in {3}", {}, { 1: "number", 2: "number" }),
  INTERACT_ACTION_GET_MARKS: action("Get marks of NPC {1} → {3}", "Put NPC {1}'s marks in {3}", { 2: "0" }),
  INTERACT_ACTION_SET_MARK: action("Mark NPC {1} {2}", "Give NPC {1} the mark {2}", { 3: UNUSED }, { 2: { prefix: "INTERACT_MARK_" } }),
  INTERACT_ACTION_CLEAR_MARK: action("Unmark NPC {1} {2}", "Take the mark {2} from NPC {1}", { 3: UNUSED }, { 2: { prefix: "INTERACT_MARK_" } }),
  INTERACT_ACTION_BERRY_REACTION: action("Berry reaction of {1} to {2} → {3}", "Put how species {1} takes berry {2} in {3}", {}, { 1: "value", 2: "value" }),
  INTERACT_ACTION_GET_SCORE: action("Get berry score → {3}", "Put the last berry's score in {3}", { 1: "0", 2: "0" }),
  INTERACT_ACTION_GET_BERRY: action("Get berry fed → {3}", "Put the berry fed by the last Feed in {3}", { 1: "0", 2: "0" }),
  INTERACT_ACTION_SET_CATCH_BONUS: action("Catch bonus {1} %", "Make the next battle's catch bonus {1} percent", { 2: "0", 3: UNUSED }, { 1: "number" }),
  INTERACT_ACTION_CATCH_BONUS_FROM_MOOD: action("Catch bonus by mood of NPC {1} → {3}", "Make the next battle's catch bonus NPC {1}'s mood's, its percent in {3}", { 2: "0" }),
  INTERACT_ACTION_ACTOR_IN_FRONT: action("Get NPC in front → {3}", "Put the NPC in front of the player in {3}", { 1: "0", 2: "0" }),
  INTERACT_ACTION_MENU_OPEN: action("Open menu by NPC {1} with {2}", "Open the interaction menu by NPC {1}, offering {2}", { 3: UNUSED }, { 2: "text" }),
  INTERACT_ACTION_MENU_SPECIES: action("Menu species {1}", "The menu is for species {1}", { 2: "0", 3: UNUSED }, { 1: "value" }),
  INTERACT_ACTION_MENU_CHOOSE: action("Wait for menu choice → {3}", "Wait for a choice in the menu, into {3}", { 1: "0", 2: "0" }),
  INTERACT_ACTION_MENU_HIDE: action("Hide menu", "Hide the menu's buttons", { 1: "0", 2: "0", 3: UNUSED }),
  INTERACT_ACTION_MENU_SHOW: action("Show menu", "Show the menu's buttons again", { 1: "0", 2: "0", 3: UNUSED }),
  INTERACT_ACTION_MENU_CLOSE: action("Close menu", "Close the interaction menu", { 1: "0", 2: "0", 3: UNUSED }),
  INTERACT_ACTION_GET_ENTRY: action("Get entry chosen → {3}", "Put the Interact list's entry chosen in {3}", { 1: "0", 2: "0" }),
  INTERACT_ACTION_LIST_CLEAR: action("Clear the list", "Empty the Interact list", { 1: "0", 2: "0", 3: UNUSED }),
  INTERACT_ACTION_LIST_ADD: action("Add to list {1} as {2}", "Add {1} to the Interact list, giving {2}", { 3: UNUSED }, { 1: "message", 2: "number" }),
};

/** An Interact action's card with another action: the NPC kept where both take one, the rest their usual values. */
export function withAction(args: string[], next: string): string[] {
  const def = INTERACT_ACTIONS[next];
  const before = INTERACT_ACTIONS[args[0]?.trim()];
  const out = [next, "", "", ""].map((a, n) => (n === 0 ? a : def?.quiet?.[n] ?? ""));
  if (def?.slots?.[1] === NPC && before?.slots?.[1] === NPC && !def.quiet?.[1]) out[1] = args[1] ?? "";
  return out;
}

/** The card's definition: a common command's, an Interact action's, or null for a generic card. */
export function defOf(c: Card): CardDef | null {
  if (c.t === "talk") return COMMON.talk;
  if (c.t === "call" && c.name === INTERACT && c.args.length === 4) return INTERACT_ACTIONS[c.args[0].trim()] ?? null;
  if (c.t === "call" || c.t === "move") return COMMON[(c.t === "call" && INTERACTION_DEF[c.name]) || c.name] ?? null;
  return null;
}

// ---- Message boxes: each style's words, what follows it, the windows' positions

export const STYLE_WORDS: Record<string, { short: string; full: string }> = {
  talk: { short: "NPC talked to", full: "in the bubble of the NPC talked to" },
  npc: { short: "NPC", full: "in the bubble of NPC" },
  event: { short: "event box", full: "in the grey event box" },
  info: { short: "info box", full: "in the info box" },
  sign: { short: "sign", full: "on a sign" },
  shout: { short: "shout", full: "as a shout" },
  checker: { short: "checkered box", full: "in a checkered box at" },
  at: { short: "box at", full: "in a box at" },
};

/** The windows' positions (MSG_WIN_POS_*, include/field/scrcmd_msg.h). */
export const POSITIONS: [string, string][] = [["0", "auto"], ["1", "top"], ["2", "bottom"], ["3", "top left"], ["4", "bottom left"],
  ["5", "top right"], ["6", "bottom right"]];

/** A wild battle's sections as its card shows them. */
export const WILD_WORDS: Record<string, { label: string; empty: string }> = {
  won: { label: "Won", empty: "It fainted: nothing more" },
  caught: { label: "Caught", empty: "Caught: nothing more" },
  ran: { label: "Ran away", empty: "The player ran (or it fled): nothing more" },
};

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
  { value: "closenow", short: "close (text waits)", full: "close it, its text waiting for A at its end" },
];
/** What follows a sign, which waits for A itself. */
export const SIGN_AFTER: { value: After; short: string; full: string }[] = [
  { value: "close", short: "close", full: "close it" },
  { value: "keep", short: "keep", full: "keep it open" },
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
  no_battle: "no Battle", no_feed: "no Feed", repeat_feed: "Feed again and again",
};
/** The joining Pokémon's ability and gender as the interaction card's dropdowns: each option and its words, "" for the
 * usual (either ability at random, the gender by the species' ratio). */
export const JOIN_ABILITY_CHOICES: [string, string][] = [["", "either"], ["first_ability", "first"], ["second_ability", "second"], ["hidden_ability", "hidden"]];
export const JOIN_GENDER_CHOICES: [string, string][] = [["", "by ratio"], ["male", "male"], ["female", "female"]];

/** An interaction's options with one of a group's (JOIN_ABILITY_CHOICES, JOIN_GENDER_CHOICES) chosen in place of the
 * group's others; "" for none of them. */
export function withChoice(options: string[], group: [string, string][], chosen: string): string[] {
  return [...options.filter((o) => !group.some(([g]) => g && g === o)), ...(chosen ? [chosen] : [])];
}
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

/** The movement groups, each by its actions' names: the first group whose test a name passes takes it. */
const MOVEMENT_GROUPS: { title: string; test: RegExp }[] = [
  { title: "Walk", test: /^walk_(up|down|left|right)/ },
  { title: "Run", test: /^run_/ },
  { title: "Face", test: /^face_/ },
  { title: "Step and turn", test: /^step_/ },
  { title: "Jump and hop", test: /^(jump|hop)_/ },
  { title: "In place", test: /^(walk_in_place|bob_in_place|jump_in_place)/ },
  { title: "Emotes", test: /^emote_/ },
  { title: "Pauses", test: /^(wait_\d+f|idle_)/ },
  { title: "Show, hide and fly", test: /^(hide|show|unhide|rise|fall|fly_)/ },
  { title: "Facing and animation", test: /^(lock_facing|unlock_facing|pause_animation|resume_animation|set_animation|animation_|reset_draw_offset)/ },
  { title: "Unnamed", test: /^action_\d+$/ },
];

/** Every movement action of the reference, grouped (walk, run, face, jump, emotes, pauses, the special ones...), each
 * group in the reference's order; any the groups don't name go under Special. */
export function movementGroups(names: Names): { title: string; items: { value: string; label: string; sub?: string }[] }[] {
  const groups = [...MOVEMENT_GROUPS.map((g) => ({ title: g.title, items: [] as { value: string; label: string; sub?: string }[] })), { title: "Special", items: [] }];
  for (const m of names.movements.values()) {
    const at = MOVEMENT_GROUPS.findIndex((g) => g.test.test(m.name));
    groups[at < 0 ? groups.length - 1 : at].items.push({ value: m.name, label: m.name.replace(/_/g, " "), sub: m.description });
  }
  // (the unnamed last)
  const unnamed = groups.splice(MOVEMENT_GROUPS.length - 1, 1);
  return [...groups, ...unnamed].filter((g) => g.items.length);
}

// ---- The add-command search

export interface PaletteItem {
  key: string;
  label: string;
  /** Its name in the script language, as the Text view writes it (the bank's Short labels). */
  code: string;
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
      { key: "walk", label: "Walk", code: "walk_up", sub: "a tile a step, × count", cat: "actor", make: () => step("walk_up") },
      { key: "face", label: "Face", code: "face_up", sub: "turn without moving", cat: "actor", make: () => step("face_up") },
      { key: "jump", label: "Jump", code: "jump_up", sub: "two tiles", cat: "actor", make: () => step("jump_up") },
      { key: "pause", label: "Pause", code: "wait_8f", sub: "frames", cat: "actor", make: () => step("wait_8f") },
      { key: "emote", label: "Emote !", code: "emote_exclamation", sub: "a ! over it", cat: "actor", make: () => step("emote_exclamation") },
      { key: "walk_in_place", label: "Walk in place", code: "walk_in_place_up", cat: "actor", make: () => step("walk_in_place_up") },
      { key: "hide", label: "Hide", code: "hide", cat: "actor", make: () => step("hide") },
      { key: "show", label: "Show", code: "show", cat: "actor", make: () => step("show") },
    ] }, ...movementGroups(names).map((g) => ({ title: g.title, items: g.items.map((m) => ({
      key: `step:${m.value}`, label: m.label, code: m.value, sub: m.sub, cat: "actor" as const, make: () => step(m.value),
    })) }))];
  }
  // (code: its name in the language, as the Text view writes it)
  const item = (key: string, label: string, code: string, cat: Category, make: () => Card, sub?: string): PaletteItem => ({ key, label, code, cat, make, sub });
  const cmd = (name: string, sub?: string): PaletteItem => {
    const def = COMMON[name];
    const label = (def?.full ?? name).replace(/\s*\{(\w+)\}/g, " …").replace(/ …(, …)+/g, " …").replace(/\s+/g, " ").trim();
    return item(name, label, name, def?.cat ?? categoryOf(name, names), () => callCard(name, blankArgs(name, names)), sub);
  };
  // (a message box by its style's shortcut, or its command where it has none)
  const box = (style: string) => {
    const s = MSG_STYLES.find((m) => m.key === style);
    return item(`msgbox:${style}`, `Message box ${STYLE_WORDS[style].full}`, s?.shortcut?.name ?? s?.command ?? style, "msg", () => newMsgBox(style),
      "shown, waited for and closed (or kept, or not waited for)");
  };
  const talk = item("talk", "Lock", "lock_all + face_player", "actor", () => ({ id: newId(), t: "talk" }), "pause everyone, the NPC talked to facing the player");
  const run = item("run", "Run another script of this file", "Script_N()", "flow", () => ({ id: newId(), t: "run", label: "", jump: false }), "and come back after it, or not");
  const wild = item("wild", "Wild battle", "wild", "poke", () => ({ id: newId(), t: "wild", species: "", level: LEAD_LEVEL, flags: WILD_FLAGS, won: [], caught: [], ran: [] }),
    "won, caught and ran away; a loss blacks out");
  const actions = Object.entries(INTERACT_ACTIONS).map(([name, def]) => item(`interact:${name}`, def.full.replace(/\s*\{(\w+)\}/g, " …").replace(/\s+/g, " ").trim(),
    `interact(${name.replace(/^INTERACT_ACTION_/, "")})`, "interact", () => callCard(INTERACT, withAction([], name)), "interact()"));
  const move = item("move", "Move an actor", RUN_MOVEMENT, "actor", () => ({ id: newId(), t: "move", name: RUN_MOVEMENT, args: ["", "[]"], steps: [step("walk_up")] }), "its steps as cards");
  const ifFlag = item("if:flag", "If a flag is set", "if flag", "flow", () => ({ id: newId(), t: "if", cond: flagTest(true), then: [] }));
  const ifElse = item("if:else", "If … otherwise", "if … else", "flow", () => ({ id: newId(), t: "if", cond: flagTest(true), then: [], else: [] }));
  const ifVar = item("if:var", "If a variable compares", "if var", "flow",
    () => ({ id: newId(), t: "if", cond: { k: "cmp", op: "==", l: { k: "var", text: "" }, r: { k: "const", text: "0" } }, then: [] }));
  const assign = item("var", "Variable =, +, −, ×, ÷", "var =", "data", () => ({ id: newId(), t: "assign", target: "", op: "=", value: "0" }));
  const switchCard = item("switch", "Switch on a variable", "switch", "flow",
    () => ({ id: newId(), t: "switch", on: { k: "var", text: "0x8000" }, cases: [{ id: newId(), value: "0", body: [] }] }));
  const menu = item("menu", "Menu alone (its options)", "menu", "msg", () => ({ id: newId(), t: "menu", name: "menu", args: ["31", "1", "0", "1", `var(${RESULT_VAR})`],
    body: [callCard("option", ["", NO_HINT, "0"]), callCard("option", ["", NO_HINT, "1"])] }), "options, its choice into a variable");
  const choice = item("choice", "Choice list", "menu + option", "msg", () => ({ id: newId(), t: "choice", name: "menu", args: ["31", "1", "0", "1", `var(${RESULT_VAR})`],
    options: ["0", "1"].map((value) => ({ id: newId(), line: "", hint: NO_HINT, value, body: [] })), else: [] }), "options, each with its cards, and B");
  const ask = item("ask", "Ask yes or no", "yes_no_box", "msg", () => ({ id: newId(), t: "ask", question: { id: newId(), t: "msgbox", style: "talk", args: [...MSG_STYLES[0].blank] },
    var: `var(${RESULT_VAR})`, close: { name: MSG_STYLES[0].close, args: [] }, test: "==0", yes: [], no: [], otherwise: false }), "a question, then Yes and No (B)");
  const trainer = item("trainer", "Trainer battle", "trainer", "poke", () => ({ id: newId(), t: "trainer", trainer: "", partner: NO_PARTNER, flags: TRAINER_FLAGS, won: [], lost: [] }),
    "won; a loss blacks out (or goes on)");
  const itemGift = item("gift:item", "Give an item", "item_gift", "poke", () => ({ id: newId(), t: "item_gift", item: "", count: "1" }), "its fanfare and message, or the bag's full");
  const pokemonGift = item("gift:pokemon", "Give a Pokémon", "pokemon_gift", "poke", () => ({ id: newId(), t: "pokemon_gift", args: POKEMON_GIFT_ARGS.map((a) => a.usual ?? (a.name === "level" ? "5" : "")) }),
    "to the party or the PC, its fanfare and a nickname");
  // (a condition on a command's result: that command's name)
  const probeIf = (key: ProbeKey, label: string) => item(`if:${key}`, label, `if ${probeOf({ key, holds: true }).probe.name}`, "flow", () => ({ id: newId(), t: "if", ...probeOf({ key, holds: true }), then: [] }));
  const interaction = item("interaction", "Pokémon interaction", "interaction", "interact",
    () => ({ id: newId(), t: "interaction", actor: "", species: "", options: [], entries: [{ id: newId(), line: "", body: [callCard("pet")] }] }), "Feed, Battle and Interact");
  const comment = item("comment", "Comment", "//", "custom", () => ({ id: newId(), t: "comment", text: "// " }));
  const text = item("text", "Script text", "asm / text", "custom", () => ({ id: newId(), t: "text", text: "" }), "anything, in the script language");
  const label = item("label", "Label", "label:", "flow", () => ({ id: newId(), t: "label", name: "" }));
  const goTo = item("goto", "Go to a label", "goto", "flow", () => ({ id: newId(), t: "goto", target: "" }));
  // (a camera move starts as the normal camera, 30 frames, its target to pick on the map)
  const cameraMove = item("move_camera", "Move the camera", "move_camera", "actor", () => callCard("move_camera", ["9688", "0", "0xed000", "", "", "", "30"]),
    "to look at a tile, in degrees, tiles and frames");
  const leave = item("leave", "Leave the interaction", "leave", "interact", () => ({ id: newId(), t: "leave" }));
  // (the Pokémon gift's global is its block's)
  const globals = [...names.globals.values()].filter((g) => g.name !== "pokemon_gift").map((g) => cmd(g.name, `global ${g.script}`));
  return [
    { title: "Most used", items: [box("talk"), ifFlag, move, cmd("wait_movement"), cmd("set_flag"), assign, talk, cmd("unlock_all"), cmd("end"), cmd("play_sound"), itemGift] },
    { title: "Messages", items: [...MSG_STYLES.map((s) => box(s.key)), cmd(WAIT_MESSAGE), cmd(CLOSE_MESSAGES), ask, choice, cmd("yes_no_box"), menu, cmd("option")] },
    { title: "Flow", items: [ifFlag, ifVar, ifElse, probeIf("item", "If the bag has an item"), probeIf("species", "If the party has a species"), probeIf("season", "If it's a season"),
      switchCard, run, cmd("call_global_script"), cmd("wait_moment"), cmd("return_after_delay"), cmd("end"), cmd("return"), label, goTo] },
    { title: "Actors", items: [talk, cmd("unlock_all"), cmd("lock_all"), cmd("face_player"), move, cmd("wait_movement"), cmd("remove_npc"), cmd("add_npc"), cmd("set_npc_position")] },
    { title: "Flags and variables", items: [cmd("set_flag"), cmd("clear_flag"), assign, cmd("set_var_flag_status"), cmd("store_random_number")] },
    { title: "Items and Pokémon", items: [itemGift, pokemonGift, trainer, wild, cmd("give_item"), cmd("take_item"),
      ...globals.filter((g) => /battle|item/.test(g.key) && !/^interact/.test(g.key)), cmd("start_trainer_battle"),
      cmd("get_pokemon_param"), cmd("get_party_count"), cmd("pokedex_mark_seen"), cmd("cry")] },
    { title: "Camera", items: [cmd("start_camera_event"), cmd("lock_camera"), cameraMove,
      ...["wait_camera", "reset_camera", "ev_camera_return", "release_camera", "stop_camera_event"].map((c) => cmd(c))] },
    { title: "Warps", items: ["map_change_warp", "teleport_warp2", "teleport_warp", "quicksand_warp"].map((c) => cmd(c)) },
    { title: "Sound", items: [cmd("play_sound"), cmd("wait_sound"), cmd("play_fanfare"), cmd("wait_fanfare"), cmd("cry"), cmd("wait_cry")] },
    { title: "Interaction", items: [interaction, ...INTERACTION_CALLS.map((c) => item(c, COMMON[INTERACTION_DEF[c] ?? c].full, c, "interact", () => callCard(c), `${c}(), inside an interaction`)), leave,
      ...actions, ...globals.filter((g) => /^interact/.test(g.key))] },
    { title: "Global scripts", items: globals },
    { title: "Anything else", items: [comment, text] },
    { title: "Every command", items: [...names.commands.values()].map((c) => cmd(c.name, c.description)) },
  ];
}
