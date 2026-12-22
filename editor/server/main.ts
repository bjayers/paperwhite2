// The editor's server: serves the page and an API over the checkout this folder sits in. It listens on this computer
// only. Start it with `npm start` in editor/ (or ./start.sh), then open the address it prints in Edge.

import { execFile } from "node:child_process";
import { createReadStream, existsSync, globSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { createServer, type IncomingMessage, type ServerResponse } from "node:http";
import { basename, extname, join, resolve, sep } from "node:path";
import { fileText, parseJson, setIn, JsonSyntaxError } from "../shared/json.ts";
import { splitSchemaId } from "../shared/schema.ts";
import { SPECIES_FLAVOURS, speciesFileProblem } from "../shared/berryFlavours.ts";
import { WRITE_HEADER, type CGearArtCheck, type CGearArtTarget, type DataFile, type ItemIconCheck, type TypeIconCheck,type SpriteSheet, type ProjectInfo, type SaveRequest, type SaveResult, type ServerEvent } from "../shared/api.ts";
import { Builder } from "./build.ts";
import { narcMember } from "./narc.ts";
import { Git } from "./git.ts";
import { editGlbFaces, moveGlbFaces, pasteGlbFaces, setGlbProps, type FaceEdits, type FaceSet, type GlbProp } from "./glb.ts";
import { Project, versionOf } from "./project.ts";
import { Python, pythonFor } from "./python.ts";
import { loadSettings } from "./settings.ts";
import { readRomOptions, writeRomOptions } from "./romOptions.ts";
import { RefIndex } from "./refs.ts";
import { UsageCache } from "./usage.ts";
import { removable, weatherCalendarLimit } from "./weather.ts";
import { BEFORE_REMAP, beforeRemapPaths, generateIcon, markSprite, newSheet, saveSprite } from "./spriteEditor.ts";

// The checkout this folder is in; PAPERWHITE_ROOT points it at another, as the tests do with a scratch copy.
const ROOT = resolve(process.env.PAPERWHITE_ROOT ?? join(import.meta.dirname, "../.."));
const DIST = resolve(import.meta.dirname, "../dist");
const DEV = process.argv.includes("--dev");

const settings = loadSettings();
const started = Date.now();
const WEATHER_CALENDAR_LIMIT = weatherCalendarLimit(ROOT);
const project = new Project(ROOT);
const python = new Python(ROOT);
const usage = new UsageCache(ROOT);
// The flags' and variables' uses at once, for the script cards (server/refs.ts), over the build's constants
let refConstants: { from: Record<string, number>; map: Map<string, number> } | null = null;
const refs = new RefIndex(ROOT, () => {
  const from = python.constants();
  if (refConstants?.from !== from) refConstants = { from, map: new Map(Object.entries(from)) };
  return refConstants.map;
});
// (read at start, so the first card that asks has its answer at once)
setTimeout(() => { try { refs.summary(); } catch { /* asked again later */ } }, 1500).unref();
const git = new Git(ROOT);
const clients = new Set<ServerResponse>();
const builder = new Builder(ROOT, (line) => send({ type: "build-line", line }), (state) => {
  send({ type: "build", state: { ...state, lines: [] } });
  if (!state.running) send({ type: "git" });
});

function send(event: ServerEvent) {
  const data = `data: ${JSON.stringify(event)}\n\n`;
  for (const client of clients) client.write(data);
}

// One "git" event for a burst of writes (a save of several files, a dialog's checks)
let gitTimer: NodeJS.Timeout | undefined;
function gitMayHaveChanged() {
  clearTimeout(gitTimer);
  gitTimer = setTimeout(() => send({ type: "git" }), 300);
}

project.onChange((paths, typesChanged) => {
  send({ type: "files", paths });
  if (typesChanged) send({ type: "types" });
  send({ type: "git" });
});
project.watch();

// The constants come from generated/ and include/constants/; reread them when those change (checked by polling,
// as res/ is: see Project).
function constantsStamp(): string {
  const parts: string[] = [];
  for (const folder of ["generated", "include/constants"]) {
    const path = join(ROOT, folder);
    if (!existsSync(path)) continue;
    for (const name of readdirSync(path, { recursive: true }) as string[]) {
      const stat = statSync(join(path, name));
      if (stat.isFile()) parts.push(`${name}:${stat.mtimeMs}:${stat.size}`);
    }
  }
  return parts.sort().join("|");
}
let constantsSeen = constantsStamp();
setInterval(() => {
  const now = constantsStamp();
  if (now === constantsSeen) return;
  constantsSeen = now;
  python.invalidate();
  send({ type: "constants" });
}, 3000).unref();

// ---------------------------------------------------------------- Routes

type Handler = (req: IncomingMessage, res: ServerResponse, url: URL) => Promise<void> | void;

const routes: Record<string, Handler> = {
  "GET /api/project": (_req, res) => {
    const info: ProjectInfo = {
      name: "Paper White 2",
      root: ROOT,
      types: project.types(),
      otherFiles: project.otherCount(),
      settings: { buildCommand: settings.buildCommand, commitEnabled: settings.commitEnabled },
    };
    json(res, info);
  },
  "GET /api/entries": (_req, res, url) => json(res, project.entries(url.searchParams.get("schema") ?? "")),
  "GET /api/search": (_req, res, url) => json(res, project.search(url.searchParams.get("q") ?? "")),
  "GET /api/file": (_req, res, url) => {
    const path = project.checkPath(url.searchParams.get("path") ?? "");
    if (!path || !existsSync(project.abs(path))) return error(res, 404, "No such file under res/");
    json(res, project.read(path));
  },
  // Every file of a kind of data in one answer, optionally with only some top-level keys: for modules that read a
  // whole folder (the Encounter Editor reads every species). A file that isn't valid JSON is left out.
  "GET /api/data": (_req, res, url) => {
    const keys = url.searchParams.get("keys")?.split(",").filter(Boolean) ?? null;
    const files: DataFile[] = [];
    for (const { path } of project.entries(url.searchParams.get("schema") ?? "")) {
      let data: Record<string, unknown>;
      try {
        // Read directly: these files aren't open in a tab, so the poller needn't watch them
        data = JSON.parse(readFileSync(project.abs(path), "utf8"));
      } catch {
        continue;
      }
      if (keys) data = pick(data, keys);
      files.push({ path, data });
    }
    json(res, files);
  },
  // The lines of files under res/ or src/ matching a regular expression, for modules that read sources that aren't
  // JSON (the scripts, a table in C): ?glob=res/field/scripts/*.s&pattern=… gives each match's file, line and text.
  // It only reads.
  "GET /api/scan": (_req, res, url) => {
    const glob = url.searchParams.get("glob") ?? "";
    let pattern: RegExp;
    try {
      pattern = new RegExp(url.searchParams.get("pattern") ?? "");
    } catch (e) {
      return error(res, 400, (e as Error).message);
    }
    if (!/^(res|src|include)\//.test(glob) || glob.includes("..")) return error(res, 400, "Scan files under res/, src/ or include/ only");
    // ?flags=i matches without case
    if (url.searchParams.get("flags") === "i") pattern = new RegExp(pattern.source, "i");
    const limit = Number(url.searchParams.get("limit") ?? 0) || Infinity;
    const found: { path: string; line: number; text: string }[] = [];
    for (const path of globSync(glob, { cwd: ROOT })) {
      const lines = readFileSync(project.abs(path), "utf8").split("\n");
      lines.forEach((text, i) => {
        if (found.length < limit && pattern.test(text)) found.push({ path, line: i + 1, text });
      });
    }
    json(res, found);
  },
  // The paths of the files under res/ that a glob names (?glob=res/**/*.pal), sorted, for modules that browse files
  // that aren't data, such as the Palette Editor's palettes. It only reads.
  "GET /api/list": (_req, res, url) => {
    const glob = url.searchParams.get("glob") ?? "";
    if (!glob.startsWith("res/") || glob.includes("..")) return error(res, 400, "List files under res/ only");
    json(res, globSync(glob, { cwd: ROOT }).map((p) => p.split(sep).join("/")).sort());
  },
  // A member of the game's font archive (a/0/2/3, ARCID_FONT: the fonts 0 to 4 and their palettes 5 to 7), for the
  // text box preview. The archive isn't in res/: it is read from the user's own extracted ROM (extract/), or the
  // build's copy of it, and only shown, never written or committed.
  "GET /api/font": (_req, res, url) => {
    const member = Number(url.searchParams.get("member") ?? "0");
    if (!Number.isInteger(member) || member < 0 || member > 7) return error(res, 400, "A member from 0 to 7");
    const source = ["extract/w2_us/files/a/0/2/3", "build/w2_us/files/a/0/2/3"].map((p) => join(ROOT, p)).find(existsSync);
    if (!source) return error(res, 404, "The game's font isn't here: extract the ROM first (extract/w2_us)");
    const data = narcMember(readFileSync(source), member);
    if (!data) return error(res, 404, "No such member");
    res.writeHead(200, { "Content-Type": "application/octet-stream", "Cache-Control": "max-age=3600" });
    res.end(data);
  },
  // An image under res/, such as a Pokémon's icon, for modules to show.
  "GET /api/asset": (_req, res, url) => {
    const path = project.checkPath(url.searchParams.get("path") ?? "");
    // (images, and the Pokémon's cries for the Pokémon Editor's player)
    if (!path || ![".png", ".wav"].includes(extname(path)) || !existsSync(project.abs(path))) return error(res, 404, "No such image under res/");
    res.writeHead(200, { "Content-Type": extname(path) === ".wav" ? "audio/wav" : "image/png", "Cache-Control": "no-cache" });
    createReadStream(project.abs(path)).pipe(res);
  },
  // A 2D screen of res/graphics drawn as the DS would (server/python/screen.py): ?chars=…png&screen=…nscr&palette=…pal
  "GET /api/screen": (_req, res, url) => {
    const files = ["chars", "screen", "palette"].map((k) => project.checkPath(url.searchParams.get(k) ?? ""));
    if (files.some((f) => !f || !existsSync(project.abs(f)))) return error(res, 404, "No such graphics under res/");
    const image = python.screen(files[0]!, files[1]!, files[2]!);
    res.writeHead(200, { "Content-Type": "image/png", "Cache-Control": "no-cache" });
    res.end(image);
  },
  // The town map as the Pokédex's area page draws it, and its places' highlight shapes (server/python/town_map.py)
  "GET /api/town-map": (_req, res) => {
    let json: Buffer;
    try {
      json = python.townMap();
    } catch (e) {
      return error(res, 500, `The town map could not be drawn: ${(e as Error).message}`);
    }
    res.writeHead(200, { "Content-Type": "application/json", "Cache-Control": "no-cache" });
    res.end(json);
  },
  // A screen of an art target (res/paperwhite2/art/targets.json) as an indexed PNG in its palette, to draw over
  "GET /api/art/render": async (_req, res, url) => {
    const [target, screen] = ["target", "screen"].map((k) => url.searchParams.get(k) ?? "");
    if (!/^[a-z0-9_]+$/.test(target) || !/^[a-z0-9_]+$/.test(screen)) return error(res, 400, "Name a target and a screen");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-art-"));
    try {
      const out = join(dir, "screen.png");
      const run = await python.art(["render", target, screen, out]);
      if (run.code !== 0) return error(res, 400, run.stderr.trim().split("\n").pop() ?? "Not rendered");
      res.writeHead(200, { "Content-Type": "image/png", "Cache-Control": "no-cache" });
      res.end(readFileSync(out));
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // Art for some of a target's screens ({ target, images: { screen: base64 PNG }, write }): the converter's report
  // and each screen as the DS would show it; with write and no problems, the target's files are replaced
  "POST /api/art/convert": async (req, res) => {
    const body = (await readJson(req)) as { target: string; images: Record<string, string>; write?: boolean };
    if (!/^[a-z0-9_]+$/.test(body.target ?? "")) return error(res, 400, "Name a target");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-art-"));
    try {
      const args = ["convert", body.target];
      for (const [screen, data] of Object.entries(body.images ?? {})) {
        if (!/^[a-z0-9_]+$/.test(screen)) return error(res, 400, "Bad screen name");
        const path = join(dir, `${screen}.png`);
        writeFileSync(path, Buffer.from(data, "base64"));
        args.push(`${screen}=${path}`);
      }
      args.push("--preview", join(dir, "preview"));
      if (body.write) args.push("--write");
      const run = await python.art(args);
      let report: Record<string, unknown>;
      try {
        report = JSON.parse(run.stdout);
      } catch {
        return error(res, 400, run.stderr.trim().split("\n").pop() || "The converter failed");
      }
      const previews: Record<string, string> = {};
      const previewDir = join(dir, "preview");
      if (existsSync(previewDir)) for (const name of readdirSync(previewDir)) previews[name.replace(/\.png$/, "")] = readFileSync(join(previewDir, name)).toString("base64");
      json(res, { report, previews });
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // The C-Gear's background pictures (res/paperwhite2/cgear_pictures/, tools/paperwhite2/cgear_pictures.py): a PNG
  // or a .cgb skin ({ name, file, data: base64 }) converted by the build's own tool and added to the list
  "POST /api/cgear-pictures/import": async (req, res) => {
    const body = (await readJson(req)) as { name: string; file: string; data: string };
    if (!/^[a-z0-9_]+$/.test(body.name ?? "")) return error(res, 400, "Name it with lowercase letters, digits and _");
    const ext = extname(body.file ?? "").toLowerCase();
    if (ext !== ".png" && ext !== ".cgb") return error(res, 400, "Import a .png or a .cgb file");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-cgear-"));
    try {
      const path = join(dir, `picture${ext}`);
      writeFileSync(path, Buffer.from(body.data ?? "", "base64"));
      const run = await python.tool(CGEAR_PICTURES_TOOL, ["import", path, body.name]);
      if (run.code !== 0) return error(res, 400, run.stderr.trim().split("\n").pop()?.replace(/^cgear_pictures\.py: /, "") || "Not imported");
      json(res, { message: run.stdout.trim() });
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // The C-Gear's art imports (tools/paperwhite2/cgear_import.py): each page's working file, the marks, the grid and
  // Home's six side buttons' icons
  "GET /api/cgear-art/targets": async (_req, res) => json(res, await cgearArtTargets()),
  // A PNG checked as a target ({ target, data?: base64 PNG, write? }; without data, the files as they are): the tool's
  // steps (Party's slot cut out, the marks cropped, an icon's colors matched), checks and previews; with write and a
  // PNG that passes, the files written, and their bytes before for Undo
  "POST /api/cgear-art/check": async (req, res) => {
    const body = (await readJson(req)) as { target: string; data?: string; write?: boolean };
    const target = (await cgearArtTargets()).find((t) => t.name === body.target);
    if (!target) return error(res, 404, "No such C-Gear target");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-cgear-art-"));
    try {
      const args = ["check", target.name, "--preview", join(dir, "preview")];
      if (body.data !== undefined) {
        writeFileSync(join(dir, "import.png"), Buffer.from(body.data, "base64"));
        args.push("--png", join(dir, "import.png"), "--out", join(dir, "out"));
      }
      const report = await cgearArtRun(args);
      if (!report) return error(res, 500, "cgear_import.py failed");
      json(res, await cgearArtResult(target, report, !!body.write && report.ok));
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // A target's files put back ({ target, files?: { path: base64 } }): Undo's contents (only the target's files), or
  // without them the last commit's (a Home button: its icon from the last commit's 16.png, the other buttons kept; a
  // marker's label: its tiles from the last commit's 19.png into every skin's sheet, the rest kept)
  "POST /api/cgear-art/restore": async (req, res) => {
    const body = (await readJson(req)) as { target: string; files?: Record<string, string> };
    const target = (await cgearArtTargets()).find((t) => t.name === body.target);
    if (!target) return error(res, 404, "No such C-Gear target");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-cgear-art-"));
    try {
      const contents: Record<string, Buffer> = {};
      if (body.files) {
        for (const [path, data] of Object.entries(body.files)) {
          if (!target.files.includes(path)) return error(res, 400, `${path} isn't one of ${target.title}'s files`);
          contents[path] = Buffer.from(data, "base64");
        }
      } else if (target.group === "label") {
        // Only the label: from the last commit's first skin sheet, into every skin's as they are now
        writeFileSync(join(dir, "19.png"), await git.show("HEAD", target.files[0]));
        const report = await cgearArtRun(["check", target.name, "--sheet", dir, "--out", join(dir, "out")]);
        if (!report?.ok) return error(res, 400, report?.errors.join("; ") || "cgear_import.py failed");
        for (const file of report.files) contents[file.path] = readFileSync(file.file);
      } else if (target.group === "button") {
        writeFileSync(join(dir, "head.png"), await git.show("HEAD", target.files[0]));
        const report = await cgearArtRun(["check", target.name, "--sheet", join(dir, "head.png"), "--out", join(dir, "out")]);
        if (!report?.ok) return error(res, 400, report?.errors.join("; ") || "cgear_import.py failed");
        for (const file of report.files) contents[file.path] = readFileSync(file.file);
      } else {
        for (const path of target.files) contents[path] = await git.show("HEAD", path);
      }
      const previous: Record<string, string> = {};
      for (const [path, data] of Object.entries(contents)) {
        const old = readFileSync(project.abs(path));
        if (old.equals(data)) continue;
        previous[path] = old.toString("base64");
        await project.writeAtomic(path, data);
      }
      const report = await cgearArtRun(["check", target.name, "--preview", join(dir, "preview")]);
      if (!report) return error(res, 500, "cgear_import.py failed");
      const result = await cgearArtResult(target, report, false);
      json(res, { ...result, files: Object.keys(previous), written: Object.keys(previous).length > 0, previous });
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // The pictures' order ({ pictures: [names] }), which the help button cycles: the same names, rearranged
  "PUT /api/cgear-pictures/order": async (req, res) => {
    const body = (await readJson(req)) as { pictures: string[] };
    const current = cgearPictures();
    const next = body.pictures ?? [];
    if (next.length !== current.length || [...next].sort().join() !== [...current].sort().join())
      return error(res, 400, "The order must have the same pictures");
    writeCgearPictures(next);
    json(res, { pictures: next });
  },
  "DELETE /api/cgear-pictures": (_req, res, url) => {
    const name = url.searchParams.get("name") ?? "";
    const current = cgearPictures();
    if (!current.includes(name)) return error(res, 404, "No such picture");
    writeCgearPictures(current.filter((n) => n !== name));
    const png = project.abs(`${CGEAR_PICTURES_DIR}/${name}.png`);
    if (existsSync(png)) rmSync(png);
    json(res, { pictures: current.filter((n) => n !== name) });
  },
  // The sprite sheets that build tools pack whole (SPRITE_SHEETS below), such as the Pokédex Area page's icons
  "GET /api/sprite-sheets": async (_req, res) => json(res, await spriteSheets()),
  // A sheet checked by its tool ({ name, data?: base64 PNG, palette?: ["#rrggbb" x 16], write? }; without data, the
  // sheet in res/): the tool's message, whether it packs, its preview and, for a sheet with a palette, its colors;
  // with write and a sheet that packs, the PNG (as the tool makes it, for a sheet whose tool does) replaces the
  // sheet's file
  "POST /api/sprite-sheets/check": async (req, res) => {
    const body = (await readJson(req)) as { name: string; data?: string; palette?: string[]; write?: boolean };
    const sheet = (await spriteSheets()).find((s) => s.name === body.name);
    if (!sheet) return error(res, 404, "No such sprite sheet");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-sheet-"));
    try {
      const path = body.data === undefined ? project.abs(sheet.path) : join(dir, "sheet.png");
      if (body.data !== undefined) writeFileSync(path, Buffer.from(body.data, "base64"));
      const preview = join(dir, "preview.png");
      const output = join(dir, "output.png");
      const info = join(dir, "info.json");
      const args = ["check", path, ...(sheet.toolArgs ?? []), "--preview", preview];
      if (sheet.palette) {
        args.push("--output", output, "--info", info);
        if (body.palette) args.push("--palette", body.palette.join(","));
      }
      const run = await python.tool(sheet.tool, args);
      const ok = run.code === 0;
      const message = (ok ? run.stdout : run.stderr).trim().split("\n").pop()?.replace(/^[a-z_]+\.py: /, "") ?? "";
      let written = false;
      if (ok && body.write && (body.data !== undefined || body.palette)) {
        await project.writeAtomic(sheet.path, readFileSync(sheet.palette ? output : path));
        written = true;
      }
      const facts = ok && existsSync(info) ? (JSON.parse(readFileSync(info, "utf8")) as { colors: string[]; pixels?: string }) : undefined;
      json(res, { ok, message, written, preview: existsSync(preview) ? readFileSync(preview).toString("base64") : null,
        colors: facts?.colors, pixels: sheet.tierColors ? facts?.pixels : undefined });
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // Every item's icon and palette files as the hack's build gives them (item_icons.py), the hack's items first
  "GET /api/item-icons": async (_req, res) => {
    const run = await python.itemIcons(["list"]);
    if (run.code !== 0) return error(res, 500, run.stderr.trim() || "item_icons.py failed");
    json(res, JSON.parse(run.stdout));
  },
  // A PNG checked as an item's icon ({ item, data: base64 PNG, write? }): whether it makes one and its preview; with
  // write and an icon that it makes, its icon and palette replace the item's files (shared ones for every item)
  "POST /api/item-icons/check": async (req, res) => {
    const body = (await readJson(req)) as { item: string; data: string; write?: boolean };
    if (!/^ITEM_[A-Z0-9_]+$/.test(body.item ?? "")) return error(res, 400, "No such item");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-item-icon-"));
    try {
      const png = join(dir, "import.png");
      writeFileSync(png, Buffer.from(body.data ?? "", "base64"));
      const run = await python.itemIcons(["check", body.item, png, ...(body.write ? [dir] : [])]);
      if (run.code !== 0) return error(res, 400, run.stderr.trim().split("\n").pop() || "item_icons.py failed");
      const result = JSON.parse(run.stdout) as ItemIconCheck & { iconPath?: string; palettePath?: string };
      if (body.write && result.ok && result.iconPath && result.palettePath) {
        await project.writeAtomic(result.iconPath, readFileSync(join(dir, "icon.png")));
        await project.writeAtomic(result.palettePath, readFileSync(join(dir, "icon.pal")));
        result.written = true;
      }
      json(res, { ok: result.ok, message: result.message, written: result.written, preview: result.preview });
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // The type labels, their palette rows and the move buttons' palettes (type_icons.py)
  "GET /api/type-icons": async (_req, res) => {
    const run = await python.typeIcons(["list"]);
    if (run.code !== 0) return error(res, 500, run.stderr.trim().split("\n").pop() || "type_icons.py failed");
    json(res, JSON.parse(run.stdout));
  },
  // A label (?type=ID) or the sheet of all of them (?type=sheet) as an indexed PNG, to draw over
  "GET /api/type-icons/export": async (_req, res, url) => {
    const type = url.searchParams.get("type") ?? "";
    if (!/^(sheet|\d{1,3})$/.test(type)) return error(res, 400, "A type's ID, or sheet");
    const run = await python.typeIcons(type === "sheet" ? ["export-sheet"] : ["export", type]);
    if (run.code !== 0) return error(res, 400, run.stderr.trim().split("\n").pop() || "type_icons.py failed");
    res.writeHead(200, { "Content-Type": "image/png", "Cache-Control": "no-cache" });
    res.end(Buffer.from(run.stdout.trim(), "base64"));
  },
  // A PNG checked as a type's label ({ type: ID, data: base64 }) or as the sheet of all of them ({ type: "sheet" });
  // with write and a PNG that fits, the labels with other pixels and the palette are written over their files
  "POST /api/type-icons/check": async (req, res) => {
    const body = (await readJson(req)) as { type: number | "sheet"; data: string; write?: boolean };
    if (body.type !== "sheet" && !Number.isInteger(body.type)) return error(res, 400, "A type's ID, or sheet");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-type-icons-"));
    try {
      const png = join(dir, "import.png");
      writeFileSync(png, Buffer.from(body.data ?? "", "base64"));
      const out = join(dir, "out");
      mkdirSync(out);
      const args = body.type === "sheet" ? ["check-sheet", png] : ["check-label", String(body.type), png];
      const run = await python.typeIcons(body.write ? [...args, out] : args);
      if (run.code !== 0) return error(res, 400, run.stderr.trim().split("\n").pop() || "type_icons.py failed");
      const result = JSON.parse(run.stdout) as TypeIconCheck;
      if (body.write && result.ok) {
        for (const file of result.files) await project.writeAtomic(file, readFileSync(join(out, basename(file))));
        result.written = result.files.length > 0;
      }
      json(res, result);
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  "GET /api/constants": (_req, res) => json(res, python.constants()),
  "GET /api/constant-lists": (_req, res) => json(res, python.constantLists()),
  // The comments of include/constants/'s #defines of a prefix ("MOVE_QUALITY_INFLICT": "Inflicts a condition, as
  // Thunder Wave"), for pickers to explain their choices
  "GET /api/constant-notes": (_req, res, url) => {
    const prefix = url.searchParams.get("prefix") ?? "";
    if (!/^[A-Z][A-Z0-9_]*_$/.test(prefix)) return error(res, 400, "Give a constants' prefix, as MOVE_QUALITY_");
    const notes: Record<string, string> = {};
    const folder = join(ROOT, "include/constants");
    for (const name of readdirSync(folder).filter((n) => n.endsWith(".h")).sort()) {
      for (const m of readFileSync(join(folder, name), "utf8").matchAll(/^#define\s+([A-Z][A-Z0-9_]*)\b[^\n]*?\/\/\s*(.+)$/gm))
        if (m[1].startsWith(prefix)) notes[m[1]] = m[2].trim();
    }
    json(res, notes);
  },
  // How many zones the weather calendar's table holds (the packer's CALENDAR_ZONE_MAX, read at start)
  "GET /api/weather-calendar/limit": (_req, res) => json(res, WEATHER_CALENDAR_LIMIT),
  // Every flag or variable with its name, status, uses and documentation (server/usage.ts); again=1 runs the tools again
  "GET /api/usage": async (_req, res, url) => {
    const kind = url.searchParams.get("kind");
    if (kind !== "flags" && kind !== "vars") return error(res, 400, "Ask for flags or vars");
    try {
      json(res, await usage.get(kind, url.searchParams.get("again") === "1"));
    } catch (e) {
      error(res, 500, (e as Error).message);
    }
  },
  // Every flag's and variable's count of uses, without the script being edited (?file=…&script=N), from the index
  "GET /api/refs/summary": (_req, res, url) => {
    const file = url.searchParams.get("file");
    const script = Number(url.searchParams.get("script"));
    json(res, refs.summary(file && script ? { file, script } : undefined));
  },
  // One flag's or variable's uses: ?kind=flag|var&n=…
  "GET /api/refs": (_req, res, url) => {
    const kind = url.searchParams.get("kind");
    const n = Number(url.searchParams.get("n"));
    if ((kind !== "flag" && kind !== "var") || !Number.isInteger(n)) return error(res, 400, "Ask for a flag or a var by its number");
    json(res, refs.uses(kind, n));
  },
  "PUT /api/file": async (req, res) => {
    const body = (await readJson(req)) as SaveRequest;
    const path = project.checkPath(body.path);
    if (!path) return error(res, 400, "Only files under res/ can be saved");
    const exists = existsSync(project.abs(path));
    if (exists && body.baseVersion !== null) {
      const current = project.read(path);
      if (current.version !== body.baseVersion) return json(res, { ok: false, reason: "conflict", current } satisfies SaveResult);
    }
    if (path.endsWith(".json")) {
      try {
        parseJson(body.text);
      } catch (e) {
        const message = e instanceof JsonSyntaxError ? `Not valid JSON: ${e.message}` : String(e);
        return json(res, { ok: false, reason: "invalid", message } satisfies SaveResult);
      }
    }
    // Paper White 2: the rule the species' flavours schema can't say (the disliked flavour is not a liked one)
    if (path === SPECIES_FLAVOURS) {
      const problem = speciesFileProblem(parseJson(body.text));
      if (problem) return json(res, { ok: false, reason: "invalid", message: problem } satisfies SaveResult);
    }
    const schema = path.endsWith(".schema.json") ? null : project.schemaFor(path, body.text);
    const schemaFile = schema ? splitSchemaId(schema).file : null;
    if (schema && !existsSync(project.abs(schemaFile!)))
      return json(res, { ok: false, reason: "invalid", message: `Its schema ${schema} doesn't exist` } satisfies SaveResult);
    let invalid: string | null = null;
    try {
      // The build's own check runs on the new text before it replaces the file.
      await project.writeAtomic(path, body.text, async (temp) => {
        if (!schema) return;
        const { fragment } = splitSchemaId(schema);
        const checked = await python.validate(temp, project.abs(schemaFile!) + (fragment ? `#${fragment}` : ""));
        if (!checked.ok) {
          invalid = (checked.error ?? "Invalid").replace(temp, path).replace(project.rel(temp), path);
          throw new Error(invalid);
        }
      });
    } catch (e) {
      if (invalid) return json(res, { ok: false, reason: "invalid", message: invalid } satisfies SaveResult);
      return error(res, 500, (e as Error).message);
    }
    refs.touched(path);
    json(res, { ok: true, version: versionOf(body.text) } satisfies SaveResult);
  },
  // Writes a map chunk's props (the Overworld Editor's buildings) into its GLB's prop nodes, which the build packs
  "PUT /api/glb-props": async (req, res) => {
    const body = (await readJson(req)) as { path: string; props: GlbProp[] };
    const path = project.checkPath(body.path ?? "");
    if (!path || !/^res\/field\/maps\/models\/[a-z0-9_]+\/model\.glb$/.test(path) || !existsSync(project.abs(path)))
      return error(res, 400, "Name a map model's model.glb");
    const props = body.props ?? [];
    const finite = (v: unknown, n: number) => Array.isArray(v) && v.length === n && v.every((x) => typeof x === "number" && Number.isFinite(x));
    if (!props.every((p) => Number.isInteger(p.id) && p.id >= 0 && p.id <= 65535 && finite(p.translation, 3) && finite(p.rotation, 4)))
      return error(res, 400, "Each prop needs an ID from 0 to 65535, a translation and a rotation");
    try {
      await project.writeAtomic(path, setGlbProps(readFileSync(project.abs(path)), props));
    } catch (e) {
      return error(res, 500, (e as Error).message);
    }
    json(res, { ok: true });
  },
  // Removes a data file that a specialty editor no longer needs: only a species' encounter file (one taken out of
  // the wild) or a zone's weather calendar (the Weather Editor's Remove), so nothing else can be removed from here
  "DELETE /api/file": (_req, res, url) => {
    const path = project.checkPath(url.searchParams.get("path") ?? "");
    if (!path || !removable(path)) return error(res, 403, "Not a file that can be removed");
    if (existsSync(project.abs(path))) rmSync(project.abs(path));
    json(res, { removed: true });
  },
  "PUT /api/glb-faces": async (req, res) => {
    // Faces deleted or retextured in a map model's GLB; where the draw calls change, its data.json gains "written" (and
    // the area's texture set where it had none), since only the whole-model writer can pack those
    const body = (await readJson(req)) as { path: string; edits: FaceEdits; textureSet?: string };
    const path = mapModelGlb(body.path);
    if (!path) return error(res, 400, "Name a map model's model.glb");
    const { glb, drawCallsChanged } = editGlbFaces(readFileSync(project.abs(path)), body.edits ?? {});
    let written = false;
    if (drawCallsChanged) {
      const dataPath = path.replace(/model\.glb$/, "data.json");
      let data = parseJson(readFileSync(project.abs(dataPath), "utf8"));
      const plain = data as Map<string, unknown>;
      if (plain.get("texture_set") === null) {
        if (!body.textureSet) return error(res, 400, "The model has no texture set: choose the zone's area first");
        data = setIn(data, ["texture_set"], body.textureSet);
      }
      if (plain.get("written") !== true) {
        data = setIn(data, ["written"], true);
        await project.writeAtomic(dataPath, fileText(data));
      } else if (plain.get("texture_set") === null) await project.writeAtomic(dataPath, fileText(data));
      written = true;
    }
    await project.writeAtomic(path, glb);
    json(res, { ok: true, written });
  },
  "PUT /api/glb-paste": async (req, res) => {
    // Faces of one map model's GLB copied into another's, moved by an offset; the target is then written whole
    const b = (await readJson(req)) as { target: string; source: string; faces: FaceSet[] | "all"; offset: [number, number, number]; textureSet: string };
    const target = mapModelGlb(b.target), source = mapModelGlb(b.source) ?? libraryObjectGlb(b.source);
    if (!target || !source || !(Array.isArray(b.faces) || b.faces === "all") || !Array.isArray(b.offset) || b.offset.length !== 3 || !b.offset.every(Number.isFinite)
        || !/^[a-z0-9_]+$/.test(b.textureSet ?? ""))
      return error(res, 400, "Name the two map models, the faces, the offset and the target's texture set");
    const { glb, pngs, faces } = pasteGlbFaces(readFileSync(project.abs(target)), readFileSync(project.abs(source)), b.faces, b.offset, b.textureSet);
    await markWritten(target, b.textureSet);
    await project.writeAtomic(target, glb);
    json(res, { ok: true, pngs, faces });
  },
  "POST /api/texture-imports": async (req, res) => {
    // Textures of one map texture set added to others (their imports.json, and a copy of the PNG beside theirs)
    const b = (await readJson(req)) as { sets: string[]; textures: string[] };
    const folder = /^[a-z0-9_]+$/;
    if (!Array.isArray(b.sets) || !b.sets.every((x) => folder.test(x)) || !Array.isArray(b.textures)
        || !b.textures.every((t) => /^[a-z0-9_]+\/[a-z0-9_.]+\.png$/i.test(t)))
      return error(res, 400, "Name the sets and the textures, as <set>/<png>");
    const result = await importTextures(b.sets, b.textures);
    if ("error" in result) return error(res, 400, result.error);
    json(res, { added: result.added });
  },
  "POST /api/grass-import": async (req, res) => {
    // A grass kind's textures added to the texture sets that lack them, each from a set of its season
    // (tools/paperwhite2/map_grass.py donors), so the kind can be painted in an area vanilla has none of it in
    const b = (await readJson(req)) as { kind: string; sets: string[] };
    if (!/^[A-Za-z]$/.test(b.kind ?? "") || !Array.isArray(b.sets) || !b.sets.every((x) => /^[a-z0-9_]+$/.test(x)))
      return error(res, 400, "Name the grass kind and the sets");
    const found = await runTool("tools/paperwhite2/map_grass.py", ["donors", b.kind, ...b.sets]);
    if (!found.ok) return error(res, 500, found.output || "Finding the textures failed");
    const donors = JSON.parse(found.output.trim().split("\n").pop() ?? "{}") as Record<string, string>;
    const kinds = (JSON.parse(readFileSync(project.abs("res/paperwhite2/map_grass/grass.json"), "utf8")) as { kinds: {
      key: string; blades?: { texture: string }[]; volume?: { top: string; side: string } }[] }).kinds;
    const kind = kinds.find((k) => k.key === b.kind);
    if (!kind) return error(res, 400, `No grass kind ${b.kind}`);
    const names = kind.blades ? kind.blades.map((x) => x.texture) : kind.volume ? [kind.volume.top, kind.volume.side] : [];
    const added: string[] = [];
    for (const [target, donor] of Object.entries(donors)) {
      const result = await importTextures([target], names.map((n) => `${donor}/${n}.png`));
      if ("error" in result) return error(res, 400, result.error);
      added.push(...result.added);
    }
    json(res, { added, donors });
  },
  "PUT /api/glb-move": async (req, res) => {
    // Faces of a map model's GLB moved by an offset; the model is then written whole
    const b = (await readJson(req)) as { path: string; faces: FaceSet[]; offset: [number, number, number]; textureSet: string };
    const path = mapModelGlb(b.path);
    if (!path || !Array.isArray(b.faces) || !Array.isArray(b.offset) || b.offset.length !== 3 || !b.offset.every(Number.isFinite)
        || !/^[a-z0-9_]+$/.test(b.textureSet ?? ""))
      return error(res, 400, "Name a map model, the faces, the offset and its texture set");
    const { glb, faces } = moveGlbFaces(readFileSync(project.abs(path)), b.faces, b.offset, b.textureSet);
    await markWritten(path, b.textureSet);
    await project.writeAtomic(path, glb);
    json(res, { ok: true, faces });
  },
  "POST /api/map-objects/save": async (req, res) => {
    // A chunk's faces saved as an object of the library (tools/paperwhite2/map_objects.py)
    const b = (await readJson(req)) as { name: string; category?: string; chunk: string; faces: FaceSet[]; anchor: number[]; size: number[] };
    if (!b.name?.trim() || !/^[a-z0-9_]+$/.test(b.chunk ?? "") || !Array.isArray(b.faces) || b.anchor?.length !== 3 || b.size?.length !== 2)
      return error(res, 400, "Name the object, its chunk, faces, anchor and size");
    const args = ["save", b.name.trim(), b.chunk, JSON.stringify(b.faces), b.anchor.join(","), b.size.join(",")];
    if (b.category?.trim()) args.push("--category", b.category.trim());
    const result = await runTool("tools/paperwhite2/map_objects.py", args);
    if (!result.ok) return error(res, 500, result.output || "Saving the object failed");
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(result.output.split("\n").pop());
  },
  "DELETE /api/map-objects": (_req, res, url) => {
    // An object of the library deleted, its folder and all
    const id = url.searchParams.get("id") ?? "";
    const folder = join(ROOT, "res/paperwhite2/map_objects", id);
    if (!/^[a-z0-9_]+$/.test(id) || !existsSync(join(folder, "object.json"))) return error(res, 400, "No such object");
    rmSync(folder, { recursive: true });
    json(res, { removed: true });
  },
  "POST /api/map-maker/start": async (req, res) => {
    // A painted map of a chunk started, with a copy of the chunk (tools/paperwhite2/map_maker.py start)
    const b = (await readJson(req)) as { model: string; style: string; fill?: string; flat?: number };
    if (!/^[a-z0-9_]+$/.test(b.model ?? "") || !/^[a-z0-9_]+$/.test(b.style ?? "") || (b.fill !== undefined && !/^[a-z.]$/.test(b.fill)))
      return error(res, 400, "Name the chunk, the style and a terrain to fill with");
    // "auto": the style made for the chunk's texture set, learned from the atlas the first time (a couple of minutes)
    let style = b.style;
    if (style === "auto") {
      const found = await runTool("tools/paperwhite2/map_roundtrip.py", ["style", b.model]);
      if (!found.ok) return error(res, 500, found.output || "Learning the area's style failed");
      style = found.output.trim().split("\n").pop() ?? "";
    }
    const args = ["start", b.model, style, "--fill", b.fill ?? "."];
    if (typeof b.flat === "number" && Number.isFinite(b.flat)) args.push("--flat", String(b.flat));
    const result = await runTool("tools/paperwhite2/map_maker.py", args);
    if (!result.ok) return error(res, 500, result.output || "Starting failed");
    json(res, { path: result.output.trim() });
  },
  "POST /api/map-maker/from-reading": async (req, res) => {
    // A debug view: the chunk painted whole from its reading as it is now (map_roundtrip.py paint), its painting
    // started if it has none; the first time for an area learns its style from the atlas (a couple of minutes)
    const { model } = (await readJson(req)) as { model: string };
    if (!/^[a-z0-9_]+$/.test(model ?? "")) return error(res, 400, "Name the chunk");
    // The painting comes back to apply as an edit (undone with its generate); the project is started if there was none
    const result = await runTool("tools/paperwhite2/map_roundtrip.py", ["paint", model, "--print"]);
    if (!result.ok) return error(res, 500, result.output || "Painting from the reading failed");
    json(res, { painting: JSON.parse(result.output.trim().split("\n").pop() ?? "{}") });
  },
  "POST /api/map-maker/stop": async (req, res) => {
    // A chunk put back as it was before painting, its painting removed (map_maker.py stop)
    const { model } = (await readJson(req)) as { model: string };
    if (!/^[a-z0-9_]+$/.test(model ?? "")) return error(res, 400, "Name the chunk");
    const result = await runTool("tools/paperwhite2/map_maker.py", ["stop", model]);
    if (!result.ok) return error(res, 500, result.output || "Stopping failed");
    json(res, result);
  },
  "POST /api/map-maker/generate": async (req, res) => {
    // A painted map's chunk generated from its project (tools/paperwhite2/map_maker.py)
    const { model } = (await readJson(req)) as { model: string };
    const project = `res/paperwhite2/map_projects/${model}.json`;
    if (!/^[a-z0-9_]+$/.test(model ?? "") || !existsSync(join(ROOT, project))) return error(res, 400, "The chunk has no painted map");
    const result = await runTool("tools/paperwhite2/map_maker.py", ["generate", project]);
    if (!result.ok) return error(res, 500, result.output || "Generating failed");
    json(res, result);
  },
  "PUT /api/glb-raw": async (req, res) => {
    // A map model's GLB put back as it was, with its data.json (an edit may have marked it written), for undo
    const body = (await readJson(req)) as { path: string; data: string; meta?: string; files?: Record<string, string> };
    const path = mapModelGlb(body.path);
    if (!path || typeof body.data !== "string") return error(res, 400, "Name a map model's model.glb and its bytes");
    const glb = Buffer.from(body.data, "base64");
    if (glb.readUInt32LE(0) !== 0x46546c67) return error(res, 400, "Not a GLB");
    if (typeof body.meta === "string") {
      try { JSON.parse(body.meta); } catch { return error(res, 400, "The data.json isn't JSON"); }
      await project.writeAtomic(path.replace(/model\.glb$/, "data.json"), body.meta);
    }
    // The collision too, where a generated chunk's step put it back
    for (const [name, text] of Object.entries(body.files ?? {})) {
      if (!/^terrain_\d(_splits)?\.csv$/.test(name) || typeof text !== "string") return error(res, 400, `Not a collision file: ${name}`);
      await project.writeAtomic(path.replace(/model\.glb$/, name), text);
    }
    await project.writeAtomic(path, glb);
    json(res, { ok: true });
  },
  "POST /api/map-chunk/revert": async (req, res) => {
    // A map chunk's files put back as a revision has them: "vanilla" (the tag w2-original, the game as it shipped) or
    // "commit" (the last commit); the working tree's files only, never git's index. keepCollision leaves its
    // terrain_*.csv as they are
    const { model, to, keepCollision } = (await readJson(req)) as { model: string; to: string; keepCollision?: boolean };
    if (!/^[a-z0-9_]+$/.test(model ?? "") || (to !== "vanilla" && to !== "commit")) return error(res, 400, "Name the chunk, and vanilla or commit");
    const rev = to === "vanilla" ? "w2-original" : "HEAD";
    const folder = `res/field/maps/models/${model}`;
    const files = (await git.files(rev, folder)).filter((f) => !(keepCollision && /\/terrain_\d+(_splits)?\.csv$/.test(f)));
    if (!files.length) return error(res, 404, to === "vanilla" ? `${model} isn't in the original game (a new map's chunk)` : `${model} isn't committed yet`);
    for (const file of files) await project.writeAtomic(file, await git.show(rev, file));
    json(res, { files: files.map((f) => f.slice(folder.length + 1)) });
  },
  "GET /api/map-cost": async (_req, res, url) => {
    // What a chunk costs the DS: its model packed as the build packs it, its vertex commands and polygons
    // (tools/paperwhite2/map_cost.py)
    const model = url.searchParams.get("model") ?? "";
    if (!/^[a-z0-9_]+$/.test(model)) return error(res, 400, "Name the chunk");
    const result = await runTool("tools/paperwhite2/map_cost.py", [model]);
    if (!result.ok) return error(res, 500, result.output || "Counting failed");
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(result.output);
  },
  "GET /api/map-reader": async (_req, res, url) => {
    // A chunk as the map reader reads it, tile by tile (tools/paperwhite2/map_reader.py read), as it is now or as the
    // original game has it
    const model = url.searchParams.get("model") ?? "", style = url.searchParams.get("style") ?? "";
    const original = url.searchParams.get("rev") === "original";
    if (!/^[a-z0-9_]+$/.test(model) || (style && !/^[a-z0-9_]+$/.test(style))) return error(res, 400, "Name the chunk (and the style)");
    const args = ["read", model, ...(style ? ["--style", style] : []), ...(original ? ["--rev", "w2-original"] : [])];
    const result = await runTool("tools/paperwhite2/map_reader.py", args);
    if (!result.ok) return error(res, 500, result.output || "Reading failed");
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(result.output);
  },
  "GET /api/new-map/unused": async (_req, res) => {
    // The game's unused zones, which a new map can take (tools/paperwhite2/new_map.py)
    const result = await runTool("tools/paperwhite2/new_map.py", ["unused"]);
    if (!result.ok) return error(res, 500, result.output || "Listing the unused zones failed");
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(result.output);
  },
  "POST /api/new-map/create": async (req, res) => {
    // An unused zone made a new map: renamed, a matrix of new chunks copied from a template (new_map.py create)
    const b = (await readJson(req)) as { zone: string; name: string; template: string; width?: number; height?: number;
      area?: string; mapType?: number; parent?: string; place?: string; copyProps?: boolean };
    const constant = /^[A-Z][A-Z0-9_]*$/;
    if (!constant.test(b.zone ?? "") || !/^[a-z][a-z0-9_]*$/.test(b.name ?? "") || !constant.test(b.template ?? ""))
      return error(res, 400, "Name an unused zone, the map (lower case letters, numbers and underscores) and a template chunk");
    const args = ["create", b.zone, b.name, "--template", b.template, "--width", String(b.width ?? 1), "--height", String(b.height ?? 1)];
    if (b.area && constant.test(b.area)) args.push("--area", b.area);
    if (Number.isInteger(b.mapType)) args.push("--map-type", String(b.mapType));
    if (b.parent && constant.test(b.parent)) args.push("--parent", b.parent);
    if (b.place && constant.test(b.place)) args.push("--place", b.place);
    if (b.copyProps) args.push("--copy-props");
    const result = await runTool("tools/paperwhite2/new_map.py", args);
    if (!result.ok) return error(res, 500, result.output || "Making the map failed");
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(result.output.split("\n").pop());
  },
  "POST /api/new-map/route": async (req, res) => {
    // An unused zone made a route of the overworld, in the cells given (new_map.py route)
    const b = (await readJson(req)) as { zone: string; name: string; template: string; cells: [number, number][];
      filler?: string; area?: string; place?: string; copyProps?: boolean };
    const constant = /^[A-Z][A-Z0-9_]*$/;
    if (!constant.test(b.zone ?? "") || !/^[a-z][a-z0-9_]*$/.test(b.name ?? "") || !constant.test(b.template ?? "")
        || !Array.isArray(b.cells) || !b.cells.length || !b.cells.every((c) => Array.isArray(c) && c.length === 2 && c.every(Number.isInteger)))
      return error(res, 400, "Name an unused zone, the route, a template chunk and its cells");
    const args = ["route", b.zone, b.name, "--template", b.template, "--cells", ...b.cells.map(([c, r]) => `${c},${r}`)];
    if (b.filler && constant.test(b.filler)) args.push("--filler", b.filler);
    if (b.area && constant.test(b.area)) args.push("--area", b.area);
    if (b.place && constant.test(b.place)) args.push("--place", b.place);
    if (b.copyProps) args.push("--copy-props");
    const result = await runTool("tools/paperwhite2/new_map.py", args);
    if (!result.ok) return error(res, 500, result.output || "Making the route failed");
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(result.output.split("\n").pop());
  },
  // A species' alternate forms (tools/paperwhite2/pokemon_form.py): the original game's form counts and which species
  // have records there, then adding, removing and a form's own record, each writing res/ itself (its art, followers and
  // obj_codes.txt besides the JSON), and the art a form imports
  "GET /api/pokemon-forms": async (_req, res) => {
    const run = await python.tool(POKEMON_FORM_TOOL, ["info"]);
    if (run.code !== 0) return error(res, 500, toolMessage(run) || "pokemon_form.py info failed");
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(run.stdout);
  },
  "POST /api/pokemon-forms/add": async (req, res) => {
    const b = (await readJson(req)) as { species: string; from?: number; name?: string; record?: boolean; check?: boolean };
    if (!/^SPECIES_[A-Z0-9_]+$/.test(b.species ?? "")) return error(res, 400, "Name a species");
    const args = ["add", b.species, "--from", String(Number.isInteger(b.from) ? b.from : 0)];
    if (typeof b.name === "string" && b.name.trim()) args.push("--name", b.name.trim());
    if (b.record) args.push("--record");
    if (b.check) args.push("--check");
    await formTool(res, args);
  },
  "POST /api/pokemon-forms/remove": async (req, res) => {
    const b = (await readJson(req)) as { species: string; form: number; check?: boolean };
    if (!/^SPECIES_[A-Z0-9_]+$/.test(b.species ?? "") || !Number.isInteger(b.form)) return error(res, 400, "Name a species and its form");
    await formTool(res, ["remove", b.species, String(b.form), ...(b.check ? ["--check"] : [])]);
  },
  "POST /api/pokemon-forms/record": async (req, res) => {
    const b = (await readJson(req)) as { species: string; form: number; on: boolean; check?: boolean };
    if (!/^SPECIES_[A-Z0-9_]+$/.test(b.species ?? "") || !Number.isInteger(b.form)) return error(res, 400, "Name a species and its form");
    await formTool(res, ["record", b.species, String(b.form), b.on ? "on" : "off", ...(b.check ? ["--check"] : [])]);
  },
  "POST /api/pokemon-forms/art": async (req, res) => {
    // A PNG for a form's icon (kind icon or icon_female) or 96 by 96 still (front or back): checked and previewed, and
    // written with write
    const b = (await readJson(req)) as { species: string; form: number; kind: string; data: string; write?: boolean };
    if (!/^SPECIES_[A-Z0-9_]+$/.test(b.species ?? "") || !Number.isInteger(b.form) || !["icon", "icon_female", "front", "back"].includes(b.kind))
      return error(res, 400, "Name a species, its form and the art");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-form-art-"));
    try {
      const png = join(dir, "import.png");
      writeFileSync(png, Buffer.from(b.data ?? "", "base64"));
      const args = b.kind.startsWith("icon")
        ? ["icon", b.species, String(b.form), png, ...(b.kind === "icon_female" ? ["--female"] : [])]
        : ["still", b.species, String(b.form), b.kind, png];
      await formTool(res, [...args, ...(b.write ? ["--write"] : [])]);
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // Whole new species (tools/paperwhite2/pokemon_species.py): the added species, the next ID and the display numbers in
  // use; Add Pokémon, removing the last added species, retiring one (hidden, keeping its ID) and reusing a retired one's
  // ID, a display number, and a cry imported from a WAV. Each writes res/ (and generated/species.txt) itself; a change
  // of the species list rereads the constants at once rather than at the next poll
  "GET /api/pokemon-species": async (_req, res) => {
    const run = await python.tool(POKEMON_SPECIES_TOOL, ["info"]);
    if (run.code !== 0) return error(res, 500, toolMessage(run) || "pokemon_species.py info failed");
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(run.stdout);
  },
  "POST /api/pokemon-species/add": async (req, res) => {
    const b = (await readJson(req)) as NewSpeciesBody;
    const args = newSpeciesArgs(b);
    if (!args) return error(res, 400, "Name the species and its template (a species, or blank)");
    await speciesTool(res, ["add", b.name, ...args]);
  },
  "POST /api/pokemon-species/reuse": async (req, res) => {
    const b = (await readJson(req)) as NewSpeciesBody & { species: string };
    const args = newSpeciesArgs(b);
    if (!SPECIES.test(b.species ?? "") || !args) return error(res, 400, "Name the retired species, the new name and its template");
    await speciesTool(res, ["reuse", b.species, b.name, ...args]);
  },
  "POST /api/pokemon-species/remove": async (req, res) => {
    const b = (await readJson(req)) as { species: string; check?: boolean };
    if (!SPECIES.test(b.species ?? "")) return error(res, 400, "Name a species");
    await speciesTool(res, ["remove", b.species, ...(b.check ? ["--check"] : [])]);
  },
  "POST /api/pokemon-species/retire": async (req, res) => {
    const b = (await readJson(req)) as { species: string; retired: boolean; check?: boolean };
    if (!SPECIES.test(b.species ?? "") || typeof b.retired !== "boolean") return error(res, 400, "Name a species and whether it is retired");
    await speciesTool(res, [b.retired ? "retire" : "unretire", b.species, ...(b.check ? ["--check"] : [])]);
  },
  "POST /api/pokemon-species/follower": async (req, res) => {
    // An added species' followers: copies of another species' (from), or none (from null)
    const b = (await readJson(req)) as { species: string; from: string | null; check?: boolean };
    if (!SPECIES.test(b.species ?? "") || !(b.from === null || SPECIES.test(b.from ?? ""))) return error(res, 400, "Name a species and the species to copy (or null)");
    await speciesTool(res, ["follower", b.species, ...(b.from === null ? ["--none"] : ["--from", b.from]), ...(b.check ? ["--check"] : [])]);
  },
  "POST /api/pokemon-species/number": async (req, res) => {
    const b = (await readJson(req)) as { species: string; number: number | null; check?: boolean };
    if (!SPECIES.test(b.species ?? "") || !(b.number === null || Number.isInteger(b.number))) return error(res, 400, "Name a species and its number (or null)");
    await speciesTool(res, ["number", b.species, b.number === null ? "none" : String(b.number), ...(b.check ? ["--check"] : [])]);
  },
  "POST /api/pokemon-species/cry": async (req, res) => {
    // A WAV (base64) checked and converted for the game, with the result as the game plays it; with write, its cry.wav
    const b = (await readJson(req)) as { species: string; data: string; rate?: number; write?: boolean };
    if (!SPECIES.test(b.species ?? "") || typeof b.data !== "string") return error(res, 400, "Name a species and give the WAV");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-cry-"));
    try {
      const wav = join(dir, "import.wav");
      writeFileSync(wav, Buffer.from(b.data, "base64"));
      await speciesTool(res, ["cry", b.species, wav, ...(Number.isInteger(b.rate) ? ["--rate", String(b.rate)] : []),
        ...(b.write ? ["--write"] : [])]);
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // Added moves and abilities (tools/paperwhite2/moves.py and abilities.py, docs/paperwhite2/design/moves-and-abilities.md
  // section 6): the added ones and what Add needs; who learns, has or names one; Add (from a template or blank), Remove
  // (the last added only) and Retire. Each writes res/ and generated/ itself; a change of a list rereads the constants
  // at once, and runs the build's configure step again (build.ninja depends on each move's folder)
  "GET /api/moves": (_req, res) => entryTool(res, MOVES_TOOL, ["json"]),
  "GET /api/moves/uses": (_req, res, url) => {
    const move = url.searchParams.get("move") ?? "";
    if (!MOVE.test(move)) return error(res, 400, "Name a move");
    return entryTool(res, MOVES_TOOL, ["uses", move]);
  },
  "GET /api/moves/learnable": (_req, res, url) => {
    const species = url.searchParams.get("species") ?? "";
    const form = Number(url.searchParams.get("form") ?? 0);
    if (!/^SPECIES_[A-Z0-9_]+$/.test(species) || !Number.isInteger(form) || form < 0 || form > 255)
      return error(res, 400, "Name a species and a form number");
    return entryTool(res, MOVES_TOOL, ["learnable", species, "--form", String(form)]);
  },
  "POST /api/moves/add": async (req, res) => {
    const b = (await readJson(req)) as NewMoveBody;
    if (typeof b.name !== "string" || !b.name || (b.from !== "blank" && !MOVE.test(b.from ?? ""))
      || [b.animation, b.effect].some((v) => v !== undefined && !/^[A-Z][A-Z0-9_]+$/.test(v))
      || (b.handlersLike !== undefined && b.handlersLike !== "none" && !MOVE.test(b.handlersLike))
      || (b.description !== undefined && typeof b.description !== "string"))
      return error(res, 400, "Name the move and its template (a move, or blank)");
    await entryTool(res, MOVES_TOOL, ["add", b.name, ...(b.from === "blank" ? ["--blank"] : ["--from", b.from]),
      ...(b.animation ? ["--animation", b.animation] : []), ...(b.handlersLike ? ["--handlers-like", b.handlersLike] : []),
      ...(b.effect ? ["--effect", b.effect] : []), ...(b.description !== undefined ? ["--description", b.description] : []),
      ...(b.check ? ["--check"] : [])]);
  },
  "POST /api/moves/remove": async (req, res) => {
    const b = (await readJson(req)) as { move: string; check?: boolean };
    if (!MOVE.test(b.move ?? "")) return error(res, 400, "Name a move");
    await entryTool(res, MOVES_TOOL, ["remove", b.move, ...(b.check ? ["--check"] : [])]);
  },
  "POST /api/moves/retire": async (req, res) => {
    const b = (await readJson(req)) as { move: string; retired: boolean; check?: boolean };
    if (!MOVE.test(b.move ?? "") || typeof b.retired !== "boolean") return error(res, 400, "Name a move and whether it is retired");
    await entryTool(res, MOVES_TOOL, [b.retired ? "retire" : "unretire", b.move, ...(b.check ? ["--check"] : [])]);
  },
  "GET /api/abilities": (_req, res) => entryTool(res, ABILITIES_TOOL, ["json"]),
  "GET /api/abilities/uses": (_req, res, url) => {
    const ability = url.searchParams.get("ability") ?? "";
    if (!ABILITY.test(ability)) return error(res, 400, "Name an ability");
    return entryTool(res, ABILITIES_TOOL, ["uses", ability]);
  },
  "POST /api/abilities/add": async (req, res) => {
    const b = (await readJson(req)) as NewAbilityBody;
    if (typeof b.name !== "string" || !b.name || (b.from !== "blank" && !ABILITY.test(b.from ?? ""))
      || (b.handlersLike !== undefined && b.handlersLike !== "none" && !ABILITY.test(b.handlersLike))
      || (b.moldBreakerIgnores !== undefined && typeof b.moldBreakerIgnores !== "boolean")
      || (b.description !== undefined && typeof b.description !== "string"))
      return error(res, 400, "Name the ability and its template (an ability, or blank)");
    await entryTool(res, ABILITIES_TOOL, ["add", b.name, ...(b.from === "blank" ? ["--blank"] : ["--from", b.from]),
      ...(b.handlersLike ? ["--handlers-like", b.handlersLike] : []),
      ...(b.moldBreakerIgnores === undefined ? [] : [b.moldBreakerIgnores ? "--mold-breaker-ignores" : "--no-mold-breaker-ignores"]),
      ...(b.description !== undefined ? ["--description", b.description] : []), ...(b.check ? ["--check"] : [])]);
  },
  "POST /api/abilities/remove": async (req, res) => {
    const b = (await readJson(req)) as { ability: string; check?: boolean };
    if (!ABILITY.test(b.ability ?? "")) return error(res, 400, "Name an ability");
    await entryTool(res, ABILITIES_TOOL, ["remove", b.ability, ...(b.check ? ["--check"] : [])]);
  },
  "POST /api/abilities/retire": async (req, res) => {
    const b = (await readJson(req)) as { ability: string; retired: boolean; check?: boolean };
    if (!ABILITY.test(b.ability ?? "") || typeof b.retired !== "boolean") return error(res, 400, "Name an ability and whether it is retired");
    await entryTool(res, ABILITIES_TOOL, [b.retired ? "retire" : "unretire", b.ability, ...(b.check ? ["--check"] : [])]);
  },
  // A species' or form's battle sprite art (tools/paperwhite2/battle_sprite.py): its sheets, stills and palettes as a
  // zip to edit, with guides; and edited files checked (errors, warnings, the files they change, a preview of the
  // assembled sprite on its rig) or, with write, imported into res/
  "GET /api/battle-sprite/export": async (_req, res, url) => {
    const species = url.searchParams.get("species") ?? "";
    const form = Number(url.searchParams.get("form") ?? 0);
    if (!/^SPECIES_[A-Z0-9_]+$/.test(species) || !Number.isInteger(form) || form < 0) return error(res, 400, "Name a species and its form");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-sprite-"));
    try {
      const out = join(dir, "art.zip");
      const run = await python.tool(BATTLE_SPRITE_TOOL, ["export", species, "--form", String(form), out]);
      if (run.code !== 0) return error(res, 400, toolMessage(run) || "battle_sprite.py export failed");
      const name = (JSON.parse(run.stdout.trim().split("\n").pop() ?? "{}") as { name?: string }).name ?? "battle_sprite.zip";
      res.writeHead(200, { "Content-Type": "application/zip", "Content-Disposition": `attachment; filename="${name}"`, "Cache-Control": "no-store" });
      res.end(readFileSync(out));
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  "POST /api/battle-sprite/check": async (req, res) => {
    const b = (await readJson(req)) as { species: string; form?: number; files?: { name: string; data: string }[]; stillsFromSheets?: boolean; write?: boolean };
    const form = b.form ?? 0;
    if (!/^SPECIES_[A-Z0-9_]+$/.test(b.species ?? "") || !Number.isInteger(form) || form < 0) return error(res, 400, "Name a species and its form");
    const files = Array.isArray(b.files) ? b.files : [];
    if (files.some((f) => typeof f.name !== "string" || typeof f.data !== "string")) return error(res, 400, "Give each file a name and its data");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-sprite-"));
    try {
      // Each file in a folder of its own, under its own name (which says what it is), so two may share a name
      const paths = files.map((f, i) => {
        mkdirSync(join(dir, String(i)));
        const path = join(dir, String(i), basename(f.name).replace(/[^A-Za-z0-9_.-]/g, "_") || "file");
        writeFileSync(path, Buffer.from(f.data, "base64"));
        return path;
      });
      const args = [b.write ? "import" : "check", b.species, "--form", String(form), ...paths, ...(b.stillsFromSheets ? ["--stills-from-sheets"] : [])];
      const run = await python.tool(BATTLE_SPRITE_TOOL, args);
      const line = run.stdout.trim().split("\n").pop() ?? "";
      if (!line.startsWith("{")) return error(res, 500, run.stderr.trim().split("\n").pop() || "battle_sprite.py failed");
      res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
      res.end(line);
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // A walking sprite imported on the Follower card (battle_sprite.py walking-check|walking-import): a PNG and/or a palette
  // for the sheet an object code shows, or, without sheet, a new walking sprite (a new object code and sheet, the group's
  // follower rows pointed at it)
  "POST /api/walking-sprite/check": async (req, res) => {
    const b = (await readJson(req)) as { species: string; form?: number; sheet?: string | null; rows?: string[]; female?: boolean; files?: { name: string; data: string }[]; write?: boolean };
    const form = b.form ?? 0;
    if (!/^SPECIES_[A-Z0-9_]+$/.test(b.species ?? "") || !Number.isInteger(form) || form < 0) return error(res, 400, "Name a species and its form");
    if (b.sheet != null && !/^OBJ_CODE_[A-Z0-9_]+$/.test(b.sheet)) return error(res, 400, "Name the sheet's object code");
    if (b.rows != null && (!Array.isArray(b.rows) || b.rows.some((r) => !/^[a-z0-9_]+$/.test(r)))) return error(res, 400, "Name follower rows");
    const files = Array.isArray(b.files) ? b.files : [];
    if (files.some((f) => typeof f.name !== "string" || typeof f.data !== "string")) return error(res, 400, "Give each file a name and its data");
    const dir = mkdtempSync(join(tmpdir(), "paperwhite-sprite-"));
    try {
      const paths = files.map((f, i) => {
        mkdirSync(join(dir, String(i)));
        const path = join(dir, String(i), basename(f.name).replace(/[^A-Za-z0-9_.-]/g, "_") || "file");
        writeFileSync(path, Buffer.from(f.data, "base64"));
        return path;
      });
      const args = [b.write ? "walking-import" : "walking-check", b.species, "--form", String(form),
        ...(b.sheet ? ["--sheet", b.sheet] : []), ...(b.rows ? ["--rows", b.rows.join(",")] : []),
        ...(b.female === true ? ["--female"] : []), ...paths];
      const run = await python.tool(BATTLE_SPRITE_TOOL, args);
      const line = run.stdout.trim().split("\n").pop() ?? "";
      if (!line.startsWith("{")) return error(res, 500, run.stderr.trim().split("\n").pop() || "battle_sprite.py failed");
      res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
      res.end(line);
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  },
  // "Remove the female sprite" on the Follower card (follower_sexes.py remove-female): the female follower row of a
  // species' form and its code removed, so the male's row shows both sexes; without write, what it would do
  "POST /api/follower/remove-female": async (req, res) => {
    const b = (await readJson(req)) as { species?: string; form?: number; write?: boolean };
    const form = b.form ?? 0;
    if (!/^SPECIES_[A-Z0-9_]+$/.test(b.species ?? "") || !Number.isInteger(form) || form < 0) return error(res, 400, "Name a species and its form");
    const run = await python.tool(FOLLOWER_SEXES_TOOL, ["remove-female", b.species!, "--form", String(form), ...(b.write === true ? ["--write"] : [])]);
    const line = run.stdout.trim().split("\n").pop() ?? "";
    if (!line.startsWith("{")) return error(res, 500, run.stderr.trim().split("\n").pop() || "follower_sexes.py failed");
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(line);
  },
  // The Rig Editor's check of a battle sprite's rig (server/python/rig_check.py): mcss_rig.check's errors and warnings,
  // the game's limits that the schema can't say, and the five files' sizes as the build would write them
  "POST /api/battle-sprite/rig-check": async (req, res) => {
    const b = (await readJson(req)) as { text?: string };
    if (typeof b.text !== "string") return error(res, 400, "Give the rig's text");
    const run = await python.rigCheck(b.text);
    const line = run.stdout.trim().split("\n").pop() ?? "";
    if (!line.startsWith("{")) return error(res, 500, run.stderr.trim().split("\n").pop() || "rig_check.py failed");
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(line);
  },
  // The Sprite Editor (server/spriteEditor.ts): an icon on its battle palettes or a walking/follower sheet saved through
  // sprite_edit.py, and a sheet as it was before the battle-palette remap (git, read only)
  "POST /api/sprite-editor/save": async (req, res) => {
    const result = await saveSprite((script, args) => python.tool(script, args), join(ROOT, "res"), await readJson(req));
    if (result.ok) gitMayHaveChanged();
    json(res, result);
  },
  // A review mark (hand-edited, checked) of an icon or a sheet set or cleared (sprite_edit.py mark)
  "POST /api/sprite-editor/mark": async (req, res) => {
    const result = await markSprite((script, args) => python.tool(script, args), join(ROOT, "res"), await readJson(req));
    if (result.ok) gitMayHaveChanged();
    json(res, result);
  },
  // Make battle-palette icon and Regenerate (sprite_edit.py generate-icon), and a walking sheet of its own for a new
  // species (battle_sprite.py walking-new, which adds an object code, so the constants are read again)
  "POST /api/sprite-editor/generate-icon": async (req, res) => {
    const result = await generateIcon((script, args) => python.tool(script, args), join(ROOT, "res"), await readJson(req));
    if (result.ok) gitMayHaveChanged();
    json(res, result);
  },
  "POST /api/sprite-editor/new-sheet": async (req, res) => {
    const result = await newSheet((script, args) => python.tool(script, args), await readJson(req));
    if (result.ok && "written" in result && result.written) {
      gitMayHaveChanged();
      python.invalidate();
      constantsSeen = constantsStamp();
      send({ type: "constants" });
    }
    json(res, result);
  },
  "GET /api/sprite-editor/before-remap": async (_req, res, url) => {
    const paths = beforeRemapPaths(url.searchParams.get("folder") ?? "");
    if (!paths) return error(res, 400, "Name a sheet's folder under res/field/actors");
    let png: Buffer;
    try {
      png = await git.show(BEFORE_REMAP, paths.png);
    } catch {
      return json(res, { image: null, palette: null });
    }
    const palette = await git.show(BEFORE_REMAP, paths.pal).then((b) => b.toString("utf8"), () => null);
    json(res, { image: png.toString("base64"), palette });
  },
  // The ROM Options page: paperwhite2.options.json at the root, which configure.py reads on every --hack configure
  "GET /api/rom-options": (_req, res) => json(res, readRomOptions(ROOT)),
  "PUT /api/rom-options": async (req, res) => {
    try {
      json(res, writeRomOptions(ROOT, await readJson(req)));
    } catch (e) {
      error(res, 400, (e as Error).message);
    }
  },
  "GET /api/build": (_req, res) => json(res, builder.state),
  "POST /api/build": (_req, res) => json(res, { started: builder.start(settings.buildCommand) }),
  "POST /api/build/stop": (_req, res) => {
    builder.stop();
    json(res, { stopping: true });
  },
  "GET /api/git": async (_req, res) => json(res, await git.state()),
  "GET /api/git/diff": async (_req, res, url) => text(res, await git.diff(url.searchParams.get("path") ?? "")),
  // A file under res/ as the last commit or the original game's data has it (the Script Editor's restores): read only
  "GET /api/git/show": async (_req, res, url) => {
    const rev = url.searchParams.get("rev") ?? "";
    const path = project.checkPath(url.searchParams.get("path") ?? "");
    if (!["HEAD", "w2-original"].includes(rev) || !path) return error(res, 400, "A file under res/, at HEAD or w2-original");
    try {
      text(res, (await git.show(rev, path)).toString("utf8"));
    } catch {
      error(res, 404, `${path} isn't in ${rev}`);
    }
  },
  "POST /api/git/commit": async (req, res) => {
    if (!settings.commitEnabled) return error(res, 403, "Committing is turned off in settings.local.json");
    const { paths, message } = (await readJson(req)) as { paths: string[]; message: string };
    if (!paths?.length || !message?.trim()) return error(res, 400, "Choose files and write a message");
    json(res, { commit: await git.commit(paths, message.trim()) });
  },
  // Push to GitHub, for the cloud session: the files committed by name, origin/main merged in, HEAD pushed to main
  "POST /api/git/push": async (req, res) => {
    if (!settings.commitEnabled) return error(res, 403, "Committing is turned off in settings.local.json");
    const { paths, message } = (await readJson(req)) as { paths: string[]; message: string };
    if (!Array.isArray(paths) || (paths.length && !message?.trim())) return error(res, 400, "Choose files and write a message");
    const result = await git.push(paths, message?.trim() ?? "");
    send({ type: "git" });
    json(res, result);
  },
  "POST /api/git/discard": async (req, res) => {
    // Changed files put back as the last commit has them, new ones removed: only files git lists as changed
    if (!settings.commitEnabled) return error(res, 403, "Committing is turned off in settings.local.json");
    const { paths } = (await readJson(req)) as { paths: string[] };
    const changed = new Set((await git.state()).changes.map((c) => c.path));
    if (!paths?.length || paths.some((p) => !changed.has(p))) return error(res, 400, "Choose changed files");
    // A painted map's project and its copy of the chunk (map_maker.py) go together: one without the other can't
    // generate
    const painting = (p: string) => /^res\/paperwhite2\/map_projects\/([a-z0-9_]+)(\.json|\.base\/)/.exec(p)?.[1];
    const models = new Set(paths.map(painting).filter(Boolean));
    const all = [...new Set([...paths, ...[...changed].filter((p) => models.has(painting(p)))])];
    await git.discard(all);
    send({ type: "git" });
    json(res, { discarded: all.length });
  },
  "GET /api/events": (req, res) => {
    res.writeHead(200, { "Content-Type": "text/event-stream", "Cache-Control": "no-cache", Connection: "keep-alive" });
    res.write(`retry: 1000\ndata: ${JSON.stringify({ type: "hello", started })}\n\n`);
    clients.add(res);
    const ping = setInterval(() => res.write(": ping\n\n"), 20000);
    req.on("close", () => {
      clearInterval(ping);
      clients.delete(res);
    });
  },
};

// ---------------------------------------------------------------- Plumbing

function json(res: ServerResponse, value: unknown) {
  res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
  res.end(JSON.stringify(value));
}

function text(res: ServerResponse, value: string) {
  res.writeHead(200, { "Content-Type": "text/plain; charset=utf-8", "Cache-Control": "no-store" });
  res.end(value);
}

function error(res: ServerResponse, status: number, message: string) {
  res.writeHead(status, { "Content-Type": "application/json; charset=utf-8" });
  res.end(JSON.stringify({ error: message }));
}

/** Sprite sheets that a build tool packs whole: the tool's `check PNG --preview OUT` says whether a sheet packs (exit
 * 0) or why not, and writes the sheet as the game shows it. */
const SPRITE_SHEETS: SpriteSheet[] = [
  {
    name: "area_icons",
    title: "Pokédex Area icons",
    path: "res/paperwhite2/pokedex_art/area_icons.png",
    tool: "tools/paperwhite2/pokedex_area.py",
    width: 160,
    height: 80,
    description: "The Pokédex's Area and Habitat List icons: 25 slots of 32×16, five a row: the seasons (spring, summer, " +
      "autumn, winter) and an unused slot; the times (morning, day, evening, night, late night); the weathers (clear, rain, thunderstorm, snow, " +
      "sandstorm); grass, dark grass, cave floor, sand, bridge; surf, puddle, fishing, walking and \"any\" (the Habitat " +
      "List's season, time or weather filter when it is off). " +
      "Transparent pixels show the page behind. Each icon's colors must fit one of four OBJ palette rows of 15, " +
      "with every icon's very light grey copy (shown where a season, time or weather isn't met, and for the Habitat " +
      "List's methods not chosen); the build packs them from this PNG.",
  },
];

/** Tools that list sheets of their own data (`TOOL list` prints a JSON list of SpriteSheet), so that art that comes and
 * goes with res/ (the Entralink run's markers) needs no entry here. */
const SPRITE_SHEET_LISTERS = ["tools/paperwhite2/entralink_marker_art.py", "tools/paperwhite2/damage_digits.py",
  "tools/paperwhite2/wanderer_ripple.py",
  "tools/paperwhite2/cgear_pages.py"];

async function spriteSheets(): Promise<SpriteSheet[]> {
  const listed: SpriteSheet[] = [];
  for (const tool of SPRITE_SHEET_LISTERS) {
    const run = await python.tool(tool, ["list"]);
    if (run.code === 0) listed.push(...(JSON.parse(run.stdout) as SpriteSheet[]));
  }
  return [...SPRITE_SHEETS, ...listed];
}

const CGEAR_IMPORT_TOOL = "tools/paperwhite2/cgear_import.py";

interface CGearArtReport {
  ok: boolean;
  target: string;
  title?: string;
  steps: string[];
  checks: string[];
  notes: string[];
  errors: string[];
  previews: { file: string; caption: string; width: number; height: number }[];
  files: { path: string; file: string }[];
  unchanged: string[];
}

/** The C-Gear's import targets, as the tool lists them. */
async function cgearArtTargets(): Promise<CGearArtTarget[]> {
  const run = await python.tool(CGEAR_IMPORT_TOOL, ["targets"]);
  return run.code === 0 ? (JSON.parse(run.stdout) as CGearArtTarget[]) : [];
}

/** cgear_import.py's report (its JSON on stdout), or null when it failed. */
async function cgearArtRun(args: string[]): Promise<CGearArtReport | null> {
  const run = await python.tool(CGEAR_IMPORT_TOOL, args);
  if (run.code !== 0) return null;
  return JSON.parse(run.stdout.trim().split("\n").pop() ?? "null") as CGearArtReport;
}

/** A report for the page: its previews read in, and with write its files written (only the target's), with their
 * bytes before. */
async function cgearArtResult(target: CGearArtTarget, report: CGearArtReport, write: boolean): Promise<CGearArtCheck> {
  const previews = report.previews.filter((p) => existsSync(p.file))
    .map((p) => ({ caption: p.caption, width: p.width, height: p.height, png: readFileSync(p.file).toString("base64") }));
  const previous: Record<string, string> = {};
  if (write) {
    for (const file of report.files) {
      if (!target.files.includes(file.path)) throw new Error(`${file.path} isn't one of ${target.title}'s files`);
      previous[file.path] = readFileSync(project.abs(file.path)).toString("base64");
      await project.writeAtomic(file.path, readFileSync(file.file));
    }
  }
  return { ok: report.ok, target: report.target, title: report.title, steps: report.steps, checks: report.checks,
    notes: report.notes, errors: report.errors, previews, files: report.files.map((f) => f.path),
    unchanged: report.unchanged, written: write && report.files.length > 0, previous: write ? previous : undefined };
}

const CGEAR_PICTURES_TOOL = "tools/paperwhite2/cgear_pictures.py";
const CGEAR_PICTURES_DIR = "res/paperwhite2/cgear_pictures";

/** The C-Gear pictures' names in their order. */
function cgearPictures(): string[] {
  const path = project.abs(`${CGEAR_PICTURES_DIR}/pictures.json`);
  return existsSync(path) ? (JSON.parse(readFileSync(path, "utf8")) as { pictures: string[] }).pictures : [];
}

/** Writes the list as the tool does (json.dumps with an indent of 2). */
function writeCgearPictures(names: string[]) {
  writeFileSync(project.abs(`${CGEAR_PICTURES_DIR}/pictures.json`), JSON.stringify({ pictures: names }, null, 2) + "\n");
}

async function readJson(req: IncomingMessage): Promise<unknown> {
  const chunks: Buffer[] = [];
  for await (const chunk of req) chunks.push(chunk as Buffer);
  return JSON.parse(Buffer.concat(chunks).toString("utf8"));
}

const TYPES: Record<string, string> = {
  ".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".css": "text/css; charset=utf-8",
  ".svg": "image/svg+xml", ".png": "image/png", ".json": "application/json", ".webmanifest": "application/manifest+json",
  ".woff2": "font/woff2",
};

// A model or image under res/ by its own path (/res/field/maps/models/<model>/model.glb), so that a model's textures,
// which it names by relative paths, load beside it. It only reads, and only models and images
const RES_TYPES: Record<string, string> = { ".glb": "model/gltf-binary", ".png": "image/png" };
function serveResFile(res: ServerResponse, pathname: string) {
  const path = project.checkPath(decodeURIComponent(pathname).slice(1));
  const type = path ? RES_TYPES[extname(path)] : undefined;
  if (!path || !type || !existsSync(project.abs(path))) return error(res, 404, "No such model or image under res/");
  res.writeHead(200, { "Content-Type": type, "Cache-Control": "no-cache" });
  createReadStream(project.abs(path)).pipe(res);
}

/** Runs a tool of the checkout with the build's Python. */
/** Textures of other map texture sets added to sets (their imports.json, and a copy of each PNG beside theirs), each
 * given as <set>/<png>; those a set has already are left. */
async function importTextures(sets: string[], textures: string[]): Promise<{ added: string[] } | { error: string }> {
  const added: string[] = [];
  for (const set of sets) {
    const base = `res/field/maps/textures/${set}`;
    if (!existsSync(project.abs(base))) return { error: `No texture set ${set}` };
    const path = `${base}/imports.json`;
    const current = existsSync(project.abs(path)) ? JSON.parse(readFileSync(project.abs(path), "utf8")) as { textures: { texture: string; from: string }[] }
      : { textures: [] };
    for (const t of textures) {
      const [from, png] = t.split("/");
      const name = png.replace(/\.png$/i, "");
      if (from === set || existsSync(project.abs(`${base}/${png}`))) continue;
      if (!existsSync(project.abs(`res/field/maps/textures/${from}/${png}`))) return { error: `No ${t}` };
      current.textures.push({ texture: name, from: `MAP_TEXTURE_SET_${from.toUpperCase()}` });
      await project.writeAtomic(`${base}/${png}`, readFileSync(project.abs(`res/field/maps/textures/${from}/${png}`)));
      added.push(`${set}/${png}`);
    }
    if (current.textures.length) {
      await project.writeAtomic(path, fileText(parseJson(JSON.stringify({ $schema: "../texture_imports.schema.json", textures: current.textures }))));
    }
  }
  return { added };
}

/** The keys of a file's data that a listing asks for; "a.b" takes b of the object a, nested as it is. */
function pick(data: Record<string, unknown>, keys: string[]): Record<string, unknown> {
  const out: Record<string, unknown> = {};
  for (const key of keys) {
    const [head, ...rest] = key.split(".");
    if (!(head in data)) continue;
    if (!rest.length) out[head] = data[head];
    else if (data[head] && typeof data[head] === "object" && !Array.isArray(data[head])) {
      const inner = pick(data[head] as Record<string, unknown>, [rest.join(".")]);
      out[head] = { ...(out[head] as Record<string, unknown> | undefined), ...inner };
    }
  }
  return out;
}

const POKEMON_FORM_TOOL = "tools/paperwhite2/pokemon_form.py";
const POKEMON_SPECIES_TOOL = "tools/paperwhite2/pokemon_species.py";
const SPECIES = /^SPECIES_[A-Z0-9_]+$/;

/** Add Pokémon's and reuse's choices: the name, the template (a species, or "blank"), the display number (null:
 * "???"), and whether it enters the Pokédex and the Wonder Trade. */
interface NewSpeciesBody {
  name: string; from: string; number?: number | null; pokedex?: boolean; wonderTrade?: boolean; follower?: boolean; check?: boolean;
}

/** The tool's options for a new species, or null when the body names no name or template. */
function newSpeciesArgs(b: NewSpeciesBody): string[] | null {
  if (typeof b.name !== "string" || !b.name || (b.from !== "blank" && !SPECIES.test(b.from ?? ""))) return null;
  if (b.number !== undefined && b.number !== null && !Number.isInteger(b.number)) return null;
  return [...(b.from === "blank" ? ["--blank"] : ["--from", b.from]),
    ...(typeof b.number === "number" ? ["--number", String(b.number)] : []),
    ...(b.pokedex === false ? ["--no-pokedex"] : []), ...(b.wonderTrade === false ? ["--no-wonder-trade"] : []),
    ...(b.follower === false ? ["--no-follower"] : []), ...(b.check ? ["--check"] : [])];
}

/** Runs pokemon_species.py and answers with its JSON, or its refusal as a 400. After a change of the species list the
 * constants are read again and the page told at once, rather than at the next poll. */
async function speciesTool(res: ServerResponse, args: string[]) {
  const run = await python.tool(POKEMON_SPECIES_TOOL, args);
  if (run.code !== 0) return error(res, 400, toolMessage(run) || "pokemon_species.py failed");
  const out = run.stdout.trim().split("\n").pop() ?? "{}";
  const result = JSON.parse(out) as { check?: boolean; changed?: string[] };
  if (!result.check && result.changed?.includes("generated/species.txt")) {
    python.invalidate();
    constantsSeen = constantsStamp();
    send({ type: "constants" });
  }
  res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
  res.end(out);
}
const BATTLE_SPRITE_TOOL = "tools/paperwhite2/battle_sprite.py";
const FOLLOWER_SEXES_TOOL = "tools/paperwhite2/follower_sexes.py";
const MOVES_TOOL = "tools/paperwhite2/moves.py";
const ABILITIES_TOOL = "tools/paperwhite2/abilities.py";
const MOVE = /^MOVE_[A-Z0-9_]+$/;
const ABILITY = /^ABILITY_[A-Z0-9_]+$/;

/** Add move's choices: from is a move's constant or "blank"; handlersLike a move, or "none" for no handlers. */
interface NewMoveBody { name: string; from: string; animation?: string; handlersLike?: string; effect?: string; description?: string; check?: boolean }
/** Add ability's choices: from is an ability's constant or "blank"; handlersLike an ability, or "none". */
interface NewAbilityBody { name: string; from: string; handlersLike?: string; moldBreakerIgnores?: boolean; description?: string; check?: boolean }

/** The build command's configure step ("python3 configure.py w2_us --hack"), or null when it has none. */
function configureStep(command: string): string | null {
  const first = command.split("&&")[0].trim();
  return /\bconfigure\.py\b/.test(first) ? first : null;
}

/** Runs moves.py or abilities.py and answers with its JSON, or its refusal as a 400. After a change of a list the
 * constants are read again and the page told at once, and the build's configure step runs again (build.ninja names
 * each move's folder, so ninja alone stops at a removed one); not while a build runs, which would read it half
 * written: the message says to build again, which configures first. */
async function entryTool(res: ServerResponse, tool: string, args: string[]) {
  const run = await python.tool(tool, args);
  if (run.code !== 0) return error(res, 400, toolMessage(run) || `${basename(tool)} failed`);
  const out = run.stdout.trim().split("\n").pop() ?? "{}";
  const result = JSON.parse(out) as { check?: boolean; changed?: string[]; message?: string; reconfigured?: boolean };
  // (a retirement changes no constant, but the pickers leave the retired out: the page reads both again)
  if (result.check === false && result.changed?.length) {
    python.invalidate();
    constantsSeen = constantsStamp();
    send({ type: "constants" });
  }
  if (result.check === false && result.changed?.some((p) => p.startsWith("generated/"))) {
    const configure = configureStep(settings.buildCommand);
    if (configure && existsSync(join(ROOT, "build.ninja")) && !builder.state.running) {
      const done = await new Promise<boolean>((ok) => execFile("bash", ["-lc", configure], { cwd: ROOT, maxBuffer: 16 << 20 }, (e) => ok(!e)));
      result.reconfigured = done;
      if (!done) result.message = `${result.message}; the build's configure step failed: build again to see why`;
    }
    res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
    res.end(JSON.stringify(result));
    return;
  }
  res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
  res.end(out);
}

/** A tool's message: the "message" of the JSON it printed, else its error output's last line. */
function toolMessage(run: { stdout: string; stderr: string }): string {
  try {
    return String((JSON.parse(run.stdout.trim().split("\n").pop() ?? "") as { message?: string }).message ?? "");
  } catch {
    return run.stderr.trim().split("\n").pop() ?? "";
  }
}

/** Runs pokemon_form.py and answers with its JSON, or its refusal as a 400. */
async function formTool(res: ServerResponse, args: string[]) {
  const run = await python.tool(POKEMON_FORM_TOOL, args);
  if (run.code !== 0) return error(res, 400, toolMessage(run) || "pokemon_form.py failed");
  res.writeHead(200, { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
  res.end(run.stdout.trim().split("\n").pop());
}

function runTool(script: string, args: string[]): Promise<{ ok: boolean; output: string }> {
  return new Promise((done) => {
    execFile(pythonFor(ROOT), [script, ...args], { cwd: ROOT, maxBuffer: 16 << 20 },
      (e, stdout, stderr) => done({ ok: !e, output: e ? `${stdout}${stderr}`.trim() : stdout.trim() }));
  });
}


/** Marks a map model's data.json written whole, with its texture set where it had none. */
async function markWritten(glbPath: string, textureSet: string) {
  const dataPath = glbPath.replace(/model\.glb$/, "data.json");
  let data = parseJson(readFileSync(project.abs(dataPath), "utf8"));
  const plain = data as Map<string, unknown>;
  if (plain.get("texture_set") === null) data = setIn(data, ["texture_set"], `MAP_TEXTURE_SET_${textureSet.toUpperCase()}`);
  if (plain.get("written") !== true) data = setIn(data, ["written"], true);
  if (data !== plain) await project.writeAtomic(dataPath, fileText(data));
}

/** A library object's model.glb under res/paperwhite2/map_objects/, or null. */
function libraryObjectGlb(path: string | undefined): string | null {
  const checked = project.checkPath(path ?? "");
  return checked && /^res\/paperwhite2\/map_objects\/[a-z0-9_]+\/model\.glb$/.test(checked) && existsSync(project.abs(checked)) ? checked : null;
}

/** A map model's model.glb under res/, or null. */
function mapModelGlb(path: string | undefined): string | null {
  const checked = project.checkPath(path ?? "");
  return checked && /^res\/field\/maps\/models\/[a-z0-9_]+\/model\.glb$/.test(checked) && existsSync(project.abs(checked)) ? checked : null;
}

function serveStatic(res: ServerResponse, pathname: string) {
  let file = join(DIST, decodeURIComponent(pathname));
  if (!file.startsWith(DIST) || !existsSync(file) || statSync(file).isDirectory()) file = join(DIST, "index.html");
  if (!existsSync(file)) return error(res, 404, "The page isn't built yet: run `npm start`, not the server alone");
  res.writeHead(200, {
    "Content-Type": TYPES[extname(file)] ?? "application/octet-stream",
    "Cache-Control": file.endsWith("index.html") ? "no-cache" : "max-age=31536000, immutable",
  });
  createReadStream(file).pipe(res);
}

const port = settings.port;
const allowedHosts = new Set([`localhost:${port}`, `127.0.0.1:${port}`, `localhost:${port + 1}`, `127.0.0.1:${port + 1}`]);

createServer(async (req, res) => {
  // Only pages from this computer, under this address: guards against another site reaching the API.
  if (!allowedHosts.has(req.headers.host ?? "")) return error(res, 403, "Open the editor at its own address");
  const url = new URL(req.url ?? "/", `http://${req.headers.host}`);
  const method = req.method ?? "GET";
  if (method !== "GET" && req.headers[WRITE_HEADER.toLowerCase()] !== "1") return error(res, 403, "Missing editor header");
  const route = routes[`${method} ${url.pathname}`];
  try {
    if (route) {
      await route(req, res, url);
      // A request that may have written files: the editor's own writes aren't reported as changes on disk (so open
      // documents don't reload), so the list of changes to commit is told here
      if (method !== "GET") gitMayHaveChanged();
    }
    else if (method === "GET" && url.pathname.startsWith("/res/")) serveResFile(res, url.pathname);
    else if (url.pathname.startsWith("/api/")) error(res, 404, "No such request");
    else serveStatic(res, url.pathname);
  } catch (e) {
    console.error(e);
    if (!res.headersSent) error(res, 500, (e as Error).message);
  }
}).on("error", (e: NodeJS.ErrnoException) => {
  if (e.code !== "EADDRINUSE") throw e;
  console.error(`Port ${port} is in use: the editor is probably running already (open http://localhost:${port}).`);
  console.error("Otherwise choose another port in editor/settings.local.json.");
  process.exit(1);
}).listen(port, "127.0.0.1", () => {
  console.log(`Paper White 2 editor: ${DEV ? `http://localhost:${port + 1} (dev)` : `http://localhost:${port}`}`);
  console.log(`Project: ${ROOT}; ${project.types().length} kinds of data found in res/`);
});

process.on("SIGINT", () => {
  python.stop();
  builder.stop();
  process.exit(0);
});
