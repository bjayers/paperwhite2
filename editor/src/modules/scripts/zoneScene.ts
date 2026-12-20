// A zone as the cards' map previews show it (round 4): its map (the Overworld Editor's loadZoneMap, in spring), its
// NPCs on their tiles facing their ways and its triggers (res/field/events/<zone>.json), and its default camera (the
// zone header's camera, res/field/cameras/defaults.json). Read once a zone and kept, as the previews come and go.

import { useEffect, useState } from "react";
import { api } from "../../api.ts";
import type { DefaultCamera } from "../overworld/cameras.ts";
import { loadZoneMap, type ZoneMap } from "../overworld/terrain.ts";
import { dirOf, type Dir } from "./mapPreview.ts";

/** An NPC of the zone where the events put it: its tile, its height in units and its facing. */
export interface ZoneNpc { id: number; model: string; x: number; z: number; y: number; dir: Dir; script: number }

/** A trigger of the zone: its tiles and the script it runs. */
export interface ZoneTrigger { x: number; z: number; width: number; depth: number; script: number }

export interface ZoneScene { zone: string; map: ZoneMap; npcs: ZoneNpc[]; triggers: ZoneTrigger[]; camera: DefaultCamera | undefined }

const scenes = new Map<string, Promise<ZoneScene>>();
let defaults: Promise<DefaultCamera[]> | null = null;

function loadScene(zone: string, constants: ReadonlyMap<string, number>): Promise<ZoneScene> {
  let p = scenes.get(zone);
  if (!p) {
    defaults ??= api.file("res/field/cameras/defaults.json").then((f) => (JSON.parse(f.text) as { cameras: DefaultCamera[] }).cameras, () => []);
    p = Promise.all([
      loadZoneMap(zone, 0, constants),
      api.file(`res/field/events/${zone}.json`).then((f) => JSON.parse(f.text) as { npcs?: Record<string, unknown>[]; triggers?: Record<string, unknown>[] }, () => ({ npcs: [], triggers: [] })),
      api.file(`res/field/zones/${zone}.json`).then((f) => JSON.parse(f.text) as { camera?: number }, () => ({ camera: 0 })),
      defaults,
    ]).then(([map, events, header, cameras]) => {
      const npcs: ZoneNpc[] = [];
      (events.npcs ?? []).forEach((n, i) => {
        const g = n.grid as { x?: number; z?: number; y?: number } | undefined;
        if (!g || typeof g.x !== "number" || typeof g.z !== "number") return;
        npcs.push({ id: typeof n.id === "number" ? n.id : i, model: String(n.model ?? ""), x: g.x, z: g.z, y: (g.y ?? 0) / 4096,
                    dir: dirOf(String(n.direction ?? "DIR_DOWN")), script: typeof n.script === "number" ? n.script : 0 });
      });
      const triggers: ZoneTrigger[] = (events.triggers ?? []).flatMap((t) => {
        const g = t.grid as { x?: number; z?: number; width?: number; height?: number } | undefined;
        return g && typeof g.x === "number" && typeof g.z === "number" && typeof t.script === "number"
          ? [{ x: g.x, z: g.z, width: Math.max(1, g.width ?? 1), depth: Math.max(1, g.height ?? 1), script: t.script }] : [];
      });
      return { zone, map, npcs, triggers, camera: cameras[header.camera ?? 0] };
    });
    p.catch(() => scenes.delete(zone));
    scenes.set(zone, p);
  }
  return p;
}

/** A zone's scene, null while it loads (or with no zone); an error where it can't be read. */
export function useZoneScene(zone: string | null | undefined, constants: ReadonlyMap<string, number>): { scene: ZoneScene | null; error: string | null } {
  const [got, setGot] = useState<{ zone: string; scene: ZoneScene | null; error: string | null } | null>(null);
  useEffect(() => {
    if (!zone) return;
    let live = true;
    loadScene(zone, constants).then((scene) => { if (live) setGot({ zone, scene, error: null }); },
      (e: Error) => { if (live) setGot({ zone, scene: null, error: e.message }); });
    return () => { live = false; };
  }, [zone, constants]);
  return got && got.zone === zone ? { scene: got.scene, error: got.error } : { scene: null, error: null };
}

/** Every zone's file name, for the Warp card's picker. */
let zoneList: Promise<string[]> | null = null;
export function loadZoneNames(): Promise<string[]> {
  zoneList ??= api.list("res/field/zones/*.json").then((paths) => paths.map((p) => p.slice(p.lastIndexOf("/") + 1, -5)).filter((n) => !n.endsWith(".schema")).sort());
  return zoneList;
}
