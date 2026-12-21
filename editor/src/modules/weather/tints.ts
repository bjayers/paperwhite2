// The custom tints' logic (res/paperwhite2/field_tints/tints.json, packed by tools/paperwhite2/field_tints.py), apart
// from the page so it can be tested: the list as the file holds it, the slots a move or a removal gives each tint
// (WEATHER_CUSTOM_TINT_<n> is the nth tint, so references must follow their tint), the references in data files and
// in code, and the colours of the preview as the DS shows them.

import { fromPlain, type JsonPath, type JsonValue } from "../../../shared/json.ts";

export const TINTS = "res/paperwhite2/field_tints/tints.json";
export const TINTS_SCHEMA = "res/paperwhite2/field_tints/tints.schema.json";
export const TINT_PREFIX = "WEATHER_CUSTOM_TINT_";
const TINT_NAME = /^WEATHER_CUSTOM_TINT_(\d+)$/;
/** field_tints.py's defaults for a fog that leaves them out (the rain's). */
export const DEFAULT_FOG_SHIFT = 8;
export const DEFAULT_FOG_OFFSET = 0x7f55;

export type Rgb = [number, number, number];
export interface Tint {
  name: string;
  color: Rgb;
  strength: number;
  style: string;
  fog_shift?: number;
  fog_offset?: number;
}

/** The file's tints as plain values (missing or wrong fields as their zero, so the page shows something to fix). */
export function readTints(data: JsonValue | undefined): Tint[] {
  const list = data instanceof Map ? data.get("tints") : null;
  if (!Array.isArray(list)) return [];
  return list.map((v) => {
    const m = v instanceof Map ? v : new Map<string, JsonValue>();
    const color = m.get("color");
    const rgb = (Array.isArray(color) ? [0, 1, 2].map((i) => Number(color[i] ?? 0)) : [0, 0, 0]) as Rgb;
    const out: Tint = { name: String(m.get("name") ?? ""), color: rgb, strength: Number(m.get("strength") ?? 0), style: String(m.get("style") ?? "flat") };
    if (m.has("fog_shift")) out.fog_shift = Number(m.get("fog_shift"));
    if (m.has("fog_offset")) out.fog_offset = Number(m.get("fog_offset"));
    return out;
  });
}

/** The tints as the file's "tints" value, keys in the schema's order; a flat tint has no fog_shift or fog_offset
 * (field_tints.py refuses them). */
export function tintsValue(tints: Tint[]): JsonValue {
  return fromPlain(tints.map((t) => {
    const out: Record<string, unknown> = { name: t.name, color: [...t.color], strength: t.strength, style: t.style };
    if (t.style === "fog") {
      if (t.fog_shift !== undefined) out.fog_shift = t.fog_shift;
      if (t.fog_offset !== undefined) out.fog_offset = t.fog_offset;
    }
    return out;
  }));
}

/** A tint's weather constant: slot is from 1. */
export const tintWeather = (slot: number) => `${TINT_PREFIX}${slot}`;

/** The slot a weather names, or null. */
export function tintSlot(name: string): number | null {
  const m = TINT_NAME.exec(name);
  return m ? Number(m[1]) : null;
}

/** Each slot's new slot (from 1) after moving the tint at from to to (both from 1): the ones between shift by one. */
export function moveSlots(count: number, from: number, to: number): Map<number, number> {
  const order = Array.from({ length: count }, (_, i) => i + 1);
  const [moved] = order.splice(from - 1, 1);
  order.splice(to - 1, 0, moved);
  return new Map(order.map((old, i) => [old, i + 1]));
}

/** Each slot's new slot after removing the tint at slot at: null for it, one less for those after. */
export function removeSlots(count: number, at: number): Map<number, number | null> {
  return new Map(Array.from({ length: count }, (_, i) => i + 1).map((s) => [s, s === at ? null : s > at ? s - 1 : s]));
}

/** A reference to a tint in a data file: where in the file, and the slot. */
export interface TintRef { at: JsonPath; slot: number; numeric: boolean }

/** The references to custom tints in a JSON value: every string that is a tint's weather constant, and, where
 * numericKey is given (a zone header's "weather", a number), that key's numbers whose value is a tint's (values:
 * WEATHER_CUSTOM_TINT_1's number; the slots follow on). */
export function tintRefs(data: JsonValue, numeric?: { key: string; first: number; count: number }): TintRef[] {
  const out: TintRef[] = [];
  const walk = (v: JsonValue, at: JsonPath) => {
    if (typeof v === "string") {
      const slot = tintSlot(v);
      if (slot !== null) out.push({ at, slot, numeric: false });
    } else if (Array.isArray(v)) {
      v.forEach((x, i) => walk(x, [...at, i]));
    } else if (v instanceof Map) {
      for (const [k, x] of v) {
        if (numeric && k === numeric.key && typeof x === "number" && x >= numeric.first && x < numeric.first + numeric.count)
          out.push({ at: [...at, k], slot: x - numeric.first + 1, numeric: true });
        else walk(x, [...at, k]);
      }
    }
  };
  walk(data, []);
  return out;
}

/** A line of code (or a script) that names a custom tint. */
export interface CodeUse { path: string; line: number; text: string; slots: number[] }

/** The lines of code that name one tint as that tint, from a scan of the sources for the constants: comments, ranges
 * (a comparison, or the first and last slot in one expression, as "the custom tints") and files that name every slot
 * (a group of all of them, or the slots' definitions) aren't uses of a tint, since they don't change with the order. */
export function codeUses(matches: { path: string; line: number; text: string }[], slots = 12): CodeUse[] {
  const named = (text: string) => [...text.replace(/\/\/.*$/, "").matchAll(/\bWEATHER_CUSTOM_TINT_(\d+)\b/g)].map((m) => Number(m[1]));
  const byFile = new Map<string, Set<number>>();
  for (const m of matches) for (const s of named(m.text)) byFile.set(m.path, (byFile.get(m.path) ?? new Set()).add(s));
  return matches.flatMap((m) => {
    const found = [...new Set(named(m.text))];
    if (!found.length || (byFile.get(m.path)?.size ?? 0) >= slots) return [];
    const code = m.text.replace(/\/\/.*$/, "");
    if (/[<>]=?/.test(code.replace(/->/g, "")) || (found.includes(1) && found.includes(slots))) return [];
    return [{ path: m.path, line: m.line, text: m.text.trim(), slots: found }];
  });
}

/** A colour as the DS shows it: each axis rounded to 5 bits (field_tints.py's round(v * 31 / 255)) and read back as
 * res/'s palettes write it. */
export function dsColour(c: Rgb): Rgb {
  return c.map((v) => Math.floor((Math.round((v * 31) / 255) * 255) / 31)) as Rgb;
}

export const hex = (c: Rgb) => `#${c.map((v) => Math.max(0, Math.min(255, Math.round(v))).toString(16).padStart(2, "0")).join("")}`;
export function fromHex(text: string): Rgb | null {
  const m = /^#?([0-9a-f]{2})([0-9a-f]{2})([0-9a-f]{2})$/i.exec(text.trim());
  return m ? [parseInt(m[1], 16), parseInt(m[2], 16), parseInt(m[3], 16)] : null;
}

/** A scene's colour under the tint at a depth (0 the player, 1 the farthest): the tint's colour mixed in by its
 * strength, all depths alike for flat; for fog about half of it at the player, rising to the whole far off (the
 * schema's description of the defaults). An approximation for the preview, not the hardware's table. */
export function tinted(scene: Rgb, tint: Tint, depth: number): Rgb {
  const strength = Math.max(0, Math.min(100, tint.strength)) / 100;
  const amount = tint.style === "fog" ? strength * (0.5 + 0.5 * Math.max(0, Math.min(1, depth))) : strength;
  const colour = dsColour(tint.color);
  return scene.map((v, i) => v + (colour[i] - v) * amount) as Rgb;
}
