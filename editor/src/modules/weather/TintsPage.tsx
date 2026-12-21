// The Weather Editor's Tints page: Paper White 2's custom tints (res/paperwhite2/field_tints/tints.json, packed by
// tools/paperwhite2/field_tints.py into the field weathers WEATHER_CUSTOM_TINT_1 to _12), which weathers, calendars and
// Entralink rooms pick from. Add, rename, recolour, set strength and style, reorder and remove them, with a preview.
// The fields, their ranges and their notes are the schema's. A tint's weather is its place in the list, so a move or
// a removal renumbers the references in res/'s data files to keep each on its tint (in the same undo step and Save);
// a reference in code (src/, include/, the scripts) can't follow, so a change that would move one is refused, and a
// tint in use can't be removed (its uses listed). The tint file and the renumbered files are held as documents, so
// the page's Save, Revert and undo cover them.

import { useCallback, useEffect, useMemo, useState } from "react";
import { api } from "../../api.ts";
import { documents, useDocuments } from "../../documents.ts";
import type { JsonPath, JsonValue } from "../../../shared/json.ts";
import type { Schema } from "../../../shared/schema.ts";
import { ScrubNumber, type ScrubPhase } from "../overworld/ScrubNumber.tsx";
import type { ToolProps } from "../types.ts";
import {
  DEFAULT_FOG_OFFSET, DEFAULT_FOG_SHIFT, TINTS, TINTS_SCHEMA, codeUses, dsColour, fromHex, hex, moveSlots, readTints, removeSlots,
  tintRefs, tintWeather, tinted, tintsValue, type CodeUse, type Rgb, type Tint,
} from "./tints.ts";

const ZONES = "res/field/zones";
// The sources that may name a tint by its constant: code, and the field scripts
const CODE_GLOBS = ["src/**/*.c", "src/**/*.h", "include/**/*.h", "res/field/scripts/*.s"];
// A few colours of a field, near to far, under the tint in the preview
const SCENE: { label: string; colour: Rgb }[] = [
  { label: "Sky", colour: [152, 200, 248] }, { label: "Trees", colour: [56, 136, 72] }, { label: "Grass", colour: [120, 192, 88] },
  { label: "Path", colour: [216, 184, 128] }, { label: "Roof", colour: [200, 72, 64] },
];

interface DataUse { path: string; at: JsonPath; slot: number; numeric: boolean }

const cap = (s: string) => s[0].toUpperCase() + s.slice(1);
const clamp = (v: number, lo: number, hi: number) => Math.max(lo, Math.min(hi, v));
/** A schema note as a sentence (its full stop added), for a hint that goes on after it. */
const sentence = (text: string) => (!text || /[.!?]$/.test(text) ? text : `${text}.`);
const where = (at: JsonPath) => at.map((k) => (typeof k === "number" ? `[${k}]` : `.${k}`)).join("").replace(/^\./, "");

/** The preview: each scene colour as a strip from near (left, the player) to far (right), under the tint. */
export function TintPreview({ tint, small = false }: { tint: Tint; small?: boolean }) {
  const steps = small ? 4 : 8;
  const strip = (scene: Rgb) =>
    `linear-gradient(to right, ${Array.from({ length: steps }, (_, i) => hex(tinted(scene, tint, i / (steps - 1)))).join(", ")})`;
  if (small) return <span className="we-tint-chip" style={{ background: strip(SCENE[2].colour) }} title={`${tint.name}: grass near to far`} />;
  return (
    <div className="we-tint-preview">
      {SCENE.map((s) => (
        <div key={s.label} className="we-tint-row">
          <span className="muted">{s.label}</span>
          <span className="we-tint-strip" style={{ background: strip(s.colour) }} />
          <span className="we-tint-strip plain" style={{ background: hex(s.colour) }} title="Without the tint" />
        </div>
      ))}
      <div className="we-tint-row"><span /><span className="muted small">near (the player) → far</span><span className="muted small">untinted</span></div>
    </div>
  );
}

export function TintsPage({ constants, record, onPaths }: {
  constants: ToolProps["constants"];
  /** One undo step: the files it changed together. */
  record(paths: string[]): void;
  /** The files this page holds and may change (the tints and the files with references), for the page's Save. */
  onPaths(paths: string[]): void;
}) {
  const { docs } = useDocuments();
  const [schema, setSchema] = useState<Schema | null>(null);
  const [selected, setSelected] = useState(0);
  const [dataPaths, setDataPaths] = useState<string[]>([]);
  const [code, setCode] = useState<CodeUse[] | null>(null);
  const [message, setMessage] = useState<{ text: string; error: boolean } | null>(null);
  const [scanning, setScanning] = useState(false);

  const first = constants.get(tintWeather(1)) ?? -1;
  const slotsInCode = useMemo(() => [...constants.keys()].filter((k) => /^WEATHER_CUSTOM_TINT_\d+$/.test(k)).length || 12, [constants]);

  // The files that name a tint, and the code that does: read again on Find uses
  const scan = useCallback(async () => {
    setScanning(true);
    try {
      const [json, zones, ...sources] = await Promise.all([
        api.scan("res/**/*.json", "WEATHER_CUSTOM_TINT_\\d+"), api.scan(`${ZONES}/*.json`, "\"weather\": \\d+"),
        ...CODE_GLOBS.map((g) => api.scan(g, "WEATHER_CUSTOM_TINT_\\d+")),
      ]);
      const numbered = zones.filter((m) => {
        const n = Number(/"weather": (\d+)/.exec(m.text)?.[1] ?? -1);
        return first >= 0 && n >= first && n < first + slotsInCode;
      });
      const paths = [...new Set([...json, ...numbered].map((m) => m.path))]
        .filter((p) => !p.endsWith(".schema.json") && p !== TINTS).sort();
      await Promise.all(paths.map((p) => documents.hold(p)));
      setDataPaths(paths);
      setCode(codeUses(sources.flat(), slotsInCode));
    } catch (e) {
      setMessage({ text: `Couldn't find the tints' uses: ${(e as Error).message}`, error: true });
    } finally {
      setScanning(false);
    }
  }, [first, slotsInCode]);

  useEffect(() => {
    void documents.hold(TINTS);
    api.schema(TINTS_SCHEMA).then(setSchema, () => setSchema(null));
    void scan();
  }, [scan]);
  useEffect(() => { onPaths([TINTS, ...dataPaths]); }, [dataPaths, onPaths]);

  const tints = useMemo(() => readTints(docs.get(TINTS)?.data), [docs]);
  // The references in the data files as they are now (with unsaved changes, such as a calendar painted with a tint)
  const dataUses = useMemo(() => dataPaths.flatMap((path): DataUse[] => {
    const data = docs.get(path)?.data;
    if (data === undefined) return [];
    const numeric = path.startsWith(`${ZONES}/`) && first >= 0 ? { key: "weather", first, count: slotsInCode } : undefined;
    return tintRefs(data, numeric).map((r) => ({ path, ...r }));
  }), [dataPaths, docs, first, slotsInCode]);
  const usesOf = (slot: number) => ({ data: dataUses.filter((u) => u.slot === slot), code: (code ?? []).filter((u) => u.slots.includes(slot)) });

  const tintSchema = schema?.$defs?.tint;
  const field = (name: string): Schema => (tintSchema?.properties?.[name] ?? {}) as Schema;
  const max = (schema?.properties?.tints?.maxItems as number | undefined) ?? 12;
  const styles = (field("style").enum as string[] | undefined) ?? ["flat", "fog"];
  const count = tints.length;
  const at = Math.min(selected, Math.max(0, count - 1));
  const tint = tints[at];

  // An edit of one tint's fields (a drag amends its first step)
  const editTint = (next: Tint, phase: ScrubPhase = "typed") => {
    if (phase === "end") return;
    const value = (tintsValue([next]) as JsonValue[])[0];
    if (phase === "move") documents.amend(TINTS, ["tints", at], value);
    else { documents.edit(TINTS, ["tints", at], value); record([TINTS]); }
  };

  /** Applies a new list whose slots moved (mapping: old slot to new, null for a removed one): the data references
   * follow their tint; a reference in code that would move refuses it. */
  const reorder = (next: Tint[], mapping: Map<number, number | null>, select: number, what: string) => {
    const moved = [...mapping].filter(([from, to]) => to !== from);
    const blocked = (code ?? []).filter((u) => u.slots.some((s) => moved.some(([from]) => from === s)));
    if (blocked.length) {
      setMessage({ error: true, text: `Not ${what}: code names ${blocked.map((u) => `WEATHER_CUSTOM_TINT_${u.slots.join("/")}`).join(", ")} `
        + `(${blocked.map((u) => `${u.path}:${u.line}`).join(", ")}), which would then mean another tint. Change the code first, or keep those slots where they are.` });
      return;
    }
    const used = dataUses.filter((u) => mapping.get(u.slot) === null);
    if (used.length) { setMessage({ error: true, text: `Not ${what}: it is in use (${used.map((u) => u.path).join(", ")})` }); return; }
    const paths = new Set<string>([TINTS]);
    let renumbered = 0;
    for (const u of dataUses) {
      const to = mapping.get(u.slot);
      if (to === undefined || to === null || to === u.slot) continue;
      documents.edit(u.path, u.at, u.numeric ? first + to - 1 : tintWeather(to));
      paths.add(u.path);
      renumbered++;
    }
    documents.edit(TINTS, ["tints"], tintsValue(next));
    record([...paths]);
    setSelected(select);
    setMessage({ error: false, text: `${cap(what)}.${renumbered ? ` ${renumbered} reference${renumbered > 1 ? "s" : ""} renumbered to keep ${renumbered > 1 ? "their" : "its"} tint (${[...paths].filter((p) => p !== TINTS).join(", ")}).` : ""} Save writes it.` });
  };

  const move = (by: -1 | 1) => {
    const to = at + by;
    if (to < 0 || to >= count) return;
    const next = [...tints];
    const [t] = next.splice(at, 1);
    next.splice(to, 0, t);
    reorder(next, moveSlots(count, at + 1, to + 1), to, `moved to slot ${to + 1}`);
  };
  const remove = () => {
    if (!tint || !confirm(`Remove tint ${at + 1}, ${tint.name}? The tints after it move up a slot (their references follow them).`)) return;
    reorder(tints.filter((_, i) => i !== at), removeSlots(count, at + 1), Math.max(0, at - 1), `removed ${tint.name}`);
  };
  const add = () => {
    if (count >= max) return;
    const fresh: Tint = { name: `New tint ${count + 1}`, color: [0, 0, 0], strength: 30, style: "flat" };
    documents.edit(TINTS, ["tints"], tintsValue([...tints, fresh]));
    record([TINTS]);
    setSelected(count);
    setMessage({ error: false, text: `Added as slot ${count + 1} (${tintWeather(count + 1)}). Save writes it.` });
  };

  if (!docs.get(TINTS)) return <div className="we-page muted">Reading the tints…</div>;
  const uses = tint ? usesOf(at + 1) : { data: [], code: [] };
  const inUse = uses.data.length + uses.code.length;
  const desc = (name: string) => String(field(name).description ?? "");

  return (
    <div className="we-page">
      <div className="we-top">
        <h2>Custom tints</h2>
        <span className="we-badge">{count} / {max} slots</span>
        <span className="muted we-note">A tint is the DS's fog in its own colour; weathers WEATHER_CUSTOM_TINT_1 to _{max} are the list's slots, in order.</span>
      </div>
      {message && <p className={`we-note ${message.error ? "we-error" : "muted"}`}>{message.text}</p>}

      <section className="we-box">
        <h5>Tints <span className="muted">slot order is the weathers': the calendars, the Entralink's rooms and runs name a tint by its slot</span></h5>
        <div className="we-actions">
          <button onClick={add} disabled={count >= max} title={count >= max ? `All ${max} slots are used` : "A new tint in the next slot"}>Add a tint</button>
          <button onClick={() => void scan()} disabled={scanning} title="Look through res/, src/ and include/ again for the tints' uses">{scanning ? "Finding uses…" : "Find uses again"}</button>
        </div>
        <div className="we-tint-list">
          {tints.map((t, i) => {
            const u = usesOf(i + 1);
            const n = u.data.length + u.code.length;
            return (
              <button key={i} className={`we-tint-item${i === at ? " selected" : ""}`} onClick={() => setSelected(i)}>
                <span className="we-tint-slot muted">{i + 1}</span>
                <TintPreview tint={t} small />
                <span className="we-item-name">{t.name || <span className="muted">(no name)</span>}</span>
                <span className="muted we-item-detail">{t.style} · {t.strength}%</span>
                <span className="muted we-item-detail">{n ? `${n} use${n > 1 ? "s" : ""}` : "unused"}</span>
              </button>
            );
          })}
        </div>
      </section>

      {tint && (
        <section className="we-box">
          <h5>Tint {at + 1}: {tint.name} <span className="muted">{tintWeather(at + 1)}</span></h5>
          <div className="we-actions">
            <button onClick={() => move(-1)} disabled={at === 0} title="Up a slot: it swaps weathers with the one above, and their references follow">▲ Move up</button>
            <button onClick={() => move(1)} disabled={at >= count - 1} title="Down a slot">▼ Move down</button>
            <button onClick={remove} disabled={inUse > 0 || count <= ((schema?.properties?.tints?.minItems as number | undefined) ?? 1)}
                    title={inUse ? "In use: change its uses (listed below) first" : "Remove it; the tints after it move up a slot"}>Remove</button>
            {inUse > 0 && <span className="muted small">In use, so it can't be removed: see Used by.</span>}
          </div>
          <div className="we-grid">
            <span className="we-label">Name</span>
            <span className="we-control">
              <input className="we-text" value={tint.name} onChange={(e) => editTint({ ...tint, name: e.target.value })} />
              <span className="muted we-hint">{desc("name")}</span>
            </span>
            <span className="we-label">Colour</span>
            <span className="we-control">
              <input type="color" value={hex(tint.color)} onChange={(e) => { const c = fromHex(e.target.value); if (c) editTint({ ...tint, color: c }); }} />
              <input className="we-hex" value={hex(tint.color)} onChange={(e) => { const c = fromHex(e.target.value); if (c) editTint({ ...tint, color: c }); }} />
              {[0, 1, 2].map((i) => (
                <ScrubNumber key={i} label={"RGB"[i]} value={tint.color[i]} step={1} digits={0}
                             onChange={(n, ph) => editTint({ ...tint, color: tint.color.map((v, j) => (j === i ? clamp(Math.round(n), 0, 255) : v)) as Rgb }, ph)} />
              ))}
              <span className="we-swatch big" style={{ background: hex(dsColour(tint.color)) }} title="As the DS shows it" />
              <span className="muted we-hint">{sentence(desc("color"))} In game: {hex(dsColour(tint.color))}.</span>
            </span>
            <span className="we-label">Strength</span>
            <span className="we-control">
              <ScrubNumber label="%" value={tint.strength} step={0.5} digits={0}
                           onChange={(n, ph) => editTint({ ...tint, strength: clamp(Math.round(n), (field("strength").minimum as number) ?? 0, (field("strength").maximum as number) ?? 100) }, ph)} />
              <input type="range" min={0} max={100} value={tint.strength} onChange={(e) => editTint({ ...tint, strength: Number(e.target.value) })} />
              <span className="muted we-hint">{desc("strength")}</span>
            </span>
            <span className="we-label">Style</span>
            <span className="we-control">
              <span className="view-switch">
                {styles.map((s) => <button key={s} className={tint.style === s ? "active" : ""} onClick={() => editTint({ ...tint, style: s })}>{cap(s)}</button>)}
              </span>
              <span className="muted we-hint">{desc("style").split(";").find((part) => part.trim().startsWith(`${tint.style}:`))?.trim() ?? desc("style")}</span>
            </span>
            {tint.style === "fog" && <>
              <span className="we-label">Fog slope</span>
              <span className="we-control">
                <ScrubNumber label="shift" value={tint.fog_shift ?? DEFAULT_FOG_SHIFT} step={0.05} digits={0}
                             onChange={(n, ph) => editTint({ ...tint, fog_shift: clamp(Math.round(n), (field("fog_shift").minimum as number) ?? 0, (field("fog_shift").maximum as number) ?? 10) }, ph)} />
                {tint.fog_shift === undefined ? <span className="muted small">(the default)</span>
                  : <button className="link" onClick={() => editTint({ ...tint, fog_shift: undefined })}>Use the default</button>}
                <span className="muted we-hint">{desc("fog_shift")}</span>
              </span>
              <span className="we-label">Fog start</span>
              <span className="we-control">
                <ScrubNumber label="depth" value={tint.fog_offset ?? DEFAULT_FOG_OFFSET} step={1} digits={0}
                             onChange={(n, ph) => editTint({ ...tint, fog_offset: clamp(Math.round(n), (field("fog_offset").minimum as number) ?? 0, (field("fog_offset").maximum as number) ?? 32767) }, ph)} />
                {tint.fog_offset === undefined ? <span className="muted small">(the default)</span>
                  : <button className="link" onClick={() => editTint({ ...tint, fog_offset: undefined })}>Use the default</button>}
                <span className="muted we-hint">{desc("fog_offset")}</span>
              </span>
            </>}
            <span className="we-label">Preview</span>
            <span className="we-control">
              <TintPreview tint={tint} />
              <span className="muted we-hint">An approximation of a field under it: the colour rounded as the DS shows it, mixed in by the strength{tint.style === "fog" ? ", thickening with distance" : ", the same at every depth"}.</span>
            </span>
            <span className="we-label">Used by</span>
            <span className="we-control we-uses">
              {code === null && <span className="muted small">Finding uses…</span>}
              {code !== null && !inUse && <span className="muted small">Nothing names {tintWeather(at + 1)}.</span>}
              {uses.data.map((u) => <div key={`${u.path}${where(u.at)}`} className="small"><code>{u.path}</code> <span className="muted">{where(u.at)}</span></div>)}
              {uses.code.map((u) => <div key={`${u.path}:${u.line}`} className="small"><code>{u.path}:{u.line}</code> <span className="muted">code: {u.text}</span></div>)}
              {inUse > 0 && <span className="muted we-hint">Data files follow a tint when it moves; code can't, so a move that would shift a slot code names is refused.</span>}
            </span>
          </div>
        </section>
      )}
      {!count && <p className="muted">No tints: add one.</p>}
    </div>
  );
}
