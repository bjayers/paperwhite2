// The Roamers page's model: the roaming legendaries (res/paperwhite2/roamers/roamers.json) and their route graph
// (routes.json), both packed by tools/paperwhite2/roamers.py, and the roamers' icons on the C-Gear's Map page: each
// roamer's "icon" in roamers.json names a cell of res/paperwhite2/cgear/map_roamers.png and the palette index whose
// colour the shape's index 1 takes, as tools/paperwhite2/cgear_pages.py's roamer_layout() and analyse_sprites() read
// them. Pure functions, so tests run them without the page.

import type { Rgb } from "../palettes/pal.ts";
import type { IndexedImage } from "../palettes/png.ts";

export const ROAMERS_PATH = "res/paperwhite2/roamers/roamers.json";
export const ROUTES_PATH = "res/paperwhite2/roamers/routes.json";
export const SHEET_PATH = "res/paperwhite2/cgear/map_roamers.png";

/** The index each roamer's shape is drawn in, which takes its colour (cgear_pages.py's ROAMER_SILHOUETTE). */
export const SILHOUETTE = 1;
/** The palette indices kept for the roamers' colours (ROAMER_COLOURS). */
export const COLOURS = [2, 3, 4, 5, 6, 7];
/** The cell sizes a sheet may have (ROAMER_CELL_SIZES), and the most cells (ROAMER_CELLS_MAX). */
const CELL_SIZES = [16, 8];
const CELLS_MAX = 9;
/** The user's old roamers.png, and its second row of the trios' 8 by 8 shapes (ROAMER_OLD_SIZE, ROAMER_TRIO_ROW). */
const OLD_SIZE: [number, number] = [64, 32];
const TRIO_ROW = { top: 16, size: 8, count: 3 };

export interface RoamerIcon { cell: number; colour: number }

/** A roamer as the page lists it. */
export interface RoamerInfo {
  name: string;
  species: string;
  group: string;
  icon: RoamerIcon | null;
}

/** The header's name of a roamer or a group: ROAMER_<NAME>, ROAMER_GROUP_<NAME>. */
export const roamerConstant = (name: string) => `ROAMER_${name.toUpperCase()}`;
export const groupConstant = (name: string) => `ROAMER_GROUP_${name.toUpperCase()}`;

/** A name as roamers.schema.json allows it: lower case, digits and underscores, starting with a letter. */
export const NAME_PATTERN = /^[a-z][a-z0-9_]*$/;
export const cleanName = (text: string) => text.toLowerCase().replace(/[^a-z0-9_]/g, "_");

/** A rectangle of the sheet: where a cell is. */
export interface CellRect { left: number; top: number; size: number }

/** How map_roamers.png is laid out: its cells' size, where its row is, how many cells, and whether the cells are the
 * old sheet's silhouettes, which go by group rather than by each roamer's icon cell. Null for a size the build
 * refuses. */
export interface SheetLayout {
  size: number;
  top: number;
  cells: number;
  /** The old 64 by 32 sheet without the trios' row: each roamer shows its group's 16 by 16 silhouette. */
  byGroup: boolean;
  kind: string;
}

function hasTrioRow(image: IndexedImage): boolean {
  if (image.width !== OLD_SIZE[0] || image.height !== OLD_SIZE[1]) return false;
  const { top, size, count } = TRIO_ROW;
  for (let y = top; y < top + size; y++)
    for (let x = 0; x < size * count; x++) if (image.pixels[y * image.width + x] % 16) return true;
  return false;
}

export function sheetLayout(image: IndexedImage): SheetLayout | null {
  const { width, height } = image;
  if (width === OLD_SIZE[0] && height === OLD_SIZE[1]) {
    return hasTrioRow(image)
      ? { size: TRIO_ROW.size, top: TRIO_ROW.top, cells: TRIO_ROW.count, byGroup: false, kind: "the old sheet's second row: the trios' 8 by 8 shapes" }
      : { size: 16, top: 0, cells: 3, byGroup: true, kind: "the old sheet's three 16 by 16 silhouettes, one a group" };
  }
  if (!CELL_SIZES.includes(height) || width % height || width / height > CELLS_MAX) return null;
  return { size: height, top: 0, cells: width / height, byGroup: false, kind: `${width / height} cells of ${height} by ${height}` };
}

export function cellRect(layout: SheetLayout, cell: number): CellRect {
  return { left: cell * layout.size, top: layout.top, size: layout.size };
}

/** The cell a roamer shows: its icon's, or on the old sheet without the trios' row its group's. */
export function roamerCell(layout: SheetLayout, icon: RoamerIcon | null, groupIndex: number): number | null {
  if (layout.byGroup) return groupIndex;
  return icon ? icon.cell : null;
}

/** A roamer's palette: the sheet's, with its colour in index 1 (analyse_sprites()). */
export function roamerPalette(colors: Rgb[], colour: number): Rgb[] {
  const palette = Array.from({ length: 16 }, (_, i) => colors[i] ?? [0, 0, 0] as Rgb);
  palette[SILHOUETTE] = palette[colour] ?? [0, 0, 0];
  return palette;
}

/** A cell's pixels as RGBA in a palette, index 0 clear. */
export function cellRgba(image: IndexedImage, rect: CellRect, palette: Rgb[]): Uint8ClampedArray {
  const out = new Uint8ClampedArray(rect.size * rect.size * 4);
  for (let y = 0; y < rect.size; y++) {
    for (let x = 0; x < rect.size; x++) {
      const sx = rect.left + x, sy = rect.top + y;
      if (sx >= image.width || sy >= image.height) continue;
      const index = image.pixels[sy * image.width + sx] % 16;
      if (!index) continue;
      const [r, g, b] = palette[index];
      out.set([r, g, b, 255], (y * rect.size + x) * 4);
    }
  }
  return out;
}

/** The problems the build would find with the icons, in words (cgear_pages.py's roamer_layout()). */
export function iconProblems(layout: SheetLayout | null, roamers: RoamerInfo[]): string[] {
  const problems: string[] = [];
  const missing = roamers.filter((r) => !r.icon).map((r) => r.name);
  if (missing.length) problems.push(`${missing.join(", ")} ${missing.length > 1 ? "have" : "has"} no icon.`);
  if (!layout) {
    problems.push("map_roamers.png isn't a size the build takes: 8 or 16 high, a cell a square, at most 9 cells, or the old 64 by 32.");
    return problems;
  }
  if (layout.byGroup) return problems;
  const beyond = roamers.filter((r) => r.icon && r.icon.cell >= layout.cells);
  for (const r of beyond) problems.push(`${r.name}'s cell ${r.icon!.cell} isn't in the sheet, which has ${layout.cells} cells.`);
  return problems;
}

/** The roamers that share a colour index with another, by index. */
export function sharedColours(roamers: RoamerInfo[]): Map<number, string[]> {
  const by = new Map<number, string[]>();
  for (const r of roamers) if (r.icon) by.set(r.icon.colour, [...(by.get(r.icon.colour) ?? []), r.name]);
  return by;
}

// ---- The route graph --------------------------------------------------------------------------------------------

export interface RouteEntry { place: string; links: string[]; note?: string }

/** Each route's links both ways (routes.json lists a link on one side only), by place. */
export function linksBothWays(routes: RouteEntry[]): Map<string, Set<string>> {
  const links = new Map<string, Set<string>>(routes.map((r) => [r.place, new Set<string>()]));
  for (const r of routes) {
    for (const l of r.links) {
      links.get(r.place)?.add(l);
      links.get(l)?.add(r.place);
    }
  }
  return links;
}

/** The problems roamers.py would find in the graph's own data: a place twice, a link to a place that isn't a route, a
 * link to itself, routes that can't be reached from the first. (Whether each place is a town map route with outdoor
 * zones is checked by the build on Save.) */
export function graphProblems(routes: RouteEntry[]): string[] {
  const problems: string[] = [];
  const places = new Set<string>();
  for (const r of routes) {
    if (places.has(r.place)) problems.push(`${r.place} is listed twice.`);
    places.add(r.place);
  }
  for (const r of routes) {
    for (const l of r.links) {
      if (l === r.place) problems.push(`${r.place} links to itself.`);
      else if (!places.has(l)) problems.push(`${r.place} links to ${l}, which isn't one of the routes.`);
    }
  }
  if (!routes.length) return problems;
  const links = linksBothWays(routes);
  const reached = new Set([routes[0].place]);
  const pending = [routes[0].place];
  while (pending.length) {
    for (const l of links.get(pending.pop()!) ?? []) if (!reached.has(l)) { reached.add(l); pending.push(l); }
  }
  const lost = routes.map((r) => r.place).filter((p) => !reached.has(p));
  if (lost.length) problems.push(`${lost.join(", ")} can't be reached from ${routes[0].place}.`);
  return problems;
}

/** routes.json's routes with a place gone: its entry and every link to it. */
export function withoutRoute(routes: RouteEntry[], place: string): RouteEntry[] {
  return routes.filter((r) => r.place !== place).map((r) => ({ ...r, links: r.links.filter((l) => l !== place) }));
}

/** Whether two routes are linked (either side), and the routes with that link set or cleared. A new link goes on the
 * first route's side. */
export function setLink(routes: RouteEntry[], a: string, b: string, on: boolean): RouteEntry[] {
  return routes.map((r) => {
    if (r.place !== a && r.place !== b) return r;
    const other = r.place === a ? b : a;
    const has = r.links.includes(other);
    if (on) return r.place === a && !has && !linked(routes, a, b) ? { ...r, links: [...r.links, other] } : r;
    return has ? { ...r, links: r.links.filter((l) => l !== other) } : r;
  });
}

export const linked = (routes: RouteEntry[], a: string, b: string) =>
  routes.some((r) => (r.place === a && r.links.includes(b)) || (r.place === b && r.links.includes(a)));

// ---- The gates' boards' hints -------------------------------------------------------------------------------------

/** A hint's route token: the roamer's route's name on the board (roamers.py's ROUTE_TOKEN). */
export const ROUTE_TOKEN = "{route}";

/** A hint cut at its route tokens, for the page's chips: text, then a route, then text... */
export type HintPart = { kind: "text"; text: string } | { kind: "route" };

export function hintParts(text: string): HintPart[] {
  const parts: HintPart[] = [];
  text.split(ROUTE_TOKEN).forEach((piece, i) => {
    if (i > 0) parts.push({ kind: "route" });
    if (piece) parts.push({ kind: "text", text: piece });
  });
  return parts;
}

/** A hint's most characters, from its schema's pattern (^[^\n]{1,N}$), 100 if it has none. */
export function hintLengthMax(pattern: string | undefined): number {
  const match = pattern?.match(/\{1,(\d+)\}/);
  return match ? Number(match[1]) : 100;
}

/** A control code of the text files: {TTTT} or {TTTT:a,b} (roamers.py's CONTROL_CODE). */
const CONTROL_CODE = /^\{[0-9a-fA-F]{4}(:[0-9]+(,[0-9]+)*)?\}$/;

/** What roamers.py's hint_line() refuses in a hint: a line break, or braces that are neither {route} nor a control
 * code. Empty when the build takes it. */
export function hintProblems(text: string): string[] {
  const problems: string[] = [];
  if (text.includes("\n")) problems.push("A hint is one line (the board scrolls it), without line breaks.");
  for (const part of text.match(/\\.|\{[^}]*\}|[{}]/g) ?? []) {
    if (part !== ROUTE_TOKEN && !part.startsWith("\\") && !CONTROL_CODE.test(part))
      problems.push(`${part} is neither ${ROUTE_TOKEN} nor a control code ({TTTT:a,b}).`);
  }
  return problems;
}
