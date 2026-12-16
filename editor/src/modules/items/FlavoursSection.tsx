// A berry's Flavours section: its five strengths (res/paperwhite2/berry_flavours.json, held in the document store, so
// undo, the build's check and changes on disk work as for any file) and the bag's pentagon chart for them. The file
// has its own Save, since the item's Save writes the item's file only.

import { documents, useDocuments } from "../../documents.ts";
import type { JsonMap, JsonValue } from "../../../shared/json.ts";
import { useHeld } from "../followers/DocForm.tsx";
import { NumberBox } from "../entree/parts.tsx";
import {
  BERRY_FLAVOURS, FLAVOURS, FLAVOUR_NAMES, MAX_STRENGTH, berryStrengths, chartPoints, clampStrength, radiusShare,
} from "../../../shared/berryFlavours.ts";

const SIZE = 180;
const CENTRE = SIZE / 2;
const RADIUS = 62;
const RINGS = [0.2, 0.5, 0.7, 0.85, 1];

/** The corners of a regular pentagon at a share of the radius, first flavour at the top, clockwise. */
function corners(radius: number): [number, number][] {
  return FLAVOURS.map((_, i) => {
    const angle = -Math.PI / 2 + (i * 2 * Math.PI) / FLAVOURS.length;
    return [CENTRE + radius * Math.cos(angle), CENTRE + radius * Math.sin(angle)];
  });
}

const points = (list: [number, number][]) => list.map(([x, y]) => `${x.toFixed(1)},${y.toFixed(1)}`).join(" ");

/** The pentagon chart: the berry's shape over the scale's rings (20%, 50%, 70%, 85% and 100% of the radius). */
export function FlavourChart({ strengths }: { strengths: number[] }) {
  const labels = corners(RADIUS + 14);
  return (
    <svg className="berry-chart" width={SIZE} height={SIZE} viewBox={`0 0 ${SIZE} ${SIZE}`} role="img" aria-label="Flavour chart">
      {RINGS.map((s) => <polygon key={s} points={points(corners(RADIUS * s))} className="berry-ring" />)}
      {corners(RADIUS).map(([x, y], i) => <line key={i} x1={CENTRE} y1={CENTRE} x2={x} y2={y} className="berry-ring" />)}
      <polygon points={points(chartPoints(strengths, CENTRE, CENTRE, RADIUS))} className="berry-shape" />
      {labels.map(([x, y], i) => <text key={i} x={x} y={y} textAnchor="middle" dominantBaseline="middle" className="berry-label">{FLAVOUR_NAMES[FLAVOURS[i]]}</text>)}
    </svg>
  );
}

export function FlavoursSection({ berry }: { berry: string }) {
  const { data, error, dirty } = useHeld(BERRY_FLAVOURS);
  const { docs } = useDocuments();
  const doc = docs.get(BERRY_FLAVOURS);
  if (error) return <p className="pkm-error">{BERRY_FLAVOURS}: {error}</p>;
  if (data === null) return <p className="muted">Reading {BERRY_FLAVOURS}…</p>;
  const strengths = berryStrengths(data, berry);
  const set = (i: number, n: number) => {
    const next = [...strengths];
    next[i] = clampStrength(n);
    const entry: JsonMap = new Map<string, JsonValue>(FLAVOURS.map((f, j) => [f, next[j]]));
    documents.edit(BERRY_FLAVOURS, ["berries", berry], entry);
  };
  const listed = ((data as JsonMap).get("berries") as JsonMap | undefined)?.has(berry);
  return (
    <section className="berry-flavours">
      <div className="berry-head">
        <h3>Flavours</h3>
        <span className="muted">{BERRY_FLAVOURS}{listed ? "" : " (this berry is not listed yet: setting a value adds it)"}</span>
        <span className="spacer" />
        {dirty && <span className="muted">unsaved</span>}
        <button onClick={() => documents.undo(BERRY_FLAVOURS)} disabled={!doc?.past.length}>Undo</button>
        <button className="primary" onClick={() => documents.save(BERRY_FLAVOURS)} disabled={!dirty || doc?.saving}
                title="Saves the flavours file, with the build's check">Save flavours</button>
      </div>
      {doc?.saveError && <div className="notice error">Not saved: {doc.saveError}</div>}
      <div className="berry-body">
        <div className="berry-fields">
          {FLAVOURS.map((f, i) => (
            <div key={f} className="berry-field">
              <span>{FLAVOUR_NAMES[f]}</span>
              <NumberBox value={strengths[i]} min={0} max={MAX_STRENGTH} onChange={(n) => set(i, n)} />
              <span className="muted">{Math.round(radiusShare(strengths[i]) * 100)}% of the chart's radius</span>
            </div>
          ))}
          <p className="muted berry-note">Strengths 0 to {MAX_STRENGTH}. The chart reaches 20% of its radius at 0, 50% at 10, 70% at 20, 85% at 30 and 100% at 40.</p>
        </div>
        <FlavourChart strengths={strengths} />
      </div>
    </section>
  );
}
