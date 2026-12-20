// The flags' and variables' uses for the script cards (docs/paperwhite2/design/script-blocks.md, round 2): the
// server's index (server/refs.ts) of every other script's, event's and hack code's use, asked once a script and again
// after a save, and the script on screen counted from its cards, so a use typed shows at once and the script never
// counts itself twice. "New flag" and "new variable" take the first free one in the ranges kept for the hack's own.

import { useEffect, useState } from "react";
import { api } from "../../api.ts";
import type { RefKind, RefSummary, RefUse } from "../../../server/refs.ts";
import { refKey } from "./slots.ts";

export type { RefKind, RefSummary, RefUse };

/** Where a new flag goes: saved flags nothing in the original game uses, after the hack's own (Keldeo 0x41b, the Exp.
 * Share and its neighbours 0x92f-0x938, the debug toggles 0xbd9-0xbde); tools/paperwhite2/flag_usage.py found them
 * unused, and none is cleared by a map change or a new day (2026-12-20). */
export const NEW_FLAG_RANGES: [number, number][] = [[0x939, 0x95f], [0x41c, 0x44b], [0xbdf, 0xbf7], [0xa01, 0xa4f], [0xa80, 0xa9f]];
/** Where a new variable goes: saved variables nothing in the original game uses (var_usage.py, 2026-12-20); never the
 * map-local ones or the script's own 0x8000s. */
export const NEW_VAR_RANGES: [number, number][] = [[0x405b, 0x406f], [0x4156, 0x415f], [0x4197, 0x419e], [0x41a0, 0x41ae]];

/** The first free flag or variable of the ranges: used nowhere (the index), not in the script on screen, not noted (a
 * note is a claim), not taken already (by an earlier placeholder of the same drop). Null when the ranges are full. */
export function nextFree(kind: RefKind, summary: RefSummary, local: ReadonlyMap<string, number>, noted: Record<string, string>, taken: ReadonlySet<number> = new Set()): number | null {
  const counts = kind === "flag" ? summary.flags : summary.vars;
  for (const [a, b] of kind === "flag" ? NEW_FLAG_RANGES : NEW_VAR_RANGES) {
    for (let n = a; n <= b; n++) {
      const note = kind === "flag" ? String(n) : `0x${n.toString(16).padStart(4, "0")}`;
      if (!counts[n] && !local.get(refKey(kind, n)) && !noted[note] && !taken.has(n)) return n;
    }
  }
  return null;
}

// ---- The server's answers, kept until a save

let version = 0;
const listeners = new Set<() => void>();
const summaries = new Map<string, Promise<RefSummary>>();
const usesOf = new Map<string, Promise<RefUse[]>>();

/** Forgets the answers (after a save), and asks again for those on screen. */
export function refsChanged() {
  version++;
  summaries.clear();
  usesOf.clear();
  for (const l of listeners) l();
}

function useVersion(): number {
  const [v, setV] = useState(version);
  useEffect(() => {
    const l = () => setV(version);
    listeners.add(l);
    return () => { listeners.delete(l); };
  }, []);
  return v;
}

/** Every flag's and variable's count of uses, without the script being edited; null until it comes. */
export function loadSummary(file: string | null, script: number | null): Promise<RefSummary> {
  const key = `${file}:${script}`;
  if (!summaries.has(key)) {
    const p = api.refSummary(file ?? undefined, script ?? undefined);
    p.catch(() => summaries.delete(key));
    summaries.set(key, p);
  }
  return summaries.get(key)!;
}

export function useRefSummary(file: string | null, script: number | null): RefSummary | null {
  const v = useVersion();
  const [got, setGot] = useState<RefSummary | null>(null);
  useEffect(() => {
    let live = true;
    loadSummary(file, script).then((s) => { if (live) setGot(s); }, () => { if (live) setGot(null); });
    return () => { live = false; };
  }, [file, script, v]);
  return got;
}

/** A flag's or variable's uses, without the script being edited's; null until they come. */
export function useRefUses(kind: RefKind, n: number | undefined, exclude: { file: string | null; script: number | null }): RefUse[] | null {
  const v = useVersion();
  const [got, setGot] = useState<{ key: string; uses: RefUse[] } | null>(null);
  const key = `${kind}:${n}`;
  useEffect(() => {
    if (n === undefined) return;
    let live = true;
    if (!usesOf.has(key)) {
      const p = api.refUses(kind, n);
      p.catch(() => usesOf.delete(key));
      usesOf.set(key, p);
    }
    usesOf.get(key)!.then((uses) => { if (live) setGot({ key, uses }); }, () => { if (live) setGot({ key, uses: [] }); });
    return () => { live = false; };
  }, [key, kind, n, v]);
  if (!got || got.key !== key) return null;
  return got.uses.filter((u) => !(u.file === exclude.file && u.script === exclude.script));
}

/** How many places use a flag or a variable: the others (the index's) and the script on screen's. */
export function countOf(summary: RefSummary | null, local: ReadonlyMap<string, number>, kind: RefKind, n: number): { others: number | null; here: number } {
  const here = local.get(refKey(kind, n)) ?? 0;
  if (!summary) return { others: null, here };
  return { others: (kind === "flag" ? summary.flags : summary.vars)[n] ?? 0, here };
}
