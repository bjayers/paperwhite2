// The Conditions page: the shared condition table's own files (res/paperwhite2/conditions/, condition.schema.json,
// compiled by tools/paperwhite2/conditions.py; docs/paperwhite2/design/conditions.md): the scripts' conditions
// (CheckCondition's IDs), the named zone groups and terrain groups that conditions everywhere can name, and the debug
// menu's sample rules. Read from and saved to the files through the document store, so undo, the build's check on Save
// and changes on disk work as for any file. A rule's condition is the Overworld Editor's condition editor (the same
// format as spawns, ambients and the follower's rules). Laid out as the Ambients panel is: headed sections, a label
// column beside the controls, a hint under each.

import { useCallback, useEffect, useMemo, useState, type ReactNode } from "react";
import { api } from "../../api.ts";
import { documents, useDocuments } from "../../documents.ts";
import { fromPlain, getIn, toPlain, type JsonPath, type JsonValue } from "../../../shared/json.ts";
import { validate, type Constants, type Schema, type SchemaError } from "../../../shared/schema.ts";
import { SearchSelect, type Option } from "../../shell/SearchSelect.tsx";
import { useToolActive } from "../active.ts";
import { schemaAt, useHeld } from "../followers/DocForm.tsx";
import { ConditionEditor } from "../overworld/SpawnPanel.tsx";
import { conditionSummary, type Condition } from "../overworld/spawns.ts";
import { constantLabel, constantOptions, type FormContext } from "../schema-form/form.tsx";
import type { ToolProps } from "../types.ts";
import {
  DEBUG_SAMPLES_PATH, FIELD_MAP_HEADER, GROUP_NAME, RULE_NAME, SCRIPT_CONDITIONS_PATH, TERRAIN_GROUPS_PATH, TERRAIN_NAME,
  ZONE_GROUPS_PATH, groupZones, renameInRules, renameKey, rulesNaming, scriptConstant, terrainConstant, tileNames, type ZoneGroup,
} from "./model.ts";

type Tab = "script" | "zones" | "terrain" | "debug";
const TABS: [Tab, string][] = [["script", "Script conditions"], ["zones", "Zone groups"], ["terrain", "Terrain groups"], ["debug", "Debug samples"]];
const PATHS = [SCRIPT_CONDITIONS_PATH, ZONE_GROUPS_PATH, TERRAIN_GROUPS_PATH, DEBUG_SAMPLES_PATH];
const FILE_OF = (path: string) => path.replace(/^.*\//, "");

const clamp = (n: number, lo: number, hi: number) => Math.max(lo, Math.min(hi, n));
const asList = (v: JsonValue | undefined): JsonValue[] => (Array.isArray(v) ? v : []);
const asMap = (v: JsonValue | undefined) => (v instanceof Map ? v : new Map<string, JsonValue>());

interface Rule { name: string; when?: Record<string, unknown>; priority?: number; weight?: number }

/** A held file of the page: its data and schema, its check, and edits through the store. */
interface FileCtx {
  path: string;
  data: JsonValue;
  root: Schema;
  errors: SchemaError[];
  get(path: JsonPath): JsonValue | undefined;
  set(path: JsonPath, value: JsonValue | undefined): void;
  schema(path: JsonPath): Schema;
  form: FormContext;
}

function useFile(path: string, constants: Constants): { file: FileCtx | null; error: string | null } {
  const { data, schema, error } = useHeld(path);
  const file = useMemo((): FileCtx | null => {
    if (data === null || !schema) return null;
    const errors = validate(data, schema, constants);
    return {
      path, data, root: schema, errors,
      get: (p) => getIn(data, p),
      set: (p, v) => documents.edit(path, p, v),
      schema: (p) => schemaAt(schema, p.map((k) => (typeof k === "number" ? 0 : k))),
      form: {
        root: schema, constants, errors,
        edit: (p, v) => documents.edit(path, p, v),
        amend: (p, v) => documents.amend(path, p, v),
      },
    };
  }, [path, data, schema, constants]);
  return { file, error };
}

function Row({ label, hint, children }: { label: string; hint?: ReactNode; children: ReactNode }) {
  return (
    <>
      <span className="cd-label">{label}</span>
      <span className="cd-control">
        {children}
        {hint && <span className="muted cd-hint">{hint}</span>}
      </span>
    </>
  );
}

function Section({ title, summary, actions, children }: { title: ReactNode; summary?: ReactNode; actions?: ReactNode; children: ReactNode }) {
  return (
    <section className="cd-box">
      <h5>{title} {summary !== undefined && <span className="muted">{summary}</span>}{actions && <span className="cd-actions">{actions}</span>}</h5>
      {children}
    </section>
  );
}

/** A list of names (constants or group names) as chips, each removable, with a picker to add one. */
function NameList({ values, options, onChange, placeholder, empty }: {
  values: string[]; options: Option[]; onChange(next: string[]): void; placeholder: string; empty?: string;
}) {
  const label = (v: string) => options.find((o) => o.value === v)?.label ?? v;
  return (
    <span className="cd-chips">
      {!values.length && empty && <span className="muted">{empty}</span>}
      {values.map((v) => (
        <span key={v} className="cd-chip" title={v}>
          {label(v)}
          <button className="cd-x" title="Remove" onClick={() => onChange(values.filter((x) => x !== v))}>×</button>
        </span>
      ))}
      <SearchSelect value="" placeholder={placeholder} options={options.filter((o) => !values.includes(o.value))}
                    onChange={(v) => v && onChange([...values, v])} />
    </span>
  );
}

const ruleErrors = (file: FileCtx, i: number) => file.errors.filter((e) => e.path[0] === "rules" && e.path[1] === i);

// ---- Rule sets: the scripts' conditions and the debug samples ----------------------------------------------------

function RuleSet({ file, kind }: { file: FileCtx; kind: "script" | "debug" }) {
  const rules = asList(file.get(["rules"]));
  const [open, setOpen] = useState(0);
  const script = kind === "script";
  const max = file.schema(["rules"]).maxItems ?? 256;
  const description = String(file.get(["description"]) ?? "");
  const add = () => {
    let name = script ? "new_condition" : "New rule";
    for (let n = 2; rules.some((r) => asMap(r).get("name") === name); n++) name = script ? `new_condition_${n}` : `New rule ${n}`;
    file.set(["rules"], [...rules, fromPlain({ name, when: {} })]);
    setOpen(rules.length);
  };
  const move = (from: number, to: number) => {
    const next = [...rules];
    const [r] = next.splice(from, 1);
    next.splice(to, 0, r);
    file.set(["rules"], next);
    setOpen(to);
  };
  return (
    <>
      {!script && (
        <Section title="The pick" summary={`${Number(file.get(["share"]) ?? 100)}% from the highest priority that matches`}>
          <div className="cd-grid">
            <Row label="Share" hint={file.schema(["share"]).description}>
              <input type="number" className="cd-number" min={1} max={100} value={Number(file.get(["share"]) ?? 100)}
                     onChange={(e) => file.set(["share"], clamp(Math.round(Number(e.target.value) || 100), 1, 100))} />
              <span className="cd-unit">%</span>
            </Row>
          </div>
        </Section>
      )}
      <Section title={script ? "Script conditions" : "Sample rules"} summary={`${rules.length} rules`}
               actions={<button onClick={add} disabled={rules.length >= max}>+ Add {script ? "condition" : "rule"}</button>}>
        {description && <p className="muted cd-note">{description}.</p>}
        {script && <p className="muted cd-note">A script tests one with <code>CheckCondition SCRIPT_CONDITION_…, result</code>. Its ID is its place: removing one renumbers the ones after it, so scripts already built with them need a rebuild (the build does it), and a renamed one needs its scripts changed too.</p>}
        {rules.map((r, i) => {
          const rule = toPlain(r) as Rule;
          const shown = open === i;
          const errors = ruleErrors(file, i);
          const nameOk = RULE_NAME.test(rule.name) && (!script || /[A-Za-z0-9]/.test(rule.name));
          const when = asMap(r).get("when");
          return (
            <div key={i} className={`cd-rule${shown ? " open" : ""}`}>
              <div className="cd-rule-head" onClick={() => setOpen(shown ? -1 : i)}>
                <span className="cd-caret">{shown ? "▾" : "▸"}</span>
                <span className="cd-id muted">{i}</span>
                <input className={`cd-text${nameOk ? "" : " invalid"}`} value={rule.name} maxLength={20} onClick={(e) => e.stopPropagation()}
                       onChange={(e) => file.set(["rules", i, "name"], e.target.value)} />
                {script && <code className="cd-const">{scriptConstant(rule.name)}</code>}
                {!script && <span className="muted">priority {rule.priority ?? 0}, weight {rule.weight ?? 1}</span>}
                <span className="muted cd-summary">{conditionSummary(rule.when as Condition | undefined)}</span>
                {errors.length > 0 && <span className="cd-error">{errors.length} to fix</span>}
                <span className="cd-rule-actions" onClick={(e) => e.stopPropagation()}>
                  {!script && <button disabled={i === 0} title="Earlier" onClick={() => move(i, i - 1)}>▲</button>}
                  {!script && <button disabled={i === rules.length - 1} title="Later" onClick={() => move(i, i + 1)}>▼</button>}
                  <button className="cd-x" title="Remove" onClick={() => {
                    if (script && i < rules.length - 1 && !confirm(`Remove ${rule.name}? The conditions after it get new IDs.`)) return;
                    file.set(["rules"], rules.filter((_, j) => j !== i));
                  }}>×</button>
                </span>
              </div>
              {shown && (
                <div className="cd-rule-body">
                  {!script && (
                    <div className="cd-grid cd-tight">
                      <Row label="Priority" hint={file.schema(["rules", i, "priority"]).description ?? "Higher is tried first; 0 by default"}>
                        <input type="number" className="cd-number" min={0} max={255} value={rule.priority ?? 0}
                               onChange={(e) => { const n = clamp(Math.round(Number(e.target.value) || 0), 0, 255); file.set(["rules", i, "priority"], n || undefined); }} />
                      </Row>
                      <Row label="Weight" hint="The pick's weight within its priority; 1 by default">
                        <input type="number" className="cd-number" min={1} max={65535} value={rule.weight ?? 1}
                               onChange={(e) => { const n = clamp(Math.round(Number(e.target.value) || 1), 1, 65535); file.set(["rules", i, "weight"], n === 1 ? undefined : n); }} />
                      </Row>
                    </div>
                  )}
                  <ConditionEditor value={(rule.when ?? {}) as Condition} path={["rules", i, "when"]} schema={file.schema(["rules", i, "when"])}
                                   ctx={file.form} chanceHint="of the checks it holds (rolled each time it's checked)" />
                  {when === undefined && <p className="muted cd-note">No condition: it always holds.</p>}
                  {errors.map((e, k) => <div key={k} className="cd-error">{e.path.slice(2).join(".")}: {e.message}</div>)}
                </div>
              )}
            </div>
          );
        })}
      </Section>
    </>
  );
}

// ---- Zone groups -------------------------------------------------------------------------------------------------

/** Each zone's parent, from the zone headers (res/field/zones/), as conditions.py's zone_parents() reads them. */
function useZoneParents(): Map<string, string> | null {
  const [parents, setParents] = useState<Map<string, string> | null>(null);
  useEffect(() => {
    let live = true;
    api.data("res/field/zones/zone.schema.json", ["parent"]).then((files) => {
      const out = new Map<string, string>();
      for (const f of files) {
        if (typeof f.data.parent !== "string") continue;
        out.set(`ZONE_${f.path.replace(/^.*\//, "").replace(/\.json$/, "").toUpperCase()}`, f.data.parent);
      }
      if (live) setParents(out);
    }).catch(() => live && setParents(new Map()));
    return () => { live = false; };
  }, []);
  return parents;
}

function ZoneGroups({ file, ruleFiles, constants }: { file: FileCtx; ruleFiles: FileCtx[]; constants: Constants }) {
  const groups = asMap(file.get(["groups"]));
  const parents = useZoneParents();
  const zoneOptions = constantOptions(constants, "ZONE_");
  const [adding, setAdding] = useState("");
  const [expanded, setExpanded] = useState<string | null>(null);
  const ruleSets = ruleFiles.map((f) => ({ file: FILE_OF(f.path), rules: toPlain(f.get(["rules"]) ?? []) as Rule[] }));
  const rename = (from: string, to: string) => {
    if (!to || groups.has(to)) return;
    file.set(["groups"], renameKey(groups, from, to));
    for (const f of ruleFiles) {
      const rules = toPlain(f.get(["rules"]) ?? []) as Rule[];
      const next = renameInRules(rules, "zone_group", from, to);
      if (next.some((r, i) => r !== rules[i])) f.set(["rules"], fromPlain(next));
    }
  };
  return (
    <Section title="Zone groups" summary={`${groups.size} groups`}
             actions={<span className="cd-add">
               <input className="cd-text" placeholder="new group" value={adding} onChange={(e) => setAdding(e.target.value.toLowerCase().replace(/[^a-z0-9_]/g, "_"))} />
               <button disabled={!GROUP_NAME.test(adding) || groups.has(adding)} onClick={() => {
                 file.set(["groups"], new Map([...groups, [adding, fromPlain({ parent: [] })]]));
                 setExpanded(adding); setAdding("");
               }}>+ Add group</button>
             </span>}>
      <p className="muted cd-note">{file.schema([]).description}. A condition names a group in its zone_group field (spawns, ambients, encounters, the follower's rules and the rules here); renaming one here renames it in the rules on this page, while files elsewhere that name it need it changed too.</p>
      {[...groups].map(([name, value]) => {
        const group = toPlain(value) as ZoneGroup;
        const zones = parents ? groupZones(group, parents) : [];
        const users = rulesNaming(ruleSets, "zone_group", name);
        return (
          <div key={name} className="cd-rule open">
            <div className="cd-rule-head">
              <input className={`cd-text${GROUP_NAME.test(name) ? "" : " invalid"}`} defaultValue={name} key={name}
                     onBlur={(e) => e.target.value !== name && rename(name, e.target.value)}
                     onKeyDown={(e) => e.key === "Enter" && (e.target as HTMLInputElement).blur()} title="Rename (applied when you leave the box)" />
              <span className="muted">{parents ? `${zones.length} zones` : "counting zones…"}{users.length ? `; named by ${users.join(", ")}` : ""}</span>
              <span className="cd-rule-actions">
                <button className="cd-x" title="Remove" onClick={() => {
                  if (users.length && !confirm(`${name} is named by ${users.join(", ")}. Remove it anyway?`)) return;
                  file.set(["groups"], new Map([...groups].filter(([k]) => k !== name)));
                }}>×</button>
              </span>
            </div>
            <div className="cd-rule-body">
              <div className="cd-grid cd-tight">
                <Row label="Parent zones" hint={'Every zone whose header names one of these as its parent (the zone itself, its buildings and floors): the game\'s own grouping, as the zone header\'s "Parent zone".'}>
                  <NameList values={group.parent ?? []} options={zoneOptions} placeholder="Add a parent zone…" empty="none"
                            onChange={(next) => file.set(["groups", name, "parent"], next.length || !group.zones?.length ? fromPlain(next) : undefined)} />
                </Row>
                <Row label="Zones" hint="Zones taken in one by one, besides the parents' zones.">
                  <NameList values={group.zones ?? []} options={zoneOptions} placeholder="Add a zone…" empty="none"
                            onChange={(next) => file.set(["groups", name, "zones"], next.length ? fromPlain(next) : undefined)} />
                </Row>
                <Row label="In the group" hint={zones.length ? undefined : "No zone yet: the build refuses an empty group."}>
                  {expanded === name || zones.length <= 12
                    ? <span className="cd-zone-list">{zones.map((z) => constantLabel(z, "ZONE_")).join(", ") || "none"}</span>
                    : <button className="link" onClick={() => setExpanded(name)}>Show the {zones.length} zones</button>}
                </Row>
              </div>
            </div>
          </div>
        );
      })}
    </Section>
  );
}

// ---- Terrain groups ----------------------------------------------------------------------------------------------

function useTileNames(): { classes: string[]; flags: string[] } {
  const [names, setNames] = useState<{ classes: string[]; flags: string[] }>({ classes: [], flags: [] });
  useEffect(() => {
    let live = true;
    api.scan(FIELD_MAP_HEADER, "TILE_CLASS_\\w+ =|#define TILE_FLAG_").then((lines) => live && setNames(tileNames(lines.map((l) => l.text))), () => {});
    return () => { live = false; };
  }, []);
  return names;
}

const tileOptions = (names: string[], prefix: string): Option[] => names.map((n) => ({ value: n, label: constantLabel(n, prefix), detail: n }));

function TerrainGroups({ file, ruleFiles }: { file: FileCtx; ruleFiles: FileCtx[] }) {
  const groups = asList(file.get(["groups"]));
  const tiles = useTileNames();
  const classOptions = useMemo(() => tileOptions(tiles.classes, "TILE_CLASS_"), [tiles.classes]);
  const flagOptions = useMemo(() => tileOptions(tiles.flags, "TILE_FLAG_"), [tiles.flags]);
  const ruleSets = ruleFiles.map((f) => ({ file: FILE_OF(f.path), rules: toPlain(f.get(["rules"]) ?? []) as Rule[] }));
  const max = file.schema(["groups"]).maxItems ?? 32;
  const [open, setOpen] = useState(0);
  const move = (from: number, to: number) => {
    const next = [...groups];
    const [g] = next.splice(from, 1);
    next.splice(to, 0, g);
    file.set(["groups"], next);
    setOpen(to);
  };
  const rename = (i: number, from: string, to: string) => {
    if (!TERRAIN_NAME.test(to) || groups.some((g) => asMap(g).get("name") === to)) return;
    file.set(["groups", i, "name"], to);
    for (const f of ruleFiles) {
      const rules = toPlain(f.get(["rules"]) ?? []) as Rule[];
      const next = renameInRules(rules, "terrain", from, to);
      if (next.some((r, k) => r !== rules[k])) f.set(["rules"], fromPlain(next));
    }
  };
  return (
    <Section title="Terrain groups" summary={`${groups.length} of ${max}, in their bits' order`}
             actions={<button disabled={groups.length >= max} onClick={() => {
               let name = "terrain";
               for (let n = 2; groups.some((g) => asMap(g).get("name") === name); n++) name = `terrain_${"abcdefghij"[n % 10]}`;
               file.set(["groups"], [...groups, fromPlain({ name, classes: [] })]);
               setOpen(groups.length);
             }}>+ Add group</button>}>
      <p className="muted cd-note">{file.schema([]).description}. A condition's terrain field names them; the C code tests them by TERRAIN_GROUP_ constants, numbered by their place, so moving one renumbers it and renaming one renames its constant.</p>
      {groups.map((g, i) => {
        const group = toPlain(g) as { name: string; classes?: string[]; flags?: string[]; exterior?: boolean };
        const users = rulesNaming(ruleSets, "terrain", group.name);
        const exterior = group.exterior;
        const shown = open === i;
        const what = [group.classes?.length ? `${group.classes.length} class${group.classes.length === 1 ? "" : "es"}` : "", group.flags?.length ? `${group.flags.length} flag${group.flags.length === 1 ? "" : "s"}` : "",
          exterior === undefined ? "" : exterior ? "outdoors" : "indoors"].filter(Boolean).join(", ") || "nothing";
        return (
          <div key={i} className={`cd-rule${shown ? " open" : ""}`}>
            <div className="cd-rule-head" onClick={() => setOpen(shown ? -1 : i)}>
              <span className="cd-caret">{shown ? "▾" : "▸"}</span>
              <span className="cd-id muted">{i}</span>
              <input className={`cd-text${TERRAIN_NAME.test(group.name) ? "" : " invalid"}`} defaultValue={group.name} key={group.name} maxLength={16} onClick={(e) => e.stopPropagation()}
                     onBlur={(e) => e.target.value !== group.name && rename(i, group.name, e.target.value)}
                     onKeyDown={(e) => e.key === "Enter" && (e.target as HTMLInputElement).blur()} title="Rename (applied when you leave the box)" />
              <code className="cd-const">{terrainConstant(group.name)}</code>
              <span className="muted cd-summary">{what}{users.length > 0 ? `; named by ${users.join(", ")}` : ""}</span>
              <span className="cd-rule-actions" onClick={(e) => e.stopPropagation()}>
                <button disabled={i === 0} title="Earlier (renumbers it)" onClick={() => move(i, i - 1)}>▲</button>
                <button disabled={i === groups.length - 1} title="Later (renumbers it)" onClick={() => move(i, i + 1)}>▼</button>
                <button className="cd-x" title="Remove" disabled={groups.length <= 1} onClick={() => {
                  if (!confirm(`Remove ${group.name}? The groups after it are renumbered${users.length ? `, and ${users.join(", ")} name it` : ""}.`)) return;
                  file.set(["groups"], groups.filter((_, j) => j !== i));
                }}>×</button>
              </span>
            </div>
            {shown && <div className="cd-rule-body">
              <div className="cd-grid cd-tight">
                <Row label="Tile classes" hint="A tile of one of these classes is in the group.">
                  <NameList values={group.classes ?? []} options={classOptions} placeholder="Add a class…" empty="none"
                            onChange={(next) => file.set(["groups", i, "classes"], next.length ? fromPlain(next) : undefined)} />
                </Row>
                <Row label="Tile flags" hint="A tile with one of these flags is in it too.">
                  <NameList values={group.flags ?? []} options={flagOptions} placeholder="Add a flag…" empty="none"
                            onChange={(next) => file.set(["groups", i, "flags"], next.length ? fromPlain(next) : undefined)} />
                </Row>
                <Row label="Outdoors" hint="Whether the area being outdoors (or indoors) puts a tile in the group; left out, it doesn't count.">
                  <span className="view-switch">
                    <button className={exterior === undefined ? "active" : ""} onClick={() => file.set(["groups", i, "exterior"], undefined)}>Doesn't count</button>
                    <button className={exterior === true ? "active" : ""} onClick={() => file.set(["groups", i, "exterior"], true)}>Outdoors</button>
                    <button className={exterior === false ? "active" : ""} onClick={() => file.set(["groups", i, "exterior"], false)}>Indoors</button>
                  </span>
                </Row>
              </div>
              {!group.classes?.length && !group.flags?.length && exterior === undefined && <p className="cd-error">No classes, flags or outdoors: no tile is in it, which the build refuses.</p>}
            </div>}
          </div>
        );
      })}
    </Section>
  );
}

// ---- The page ----------------------------------------------------------------------------------------------------

export function ConditionsEditor({ constants }: ToolProps) {
  const script = useFile(SCRIPT_CONDITIONS_PATH, constants);
  const zones = useFile(ZONE_GROUPS_PATH, constants);
  const terrain = useFile(TERRAIN_GROUPS_PATH, constants);
  const debug = useFile(DEBUG_SAMPLES_PATH, constants);
  const { docs } = useDocuments();
  const toolActive = useToolActive();
  const [tab, setTab] = useState<Tab>("script");
  const unsaved = PATHS.some((p) => docs.get(p)?.dirty);

  const save = useCallback(async () => {
    for (const p of PATHS) if (documents.get(p)?.dirty) await documents.save(p);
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

  const all = [script, zones, terrain, debug];
  const heldError = all.find((f) => f.error)?.error;
  const ruleFiles = [script.file, debug.file].filter((f): f is FileCtx => !!f);
  const errorCount = (f: FileCtx | null) => f?.errors.length ?? 0;
  const saveErrors = PATHS.map((p) => docs.get(p)?.saveError && `${p}: ${docs.get(p)!.saveError}`).filter(Boolean);
  const current = { script: script.file, zones: zones.file, terrain: terrain.file, debug: debug.file }[tab];

  return (
    <div className="cd-editor">
      <header className="cd-header">
        <h2>Conditions</h2>
        <span className="muted cd-note">The scripts' conditions, the zone and terrain groups every condition can name, and the debug menu's samples.</span>
        <span className="spacer" />
        {unsaved && <span className="muted">unsaved</span>}
        <button onClick={() => PATHS.forEach((p) => documents.get(p)?.dirty && documents.reload(p))} disabled={!unsaved}>Revert</button>
        <button className="primary" onClick={save} disabled={!unsaved} title="Ctrl+S">Save</button>
      </header>
      {saveErrors.map((e, i) => <div key={i} className="cd-error cd-bar">{e}</div>)}
      {heldError ? <p className="cd-error cd-bar">{heldError}</p> : all.some((f) => !f.file) ? <p className="muted cd-bar">Reading the conditions…</p> : (
        <div className="cd-page">
          <div className="cd-tabs view-switch">
            {TABS.map(([id, label]) => {
              const f = { script: script.file, zones: zones.file, terrain: terrain.file, debug: debug.file }[id];
              return (
                <button key={id} className={tab === id ? "active" : ""} onClick={() => setTab(id)}>
                  {label}{errorCount(f) ? ` (${errorCount(f)})` : ""}{f && docs.get(f.path)?.dirty ? " •" : ""}
                </button>
              );
            })}
          </div>
          {current && current.errors.length > 0 && (
            <div className="cd-error cd-bar">{current.errors.slice(0, 5).map((e) => `${e.path.join(".")}: ${e.message}`).join("; ")}</div>
          )}
          {tab === "script" && <RuleSet key="script" file={script.file!} kind="script" />}
          {tab === "zones" && <ZoneGroups file={zones.file!} ruleFiles={ruleFiles} constants={constants} />}
          {tab === "terrain" && <TerrainGroups file={terrain.file!} ruleFiles={ruleFiles} />}
          {tab === "debug" && <RuleSet key="debug" file={debug.file!} kind="debug" />}
        </div>
      )}
    </div>
  );
}
