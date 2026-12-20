// The card editor's model (docs/paperwhite2/design/script-blocks.md): a script's statements in the script language
// (shared/scriptlang/lang.ts) as cards and back, losslessly, so the cards save through the language's own translation
// and nothing changes in how the .s is written. A card is a statement, or a run of them the game's scripts write
// together (a message box of any style, its wait and its close, or the language's shortcut for the three; pausing
// everyone and facing the player; running another script of the file, called or jumped to); a block's cards hold its
// branches' cards; a Move holds its steps as cards. Anything without a card of its own (asm, aliases) is a Script text
// card: its text, kept as written. Also the checks of the cards' slots (an empty or bad one blocks the save), and the
// rules of dragging: which blocks fold while a card is held, and moving a card from one list to another.

import { INTERACTION_CALLS, INTERACTION_SECTIONS, LEAD_LEVEL, MENUS, NO_HINT, ParseError, WILD_SECTIONS, isVarText, parseCondition, parseStatements, printExpr,
  printScript, printStatements, splitTop, type AssignOp, type Expr, type Script, type Stmt } from "../../../shared/scriptlang/lang.ts";
import { SHORTCUT_NAMES, messageArgs, shortcutArgs } from "../../../shared/scriptlang/shortcuts.ts";
import type { Names, RefArg } from "../../../shared/scriptlang/translate.ts";

let lastId = 0;
/** A new card's (or a list entry's) id, unique in the page. */
export const newId = () => `c${++lastId}`;

export interface Step { id: string; t: "step"; name: string; count?: string }
export interface Entry { id: string; line: string; body: Card[] }
export interface Case { id: string; value: string; body: Card[] }
export type Section = (typeof INTERACTION_SECTIONS)[number];
export type WildSection = (typeof WILD_SECTIONS)[number];

export type Card =
  | { id: string; t: "call"; name: string; args: string[] }
  // A message box: its style's command (MSG_STYLES) with its arguments, and the wait and the close after it where they
  // follow; short: written as the style's shortcut, with that many arguments (say(3) is 1), where it still is one
  | { id: string; t: "msgbox"; style: string; args: string[]; wait?: string; close?: CloseCall; short?: number }
  // lock_all() then face_player()
  | { id: string; t: "talk" }
  // Another script of the file run: called, coming back after it (Script_8();), or jumped to (goto Script_8;)
  | { id: string; t: "run"; label: string; jump: boolean }
  // A command that runs a movement written in it: apply_movement(actor, [steps])
  | { id: string; t: "move"; name: string; args: string[]; steps: Step[] }
  // movement NAME = [steps];
  | { id: string; t: "movement"; name: string; steps: Step[] }
  | Step
  | { id: string; t: "assign"; target: string; op: AssignOp; value: string }
  | { id: string; t: "if"; cond: Expr; then: Card[]; else?: Card[] }
  | { id: string; t: "switch"; on: Expr; cases: Case[]; else?: Card[] }
  | { id: string; t: "menu"; name: string; args: string[]; body: Card[] }
  | { id: string; t: "interaction"; actor: string; species: string; options: string[]; entries: Entry[]; feed?: Card[]; battle?: Card[]; run?: Card[] }
  | { id: string; t: "leave" }
  | { id: string; t: "wild"; species: string; level: string; flags: string; won: Card[]; caught: Card[]; ran: Card[] }
  | { id: string; t: "label"; name: string }
  | { id: string; t: "goto"; target: string }
  | { id: string; t: "ifgoto"; cond: Expr; target: string }
  | { id: string; t: "comment"; text: string }
  | { id: string; t: "blank" }
  // Script text: statements as written, kept verbatim until they parse
  | { id: string; t: "text"; text: string };

/** What follows a message box: a wait for A and its close ("close"), the wait alone ("keep"), nothing ("none"), or the
 * close alone ("closenow", where the text waits itself with a page break at its end). */
export type After = "close" | "keep" | "none" | "closenow";
/** A message box's close: a command and its arguments (a box at a place is closed by its window's number). */
export interface CloseCall { name: string; args: string[] }

/** A script as cards: its body and its routines'. */
export interface Doc {
  number: number;
  body: Card[];
  subs: { id: string; name: string; body: Card[] }[];
}

// The commands the cards put together (the command reference's names for them)
export const WAIT_MESSAGE = "wait_message";
export const WAIT_BUTTON = "wait_for_button";
export const CLOSE_MESSAGES = "close_all_message_boxes";
export const PAUSE_ALL = "lock_all";
export const FACE_PLAYER = "face_player";
export const RUN_MOVEMENT = "apply_movement";
/** The waits a message box's card takes in: MsgWaitAdvance and LastKeyWait. */
export const WAITS = [WAIT_MESSAGE, WAIT_BUTTON];

/** A message box's style: the command that shows it, the language's shortcut for it shown, waited for and closed
 * (shortcuts.ts) with that shortcut's wait and close, its arguments' places, and its own close. Places, by the
 * commands' handlers (src/ov036/scrcmd_msg.c): a talk window's position and frame, a box's position, a box at a
 * place's corner and window number (its close's argument), a checkered box's corner and frame. */
export interface MsgStyle {
  key: string;
  command: string;
  shortcut?: { name: string; wait?: string; close: string };
  line: number;
  npc?: number;
  position?: number;
  frame?: number;
  x?: number;
  y?: number;
  window?: number;
  /** A new card's arguments, its line empty. */
  blank: string[];
  close: string;
  /** It waits for A itself (a sign): its card's choices are to close it or keep it. */
  waits?: boolean;
}

export const MSG_STYLES: MsgStyle[] = [
  { key: "talk", command: "message2", shortcut: { name: "say", wait: WAIT_BUTTON, close: "close_message_box" }, line: 1, position: 2, frame: 3,
    blank: ["MSGFILE_SCRIPT", "", "0", "0"], close: "close_message_box" },
  { key: "npc", command: "message", shortcut: { name: "say_npc", wait: WAIT_BUTTON, close: "close_message_box" }, line: 1, npc: 2, position: 3, frame: 4,
    blank: ["MSGFILE_SCRIPT", "", "", "0", "0"], close: "close_message_box" },
  { key: "event", command: "event_grey_message", shortcut: { name: "say_event", wait: WAIT_BUTTON, close: "close_event_grey_message" }, line: 0, position: 1,
    blank: ["", "2"], close: "close_event_grey_message" },
  { key: "info", command: "bubble_message", shortcut: { name: "say_bubble", wait: WAIT_BUTTON, close: "close_bubble_message" }, line: 0, position: 1,
    blank: ["", "2"], close: "close_bubble_message" },
  { key: "sign", command: "bordered_message", shortcut: { name: "say_sign", close: "close_bordered_message" }, line: 0, position: 1,
    blank: ["", "2"], close: "close_bordered_message", waits: true },
  { key: "shout", command: "angry_message", line: 0, position: 1, blank: ["", "2"], close: CLOSE_MESSAGES },
  { key: "checker", command: "checker_message", line: 0, x: 1, y: 2, frame: 3, blank: ["", "0", "0", "0"], close: "close_checker_message" },
  { key: "at", command: "show_message_at", line: 0, x: 1, y: 2, window: 3, blank: ["", "1", "1", "1"], close: "close_show_message_at" },
];
export const MSG_STYLE = new Map(MSG_STYLES.map((s) => [s.key, s]));
const STYLE_OF_COMMAND = new Map(MSG_STYLES.map((s) => [s.command, s]));
const STYLE_OF_SHORTCUT = new Map(MSG_STYLES.flatMap((s) => (s.shortcut ? [[s.shortcut.name, s] as const] : [])));

/** A style's own close's arguments for a card's: a box at a place's window number, else none. */
const closeArgs = (style: MsgStyle, args: string[]) => (style.window !== undefined ? [args[style.window] ?? ""] : []);

/** What follows a message box, as its card's choice. */
export function afterOf(c: Extract<Card, { t: "msgbox" }>): After {
  if (MSG_STYLE.get(c.style)?.waits) return c.close ? "close" : "keep";
  return c.wait ? (c.close ? "close" : "keep") : c.close ? "closenow" : "none";
}

/** A message box's card with what follows it chosen: the wait and the close it had kept, else its style's (its
 * shortcut's where it has one). */
export function withAfter(c: Extract<Card, { t: "msgbox" }>, after: After): Extract<Card, { t: "msgbox" }> {
  const style = MSG_STYLE.get(c.style)!;
  const wait = c.wait ?? style.shortcut?.wait ?? WAIT_MESSAGE;
  const close = c.close ?? { name: style.shortcut?.close ?? style.close, args: closeArgs(style, c.args) };
  const { wait: _w, close: _c, ...rest } = c;
  void _w; void _c;
  if (style.waits) return after === "close" ? { ...rest, ...(c.wait ? { wait: c.wait } : {}), close } : { ...rest, ...(c.wait ? { wait: c.wait } : {}) };
  return { ...rest, ...(after === "close" || after === "keep" ? { wait } : {}), ...(after === "close" || after === "closenow" ? { close } : {}) };
}

/** A message box's card in another style: its line (and NPC, place or position, where both have one) kept, what
 * follows it the same, written as the new style's shortcut where it can be. */
export function withStyle(c: Extract<Card, { t: "msgbox" }>, key: string): Extract<Card, { t: "msgbox" }> {
  const from = MSG_STYLE.get(c.style)!;
  const to = MSG_STYLE.get(key)!;
  const args = [...to.blank];
  for (const part of ["line", "npc", "position", "x", "y"] as const) {
    const a = from[part], b = to[part];
    // (a position only where it was set: a bubble's usual one, auto, isn't a box's, the bottom)
    if (a !== undefined && b !== undefined && c.args[a] !== undefined && (part !== "position" || c.args[a].trim() !== from.blank[a])) args[b] = c.args[a];
  }
  const after = afterOf(c);
  const next: Extract<Card, { t: "msgbox" }> = { id: c.id, t: "msgbox", style: key, args, ...(to.shortcut ? { short: 1 } : {}) };
  return withAfter(next, to.waits ? (after === "keep" || after === "none" ? "keep" : "close") : from.waits ? (after === "close" ? "close" : "keep") : after);
}

/** A new message box's card: shown, waited for and closed, as its style's shortcut where it has one. */
export function newMsgBox(key = "talk"): Card {
  const style = MSG_STYLE.get(key)!;
  return withAfter({ id: newId(), t: "msgbox", style: key, args: [...style.blank], ...(style.shortcut ? { short: 1 } : {}) }, "close");
}

const call = (s: Stmt | undefined, name: string) => s?.k === "call" && s.name === name && s.args.length === 0;
/** A script of the file's label, which a call or a jump runs as Run script. */
export const SCRIPT_LABEL = /^Script_\d+$/;

/** The message box a statement starts, with the wait and the close after it, and how many statements it takes. */
function readMsgBox(stmts: Stmt[], i: number): { card: Card; used: number } | null {
  const s = stmts[i];
  if (s.k !== "call") return null;
  const id = newId();
  const byShortcut = STYLE_OF_SHORTCUT.get(s.name);
  if (byShortcut) {
    const args = messageArgs(SHORTCUT_NAMES.get(s.name)!, s.args);
    if (typeof args === "string") return null;
    const { wait, close } = byShortcut.shortcut!;
    return { card: { id, t: "msgbox", style: byShortcut.key, args, ...(wait ? { wait } : {}), close: { name: close, args: [] }, short: s.args.length }, used: 1 };
  }
  const style = STYLE_OF_COMMAND.get(s.name);
  if (!style) return null;
  let used = 1;
  const next = stmts[i + used];
  const wait = next?.k === "call" && WAITS.includes(next.name) && !next.args.length ? next.name : undefined;
  if (wait) used++;
  const after = stmts[i + used];
  const own = closeArgs(style, s.args);
  const close = after?.k === "call" && ((after.name === CLOSE_MESSAGES && !after.args.length)
    || (after.name === style.close && after.args.length === own.length && after.args.every((a, n) => a.trim() === own[n].trim())))
    ? { name: after.name, args: [...after.args] } : undefined;
  if (close) used++;
  return { card: { id, t: "msgbox", style: style.key, args: [...s.args], ...(wait ? { wait } : {}), ...(close ? { close } : {}) }, used };
}

/** A message box's statements: its shortcut where it was written as one and still is one, else its command, wait and
 * close. */
function msgBoxStmts(c: Extract<Card, { t: "msgbox" }>): Stmt[] {
  const style = MSG_STYLE.get(c.style)!;
  const sc = style.shortcut;
  const shortcut = sc && SHORTCUT_NAMES.get(sc.name);
  if (c.short !== undefined && shortcut && c.wait === sc.wait && c.close?.name === sc.close && !c.close.args.length) {
    const trimmed = shortcutArgs(shortcut, c.args);
    if (trimmed) {
      const n = Math.min(shortcut.params.length, Math.max(trimmed.length, c.short));
      return [{ k: "call", name: sc.name, args: shortcut.params.slice(0, n).map((p) => c.args[p.arg]) }];
    }
  }
  const out: Stmt[] = [{ k: "call", name: style.command, args: [...c.args] }];
  if (c.wait) out.push({ k: "call", name: c.wait, args: [] });
  if (c.close) out.push({ k: "call", name: c.close.name, args: [...c.close.args] });
  return out;
}

/** A movement's [steps] as step cards, or null where its text isn't only steps written as they print. */
export function stepsOf(text: string): Step[] | null {
  const t = text.trim();
  if (!t.startsWith("[") || !t.endsWith("]")) return null;
  const inner = t.slice(1, -1);
  const parts = inner.trim() ? splitTop(inner) : [];
  const steps: Step[] = [];
  for (const p of parts) {
    const m = /^([A-Za-z_]\w*)(?:\(([^()]*)\))?$/.exec(p);
    if (!m) return null;
    steps.push(m[2] === undefined ? { id: newId(), t: "step", name: m[1] } : { id: newId(), t: "step", name: m[1], count: m[2] });
  }
  return printSteps(steps) === t ? steps : null;
}

export const printStep = (s: Step) => (s.count === undefined ? s.name : `${s.name}(${s.count})`);
export const printSteps = (steps: Step[]) => `[${steps.map(printStep).join(", ")}]`;

/** Statements as cards. */
export function toCards(stmts: Stmt[]): Card[] {
  const out: Card[] = [];
  for (let i = 0; i < stmts.length; i++) {
    const s = stmts[i];
    const id = newId();
    switch (s.k) {
      case "call": {
        const box = readMsgBox(stmts, i);
        if (box) {
          out.push(box.card);
          i += box.used - 1;
          break;
        }
        if (SCRIPT_LABEL.test(s.name) && !s.args.length) {
          out.push({ id, t: "run", label: s.name, jump: false });
          break;
        }
        if (s.name === PAUSE_ALL && !s.args.length && call(stmts[i + 1], FACE_PLAYER)) {
          out.push({ id, t: "talk" });
          i++;
          break;
        }
        const steps = s.name === RUN_MOVEMENT && s.args.length === 2 ? stepsOf(s.args[1]) : null;
        if (steps) out.push({ id, t: "move", name: s.name, args: [...s.args], steps });
        else out.push({ id, t: "call", name: s.name, args: [...s.args] });
        break;
      }
      case "movement": {
        const steps = stepsOf(`[${s.steps.join(", ")}]`);
        out.push(steps ? { id, t: "movement", name: s.name, steps } : textCard(s));
        break;
      }
      case "assign": out.push({ id, t: "assign", target: s.target, op: s.op, value: s.value }); break;
      case "if": out.push({ id, t: "if", cond: s.cond, then: toCards(s.then), ...(s.else ? { else: toCards(s.else) } : {}) }); break;
      case "switch":
        out.push({ id, t: "switch", on: s.on, cases: s.cases.map((c) => ({ id: newId(), value: c.value, body: toCards(c.body) })),
                   ...(s.else ? { else: toCards(s.else) } : {}) });
        break;
      case "menu": out.push({ id, t: "menu", name: s.name, args: [...s.args], body: toCards(s.body) }); break;
      case "interaction": {
        const card: Card = { id, t: "interaction", actor: s.actor, species: s.species, options: [...s.options],
                             entries: s.entries.map((e) => ({ id: newId(), line: e.line, body: toCards(e.body) })) };
        for (const section of INTERACTION_SECTIONS) { const body = s[section]; if (body) card[section] = toCards(body); }
        out.push(card);
        break;
      }
      case "leave": out.push({ id, t: "leave" }); break;
      case "wild":
        out.push({ id, t: "wild", species: s.species, level: s.level, flags: s.flags, won: toCards(s.won), caught: toCards(s.caught), ran: toCards(s.ran) });
        break;
      case "label": out.push({ id, t: "label", name: s.name }); break;
      case "goto": out.push(SCRIPT_LABEL.test(s.target) ? { id, t: "run", label: s.target, jump: true } : { id, t: "goto", target: s.target }); break;
      case "ifgoto": out.push({ id, t: "ifgoto", cond: s.cond, target: s.target }); break;
      case "comment": out.push({ id, t: "comment", text: s.text }); break;
      case "blank": out.push({ id, t: "blank" }); break;
      default: out.push(textCard(s));
    }
  }
  return out;
}

const textCard = (s: Stmt): Card => ({ id: newId(), t: "text", text: printStatements([s]) });

/** A Script text card's statements, or its parse error. */
export function textStatements(text: string): Stmt[] | ParseError {
  try {
    return parseStatements(text);
  } catch (e) {
    if (e instanceof ParseError) return e;
    throw e;
  }
}

/** Cards as statements. A Script text card that doesn't parse goes in as `bad`'s statement for it (the printed text's
 * place holder); without `bad`, it throws its error. */
export function toStmts(cards: Card[], bad?: (card: Card) => Stmt): Stmt[] {
  const out: Stmt[] = [];
  for (const c of cards) {
    switch (c.t) {
      case "call": out.push({ k: "call", name: c.name, args: [...c.args] }); break;
      case "msgbox": out.push(...msgBoxStmts(c)); break;
      case "run": out.push(c.jump ? { k: "goto", target: c.label } : { k: "call", name: c.label, args: [] }); break;
      case "wild":
        out.push({ k: "wild", species: c.species, level: c.level, flags: c.flags, won: toStmts(c.won, bad), caught: toStmts(c.caught, bad), ran: toStmts(c.ran, bad) });
        break;
      case "talk": out.push({ k: "call", name: PAUSE_ALL, args: [] }, { k: "call", name: FACE_PLAYER, args: [] }); break;
      case "move": out.push({ k: "call", name: c.name, args: c.args.map((a, n) => (n === 1 ? printSteps(c.steps) : a)) }); break;
      case "movement": out.push({ k: "movement", name: c.name, steps: c.steps.map(printStep) }); break;
      // (a step outside a movement has no statement: the drag rules keep them in their Moves)
      case "step": break;
      case "assign": out.push({ k: "assign", target: c.target, op: c.op, value: c.value }); break;
      case "if": out.push(c.else ? { k: "if", cond: c.cond, then: toStmts(c.then, bad), else: toStmts(c.else, bad) } : { k: "if", cond: c.cond, then: toStmts(c.then, bad) }); break;
      case "switch": {
        const cases = c.cases.map((k) => ({ value: k.value, body: toStmts(k.body, bad) }));
        out.push(c.else ? { k: "switch", on: c.on, cases, else: toStmts(c.else, bad) } : { k: "switch", on: c.on, cases });
        break;
      }
      case "menu": out.push({ k: "menu", name: c.name, args: [...c.args], body: toStmts(c.body, bad) }); break;
      case "interaction": {
        const s: Extract<Stmt, { k: "interaction" }> = { k: "interaction", actor: c.actor, species: c.species, options: [...c.options],
                                                          entries: c.entries.map((e) => ({ line: e.line, body: toStmts(e.body, bad) })) };
        for (const section of INTERACTION_SECTIONS) { const body = c[section]; if (body) s[section] = toStmts(body, bad); }
        out.push(s);
        break;
      }
      case "leave": out.push({ k: "leave" }); break;
      case "label": out.push({ k: "label", name: c.name }); break;
      case "goto": out.push({ k: "goto", target: c.target }); break;
      case "ifgoto": out.push({ k: "ifgoto", cond: c.cond, target: c.target }); break;
      case "comment": out.push({ k: "comment", text: c.text }); break;
      case "blank": out.push({ k: "blank" }); break;
      case "text": {
        const parsed = textStatements(c.text);
        if (parsed instanceof ParseError) {
          if (!bad) throw parsed;
          out.push(bad(c));
        } else out.push(...parsed);
        break;
      }
    }
  }
  return out;
}

export function toDoc(script: Script): Doc {
  return { number: script.number, body: toCards(script.body), subs: (script.subs ?? []).map((s) => ({ id: newId(), name: s.name, body: toCards(s.body) })) };
}

export function fromDoc(doc: Doc, bad?: (card: Card) => Stmt): Script {
  const script: Script = { number: doc.number, body: toStmts(doc.body, bad) };
  if (doc.subs.length) script.subs = doc.subs.map((s) => ({ name: s.name, body: toStmts(s.body, bad) }));
  return script;
}

/** The cards' script as the language prints it. A Script text card that doesn't parse is put in as it is written, so the
 * Text view shows the user's text and its error. */
export function printDoc(doc: Doc): string {
  const verbatim = new Map<string, string>();
  const text = printScript(fromDoc(doc, (card) => {
    verbatim.set(card.id, (card as { text: string }).text);
    return { k: "comment", text: `//\u0000${card.id}` };
  }));
  if (!verbatim.size) return text;
  return text.replace(/^( *)\/\/\u0000(\w+)$/gm, (_, pad: string, id: string) => verbatim.get(id)!.split("\n").map((l) => (l ? pad + l : l)).join("\n"));
}

// ---- Lists: every list of cards in a script, by a key, to drag cards between

export type ListKind = "cards" | "steps";
export interface CardList { key: string; kind: ListKind; cards: Card[] }

/** A card's own lists, in their order on the page. */
export function childLists(c: Card): CardList[] {
  switch (c.t) {
    case "if": return [{ key: `${c.id}/then`, kind: "cards", cards: c.then }, ...(c.else ? [{ key: `${c.id}/else`, kind: "cards" as const, cards: c.else }] : [])];
    case "switch": return [...c.cases.map((k) => ({ key: `${c.id}/case:${k.id}`, kind: "cards" as const, cards: k.body })),
                           ...(c.else ? [{ key: `${c.id}/else`, kind: "cards" as const, cards: c.else }] : [])];
    case "menu": return [{ key: `${c.id}/body`, kind: "cards", cards: c.body }];
    case "interaction": return [...c.entries.map((e) => ({ key: `${c.id}/entry:${e.id}`, kind: "cards" as const, cards: e.body })),
                                ...INTERACTION_SECTIONS.flatMap((s) => (c[s] ? [{ key: `${c.id}/${s}`, kind: "cards" as const, cards: c[s]! }] : []))];
    case "move": case "movement": return [{ key: `${c.id}/steps`, kind: "steps", cards: c.steps }];
    case "wild": return WILD_SECTIONS.map((s) => ({ key: `${c.id}/${s}`, kind: "cards" as const, cards: c[s] }));
    default: return [];
  }
}

/** A card with one of its lists replaced. */
export function withList(c: Card, key: string, cards: Card[]): Card {
  const part = key.slice(key.indexOf("/") + 1);
  switch (c.t) {
    case "if": return part === "then" ? { ...c, then: cards } : { ...c, else: cards };
    case "switch":
      if (part === "else") return { ...c, else: cards };
      return { ...c, cases: c.cases.map((k) => (`case:${k.id}` === part ? { ...k, body: cards } : k)) };
    case "menu": return { ...c, body: cards };
    case "interaction":
      if (part.startsWith("entry:")) return { ...c, entries: c.entries.map((e) => (`entry:${e.id}` === part ? { ...e, body: cards } : e)) };
      return { ...c, [part]: cards };
    case "move": case "movement": return { ...c, steps: cards as Step[] };
    case "wild": return { ...c, [part]: cards };
    default: return c;
  }
}

/** Every list of the doc: its body, its routines' and every block's, in page order. */
export function allLists(doc: Doc): CardList[] {
  const out: CardList[] = [];
  const walk = (l: CardList) => { out.push(l); for (const c of l.cards) for (const child of childLists(c)) walk(child); };
  walk({ key: "body", kind: "cards", cards: doc.body });
  for (const s of doc.subs) walk({ key: `sub:${s.id}`, kind: "cards", cards: s.body });
  return out;
}

/** The doc with a list replaced by what fn makes of it. */
export function updateList(doc: Doc, key: string, fn: (cards: Card[]) => Card[]): Doc {
  if (key === "body") return { ...doc, body: fn(doc.body) };
  if (key.startsWith("sub:")) return { ...doc, subs: doc.subs.map((s) => (`sub:${s.id}` === key ? { ...s, body: fn(s.body) } : s)) };
  const owner = key.slice(0, key.indexOf("/"));
  const inList = (cards: Card[]): Card[] => cards.map((c) => {
    if (c.id === owner) { const list = childLists(c).find((l) => l.key === key); return list ? withList(c, key, fn(list.cards)) : c; }
    const lists = childLists(c);
    if (!lists.length) return c;
    let next = c;
    for (const l of lists) { const cards = inList(l.cards); if (cards !== l.cards && cards.some((x, i) => x !== l.cards[i])) next = withList(next, l.key, cards); }
    return next;
  });
  return { ...doc, body: inList(doc.body), subs: doc.subs.map((s) => ({ ...s, body: inList(s.body) })) };
}

/** The doc with one card replaced (by id), wherever it is. */
export function updateCard(doc: Doc, id: string, fn: (card: Card) => Card): Doc {
  const where = findCard(doc, id);
  if (!where) return doc;
  return updateList(doc, where.list, (cards) => cards.map((c) => (c.id === id ? fn(c) : c)));
}

/** Where a card is: its list's key and its place in it. */
export function findCard(doc: Doc, id: string): { list: string; index: number; card: Card } | null {
  for (const l of allLists(doc)) {
    const index = l.cards.findIndex((c) => c.id === id);
    if (index >= 0) return { list: l.key, index, card: l.cards[index] };
  }
  return null;
}

/** The ids of the cards a card is inside, outermost first. */
export function containersOf(doc: Doc, id: string): string[] {
  const path: string[] = [];
  const walk = (cards: Card[]): boolean => {
    for (const c of cards) {
      if (c.id === id) return true;
      path.push(c.id);
      if (childLists(c).some((l) => walk(l.cards))) return true;
      path.pop();
    }
    return false;
  };
  if (walk(doc.body) || doc.subs.some((s) => walk(s.body))) return path;
  return [];
}

/** Whether a list may take a card: steps go in movements and other cards out of them, and no card into itself. */
export function canDrop(doc: Doc, id: string, list: string): boolean {
  const where = findCard(doc, id);
  const target = allLists(doc).find((l) => l.key === list);
  if (!where || !target) return false;
  if ((where.card.t === "step") !== (target.kind === "steps")) return false;
  const owner = list.includes("/") ? list.slice(0, list.indexOf("/")) : null;
  return !owner || (owner !== id && !containersOf(doc, owner).includes(id));
}

/** The doc with a card moved to a place in a list (the place as the list is before the move). */
export function moveCard(doc: Doc, id: string, list: string, index: number): Doc {
  const from = findCard(doc, id);
  if (!from || !canDrop(doc, id, list)) return doc;
  const at = from.list === list && from.index < index ? index - 1 : index;
  const without = updateList(doc, from.list, (cards) => cards.filter((c) => c.id !== id));
  return updateList(without, list, (cards) => [...cards.slice(0, at), from.card, ...cards.slice(at)]);
}

export function insertCard(doc: Doc, list: string, index: number, card: Card): Doc {
  return updateList(doc, list, (cards) => [...cards.slice(0, index), card, ...cards.slice(index)]);
}

export function removeCard(doc: Doc, id: string): Doc {
  const where = findCard(doc, id);
  return where ? updateList(doc, where.list, (cards) => cards.filter((c) => c.id !== id)) : doc;
}

// ---- Folding

/** The large blocks, which fold while a card is dragged below them: an interaction, a wild battle. */
export const isLarge = (c: Card) => c.t === "interaction" || c.t === "wild";
/** Whether a card is a block that folds (its lists, or a Script text card's text). */
export const folds = (c: Card) => childLists(c).length > 0 || c.t === "text" || c.t === "if" || c.t === "switch";

/** The blocks that fold while a card is held (the user's rules, 2026-12-19): nothing above the held card, so the list
 * doesn't shorten above it and it doesn't jump; below it only the large blocks (an interaction), never an If, so a card
 * can still go between two; and never a block the held card is in, so it can move among its neighbours. */
export function dragFolds(doc: Doc, held: string): Set<string> {
  const inside = new Set(containersOf(doc, held));
  const out = new Set<string>();
  let below = false;
  const walk = (cards: Card[]) => {
    for (const c of cards) {
      if (c.id === held) { below = true; continue; }
      if (below && isLarge(c) && !inside.has(c.id)) { out.add(c.id); continue; }
      for (const l of childLists(c)) walk(l.cards);
    }
  };
  walk(doc.body);
  for (const s of doc.subs) walk(s.body);
  return out;
}

/** Every block's id, for Fold all. */
export function blockIds(doc: Doc): string[] {
  const out: string[] = [];
  const walk = (cards: Card[]) => { for (const c of cards) { if (folds(c)) out.push(c.id); for (const l of childLists(c)) walk(l.cards); } };
  walk(doc.body);
  for (const s of doc.subs) walk(s.body);
  return out;
}

/** How many cards a list holds, its blocks' too (for a folded block's summary). */
export function countCards(cards: Card[]): number {
  return cards.reduce((n, c) => n + (c.t === "blank" ? 0 : 1) + childLists(c).reduce((m, l) => m + countCards(l.cards), 0), 0);
}

// ---- Slots: what each argument is, and whether it's filled in right

/** What a slot holds, for its picker and its check. */
export type SlotKind =
  | "message" | "flag" | "var" | "value" | "number" | "actor" | "species" | "item" | "sound" | "msgfile" | "text"
  // A constant by its name (or by its number, byNumber), only some of its prefix's where only names them
  | { prefix: string; byNumber?: boolean; only?: string[] }
  // One of a few values, each with its words
  | { choices: [string, string][] };

export interface ArgSpec { name: string; kind: SlotKind; optional?: boolean; default?: string }

const PREFIX_KINDS: Record<string, string> = { trainer: "TRAINER_", zone: "ZONE_", move: "MOVE_", type: "TYPE_", ability: "ABILITY_", nature: "NATURE_" };

/** A slot's kind from the command reference's argument. */
export function slotKind(a: { kind?: string; type?: RefArg["type"] }): SlotKind {
  const kind = a.kind ?? "number";
  if (kind === "message" || kind === "flag" || kind === "species" || kind === "item" || kind === "sound" || kind === "msgfile" || kind === "actor") return kind;
  // (a variable's argument that takes a number too, any, is a value)
  if (a.type === "var") return "var";
  if (PREFIX_KINDS[kind]) return { prefix: PREFIX_KINDS[kind] };
  if (kind === "label") return "text";
  return a.type === "any" ? "value" : "number";
}

/** A call's arguments as the language takes them (a command's, a shortcut's, a named global's, a menu's or an
 * option's), or null for a name it doesn't know (a routine's call). */
export function argSpecs(name: string, names: Names): ArgSpec[] | null {
  const shortcut = SHORTCUT_NAMES.get(name);
  if (shortcut) return shortcut.params.map((p) => ({ name: p.name, kind: slotKind({ kind: p.kind ?? "number", type: "any" }), optional: p.default !== undefined, default: p.default }));
  const global = names.globals.get(name);
  if (global) return global.inputs.map((i) => ({ name: i.name, kind: slotKind({ kind: i.kind, type: "any" }) }));
  if (INTERACTION_CALLS.includes(name)) return [];
  const macro = name === "option" ? "ListMenuAdd" : MENUS.has(name) ? undefined : names.toMacro.get(name);
  const ref = names.commands.get(macro ?? names.toMacro.get(name) ?? "");
  if (!ref) return null;
  const specs = ref.args.map((a) => ({ name: a.name, kind: slotKind(a) }));
  // (an option's hint line is left out where it has none)
  if (name === "option" && specs.length === 3) specs[1] = { ...specs[1], kind: "message", optional: true, default: NO_HINT } as ArgSpec;
  return specs;
}

/** A variable's number, as the game reads one (ScriptWork_GetWkAddr): 0x4000 to 0x41AE are saved (EVENT_WORK_COUNT
 * of them, include/save/event_work.h), 0x8000 to 0x8061 the script's own (localWork, include/field/field_script.h). */
export const SAVED_VARS = [0x4000, 0x4000 + 431 - 1] as const;
export const SCRIPT_VARS = [0x8000, 0x8000 + 0x62 - 1] as const;

export function isVariable(text: string): boolean {
  const t = text.trim().replace(/^var\((.*)\)$/, "$1").trim();
  if (!/^0x[0-9a-f]+$/i.test(t)) return false;
  const n = parseInt(t, 16);
  return (n >= SAVED_VARS[0] && n <= SAVED_VARS[1]) || (n >= SCRIPT_VARS[0] && n <= SCRIPT_VARS[1]);
}

const NAME = /^[A-Za-z_]\w*$/;
const NUMBER = /^-?(\d+|0x[0-9a-f]+)$/i;

/** Whether a slot's text is filled in right for its kind: a flag's number, a variable's (or a name: an alias, a
 * constant), a message's line within the file's text. Empty is never right. */
export function slotOk(text: string | undefined, kind: SlotKind, lines?: number): boolean {
  const t = (text ?? "").trim();
  if (!t) return false;
  const inner = t.replace(/^var\((.*)\)$/, "$1").trim();
  switch (kind) {
    case "flag": return /^\d+$/.test(t) || NAME.test(t) || isVariable(t);
    // (0 where a command takes no variable)
    case "var": return isVariable(inner) || NAME.test(inner) || inner === "0";
    case "value": case "number": case "actor": return NUMBER.test(inner) || NAME.test(inner) || isVariable(inner) || /^\(.*\)$|[+\-*/|&<>]/.test(t);
    // (or a variable holding the line)
    case "message": return NAME.test(t) || isVariable(inner) || (/^\d+$/.test(t) && (lines === undefined || Number(t) < lines || Number(t) === 65535));
    default: return true;
  }
}

/** A condition's simple forms, which its card shows as fields: a flag's test, or a variable compared. */
export function conditionForm(e: Expr): "flag" | "var" | "text" {
  if (e.k === "cmp" && e.l.k === "flag" && e.r.k === "const" && (e.r.text === "1" || e.r.text === "0") && (e.op === "==" || e.op === "!=")) return "flag";
  if (e.k === "cmp" && e.l.k === "var" && (e.r.k === "const" || e.r.k === "var")) return "var";
  return "text";
}

/** Whether a flag test is for the flag set. */
export const flagIsSet = (e: Expr) => e.k === "cmp" && (e.op === "==") === ((e.r as { text: string }).text === "1");

/** A condition's text parsed, or null where it doesn't. */
export function conditionOf(text: string): Expr | null {
  try { return parseCondition(text); } catch { return null; }
}

export interface Problem { id: string; what: string }

/** Every slot to fill in the doc: an empty or bad one, a missing argument, a Script text that doesn't parse. */
export function problems(doc: Doc, names: Names, lines?: number): Problem[] {
  const out: Problem[] = [];
  const args = (id: string, name: string, given: string[], skip: number[] = []) => {
    const specs = argSpecs(name, names);
    if (!specs) { given.forEach((a, n) => { if (!a.trim()) out.push({ id, what: `argument ${n + 1}` }); }); return; }
    specs.forEach((s, n) => {
      if (skip.includes(n)) return;
      if (n >= given.length) { if (!s.optional && !(name === "option" && n === 1)) out.push({ id, what: s.name }); return; }
      if (!slotOk(given[n], s.kind, lines)) out.push({ id, what: s.name });
    });
    if (given.length > specs.length) out.push({ id, what: `${given.length - specs.length} arguments too many` });
  };
  const cond = (id: string, e: Expr) => {
    const form = conditionForm(e);
    if (form === "flag" && !slotOk((e as { l: { arg: string } }).l.arg, "flag")) out.push({ id, what: "flag" });
    if (form === "var") {
      const c = e as { l: { text: string }; r: { text: string } };
      if (!slotOk(c.l.text, "var")) out.push({ id, what: "variable" });
      if (!slotOk(c.r.text, "value")) out.push({ id, what: "value" });
    }
  };
  const walk = (cards: Card[]) => {
    for (const c of cards) {
      switch (c.t) {
        case "call": args(c.id, c.name, c.args); break;
        case "msgbox": args(c.id, MSG_STYLE.get(c.style)!.command, c.args); break;
        case "run": if (!NAME.test(c.label)) out.push({ id: c.id, what: "script" }); break;
        case "wild":
          if (!slotOk(c.species, "species")) out.push({ id: c.id, what: "species" });
          if (c.level !== LEAD_LEVEL && !slotOk(c.level, "value")) out.push({ id: c.id, what: "level" });
          if (!slotOk(c.flags, "value")) out.push({ id: c.id, what: "flags" });
          break;
        case "move": args(c.id, c.name, c.args, [1]); break;
        case "step": if (!c.name.trim()) out.push({ id: c.id, what: "step" }); break;
        case "assign":
          if (!slotOk(c.target, "var")) out.push({ id: c.id, what: "variable" });
          if (!slotOk(c.value, "value")) out.push({ id: c.id, what: "value" });
          break;
        case "if": case "ifgoto": cond(c.id, c.cond); break;
        case "menu": args(c.id, c.name, c.args); break;
        case "interaction":
          if (!slotOk(c.actor, "actor")) out.push({ id: c.id, what: "actor" });
          if (!slotOk(c.species, "species")) out.push({ id: c.id, what: "species" });
          for (const e of c.entries) if (!slotOk(e.line, "message", lines)) out.push({ id: c.id, what: "entry's line" });
          break;
        case "label": if (!NAME.test(c.name)) out.push({ id: c.id, what: "label" }); break;
        case "goto": if (!NAME.test(c.target)) out.push({ id: c.id, what: "label" }); break;
        case "text": if (textStatements(c.text) instanceof ParseError) out.push({ id: c.id, what: "script text" }); break;
        case "switch": for (const k of c.cases) if (!k.value.trim()) out.push({ id: c.id, what: "case" }); break;
        default: break;
      }
      for (const l of childLists(c)) walk(l.cards);
    }
  };
  walk(doc.body);
  for (const s of doc.subs) walk(s.body);
  return out;
}

/** A condition as the language prints it (a text field's value). */
export const conditionText = (e: Expr) => printExpr(e);

/** Whether a value's text is a variable (as the language reads one). */
export const readsAsVariable = (text: string) => /^var\(/.test(text.trim()) || isVarText(text.trim());
