// The cards' slots by what they hold, whatever the card (docs/paperwhite2/design/script-blocks.md, round 2): the flags,
// the variables, the NPCs, the texts and the species in a card, read or replaced through one walk. The usage tags
// count a script's flags and variables with it (from the cards on screen, not the saved file), the sidebar shows a
// card's NPCs and flags, a new card takes the NPC whose script it is, and a template is made of cards with some of
// their values made placeholders (templates.ts).

import { INTERACTION_GENDERS, type Expr } from "../../../shared/scriptlang/lang.ts";
import type { Names } from "../../../shared/scriptlang/translate.ts";
import { numberOf, type ValueContext } from "../../../shared/scriptlang/values.ts";
import { INTERACT, defOf } from "./cardLabels.ts";
import { MSG_STYLE, allLists, argSpecs, childLists, isVariable, readsAsVariable, withList, type Card, type Doc, type SlotKind } from "./cards.ts";

/** What a slot holds, as the walk sees it. */
export type HeldKind = "flag" | "var" | "actor" | "message" | "species";

/** A replacement for a slot's text, or undefined to keep it. */
export type SlotFn = (kind: HeldKind, text: string) => string | undefined;

/** A variable's text without its var( ) (var(0x8000) is 0x8000). */
const inner = (text: string) => text.trim().replace(/^var\((.*)\)$/, "$1").trim();
/** A replacement that keeps var( ) round a variable's new text. */
const keepWrap = (old: string, next: string) => (/^var\(/.test(old.trim()) && !/^var\(/.test(next.trim()) ? `var(${next})` : next);

/** One argument through fn, by its slot's kind: a flag (or the variable holding it), a variable, an NPC, a text's
 * line, a species; any other argument that is a variable is one. */
function arg(kind: SlotKind | undefined, text: string | undefined, fn: SlotFn): string | undefined {
  if (text === undefined) return undefined;
  const t = text.trim();
  let held: HeldKind | null = null;
  if (kind === "flag") held = isVariable(t) ? "var" : "flag";
  else if (kind === "var") held = "var";
  else if (kind === "actor" || kind === "message" || kind === "species") held = kind;
  else if (readsAsVariable(t) && isVariable(t)) held = "var";
  if (!held) return undefined;
  const value = held === "var" ? inner(t) : t;
  const next = fn(held, value);
  return next === undefined || next === value ? undefined : held === "var" ? keepWrap(text, next) : next;
}

/** A list of arguments through fn by their kinds; the same array where nothing changed. */
function args(list: string[], kinds: (SlotKind | undefined)[], fn: SlotFn): string[] {
  let out: string[] | null = null;
  list.forEach((a, n) => {
    const next = arg(kinds[n], a, fn);
    if (next !== undefined) (out ??= [...list])[n] = next;
  });
  return out ?? list;
}

/** A condition through fn: its flags and variables. */
function expr(e: Expr, fn: SlotFn): Expr {
  switch (e.k) {
    case "flag": {
      const held = isVariable(e.arg) ? "var" : "flag";
      const next = fn(held, held === "var" ? inner(e.arg) : e.arg.trim());
      return next === undefined ? e : { ...e, arg: next };
    }
    case "var": {
      const next = fn("var", inner(e.text));
      return next === undefined ? e : { ...e, text: next };
    }
    case "const": return e;
    case "not": { const x = expr(e.e, fn); return x === e.e ? e : { ...e, e: x }; }
    default: {
      const l = expr(e.l, fn), r = expr(e.r, fn);
      return l === e.l && r === e.r ? e : { ...e, l, r } as Expr;
    }
  }
}

/** A call's arguments' kinds: the command reference's, the card's own where it knows better, an Interact action's NPC. */
export function callKinds(c: { name: string; args: string[] } & Pick<Card, "t">, names: Names): (SlotKind | undefined)[] {
  const def = defOf(c as Card);
  const specs = argSpecs(c.name, names);
  const kinds: (SlotKind | undefined)[] = c.args.map((_, n) => def?.slots?.[n] ?? specs?.[n]?.kind);
  // (an action's NPC, which may be a variable, is a value to its card)
  if (c.name === INTERACT && def && /NPC \{1\}/.test(def.short)) kinds[1] = isVariable(c.args[1] ?? "") ? "var" : "actor";
  return kinds;
}

/** One card through fn, its own slots only (not its blocks' cards); the same card where nothing changed. */
export function mapOwnSlots(c: Card, names: Names, fn: SlotFn): Card {
  switch (c.t) {
    case "call": { const a = args(c.args, callKinds(c, names), fn); return a === c.args ? c : { ...c, args: a }; }
    case "msgbox": {
      const style = MSG_STYLE.get(c.style)!;
      const kinds: (SlotKind | undefined)[] = [];
      kinds[style.line] = "message";
      if (style.npc !== undefined) kinds[style.npc] = "actor";
      const a = args(c.args, kinds, fn);
      return a === c.args ? c : { ...c, args: a };
    }
    case "move": { const a = args(c.args, ["actor"], fn); return a === c.args ? c : { ...c, args: a }; }
    case "menu": { const a = args(c.args, [], fn); return a === c.args ? c : { ...c, args: a }; }
    case "assign": {
      const target = arg("var", c.target, fn);
      const value = arg(undefined, c.value, fn);
      return target === undefined && value === undefined ? c : { ...c, target: target ?? c.target, value: value ?? c.value };
    }
    case "if": case "ifgoto": {
      const cond = expr(c.cond, fn);
      // (a condition in words: its command's arguments, which hold the variable the condition reads too)
      const probe = c.t === "if" && c.probe ? args(c.probe.args, callKinds({ t: "call", name: c.probe.name, args: c.probe.args }, names), fn) : undefined;
      if (c.t === "if" && c.probe && probe !== c.probe.args) return { ...c, cond, probe: { ...c.probe, args: probe! } };
      return cond === c.cond ? c : { ...c, cond };
    }
    case "item_gift": { const a = args([c.item, c.count], ["item", "value"], fn); return a[0] === c.item && a[1] === c.count ? c : { ...c, item: a[0], count: a[1] }; }
    case "pokemon_gift": { const a = args(c.args, ["species"], fn); return a === c.args ? c : { ...c, args: a }; }
    case "ask": {
      const v = arg("var", c.var, fn);
      let question = c.question;
      if (question) { const q = mapOwnSlots(question, names, fn); if (q !== question) question = q as typeof question; }
      return v === undefined && question === c.question ? c : { ...c, var: v ?? c.var, ...(question ? { question } : {}) };
    }
    case "choice": {
      const a = args(c.args, [undefined, undefined, undefined, undefined, "var"], fn);
      const options = c.options.map((o) => { const line = arg("message", o.line, fn); return line === undefined ? o : { ...o, line }; });
      return a === c.args && options.every((o, i) => o === c.options[i]) ? c : { ...c, args: a, options };
    }
    case "switch": { const on = expr(c.on, fn); return on === c.on ? c : { ...c, on }; }
    case "interaction": {
      const actor = arg(isVariable(c.actor) ? "var" : "actor", c.actor, fn);
      const species = arg("species", c.species, fn);
      const entries = c.entries.map((e) => { const line = arg("message", e.line, fn); return line === undefined ? e : { ...e, line }; });
      const changed = actor !== undefined || species !== undefined || entries.some((e, i) => e !== c.entries[i]);
      return changed ? { ...c, actor: actor ?? c.actor, species: species ?? c.species, entries } : c;
    }
    case "wild": {
      const species = arg("species", c.species, fn);
      const level = arg(undefined, c.level, fn);
      return species === undefined && level === undefined ? c : { ...c, species: species ?? c.species, level: level ?? c.level };
    }
    default: return c;
  }
}

/** Cards through fn, their blocks' cards too. */
export function mapSlots(cards: Card[], names: Names, fn: SlotFn): Card[] {
  let out: Card[] | null = null;
  cards.forEach((c, i) => {
    let next = mapOwnSlots(c, names, fn);
    for (const l of childLists(next)) {
      const inside = mapSlots(l.cards, names, fn);
      if (inside !== l.cards) next = withList(next, l.key, inside);
    }
    if (next !== c) (out ??= [...cards])[i] = next;
  });
  return out ?? cards;
}

/** A doc through fn: its body and its routines'. */
export function mapDocSlots(doc: Doc, names: Names, fn: SlotFn): Doc {
  const body = mapSlots(doc.body, names, fn);
  const subs = doc.subs.map((s) => { const b = mapSlots(s.body, names, fn); return b === s.body ? s : { ...s, body: b }; });
  return body === doc.body && subs.every((s, i) => s === doc.subs[i]) ? doc : { ...doc, body, subs };
}

/** What a card holds itself: each slot's kind and text, in order. */
export function ownSlots(c: Card, names: Names): { kind: HeldKind; text: string }[] {
  const out: { kind: HeldKind; text: string }[] = [];
  mapOwnSlots(c, names, (kind, text) => { out.push({ kind, text }); return undefined; });
  return out;
}

/** A flag's or a variable's key in a count: "flag:987", "var:16547". */
export const refKey = (kind: "flag" | "var", n: number) => `${kind}:${n}`;

/** How many times each flag and variable is used in cards (and their blocks'), by refKey; a value that isn't a number
 * (an alias, a constant the context doesn't know) isn't counted. */
export function countRefs(cards: Card[], names: Names, ctx?: ValueContext): Map<string, number> {
  const out = new Map<string, number>();
  mapSlots(cards, names, (kind, text) => {
    if (kind !== "flag" && kind !== "var") return undefined;
    const n = numberOf(text, ctx);
    if (n !== undefined && (kind === "flag" ? n > 0 && n < 0x4000 : isVariable(`0x${n.toString(16)}`))) out.set(refKey(kind, n), (out.get(refKey(kind, n)) ?? 0) + 1);
    return undefined;
  });
  return out;
}

/** A doc's counts: its body's and its routines'. */
export const countDocRefs = (doc: Doc, names: Names, ctx?: ValueContext) => countRefs([...doc.body, ...doc.subs.flatMap((s) => s.body)], names, ctx);

/** New cards with their empty NPC slots filled with an NPC's number (the NPC whose script it is), and a new
 * interaction's empty species with that NPC's species (a walking Pokémon's), as a template's $species is, and its
 * joining gender with the sprite's where the sprite is a gendered one (npcs.ts's genderOfModel). */
export function fillActor(cards: Card[], names: Names, actor: number | null | undefined, species?: number | null, gender?: string | null): Card[] {
  if (actor === null || actor === undefined) return cards;
  const filled = mapSlots(cards, names, (kind, text) => (kind === "actor" && !text.trim() ? String(actor) : undefined));
  if (species === null || species === undefined) return filled;
  return filled.map((c) => (c.t === "interaction" && !c.species.trim()
    ? { ...c, species: String(species), options: gender && !c.options.some((o) => GENDERS.includes(o)) ? [...c.options, gender] : c.options } : c));
}
const GENDERS = INTERACTION_GENDERS.map(([o]) => o);

/** The species a script gives its NPC, where its model doesn't say (a model without a name, OBJ_CODE_128): its
 * interaction's for that NPC, else the first cry's. */
export function speciesIn(doc: Doc, npc: number, ctx?: ValueContext): number | null {
  let cry: number | null = null;
  for (const l of allLists(doc)) {
    for (const c of l.cards) {
      if (c.t === "interaction" && numberOf(c.actor, ctx) === npc) return numberOf(c.species, ctx) ?? null;
      if (cry === null && c.t === "call" && c.name === "cry" && c.args[0]) cry = numberOf(c.args[0], ctx) ?? null;
    }
  }
  return cry;
}
