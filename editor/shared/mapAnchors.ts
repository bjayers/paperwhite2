// The C-Gear Map page's anchors (res/paperwhite2/cgear/map_anchors.json): each town map place's pixel on the user's
// map, by its zone, which tools/paperwhite2/cgear_pages.py packs. Read and written in the data tools' layout
// (shared/json.ts), so moving one anchor changes only its line.

import { fileText, parseJson, type JsonMap, type JsonValue } from "./json.ts";

export const ANCHORS_PATH = "res/paperwhite2/cgear/map_anchors.json";
/** The screen an anchor is on: the touch screen, 256 by 192. */
export const MAP_WIDTH = 256;
export const MAP_HEIGHT = 192;

export interface Anchor {
  zone: string;
  x: number;
  y: number;
}

/** The anchors of a file's text, in its order. */
export function readAnchors(text: string): { data: JsonMap; anchors: Anchor[] } {
  const data = parseJson(text);
  if (!(data instanceof Map) || !(data.get("anchors") instanceof Map)) throw new Error("map_anchors.json has no anchors object");
  const anchors: Anchor[] = [];
  for (const [zone, value] of data.get("anchors") as JsonMap) {
    if (!Array.isArray(value) || typeof value[0] !== "number" || typeof value[1] !== "number") {
      throw new Error(`${zone}: an anchor is [x, y]`);
    }
    anchors.push({ zone, x: value[0], y: value[1] });
  }
  return { data, anchors };
}

/** A pixel kept on the screen. */
export function clampAnchor(x: number, y: number): [number, number] {
  return [Math.max(0, Math.min(MAP_WIDTH - 1, Math.round(x))), Math.max(0, Math.min(MAP_HEIGHT - 1, Math.round(y)))];
}

/** The file's text with the anchors given (the others as they were, in the file's order; a new zone at the end). */
export function anchorsText(data: JsonMap, anchors: Anchor[]): string {
  const old = data.get("anchors") as JsonMap;
  const next: JsonMap = new Map();
  const byZone = new Map(anchors.map((a) => [a.zone, a]));
  for (const zone of old.keys()) {
    const a = byZone.get(zone);
    if (a) next.set(zone, clampAnchor(a.x, a.y) as JsonValue[]);
  }
  for (const a of anchors) if (!next.has(a.zone)) next.set(a.zone, clampAnchor(a.x, a.y) as JsonValue[]);
  const out: JsonMap = new Map(data);
  out.set("anchors", next);
  return fileText(out);
}

/** A zone constant as a place's name: ZONE_ACCUMULA_TOWN is "Accumula Town", ZONE_PWT "PWT". */
export function placeName(zone: string): string {
  const words = zone.replace(/^ZONE_/, "").split("_");
  if (words.length === 1 && words[0].length <= 3) return words[0];
  return words.map((w) => (w === "NS" ? "N's" : w === "P2" ? "P2" : w[0] + w.slice(1).toLowerCase())).join(" ");
}
