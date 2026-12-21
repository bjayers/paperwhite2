// Alternate shiny palettes (docs/paperwhite2/design/shiny-palettes.md): a mirror of tools/paperwhite2/shiny_variants.py's
// pick, which the C and the build follow, kept equal to it by tests/shiny-variants.test.ts, and the editor's plan of a
// battle group's files. A group folder (res/pokemon/<species>, <species>/form_<n>, an Arceus palette-only form's
// arceus/form_<n>) may have, beside normal.pal and shiny.pal, shiny_2.pal to shiny_4.pal and shiny_variants.json
// ({"weights": [shiny.pal's, shiny_2.pal's, ...]}); without the json its shinies all show shiny.pal.

import { fileText, fromPlain } from "./json.ts";

/** At most four shinies a group: shiny.pal and three alternates. */
export const MAX_VARIANTS = 4;
export const VARIANTS_FILE = "shiny_variants.json";
export const VARIANTS_SCHEMA = "res/pokemon/shiny_variants.schema.json";
export const MIN_WEIGHT = 1;
export const MAX_WEIGHT = 255;
// The pick's mixing of the PID's second byte
const MIX_XOR = 0x4a;
const MIX_MULTIPLIER = 157;
const MIX_SHIFT = 2;

/** A variant's palette file: 1 is shiny.pal, k is shiny_<k>.pal. */
export function variantFile(variant: number): string {
  return variant === 1 ? "shiny.pal" : `shiny_${variant}.pal`;
}

/** The PID's second byte mixed, a bijection of the 256 values. */
export function mix(byte: number): number {
  const m = ((byte ^ MIX_XOR) * MIX_MULTIPLIER) & 0xff;
  return m ^ (m >> MIX_SHIFT);
}

/** The limits of the mixed byte between the variants: N - 1 of them, each below 256. */
export function limits(weights: number[]): number[] {
  const total = weights.reduce((a, b) => a + b, 0);
  const result: number[] = [];
  let running = 0;
  for (const weight of weights.slice(0, -1)) {
    running += weight;
    result.push(Math.floor((256 * running) / total));
  }
  return result;
}

/** The variant (1 for shiny.pal, k for shiny_<k>.pal) a shiny individual with this PID shows. */
export function pick(personality: number, groupLimits: number[]): number {
  const m = mix((personality >>> 8) & 0xff);
  return 1 + groupLimits.filter((limit) => limit <= m).length;
}

/** How many of the 256 byte values each variant gets. */
export function shares(groupLimits: number[]): number[] {
  const edges = [0, ...groupLimits, 256];
  return edges.slice(1).map((edge, i) => edge - edges[i]);
}

/** What is wrong with a group's weights as the build checks them (the schema's and read_weights'), or null. */
export function weightsProblem(weights: number[]): string | null {
  if (weights.length < 2 || weights.length > MAX_VARIANTS) return `${weights.length} weights: 2 to ${MAX_VARIANTS}`;
  const bad = weights.findIndex((w) => !Number.isInteger(w) || w < MIN_WEIGHT || w > MAX_WEIGHT);
  if (bad >= 0) return `${variantFile(bad + 1)}'s weight must be a whole number from ${MIN_WEIGHT} to ${MAX_WEIGHT}`;
  const none = shares(limits(weights)).indexOf(0);
  if (none >= 0) return `${variantFile(none + 1)} gets none of the PID byte's 256 values: raise its weight or lower the others`;
  return null;
}

/** The $schema a group folder's shiny_variants.json names: relative to the folder, as the files under res/pokemon do. */
export function schemaRef(folder: string): string {
  const depth = folder.replace(/^res\/pokemon\/?/, "").split("/").filter(Boolean).length;
  return `${"../".repeat(depth)}shiny_variants.schema.json`;
}

/** shiny_variants.json's text as the data tools write it, $schema first. */
export function variantsText(folder: string, weights: number[]): string {
  return fileText(fromPlain({ $schema: schemaRef(folder), weights }));
}

/** The weights a shiny_variants.json holds, or null when it holds none that can be read. */
export function readWeights(text: string): number[] | null {
  try {
    const data = JSON.parse(text) as { weights?: unknown };
    return Array.isArray(data.weights) && data.weights.every((w) => typeof w === "number") ? data.weights as number[] : null;
  } catch {
    return null;
  }
}

/** A group's shinies as the editor holds them: shiny.pal and the alternates (shiny_2.pal on), as palette text or as
 * colours, and the weights (null with no alternates, as without the json). */
export interface VariantFiles<P = string> {
  palettes: P[];
  weights: number[] | null;
}

/** The group with one more alternate, a copy of shiny.pal, weighted 1 (the first gives shiny.pal 1 too). */
export function addAlternate<P>(state: VariantFiles<P>): VariantFiles<P> {
  if (state.palettes.length >= MAX_VARIANTS) return state;
  return { palettes: [...state.palettes, state.palettes[0]], weights: [...(state.weights ?? [1]), 1] };
}

/** The group without one alternate (variant k, 2 or more): the later ones move down a number, with their weights;
 * removing the last leaves no weights. */
export function removeAlternate<P>(state: VariantFiles<P>, variant: number): VariantFiles<P> {
  if (variant < 2 || variant > state.palettes.length) return state;
  const palettes = state.palettes.filter((_, i) => i !== variant - 1);
  const weights = palettes.length > 1 ? (state.weights ?? []).filter((_, i) => i !== variant - 1) : null;
  return { palettes, weights };
}

/** The writes and removals that take a group folder from what is on disk to the state edited: each palette whose text
 * changed, shiny_variants.json when its weights did, the alternates past the new count and, with none left, the json.
 * Writes come first, so a file the json names exists when the json is written. */
export function planSave(folder: string, disk: VariantFiles & { json: string | null }, next: VariantFiles):
  { write: { path: string; text: string }[]; remove: string[] } {
  const write: { path: string; text: string }[] = [];
  const remove: string[] = [];
  next.palettes.forEach((text, i) => {
    if (disk.palettes[i] !== text) write.push({ path: `${folder}/${variantFile(i + 1)}`, text });
  });
  if (next.weights) {
    const text = variantsText(folder, next.weights);
    if (disk.json !== text) write.push({ path: `${folder}/${VARIANTS_FILE}`, text });
  } else if (disk.json !== null) remove.push(`${folder}/${VARIANTS_FILE}`);
  for (let variant = next.palettes.length + 1; variant <= disk.palettes.length; variant++) remove.push(`${folder}/${variantFile(variant)}`);
  return { write, remove };
}
