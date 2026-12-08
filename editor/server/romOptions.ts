// The ROM Options page's file: paperwhite2.options.json at the repository root (git-ignored), read by configure.py on
// every --hack configure. Today it holds one choice, debugBuild; a missing file or key means true. Other keys in the
// file are kept when it's written, for the options that come later.

import { existsSync, readFileSync, renameSync, statSync, writeFileSync } from "node:fs";
import { join } from "node:path";

export const OPTIONS_FILE = "paperwhite2.options.json";

export interface RomOptions {
  debugBuild: boolean;
  /** When the options file was last written (ms since 1970), null while there is no file. */
  savedAt: number | null;
  /** When the last hack build's ROM was written (ms since 1970), null while there is none. */
  romBuiltAt: number | null;
}

function readFileObject(path: string): Record<string, unknown> {
  if (!existsSync(path)) return {};
  try {
    const value = JSON.parse(readFileSync(path, "utf8"));
    return value && typeof value === "object" && !Array.isArray(value) ? value : {};
  } catch {
    return {};
  }
}

function modified(path: string): number | null {
  try {
    return statSync(path).mtimeMs;
  } catch {
    return null;
  }
}

export function readRomOptions(root: string): RomOptions {
  const path = join(root, OPTIONS_FILE);
  const saved = readFileObject(path);
  return {
    debugBuild: typeof saved.debugBuild === "boolean" ? saved.debugBuild : true,
    savedAt: modified(path),
    romBuiltAt: modified(join(root, "build", "paperwhite2.nds")),
  };
}

/** Writes debugBuild, keeping the file's other keys; the body must be { debugBuild: boolean }. Throws a message for
 * the user when it isn't. */
export function writeRomOptions(root: string, body: unknown): RomOptions {
  const requested = (body as { debugBuild?: unknown } | null)?.debugBuild;
  if (typeof requested !== "boolean") throw new Error("debugBuild must be true or false");
  const path = join(root, OPTIONS_FILE);
  const next = { ...readFileObject(path), debugBuild: requested };
  // Beside the file, then renamed over it, so a crash never leaves half a file for configure.py to read
  const temp = `${path}.tmp`;
  writeFileSync(temp, JSON.stringify(next, null, 2) + "\n");
  renameSync(temp, path);
  return readRomOptions(root);
}
