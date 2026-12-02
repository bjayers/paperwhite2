// The C-Gear art imports' file names: which target a dropped PNG is, from its name (C-Gear-Party.png, pocket_marks.png,
// TrainerID.png...) and, where names don't tell, its size. The targets and their hints come from
// tools/paperwhite2/cgear_import.py, so a new target needs no change here.

import type { CGearArtTarget } from "./api.ts";

/** A file name reduced for matching: lowercase, without its folder and extension, "_" and " " as "-". */
export function nameKey(file: string): string {
  return file.split(/[\\/]/).pop()!.replace(/\.[^.]*$/, "").toLowerCase().replace(/[_ ]+/g, "-");
}

/** The target a file is, by its name: the target with the longest hint the name equals, starts with or contains
 * (so "c-gear-party" beats "party", and "dexnav-marks" beats "dexnav"); else, if its size fits only one target, that
 * one; else null. */
export function guessTarget(file: string, targets: CGearArtTarget[], size?: [number, number]): CGearArtTarget | null {
  const key = nameKey(file);
  let best: { target: CGearArtTarget; score: number } | null = null;
  for (const target of targets) {
    for (const hint of target.hints) {
      const h = hint.toLowerCase().replace(/[_ ]+/g, "-");
      const score = key === h ? 3000 + h.length : key.startsWith(h) ? 2000 + h.length : key.includes(h) ? 1000 + h.length : 0;
      if (score > (best?.score ?? 0)) best = { target, score };
    }
  }
  if (best) return best.target;
  if (size) {
    const fits = targets.filter((t) => sizeFits(t, size));
    if (fits.length === 1) return fits[0];
  }
  return null;
}

/** Whether a PNG of this size can be the target. */
export function sizeFits(target: CGearArtTarget, [width, height]: [number, number]): boolean {
  return target.sizes.some(([w, h]) => w === width && h === height);
}

/** The sizes a target takes, as the page says them. */
export function sizesText(target: CGearArtTarget): string {
  return target.sizes.map(([w, h]) => `${w}×${h}`).join(" or ");
}
