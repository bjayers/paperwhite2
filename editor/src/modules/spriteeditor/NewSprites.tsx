// The Sprite Editor's sprites for new species and forms: an icon not made yet (Make battle-palette icon:
// sprite_edit.py generate-icon writes icon_remap.py's remap of the vanilla icon onto the battle palette, as apply
// would), and a walking sheet of its own for a species whose followers show another's (battle_sprite.py walking-new:
// the object code, the sheet on its battle palette, its follower rows pointed at it), to draw here afterwards.

import { useEffect, useState } from "react";
import { api } from "../../api.ts";
import { readIndexedPng } from "../palettes/png.ts";
import type { NewSheetResult } from "../../../server/spriteEditor.ts";
import { SpriteCanvas, type Backdrop } from "./SpriteCanvas.tsx";
import { framesOf, iconFiles, type Rgb, type Sprite } from "./model.ts";

/** The section shown for an icon not made yet: the vanilla icon, and the button that makes the battle-palette one. */
export function MakeIcon({ iconKey, group, backdrop, onMade }: { iconKey: string; group: string; backdrop: Backdrop; onMade(text: string): void }) {
  const [vanilla, setVanilla] = useState<{ sprite: Sprite; colours: (Rgb | null)[] } | null>(null);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const files = iconFiles(iconKey);
  useEffect(() => {
    let live = true;
    setVanilla(null);
    setError(null);
    // A form with no icon of its own (Arceus') shows its base's
    api.list(files.vanilla).then((own) => api.asset(own.length ? files.vanilla : `res/pokemon/${files.species}/${files.female ? "icon_female" : "icon"}.png`))
      .then(readIndexedPng)
      .then((image) => live && setVanilla({ sprite: { width: image.width, height: image.height, pixels: image.pixels },
        colours: image.colors.map((c, i) => (i === 0 ? null : (c as Rgb))) }))
      .catch(() => live && setVanilla(null));
    return () => { live = false; };
  }, [files.vanilla, files.species, files.female]);

  const make = async () => {
    setBusy(true);
    setError(null);
    try {
      const result = await api.spriteGenerateIcon({ key: iconKey, replace: false });
      if (!result.ok) { setError(result.error ?? "Not made"); return; }
      onMade(`Made ${result.written?.join(", ")} (${result.method?.toUpperCase()}, generated, not hand-edited)`);
    } catch (e) {
      setError((e as Error).message);
    } finally {
      setBusy(false);
    }
  };

  const groupName = group.slice("res/pokemon/".length);
  return (
    <section className="se-section">
      <h5>Icon <span className="muted">not made yet: no {files.png.slice(files.folder.length + 1)}</span></h5>
      <div className="se-actions">
        <button className="primary" onClick={make} disabled={busy}>{busy ? "Making…" : "Make battle-palette icon"}</button>
        {error && <span className="se-error">{error}</span>}
      </div>
      <div className="se-grid">
        <span className="se-label">Vanilla</span>
        <div className="se-row">
          {vanilla
            ? framesOf(vanilla.sprite, "icon").map((f, i) => (
              <SpriteCanvas key={i} sprite={vanilla.sprite} frame={f} colours={vanilla.colours} scale={4} backdrop={backdrop} />))
            : <span className="muted small">No vanilla icon to start from.</span>}
        </div>
        <span className="se-label">What it does</span>
        <span className="muted small">
          Re-indexes the vanilla icon onto {groupName}'s battle palette as <code>icon_remap.py</code> does (the method chosen in
          icon_remap_choices.json, IHM without one) and writes {files.png.slice("res/pokemon/".length)} and its .json, marked
          generated rather than hand-edited. Then it opens here to draw over. The game still builds from the vanilla icon.png.
        </span>
      </div>
    </section>
  );
}

type Template = "current" | "blank";
type Frames = 6 | 8 | null;

const TEMPLATES: { id: Template; label: string; note: string }[] = [
  { id: "current", label: "The sheet shown now", note: "A copy of the sheet its followers show today, in the colours they show it in, on its own battle palette: a start to draw over." },
  { id: "blank", label: "Blank", note: "Every pixel transparent: draw it from nothing." },
];
const FRAMES: { id: Frames; label: string; note: string }[] = [
  { id: null, label: "As it is", note: "The layout of the sheet it starts from (8 frames for a blank one)." },
  { id: 6, label: "6 frames", note: "Up, down and left, each standing and stepping; the game mirrors the left-facing frames to face right (\"mirrored\")." },
  { id: 8, label: "8 frames", note: "Right-facing frames of its own (\"asymmetric\"); from a 6-frame sheet they start as the left ones mirrored." },
];

/** A walking sheet of its own for a species whose followers show another's: the choices, what the tool will do (its
 * check, run again on each change), and Create. */
export function NewSheet({ species, form, label, onCreated, onClose }: {
  species: string;
  form: number;
  label: string;
  onCreated(folder: string, text: string): void;
  onClose(): void;
}) {
  const [template, setTemplate] = useState<Template>("current");
  const [frames, setFrames] = useState<Frames>(null);
  const [plan, setPlan] = useState<NewSheetResult | null>(null);
  const [error, setError] = useState<string | null>(null);
  const [busy, setBusy] = useState(false);
  const body = (write: boolean) => ({ species, form, template, write, ...(frames ? { frames } : {}) });

  useEffect(() => {
    let live = true;
    setError(null);
    api.spriteNewSheet(body(false)).then((r) => {
      if (!live) return;
      if ("error" in r) { setPlan(null); setError(r.error); } else setPlan(r);
    }, (e) => live && setError((e as Error).message));
    return () => { live = false; };
  }, [species, form, template, frames]);

  const create = async () => {
    setBusy(true);
    try {
      const r = await api.spriteNewSheet(body(true));
      if ("error" in r) { setError(r.error); return; }
      if (!r.ok) { setPlan(r); return; }
      onCreated(r.item.folder, `Made ${r.item.folder} (${r.item.code}); ${r.files.length} files written`);
    } catch (e) {
      setError((e as Error).message);
    } finally {
      setBusy(false);
    }
  };

  const errors = plan?.errors ?? [];
  return (
    <section className="se-section">
      <h5>New walking sheet <span className="muted">{label} has none of its own{plan?.item.current ? `: its followers show ${plan.item.current}` : ""}</span></h5>
      <div className="se-actions">
        <button className="primary" onClick={create} disabled={busy || !plan?.ok}>{busy ? "Creating…" : "Create the sheet"}</button>
        <button onClick={onClose}>Cancel</button>
        {error && <span className="se-error">{error}</span>}
      </div>
      <div className="se-grid">
        <span className="se-label">Start from</span>
        <div className="se-row">
          <div className="view-switch">
            {TEMPLATES.map((t) => <button key={t.id} className={template === t.id ? "active" : ""} onClick={() => setTemplate(t.id)}>{t.label}</button>)}
          </div>
          <span className="muted small">{TEMPLATES.find((t) => t.id === template)?.note}</span>
        </div>
        <span className="se-label">Frames</span>
        <div className="se-row">
          <div className="view-switch">
            {FRAMES.map((f) => <button key={String(f.id)} className={frames === f.id ? "active" : ""} onClick={() => setFrames(f.id)}>{f.label}</button>)}
          </div>
          <span className="muted small">{FRAMES.find((f) => f.id === frames)?.note}</span>
        </div>
        <span className="se-label">Starts as</span>
        <div className="se-row">
          {plan?.item.sheet
            ? <img className="se-pixels" src={`data:image/png;base64,${plan.item.sheet}`} alt="The new sheet" style={{ width: (plan.item.frames ?? 8) * (plan.item.size ?? 32) * 2 }} />
            : <span className="muted small">{plan ? "—" : "Checking…"}</span>}
          {plan?.item.layout && <span className="muted small">{plan.item.frames} frames of {plan.item.size}×{plan.item.size}, {plan.item.layout}: up, down, left{plan.item.frames === 8 ? ", right" : ""}, each standing then stepping</span>}
        </div>
        <span className="se-label">What it does</span>
        <div className="se-plan small">
          {!plan && !error && <span className="muted">Checking…</span>}
          {errors.map((e) => <div key={e} className="se-error">{e}</div>)}
          {plan?.warnings.map((w) => <div key={w} className="se-warning">{w}</div>)}
          {plan?.notes.map((n) => <div key={n} className="muted">{n}</div>)}
        </div>
        {plan?.ok && <>
          <span className="se-label">Files</span>
          <div className="se-plan small muted">{plan.files.map((f) => <div key={f}><code>{f}</code></div>)}</div>
        </>}
      </div>
    </section>
  );
}
