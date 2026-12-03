// The C-Gear Map page's anchors (shared/mapAnchors.ts): res/paperwhite2/cgear/map_anchors.json reads and writes back
// byte for byte, moving one anchor changes only its line, anchors stay on the screen, a new place goes at the end,
// and the packer accepts what the editor writes. Fixtures are made in a scratch folder; res/ is only read.
import { test } from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { ANCHORS_PATH, anchorsText, clampAnchor, placeName, readAnchors } from "../shared/mapAnchors.ts";

const ROOT = resolve(import.meta.dirname, "../..");
const text = readFileSync(join(ROOT, ANCHORS_PATH), "utf8");

test("map_anchors.json round-trips byte for byte", () => {
  const { data, anchors } = readAnchors(text);
  assert.ok(anchors.length > 0);
  assert.equal(anchorsText(data, anchors), text);
});

test("moving one anchor changes only its line", () => {
  const { data, anchors } = readAnchors(text);
  const moved = anchors.map((a, i) => (i === 3 ? { ...a, x: a.x + 5, y: a.y - 2 } : a));
  const out = anchorsText(data, moved);
  const before = text.split("\n");
  const after = out.split("\n");
  assert.equal(after.length, before.length);
  const changed = after.map((line, i) => (line !== before[i] ? i : -1)).filter((i) => i >= 0);
  assert.equal(changed.length, 1);
  assert.match(after[changed[0]], new RegExp(`"${anchors[3].zone}": \\[ ${anchors[3].x + 5}, ${anchors[3].y - 2} \\]`));
  assert.deepEqual(readAnchors(out).anchors[3], { ...anchors[3], x: anchors[3].x + 5, y: anchors[3].y - 2 });
});

test("anchors stay on the touch screen, and a new place goes at the end", () => {
  assert.deepEqual(clampAnchor(-3, 400), [0, 191]);
  assert.deepEqual(clampAnchor(300.6, 10.4), [255, 10]);
  const { data, anchors } = readAnchors(text);
  const out = readAnchors(anchorsText(data, [...anchors, { zone: "ZONE_TEST_PLACE", x: 999, y: -1 }])).anchors;
  assert.deepEqual(out[out.length - 1], { zone: "ZONE_TEST_PLACE", x: 255, y: 0 });
});

test("place names read from the zones", () => {
  assert.equal(placeName("ZONE_ACCUMULA_TOWN"), "Accumula Town");
  assert.equal(placeName("ZONE_PWT"), "PWT");
  assert.equal(placeName("ZONE_NS_CASTLE"), "N's Castle");
});

test("the packer reads what the editor writes", () => {
  const { data, anchors } = readAnchors(text);
  const dir = mkdtempSync(join(tmpdir(), "map-anchors-test-"));
  const file = join(dir, "map_anchors.json");
  writeFileSync(file, anchorsText(data, anchors.map((a) => ({ ...a, x: a.x + 1 }))));
  const script = [
    "import sys",
    `sys.path.insert(0, ${JSON.stringify(ROOT)})`,
    "from pathlib import Path",
    "from tools.paperwhite2 import cgear_pages",
    `cgear_pages.ANCHORS = Path(${JSON.stringify(file)})`,
    "import struct",
    "blob = cgear_pages.places_blob()",
    "print(struct.unpack_from('<H', blob)[0], blob[4 + 8], blob[4 + 9])",
  ].join("\n");
  const run = spawnSync("python3", ["-I", "-c", script], { cwd: ROOT, encoding: "utf8" });
  assert.equal(run.status, 0, run.stderr);
  const [count, x, y] = run.stdout.trim().split(" ").map(Number);
  assert.equal(count, anchors.length);
  assert.deepEqual([x, y], [anchors[0].x + 1, anchors[0].y]);
});
