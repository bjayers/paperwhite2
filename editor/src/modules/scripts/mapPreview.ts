// Where a script's actors stand on the map, for the Move block's map preview (docs/paperwhite2/design/script-blocks.md,
// round 4): the map's NPCs start on their tiles facing their ways (the zone's events), the player in front of the NPC
// whose script it is (or where the user put it); each Move before the one shown walks its actor by its steps, in the
// cards' order on the page (both branches of an If, as they are written), and so do Place NPC cards. A step moves by
// what its movement does (res/paperwhite2/scripts/movements.json's descriptions: "Walks a tile up", "Jumps 2 tiles
// left", "Steps a tile up facing left", "Faces down"); a step whose count is a variable counts once and the walk is
// marked unsure. Pure, so the tests read it.

import type { Names } from "../../../shared/scriptlang/translate.ts";
import { numberOf, type ValueContext } from "../../../shared/scriptlang/values.ts";
import { RUN_MOVEMENT, childLists, newId, type Card, type Doc, type Step } from "./cards.ts";

export type Dir = "up" | "down" | "left" | "right";
/** The directions by the game's numbers (DIR_UP 0, DIR_DOWN 1, DIR_LEFT 2, DIR_RIGHT 3: include/constants/directions.h). */
export const DIR_NUMBERS: Dir[] = ["up", "down", "left", "right"];
/** A tile's step each way: north (up) is -z, as the map's matrix lays its rows. */
export const DIR_STEP: Record<Dir, [number, number]> = { up: [0, -1], down: [0, 1], left: [-1, 0], right: [1, 0] };

/** A direction from an event's DIR_ constant or the game's number, up where it's neither. */
export function dirOf(value: string | number | undefined): Dir {
  if (typeof value === "number") return DIR_NUMBERS[value] ?? "down";
  const m = /^DIR_(UP|DOWN|LEFT|RIGHT)$/.exec(value ?? "");
  return m ? (m[1].toLowerCase() as Dir) : "down";
}

/** What a movement action does to where its actor stands: tiles the way it goes, and the way it faces after. */
export interface StepEffect { tiles: number; way?: Dir; face?: Dir; lock?: boolean; unlock?: boolean }

/** A movement action's effect, read from its description (movements.json), or its name where it has none. */
export function stepEffect(name: string, description = ""): StepEffect {
  if (name === "lock_facing") return { tiles: 0, lock: true };
  if (name === "unlock_facing") return { tiles: 0, unlock: true };
  const d = description || name.replace(/_/g, " ");
  let m = /^Faces (up|down|left|right)\b/.exec(d);
  if (m) return { tiles: 0, face: m[1] as Dir };
  m = /^(?:Walks|Runs|Steps|Hops) a tile (up|down|left|right) facing (up|down|left|right)\b/.exec(d);
  if (m) return { tiles: 1, way: m[1] as Dir, face: m[2] as Dir };
  m = /^(?:Walks|Runs|Steps|Hops) a tile (up|down|left|right)\b/.exec(d);
  if (m) return { tiles: 1, way: m[1] as Dir, face: m[1] as Dir };
  m = /^Jumps (\d+) tiles? (up|down|left|right)\b/.exec(d);
  if (m) return { tiles: Number(m[1]), way: m[2] as Dir, face: m[2] as Dir };
  m = /on the spot facing (up|down|left|right)\b/.exec(d);
  if (m) return { tiles: 0, face: m[1] as Dir };
  return { tiles: 0 };
}

/** Where an actor stands: its tile, its facing, and whether a lock_facing holds its facing. */
export interface Place { x: number; z: number; dir: Dir; locked?: boolean }

/** A Move's walk: where it starts and ends, the tiles it passes (its corners and its end), and whether a count was a
 * variable (counted once). */
export interface Walk { from: Place; to: Place; points: [number, number][]; unsure: boolean }

/** An actor's walk by its steps. */
export function walk(from: Place, steps: Step[], names: Names): Walk {
  let at: Place = { ...from };
  const points: [number, number][] = [[at.x, at.z]];
  let unsure = false;
  for (const s of steps) {
    const effect = stepEffect(s.name, names.movements.get(s.name)?.description);
    const written = (s.count ?? "1").trim();
    let count = /^\d+$/.test(written) ? Number(written) : /^0x[0-9a-f]+$/i.test(written) ? parseInt(written, 16) : NaN;
    if (!Number.isFinite(count)) { count = 1; unsure = true; }
    for (let i = 0; i < count; i++) {
      if (effect.lock) at = { ...at, locked: true };
      if (effect.unlock) at = { ...at, locked: false };
      if (effect.way && effect.tiles) {
        const [dx, dz] = DIR_STEP[effect.way];
        at = { ...at, x: at.x + dx * effect.tiles, z: at.z + dz * effect.tiles };
        points.push([at.x, at.z]);
      }
      // (a held facing stays while it moves; a face command still turns it)
      if (effect.face && (!at.locked || !effect.tiles)) at = { ...at, dir: effect.face };
    }
  }
  return { from, to: at, points: corners(points), unsure };
}

/** The tiles one step of a walk crosses (where it starts, where it ends), or null for a step that doesn't move it (a
 * face, a pause) or isn't in the steps. */
export function stepPart(from: Place, steps: Step[], id: string, names: Names): [number, number][] | null {
  const at = steps.findIndex((s) => s.id === id);
  if (at < 0) return null;
  const a = walk(from, steps.slice(0, at), names).to;
  const b = walk(from, steps.slice(0, at + 1), names).to;
  return a.x === b.x && a.z === b.z ? null : [[a.x, a.z], [b.x, b.z]];
}

/** A path's points without those in the middle of a straight run. */
function corners(points: [number, number][]): [number, number][] {
  const out: [number, number][] = [];
  for (const p of points) {
    const a = out[out.length - 2], b = out[out.length - 1];
    if (b && b[0] === p[0] && b[1] === p[1]) continue;
    if (a && b && (a[0] === b[0] && b[0] === p[0] || a[1] === b[1] && b[1] === p[1]) && Math.sign(b[0] - a[0]) === Math.sign(p[0] - b[0]) && Math.sign(b[1] - a[1]) === Math.sign(p[1] - b[1])) out[out.length - 1] = p;
    else out.push(p);
  }
  return out;
}

/** What moves actors in a script, in page order: a Move (or apply_movement of a named movement of the script), a
 * Place NPC (set_npc_position), a Remove NPC and an Add NPC. */
export type SceneEvent =
  | { id: string; kind: "move"; actor: number | undefined; steps: Step[] }
  | { id: string; kind: "place"; actor: number | undefined; x?: number; z?: number; dir?: Dir }
  | { id: string; kind: "hide" | "show"; actor: number | undefined };

/** A script's cards in page order, every block's after its head. */
export function cardsInOrder(doc: Doc): Card[] {
  const out: Card[] = [];
  const add = (cards: Card[]) => { for (const c of cards) { out.push(c); for (const l of childLists(c)) if (l.kind === "cards") add(l.cards); } };
  add(doc.body);
  for (const s of doc.subs) add(s.body);
  return out;
}

/** The script's scene events, in page order. */
export function sceneEvents(doc: Doc, ctx?: ValueContext): SceneEvent[] {
  const named = new Map<string, Step[]>();
  for (const c of cardsInOrder(doc)) if (c.t === "movement") named.set(c.name, c.steps);
  const actor = (text: string | undefined) => (text === undefined ? undefined : numberOf(text, ctx));
  const out: SceneEvent[] = [];
  for (const c of cardsInOrder(doc)) {
    if (c.t === "move") out.push({ id: c.id, kind: "move", actor: actor(c.args[0]), steps: c.steps });
    else if (c.t === "call" && c.name === RUN_MOVEMENT && named.has(c.args[1]?.trim() ?? "")) out.push({ id: c.id, kind: "move", actor: actor(c.args[0]), steps: named.get(c.args[1].trim())! });
    else if (c.t === "call" && c.name === "set_npc_position") {
      const n = (i: number) => (c.args[i] === undefined ? undefined : numberOf(c.args[i], ctx));
      const d = n(4);
      out.push({ id: c.id, kind: "place", actor: actor(c.args[0]), x: n(1), z: n(3), dir: d === undefined ? undefined : DIR_NUMBERS[d] });
    } else if (c.t === "call" && (c.name === "remove_npc" || c.name === "add_npc")) out.push({ id: c.id, kind: c.name === "remove_npc" ? "hide" : "show", actor: actor(c.args[0]) });
  }
  return out;
}

/** The actors' places at a card: after every scene event before it (and with through, after its own too); the walk of
 * the card where it is a Move. Actors not in start (a variable's) don't move. */
export function sceneAt(start: ReadonlyMap<number, Place>, events: SceneEvent[], id: string, names: Names, through = false):
  { places: Map<number, Place>; hidden: Set<number>; walk: Walk | null; actor: number | undefined } {
  const places = new Map(start);
  const hidden = new Set<number>();
  let found: Walk | null = null;
  let actor: number | undefined;
  for (const e of events) {
    const here = e.id === id;
    if (here && !through && e.kind !== "move") break;
    if (e.actor === undefined || !places.has(e.actor)) { if (here) { actor = e.actor; break; } continue; }
    const at = places.get(e.actor)!;
    if (e.kind === "move") {
      const w = walk(at, e.steps, names);
      if (here) { found = w; actor = e.actor; if (!through) break; }
      places.set(e.actor, w.to);
    } else if (e.kind === "place") {
      places.set(e.actor, { x: e.x ?? at.x, z: e.z ?? at.z, dir: e.dir ?? at.dir });
    } else if (e.kind === "hide") hidden.add(e.actor);
    else hidden.delete(e.actor);
    if (here) break;
  }
  return { places, hidden, walk: found, actor };
}

/** The tile in front of a place. */
export const ahead = (p: Place): [number, number] => [p.x + DIR_STEP[p.dir][0], p.z + DIR_STEP[p.dir][1]];

/** The way opposite. */
export const opposite = (d: Dir): Dir => ({ up: "down", down: "up", left: "right", right: "left" } as const)[d];

/** A step added at a Move's end: a walk the same way, speed and kind as the last step adds to its count. */
export function addStep(steps: Step[], name: string): Step[] {
  const last = steps[steps.length - 1];
  const count = (last?.count ?? "1").trim();
  if (last && last.name === name && /^\d+$/.test(count) && !/^face_/.test(name)) {
    return [...steps.slice(0, -1), { ...last, count: String(Number(count) + 1) }];
  }
  return [...steps, { id: newId(), t: "step", name }];
}

/** The way a step goes, where its name says (walk_up_4f is up), and its name with another way. */
const wayIn = (name: string) => /_(up|down|left|right)(?=_|$)/.exec(name)?.[1] as Dir | undefined;
export const withWay = (name: string, way: Dir) => name.replace(/_(up|down|left|right)(?=_|$)/, `_${way}`);

/** The walk of the Move's kind (the last walk's or run's name, else the plain walk) that a way takes. */
export function walkName(steps: Step[], way: Dir, names: Names): string {
  for (let i = steps.length - 1; i >= 0; i--) {
    const n = steps[i].name;
    if (/^(walk|run)_(up|down|left|right)(_\d+f)?$/.test(n) && wayIn(n)) {
      const next = withWay(n, way);
      if (names.movements.has(next)) return next;
    }
  }
  return `walk_${way}`;
}

/** The walk steps from a place to a tile: across first, then up or down, each a step with its count. */
export function stepsTo(from: Place, x: number, z: number, steps: Step[], names: Names): Step[] {
  let out = steps;
  const legs: [Dir, number][] = [[x > from.x ? "right" : "left", Math.abs(x - from.x)], [z > from.z ? "down" : "up", Math.abs(z - from.z)]];
  for (const [way, n] of legs) for (let i = 0; i < n; i++) out = addStep(out, walkName(out, way, names));
  return out;
}

/** The tiles a preview frames: the walk's and its actor's, with a margin, at least a size, as a box of tiles. */
export function frameOf(points: [number, number][], margin = 3, min = 9): { x0: number; z0: number; x1: number; z1: number } {
  const xs = points.map((p) => p[0]), zs = points.map((p) => p[1]);
  let x0 = Math.min(...xs) - margin, x1 = Math.max(...xs) + margin, z0 = Math.min(...zs) - margin, z1 = Math.max(...zs) + margin;
  const grow = (a: number, b: number): [number, number] => {
    const short = min - (b - a + 1);
    return short > 0 ? [a - Math.floor(short / 2), b + Math.ceil(short / 2)] : [a, b];
  };
  [x0, x1] = grow(x0, x1);
  [z0, z1] = grow(z0, z1);
  return { x0, z0, x1, z1 };
}
