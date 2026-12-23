// A species' wanderer settings, outbreaks and Hidden Grotto entries, on its page beside its habitats. Outbreaks are part of the new
// encounter data (its file's "outbreaks"); the grottoes keep their own files (res/field/grottoes/), so adding a species
// to one replaces the entry it is put in.

import { useState } from "react";
import { navigate } from "../../navigation.ts";
import type { Constants } from "../../../shared/schema.ts";
import { ModelPicker, SpriteImage } from "../overworld/fields.tsx";
import { followerSprite } from "../entree/model.ts";
import { WaterCutRow } from "./WaterCut.tsx";
import { constantLabel } from "../schema-form/form.tsx";
import type { EditorState } from "./EncounterEditor.tsx";
import { ALL_TIMES, ARRIVES, FLEE_SPEEDS, LEAVES, METHODS, SEASONS, fleeDefault, newKey, styleDefaults, type Arrive, type FleeSpeed,
  type Leave, type Method, type Outbreak, type Overworld, type Season, type SpeciesEncounters, type SpeciesInfo } from "./model.ts";
import { Chips, PlacesPicker, TimePicker, label } from "./ui.tsx";

const APPEARS: { value: NonNullable<Overworld["appears"]>; label: string; note: string }[] = [
  { value: "both", label: "Both", note: "Seen walking in grass, and met by a step in grass." },
  { value: "steps", label: "Steps only", note: "Only met by a step in grass, never seen walking in it. The wanderers' odds of the others grow to fill its share." },
  { value: "overworld", label: "Overworld only", note: "Only seen walking in grass, never met by a step. The steps' odds of the others grow to fill its share." },
];
const WANDERS: { value: NonNullable<Overworld["wanders"]>; label: string; note: string }[] = [
  { value: "random", label: "Random", note: "Wanders tile to tile at random, with pauses." },
  { value: "aggressive", label: "Aggressive", note: "Within 5 tiles of the player, comes toward it, a little faster, and walks into it. Never leaves its grass." },
  { value: "passive", label: "Passive", note: "Within 4 tiles of the player, keeps away from it, and never walks into it." },
];

const LEAVE_LABELS: Record<Leave, { label: string; note: string }> = {
  run: { label: "Runs off", note: "runs off along a path to the screen's edge, away from the player (walls, water, ledges and NPCs stop it), gone past the screen, or goes where it is when it has no way out or the player catches up" },
  fly: { label: "Flies away", note: "flies up and away from the player, its shadow under it" },
  teleport: { label: "Teleports", note: "vanishes in a sparkle" },
  burrow: { label: "Burrows", note: "sinks into its grass at once (or a dust cloud)" },
};
const FLEE_LABELS: Record<FleeSpeed, { label: string; note: string }> = {
  normal: { label: "Normal", note: "Runs off a little faster than the player walks, runs or rides, along a path to the screen's edge, and is gone past it." },
  fast: { label: "Fast", note: "Runs off faster still (half as fast again), along a path to the screen's edge, and is gone past it." },
  slow: { label: "Slow", note: "Lumbers a tile or two away from the player, then sinks (or goes in a dust cloud)." },
};
const ARRIVE_LABELS: Record<Arrive, { label: string; note: string }> = {
  rise: { label: "Rises", note: "rises out of its grass (or a dust cloud)" },
  land: { label: "Lands", note: "swoops in from above and lands, its shadow under it" },
  appear: { label: "Appears", note: "appears in a sparkle" },
};

/** A species as a wanderer: where it's met, how it wanders, whether it stands in grass, and how it goes and comes (its
 * file's "overworld"). */
export function OverworldCard({ info, entry, constants, update }: {
  info: SpeciesInfo; entry: SpeciesEncounters; constants: Constants; update(change: Partial<SpeciesEncounters>): void;
}) {
  const o = entry.overworld ?? {};
  const [picking, setPicking] = useState<"sprite" | "fly_sprite" | null>(null);
  const appears = o.appears ?? "both";
  const wanders = o.wanders ?? "random";
  const grass = o.grass ?? true;
  const defaults = styleDefaults(info.types, grass);
  const leaves = o.leaves ?? defaults.leaves;
  const arrives = o.arrives ?? defaults.arrives;
  const fleeFallback = fleeDefault(info.weight);
  const flee = o.flee_speed ?? fleeFallback;
  /** A list of ways changed: never empty; the default's is left out of the file. */
  const setList = (key: "leaves" | "arrives", value: string[], fallback: string[]) => {
    if (!value.length) return;
    const next: Overworld = { ...o };
    if (value.join() === fallback.join()) delete next[key];
    else (next as Record<string, unknown>)[key] = value;
    update({ overworld: Object.keys(next).length ? next : null });
  };
  const ways = (list: string[], labels: Record<string, { note: string }>) => list.map((v) => labels[v].note).join("; or it ");
  /** One setting changed; its default is left out of the file. */
  const set = (key: keyof Overworld, value: unknown, fallback: unknown) => {
    const next: Overworld = { ...o };
    if (value === fallback) delete next[key];
    else (next as Record<string, unknown>)[key] = value;
    update({ overworld: Object.keys(next).length ? next : null });
  };
  return (
    <div className="enc-card">
      <div className="enc-row">
        <h3>Overworld</h3>
        <span className="muted small">As a wanderer, a wild Pokémon seen walking in tall and dark grass. Under a Repel, one weaker than the lead keeps away and doesn't walk into the player.</span>
      </div>
      <div className="enc-overworld">
        <span className="enc-overworld-label">Appears</span>
        <div>
          <span className="view-switch">
            {APPEARS.map((a) => <button key={a.value} className={appears === a.value ? "active" : ""} onClick={() => set("appears", a.value, "both")}>{a.label}</button>)}
          </span>
          <p className="small muted">{APPEARS.find((a) => a.value === appears)?.note}</p>
        </div>
        <span className="enc-overworld-label">Wanders</span>
        <div>
          <span className="view-switch">
            {WANDERS.map((w) => <button key={w.value} className={wanders === w.value ? "active" : ""} disabled={appears === "steps"}
                                        onClick={() => set("wanders", w.value, "random")}>{w.label}</button>)}
          </span>
          <p className="small muted">{appears === "steps" ? "It's never seen walking." : WANDERS.find((w) => w.value === wanders)?.note}</p>
        </div>
        <span className="enc-overworld-label">Grass</span>
        <div>
          <span className="view-switch">
            <button className={grass ? "active" : ""} disabled={appears === "steps"} onClick={() => set("grass", true, true)}>Stands in it</button>
            <button className={!grass ? "active" : ""} disabled={appears === "steps"} onClick={() => set("grass", false, true)}>Floats over it</button>
          </span>
          <p className="small muted">{grass ? "Drawn standing in its grass, as an NPC is; on water, sitting in it, cut at the waterline, with the rippling water's ring." : "Drawn over its grass without it, for one that flies or hovers; on water, hovering over it with its shadow under it, landing and flying away as on land."}</p>
        </div>
        <span className="enc-overworld-label">Sprites</span>
        <div>
          <div className="enc-overworld-sprites">
            {(["sprite", "fly_sprite"] as const).map((k) => (
              <div key={k} className="enc-overworld-sprite">
                <span className="small">{k === "sprite" ? "Walking" : "Flying"}</span>
                {o[k] ? <SpriteImage model={o[k]!} size={40} /> : <span className="enc-overworld-sprite-none muted small">{k === "sprite" ? "its follower" : "none"}</span>}
                <span className="small enc-overworld-sprite-name" title={o[k] ?? ""}>{o[k] ? constantLabel(o[k]!, "OBJ_CODE_") : ""}</span>
                <span>
                  <button disabled={appears === "steps"} onClick={() => setPicking(k)} title="Choose from the sprite bank">Browse…</button>
                  {o[k] && <button className="icon" title={k === "sprite" ? "Its follower sprite" : "No flying sprite"} onClick={() => set(k, undefined, undefined)}>×</button>}
                </span>
              </div>
            ))}
            <button className="enc-overworld-new" onClick={() => navigate("sprite-editor", { species: info.folder })}
                    title="Opens the Sprite Editor on this species, with its New walking sheet panel where it has no sheet of its own; the new sheet is then in the sprite bank to choose here">
              New sheet in the Sprite Editor…</button>
          </div>
          <p className="small muted">
            {appears === "steps" ? "It's never seen walking." : `Walking: ${o.sprite ? "this sprite" : "its follower sprite"}, ${grass ? "standing in its grass" : "floating over its grass"} (Grass, above). `
              + (o.fly_sprite ? "Flying: this sprite, floating with no grass under it, as it swoops in to land and as it flies away; it lands on its walking sprite and takes off on this one." : "No flying sprite: it flies with its walking one.")
              + (o.sprite ? " A shiny one shows this sprite in its shiny colours; only where the sheet opts out of its battle palettes does it keep its follower sprite." : "")}
          </p>
        </div>
        <span className="enc-overworld-label">Water</span>
        <WaterCutRow o={o} model={o.sprite ?? followerSprite(info.species, constants)} disabled={appears === "steps"}
                     set={(v) => set("water_cut", v, undefined)} />
        <span className="enc-overworld-label">Goes</span>
        <div>
          <Chips<Leave> all={LEAVES} on={leaves} labelOf={(v) => LEAVE_LABELS[v].label}
                        onChange={(v) => setList("leaves", v, defaults.leaves)} />
          <p className="small muted">
            {appears === "steps" ? "It's never seen walking." : `At its time out, and as soon as the player runs from its battle, it ${ways(leaves, LEAVE_LABELS)}.`}
            {o.leaves ? "" : " The default for its type and grass."}
          </p>
        </div>
        <span className="enc-overworld-label">Runs</span>
        <div>
          <span className="view-switch">
            {FLEE_SPEEDS.map((f) => <button key={f} className={flee === f ? "active" : ""} disabled={appears === "steps" || !leaves.includes("run")}
                                            onClick={() => set("flee_speed", f, fleeFallback)}>{FLEE_LABELS[f].label}</button>)}
          </span>
          <p className="small muted">
            {appears === "steps" || !leaves.includes("run") ? "It doesn't run off." : FLEE_LABELS[flee].note}
            {o.flee_speed ? "" : ` The default for its weight (${((info.weight ?? 0) / 10).toFixed(1)} kg; 200 kg or more is slow).`}
          </p>
        </div>
        <span className="enc-overworld-label">Comes</span>
        <div>
          <Chips<Arrive> all={ARRIVES} on={arrives} labelOf={(v) => ARRIVE_LABELS[v].label}
                         onChange={(v) => setList("arrives", v, defaults.arrives)} />
          <p className="small muted">
            {appears === "steps" ? "It's never seen walking." : `Spawning in view, it ${ways(arrives, ARRIVE_LABELS)}.`}
            {o.arrives ? "" : " The default for its type and grass."}
          </p>
        </div>
      </div>
      {picking && (
        <ModelPicker constants={constants} value={o[picking] ?? ""} onClose={() => setPicking(null)}
                     onPick={(m) => { set(picking, m, undefined); setPicking(null); }} />
      )}
    </div>
  );
}

export function OutbreaksCard({ state, info, entry, update }: {
  state: EditorState;
  info: SpeciesInfo;
  entry: SpeciesEncounters;
  update(change: Partial<SpeciesEncounters>): void;
}) {
  const set = (key: string, change: Partial<Outbreak>) =>
    update({ outbreaks: entry.outbreaks.map((o) => (o.key === key ? { ...o, ...change } : o)) });
  const add = () => update({ outbreaks: [...entry.outbreaks, { key: newKey(), places: [entry.habitats[0]?.places[0] ?? state.draft.areas[0].id],
    form: 0, methods: ["grass"], seasons: [...SEASONS], times: [...ALL_TIMES] }] });
  return (
    <div className="enc-card">
      <div className="enc-row">
        <h3>Outbreaks</h3>
        <span className="muted small">
          On the day a place has its outbreak, its Pokémon take {state.settings.outbreakShare}% of that place's encounters by
          these methods (Settings). Turn on Outbreaks in the preview bar to see them.
        </span>
        <span className="spacer" />
        <button onClick={add}>Add outbreak</button>
      </div>
      <div className="enc-habitats">
        {entry.outbreaks.map((o) => (
          <div key={o.key} className="enc-habitat">
            <div className="enc-row enc-wrap">
              <PlacesPicker state={state} places={o.places} onChange={(places) => set(o.key, { places })} />
              {info.forms > 1 && (
                <label className="enc-inline">Form
                  <select value={o.form} onChange={(e) => set(o.key, { form: Number(e.target.value) })}>
                    {Array.from({ length: info.forms }, (_, i) => <option key={i} value={i}>{i}</option>)}
                  </select>
                </label>
              )}
              <span className="spacer" />
              <button className="icon" title="Remove" onClick={() => update({ outbreaks: entry.outbreaks.filter((x) => x.key !== o.key) })}>×</button>
            </div>
            <div className="enc-slot">
              <Chips<Method> all={METHODS.map((m) => m.id)} on={o.methods} labelOf={(m) => METHODS.find((x) => x.id === m)!.label}
                             onChange={(methods) => methods.length && set(o.key, { methods })} />
              <Chips<Season> all={SEASONS} on={o.seasons} labelOf={label} onChange={(seasons) => set(o.key, { seasons })}
                             classOf={(s) => `season-chip-${s}`} />
              <TimePicker times={o.times} onChange={(times) => set(o.key, { times })} />
            </div>
          </div>
        ))}
        {!entry.outbreaks.length && <p className="muted small">No outbreaks.</p>}
      </div>
    </div>
  );
}

export function GrottoesCard({ state, info }: { state: EditorState; info: SpeciesInfo }) {
  const { grottoes } = state.draft;
  const [grotto, setGrotto] = useState(grottoes[0]?.id ?? "");
  const [slot, setSlot] = useState(0);
  const [index, setIndex] = useState(0);
  const found = grottoes.flatMap((g) => g.slots.flatMap((entries, s) => entries.map((e, i) => ({ g, s, i, e }))))
    .filter((x) => x.e.species === info.species);
  const target = grottoes.find((g) => g.id === grotto);
  const occupant = target?.slots[slot]?.[index];
  const nameOf = (species: string) => state.loaded.species.get(species)?.name ?? species;

  const setEntry = (id: string, s: number, i: number, change: Partial<(typeof found)[number]["e"]>) =>
    state.setGrottoes(grottoes.map((g) => g.id !== id ? g : { ...g, slots: g.slots.map((entries, ss) => ss !== s ? entries :
      entries.map((e, ii) => (ii === i ? { ...e, ...change } : e))) }));

  return (
    <div className="enc-card">
      <div className="enc-row">
        <h3>Hidden Grottoes</h3>
        <span className="muted small">Each grotto has three slots of four entries; each day it rolls a slot and an entry. These keep their own files.</span>
      </div>
      {found.length ? (
        <table className="enc-table">
          <thead><tr><th>Grotto</th><th>Slot</th><th>Entry</th><th>Levels</th><th>Female below</th></tr></thead>
          <tbody>
            {found.map(({ g, s, i, e }) => (
              <tr key={`${g.id}:${s}:${i}`}>
                <td>{g.name}</td>
                <td>{s + 1}</td>
                <td>{i + 1}</td>
                <td>
                  <input type="number" min={1} max={100} value={e.min} onChange={(ev) => setEntry(g.id, s, i, { min: Number(ev.target.value) || 1 })} />–
                  <input type="number" min={1} max={100} value={e.max} onChange={(ev) => setEntry(g.id, s, i, { max: Number(ev.target.value) || 1 })} />
                </td>
                <td><input type="number" min={0} max={100} value={e.femaleBelow} onChange={(ev) => setEntry(g.id, s, i, { femaleBelow: Number(ev.target.value) || 0 })} /></td>
              </tr>
            ))}
          </tbody>
        </table>
      ) : <p className="muted small">In no Hidden Grotto.</p>}
      <div className="enc-row enc-wrap">
        <span className="small">Put it in</span>
        <select value={grotto} onChange={(e) => setGrotto(e.target.value)}>
          {grottoes.map((g) => <option key={g.id} value={g.id}>{g.name}</option>)}
        </select>
        <label className="enc-inline">slot
          <select value={slot} onChange={(e) => setSlot(Number(e.target.value))}>
            {(target?.slots ?? []).map((_, s) => <option key={s} value={s}>{s + 1}</option>)}
          </select>
        </label>
        <label className="enc-inline">entry
          <select value={index} onChange={(e) => setIndex(Number(e.target.value))}>
            {(target?.slots[slot] ?? []).map((e, i) => <option key={i} value={i}>{i + 1}: {nameOf(e.species)}</option>)}
          </select>
        </label>
        <button disabled={!occupant || occupant.species === info.species}
                onClick={() => occupant && setEntry(grotto, slot, index, { species: info.species, form: 0 })}>
          {occupant ? `Replace ${nameOf(occupant.species)}` : "Add"}
        </button>
        <span className="muted small">It keeps that entry's levels.</span>
      </div>
    </div>
  );
}
