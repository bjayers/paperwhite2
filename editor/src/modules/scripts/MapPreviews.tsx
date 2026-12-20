// The cards' map previews (docs/paperwhite2/design/script-blocks.md, round 4), on the zone's real map:
//
// - A Move block's header shows a small top-down map of its walk (MiniMap: the zone's tiles by their kind, the actors
//   where they stand at that point of the script, the walk and where it ends, facing its way); chosen, the sidebar
//   shows it bigger on the Overworld Editor's map (MapView, straight down), with buttons that add steps (a walk the same
//   way as the last adds to its count), a click on a tile adding the walk there and a Shift+click putting the player.
// - A camera command's sidebar shows the map through the game's camera as the command leaves it (cameraUnits.ts), the
//   NPCs where they stand then; a click on the map sets move_camera's target to that tile.
// - A warp's sidebar shows the zone it goes to, the player on the tile it lands on; a click sets the tile.

import { useEffect, useMemo, useRef, useState, type ReactNode } from "react";
import type { Names } from "../../../shared/scriptlang/translate.ts";
import { MapView } from "../overworld/MapView.tsx";
import { defaultCamera, type ViewCamera } from "../overworld/cameras.ts";
import type { Entity } from "../overworld/entities.ts";
import { TILE, TILE_FLAG_COLLISION, TILE_FLAG_ENCOUNT, TILE_FLAG_WATER, standingOn, tileAt, tileFlags, tileIsValid, type ZoneMap } from "../overworld/terrain.ts";
import { ARROWS } from "./cardLabels.ts";
import { boundAt, eventView, readable, targetOf, writeReadable, type CameraField } from "./cameraUnits.ts";
import type { Card, Step } from "./cards.ts";
import { DIR_NUMBERS, DIR_STEP, ahead, addStep, frameOf, opposite, sceneAt, stepPart, stepsTo, walkName, type Dir, type Place, type SceneEvent, type Walk } from "./mapPreview.ts";
import { PLAYER, PLAYER_MODEL } from "./npcs.ts";
import { useZoneScene, type ZoneScene } from "./zoneScene.ts";

/** Where the actors start: the map's NPCs on their tiles, and the player where the user put it, else in front of the
 * NPC whose script it is, facing it, else on the middle of a trigger that runs the script (its ID), facing up. */
export function startPlaces(scene: ZoneScene, self: number | null, player: [number, number] | null, script: number | null = null): Map<number, Place> {
  const out = new Map<number, Place>(scene.npcs.map((n) => [n.id, { x: n.x, z: n.z, dir: n.dir }]));
  const npc = self !== null ? out.get(self) : undefined;
  const trigger = script !== null ? scene.triggers.find((t) => t.script === script) : undefined;
  if (player) out.set(PLAYER, { x: player[0], z: player[1], dir: npc ? towards(player, npc) : "up" });
  else if (npc) { const [x, z] = ahead(npc); out.set(PLAYER, { x, z, dir: opposite(npc.dir) }); }
  else if (trigger) out.set(PLAYER, { x: trigger.x + Math.floor(trigger.width / 2), z: trigger.z + Math.floor(trigger.depth / 2), dir: "up" });
  return out;
}

/** The way from a tile to a place, along the longer axis. */
function towards(from: [number, number], to: Place): Dir {
  const dx = to.x - from[0], dz = to.z - from[1];
  return Math.abs(dx) > Math.abs(dz) ? (dx > 0 ? "right" : "left") : dz > 0 ? "down" : "up";
}

// ---- The small map

/** A tile's colour on the small map: blocked, water, wild grass, ground; nothing off the map. */
function tileColour(map: ZoneMap, x: number, z: number): string | null {
  const t = tileAt(map, x, z, 0);
  if (!t || !tileIsValid(t.tile.tileType)) return null;
  const f = tileFlags(t.tile.tileType);
  if (f & TILE_FLAG_COLLISION) return "#4a4f5c";
  if (f & TILE_FLAG_WATER) return "#3d78b8";
  if (f & TILE_FLAG_ENCOUNT) return "#4f9a48";
  return "#c8bf9c";
}

/** A top-down map of tiles with the actors and a walk, on a canvas. */
export function MiniMap({ map, places, hidden, walk, actor, width, height, title, onClick }: {
  map: ZoneMap; places: ReadonlyMap<number, Place>; hidden: ReadonlySet<number>; walk: Walk | null; actor: number | undefined;
  width: number; height: number; title?: string; onClick?(e: React.MouseEvent): void;
}) {
  const canvas = useRef<HTMLCanvasElement>(null);
  useEffect(() => {
    const c = canvas.current;
    if (!c) return;
    const ratio = window.devicePixelRatio || 1;
    c.width = Math.round(width * ratio);
    c.height = Math.round(height * ratio);
    const g = c.getContext("2d")!;
    g.setTransform(ratio, 0, 0, ratio, 0, 0);
    g.fillStyle = "#1e2129";
    g.fillRect(0, 0, width, height);
    const focus = walk ? [...walk.points, [walk.from.x, walk.from.z] as [number, number]] : actor !== undefined && places.get(actor) ? [[places.get(actor)!.x, places.get(actor)!.z] as [number, number]] : [];
    if (!focus.length) return;
    const box = frameOf(focus, 2, 7);
    // Wider boxes for the canvas's shape: the tiles square, centred
    const cols = box.x1 - box.x0 + 1, rows = box.z1 - box.z0 + 1;
    const cell = Math.min(width / cols, height / rows);
    const shownCols = Math.ceil(width / cell), shownRows = Math.ceil(height / cell);
    const x0 = box.x0 - Math.floor((shownCols - cols) / 2), z0 = box.z0 - Math.floor((shownRows - rows) / 2);
    const ox = (width - shownCols * cell) / 2, oz = (height - shownRows * cell) / 2;
    const px = (x: number) => ox + (x - x0) * cell, pz = (z: number) => oz + (z - z0) * cell;
    for (let z = z0; z < z0 + shownRows; z++) {
      for (let x = x0; x < x0 + shownCols; x++) {
        const colour = tileColour(map, x, z);
        if (!colour) continue;
        g.fillStyle = colour;
        g.fillRect(px(x), pz(z), cell + 0.5, cell + 0.5);
      }
    }
    // The other actors where they stand
    for (const [id, p] of places) {
      if (id === actor || hidden.has(id)) continue;
      g.fillStyle = id === PLAYER ? "#f2c94c" : "#3ac7e0";
      g.beginPath();
      g.arc(px(p.x + 0.5), pz(p.z + 0.5), Math.max(1.5, cell * 0.32), 0, Math.PI * 2);
      g.fill();
    }
    if (walk) {
      // The walk: from a ring where it starts, its line, and the walker where it ends, a triangle its way
      g.strokeStyle = "#ff9a3c";
      g.lineWidth = Math.max(1.5, cell * 0.22);
      g.lineJoin = "round";
      g.beginPath();
      walk.points.forEach(([x, z], i) => (i ? g.lineTo(px(x + 0.5), pz(z + 0.5)) : g.moveTo(px(x + 0.5), pz(z + 0.5))));
      g.stroke();
      g.lineWidth = 1;
      g.beginPath();
      g.arc(px(walk.from.x + 0.5), pz(walk.from.z + 0.5), Math.max(1.5, cell * 0.3), 0, Math.PI * 2);
      g.stroke();
      triangle(g, px(walk.to.x + 0.5), pz(walk.to.z + 0.5), Math.max(2.5, cell * 0.45), walk.to.dir, actor === PLAYER ? "#f2c94c" : "#ff9a3c");
    } else if (actor !== undefined && places.get(actor)) {
      const p = places.get(actor)!;
      triangle(g, px(p.x + 0.5), pz(p.z + 0.5), Math.max(2.5, cell * 0.45), p.dir, "#ff9a3c");
    }
  }, [map, places, hidden, walk, actor, width, height]);
  return <canvas ref={canvas} className="sb-minimap" style={{ width, height }} title={title} onClick={onClick} />;
}

/** A triangle at a point pointing a way. */
function triangle(g: CanvasRenderingContext2D, x: number, z: number, r: number, dir: Dir, colour: string) {
  const [dx, dz] = DIR_STEP[dir];
  g.fillStyle = colour;
  g.strokeStyle = "#1e2129";
  g.lineWidth = 1;
  g.beginPath();
  g.moveTo(x + dx * r, z + dz * r);
  g.lineTo(x - dx * r * 0.7 - dz * r * 0.8, z - dz * r * 0.7 + dx * r * 0.8);
  g.lineTo(x - dx * r * 0.7 + dz * r * 0.8, z - dz * r * 0.7 - dx * r * 0.8);
  g.closePath();
  g.fill();
  g.stroke();
}

// ---- The big map (the Overworld Editor's)

/** The actors as the map's entities: NPCs with their models, the player with the hero's, facing their ways. */
export function actorEntities(scene: ZoneScene, places: ReadonlyMap<number, Place>, hidden: ReadonlySet<number>): Entity[] {
  const out: Entity[] = [];
  let index = 0;
  for (const [id, p] of places) {
    if (hidden.has(id)) continue;
    const npc = scene.npcs.find((n) => n.id === id);
    const y = npc && npc.x === p.x && npc.z === p.z ? npc.y : standingOn(scene.map, p.x, p.z, npc?.y ?? 0)?.height ?? 0;
    out.push({ kind: "npc", index: index++, x: p.x, z: p.z, y, width: 1, depth: 1, label: id === PLAYER ? "The player" : `NPC ${id}`,
               model: id === PLAYER ? PLAYER_MODEL : npc?.model, direction: `DIR_${p.dir.toUpperCase()}`, npcId: id });
  }
  return out;
}

const noop = () => undefined;

/** The zone's map in 3D: straight down (framed on a spot), or through the game's camera; a click gives its tile. */
export function ScriptMap({ scene, entities, selected = null, paths, focus, view, onTile, onShiftTile }: {
  scene: ZoneScene; entities: Entity[]; selected?: Entity | null; paths?: { points: [number, number][]; color: number; opacity?: number }[];
  focus?: { x: number; z: number; tiles: number } | null; view?: ViewCamera | null;
  onTile?(x: number, z: number): void; onShiftTile?(x: number, z: number): void;
}) {
  return (
    <div className="sb-map">
      <MapView map={scene.map} entities={entities} selected={selected} layer={0} overlay="off" showModels painting={false} paintType={null} preview={false}
               overhead={!view} onSelect={(_, tile) => { if (tile) onTile?.(tile.x, tile.z); }} onMove={noop} onAdd={(x, z) => onShiftTile?.(x, z)} onPaint={noop}
               rails={null} railLevel={null} ground="grid" onMoveRail={noop} onAddRail={noop} onPaintRail={noop} cameraAreas={null} viewCamera={view ?? null}
               onRect={noop} drawRect={null} onMoveRailPoint={noop} paths={paths} focus={focus} fixed viewSprites />
    </div>
  );
}

/** The tiles across a view of a walk, in steps of 8 so a step added doesn't move it. */
const spanOf = (points: [number, number][]) => {
  const b = frameOf(points, 3, 12);
  return Math.ceil(Math.max(b.x1 - b.x0 + 1, ((b.z1 - b.z0 + 1) * 4) / 3) / 8) * 8;
};

/** The quick steps: each way's walk, face and jump, and the rest. */
const WAYS: Dir[] = ["up", "left", "right", "down"];

/** A Move's walk on the map, bigger, with the buttons that add steps. */
export function MovePreview({ scene, start, events, card, names, setSteps, playerSet, setPlayer, step }: {
  scene: ZoneScene; start: ReadonlyMap<number, Place>; events: SceneEvent[]; card: Extract<Card, { t: "move" }>; names: Names;
  setSteps(steps: Step[]): void; playerSet: boolean; setPlayer(at: [number, number] | null): void;
  /** A step of it chosen, whose part of the walk is marked. */
  step?: string;
}) {
  const at = useMemo(() => sceneAt(start, events, card.id, names, true), [start, events, card.id, names]);
  const part = useMemo(() => (at.walk && step ? stepPart(at.walk.from, card.steps, step, names) : null), [at.walk, card.steps, step, names]);
  const entities = useMemo(() => actorEntities(scene, at.places, at.hidden), [scene, at]);
  const walker = entities.find((e) => e.npcId === at.actor) ?? null;
  const first = useRef<{ x: number; z: number } | null>(null);
  // (framed where it starts, and again only as the walk outgrows the view)
  const span = at.walk ? spanOf(at.walk.points) : 16;
  if (at.walk && !first.current) first.current = { x: at.walk.from.x, z: at.walk.from.z };
  const centre = at.walk ? frameOf(at.walk.points, 0, 1) : null;
  const focus = centre ? { x: Math.round((centre.x0 + centre.x1) / 2), z: Math.round((centre.z0 + centre.z1) / 2), tiles: span } : null;
  const [focusKey, setFocusKey] = useState(focus);
  useEffect(() => {
    if (!focus) return;
    if (!focusKey || focus.tiles > focusKey.tiles || !at.walk!.points.every(([x, z]) => Math.abs(x - focusKey.x) < focusKey.tiles / 2 - 1 && Math.abs(z - focusKey.z) < (focusKey.tiles * 3) / 8 - 1)) setFocusKey(focus);
  }, [focus, focusKey, at.walk]);
  if (at.actor === undefined || !start.has(at.actor)) {
    return <p className="muted small">{at.actor === undefined ? "Its actor is a variable or empty: the map can't place it." : at.actor === PLAYER
      ? "Where the player stands isn't known here: Shift+click a tile on another Move's map, or choose the NPC whose script it is." : `NPC ${at.actor} isn't on this map.`}</p>;
  }
  const steps = card.steps;
  const add = (name: string) => setSteps(addStep(steps, name));
  const has = (name: string) => names.movements.has(name);
  const undo = () => {
    const last = steps[steps.length - 1];
    if (!last) return;
    const n = Number(last.count ?? "1");
    if (n > 1) setSteps([...steps.slice(0, -1), n === 2 ? { id: last.id, t: "step", name: last.name } : { ...last, count: String(n - 1) }]);
    else setSteps(steps.slice(0, -1));
  };
  const pad = (label: string, make: (d: Dir) => string) => (
    <div className="sb-pad" role="group" aria-label={label}>
      <span className="sb-pad-label">{label}</span>
      {WAYS.map((d) => <button key={d} className={`small sb-pad-${d}`} title={`${label} ${d}: ${make(d)}`} disabled={!has(make(d))} onClick={() => add(make(d))}>{ARROWS[d]}</button>)}
    </div>
  );
  return (
    <>
      <ScriptMap scene={scene} entities={entities} selected={walker} focus={focusKey}
                 paths={at.walk ? [{ points: at.walk.points, color: 0xff9a3c }, ...(part ? [{ points: part, color: 0xfff27a }] : [])] : []}
                 onTile={(x, z) => at.walk && setSteps(stepsTo(at.walk.to, x, z, steps, names))}
                 onShiftTile={(x, z) => setPlayer([x, z])} />
      <p className="muted small">
        Click a tile: walk there (across, then up or down). Shift+click: where the player starts{playerSet ? <> (<button className="link" onClick={() => setPlayer(null)}>back to in front of this NPC</button>)</> : " (in front of this NPC until then)"}.
        {at.walk?.unsure && " A count is a variable: counted once."}
      </p>
      <div className="sb-pads">
        {pad("Walk", (d) => walkName(steps, d, names))}
        {pad("Face", (d) => `face_${d}`)}
        {pad("Jump", (d) => `jump_${d}`)}
        <div className="sb-pad-more">
          <button className="small" disabled={!has("wait_16f")} onClick={() => add("wait_16f")} title="Pause 16 frames">Pause</button>
          <button className="small" disabled={!has("emote_exclamation")} onClick={() => add("emote_exclamation")} title="The ! bubble over it">!</button>
          <button className="small" disabled={!steps.length} onClick={undo} title="Take the last step off">Undo step</button>
        </div>
      </div>
    </>
  );
}

// ---- Camera

/** The camera commands the preview shows. */
export const CAMERA_COMMANDS = new Set(["move_camera", "start_camera_event", "stop_camera_event", "lock_camera", "release_camera", "reset_camera", "ev_camera_return", "wait_camera"]);

/** What a camera command does, in words. */
const CAMERA_WORDS: Record<string, string> = {
  start_camera_event: "Takes the camera for the event: it keeps the zone's camera as it is (and remembers it for Camera back).",
  stop_camera_event: "Gives the camera back to the field as it stands; Camera to normal or Camera back first moves it there smoothly.",
  lock_camera: "Unbinds the camera from the player: a Move camera's target holds only after this.",
  release_camera: "Binds the camera to the player again.",
  reset_camera: "Moves the camera to the zone's normal camera over the player, in that many frames.",
  ev_camera_return: "Moves the camera back to where Start camera found it, in that many frames.",
  wait_camera: "Waits for the camera's move to end.",
};

/** The view a camera command shows, the map's actors where they stand then, and a click setting move_camera's target. */
export function CameraPreview({ scene, start, events, names, card, before, setArgs, setPlayer }: {
  scene: ZoneScene; start: ReadonlyMap<number, Place>; events: SceneEvent[]; names: Names; card: Extract<Card, { t: "call" }>;
  /** The commands of the cards before it, in page order. */
  before: string[];
  setArgs(args: string[]): void;
  setPlayer(at: [number, number] | null): void;
}) {
  const at = useMemo(() => sceneAt(start, events, card.id, names), [start, events, card.id, names]);
  const entities = useMemo(() => actorEntities(scene, at.places, at.hidden), [scene, at]);
  const player = at.places.get(PLAYER);
  const ground = (x: number, z: number) => standingOn(scene.map, x, z, 0)?.height ?? 0;
  const playerAt = player ? [player.x * TILE + 8, ground(player.x, player.z), player.z * TILE + 8] : null;
  const isMove = card.name === "move_camera";
  const view = isMove ? eventView(card.args, scene.camera) : scene.camera && playerAt ? defaultCamera(scene.camera, playerAt) : null;
  const bound = isMove && boundAt(before);
  return (
    <>
      {view ? <ScriptMap scene={scene} entities={entities} view={view}
                         onTile={isMove ? (x, z) => {
                           const t = targetOf(x, z, ground(x, z));
                           const args = [...card.args];
                           args[3] = t.x; args[4] = t.y; args[5] = t.z;
                           setArgs(args);
                         } : undefined} onShiftTile={(x, z) => setPlayer([x, z])} />
        : <p className="muted small">{isMove ? "An argument isn't a number, so the view can't be worked out." : "The player's place isn't known: Shift+click a tile on a Move's map (or choose the NPC whose script it is)."}</p>}
      {isMove && <p className="muted small">The view the camera ends at. Click the map: the target moves to that tile (its centre, at its height). Shift+click: where the player starts.</p>}
      {!isMove && <p className="small">{CAMERA_WORDS[card.name]}{view ? " Shown: the zone's normal camera over the player." : ""}</p>}
      {bound && <p className="small sb-warn">The camera is still bound to the player here (no Unbind camera before it): the game keeps the player as the target, so only the angles and the distance move.</p>}
      {isMove && <CameraValues args={card.args} />}
    </>
  );
}

const FIELD_NAMES: Record<CameraField, string> = { pitch: "pitch", yaw: "yaw", distance: "distance", x: "target x", y: "target height", z: "target z", frames: "time" };
const FIELD_UNITS: Record<CameraField, string> = { pitch: "°", yaw: "°", distance: " units", x: " (tile)", y: " tiles", z: " (tile)", frames: " frames" };

/** move_camera's values in words and as written. */
function CameraValues({ args }: { args: string[] }) {
  const fields: CameraField[] = ["x", "z", "y", "pitch", "yaw", "distance", "frames"];
  const index: Record<CameraField, number> = { pitch: 0, yaw: 1, distance: 2, x: 3, y: 4, z: 5, frames: 6 };
  return (
    <dl className="sb-args">
      {fields.map((f) => {
        const r = readable(f, args[index[f]]);
        return <div key={f}><dt>{FIELD_NAMES[f]}</dt><dd>{r ? `${r.exact ? "" : "≈ "}${r.value}${FIELD_UNITS[f]}` : args[index[f]] ?? ""} <span className="muted">{args[index[f]]}</span></dd></div>;
      })}
    </dl>
  );
}

/** A camera argument typed in its readable unit; written back in the game's (a value that doesn't convert exactly
 * stays as written, ≈ beside it, until it is changed). */
export function UnitField({ field, value, onChange, step = 1 }: { field: CameraField; value: string | undefined; onChange(v: string): void; step?: number }) {
  const r = readable(field, value);
  const [draft, setDraft] = useState<string | null>(null);
  const shown = draft ?? (r ? String(r.value) : value ?? "");
  const commit = (text: string) => {
    const t = text.trim();
    const n = Number(t);
    if (t && Number.isFinite(n) && /^-?[\d.]+$/.test(t)) onChange(writeReadable(field, n));
    else if (t) onChange(t);
  };
  const nudge = (d: number) => { const base = r?.value ?? 0; onChange(writeReadable(field, Math.round((base + d) * 10000) / 10000)); };
  return (
    <span className={`sb-num sb-unit${r && !r.exact ? " sb-inexact" : ""}`} title={`${FIELD_NAMES[field]}: ${value ?? ""} as written${r && !r.exact ? " (shown rounded; kept as written until changed)" : ""}`}>
      {r && !r.exact && <span className="sb-approx">≈</span>}
      <input className="sb-input sb-mono" value={shown} size={Math.max(2, shown.length + 1)} spellCheck={false} aria-label={FIELD_NAMES[field]}
             onFocus={() => setDraft(shown)} onChange={(e) => setDraft(e.target.value)}
             onBlur={() => { if (draft !== null && draft !== (r ? String(r.value) : value ?? "")) commit(draft); setDraft(null); }}
             onKeyDown={(e) => {
               if (e.key === "Enter") (e.target as HTMLInputElement).blur();
               else if (e.key === "ArrowUp" || e.key === "ArrowDown") { e.preventDefault(); setDraft(null); nudge((e.key === "ArrowUp" ? 1 : -1) * step * (e.shiftKey ? 10 : 1)); }
             }} />
      <span className="sb-arrows">
        <button tabIndex={-1} aria-label="Up" onClick={() => nudge(step)}>▴</button>
        <button tabIndex={-1} aria-label="Down" onClick={() => nudge(-step)}>▾</button>
      </span>
      <span className="sb-unit-word">{FIELD_UNITS[field].trim().replace(/^\(tile\)$/, "")}</span>
    </span>
  );
}

// ---- Warps

/** The warp commands with a zone and a tile: the arguments' places of the zone, x, height, z and the facing. */
export const WARPS: Record<string, { x: number; y?: number; z: number; dir?: number }> = {
  map_change_warp: { x: 1, z: 2, dir: 3 },
  warp: { x: 1, z: 2, dir: 3 },
  teleport_warp: { x: 1, z: 2, dir: 3 },
  teleport_warp2: { x: 1, y: 2, z: 3, dir: 4 },
  quicksand_warp: { x: 1, z: 2 },
};

/** The zone a warp goes to: its file's name from ZONE_ASPERTIA_CITY, or the zone's number by the constants. */
export function warpZone(arg: string | undefined, constants: ReadonlyMap<string, number>): string | null {
  const t = (arg ?? "").trim();
  if (/^ZONE_\w+$/.test(t)) return t.slice(5).toLowerCase();
  const n = /^\d+$/.test(t) ? Number(t) : null;
  if (n === null) return null;
  for (const [name, v] of constants) if (v === n && name.startsWith("ZONE_")) return name.slice(5).toLowerCase();
  return null;
}

/** A warp's zone with the player on the tile it lands on; a click on the map sets the tile. */
export function WarpPreview({ card, constants, setArgs }: { card: Extract<Card, { t: "call" }>; constants: ReadonlyMap<string, number>; setArgs(args: string[]): void }) {
  const at = WARPS[card.name];
  const zone = warpZone(card.args[0], constants);
  const { scene, error } = useZoneScene(zone, constants);
  if (!zone) return <p className="muted small">Pick the zone it goes to.</p>;
  if (error) return <p className="muted small">{zone}'s map can't be read: {error}</p>;
  if (!scene) return <p className="muted small">Reading {zone}'s map…</p>;
  const num = (i: number | undefined) => (i === undefined ? undefined : /^\d+$/.test(card.args[i]?.trim() ?? "") ? Number(card.args[i]) : undefined);
  const x = num(at.x), z = num(at.z), d = num(at.dir);
  const dir = d !== undefined ? DIR_NUMBERS[d] ?? "down" : "down";
  const places = new Map<number, Place>(scene.npcs.map((n) => [n.id, { x: n.x, z: n.z, dir: n.dir }]));
  if (x !== undefined && z !== undefined) places.set(PLAYER, { x, z, dir });
  const entities = actorEntities(scene, places, new Set());
  return (
    <>
      <ScriptMap scene={scene} entities={entities} selected={entities.find((e) => e.npcId === PLAYER) ?? null}
                 focus={x !== undefined && z !== undefined ? { x, z, tiles: 24 } : null}
                 onTile={(tx, tz) => {
                   const args = [...card.args];
                   args[at.x] = String(tx);
                   args[at.z] = String(tz);
                   // (a warp with a height lands on the tile's, in tiles)
                   if (at.y !== undefined) args[at.y] = String(Math.round((standingOn(scene.map, tx, tz, 0)?.height ?? 0) / TILE));
                   setArgs(args);
                 }} />
      <p className="muted small">Click the map: the player lands on that tile.</p>
    </>
  );
}

/** A section of the sidebar for a zone that isn't known. */
export const NoZone = ({ children }: { children?: ReactNode }) => <p className="muted small">{children ?? "The map isn't known here: open the script from the Overworld Editor, or from a zone's script file."}</p>;
