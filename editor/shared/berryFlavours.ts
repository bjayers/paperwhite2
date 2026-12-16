// The berry flavour data's rules, shared by the item page's Flavours section and the Pokémon Editor's Berry flavours
// card: the two files (res/paperwhite2/berry_flavours.json and interact/species_flavours.json, whose schemas sit
// beside them), the five flavours and the chart's scale. tools/paperwhite2/berry_flavours.py and interact_data.py
// check the same rules at build time.

import type { JsonMap, JsonValue } from "./json.ts";

export const BERRY_FLAVOURS = "res/paperwhite2/berry_flavours.json";
export const SPECIES_FLAVOURS = "res/paperwhite2/interact/species_flavours.json";

/** The five flavours, in the chart's order (from the top, clockwise). */
export const FLAVOURS = ["spicy", "dry", "sweet", "bitter", "sour"] as const;
export type Flavour = (typeof FLAVOURS)[number];
export const FLAVOUR_NAMES: Record<Flavour, string> = { spicy: "Spicy", dry: "Dry", sweet: "Sweet", bitter: "Bitter", sour: "Sour" };

export const MAX_STRENGTH = 99;
export const MAX_LIKED = 2;

/** The chart's scale: a strength's share of the radius, 20% at 0, 50% at 10, 70% at 20, 85% at 30 and 100% at 40,
 * straight between them and the same for every berry. */
const SCALE: [number, number][] = [[0, 0.2], [10, 0.5], [20, 0.7], [30, 0.85], [40, 1]];

export function radiusShare(strength: number): number {
  const s = Math.max(0, Math.min(strength, 40));
  for (let i = 1; i < SCALE.length; i++) {
    const [x1, y1] = SCALE[i];
    if (s <= x1) {
      const [x0, y0] = SCALE[i - 1];
      return y0 + ((y1 - y0) * (s - x0)) / (x1 - x0);
    }
  }
  return 1;
}

/** The chart's corners for five strengths, as SVG points around a centre: the first flavour at the top, clockwise. */
export function chartPoints(strengths: number[], cx: number, cy: number, radius: number): [number, number][] {
  return strengths.map((s, i) => {
    const angle = -Math.PI / 2 + (i * 2 * Math.PI) / FLAVOURS.length;
    const r = radius * radiusShare(s);
    return [cx + r * Math.cos(angle), cy + r * Math.sin(angle)];
  });
}

/** The item a file's folder names: res/items/oran_berry/data.json is ITEM_ORAN_BERRY. */
export function itemConstant(path: string): string | null {
  const m = /^res\/items\/([a-z0-9_]+)\/data\.json$/.exec(path);
  return m ? `ITEM_${m[1].toUpperCase()}` : null;
}

export const isBerryConstant = (name: string) => /^ITEM_[A-Z0-9_]+_BERRY$/.test(name);

const asMap = (v: JsonValue | undefined | null): JsonMap => (v instanceof Map ? v : new Map());

/** A berry's five strengths in the file (zeros for a berry the file doesn't list). */
export function berryStrengths(data: JsonValue | null, berry: string): number[] {
  const entry = asMap(asMap(asMap(data).get("berries")).get(berry));
  return FLAVOURS.map((f) => Number(entry.get(f) ?? 0));
}

export const clampStrength = (n: number) => Math.max(0, Math.min(MAX_STRENGTH, Math.trunc(n) || 0));

export interface SpeciesFlavours {
  liked: Flavour[];
  disliked: Flavour | null;
  favourite: string | null;
}

export function speciesFlavours(data: JsonValue | null, species: string): SpeciesFlavours {
  const entry = asMap(asMap(asMap(data).get("species")).get(species));
  const liked = (Array.isArray(entry.get("liked")) ? (entry.get("liked") as JsonValue[]) : []).filter((f): f is Flavour => FLAVOURS.includes(f as Flavour));
  const disliked = entry.get("disliked");
  const favourite = entry.get("favourite");
  return {
    liked,
    disliked: FLAVOURS.includes(disliked as Flavour) ? (disliked as Flavour) : null,
    favourite: typeof favourite === "string" ? favourite : null,
  };
}

/** What a species' entry holds, or undefined when it is empty (the entry is then removed). */
export function speciesEntry(v: SpeciesFlavours): JsonMap | undefined {
  if (!v.liked.length && !v.disliked && !v.favourite) return undefined;
  const entry: JsonMap = new Map<string, JsonValue>([["liked", [...v.liked]]]);
  if (v.disliked) entry.set("disliked", v.disliked);
  if (v.favourite) entry.set("favourite", v.favourite);
  return entry;
}

/** The rules the schema can't say, as interact_data.py checks them: at most two liked, no repeats, and the
 * disliked flavour not one of them. Null when the choice is valid. */
export function speciesProblem(v: SpeciesFlavours): string | null {
  if (v.liked.length > MAX_LIKED) return "A species likes at most two flavours.";
  if (new Set(v.liked).size !== v.liked.length) return "A flavour is liked twice.";
  if (v.disliked && v.liked.includes(v.disliked)) return "The disliked flavour is one of the liked.";
  return null;
}

/** The same rules over a whole species_flavours.json text, for the server's save check. */
export function speciesFileProblem(data: JsonValue): string | null {
  for (const [species, entry] of asMap(asMap(data).get("species"))) {
    const found = speciesProblem(speciesFlavours(new Map([["species", new Map([[species, entry]])]]), species));
    if (found) return `${species}: ${found}`;
  }
  return null;
}
