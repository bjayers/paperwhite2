// The cards' templates (docs/paperwhite2/design/script-blocks.md, round 2): runs of cards saved with a name in
// res/paperwhite2/scripts/templates.json, shared and committed, dropped into a script from the sidebar's bank. A
// template is the script language's statements, with placeholders that fill in when it's dropped:
//
//   $npc        the NPC whose script it is (as the window was opened: the Overworld Editor's NPC)
//   $species    that NPC's species, where it is a walking Pokémon (its model, OBJ_CODE_POKEMON_<SPECIES>)
//   $gender     that NPC's gender as an interaction's option (male, female), where its sprite is a gendered one
//               (OBJ_CODE_POKEMON_VENUSAUR_FEMALE); left out (with its comma) where it isn't. An interaction whose
//               species is $species takes it too, unless it names a gender already
//   $new_flag   the next free flag (refs.ts's ranges); $new_flag2, $new_flag3... more of them, each its own
//   $new_var    the next free saved variable; $new_var2... the same
//   $text       a text to pick (an empty slot)
//
// A placeholder that can't be filled (no NPC, no room left) leaves its slot empty, red, to fill.

import { useEffect } from "react";
import { documents, useDocuments } from "../../documents.ts";
import { fromPlain, toPlain } from "../../../shared/json.ts";
import { ParseError, parseStatements, printStatements } from "../../../shared/scriptlang/lang.ts";
import type { Names } from "../../../shared/scriptlang/translate.ts";
import { numberOf, type ValueContext } from "../../../shared/scriptlang/values.ts";
import { allLists, childLists, toCards, toStmts, withList, type Card, type Doc } from "./cards.ts";
import { mapSlots } from "./slots.ts";

export const TEMPLATES = "res/paperwhite2/scripts/templates.json";
const TEMPLATES_SCHEMA = "res/paperwhite2/scripts/templates.schema.json";

export interface Template { name: string; description?: string; script: string }

/** The placeholders a template's text holds, each once, in order. */
export function placeholders(script: string): string[] {
  return [...new Set([...script.matchAll(/\$(npc|species|gender|text|new_flag\d*|new_var\d*)\b/g)].map((m) => m[1]))];
}

/** What fills a template's placeholders: the NPC and its species (null where there's none) and the next free flag or
 * variable, given the ones already taken by this drop. */
export interface Fill {
  npc: number | null;
  species: number | null;
  /** Its sprite's gender (an interaction's option), null where it isn't a gendered one. */
  gender?: string | null;
  newFlag(taken: ReadonlySet<number>): number | null;
  newVar(taken: ReadonlySet<number>): number | null;
}

const BLANK = "__template_blank__";
const hex = (n: number) => `0x${n.toString(16).padStart(4, "0")}`;

/** A template's cards, its placeholders filled; a ParseError where its text doesn't read. */
export function fillTemplate(t: Template, fill: Fill): Card[] | ParseError {
  const flags = new Map<string, number | null>();
  const vars = new Map<string, number | null>();
  const takenFlags = new Set<number>();
  const takenVars = new Set<number>();
  // (an interaction for $species takes $gender, unless it names one; $gender goes with its comma where there's none)
  const gendered = t.script.replace(/(interaction\(\s*[^,()]+,\s*\$species\b)([^)]*)\)/g, (all, head: string, rest: string) =>
    (/\b(male|female)\b|\$gender\b/.test(rest) ? all : `${head}${rest}, $gender)`));
  const sexed = fill.gender ? gendered.replace(/\$gender\b/g, fill.gender) : gendered.replace(/\s*,\s*\$gender\b/g, "").replace(/\$gender\b/g, "");
  const text = sexed.replace(/\$(npc|species|text|new_flag\d*|new_var\d*)\b/g, (_, name: string) => {
    if (name === "npc") return fill.npc === null ? BLANK : String(fill.npc);
    if (name === "species") return fill.species === null ? BLANK : String(fill.species);
    if (name === "text") return BLANK;
    if (name.startsWith("new_flag")) {
      if (!flags.has(name)) { const n = fill.newFlag(takenFlags); if (n !== null) takenFlags.add(n); flags.set(name, n); }
      const n = flags.get(name)!;
      return n === null ? BLANK : String(n);
    }
    if (!vars.has(name)) { const n = fill.newVar(takenVars); if (n !== null) takenVars.add(n); vars.set(name, n); }
    const n = vars.get(name)!;
    return n === null ? BLANK : hex(n);
  });
  let cards: Card[];
  try {
    cards = toCards(parseStatements(text));
  } catch (e) {
    if (e instanceof ParseError) return e;
    throw e;
  }
  return JSON.parse(JSON.stringify(cards), (_, v) => (typeof v === "string" && v.includes(BLANK) ? v.split(BLANK).join("") : v)) as Card[];
}

/** Which values of some cards become placeholders when they're saved as a template. */
export interface MakeOptions {
  /** The NPC whose script it is: its number in an NPC's slot becomes $npc. */
  npc?: number | null;
  /** Its species: the number in a species' slot becomes $species. */
  species?: number | null;
  /** Its sprite's gender: an interaction's gender option that is it becomes $gender. */
  gender?: string | null;
  /** Every text's line becomes $text, to pick where it's dropped. */
  texts: boolean;
  /** These flags and variables become new ones ($new_flag, $new_flag2...). */
  flags: ReadonlySet<number>;
  vars: ReadonlySet<number>;
}

/** Cards as a template's text, with the values chosen made placeholders. */
export function templateText(cards: Card[], names: Names, ctx: ValueContext | undefined, o: MakeOptions): string {
  const flagNames = new Map<number, string>();
  const varNames = new Map<number, string>();
  const nameOf = (map: Map<number, string>, base: string, n: number) => {
    if (!map.has(n)) map.set(n, `$${base}${map.size ? map.size + 1 : ""}`);
    return map.get(n)!;
  };
  const replaced = mapSlots(cards, names, (kind, text) => {
    const n = numberOf(text, ctx);
    if (kind === "actor" && o.npc !== null && o.npc !== undefined && n === o.npc) return "$npc";
    if (kind === "species" && o.species !== null && o.species !== undefined && n === o.species) return "$species";
    if (kind === "message" && o.texts && text.trim()) return "$text";
    if (kind === "flag" && n !== undefined && o.flags.has(n)) return nameOf(flagNames, "new_flag", n);
    if (kind === "var" && n !== undefined && o.vars.has(n)) return nameOf(varNames, "new_var", n);
    return undefined;
  });
  const sexed = o.gender ? withGender(replaced, o.gender) : replaced;
  return printStatements(toStmts(sexed));
}

/** Cards with each interaction's gender option that is gender as $gender. */
function withGender(cards: Card[], gender: string): Card[] {
  return cards.map((c) => {
    const lists = childLists(c);
    let out = c;
    for (const l of lists) out = withList(out, l.key, withGender(l.cards, gender));
    return out.t === "interaction" ? { ...out, options: out.options.map((x) => (x === gender ? "$gender" : x)) } : out;
  });
}

/** The cards chosen, in page order, each once (a block chosen with cards inside it takes them along). */
export function chosenCards(doc: Doc, ids: ReadonlySet<string>): Card[] {
  const out: Card[] = [];
  const inside = new Set<string>();
  const mark = (c: Card) => { for (const l of childLists(c)) for (const x of l.cards) { inside.add(x.id); mark(x); } };
  for (const l of allLists(doc)) {
    for (const c of l.cards) {
      if (!ids.has(c.id) || inside.has(c.id)) continue;
      out.push(c);
      mark(c);
    }
  }
  return out;
}

/** The templates of the project file, and their changes (saved with the scripts). */
export function useTemplates(): { templates: Template[]; add(t: Template): void; remove(index: number): void } {
  const { docs } = useDocuments();
  useEffect(() => { if (!documents.get(TEMPLATES)) documents.hold(TEMPLATES).catch(() => undefined); }, []);
  const doc = docs.get(TEMPLATES);
  const plain = doc?.data instanceof Map ? (toPlain(doc.data) as { templates?: Template[] }) : null;
  const templates = plain?.templates ?? [];
  const write = (list: Template[]) => {
    if (!plain) documents.create(TEMPLATES, TEMPLATES_SCHEMA, fromPlain({ $schema: "templates.schema.json", templates: list }));
    else documents.edit(TEMPLATES, ["templates"], fromPlain(list));
  };
  return {
    templates,
    add: (t) => write([...templates, t]),
    remove: (index) => write(templates.filter((_, i) => i !== index)),
  };
}

/** The script's closing cards (a card from the bank goes before them). */
export const CLOSING = new Set(["end", "unlock_all", "wait_moment", "return", "release_all"]);
const isClosing = (c: Card) => (c.t === "call" && CLOSING.has(c.name) && !c.args.length) || c.t === "blank";
const isLock = (c: Card) => c.t === "talk" || (c.t === "call" && c.name === "lock_all" && !c.args.length);

/** Several cards (a template) as they go into a script's list at a place: without their Lock where the script locks
 * before that place, and without their closing cards (Unlock, End...) where the script's own follow it. */
export function fitInto(list: Card[], index: number, cards: Card[]): Card[] {
  if (cards.length < 2) return cards;
  let out = cards;
  if (isLock(out[0]) && list.slice(0, index).some(isLock)) {
    out = out.slice(out[0].t === "call" && out[1]?.t === "call" && out[1].name === "face_player" ? 2 : 1);
  }
  if (list.slice(index).some((c) => c.t === "call" && CLOSING.has(c.name))) {
    let end = out.length;
    while (end > 0 && isClosing(out[end - 1])) end--;
    out = out.slice(0, end);
  }
  return out.length ? out : cards;
}
