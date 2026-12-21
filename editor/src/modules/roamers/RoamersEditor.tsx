// The Roamers page: the roaming legendaries (res/paperwhite2/roamers/roamers.json) and the routes they move between
// (routes.json), read from and saved to the files through the document store, so undo, the build's check on Save and
// changes on disk work as for any file. The schemas give each field's range, choices and hint; tools/paperwhite2/
// roamers.py packs them and docs/paperwhite2/design/roaming-legendaries.md says what each means. Each roamer's icon on
// the C-Gear's Map page (its cell of map_roamers.png and its colour) is edited here with a pixel preview; new icon art
// is imported on Graphics & Palettes' C-Gear page. Each roamer's hints on the gates' electronic boards ("hints", the
// text bank roamer_hints's messages) are edited in place, {route} shown as a chip on a board-like line. Laid out as the Ambients panel is: headed sections, a label column
// beside the controls, a hint under each.

import { useCallback, useEffect, useMemo, useRef, useState, type ReactNode } from "react";
import { api } from "../../api.ts";
import { documents, useDocuments, useFileEpoch } from "../../documents.ts";
import { navigate } from "../../navigation.ts";
import { fromPlain, getIn, toPlain, type JsonPath, type JsonValue } from "../../../shared/json.ts";
import { validate, type Constants, type Schema } from "../../../shared/schema.ts";
import { SearchSelect } from "../../shell/SearchSelect.tsx";
import { useToolActive } from "../active.ts";
import { schemaAt, useHeld } from "../followers/DocForm.tsx";
import type { Rgb } from "../palettes/pal.ts";
import { readIndexedPng, type IndexedImage } from "../palettes/png.ts";
import { SpeciesIcon } from "../pokemon/SpeciesIcon.tsx";
import { constantLabel, constantOptions } from "../schema-form/form.tsx";
import type { ToolProps } from "../types.ts";
import {
  COLOURS, NAME_PATTERN, ROAMERS_PATH, ROUTES_PATH, ROUTE_TOKEN, SHEET_PATH, cellRect, cellRgba, cleanName, graphProblems,
  groupConstant, hintLengthMax, hintParts, hintProblems, iconProblems, linked, linksBothWays, roamerCell, roamerConstant, roamerPalette, setLink, sharedColours, sheetLayout,
  withoutRoute, type RoamerIcon, type RoamerInfo, type RouteEntry, type SheetLayout,
} from "./model.ts";

const clamp = (n: number, lo: number, hi: number) => Math.max(lo, Math.min(hi, n));
const humanize = (s: string) => s.replace(/_/g, " ").replace(/^./, (c) => c.toUpperCase());
const placeLabel = (p: string) => constantLabel(p, "PLACE_");
const asList = (v: JsonValue | undefined): JsonValue[] => (Array.isArray(v) ? v : []);
const asMap = (v: JsonValue | undefined) => (v instanceof Map ? v : new Map<string, JsonValue>());

type Tab = "roamers" | "routes";

/** One file the page edits: its data, the schema at a path, and edits through the store. */
interface FileCtx {
  data: JsonValue;
  get(path: JsonPath): JsonValue | undefined;
  set(path: JsonPath, value: JsonValue | undefined): void;
  replace(value: JsonValue): void;
  schema(path: JsonPath): Schema;
}

function fileCtx(path: string, data: JsonValue | null, schema: Schema | null): FileCtx | null {
  if (data === null || !schema) return null;
  return {
    data,
    get: (p) => getIn(data, p),
    set: (p, v) => documents.edit(path, p, v),
    replace: (v) => documents.edit(path, [], v),
    schema: (p) => schemaAt(schema, p.map((k) => (typeof k === "number" ? 0 : k))),
  };
}

function Row({ label, hint, children }: { label: string; hint?: ReactNode; children: ReactNode }) {
  return (
    <>
      <span className="rm-label">{label}</span>
      <span className="rm-control">
        {children}
        {hint && <span className="muted rm-hint">{hint}</span>}
      </span>
    </>
  );
}

function Section({ title, summary, actions, children }: { title: string; summary?: ReactNode; actions?: ReactNode; children: ReactNode }) {
  return (
    <section className="rm-box">
      <h5>{title} {summary !== undefined && <span className="muted">{summary}</span>}{actions && <span className="rm-actions">{actions}</span>}</h5>
      {children}
    </section>
  );
}

function NumberInput({ file, path, unit }: { file: FileCtx; path: JsonPath; unit?: string }) {
  const s = file.schema(path);
  const min = s.minimum ?? 0, max = s.maximum ?? 65535;
  return (
    <>
      <input type="number" className="rm-number" min={min} max={max} value={Number(file.get(path) ?? min)}
             onChange={(e) => file.set(path, clamp(Math.round(Number(e.target.value) || 0), min, max))} />
      {unit && <span className="rm-unit">{unit}</span>}
    </>
  );
}

function Num({ file, path, label, unit }: { file: FileCtx; path: JsonPath; label: string; unit?: string }) {
  return <Row label={label} hint={file.schema(path).description}><NumberInput file={file} path={path} unit={unit} /></Row>;
}

// ---- The icons' sheet --------------------------------------------------------------------------------------------

/** map_roamers.png as indices, read again when the file changes on disk. */
function useSheet(): { image: IndexedImage | null; error: string | null } {
  const epoch = useFileEpoch(SHEET_PATH);
  const [state, setState] = useState<{ image: IndexedImage | null; error: string | null }>({ image: null, error: null });
  useEffect(() => {
    let live = true;
    api.asset(SHEET_PATH).then(readIndexedPng).then((image) => live && setState({ image, error: null }),
      (e: Error) => live && setState({ image: null, error: e.message }));
    return () => { live = false; };
  }, [epoch]);
  return state;
}

/** A cell of the sheet in a palette, drawn at a scale (a pixel preview). */
function CellCanvas({ image, layout, cell, palette, scale, title }: {
  image: IndexedImage; layout: SheetLayout; cell: number | null; palette: Rgb[]; scale: number; title?: string;
}) {
  const ref = useRef<HTMLCanvasElement>(null);
  const size = layout.size;
  useEffect(() => {
    const ctx = ref.current?.getContext("2d");
    if (!ctx) return;
    ctx.clearRect(0, 0, size, size);
    if (cell === null || cell >= layout.cells) return;
    const data = ctx.createImageData(size, size);
    data.data.set(cellRgba(image, cellRect(layout, cell), palette));
    ctx.putImageData(data, 0, 0);
  }, [image, layout, cell, palette, size]);
  return <canvas ref={ref} width={size} height={size} className="rm-cell" title={title}
                 style={{ width: size * scale, height: size * scale }} />;
}

const rgbCss = ([r, g, b]: Rgb) => `rgb(${r}, ${g}, ${b})`;

function roamerInfos(roamers: JsonValue | undefined): RoamerInfo[] {
  return asList(roamers).map((r) => {
    const m = asMap(r);
    const icon = m.get("icon") instanceof Map ? toPlain(m.get("icon")!) as RoamerIcon : null;
    return { name: String(m.get("name") ?? ""), species: String(m.get("species") ?? ""), group: String(m.get("group") ?? ""), icon };
  });
}

function MapIcon({ file, index, infos, groups, sheet }: {
  file: FileCtx; index: number; infos: RoamerInfo[]; groups: string[]; sheet: { image: IndexedImage | null; error: string | null };
}) {
  const me = infos[index];
  const path: JsonPath = ["roamers", index, "icon"];
  const { image, error } = sheet;
  const layout = image ? sheetLayout(image) : null;
  const shared = sharedColours(infos);
  const icon = me.icon;
  const setIcon = (next: RoamerIcon) => file.set(path, fromPlain(next));
  const cellCount = layout && !layout.byGroup ? layout.cells : 0;
  const problems = iconProblems(layout, infos);
  const palette = (colour: number) => (image ? roamerPalette(image.colors, colour) : []);
  const cellSchema = file.schema([...path, "cell"]);
  const colourSchema = file.schema([...path, "colour"]);
  return (
    <Section title="Map icon" summary={icon ? `cell ${icon.cell}, colour ${icon.colour}` : "none"}
             actions={<button className="link" onClick={() => navigate("graphics", { page: "cgear", target: "map_roamers" })}
                              title="Import new shapes for the sheet: Graphics & Palettes → C-Gear → Map roamers">Import icon art…</button>}>
      <p className="muted rm-note">Where the roamer is, the C-Gear's Map page shows its cell of map_roamers.png in a palette of its own: the sheet's, with the roamer's colour in index 1. Only index 1 differs between roamers; 8-15 are outlines and shading every roamer shares.</p>
      {error && <p className="rm-error">{SHEET_PATH}: {error}</p>}
      {!icon ? (
        <div className="rm-grid">
          <Row label="Icon" hint={file.schema(path).description}>
            <button onClick={() => setIcon({ cell: Math.max(0, groups.indexOf(me.group)), colour: COLOURS[0] })}>Give it an icon</button>
          </Row>
        </div>
      ) : image && layout && (
        <div className="rm-grid">
          <Row label="Preview" hint={`The sheet is ${layout.kind}.`}>
            <span className="rm-preview">
              <CellCanvas image={image} layout={layout} cell={roamerCell(layout, icon, groups.indexOf(me.group))} palette={palette(icon.colour)} scale={64 / layout.size} />
              <CellCanvas image={image} layout={layout} cell={roamerCell(layout, icon, groups.indexOf(me.group))} palette={palette(icon.colour)} scale={1} title="As big as the game draws it" />
            </span>
          </Row>
          <Row label="Cell" hint={layout.byGroup ? "The old 64 by 32 sheet without its trios' row gives each roamer its group's silhouette, whatever its cell; import a sheet of cells to choose." : cellSchema.description}>
            <span className="rm-cells">
              {Array.from({ length: Math.max(cellCount, icon.cell + 1) }, (_, c) => (
                <button key={c} className={`rm-cell-button${icon.cell === c ? " active" : ""}`} disabled={layout.byGroup}
                        title={c < cellCount ? `Cell ${c}` : `Cell ${c} isn't in the sheet`} onClick={() => setIcon({ ...icon, cell: c })}>
                  <CellCanvas image={image} layout={layout} cell={c < cellCount ? c : null} palette={palette(icon.colour)} scale={32 / layout.size} />
                  <span className="muted">{c}</span>
                </button>
              ))}
            </span>
          </Row>
          <Row label="Colour" hint={colourSchema.description}>
            <span className="rm-swatches">
              {COLOURS.map((c) => {
                const others = (shared.get(c) ?? []).filter((n) => n !== me.name);
                return (
                  <button key={c} className={`rm-swatch${icon.colour === c ? " active" : ""}`} onClick={() => setIcon({ ...icon, colour: c })}
                          title={`Index ${c}${others.length ? `, also ${others.join(", ")}'s` : ""}`}>
                    <span className="rm-swatch-colour" style={{ background: rgbCss(image.colors[c] ?? [0, 0, 0]) }} />
                    <span className="muted">{c}{others.length ? ` · ${others.join(", ")}` : ""}</span>
                  </button>
                );
              })}
            </span>
          </Row>
          <Row label="Every roamer" hint="Each roamer's icon as the Map page shows it. The colours themselves are map_roamers.png's palette (2-7): change them in the sheet and import it again.">
            <span className="rm-all-icons">
              {infos.map((r, i) => (
                <span key={i} className={`rm-all-icon${i === index ? " active" : ""}`}>
                  {r.icon || layout.byGroup
                    ? <CellCanvas image={image} layout={layout} cell={roamerCell(layout, r.icon, groups.indexOf(r.group))} palette={palette(r.icon?.colour ?? SILHOUETTE_FALLBACK)} scale={32 / layout.size} />
                    : <span className="rm-cell" style={{ width: 32, height: 32 }} />}
                  <span className="muted">{r.name}</span>
                </span>
              ))}
            </span>
          </Row>
        </div>
      )}
      {problems.length > 0 && <p className="rm-error">{problems.join(" ")}</p>}
    </Section>
  );
}
const SILHOUETTE_FALLBACK = 1;

// ---- Roamers -----------------------------------------------------------------------------------------------------

function RoamerSections({ file, index, constants, routes, infos, sheet }: {
  file: FileCtx; index: number; constants: Constants; routes: RouteEntry[]; infos: RoamerInfo[];
  sheet: { image: IndexedImage | null; error: string | null };
}) {
  const base: JsonPath = ["roamers", index];
  const roamer = asMap(file.get(base));
  const groups = asList(file.get(["groups"])).map(String);
  const group = String(roamer.get("group") ?? "");
  const methods = asList(roamer.get("methods")).map(String);
  const methodChoices = (file.schema([...base, "methods", 0]).enum ?? []) as string[];
  const weathers = (file.schema([...base, "weather"]).enum ?? []) as string[];
  const weather = String(roamer.get("weather") ?? "none");
  const chosen = roamer.has("routes") ? asList(roamer.get("routes")).map(String) : null;
  const name = String(roamer.get("name") ?? "");
  const form = roamer.get("form");
  return (
    <>
      <Section title="Roamer" summary={`${roamerConstant(name)}, level ${Number(roamer.get("level"))}`}>
        <div className="rm-grid">
          <Row label="Name" hint={`${file.schema([...base, "name"]).description}. Scripts that name ${roamerConstant(name)} need the new name too.`}>
            <input className={`rm-text${NAME_PATTERN.test(name) ? "" : " invalid"}`} value={name}
                   onChange={(e) => file.set([...base, "name"], cleanName(e.target.value))} />
          </Row>
          <Row label="Species">
            <SearchSelect value={String(roamer.get("species") ?? "")} options={constantOptions(constants, "SPECIES_")}
                          onChange={(v) => file.set([...base, "species"], v)} />
          </Row>
          <Row label="Form" hint={file.schema([...base, "form"]).description}>
            {form === undefined ? <button onClick={() => file.set([...base, "form"], 1)}>Set a form</button> : (
              <>
                <NumberInput file={file} path={[...base, "form"]} />
                <button className="rm-x" title="The first form (left out of the file)" onClick={() => file.set([...base, "form"], undefined)}>×</button>
              </>
            )}
          </Row>
          <Num file={file} path={[...base, "level"]} label="Level" unit="fixed" />
          <Row label="Group" hint={`What a script releases it with (${groupConstant(group)}); the groups are edited above.`}>
            <span className="view-switch">
              {groups.map((g) => (
                <button key={g} className={g === group ? "active" : ""} onClick={() => file.set([...base, "group"], g)}>{humanize(g)}</button>
              ))}
            </span>
          </Row>
        </div>
      </Section>
      <Section title="Encounters" summary={`${Number(roamer.get("odds"))}% of ${methods.join(" and ")} encounters on its route`}>
        <div className="rm-grid">
          <Num file={file} path={[...base, "odds"]} label="Odds" unit="% of encounters" />
          <Row label="Met by" hint={file.schema([...base, "methods"]).description}>
            <span className="rm-chips">
              {methodChoices.map((m) => {
                const on = methods.includes(m);
                return (
                  <button key={m} className={`rm-toggle${on ? " active" : ""}`} disabled={on && methods.length <= 1}
                          onClick={() => file.set([...base, "methods"], on ? methods.filter((x) => x !== m) : methodChoices.filter((x) => x === m || methods.includes(x)))}>
                    {humanize(m)}
                  </button>
                );
              })}
            </span>
          </Row>
          <Row label="Weather" hint={file.schema([...base, "weather"]).description}>
            <span className="view-switch rm-wrap">
              {weathers.map((w) => (
                <button key={w} className={w === weather ? "active" : ""} onClick={() => file.set([...base, "weather"], w)}>{humanize(w)}</button>
              ))}
            </span>
          </Row>
        </div>
      </Section>
      <Section title="Routes" summary={chosen ? `${chosen.length} of ${routes.length} routes` : `all ${routes.length} routes`}>
        <div className="rm-grid">
          <Row label="Roams" hint={file.schema([...base, "routes"]).description}>
            <span className="view-switch">
              <button className={chosen ? "" : "active"} onClick={() => file.set([...base, "routes"], undefined)}>Every route</button>
              <button className={chosen ? "active" : ""} onClick={() => !chosen && file.set([...base, "routes"], routes.map((r) => r.place))}>Chosen routes</button>
            </span>
          </Row>
          {chosen && (
            <Row label="Its routes" hint="Click a route to take it in or leave it out. Only the routes with a step rate for its methods in the wild encounters' data count; the build checks that at least 2 do.">
              <span className="rm-chips">
                {routes.map((r) => {
                  const on = chosen.includes(r.place);
                  return (
                    <button key={r.place} className={`rm-toggle${on ? " active" : ""}`} disabled={on && chosen.length <= 1}
                            onClick={() => file.set([...base, "routes"], on ? chosen.filter((p) => p !== r.place) : routes.map((x) => x.place).filter((p) => p === r.place || chosen.includes(p)))}>
                      {placeLabel(r.place)}
                    </button>
                  );
                })}
              </span>
            </Row>
          )}
        </div>
      </Section>
      <GateHints file={file} index={index} example={chosen?.[0] ?? routes[0]?.place ?? "PLACE_ROUTE_1"} />
      <MapIcon file={file} index={index} infos={infos} groups={groups} sheet={sheet} />
    </>
  );
}

// ---- The gates' boards' hints ------------------------------------------------------------------------------------

/** One hint: the text with {route} typed or inserted, and under it the board's line with the route as a chip. */
function HintRow({ text, max, example, onChange, onRemove }: {
  text: string; max: number; example: string; onChange(text: string): void; onRemove(): void;
}) {
  const ref = useRef<HTMLInputElement>(null);
  const problems = hintProblems(text);
  const insertRoute = () => {
    const input = ref.current;
    const at = input?.selectionStart ?? text.length, end = input?.selectionEnd ?? at;
    onChange((text.slice(0, at) + ROUTE_TOKEN + text.slice(end)).slice(0, max));
    requestAnimationFrame(() => { input?.focus(); input?.setSelectionRange(at + ROUTE_TOKEN.length, at + ROUTE_TOKEN.length); });
  };
  return (
    <div className="rm-hint-row">
      <span className="rm-hint-edit">
        <input ref={ref} className={`rm-hint-text${problems.length || !text ? " invalid" : ""}`} value={text} maxLength={max}
               onChange={(e) => onChange(e.target.value.replace(/\n/g, " "))} />
        <button onClick={insertRoute} title={`Insert ${ROUTE_TOKEN} at the cursor: the roamer's route's name on the board`}>+ Route</button>
        <span className="rm-unit">{text.length}/{max}</span>
        <button className="rm-x" title="Remove this hint" onClick={onRemove}>×</button>
      </span>
      <span className="rm-board" title={`On the board, ${ROUTE_TOKEN} is the route the roamer is on then (here ${placeLabel(example)})`}>
        {hintParts(text).map((part, i) => (part.kind === "route"
          ? <span key={i} className="rm-route-chip">{placeLabel(example)}</span>
          : <span key={i}>{part.text}</span>))}
      </span>
      {problems.length > 0 && <span className="rm-error">{problems.join(" ")}</span>}
    </div>
  );
}

function GateHints({ file, index, example }: { file: FileCtx; index: number; example: string }) {
  const path: JsonPath = ["roamers", index, "hints"];
  const hints = asList(file.get(path)).map(String);
  const schema = file.schema(path);
  const max = schema.maxItems ?? 8;
  const length = hintLengthMax(file.schema([...path, 0]).pattern);
  const chance = Number(file.get(["hint_chance"]) ?? 0);
  const set = (next: string[]) => file.set(path, next.length ? next : undefined);
  return (
    <Section title="Gate board hints" summary={hints.length ? `${hints.length} hint${hints.length === 1 ? "" : "s"}, one at random` : "none: the boards never hint at it"}
             actions={<button disabled={hints.length >= max} onClick={() => set([...hints, `◆ Strange sightings on ${ROUTE_TOKEN}!`])}>+ Add hint</button>}>
      <p className="muted rm-note">{schema.description}. Each time the player enters a gate, its electronic board shows a roaming roamer's hint among its news at {chance}% (the chance is under Gate boards above), the roamers nearer the gate more likely. The original's news starts with ◆ or ◇.</p>
      {hints.length === 0 && <p className="muted rm-note">No hints yet.</p>}
      <div className="rm-grid">
        {hints.map((hint, i) => (
          <Row key={i} label={`Hint ${i + 1}`}>
            <HintRow text={hint} max={length} example={example}
                     onChange={(text) => set(hints.map((h, j) => (j === i ? text : h)))}
                     onRemove={() => set(hints.filter((_, j) => j !== i))} />
          </Row>
        ))}
      </div>
    </Section>
  );
}

function GroupsSection({ file }: { file: FileCtx }) {
  const groups = asList(file.get(["groups"])).map(String);
  const roamers = asList(file.get(["roamers"]));
  const [adding, setAdding] = useState("");
  const max = file.schema(["groups"]).maxItems ?? 8;
  const rename = (from: string, to: string) => {
    const data = toPlain(file.data) as { groups: string[]; roamers: { group: string }[] };
    data.groups = data.groups.map((g) => (g === from ? to : g));
    for (const r of data.roamers) if (r.group === from) r.group = to;
    file.replace(fromPlain(data));
  };
  return (
    <Section title="Groups" summary={`${groups.length} groups a script releases together`}>
      <p className="muted rm-note">{file.schema(["groups"]).description}. Renaming one renames it for its roamers; scripts that name its ROAMER_GROUP_ constant need the new name too.</p>
      <div className="rm-chips">
        {groups.map((g, i) => {
          const members = roamers.filter((r) => asMap(r).get("group") === g).length;
          return (
            <span key={i} className="rm-chip">
              <input className={`rm-text${NAME_PATTERN.test(g) ? "" : " invalid"}`} value={g} onChange={(e) => rename(g, cleanName(e.target.value))} />
              <span className="muted">{members} roamer{members === 1 ? "" : "s"}</span>
              <button className="rm-x" title={members ? "Its roamers need another group first" : "Remove"} disabled={members > 0 || groups.length <= 1}
                      onClick={() => file.set(["groups"], groups.filter((x) => x !== g))}>×</button>
            </span>
          );
        })}
        {groups.length < max && (
          <span className="rm-chip">
            <input className="rm-text" placeholder="new group" value={adding} onChange={(e) => setAdding(cleanName(e.target.value))} />
            <button disabled={!NAME_PATTERN.test(adding) || groups.includes(adding)} onClick={() => { file.set(["groups"], [...groups, adding]); setAdding(""); }}>+ Add</button>
          </span>
        )}
      </div>
    </Section>
  );
}

function RoamersTab({ file, routes, constants }: { file: FileCtx; routes: RouteEntry[]; constants: Constants }) {
  const list = asList(file.get(["roamers"]));
  const infos = roamerInfos(file.get(["roamers"]));
  const [chosen, setChosen] = useState(0);
  const index = Math.min(chosen, list.length - 1);
  const sheet = useSheet();
  const layout = sheet.image ? sheetLayout(sheet.image) : null;
  const groups = asList(file.get(["groups"])).map(String);
  const max = file.schema(["roamers"]).maxItems ?? 8;
  const move = (from: number, to: number) => {
    const next = [...list];
    const [item] = next.splice(from, 1);
    next.splice(to, 0, item);
    file.set(["roamers"], next);
    setChosen(to);
  };
  const add = () => {
    let name = "roamer";
    for (let n = 2; infos.some((r) => r.name === name); n++) name = `roamer_${n}`;
    const template = asMap(list[index]);
    file.set(["roamers"], [...list, fromPlain({
      name, species: template.get("species") ?? "SPECIES_BULBASAUR", level: 50, group: groups[0], odds: 50, methods: ["walk"],
      weather: "none", icon: { cell: 0, colour: COLOURS[0] },
    })]);
    setChosen(list.length);
  };
  return (
    <>
      <Section title="Movement" summary={`a move every ${Number(file.get(["move_minutes"]))} minutes`}>
        <div className="rm-grid">
          <Num file={file} path={["move_minutes"]} label="Stays on a route" unit="minutes" />
          <Num file={file} path={["offline_moves_max"]} label="Most moves at once" unit="moves" />
          <Num file={file} path={["scatter_links"]} label="Scatter after a battle" unit="links away" />
        </div>
      </Section>
      <Section title="Gate boards" summary={`a hint on ${Number(file.get(["hint_chance"]))}% of the boards`}>
        <div className="rm-grid">
          <Num file={file} path={["hint_chance"]} label="Hint chance" unit="% of the times a gate is entered" />
        </div>
      </Section>
      <GroupsSection file={file} />
      <Section title="Roamers" summary={`${list.length} of ${max}, in their ROAMER_* order`}
               actions={<>
                 <button disabled={index <= 0} onClick={() => move(index, index - 1)} title="Earlier: changes the IDs, which the save keeps by slot">◀ Move</button>
                 <button disabled={index >= list.length - 1} onClick={() => move(index, index + 1)} title="Later: changes the IDs, which the save keeps by slot">Move ▶</button>
                 <button disabled={list.length >= max} onClick={add}>+ Add roamer</button>
                 <button disabled={list.length <= 1} onClick={() => { if (confirm(`Remove ${infos[index].name}?`)) { file.set(["roamers"], list.filter((_, i) => i !== index)); setChosen(Math.max(0, index - 1)); } }}>Remove</button>
               </>}>
        <div className="rm-roamer-list">
          {infos.map((r, i) => (
            <button key={i} className={`rm-roamer${i === index ? " active" : ""}`} onClick={() => setChosen(i)}>
              <SpeciesIcon species={r.species} size={32} />
              {sheet.image && layout && (r.icon || layout.byGroup) && (
                <CellCanvas image={sheet.image} layout={layout} cell={roamerCell(layout, r.icon, groups.indexOf(r.group))}
                            palette={roamerPalette(sheet.image.colors, r.icon?.colour ?? 1)} scale={16 / layout.size} />
              )}
              <span>{humanize(r.name)}</span>
              <span className="muted">{i}</span>
            </button>
          ))}
        </div>
        <p className="muted rm-note">The save keeps each roamer by its place in this list: moving one or removing one shifts the others' IDs, so do it before a save has released them.</p>
      </Section>
      {list.length > 0 && <RoamerSections file={file} index={index} constants={constants} routes={routes} infos={infos} sheet={sheet} />}
    </>
  );
}

// ---- Routes ------------------------------------------------------------------------------------------------------

interface RoutePlace { place: string; x: number; y: number; zones: string[] }

/** Where each route place is on the town map: the town map place (type 1) of one of its outdoor zones (headers that
 * name the place, map type 0), as roamers.py finds it. */
function useRoutePositions(): Map<string, RoutePlace> {
  const [positions, setPositions] = useState(new Map<string, RoutePlace>());
  useEffect(() => {
    let live = true;
    Promise.all([api.data("res/field/zones/zone.schema.json", ["place", "map_type"]), api.data("res/town_map/place.schema.json", ["zone", "type", "position"])])
      .then(([zones, places]) => {
        const byZone = new Map(places.filter((p) => p.data.type === 1).map((p) => [String(p.data.zone), p.data.position as { x: number; y: number }]));
        const out = new Map<string, RoutePlace>();
        for (const z of zones) {
          if (z.data.map_type !== 0 || typeof z.data.place !== "string") continue;
          const zone = `ZONE_${z.path.replace(/^.*\//, "").replace(/\.json$/, "").toUpperCase()}`;
          const place = z.data.place;
          const entry = out.get(place) ?? { place, x: NaN, y: NaN, zones: [] };
          entry.zones.push(zone);
          const at = byZone.get(zone);
          if (at && Number.isNaN(entry.x)) { entry.x = at.x; entry.y = at.y; }
          out.set(place, entry);
        }
        if (live) setPositions(out);
      }).catch(() => {});
    return () => { live = false; };
  }, []);
  return positions;
}

let townMapImage: Promise<string | null> | null = null;

function RouteMap({ routes, positions, chosen, onChoose, onLink }: {
  routes: RouteEntry[]; positions: Map<string, RoutePlace>; chosen: string | null; onChoose(place: string): void; onLink(place: string): void;
}) {
  const [image, setImage] = useState<string | null>(null);
  useEffect(() => {
    let live = true;
    townMapImage ??= api.townMap().then((m) => m.image).catch(() => null);
    void townMapImage.then((i) => live && setImage(i));
    return () => { live = false; };
  }, []);
  const at = (p: string) => positions.get(p);
  const links = linksBothWays(routes);
  const drawn = new Set<string>();
  return (
    <svg className="rm-map" viewBox="0 0 256 176" role="img" aria-label="The roamers' routes on the town map">
      <rect x="0" y="0" width="256" height="176" className="rm-map-bg" />
      {image && <image href={image} x="0" y="0" width="256" height="176" style={{ imageRendering: "pixelated" }} opacity={0.55} />}
      {routes.flatMap((r) => [...(links.get(r.place) ?? [])].map((l) => {
        const key = [r.place, l].sort().join("|");
        const a = at(r.place), b = at(l);
        if (drawn.has(key) || !a || !b || Number.isNaN(a.x) || Number.isNaN(b.x)) return null;
        drawn.add(key);
        const lit = chosen === r.place || chosen === l;
        return <line key={key} x1={a.x} y1={a.y} x2={b.x} y2={b.y} className={`rm-map-link${lit ? " lit" : ""}`} />;
      }))}
      {routes.map((r) => {
        const p = at(r.place);
        if (!p || Number.isNaN(p.x)) return null;
        const isLinked = chosen !== null && chosen !== r.place && linked(routes, chosen, r.place);
        return (
          <g key={r.place} className={`rm-map-route${chosen === r.place ? " chosen" : ""}${isLinked ? " linked" : ""}`}
             onClick={(e) => (e.shiftKey && chosen && chosen !== r.place ? onLink(r.place) : onChoose(r.place))}>
            <circle cx={p.x} cy={p.y} r={4} />
            <text x={p.x + 5} y={p.y - 4}>{placeLabel(r.place).replace(/^Route /, "")}</text>
            <title>{placeLabel(r.place)}{chosen && chosen !== r.place ? ` (Shift+click to ${isLinked ? "unlink from" : "link to"} ${placeLabel(chosen)})` : ""}</title>
          </g>
        );
      })}
    </svg>
  );
}

function RoutesTab({ file, roamers, constants }: { file: FileCtx; roamers: FileCtx | null; constants: Constants }) {
  const routes = (toPlain(file.get(["routes"]) ?? []) as RouteEntry[]);
  const positions = useRoutePositions();
  const [chosen, setChosen] = useState<string | null>(routes[0]?.place ?? null);
  const index = routes.findIndex((r) => r.place === chosen);
  const route = index >= 0 ? routes[index] : null;
  const problems = graphProblems(routes);
  const both = linksBothWays(routes);
  const placeOptions = constantOptions(constants, "PLACE_");
  const max = file.schema(["routes"]).maxItems ?? 32;
  const setRoutes = (next: RouteEntry[]) => file.set(["routes"], fromPlain(next));
  const toggleLink = (other: string) => {
    if (!chosen) return;
    setRoutes(setLink(routes, chosen, other, !linked(routes, chosen, other)));
  };
  const missing = routes.filter((r) => { const p = positions.get(r.place); return positions.size > 0 && (!p || Number.isNaN(p.x)); });
  const remove = () => {
    if (!route || !confirm(`Remove ${placeLabel(route.place)} and its links? Roamers that list it lose it.`)) return;
    setRoutes(withoutRoute(routes, route.place));
    // The roamers that list the route lose it (roamers.py refuses a route that isn't in routes.json)
    if (roamers) {
      asList(roamers.get(["roamers"])).forEach((r, i) => {
        const listed = asMap(r).get("routes");
        if (Array.isArray(listed) && listed.includes(route.place)) roamers.set(["roamers", i, "routes"], listed.filter((p) => p !== route.place));
      });
    }
    setChosen(routes.find((r) => r.place !== route.place)?.place ?? null);
  };
  const rename = (place: string) => {
    if (!route || routes.some((r) => r.place === place)) return;
    setRoutes(routes.map((r) => (r.place === route.place ? { ...r, place } : { ...r, links: r.links.map((l) => (l === route.place ? place : l)) })));
    setChosen(place);
  };
  return (
    <>
      <Section title="Route map" summary={`${routes.length} routes, ${[...both.values()].reduce((n, s) => n + s.size, 0) / 2} links`}>
        <p className="muted rm-note">{file.schema([]).description} Click a route to choose it; Shift+click another to link or unlink them.</p>
        <RouteMap routes={routes} positions={positions} chosen={chosen} onChoose={setChosen} onLink={toggleLink} />
        {missing.length > 0 && <p className="rm-error">Not on the town map as a route: {missing.map((r) => placeLabel(r.place)).join(", ")}.</p>}
        {problems.length > 0 && <p className="rm-error">{problems.join(" ")}</p>}
      </Section>
      {route && (
        <Section title={placeLabel(route.place)} summary={`${both.get(route.place)?.size ?? 0} links`}
                 actions={<>
                   <button disabled={routes.length >= max} onClick={() => {
                     const free = placeOptions.find((o) => /^PLACE_ROUTE_/.test(o.value) && !routes.some((r) => r.place === o.value));
                     if (!free) return;
                     setRoutes([...routes, { place: free.value, links: route ? [route.place] : [] }]);
                     setChosen(free.value);
                   }}>+ Add route</button>
                   <button disabled={routes.length <= 2} onClick={remove}>Remove</button>
                 </>}>
          <div className="rm-grid">
            <Row label="Place" hint={`The town map place it is; its outdoor zones: ${positions.get(route.place)?.zones.map((z) => constantLabel(z, "ZONE_")).join(", ") || "none found"}.`}>
              <SearchSelect value={route.place} options={placeOptions} onChange={rename} />
            </Row>
            <Row label="Links" hint="The routes a player walks, surfs or sails to from it through at most a town or a bridge; a link goes both ways and is listed on one side.">
              <span className="rm-chips">
                {[...(both.get(route.place) ?? [])].map((l) => (
                  <span key={l} className="rm-chip">
                    <button className="link" onClick={() => setChosen(l)}>{placeLabel(l)}</button>
                    {!route.links.includes(l) && <span className="muted">(listed there)</span>}
                    <button className="rm-x" title="Unlink" onClick={() => toggleLink(l)}>×</button>
                  </span>
                ))}
                <SearchSelect value="" placeholder="Link to…" options={routes.filter((r) => r.place !== route.place && !linked(routes, route.place, r.place)).map((r) => ({ value: r.place, label: placeLabel(r.place) }))}
                              onChange={(v) => v && toggleLink(v)} />
              </span>
            </Row>
            <Row label="Note" hint={file.schema(["routes", 0, "note"]).description}>
              <input className="rm-wide" value={route.note ?? ""} onChange={(e) => file.set(["routes", index, "note"], e.target.value || undefined)} />
            </Row>
          </div>
        </Section>
      )}
    </>
  );
}

// ---- The page ----------------------------------------------------------------------------------------------------

export function RoamersEditor({ constants }: ToolProps) {
  const roamersHeld = useHeld(ROAMERS_PATH);
  const routesHeld = useHeld(ROUTES_PATH);
  const { docs } = useDocuments();
  const toolActive = useToolActive();
  const [tab, setTab] = useState<Tab>("roamers");
  const roamers = useMemo(() => fileCtx(ROAMERS_PATH, roamersHeld.data, roamersHeld.schema), [roamersHeld.data, roamersHeld.schema]);
  const routes = useMemo(() => fileCtx(ROUTES_PATH, routesHeld.data, routesHeld.schema), [routesHeld.data, routesHeld.schema]);
  const paths = [ROAMERS_PATH, ROUTES_PATH];
  const unsaved = paths.some((p) => docs.get(p)?.dirty);

  const save = useCallback(async () => {
    for (const p of [ROAMERS_PATH, ROUTES_PATH]) if (documents.get(p)?.dirty) await documents.save(p);
  }, []);
  useEffect(() => {
    if (!toolActive) return;
    const onKey = (e: KeyboardEvent) => {
      if (!(e.ctrlKey || e.metaKey) || e.key.toLowerCase() !== "s") return;
      e.preventDefault(); e.stopPropagation(); save();
    };
    window.addEventListener("keydown", onKey, true);
    return () => window.removeEventListener("keydown", onKey, true);
  }, [save, toolActive]);

  const errors = useMemo(() => [
    ...(roamersHeld.data !== null && roamersHeld.schema ? validate(roamersHeld.data, roamersHeld.schema, constants).map((e) => `roamers.json ${e.path.join(".")}: ${e.message}`) : []),
    ...(routesHeld.data !== null && routesHeld.schema ? validate(routesHeld.data, routesHeld.schema, constants).map((e) => `routes.json ${e.path.join(".")}: ${e.message}`) : []),
  ], [roamersHeld.data, roamersHeld.schema, routesHeld.data, routesHeld.schema, constants]);
  const routeList = routes ? (toPlain(routes.get(["routes"]) ?? []) as RouteEntry[]) : [];
  const saveErrors = paths.map((p) => docs.get(p)?.saveError && `${p}: ${docs.get(p)!.saveError}`).filter(Boolean);
  const heldError = roamersHeld.error ?? routesHeld.error;

  return (
    <div className="rm-editor">
      <header className="rm-header">
        <h2>Roamers</h2>
        <span className="muted rm-note">The roaming legendaries, the routes they move between, and their icons on the C-Gear's Map.</span>
        <span className="spacer" />
        {unsaved && <span className="muted">unsaved</span>}
        <button onClick={() => paths.forEach((p) => documents.get(p)?.dirty && documents.reload(p))} disabled={!unsaved}>Revert</button>
        <button className="primary" onClick={save} disabled={!unsaved} title="Ctrl+S">Save</button>
      </header>
      {saveErrors.map((e, i) => <div key={i} className="rm-error rm-bar">{e}</div>)}
      {heldError ? <p className="rm-error rm-bar">{heldError}</p> : !roamers || !routes ? <p className="muted rm-bar">Reading the roamers…</p> : (
        <div className="rm-page">
          {errors.length > 0 && <div className="rm-error rm-bar">{errors.slice(0, 5).join("; ")}</div>}
          <div className="rm-tabs view-switch">
            <button className={tab === "roamers" ? "active" : ""} onClick={() => setTab("roamers")}>Roamers</button>
            <button className={tab === "routes" ? "active" : ""} onClick={() => setTab("routes")}>Routes</button>
          </div>
          {tab === "roamers" && <RoamersTab file={roamers} routes={routeList} constants={constants} />}
          {tab === "routes" && <RoutesTab file={routes} roamers={roamers} constants={constants} />}
        </div>
      )}
    </div>
  );
}
