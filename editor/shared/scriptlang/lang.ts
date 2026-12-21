// The script language's syntax (docs/paperwhite2/design/script-language.md): a script's statements and conditions as
// a tree, printed as text and parsed back.
//
//   script 2 {
//       actors_pause_all();
//       if (flag(EVENT_FLAG_0x01ec) == 1) {
//           se_play(SEQ_SE_MESSAGE);
//       } else if (var(0x8000) >= 2 && flag(513) == 0) {
//           goto L_0177;
//       }
//   L_0177:
//       asm {
//           .byte 0x00
//       }
//   }
//
// A command is its name and its arguments as written; a condition is built from flag(F), variables (var(X), printed
// so; a hex number from 0x4000 or an EVENT_WORK_ name alone reads as one too), values (anything else, or const(X)),
// the comparisons, + - * /, !, && and ||. A flag alone, or after !, is its test: flag(F) is flag(F) == 1, and prints
// so. asm { } keeps lines of the .s as they are.
//
// After the script, its routines: sub NAME { ... }, a label its scripts call (NAME();) and return from. An alias
// names a variable or a flag for the whole file: alias hiker_talks = var(0x4060); then hiker_talks == 1,
// hiker_talks += 1; and set_var(hiker_talks, 2).
//
// A menu is its setup, its options and its show: menu(x, y, first, can_cancel, var(R)) { option(line, value); }
// (option(line, hint_line, value) with a hint; other statements may sit between the options). A switch is an if and
// its else ifs on one variable's values: switch (var(R)) { case 0 { ... } case 1 { ... } else { ... } }, no case
// running on into the next.
//
// A Pokémon interaction (docs/paperwhite2/design/script-blocks.md) is the interaction menu for an actor and a species,
// with its options, its Interact list's entries and what Feed, Battle and B do, each the standard one where it's left
// out: interaction(8, 504, stay) { entry(46) { pet(); } on feed { ... } on battle { ... } on run { ... } }. Inside it,
// feed(), pet(), battle(), run_off() and talk() run the standard behaviours, and leave; ends the interaction. Its
// options after the menu's say how the Pokémon joins when pet() asks it along (first_ability, second_ability or
// hidden_ability, else either at random; male or female, else by the species' ratio), and no_dex leaves its species
// unmarked in the Pokédex (an interaction marks it seen when it opens). Feed and each entry are used once for each
// meeting (the Pokémon's memory, until the area changes), then greyed: repeat_feed lets Feed be used again, and
// entry(46, repeat) { ... } an entry (an interaction written before 2026-12-21 reads as once, the new usual).
//
// A wild battle is a battle with a species at a level and what follows each way it can end, a loss blacking out by
// itself: wild(504, four_fifths_lead) { on won { ... } on caught { ... } on ran { ... } }, the flags after the level
// where they aren't 1, a section left out where nothing follows that way.
//
// A trainer battle is the game's scripted battle and what follows it: trainer(TRAINER_X) { on won { ... } }, a loss
// blacking out by itself; with flags that let the player lose (trainer(TRAINER_X, 0, 1)), on lost { ... } too. A gift
// is an item or a Pokémon given as the game gives them, with what happens where there's no room:
// item_gift(ITEM_POTION, 1); or item_gift(ITEM_POTION, 1) { on no_room { ... } }, and pokemon_gift(species, level,
// form, shiny, item, ball, ability, gender) the same, the arguments after the level where they aren't the usual.

export type CmpOp = "<" | "==" | ">" | "<=" | ">=" | "!=";
export type Expr =
  | { k: "flag"; arg: string }
  | { k: "var"; text: string }
  | { k: "const"; text: string }
  | { k: "cmp"; op: CmpOp; l: Expr; r: Expr }
  | { k: "arith"; op: "+" | "-" | "*" | "/"; l: Expr; r: Expr }
  | { k: "and" | "or"; l: Expr; r: Expr }
  | { k: "not"; e: Expr };

export type AssignOp = "=" | "+=" | "-=" | "*=" | "/=" | "%=";

export type Stmt =
  | { k: "call"; name: string; args: string[] }
  // A variable set, added to and the rest: var(target) op value
  | { k: "assign"; target: string; op: AssignOp; value: string }
  | { k: "label"; name: string }
  | { k: "goto"; target: string }
  | { k: "ifgoto"; cond: Expr; target: string }
  | { k: "if"; cond: Expr; then: Stmt[]; else?: Stmt[] }
  | { k: "raw"; lines: string[] }
  // A movement named for the commands that run it: movement NAME = [walk_up(2), face_left];
  | { k: "movement"; name: string; steps: string[] }
  // A name for a variable or a flag, for the file: alias NAME = var(0x4060); (its value as written)
  | { k: "alias"; name: string; value: string }
  // A menu: its setup command's name and arguments, then what's between it and its show (its options)
  | { k: "menu"; name: string; args: string[]; body: Stmt[] }
  // An if and its else ifs, each comparing one variable with a value
  | { k: "switch"; on: Expr; cases: { value: string; body: Stmt[] }[]; else?: Stmt[] }
  // A Pokémon interaction: the menu for an actor and a species, its options (INTERACTION_OPTIONS), its Interact list's
  // entries (a message's line and what choosing it does), and what Feed, Battle and B do (the standard where absent)
  | { k: "interaction"; actor: string; species: string; options: string[]; entries: { line: string; repeat?: boolean; body: Stmt[] }[];
      feed?: Stmt[]; battle?: Stmt[]; run?: Stmt[] }
  // An interaction's end, from inside it
  | { k: "leave" }
  // A wild battle: the species, its level (a number, a variable or LEAD_LEVEL) and the battle's flags, then what
  // follows when the player won, caught it or ran (WILD_SECTIONS; empty for nothing more)
  | { k: "wild"; species: string; level: string; flags: string; won: Stmt[]; caught: Stmt[]; ran: Stmt[] }
  // A trainer battle: the trainer, a second one (0 for none) and the battle's flags, then what follows a win, and a
  // loss where the flags let the player lose (canLose; else a loss blacks out)
  | { k: "trainer"; trainer: string; partner: string; flags: string; won: Stmt[]; lost: Stmt[] }
  // An item given as the game gives one (global 2805: its fanfare and message, or the bag's full), then what follows
  // where the bag had no room (absent: nothing more)
  | { k: "item_gift"; item: string; count: string; noRoom?: Stmt[] }
  // A Pokémon given (POKEMON_GIFT_ARGS, global 10860: the party, or the PC where it's full; the fanfare and the
  // nickname), then what follows where neither had room
  | { k: "pokemon_gift"; args: string[]; noRoom?: Stmt[] }
  | { k: "comment"; text: string }
  | { k: "blank" };

/** An interaction's menu options: the menu stays up after a choice; where it goes (under, over, or as a talk window over
 * the actor would); Battle or Feed not offered; Feed offered again after a berry (else once a meeting). */
export const INTERACTION_MENU_OPTIONS = ["stay", "below", "above", "like_talk", "no_battle", "no_feed", "repeat_feed"];
/** An entry's word for one that can be chosen again (else once a meeting): entry(line, repeat). */
export const ENTRY_REPEAT = "repeat";
/** The ability the Pokémon joins with where it isn't either at random (global 10858's 0x8017), each option's value. */
export const INTERACTION_ABILITIES: [string, string][] = [["first_ability", "0"], ["second_ability", "1"], ["hidden_ability", "3"]];
/** Its gender where it isn't by the species' ratio (0x8018), each option's value. */
export const INTERACTION_GENDERS: [string, string][] = [["male", "0"], ["female", "1"]];
/** The joining's values where no option names them: either ability at random, the gender by the species' ratio. */
export const JOIN_EITHER_ABILITY = "2";
export const JOIN_RATIO_GENDER = "2";
/** The option for an interaction that doesn't mark its species seen in the Pokédex when it opens (one that does is the
 * usual; one written before 2026-12-20 reads with it). */
export const NO_DEX = "no_dex";
/** An interaction's options, in the order they're written: the menu's, the joining Pokémon's ability and gender, and
 * the Pokédex's. */
export const INTERACTION_OPTIONS = [...INTERACTION_MENU_OPTIONS, ...INTERACTION_ABILITIES.map(([o]) => o), ...INTERACTION_GENDERS.map(([o]) => o), NO_DEX];
/** An interaction's sections after its entries, in their order. */
export const INTERACTION_SECTIONS = ["feed", "battle", "run"] as const;
/** The standard behaviours an interaction's parts can call: feed(), pet(), battle(), run_off(), talk(). */
export const INTERACTION_CALLS = ["feed", "pet", "battle", "run_off", "talk"];

/** A wild battle's sections, in their order: what follows a win (it fainted), a catch, and running (or it fled). */
export const WILD_SECTIONS = ["won", "caught", "ran"] as const;
/** A wild battle's level that is four fifths of the party's lead's, as the hack's global wild battle has it. */
export const LEAD_LEVEL = "four_fifths_lead";
/** A wild battle's flags where they're left out. */
export const WILD_FLAGS = "1";

/** A trainer battle's flags where they're left out (a loss blacks out), and its second trainer's (none). */
export const TRAINER_FLAGS = "0";
export const NO_PARTNER = "0";
/** Whether a trainer battle's flags let the player lose and go on (bit 0: the battle's BTL flag 0x100, the rival's
 * first battle; EventTrainerBattleCall_Create). A variable's can't be told, and blacks out. */
export const trainerCanLose = (flags: string) => {
  const t = flags.trim();
  const n = /^0x[0-9a-f]+$/i.test(t) ? parseInt(t, 16) : /^\d+$/.test(t) ? Number(t) : NaN;
  return Number.isFinite(n) && n < 0x4000 && (n & 1) === 1;
};
/** A Pokémon gift's arguments, in their order, with the usual values of those after the level (as the game's gifts
 * have them: no form, never shiny, no item, a Poké Ball, either ability, either gender). */
export const POKEMON_GIFT_ARGS: { name: string; usual?: string }[] = [
  { name: "species" }, { name: "level" }, { name: "form", usual: "0" }, { name: "shiny", usual: "0" }, { name: "item", usual: "0" },
  { name: "ball", usual: "4" }, { name: "ability", usual: "2" }, { name: "gender", usual: "2" },
];

/** The menus' setup commands' names in the language, as menu statements. */
export const MENUS = new Set(["menu", "menu_top_left", "menu_common"]);
/** A menu option's hint line where it has none. */
export const NO_HINT = "65535";

export interface Script {
  /** Its number in the file's ScriptEntry table. */
  number: number;
  body: Stmt[];
  /** Its routines, after it: sub NAME { ... }. */
  subs?: Sub[];
}

/** A routine: a label the scripts call and return from. */
export interface Sub {
  name: string;
  body: Stmt[];
}

/** Whether a variable or a value's text reads as a variable: a hex number from 0x4000, or a variable's name. */
export function isVarText(text: string): boolean {
  if (/^0x[0-9a-f]+$/i.test(text)) return parseInt(text, 16) >= 0x4000;
  return /^EVENT_WORK_/.test(text);
}

const NEGATE: Record<CmpOp, CmpOp> = { "<": ">=", "==": "!=", ">": "<=", "<=": ">", ">=": "<", "!=": "==" };

/** A condition's negation, pushed into its comparisons (De Morgan for && and ||). */
export function negate(e: Expr): Expr {
  switch (e.k) {
    case "not": return e.e;
    case "cmp": return { ...e, op: NEGATE[e.op] };
    case "and": return { k: "or", l: negate(e.l), r: negate(e.r) };
    case "or": return { k: "and", l: negate(e.l), r: negate(e.r) };
    default: return { k: "not", e };
  }
}

// ---- Printing

const PREC = { or: 1, and: 2, cmp: 3, add: 4, mul: 5, unary: 6, atom: 7 };

function precOf(e: Expr): number {
  switch (e.k) {
    case "or": return PREC.or;
    case "and": return PREC.and;
    case "cmp": return isFlagTest(e) ? PREC.unary : PREC.cmp;
    case "arith": return e.op === "+" || e.op === "-" ? PREC.add : PREC.mul;
    case "not": return PREC.unary;
    default: return PREC.atom;
  }
}

/** A flag compared with 1 or 0, which prints as flag(F) or !flag(F). */
function isFlagTest(e: Expr): boolean {
  return e.k === "cmp" && e.l.k === "flag" && e.r.k === "const" && (e.r.text === "1" || e.r.text === "0") && (e.op === "==" || e.op === "!=");
}

export function printExpr(e: Expr, outer = 0): string {
  const wrap = (s: string) => (precOf(e) < outer ? `(${s})` : s);
  switch (e.k) {
    case "flag": return `flag(${e.arg})`;
    case "var": return `var(${e.text})`;
    case "const": return isVarText(e.text) ? `const(${e.text})` : e.text;
    case "not": return `!${printExpr(e.e, PREC.unary)}`;
    case "cmp":
      if (isFlagTest(e)) return `${printExpr(e.l)} == ${(e.op === "==") === ((e.r as { text: string }).text === "1") ? 1 : 0}`;
      return wrap(`${printExpr(e.l, PREC.add)} ${e.op} ${printExpr(e.r, PREC.add)}`);
    case "arith": {
      const p = precOf(e);
      return wrap(`${printExpr(e.l, p)} ${e.op} ${printExpr(e.r, p + 1)}`);
    }
    case "and": return wrap(`${printExpr(e.l, PREC.and)} && ${printExpr(e.r, PREC.and + 1)}`);
    case "or": return wrap(`${printExpr(e.l, PREC.or)} || ${printExpr(e.r, PREC.or + 1)}`);
  }
}

const INDENT = "    ";

function printStmts(stmts: Stmt[], depth: number, out: string[]) {
  const pad = INDENT.repeat(depth);
  for (const s of stmts) {
    switch (s.k) {
      case "call": {
        // (an option without a hint, without it)
        const args = s.name === "option" && s.args.length === 3 && s.args[1].trim() === NO_HINT ? [s.args[0], s.args[2]] : s.args;
        out.push(`${pad}${s.name}(${args.join(", ")});`);
        break;
      }
      case "menu":
        out.push(`${pad}${s.name}(${s.args.join(", ")}) {`);
        printStmts(s.body, depth + 1, out);
        out.push(`${pad}}`);
        break;
      case "switch":
        out.push(`${pad}switch (${printExpr(s.on)}) {`);
        for (const c of s.cases) {
          out.push(`${pad}${INDENT}case ${c.value} {`);
          printStmts(c.body, depth + 2, out);
          out.push(`${pad}${INDENT}}`);
        }
        if (s.else) {
          out.push(`${pad}${INDENT}else {`);
          printStmts(s.else, depth + 2, out);
          out.push(`${pad}${INDENT}}`);
        }
        out.push(`${pad}}`);
        break;
      // (a variable's alias as itself)
      case "assign": out.push(`${pad}${/^[A-Za-z_]\w*$/.test(s.target) && !isVarText(s.target) ? s.target : `var(${s.target})`} ${s.op} ${s.value};`); break;
      case "alias": out.push(`${pad}alias ${s.name} = ${s.value};`); break;
      // (a label sits one step out, as in C)
      case "label": out.push(`${INDENT.repeat(Math.max(0, depth - 1))}${s.name}:`); break;
      case "goto": out.push(`${pad}goto ${s.target};`); break;
      case "ifgoto": out.push(`${pad}if (${printExpr(s.cond)}) goto ${s.target};`); break;
      case "comment": out.push(`${pad}${s.text}`); break;
      case "blank": out.push(""); break;
      case "movement": out.push(`${pad}movement ${s.name} = [${s.steps.join(", ")}];`); break;
      case "leave": out.push(`${pad}leave;`); break;
      case "interaction": {
        out.push(`${pad}interaction(${[s.actor, s.species, ...s.options].join(", ")}) {`);
        const part = (head: string, body: Stmt[]) => {
          out.push(`${pad}${INDENT}${head} {`);
          printStmts(body, depth + 2, out);
          out.push(`${pad}${INDENT}}`);
        };
        for (const e of s.entries) part(`entry(${e.line}${e.repeat ? `, ${ENTRY_REPEAT}` : ""})`, e.body);
        for (const section of INTERACTION_SECTIONS) { const body = s[section]; if (body) part(`on ${section}`, body); }
        out.push(`${pad}}`);
        break;
      }
      case "wild": {
        out.push(`${pad}wild(${[s.species, s.level, ...(s.flags === WILD_FLAGS ? [] : [s.flags])].join(", ")}) {`);
        for (const section of WILD_SECTIONS) {
          if (!s[section].length) continue;
          out.push(`${pad}${INDENT}on ${section} {`);
          printStmts(s[section], depth + 2, out);
          out.push(`${pad}${INDENT}}`);
        }
        out.push(`${pad}}`);
        break;
      }
      case "trainer": {
        const args = [s.trainer, s.partner, s.flags];
        while (args.length > 1 && args[args.length - 1].trim() === (args.length === 3 ? TRAINER_FLAGS : NO_PARTNER)) args.pop();
        out.push(`${pad}trainer(${args.join(", ")}) {`);
        for (const [name, body] of [["won", s.won], ["lost", s.lost]] as const) {
          if (!body.length) continue;
          out.push(`${pad}${INDENT}on ${name} {`);
          printStmts(body, depth + 2, out);
          out.push(`${pad}${INDENT}}`);
        }
        out.push(`${pad}}`);
        break;
      }
      case "item_gift": case "pokemon_gift": {
        const args = s.k === "item_gift" ? [s.item, s.count] : giftArgs(s.args);
        if (!s.noRoom) { out.push(`${pad}${s.k}(${args.join(", ")});`); break; }
        out.push(`${pad}${s.k}(${args.join(", ")}) {`, `${pad}${INDENT}on no_room {`);
        printStmts(s.noRoom, depth + 2, out);
        out.push(`${pad}${INDENT}}`, `${pad}}`);
        break;
      }
      case "raw":
        out.push(`${pad}asm {`);
        for (const line of s.lines) out.push(line);
        out.push(`${pad}}`);
        break;
      case "if": {
        let node: Stmt = s;
        let head = `${pad}if (${printExpr(s.cond)}) {`;
        for (;;) {
          const n = node as Extract<Stmt, { k: "if" }>;
          out.push(head);
          printStmts(n.then, depth + 1, out);
          // An else that is one if alone prints as else if
          if (n.else?.length === 1 && n.else[0].k === "if") {
            node = n.else[0];
            head = `${pad}} else if (${printExpr((node as Extract<Stmt, { k: "if" }>).cond)}) {`;
            continue;
          }
          if (n.else) {
            out.push(`${pad}} else {`);
            printStmts(n.else, depth + 1, out);
          }
          out.push(`${pad}}`);
          break;
        }
        break;
      }
    }
  }
}

/** A Pokémon gift's arguments as written: those after the level left out where they're the usual, from the end. */
export function giftArgs(args: string[]): string[] {
  const out = [...args];
  while (out.length > 2 && out[out.length - 1].trim() === POKEMON_GIFT_ARGS[out.length - 1].usual) out.pop();
  return out;
}

export function printScript(script: Script): string {
  const out = [`script ${script.number} {`];
  printStmts(script.body, 1, out);
  out.push("}");
  for (const sub of script.subs ?? []) {
    out.push("", `sub ${sub.name} {`);
    printStmts(sub.body, 1, out);
    out.push("}");
  }
  return out.join("\n") + "\n";
}

/** Statements printed as the script's body prints them, from the given depth (the card editor's Script text cards). */
export function printStatements(stmts: Stmt[], depth = 0): string {
  const out: string[] = [];
  printStmts(stmts, depth, out);
  return out.join("\n");
}

// ---- Parsing

export class ParseError extends Error {
  constructor(message: string, readonly line: number, readonly column: number) {
    super(`line ${line}, column ${column}: ${message}`);
  }
}

class Reader {
  pos = 0;
  constructor(readonly text: string) {}

  where(at = this.pos) {
    const before = this.text.slice(0, at);
    const line = before.split("\n").length;
    return { line, column: at - before.lastIndexOf("\n") };
  }

  fail(message: string, at = this.pos): never {
    const { line, column } = this.where(at);
    throw new ParseError(message, line, column);
  }

  /** Skips spaces and newlines (not comments: they're statements); how many newlines it passed. */
  space(): number {
    let lines = 0;
    while (this.pos < this.text.length && /\s/.test(this.text[this.pos])) {
      if (this.text[this.pos] === "\n") lines++;
      this.pos++;
    }
    return lines;
  }

  /** Skips spaces and comments within an expression or a command's head. */
  gap() {
    for (;;) {
      this.space();
      if (this.text.startsWith("//", this.pos)) {
        const end = this.text.indexOf("\n", this.pos);
        this.pos = end < 0 ? this.text.length : end;
      } else return;
    }
  }

  peek(s: string): boolean {
    return this.text.startsWith(s, this.pos);
  }

  eat(s: string): boolean {
    this.gap();
    if (this.peek(s)) { this.pos += s.length; return true; }
    return false;
  }

  expect(s: string) {
    if (!this.eat(s)) this.fail(`expected "${s}"`);
  }

  word(): string | null {
    this.gap();
    const m = /^[A-Za-z_]\w*/.exec(this.text.slice(this.pos));
    if (!m) return null;
    this.pos += m[0].length;
    return m[0];
  }

  /** A keyword, only where it's a whole word. */
  keyword(k: string): boolean {
    this.gap();
    const m = /^[A-Za-z_]\w*/.exec(this.text.slice(this.pos));
    if (m && m[0] === k) { this.pos += k.length; return true; }
    return false;
  }

  /** The text up to the parenthesis that closes one already read, split at its commas outside parentheses. */
  args(): string[] {
    const start = this.pos;
    let depth = 0;
    // (a movement's [list] may run over lines)
    let brackets = 0;
    for (; this.pos < this.text.length; this.pos++) {
      const c = this.text[this.pos];
      if (c === "(") depth++;
      else if (c === "[") brackets++;
      else if (c === "]") brackets--;
      else if (c === ")") {
        if (depth === 0) break;
        depth--;
      } else if (c === "\n" && brackets <= 0) this.fail("a command's arguments end on its line (or within a movement's [ ])");
    }
    if (this.pos >= this.text.length) this.fail("expected \")\"", start);
    const inner = this.text.slice(start, this.pos);
    this.pos++;
    if (!inner.trim()) return [];
    return splitTop(inner);
  }
}

/** Text split at its commas outside parentheses and brackets, each part trimmed. */
export function splitTop(text: string): string[] {
  const out: string[] = [];
  let depth = 0;
  let from = 0;
  for (let i = 0; i < text.length; i++) {
    const c = text[i];
    if (c === "(" || c === "[") depth++;
    else if (c === ")" || c === "]") depth--;
    else if (c === "," && depth === 0) { out.push(text.slice(from, i).trim()); from = i + 1; }
  }
  out.push(text.slice(from).trim());
  return out;
}

const CMP_OPS: CmpOp[] = ["==", "!=", "<=", ">=", "<", ">"];

/** A flag alone where a condition is: its test, flag(F) == 1. */
const asTest = (e: Expr): Expr => (e.k === "flag" ? { k: "cmp", op: "==", l: e, r: { k: "const", text: "1" } } : e);

function parseExpr(r: Reader): Expr {
  return asTest(parseOr(r));
}

function parseOr(r: Reader): Expr {
  let l = parseAnd(r);
  while (r.eat("||")) l = { k: "or", l: asTest(l), r: asTest(parseAnd(r)) };
  return l;
}

function parseAnd(r: Reader): Expr {
  let l = parseCmp(r);
  while (r.eat("&&")) l = { k: "and", l: asTest(l), r: asTest(parseCmp(r)) };
  return l;
}

function parseCmp(r: Reader): Expr {
  const l = parseAdd(r);
  r.gap();
  for (const op of CMP_OPS) {
    if (r.peek(op)) {
      r.pos += op.length;
      return { k: "cmp", op, l, r: parseAdd(r) };
    }
  }
  return l;
}

function parseAdd(r: Reader): Expr {
  let l = parseMul(r);
  for (;;) {
    r.gap();
    const c = r.text[r.pos];
    if ((c === "+" || c === "-") && r.text[r.pos + 1] !== "=") { r.pos++; l = { k: "arith", op: c, l, r: parseMul(r) }; } else return l;
  }
}

function parseMul(r: Reader): Expr {
  let l = parseUnary(r);
  for (;;) {
    r.gap();
    const c = r.text[r.pos];
    if ((c === "*" || c === "/") && r.text[r.pos + 1] !== "/" && r.text[r.pos + 1] !== "=") { r.pos++; l = { k: "arith", op: c, l, r: parseUnary(r) }; } else return l;
  }
}

function parseUnary(r: Reader): Expr {
  r.gap();
  if (r.peek("!") && !r.peek("!=")) {
    r.pos++;
    // (pushed into a comparison: !flag(F) is the flag compared with 1 the other way, as it prints)
    return negate(asTest(parseUnary(r)));
  }
  return parseAtom(r);
}

function parseAtom(r: Reader): Expr {
  r.gap();
  if (r.eat("(")) {
    const e = parseExpr(r);
    r.expect(")");
    return e;
  }
  const start = r.pos;
  const m = /^(0x[0-9A-Fa-f]+|-?\d+|[A-Za-z_]\w*)/.exec(r.text.slice(r.pos));
  if (!m) r.fail("expected a condition");
  r.pos += m[0].length;
  const word = m[0];
  if ((word === "flag" || word === "var" || word === "const") && r.eat("(")) {
    const [arg] = r.args();
    if (!arg) r.fail(`${word}() needs its argument`, start);
    // A flag alone is the flag compared with 1
    if (word === "flag") return { k: "flag", arg };
    return { k: word, text: arg };
  }
  return isVarText(word) ? { k: "var", text: word } : { k: "const", text: word };
}

function parseBlock(r: Reader): Stmt[] {
  r.expect("{");
  const body = parseStmts(r, true);
  r.expect("}");
  return body;
}

function parseStmts(r: Reader, inBlock: boolean): Stmt[] {
  const out: Stmt[] = [];
  for (;;) {
    const lines = r.space();
    // (a blank line stays, as a statement)
    if (lines >= 2) out.push({ k: "blank" });
    if (r.pos >= r.text.length) {
      if (inBlock) r.fail("expected \"}\"");
      return out;
    }
    if (r.peek("}")) return out;
    if (r.peek("//")) {
      const end = r.text.indexOf("\n", r.pos);
      out.push({ k: "comment", text: r.text.slice(r.pos, end < 0 ? r.text.length : end).trimEnd() });
      r.pos = end < 0 ? r.text.length : end;
      continue;
    }
    out.push(parseStmt(r));
  }
}

function parseStmt(r: Reader): Stmt {
  const start = r.pos;
  if (r.keyword("if")) {
    r.expect("(");
    const cond = parseExpr(r);
    r.expect(")");
    if (r.keyword("goto")) {
      const target = r.word() ?? r.fail("expected a label");
      r.expect(";");
      return { k: "ifgoto", cond, target };
    }
    const then = parseBlock(r);
    const save = r.pos;
    if (r.keyword("else")) {
      // (else if: the if is the else's one statement)
      const at = r.pos;
      if (r.keyword("if")) {
        r.pos = at;
        return { k: "if", cond, then, else: [parseStmt(r)] };
      }
      return { k: "if", cond, then, else: parseBlock(r) };
    }
    r.pos = save;
    return { k: "if", cond, then };
  }
  if (r.keyword("goto")) {
    const target = r.word() ?? r.fail("expected a label");
    r.expect(";");
    return { k: "goto", target };
  }
  if (r.keyword("leave")) {
    r.expect(";");
    return { k: "leave" };
  }
  if (r.keyword("interaction")) {
    r.expect("(");
    const args = r.args().map((a) => a.trim());
    if (args.length < 2) r.fail("interaction(actor, species, options...): an actor and a species at least", start);
    const options = args.slice(2);
    for (const o of options) if (!INTERACTION_OPTIONS.includes(o)) r.fail(`interaction: no option ${o} (${INTERACTION_OPTIONS.join(", ")})`, start);
    for (const group of [INTERACTION_ABILITIES, INTERACTION_GENDERS]) {
      const given = options.filter((o) => group.some(([g]) => g === o));
      if (given.length > 1) r.fail(`interaction: ${given.join(" and ")} both`, start);
    }
    r.expect("{");
    const s: Extract<Stmt, { k: "interaction" }> = { k: "interaction", actor: args[0], species: args[1], options, entries: [] };
    for (;;) {
      r.gap();
      if (r.eat("}")) break;
      if (r.keyword("entry")) {
        r.expect("(");
        const line = r.args().map((a) => a.trim());
        if (line.length < 1 || line.length > 2 || (line.length === 2 && line[1] !== ENTRY_REPEAT)) {
          r.fail(`entry(line) or entry(line, ${ENTRY_REPEAT}): the line of the entry's name, and ${ENTRY_REPEAT} for one chosen again and again`);
        }
        s.entries.push({ line: line[0], ...(line.length === 2 ? { repeat: true } : {}), body: parseBlock(r) });
        continue;
      }
      if (r.keyword("on")) {
        const section = r.word();
        if (!section || !(INTERACTION_SECTIONS as readonly string[]).includes(section)) r.fail("expected on feed, on battle or on run");
        if (s[section as "feed"]) r.fail(`on ${section} is there already`);
        s[section as "feed"] = parseBlock(r);
        continue;
      }
      r.fail("expected entry(line) { ... }, on feed { ... }, on battle { ... }, on run { ... } or \"}\"");
    }
    return s;
  }
  if (r.keyword("wild")) {
    r.expect("(");
    const args = r.args().map((a) => a.trim());
    if (args.length < 2 || args.length > 3 || args.some((a) => !a)) r.fail("wild(species, level, flags): a species and a level, and the flags where they aren't 1", start);
    r.expect("{");
    const s: Extract<Stmt, { k: "wild" }> = { k: "wild", species: args[0], level: args[1], flags: args[2] ?? WILD_FLAGS, won: [], caught: [], ran: [] };
    const seen = new Set<string>();
    for (;;) {
      r.gap();
      if (r.eat("}")) break;
      if (!r.keyword("on")) r.fail("expected on won { ... }, on caught { ... }, on ran { ... } or \"}\"");
      const section = r.word();
      if (!section || !(WILD_SECTIONS as readonly string[]).includes(section)) r.fail("expected on won, on caught or on ran");
      if (seen.has(section!)) r.fail(`on ${section} is there already`);
      seen.add(section!);
      s[section as "won"] = parseBlock(r);
    }
    return s;
  }
  if (r.keyword("trainer")) {
    r.expect("(");
    const args = r.args().map((a) => a.trim());
    if (!args.length || args.length > 3 || args.some((a) => !a)) r.fail("trainer(trainer, second, flags): a trainer, and a second one and the flags where they aren't 0", start);
    r.expect("{");
    const s: Extract<Stmt, { k: "trainer" }> = { k: "trainer", trainer: args[0], partner: args[1] ?? NO_PARTNER, flags: args[2] ?? TRAINER_FLAGS, won: [], lost: [] };
    const seen = new Set<string>();
    for (;;) {
      r.gap();
      if (r.eat("}")) break;
      if (!r.keyword("on")) r.fail("expected on won { ... }, on lost { ... } or \"}\"");
      const section = r.word();
      if (section !== "won" && section !== "lost") r.fail("expected on won or on lost");
      if (seen.has(section!)) r.fail(`on ${section} is there already`);
      seen.add(section!);
      s[section as "won"] = parseBlock(r);
    }
    return s;
  }
  for (const gift of ["item_gift", "pokemon_gift"] as const) {
    if (!r.keyword(gift)) continue;
    r.expect("(");
    const args = r.args().map((a) => a.trim());
    if (gift === "item_gift" && (args.length !== 2 || args.some((a) => !a))) r.fail("item_gift(item, count): an item and how many", start);
    if (gift === "pokemon_gift" && (args.length < 2 || args.length > POKEMON_GIFT_ARGS.length || args.some((a) => !a))) {
      r.fail(`pokemon_gift(${POKEMON_GIFT_ARGS.map((a) => a.name).join(", ")}): a species and a level at least`, start);
    }
    let noRoom: Stmt[] | undefined;
    if (!r.eat(";")) {
      r.expect("{");
      for (;;) {
        r.gap();
        if (r.eat("}")) break;
        if (!r.keyword("on") || r.word() !== "no_room") r.fail("expected on no_room { ... } or \"}\"");
        if (noRoom) r.fail("on no_room is there already");
        noRoom = parseBlock(r);
      }
    }
    const s: Stmt = gift === "item_gift" ? { k: "item_gift", item: args[0], count: args[1] }
      : { k: "pokemon_gift", args: POKEMON_GIFT_ARGS.map((a, n) => args[n] ?? a.usual!) };
    if (noRoom) s.noRoom = noRoom;
    return s;
  }
  if (r.keyword("switch")) {
    r.expect("(");
    const on = parseExpr(r);
    r.expect(")");
    r.expect("{");
    const cases: { value: string; body: Stmt[] }[] = [];
    let otherwise: Stmt[] | undefined;
    for (;;) {
      r.gap();
      if (r.eat("}")) break;
      if (otherwise) r.fail("the else is a switch's last part");
      if (r.keyword("else")) { otherwise = parseBlock(r); continue; }
      if (!r.keyword("case")) r.fail("expected case VALUE { ... }, else { ... } or \"}\"");
      r.gap();
      const m = /^(0x[0-9A-Fa-f]+|-?\d+|[A-Za-z_]\w*)/.exec(r.text.slice(r.pos)) ?? r.fail("expected the case's value");
      r.pos += m[0].length;
      cases.push({ value: m[0], body: parseBlock(r) });
    }
    if (!cases.length) r.fail("a switch has a case at least", start);
    return otherwise ? { k: "switch", on, cases, else: otherwise } : { k: "switch", on, cases };
  }
  if (r.keyword("alias")) {
    const name = r.word() ?? r.fail("expected the alias's name");
    r.expect("=");
    const at = r.pos;
    const end = r.text.indexOf(";", at);
    const line = r.text.indexOf("\n", at);
    if (end < 0 || (line >= 0 && line < end)) r.fail("an alias ends with ; on its line");
    const value = r.text.slice(at, end).trim();
    if (!/^(var\(\s*\S+?\s*\)|flag\(\s*\S+?\s*\)|0x[0-9A-Fa-f]+)$/.test(value) || (/^0x/i.test(value) && !isVarText(value))) {
      r.fail("an alias names a variable or a flag: var(0x4060), 0x4060 or flag(510)", at);
    }
    r.pos = end + 1;
    return { k: "alias", name, value };
  }
  // An assignment: var(X), a variable's number or an alias's name, then = += -= *= /= %=, then its value up to the ;
  const assign = /^(?:var\(\s*([^)]+?)\s*\)|(0x[0-9A-Fa-f]+|[A-Za-z_]\w*))\s*(\+=|-=|\*=|\/=|%=|=(?!=))/.exec(r.text.slice(r.pos));
  if (assign && (assign[1] || isVarText(assign[2]) || /^[A-Za-z_]/.test(assign[2]))) {
    r.pos += assign[0].length;
    const end = r.text.indexOf(";", r.pos);
    const line = r.text.indexOf("\n", r.pos);
    if (end < 0 || (line >= 0 && line < end)) r.fail("an assignment ends with ; on its line");
    const value = r.text.slice(r.pos, end).trim();
    if (!value) r.fail("expected a value");
    r.pos = end + 1;
    return { k: "assign", target: assign[1] ?? assign[2], op: assign[3] as AssignOp, value };
  }
  if (r.keyword("movement")) {
    const name = r.word() ?? r.fail("expected the movement's name");
    r.expect("=");
    r.expect("[");
    const open = r.pos;
    const close = r.text.indexOf("]", open);
    if (close < 0) r.fail("expected \"]\" to close the movement", open);
    r.pos = close + 1;
    r.expect(";");
    const steps = splitTop(r.text.slice(open, close).replace(/\/\/[^\n]*/g, "")).filter(Boolean);
    return { k: "movement", name, steps };
  }
  if (r.keyword("asm")) {
    r.gap();
    if (!r.peek("{")) r.fail("expected \"{\"");
    // Its lines as they are, up to a line that is only }
    const lineEnd = r.text.indexOf("\n", r.pos);
    if (lineEnd < 0) r.fail("an asm block's lines start on the next line");
    const lines: string[] = [];
    let at = lineEnd + 1;
    for (;;) {
      if (at >= r.text.length) r.fail("expected \"}\" to close asm", start);
      const next = r.text.indexOf("\n", at);
      const line = r.text.slice(at, next < 0 ? r.text.length : next);
      if (line.trim() === "}") { r.pos = at + line.indexOf("}") + 1; break; }
      lines.push(line);
      at = next < 0 ? r.text.length : next + 1;
    }
    return { k: "raw", lines };
  }
  const name = r.word();
  if (!name) r.fail("expected a statement");
  if (r.eat(":")) return { k: "label", name };
  if (!r.eat("(")) r.fail(`expected "(" after ${name}`);
  const args = r.args();
  if (MENUS.has(name)) {
    r.gap();
    if (r.peek("{")) return { k: "menu", name, args, body: parseBlock(r) };
  }
  r.expect(";");
  // (an option without a hint has none)
  if (name === "option" && args.length === 2) return { k: "call", name, args: [args[0], NO_HINT, args[1]] };
  return { k: "call", name, args };
}

/** Statements' text parsed, as a script's body (the card editor's Script text cards); a ParseError's line counts from
 * the text's first. */
export function parseStatements(text: string): Stmt[] {
  const r = new Reader(text);
  const body = parseStmts(r, false);
  // (a } with nothing to close)
  if (r.pos < text.length) r.fail("a \"}\" closes nothing here");
  return body;
}

/** A condition's text parsed, as an if's. */
export function parseCondition(text: string): Expr {
  const r = new Reader(text);
  const e = parseExpr(r);
  r.gap();
  if (r.pos < text.length) r.fail("expected the condition's end");
  return e;
}

/** A script's text parsed: script N { ... }. */
export function parseScript(text: string): Script {
  const r = new Reader(text);
  r.gap();
  if (!r.keyword("script")) r.fail("expected \"script\"");
  r.gap();
  const m = /^\d+/.exec(text.slice(r.pos)) ?? r.fail("expected the script's number");
  r.pos += m[0].length;
  const body = parseBlock(r);
  const subs: Sub[] = [];
  for (;;) {
    r.gap();
    if (r.pos >= text.length) break;
    if (!r.keyword("sub")) r.fail("expected a sub NAME { ... } after the script's }, or nothing");
    const name = r.word() ?? r.fail("expected the sub's name");
    subs.push({ name, body: parseBlock(r) });
  }
  return subs.length ? { number: Number(m[0]), body, subs } : { number: Number(m[0]), body };
}
