// The NPCs a script's cards name (docs/paperwhite2/design/script-blocks.md, round 2): the map's NPCs by their numbers,
// each with its model and its sprite as the Overworld Editor draws it (overworld/sprites.ts), cropped to the figure;
// the NPC whose script it is (the one the window was opened for, or the map's NPC that runs the script); a walking
// Pokémon's species from its model's name.

import { useEffect, useState } from "react";
import type { Constants } from "../../../shared/schema.ts";
import { spriteFrame } from "../overworld/sprites.ts";

/** An NPC of the map: its number (the events' id), its model and its zone. */
export interface MapNpc { id: number; model: string; zone: string; script: number }

/** The player's number in an actor's slot. */
export const PLAYER = 255;
/** The player's overworld model, for its sprite in an actor's slot (the hero's; the heroine's is OBJ_CODE_HEROINE). */
export const PLAYER_MODEL = "OBJ_CODE_HERO";

/** The model an actor's number shows: a map NPC's, or the player's. */
export function actorModel(n: number | undefined, npcs: MapNpc[]): string | undefined {
  if (n === PLAYER) return PLAYER_MODEL;
  return n === undefined ? undefined : npcs.find((x) => x.id === n)?.model;
}

/** A model's name in words: OBJ_CODE_YOUNGSTER is Youngster, OBJ_CODE_POKEMON_PATRAT is Patrat. */
export function modelName(model: string): string {
  const t = model.replace(/^OBJ_CODE_(POKEMON_|FOLLOWER_)?/, "").toLowerCase().replace(/_/g, " ");
  // (a model without a name of its own: its number)
  if (/^\d+$/.test(t)) return `Model ${t}`;
  return t ? t[0].toUpperCase() + t.slice(1) : model;
}

/** The species a model shows, by its name (OBJ_CODE_POKEMON_PATRAT, its forms', female and shiny ones too), as its
 * number, where the constants have it; null for a person or a prop. */
export function speciesOfModel(model: string, constants: Constants | ReadonlyMap<string, number>): number | null {
  const m = /^OBJ_CODE_(?:POKEMON|FOLLOWER)_(.+?)(?:_FORM_\d+)?(?:_(?:MALE|FEMALE))?(?:_SHINY)?$/.exec(model);
  return m ? constants.get(`SPECIES_${m[1]}`) ?? null : null;
}

/** The gender a model shows, as an interaction's option (male, female), where it is a gendered Pokémon's
 * (OBJ_CODE_POKEMON_VENUSAUR_FEMALE, its shiny one too); null for any other. */
export function genderOfModel(model: string): "male" | "female" | null {
  const m = /^OBJ_CODE_(?:POKEMON|FOLLOWER)_.+?_(MALE|FEMALE)(?:_SHINY)?$/.exec(model);
  return m ? (m[1] === "MALE" ? "male" : "female") : null;
}

/** The NPC whose script it is: the one asked for where it runs this script, else the first of the map's that does. */
export function selfOf(npcs: MapNpc[], script: number | null, asked?: number | null): number | null {
  if (script === null) return null;
  if (asked !== undefined && asked !== null && npcs.some((n) => n.id === asked && n.script === script)) return asked;
  return npcs.find((n) => n.script === script)?.id ?? null;
}

const crops = new Map<string, Promise<string | null>>();

/** A model's sprite facing down, cropped to its figure, as an image URL (null without a sprite). */
export function npcSprite(model: string): Promise<string | null> {
  if (!crops.has(model)) {
    crops.set(model, spriteFrame(model, "DIR_DOWN").then((frame) => {
      if (!frame) return null;
      const ctx = frame.getContext("2d")!;
      const { data, width, height } = ctx.getImageData(0, 0, frame.width, frame.height);
      let x0 = width, y0 = height, x1 = -1, y1 = -1;
      for (let y = 0; y < height; y++) for (let x = 0; x < width; x++) {
        if (!data[(y * width + x) * 4 + 3]) continue;
        x0 = Math.min(x0, x); x1 = Math.max(x1, x); y0 = Math.min(y0, y); y1 = Math.max(y1, y);
      }
      if (x1 < 0) return null;
      const out = document.createElement("canvas");
      out.width = x1 - x0 + 1;
      out.height = y1 - y0 + 1;
      out.getContext("2d")!.drawImage(frame, x0, y0, out.width, out.height, 0, 0, out.width, out.height);
      return out.toDataURL();
    }, () => null));
  }
  return crops.get(model)!;
}

export function useNpcSprite(model: string | undefined): string | null {
  const [url, setUrl] = useState<string | null>(null);
  useEffect(() => {
    setUrl(null);
    if (!model) return;
    let live = true;
    npcSprite(model).then((u) => { if (live) setUrl(u); });
    return () => { live = false; };
  }, [model]);
  return url;
}
