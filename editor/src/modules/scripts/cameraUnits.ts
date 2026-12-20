// The event camera's values in words (docs/paperwhite2/design/script-blocks.md, round 4), read from the game's code:
//
// - move_camera (EvCameraMoveTo, src/ov036/scrcmd_camera.c) reads pitch and yaw (u16, 65536ths of a turn), the
//   distance and the target's x, y and z (u32 fx32: 4096 a unit, a tile 16 units) and the frames it takes (u16). It
//   moves the camera's pitch, yaw, distance and target there (FieldCameraCalc_EvCamera, field_camera_anime.c), each
//   angle the short way round; the target offset and the field of view stay as they were (its flags leave them).
// - The camera then stands at target + distance × (sin yaw cos pitch, sin pitch, cos yaw cos pitch), normalized, the
//   cosine at least 0x200/4096 (FieldCameraApply_TransRot), and looks at target + offset (FinishLookAtMatrix): the
//   zone's default camera's offset where it binds to the player (defaults.json's target, 4 units up), its field of view.
// - While the camera is bound to the player (until lock_camera, EvCameraUnbind), the player's place overwrites the
//   target every frame (FieldCameraApply_SetInitTgtBase): only the angles and distance show.
// - A tile's center is (tile × 16 + 8) units: the game's scripts aim at 0x108000 (264 units) for tile 16.
//
// The card shows the degrees, the distance in units (the normal camera's is 237), the target in tiles and the frames,
// to 4 decimals (a sixteenth of a tile, one unit, is 0.0625); a value whose shown number doesn't give back exactly
// what is written (a target 0x801b high) shows with ≈ and stays as written until it is changed.

import { camera, FX, type DefaultCamera, type ViewCamera } from "../overworld/cameras.ts";

export const TURN = 65536;
export const TILE_UNITS = 16;

/** move_camera's arguments, in order. */
export const CAMERA_FIELDS = ["pitch", "yaw", "distance", "x", "y", "z", "frames"] as const;
export type CameraField = (typeof CAMERA_FIELDS)[number];
/** The fx32 arguments (u32 in the script, read signed). */
const FIXED: ReadonlySet<CameraField> = new Set(["distance", "x", "y", "z"]);

/** A number as written (decimal or hex), or null for a name or a variable. */
export function rawNumber(text: string | undefined): number | null {
  const t = (text ?? "").trim();
  if (/^-?\d+$/.test(t)) return Number(t);
  if (/^0x[0-9a-f]+$/i.test(t)) return parseInt(t, 16);
  return null;
}

/** An fx32 argument as the game reads it: u32 bits as a signed number. */
const signed32 = (v: number) => (v >= 2 ** 31 ? v - 2 ** 32 : v);
/** An angle in (-180°, 180°]. */
const signedAngle = (v: number) => { const a = v & 0xffff; return a > 0x8000 ? a - TURN : a; };

/** A raw argument as its readable number: degrees, units (the distance), tiles (x and z: the tile whose center it is;
 * the height), frames. */
export function toReadable(field: CameraField, raw: number): number {
  switch (field) {
    case "pitch": case "yaw": return (signedAngle(raw) * 360) / TURN;
    case "distance": return signed32(raw) / FX;
    case "y": return signed32(raw) / FX / TILE_UNITS;
    case "x": case "z": return (signed32(raw) / FX - TILE_UNITS / 2) / TILE_UNITS;
    case "frames": return raw;
  }
}

/** A readable number as the argument's raw value. */
export function fromReadable(field: CameraField, value: number): number {
  switch (field) {
    case "pitch": case "yaw": return Math.round((value / 360) * TURN) & 0xffff;
    case "distance": return Math.round(value * FX);
    case "y": return Math.round(value * TILE_UNITS * FX);
    case "x": case "z": return Math.round((value * TILE_UNITS + TILE_UNITS / 2) * FX);
    case "frames": return Math.round(value);
  }
}

/** Two raw values the same to the game (an angle's bits, an fx32's). */
const same = (field: CameraField, a: number, b: number) => (FIXED.has(field) ? (a | 0) === (b | 0) : field === "frames" ? a === b : (a & 0xffff) === (b & 0xffff));

const round4 = (v: number) => Math.round(v * 10000) / 10000;

/** What a written argument shows: its readable number (to 4 decimals) and whether that gives back the same value; null
 * for a name or a variable, which shows as written. */
export function readable(field: CameraField, text: string | undefined): { value: number; exact: boolean } | null {
  const raw = rawNumber(text);
  if (raw === null) return null;
  const value = round4(toReadable(field, raw));
  return { value, exact: same(field, fromReadable(field, value), raw) };
}

/** A raw value written as the game's scripts write it: the fx32s in hex (as two's complement where negative), the angles
 * and frames in decimal. */
export function writeRaw(field: CameraField, raw: number): string {
  return FIXED.has(field) ? `0x${(raw >>> 0).toString(16)}` : String(raw);
}

/** A readable number typed in a field as the argument's text. */
export const writeReadable = (field: CameraField, value: number) => writeRaw(field, fromReadable(field, value));

/** The target's arguments for a tile's center at a height in units. */
export function targetOf(x: number, z: number, height: number): { x: string; y: string; z: string } {
  return { x: writeReadable("x", x), y: writeRaw("y", Math.round(height * FX)), z: writeReadable("z", z) };
}

/** The view through the camera a move_camera ends at, with the default camera's offset and field of view; null where
 * an argument isn't a number. */
export function eventView(args: string[], d: DefaultCamera | undefined): ViewCamera | null {
  const raw = CAMERA_FIELDS.slice(0, 6).map((_, i) => rawNumber(args[i]));
  if (raw.some((r) => r === null)) return null;
  const [pitch, yaw, distance, x, y, z] = raw as number[];
  const offset = d?.bind ? d.target.map((v) => v / FX) : [0, 0, 0];
  return camera([signed32(x) / FX, signed32(y) / FX, signed32(z) / FX], pitch & 0xffff, yaw & 0xffff, signed32(distance) / FX, offset, d?.fov ?? 0xe38);
}

/** Whether the camera is bound to the player at a card: start_camera_event leaves it bound, lock_camera unbinds it,
 * release_camera binds it again (the cards before it, in page order). */
export function boundAt(names: string[]): boolean {
  let bound = true;
  for (const n of names) {
    if (n === "lock_camera" || n === "ev_camera_unbind") bound = false;
    else if (n === "release_camera" || n === "ev_camera_rebind") bound = true;
  }
  return bound;
}
