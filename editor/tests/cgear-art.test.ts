// The C-Gear page's imports (tools/paperwhite2/cgear_import.py and shared/cgearArt.ts): a file's name chooses its
// target, Party's working file is cut into the art and the slot, a 160-wide pocket_marks.png is cropped to 120, the
// build's checks refuse what can't pack, and a button's icon is matched to the buttons' palette. Fixtures are made in
// a scratch folder and the tool writes only there (--out); res/ is only read.
import { test } from "node:test";
import assert from "node:assert/strict";
import { execFileSync, spawnSync } from "node:child_process";
import { mkdtempSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import type { CGearArtTarget } from "../shared/api.ts";
import { guessTarget, nameKey, sizeFits } from "../shared/cgearArt.ts";

const ROOT = resolve(import.meta.dirname, "../..");
const TOOL = join(ROOT, "tools/paperwhite2/cgear_import.py");
const scratch = () => mkdtempSync(join(tmpdir(), "cgear-art-test-"));

const targets = () => JSON.parse(execFileSync("python3", ["-I", TOOL, "targets"], { cwd: ROOT, encoding: "utf8" })) as CGearArtTarget[];

interface Report {
  ok: boolean; steps: string[]; checks: string[]; notes: string[]; errors: string[];
  files: { path: string; file: string }[]; previews: { file: string; caption: string }[]; unchanged: string[];
}

const check = (target: string, png: string, out: string, ...extra: string[]): Report => {
  const run = spawnSync("python3", ["-I", TOOL, "check", target, "--png", png, "--out", out, ...extra], { cwd: ROOT, encoding: "utf8" });
  assert.equal(run.status, 0, run.stderr);
  return JSON.parse(run.stdout) as Report;
};

/** Runs Python with the checkout's tools importable (fixtures are written and read with the build's own PNG code). */
const py = (code: string, ...args: string[]) =>
  execFileSync("python3", ["-I", "-c", `import sys; sys.path.insert(0, ${JSON.stringify(ROOT)})\n${code}`, ...args],
               { cwd: ROOT, encoding: "utf8" });

/** Writes an indexed PNG whose pixel (x, y) is the Python expression `pixel` (x, y and w, h in scope). */
const fixture = (path: string, w: number, h: number, pixel: string, colors = "[(0, 0, 0)] + [(i * 16, 255 - i * 16, 128) for i in range(1, 16)]") =>
  py(`from pathlib import Path
from tools.data.nitro_2d import write_indexed_png
w, h = ${w}, ${h}
px = bytes((${pixel}) for y in range(h) for x in range(w))
Path(sys.argv[1]).write_bytes(write_indexed_png(w, h, px, ${colors}))`, path);

/** A PNG's size and its pixels' distinct values inside a rectangle and outside it, from the build's reader. */
const inspect = (path: string, rect = [0, 0, 0, 0]) => JSON.parse(py(`import json
from pathlib import Path
from tools.data.nitro_2d import read_indexed_png
w, h, px, _ = read_indexed_png(Path(sys.argv[1]))
x0, y0, rw, rh = ${JSON.stringify(rect)}
inside = sorted({px[y * w + x] for y in range(h) for x in range(w) if x0 <= x < x0 + rw and y0 <= y < y0 + rh})
outside = sorted({px[y * w + x] for y in range(h) for x in range(w) if not (x0 <= x < x0 + rw and y0 <= y < y0 + rh)})
print(json.dumps({"w": w, "h": h, "inside": inside, "outside": outside}))`, path)) as { w: number; h: number; inside: number[]; outside: number[] };

test("every target is listed with its files, and the names the user's files have choose them", () => {
  const list = targets();
  const names = list.map((t) => t.name);
  for (const name of ["home", "dexnav", "party", "pocket", "map", "loading", "dexnav_marks", "pocket_marks", "grid",
                      "button_edit", "button_wallpaper", "button_save", "button_trainer_card", "button_xtransceiver", "button_options"]) {
    assert.ok(names.includes(name), name);
  }
  assert.deepEqual(list.find((t) => t.name === "party")!.files,
                   ["res/paperwhite2/cgear/party_art.png", "res/paperwhite2/cgear/party_slot.png"]);
  const guess = (file: string, size?: [number, number]) => guessTarget(file, list, size)?.name ?? null;
  assert.equal(guess("C-Gear-Home.png"), "home");
  assert.equal(guess("C-Gear-DexNav.png"), "dexnav");
  assert.equal(guess("C-Gear-Party.png"), "party");
  assert.equal(guess("C-Gear-Pocket.png"), "pocket");
  assert.equal(guess("C-Gear-Map.png"), "map");
  assert.equal(guess("C-Gear-Loading.png"), "loading");
  assert.equal(guess("dexnav_marks.png"), "dexnav_marks");
  assert.equal(guess("pocket_marks.png"), "pocket_marks");
  assert.equal(guess("C:\\art\\TrainerID.png"), "button_trainer_card");
  assert.equal(guess("Xtransceiver.png"), "button_xtransceiver");
  assert.equal(guess("Settings.png"), "button_options");
  assert.equal(guess("save icon.png"), "button_save");
  assert.equal(guess("untitled.png", [256, 256]), "grid");
  assert.equal(guess("untitled.png", [256, 192]), null);
  assert.equal(nameKey("C:/x/Pocket Marks.PNG"), "pocket-marks");
  assert.ok(sizeFits(list.find((t) => t.name === "pocket_marks")!, [160, 96]));
});

test("Party's working file: the slot's hexagon is cut out into party_slot.png and cleared from the art", () => {
  const dir = scratch();
  const png = join(dir, "C-Gear-Party.png");
  // 5 in the slot's place, 1 in the top bar, clear elsewhere
  fixture(png, 256, 192, "5 if 24 <= x < 128 and 32 <= y < 72 else (1 if y < 8 else 0)");
  const report = check("party", png, join(dir, "out"), "--preview", join(dir, "preview"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.match(report.steps[0], /x 24-127, y 32-71/);
  assert.deepEqual(report.files.map((f) => f.path).sort(),
                   ["res/paperwhite2/cgear/party_art.png", "res/paperwhite2/cgear/party_slot.png"]);
  const slot = inspect(report.files.find((f) => f.path.endsWith("party_slot.png"))!.file);
  // No selected looks drawn: the slot's frame four times (the looks the slot as it is)
  assert.deepEqual([slot.w, slot.h, slot.outside], [104, 160, [5]]);
  assert.ok(report.notes.some((n) => /no selected looks drawn/.test(n)), report.notes.join("; "));
  const art = inspect(report.files.find((f) => f.path.endsWith("party_art.png"))!.file, [24, 32, 104, 40]);
  assert.deepEqual([art.w, art.h, art.inside, art.outside], [256, 192, [0], [0, 1]]);
  assert.ok(report.checks.some((c) => /Party together: .* of 150 tiles/.test(c)), report.checks.join("; "));
  assert.ok(report.previews.some((p) => p.caption === "The touch screen"));
});

test("Party's working file with the selected looks: the four hexagons become party_slot.png's frames", () => {
  const dir = scratch();
  const png = join(dir, "C-Gear-Party.png");
  // The slot (5, edged in 2) at x 24-127, y 32-71; the bright flash (7, edged 1) 48 lower; the pulses (9 and 11,
  // edged 1) 112 right of the two; the top bar in 1
  const shape = (x0: number, y0: number, edge: number, fill: number) =>
    `(${edge} if (x in (${x0 + 2}, ${x0 + 101}) or y in (${y0 + 1}, ${y0 + 38})) else ${fill}) ` +
    `if ${x0 + 2} <= x <= ${x0 + 101} and ${y0 + 1} <= y <= ${y0 + 38} else `;
  fixture(png, 256, 192, shape(24, 32, 2, 5) + shape(24, 80, 1, 7) + shape(136, 32, 1, 9) + shape(136, 80, 1, 11) +
          "(1 if y < 8 else 0)");
  const report = check("party", png, join(dir, "out"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.equal(report.steps.length, 4, report.steps.join("; "));
  assert.match(report.steps[1], /bright flash \(x 26-125, y 81-118\)/);
  const slot = report.files.find((f) => f.path.endsWith("party_slot.png"))!.file;
  assert.deepEqual([inspect(slot).w, inspect(slot).h], [104, 160]);
  assert.deepEqual(inspect(slot, [0, 40, 104, 40]).inside, [0, 1, 7]);
  const art = inspect(report.files.find((f) => f.path.endsWith("party_art.png"))!.file, [0, 26, 256, 141]);
  assert.deepEqual(art.inside, [0]);
  // A look that isn't the slot's shape (a hole in the second pulse) is refused by the build's check
  fixture(png, 256, 192, "0 if (x, y) == (180, 100) else " + shape(24, 32, 2, 5) + shape(24, 80, 1, 7) +
          shape(136, 32, 1, 9) + shape(136, 80, 1, 11) + "(1 if y < 8 else 0)");
  const bad = check("party", png, join(dir, "out2"));
  assert.ok(!bad.ok);
  assert.ok(bad.errors.some((e) => /the second pulse state .* isn't the slot's shape/.test(e)), bad.errors.join("; "));
});

test("a 160-wide pocket_marks.png is cut to the game's 120, saying what it left out", () => {
  const dir = scratch();
  const png = join(dir, "pocket_marks.png");
  fixture(png, 160, 96, "3 if x >= 150 or (x < 8 and y % 32 < 8) else 0");
  const report = check("pocket_marks", png, join(dir, "out"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.match(report.steps[0], /left 120 by 96 .*; x 120-159 had 960 opaque pixels, left out/);
  const out = inspect(report.files[0].file);
  assert.deepEqual([out.w, out.h, out.outside], [120, 96, [0, 3]]);
});

test("the build's checks: a tile mixing palettes, a budget passed, a wrong size, opaque pixels over the status bar", () => {
  const dir = scratch();
  const mixed = join(dir, "C-Gear-Home.png");
  fixture(mixed, 256, 192, "(1 if x % 2 else 17) if x < 8 and y < 8 else 0", "[(0, 0, 0)] * 32");
  let report = check("home", mixed, join(dir, "out"));
  assert.ok(!report.ok);
  assert.match(report.errors[0], /mix colors of different palettes.*\(0, 0\)/);
  assert.equal(report.files.length, 0);

  const noise = join(dir, "busy.png");
  fixture(noise, 256, 192, "hash((x, y)) % 15 + 1");
  report = check("home", noise, join(dir, "out"));
  assert.ok(!report.ok);
  assert.match(report.errors[0], /different tiles, 181 at most/);

  report = check("map", join(dir, "out", "missing.png").replace("missing.png", "x.png"), join(dir, "out"));
  assert.ok(!report.ok);

  const small = join(dir, "small.png");
  fixture(small, 64, 32, "0");
  report = check("dexnav", small, join(dir, "out"));
  assert.match(report.errors[0], /is 64 by 32; DexNav must be 256 by 192/);

  const loading = join(dir, "C-Gear-Loading.png");
  fixture(loading, 256, 192, "1 if y < 4 and x < 8 else 0");
  report = check("loading", loading, join(dir, "out"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.match(report.notes[0], /32 opaque pixels in the status bar/);
});

test("a button's icon: colors matched to the buttons' palette, the nearest named, the wrong size refused", () => {
  const dir = scratch();
  const icon = join(dir, "Xtransceiver.png");
  // The buttons' row 0 (14.pal): 1 is (41, 197, 246), 3 (0, 82, 115); index 4 here is a color the row doesn't have
  fixture(icon, 16, 16, "1 if x < 4 else (3 if x < 8 else (4 if x < 10 else 0))",
          "[(0, 0, 0), (41, 197, 246), (0, 0, 0), (0, 82, 115), (250, 10, 10)] + [(0, 0, 0)] * 11");
  const report = check("button_xtransceiver", icon, join(dir, "out"), "--preview", join(dir, "preview"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.match(report.steps[0], /1 #29c5f6 → 1, 3 #005273 → 3, 4 #fa0a0a → \d+/);
  assert.match(report.notes[0], /index 4 #fa0a0a has no match in the buttons' palette/);
  assert.deepEqual(report.files.map((f) => f.path), ["res/graphics/c_gear/16.png"]);
  assert.deepEqual(report.previews.map((p) => p.caption), ["Boy", "Boy, pressed", "Girl", "Girl, pressed", "On Home (the boy's colors)"]);

  const wrong = join(dir, "big.png");
  fixture(wrong, 32, 32, "1");
  const refused = check("button_save", wrong, join(dir, "out2"));
  assert.ok(!refused.ok);
  assert.match(refused.errors[0], /must be 16 by 16, not 32 by 32/);

  writeFileSync(join(dir, "not.png"), "not a png");
  assert.ok(!check("button_edit", join(dir, "not.png"), join(dir, "out3")).ok);
});

test("the Map's land, background and vignette: their names choose them, the land is mixed over the background into the bottom layer, and the art, vignette and bottom layer share the page's budget", () => {
  const list = targets();
  const guess = (file: string) => guessTarget(file, list)?.name ?? null;
  assert.equal(guess("C-Gear-Map-bg.png"), "map_bg");
  assert.equal(guess("map_bg.png"), "map_bg");
  assert.equal(guess("C-Gear-Map-bkg.png"), "map_land");
  assert.equal(guess("C-Gear-Map-vignette.png"), "map_vignette");
  assert.equal(guess("map_vignette.png"), "map_vignette");
  assert.equal(guess("C-Gear-Map.png"), "map");
  assert.deepEqual(list.find((t) => t.name === "map_vignette")!.files, ["res/paperwhite2/cgear/map_vignette.png"]);
  assert.ok(!list.some((t) => t.name === "map_button"), "the old Fly button's cut is gone");

  const dir = scratch();
  // Scanlines every 4 pixels: the bottom layer's line and the total line name the three and the budget
  const lines = join(dir, "C-Gear-Map-bg.png");
  fixture(lines, 256, 192, "7 if y % 4 == 3 else 8");
  let report = check("map_bg", lines, join(dir, "out"), "--preview", join(dir, "preview"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.ok(report.checks.some((c) => /^The bottom layer \(map_land\.png mixed over map_bg\.png\): \d+ tiles, \d+ of 12 colours/.test(c)),
            report.checks.join("; "));
  assert.ok(report.checks.some((c) => /^Map together: \d+ \(map_art\.png\) \+ \d+ \(map_vignette\.png\) \+ \d+ \(map_land\.png over map_bg\.png\) = \d+ of 580 tiles/.test(c)),
            report.checks.join("; "));
  assert.deepEqual(report.files.map((f) => f.path), ["res/paperwhite2/cgear/map_bg.png"]);
  assert.ok(report.previews.some((p) => p.caption === "The touch screen"));

  // More colours than the bottom layer's 12: the least used merge into their nearest, said in the notes
  const many = join(dir, "many.png");
  fixture(many, 256, 192, "(x // 16) % 12 + 1", "[(0, 0, 0)] + [(i * 20 % 256, i * 67 % 256, i * 131 % 256) for i in range(1, 16)]");
  report = check("map_bg", many, join(dir, "out2"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.ok(report.notes.some((n) => /12 at most: the least used merged into their nearest/.test(n)), report.notes.join("; "));

  // The theme's colours can't be mixed when it builds: refused
  const theme = join(dir, "theme.png");
  fixture(theme, 256, 192, "13 if x < 8 else 8");
  report = check("map_bg", theme, join(dir, "out3"));
  assert.ok(!report.ok);
  assert.ok(report.errors.some((e) => /theme's colours 13-15/.test(e)), report.errors.join("; "));

  // A background as detailed as noise: over the page's total with the art and the vignette, refused, nothing written
  const noise = join(dir, "noise.png");
  fixture(noise, 256, 192, "hash((x, y)) % 12 + 1");
  report = check("map_bg", noise, join(dir, "out4"));
  assert.ok(!report.ok);
  assert.ok(report.errors.some((e) => /map_land\.png over map_bg\.png: \d+ different tiles, 580 at most/.test(e)), report.errors.join("; "));
  assert.equal(report.files.length, 0);
});

test("map_marks.png: 128 by 48; the first layout's 128 by 24 is made 48 with rows 24-47 empty", () => {
  const list = targets();
  const marks = list.find((t) => t.name === "map_marks")!;
  assert.ok(sizeFits(marks, [128, 48]) && sizeFits(marks, [128, 24]) && !sizeFits(marks, [128, 56]));
  const dir = scratch();
  const short = join(dir, "map_marks.png");
  fixture(short, 128, 24, "3 if x < 8 else 0");
  let report = check("map_marks", short, join(dir, "out"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.match(report.steps[0], /Made 48 high: rows 24-47 \(unused\) left empty/);
  const out = inspect(report.files[0].file, [0, 24, 128, 24]);
  assert.deepEqual([out.w, out.h, out.inside], [128, 48, [0]]);
  // The user's layout, drawn in rows 24-47: taken as it is (the game doesn't read them)
  const tall = join(dir, "tall.png");
  fixture(tall, 128, 48, "3 if y >= 24 and x < 64 else 0");
  report = check("map_marks", tall, join(dir, "out2"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.equal(report.steps.length, 0);
});

test("map_roamers.png: a cell for each trio (24 by 8 or 48 by 16) or each roamer; the user's 64 by 32 taken, its 8 by 8 row or its old silhouettes", () => {
  const list = targets();
  const roamers = list.find((t) => t.name === "map_roamers")!;
  for (const size of [[24, 8], [48, 16], [144, 16], [128, 16], [72, 8], [64, 8], [64, 32]] as [number, number][]) assert.ok(sizeFits(roamers, size), size.join("x"));
  assert.ok(!sizeFits(roamers, [64, 16]) && !sizeFits(roamers, [144, 8]));
  const dir = scratch();
  // The roamers' colours in 2-7, a white outline in 8 every roamer shares
  const colors = "[(0, 0, 0), (33, 33, 33), (255, 228, 75), (255, 71, 39), (33, 139, 251), (76, 193, 68), (119, 74, 197), (222, 109, 45), (248, 248, 248)]";
  for (const [w, h, cells, old] of [[24, 8, 3, false], [48, 16, 3, false], [144, 16, 9, false], [72, 8, 9, false], [128, 16, 8, false],
                                    [64, 32, 3, false], [64, 32, 0, true]] as const) {
    const png = join(dir, `roamers_${w}x${h}${old ? "_old" : ""}.png`);
    // The old sheet of the user's first roamers.png has nothing in its second row (y 16-31)
    fixture(png, w, h, old ? "1 if (x % 8) in (3, 4) and y < 16 else 0" : "1 if (x % 8) in (3, 4) else (8 if (x % 8) in (2, 5) else 0)", colors);
    const report = check("map_roamers", png, join(dir, `out_${w}x${h}${old ? "_old" : ""}`));
    assert.ok(report.ok, report.errors.join("; "));
    const cell = h === 32 ? 8 : h;
    const expected = cells ? `from ${cells} cells of ${cell} by ${cell}` : "from the old sheet's three silhouettes of 16 by 16";
    assert.ok(report.checks.some((c) => c.includes(`8 roamers' icons ${expected}, 8 palettes`)), report.checks.join("; "));
  }
  // Too few cells for the three trios, or a height that is no cell size: refused
  for (const [w, h] of [[32, 16], [48, 12]] as const) {
    const png = join(dir, `bad_${w}x${h}.png`);
    fixture(png, w, h, "1 if x == 3 else 0", colors);
    const run = spawnSync("python3", ["-I", join(ROOT, "tools/paperwhite2/cgear_pages.py"), "check", png, "--piece", "map_roamers"],
                          { cwd: ROOT, encoding: "utf8" });
    assert.notEqual(run.status, 0);
    assert.match(run.stderr + run.stdout, /must be 48 to 144 by 16 or 24 to 72 by 8/);
  }
});

test("the Map's Fly button's icon: matched to the buttons' palette, written into map_buttons.png, previewed on the Map", () => {
  const list = targets();
  const guess = (file: string) => guessTarget(file, list)?.name ?? null;
  assert.equal(guess("C-Gear-Map-fly.png"), "map_button_fly");
  assert.equal(guess("fly.png"), "map_button_fly");
  // The Local/Regional toggle was dropped (2026-12-04): no target takes its icons
  assert.ok(!list.some((t) => t.name === "map_button_toggle" || t.name === "map_button_region"));
  const fly = list.find((t) => t.name === "map_button_fly")!;
  assert.equal(fly.group, "button");
  assert.deepEqual(fly.files, ["res/paperwhite2/cgear/map_buttons.png"]);

  const dir = scratch();
  const icon = join(dir, "fly.png");
  fixture(icon, 16, 16, "3 if abs(x - 7) + abs(y - 7) < 5 else 0", "[(0, 0, 0), (41, 197, 246), (16, 139, 180), (0, 82, 115)]");
  const report = check("map_button_fly", icon, join(dir, "out"), "--preview", join(dir, "preview"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.deepEqual(report.files.map((f) => f.path), ["res/paperwhite2/cgear/map_buttons.png"]);
  assert.deepEqual(report.previews.map((p) => p.caption), ["Boy", "Boy, pressed", "Girl", "Girl, pressed", "On the Map page (the boy's colors)"]);
  // The sheet is the Fly icon alone, 16 by 16
  const out = inspect(report.files[0].file, [0, 0, 16, 16]);
  assert.deepEqual([out.w, out.h, out.inside], [16, 16, [0, 3]]);
  const wrong = join(dir, "wrong.png");
  fixture(wrong, 32, 32, "0");
  assert.ok(!check("map_button_fly", wrong, join(dir, "out2")).ok);
});

test("a Home marker's label: its name chooses it, its colors are matched to the label's row, all ten skins written", () => {
  const list = targets();
  const guess = (file: string) => guessTarget(file, list)?.name ?? null;
  assert.equal(guess("Medals-label.png"), "label_green");
  assert.equal(guess("map-label.png"), "label_purple");
  assert.equal(guess("C-Gear-Map.png"), "map");
  const green = list.find((t) => t.name === "label_green")!;
  assert.equal(green.group, "label");
  assert.deepEqual(green.sizes, [[32, 16]]);
  assert.deepEqual(list.find((t) => t.name === "label_red")!.sizes, [[48, 16]]);
  assert.equal(green.files.length, 10);

  const dir = scratch();
  const label = join(dir, "label.png");
  // A box in colours unlike the label's own: they are matched to the nearest of its row
  fixture(label, 32, 16, "0 if y < 4 or y > 12 else 1 if x in (0, 31) or y in (4, 12) else 2",
          "[(0, 0, 0), (20, 20, 20), (90, 230, 80)]");
  const report = check("label_green", label, join(dir, "out"), "--preview", join(dir, "preview"));
  assert.ok(report.ok, report.errors.join("; "));
  assert.equal(report.files.length, 10);
  assert.deepEqual(report.previews.map((p) => p.caption), ["Boy (first skin)", "Girl (first skin)", "The label"]);
  const wrong = join(dir, "wrong.png");
  fixture(wrong, 48, 16, "0");
  assert.ok(!check("label_green", wrong, join(dir, "out2")).ok);
});
