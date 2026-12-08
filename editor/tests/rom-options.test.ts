// The ROM Options file: the default, the write, the other keys kept and the body's check, in a temporary folder.

import { test } from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { OPTIONS_FILE, readRomOptions, writeRomOptions } from "../server/romOptions.ts";

function scratch(run: (root: string) => void) {
  const root = mkdtempSync(join(tmpdir(), "rom-options-"));
  try {
    run(root);
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
}

test("no file or no key means a debug build", () => {
  scratch((root) => {
    assert.deepEqual(readRomOptions(root), { debugBuild: true, savedAt: null, romBuiltAt: null });
    writeFileSync(join(root, OPTIONS_FILE), "{}");
    assert.equal(readRomOptions(root).debugBuild, true);
    writeFileSync(join(root, OPTIONS_FILE), "not json");
    assert.equal(readRomOptions(root).debugBuild, true);
  });
});

test("a write is read back and keeps the file's other keys", () => {
  scratch((root) => {
    writeFileSync(join(root, OPTIONS_FILE), JSON.stringify({ later: 5, debugBuild: true }));
    assert.equal(writeRomOptions(root, { debugBuild: false }).debugBuild, false);
    assert.deepEqual(JSON.parse(readFileSync(join(root, OPTIONS_FILE), "utf8")), { later: 5, debugBuild: false });
    assert.equal(readRomOptions(root).debugBuild, false);
  });
});

test("a body without a boolean is refused and writes nothing", () => {
  scratch((root) => {
    for (const body of [{}, { debugBuild: "yes" }, { debugBuild: 1 }, null])
      assert.throws(() => writeRomOptions(root, body), /true or false/);
    assert.equal(readRomOptions(root).savedAt, null);
  });
});
