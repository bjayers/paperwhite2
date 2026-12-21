// The follower shadow's camera fixes (res/paperwhite2/follower_camera_fixes.json, follower_camera_fixes.schema.json,
// packed by tools/paperwhite2/following_camera_fixes.py; docs/paperwhite2/following-pokemon.md, "Where each camera
// setup stands"): one entry per camera setup of res/field/cameras/defaults.json, shared by every zone whose header
// names that setup. The rules the packer checks beyond the schema, in words, so the zone header's section says them
// while editing.

export const FIXES_PATH = "res/paperwhite2/follower_camera_fixes.json";
export const CAMERAS_PATH = "res/field/cameras/defaults.json";
const FX32_ONE = 4096;
/** A setup's swap_mode for a W-buffer. */
const W_BUFFER = 1;

export interface CameraFix {
  setup: number;
  zones?: string;
  z_buffer?: boolean;
  near?: number | null;
  scale_offset?: boolean;
  w_pull?: number | null;
  w_pull_built_in?: boolean;
  low_oval?: boolean;
  offset_scale?: number;
}

export interface CameraSetup { near: number; far: number; swap_mode: number }

/** Whether a setup is W-buffered as the game has it. */
export const wBuffered = (camera: CameraSetup | undefined) => camera?.swap_mode === W_BUFFER;

/** The problems following_camera_fixes.py would raise for a fix, given its camera setup (undefined: not one). */
export function fixProblems(fix: CameraFix, camera: CameraSetup | undefined, setups: number): string[] {
  const out: string[] = [];
  if (!camera || fix.setup >= setups) return [`Setup ${fix.setup} isn't in ${CAMERAS_PATH}.`];
  const near = fix.near ?? camera.near / FX32_ONE;
  if (near * FX32_ONE >= camera.far) out.push("Its near plane isn't before the setup's far plane.");
  const stays = !fix.z_buffer && wBuffered(camera);
  if (stays && fix.scale_offset) out.push("A W-buffered setup has no clip Z offset to scale: Z-buffer it to scale its offset.");
  const pull = fix.w_pull !== undefined && fix.w_pull !== null;
  if (pull && !stays) out.push("w_pull needs a setup that stays W-buffered (a Z-buffer has the clip Z offset).");
  if (fix.w_pull_built_in && !pull) out.push("w_pull_built_in needs a w_pull.");
  if (fix.low_oval && !pull) out.push("low_oval needs a w_pull (a setup that stays W-buffered).");
  if (fix.offset_scale !== undefined && !fix.scale_offset) out.push("offset_scale needs scale_offset.");
  return out;
}

/** A new fix for a setup: the schema's required fields, nothing changed yet (the packer keeps the vanilla camera). */
export function newFix(setup: number, zones: string): CameraFix {
  return { setup, zones, z_buffer: false, near: null, scale_offset: false };
}

/** The zones whose header names a setup, by name, from the headers' camera fields. */
export function zonesUsing(cameras: { zone: string; camera: unknown }[], setup: number): string[] {
  return cameras.filter((c) => c.camera === setup).map((c) => c.zone).sort();
}
