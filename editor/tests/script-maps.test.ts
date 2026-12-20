// The script cards' map previews (round 4): the event camera's units (src/modules/scripts/cameraUnits.ts) against the
// game's camera moves, and where a Move walks (mapPreview.ts) by the movement reference.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { Names, type RefMovement } from "../shared/scriptlang/translate.ts";
import { defaultCamera, type DefaultCamera } from "../src/modules/overworld/cameras.ts";
import { CAMERA_FIELDS, boundAt, eventView, fromReadable, readable, targetOf, toReadable, writeReadable } from "../src/modules/scripts/cameraUnits.ts";
import { newId, type Doc, type Step } from "../src/modules/scripts/cards.ts";
import { addStep, sceneAt, sceneEvents, stepEffect, stepPart, stepsTo, walk, type Place } from "../src/modules/scripts/mapPreview.ts";

const ROOT = join(import.meta.dirname, "../..");
const json = (path: string) => JSON.parse(readFileSync(join(ROOT, path), "utf8"));
const movements = json("res/paperwhite2/scripts/movements.json").movements as RefMovement[];
const names = new Names([], [], [], movements);
const defaults = json("res/field/cameras/defaults.json").cameras as DefaultCamera[];

test("the camera's units: tiles' centres, degrees, tiles and frames, and back", () => {
  // Dragonspiral Tower's camera move to the stone's tile: 0x108000 is 264 units, tile 16's centre
  assert.equal(toReadable("x", 0x108000), 16);
  assert.equal(toReadable("z", 0xa8000), 10);
  assert.equal(toReadable("distance", 0xed000), 237);
  assert.equal(readable("pitch", "9688")!.value, 53.2178);
  assert.equal(readable("pitch", "9688")!.exact, true);
  assert.equal(writeReadable("pitch", 53.2178), "9688");
  // Angles past half a turn read as negative, and write back as the same u16
  assert.equal(readable("pitch", "59750")!.value, -31.7834);
  assert.equal(writeReadable("pitch", -31.7834), "59750");
  // The fx32s in hex, negative as two's complement, as the game's scripts write them
  assert.equal(writeReadable("x", -1), "0xffff8000");
  assert.equal(toReadable("x", 0xffff8000), -1);
  assert.deepEqual(targetOf(16, 10, 0), { x: "0x108000", y: "0x0", z: "0xa8000" });
  // A value the shown number doesn't give back is marked, and so kept as written
  assert.equal(readable("y", "32795")!.exact, false);
  assert.equal(readable("y", "var(0x8000)"), null);
});

test("every move_camera of the game's scripts: a value shown exact converts back to itself", () => {
  const dir = join(ROOT, "res/field/scripts");
  let count = 0, inexact = 0;
  for (const f of readdirSync(dir).filter((n) => n.endsWith(".s"))) {
    for (const m of readFileSync(join(dir, f), "utf8").matchAll(/^\s*EvCameraMoveTo (.+)$/gm)) {
      const args = m[1].split(",").map((a) => a.trim());
      CAMERA_FIELDS.forEach((field, i) => {
        const r = readable(field, args[i]);
        if (!r) return;
        count++;
        if (!r.exact) { inexact++; return; }
        const raw = /^0x/i.test(args[i]) ? parseInt(args[i], 16) : Number(args[i]);
        const back = fromReadable(field, r.value);
        assert.ok(field === "pitch" || field === "yaw" ? back === (raw & 0xffff) : (back | 0) === (raw | 0), `${f}: ${field} ${args[i]} reads ${r.value}, writes ${back}`);
      });
    }
  }
  assert.ok(count > 1500, `${count} values`);
  // (the odd heights, 0x1000f and the like, and distances such as 0xecfe0)
  assert.ok(inexact < count / 10, `${inexact} of ${count} inexact`);
});

test("move_camera with the normal camera's values over a tile is the normal camera there", () => {
  const d = defaults[0];
  const tile = { x: 16, z: 10 }, height = 32;
  const view = eventView(["9688", "0", "0xed000", writeReadable("x", tile.x), `0x${(height * 4096).toString(16)}`, writeReadable("z", tile.z), "30"], d)!;
  const normal = defaultCamera(d, [tile.x * 16 + 8, height, tile.z * 16 + 8]);
  for (let i = 0; i < 3; i++) {
    assert.ok(Math.abs(view.eye[i] - normal.eye[i]) < 1e-9);
    assert.ok(Math.abs(view.target[i] - normal.target[i]) < 1e-9);
  }
  assert.equal(view.fov, normal.fov);
  // Looking down from the south: the eye above and south (+z) of the tile, 237 units from it
  assert.ok(view.eye[1] > height && view.eye[2] > tile.z * 16 + 8);
  assert.ok(Math.abs(Math.hypot(view.eye[0] - 264, view.eye[1] - height, view.eye[2] - 168) - 237) < 1e-6);
  assert.equal(eventView(["9688", "0", "var(0x8000)", "0", "0", "0", "1"], d), null);
  assert.equal(boundAt(["start_camera_event"]), true);
  assert.equal(boundAt(["start_camera_event", "lock_camera"]), false);
  assert.equal(boundAt(["lock_camera", "release_camera"]), true);
});

test("each movement's effect: walks a tile, jumps their tiles, steps facing another way, faces", () => {
  for (const m of movements) {
    const e = stepEffect(m.name, m.description);
    if (/^(walk|run)_(up|down|left|right)(_\d+f)?$/.test(m.name)) assert.equal(e.tiles, 1, m.name);
    if (/^(walk|jump)_in_place_/.test(m.name)) assert.equal(e.tiles, 0, m.name);
  }
  assert.deepEqual(stepEffect("jump_left_2", "Jumps 2 tiles left, 16 frames"), { tiles: 2, way: "left", face: "left" });
  assert.deepEqual(stepEffect("step_up_face_left", "Steps a tile up facing left, 8 frames"), { tiles: 1, way: "up", face: "left" });
  assert.deepEqual(stepEffect("face_down", "Faces down"), { tiles: 0, face: "down" });
  assert.deepEqual(stepEffect("walk_in_place_right", "Walks on the spot facing right, 8 frames"), { tiles: 0, face: "right" });
});

const step = (name: string, count?: string): Step => ({ id: newId(), t: "step", name, ...(count ? { count } : {}) });

test("a walk: its corners, where it ends and its facing; a held facing", () => {
  const from: Place = { x: 5, z: 5, dir: "down" };
  const w = walk(from, [step("walk_up", "3"), step("walk_right", "2"), step("face_down")], names);
  assert.deepEqual(w.points, [[5, 5], [5, 2], [7, 2]]);
  assert.deepEqual(w.to, { x: 7, z: 2, dir: "down" });
  const held = walk(from, [step("lock_facing"), step("walk_up", "2")], names);
  assert.equal(held.to.dir, "down");
  assert.equal(held.to.z, 3);
  assert.equal(walk(from, [step("walk_up", "var(0x8000)")], names).unsure, true);
});

test("the actors at a Move: after the Moves before it, in page order, and Place NPC", () => {
  const card = (id: string, actor: string, steps: Step[]) => ({ id, t: "move" as const, name: "apply_movement", args: [actor, ""], steps });
  const doc: Doc = { number: 1, subs: [], body: [
    card("a", "1", [step("walk_left", "2")]),
    { id: "i", t: "if", cond: { k: "const", text: "1" }, then: [card("b", "1", [step("walk_down")])] },
    { id: "p", t: "call", name: "set_npc_position", args: ["2", "9", "0", "9", "2"] },
    card("c", "2", [step("walk_up")]),
  ] } as Doc;
  const start = new Map<number, Place>([[1, { x: 0, z: 0, dir: "down" }], [2, { x: 3, z: 3, dir: "down" }]]);
  const events = sceneEvents(doc);
  const atB = sceneAt(start, events, "b", names);
  assert.deepEqual(atB.walk!.from, { x: -2, z: 0, dir: "left" });
  assert.deepEqual(atB.places.get(1), { x: -2, z: 0, dir: "left" });
  const atC = sceneAt(start, events, "c", names, true);
  assert.deepEqual(atC.walk!.from, { x: 9, z: 9, dir: "left" });
  assert.deepEqual(atC.places.get(2), { x: 9, z: 8, dir: "up" });
  assert.deepEqual(atC.places.get(1), { x: -2, z: 1, dir: "down" });
});

test("quick steps: a walk the same way adds to its count; a tile's walk across then up or down", () => {
  let steps: Step[] = [];
  steps = addStep(steps, "walk_up");
  steps = addStep(steps, "walk_up");
  steps = addStep(steps, "face_left");
  steps = addStep(steps, "face_left");
  assert.deepEqual(steps.map((s) => [s.name, s.count]), [["walk_up", "2"], ["face_left", undefined], ["face_left", undefined]]);
  // (the walk to a tile keeps the Move's speed: its last walk's)
  const to = stepsTo({ x: 0, z: 0, dir: "down" }, -2, 3, [step("walk_up_16f")], names);
  assert.deepEqual(to.map((s) => [s.name, s.count]), [["walk_up_16f", undefined], ["walk_left_16f", "2"], ["walk_down_16f", "3"]]);
});

test("a step chosen in a Move: the part of the walk it makes", () => {
  const from: Place = { x: 5, z: 5, dir: "down" };
  const steps = [step("walk_up", "3"), step("face_left"), step("walk_right", "2")];
  assert.deepEqual(stepPart(from, steps, steps[0].id, names), [[5, 5], [5, 2]]);
  assert.deepEqual(stepPart(from, steps, steps[2].id, names), [[5, 2], [7, 2]]);
  // (a step that doesn't move it, or isn't the Move's: none)
  assert.equal(stepPart(from, steps, steps[1].id, names), null);
  assert.equal(stepPart(from, steps, "nope", names), null);
});
