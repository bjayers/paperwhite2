// The flags' and the variables' uses, at once (docs/paperwhite2/design/script-blocks.md, round 2): every use in every
// field script (res/field/scripts/*.s), in the zones' events (an NPC's flag, a trigger's variable) and in the hack's
// own code (src/paperwhite2, include/paperwhite2, by the constants' names), indexed in memory once and kept up to date
// by the files' times (checked at most every second and a half when asked, so a save or a pull shows on the next
// question). The script cards ask it for each flag's and variable's count and a use's list; the Flag and Var
// Reference (usage.ts) stays the thorough answer, with the C code's computed uses, the trainers and the regions.
//
// What counts, by the command reference (res/paperwhite2/scripts/commands.json, with VMStackPushFlag, an if's flag,
// which the reference types as a number): a flag argument's flag; a variable argument's variable, and any argument
// that may be a variable (type any) holding a number in the game's ranges (ScriptWork_GetWkAddr: 0x4000 to 0x41AE
// saved, 0x8000 to 0x8061 the script's own). A flag argument that is a variable is that variable's use.

import { readFileSync, readdirSync, statSync } from "node:fs";
import { join } from "node:path";
import { parseS, scriptBlocks } from "../shared/scriptlang/sfile.ts";

export type RefKind = "flag" | "var";

/** One use: where (a file, its script's number in the file's table from 1 and its label, 0 outside any script; the
 * line from 1), the command (its language name) and how (a flag set, cleared or read; a variable written or read). */
export interface RefUse {
  file: string;
  script: number;
  label: string;
  line: number;
  command: string;
  how: "set" | "clear" | "read" | "write" | "event" | "code";
  text: string;
}

/** The counts of every flag and variable used, by number, without one script's uses (the one being edited). */
export interface RefSummary {
  flags: Record<number, number>;
  vars: Record<number, number>;
}

/** What the index needs of the command reference: each macro's arguments' types and kinds, and its language name. */
export interface RefCommand { macro: string; name: string; args: { type?: string; kind?: string }[] }

const SAVED = [0x4000, 0x41ae];
const LOCAL = [0x8000, 0x8061];
export const isVarNumber = (n: number) => (n >= SAVED[0] && n <= SAVED[1]) || (n >= LOCAL[0] && n <= LOCAL[1]);
// The commands that write their first argument (WorkSet and its kin); any other variable is read
const WRITES = /^Work(Set|SetConst|Get|Add|Sub|Mul|Div|Mod|And|Or|Xor)$|^VMStackPop$/;
const FLAG_COMMANDS: Record<string, RefUse["how"]> = { FlagSet: "set", FlagReset: "clear", FlagGet: "read", VMStackPushFlag: "read" };

/** A value's number: hex, decimal, or a constant's (var(...) taken off). */
function valueOf(text: string, constants: ReadonlyMap<string, number>): number | undefined {
  const t = text.trim().replace(/^var\((.*)\)$/, "$1").trim();
  if (/^0x[0-9a-f]+$/i.test(t)) return parseInt(t, 16);
  if (/^\d+$/.test(t)) return Number(t);
  return constants.get(t);
}

interface Found { kind: RefKind; n: number; use: RefUse }

/** The flags' and variables' uses in one script file's text. */
export function scriptFileRefs(file: string, text: string, commands: ReadonlyMap<string, RefCommand>, constants: ReadonlyMap<string, number>): Found[] {
  // (a command with a comment after it is a command all the same)
  const lines = parseS(text.split("\n").map((l) => l.replace(/\s*\/\/.*$/, (c) => (l.trimStart().startsWith("//") ? c : ""))).join("\n"));
  const blocks = scriptBlocks(lines);
  const out: Found[] = [];
  let block = 0;
  lines.forEach((l, i) => {
    if (l.kind !== "cmd") return;
    while (block < blocks.length && blocks[block].end <= i) block++;
    const owner = blocks[block] && blocks[block].start <= i ? blocks[block] : null;
    const ref = commands.get(l.name);
    const flagHow = FLAG_COMMANDS[l.name];
    const where = (how: RefUse["how"]): RefUse => ({
      file, script: owner?.number ?? 0, label: owner?.label ?? "", line: i + 1, command: ref?.name ?? l.name, how, text: l.text.trim(),
    });
    l.args.forEach((arg, n) => {
      const a = ref?.args[n];
      const value = valueOf(arg, constants);
      if (value === undefined) return;
      const isFlag = (n === 0 && flagHow !== undefined) || a?.kind === "flag";
      if (isFlag) {
        // (a flag argument from 0x4000 is a variable holding the flag)
        if (value < 0x4000) out.push({ kind: "flag", n: value, use: where(flagHow ?? "read") });
        else if (isVarNumber(value)) out.push({ kind: "var", n: value, use: where("read") });
        return;
      }
      if (a?.type === "var" || a?.kind === "var" || a?.type === "any" || /^var\(/.test(arg.trim())) {
        if (isVarNumber(value) && (a?.type !== "u16" && a?.type !== "u8")) out.push({ kind: "var", n: value, use: where(n === 0 && WRITES.test(l.name) ? "write" : "read") });
      }
    });
  });
  return out;
}

/** The uses in one zone's events: an NPC's flag (it hides the NPC while set) and a trigger's variable. */
export function eventFileRefs(file: string, text: string, constants: ReadonlyMap<string, number>): Found[] {
  const out: Found[] = [];
  let data: Record<string, unknown>;
  try {
    data = JSON.parse(text);
  } catch {
    return out;
  }
  if (!data || typeof data !== "object" || Array.isArray(data)) return out;
  const number = (v: unknown) => (typeof v === "number" ? v : typeof v === "string" ? valueOf(v, constants) : undefined);
  const use = (what: string): RefUse => ({ file, script: 0, label: "", line: 0, command: what, how: "event", text: what });
  (data.npcs as Record<string, unknown>[] | undefined)?.forEach((npc, i) => {
    const flag = number(npc.flag);
    if (flag) out.push({ kind: "flag", n: flag, use: use(`NPC ${typeof npc.id === "number" ? npc.id : i}'s flag (hidden while set)`) });
  });
  (data.triggers as Record<string, unknown>[] | undefined)?.forEach((t, i) => {
    const v = number(t.var);
    if (v !== undefined && isVarNumber(v)) out.push({ kind: "var", n: v, use: use(`trigger ${i}'s variable`) });
  });
  return out;
}

/** The uses in the hack's C: every EVENT_FLAG_ and EVENT_WORK_ name its code writes (the count and range names aside). */
export function codeFileRefs(file: string, text: string, constants: ReadonlyMap<string, number>): Found[] {
  const out: Found[] = [];
  text.split("\n").forEach((line, i) => {
    for (const m of line.matchAll(/\bEVENT_(FLAG|WORK)_[A-Z0-9_]+\b|\bEVENT_(?:FLAG|WORK)_0x[0-9a-fA-F]+\b/g)) {
      const name = m[0];
      if (/_(COUNT|FIRST|LAST|MAX|MIN|BASE|START|END)$/.test(name) || /^EVENT_FLAG_TEMP/.test(name)) continue;
      const n = constants.get(name);
      if (n === undefined) continue;
      const kind: RefKind = name.startsWith("EVENT_FLAG_") ? "flag" : "var";
      if (kind === "var" && !isVarNumber(n)) continue;
      out.push({ kind, n, use: { file, script: 0, label: "", line: i + 1, command: name, how: "code", text: line.trim() } });
    }
  });
  return out;
}

const SCRIPTS = "res/field/scripts";
const EVENTS = "res/field/events";
const CODE = ["src/paperwhite2", "include/paperwhite2"];

/** The index over the checkout. */
export class RefIndex {
  private files = new Map<string, { stamp: string; found: Found[] }>();
  private flags = new Map<number, RefUse[]>();
  private vars = new Map<number, RefUse[]>();
  private checked = 0;
  private dirty = true;
  private commandsStamp = "";
  private commands = new Map<string, RefCommand>();

  constructor(private root: string, private constants: () => ReadonlyMap<string, number>) {}

  /** The paths the index reads: every script, every zone's events, the hack's code. */
  private paths(): string[] {
    const list = (dir: string, test: (name: string) => boolean): string[] => {
      try {
        return (readdirSync(join(this.root, dir), { recursive: true }) as string[]).filter(test).map((n) => `${dir}/${n.split("\\").join("/")}`);
      } catch {
        return [];
      }
    };
    return [...list(SCRIPTS, (n) => n.endsWith(".s")), ...list(EVENTS, (n) => n.endsWith(".json") && !n.includes("schema")),
      ...CODE.flatMap((d) => list(d, (n) => /\.[ch]$/.test(n)))];
  }

  /** Reads what changed since the last look (every file, the first time). */
  private refresh() {
    const now = Date.now();
    if (now - this.checked < 1500 && this.files.size) return;
    this.checked = now;
    const refPath = join(this.root, "res/paperwhite2/scripts/commands.json");
    const refStamp = stamp(refPath);
    if (refStamp !== this.commandsStamp) {
      this.commandsStamp = refStamp;
      this.commands = new Map();
      try {
        for (const c of JSON.parse(readFileSync(refPath, "utf8")).commands as RefCommand[]) this.commands.set(c.macro, c);
      } catch { /* no reference: every argument a value */ }
      this.files.clear();
    }
    const seen = new Set<string>();
    const constants = this.constants();
    for (const path of this.paths()) {
      seen.add(path);
      const s = stamp(join(this.root, path));
      if (this.files.get(path)?.stamp === s) continue;
      let text: string;
      try {
        text = readFileSync(join(this.root, path), "utf8");
      } catch {
        continue;
      }
      const found = path.startsWith(SCRIPTS) ? scriptFileRefs(path, text, this.commands, constants)
        : path.startsWith(EVENTS) ? eventFileRefs(path, text, constants) : codeFileRefs(path, text, constants);
      this.files.set(path, { stamp: s, found });
      this.dirty = true;
    }
    for (const path of [...this.files.keys()]) if (!seen.has(path)) { this.files.delete(path); this.dirty = true; }
    if (!this.dirty) return;
    this.dirty = false;
    this.flags = new Map();
    this.vars = new Map();
    for (const { found } of this.files.values()) {
      for (const f of found) {
        const map = f.kind === "flag" ? this.flags : this.vars;
        let list = map.get(f.n);
        if (!list) map.set(f.n, (list = []));
        list.push(f.use);
      }
    }
  }

  /** Forgets a file's stamp, so it is read again on the next question (a save from the editor). */
  touched(path: string) {
    this.files.delete(path);
    this.checked = 0;
  }

  /** Every flag's and variable's count, without one script's own uses. */
  summary(exclude?: { file: string; script: number }): RefSummary {
    this.refresh();
    const count = (map: Map<number, RefUse[]>) => {
      const out: Record<number, number> = {};
      for (const [n, uses] of map) {
        const c = exclude ? uses.filter((u) => !(u.file === exclude.file && u.script === exclude.script)).length : uses.length;
        if (c) out[n] = c;
      }
      return out;
    };
    return { flags: count(this.flags), vars: count(this.vars) };
  }

  /** A flag's or a variable's uses. */
  uses(kind: RefKind, n: number): RefUse[] {
    this.refresh();
    return (kind === "flag" ? this.flags : this.vars).get(n) ?? [];
  }
}

function stamp(path: string): string {
  try {
    const s = statSync(path);
    return `${s.mtimeMs}:${s.size}`;
  } catch {
    return "";
  }
}
