// The Shiny variants card of a species' or form's page in the Pokémon Editor (docs/paperwhite2/design/shiny-palettes.md):
// a battle group's shiny.pal and its alternate shinies (shiny_2.pal to shiny_4.pal, with shiny_variants.json's weights),
// each with its share of the shinies and previews of the battle sprite, the party icon and the walking sprite in its
// colours. Add alternate copies shiny.pal; Remove renumbers the later ones; Edit colours opens the Palettes page's
// swatches and colour editor on it here. Saving writes the palettes as the dump does (pal.ts) and the json as the data
// tools do (shared/shinyVariants.ts, whose pick is tools/paperwhite2/shiny_variants.py's); the build checks them.
// Unsaved edits stay while the page is left (drafts), until Save or Revert.

import { useCallback, useEffect, useMemo, useState } from "react";
import { api } from "../../api.ts";
import { documents } from "../../documents.ts";
import { navigate } from "../../navigation.ts";
import { MAX_VARIANTS, MAX_WEIGHT, MIN_WEIGHT, VARIANTS_FILE, addAlternate, limits, planSave, readWeights, removeAlternate, shares,
  variantFile, weightsProblem, type VariantFiles } from "../../../shared/shinyVariants.ts";
import { ColorEditor, PalettePreview, Swatches } from "../palettes/PaletteEditor.tsx";
import { parsePal, writePal, type Rgb } from "../palettes/pal.ts";
import { readIndexedPng, type IndexedImage } from "../palettes/png.ts";
import { SpriteCanvas } from "../spriteeditor/SpriteCanvas.tsx";
import { framesOf, spriteColours } from "../spriteeditor/model.ts";
import { TONE_FILE, readTone, tonedColours, type ToneParams } from "../spriteeditor/tone.ts";
import { Row } from "./FormPage.tsx";
import { SheetPreview, followerSheet } from "./FollowerSprites.tsx";

interface Disk extends VariantFiles {
  json: string | null;
  /** Each palette's version on disk (shiny.pal first), and the json's, for saving over only what was read. */
  versions: (string | null)[];
  jsonVersion: string | null;
  /** What the build would refuse in the files as they are (a stray alternate, weights that don't fit them). */
  problem: string | null;
}

type Edit = VariantFiles<Rgb[]>;

/** The art the previews draw: the front sprite, the icon with its slots, the follower's sheet and the game tone. */
interface Art {
  front: IndexedImage | null;
  icon: { image: IndexedImage; slots: number[] } | null;
  follower: Awaited<ReturnType<typeof followerSheet>>;
  tone: ToneParams | null;
}

// Unsaved edits by group folder, kept while the page shows another Pokémon
const drafts = new Map<string, Edit>();

const percent = (share: number) => `${((share / 256) * 100).toFixed(1)}%`;

async function readDisk(folder: string): Promise<Disk> {
  const listed = await api.list(`${folder}/shiny*.pal`);
  const numbers = listed.map((p) => /\/shiny_(\d)\.pal$/.exec(p)).filter((m): m is RegExpExecArray => !!m).map((m) => Number(m[1]));
  const json = await api.file(`${folder}/${VARIANTS_FILE}`).catch(() => null);
  const weights = json ? readWeights(json.text) : null;
  // The palettes there are, up to the last one the json or the files name
  const count = Math.max(1, ...numbers, weights?.length ?? 0);
  const files = await Promise.all(Array.from({ length: count }, (_, i) => api.file(`${folder}/${variantFile(i + 1)}`).catch(() => null)));
  let problem: string | null = null;
  const missing = files.findIndex((f) => !f);
  if (missing >= 0) problem = `${variantFile(missing + 1)} is missing`;
  else if (json && !weights) problem = `${VARIANTS_FILE} has no weights the editor can read`;
  else if (!json && count > 1) problem = `${variantFile(count)} has no ${VARIANTS_FILE} to give the weights`;
  else if (weights && weights.length !== count) problem = `${VARIANTS_FILE} gives ${weights.length} weights for ${count} palettes`;
  else if (weights) problem = weightsProblem(weights);
  return {
    palettes: files.map((f) => f?.text ?? ""), weights: json ? weights : null, json: json?.text ?? null,
    versions: files.map((f) => f?.version ?? null), jsonVersion: json?.version ?? null, problem,
  };
}

/** The edit state of what is on disk: its palettes' colours (a missing one as shiny.pal's) and weights fitted to them. */
function editOf(disk: Disk): Edit {
  const palettes = disk.palettes.map((text) => {
    try {
      return parsePal(text);
    } catch {
      return null;
    }
  });
  const first = palettes[0] ?? Array.from({ length: 16 }, (): Rgb => [0, 0, 0]);
  const colours = palettes.map((p) => p ?? first);
  const weights = colours.length > 1 ? colours.map((_, i) => disk.weights?.[i] ?? 1) : null;
  return { palettes: colours, weights };
}

function useArt(species: string, form: number, group: string, artFolder: string): Art | null {
  const [art, setArt] = useState<Art | null>(null);
  useEffect(() => {
    let live = true;
    const icon = Promise.all([api.asset(`res/pokemon/${group}/icon_battle.png`).then(readIndexedPng), api.file(`res/pokemon/${group}/icon_battle.json`)])
      .then(([image, meta]) => ({ image, slots: (JSON.parse(meta.text) as { slots: number[] }).slots }), () => null);
    Promise.all([api.asset(`res/pokemon/${artFolder}/front_single.png`).then(readIndexedPng).catch(() => null), icon,
      followerSheet(species, form).catch(() => null), api.file(TONE_FILE).then((f) => readTone(f.text), () => null)])
      .then(([front, iconArt, follower, tone]) => live && setArt({ front, icon: iconArt, follower, tone }));
    return () => { live = false; };
  }, [species, form, group, artFolder]);
  return art;
}

/** A variant's three previews: the battle sprite (a click picks a colour to edit), the icon (toned as the build tones it
 * when icon_tone.json is enabled) and the walking sprite, each where the group has it. */
function Previews({ art, colours, group, normal = false, onPick }: {
  art: Art | null; colours: Rgb[]; group: string; normal?: boolean; onPick?(index: number): void;
}) {
  if (!art) return <span className="muted pkm-hint">Reading the art…</span>;
  const icon = art.icon;
  let iconColours = icon ? spriteColours({ kind: "icon", slots: icon.slots }, colours) : null;
  if (icon && iconColours && art.tone?.enabled) iconColours = tonedColours(iconColours, icon.image.pixels, art.tone);
  const follower = art.follower && art.follower.group === group ? art.follower : null;
  return (
    <div className="shv-previews">
      <figure className="shv-preview">
        {art.front ? <PalettePreview image={art.front} colors={colours} offset={0} zoom={1} transparent highlight={null} onPick={onPick} />
          : <span className="muted pkm-hint">No front sprite</span>}
        <figcaption className="muted">Battle</figcaption>
      </figure>
      <figure className="shv-preview">
        {icon && iconColours ? <SpriteCanvas sprite={icon.image} frame={framesOf(icon.image, "icon")[0]} colours={iconColours} scale={2} />
          : <span className="muted pkm-hint">No battle-palette icon</span>}
        <figcaption className="muted">Icon{art.tone?.enabled ? " (game tone)" : ""}</figcaption>
      </figure>
      <figure className="shv-preview">
        {follower ? (normal ? <SheetPreview code={follower.code} row={follower.row} caption="" />
          : <SheetPreview code={follower.code} row={follower.row} battle={colours} caption="" />)
          : <span className="muted pkm-hint">{art.follower ? "Its follower takes another group's colours" : "No follower"}</span>}
        <figcaption className="muted">Walking</figcaption>
      </figure>
    </div>
  );
}

/** One variant's colours, edited with the Palettes page's swatches and colour editor. */
function ColourEditing({ colours, index, onIndex, onChange, onReset, resetLabel }: {
  colours: Rgb[]; index: number; onIndex(i: number): void; onChange(next: Rgb[]): void; onReset?(): void; resetLabel: string;
}) {
  return (
    <div className="shv-editing">
      <Swatches colors={colours} selected={new Set([index])} primary={index} onSelect={(i) => onIndex(i)} />
      <ColorEditor color={colours[index] ?? [0, 0, 0]} index={index} onChange={(c) => onChange(colours.map((old, i) => (i === index ? c : old)))} />
      <div className="shv-editing-actions">
        {onReset && <button onClick={onReset} title="Every colour as the other palette has it">{resetLabel}</button>}
        <span className="muted pkm-hint">Click a swatch or a pixel of the battle sprite to choose a colour; index 0 is transparent.</span>
      </div>
    </div>
  );
}

/** The card. group is the battle group's folder under res/pokemon (its palettes), artFolder the one with its front sprite
 * (a palette-only form's is its species'). */
export function ShinyVariantsCard({ species, form, name, group, artFolder }: {
  species: string; form: number; name: string; group: string; artFolder: string;
}) {
  const folder = `res/pokemon/${group}`;
  const [disk, setDisk] = useState<Disk | null>(null);
  const [normal, setNormal] = useState<Rgb[] | null>(null);
  const [edit, setEditState] = useState<Edit | null>(null);
  const [editing, setEditing] = useState<number | null>(null);
  const [index, setIndex] = useState(1);
  const [message, setMessage] = useState<{ ok: boolean; text: string } | null>(null);
  const [saving, setSaving] = useState(false);
  const [epoch, setEpoch] = useState(0);
  const art = useArt(species, form, group, artFolder);

  useEffect(() => {
    let live = true;
    readDisk(folder).then((d) => {
      if (!live) return;
      setDisk(d);
      setEditState(drafts.get(folder) ?? editOf(d));
    }, (e) => live && setMessage({ ok: false, text: (e as Error).message }));
    api.file(`${folder}/normal.pal`).then((f) => live && setNormal(parsePal(f.text)), () => live && setNormal(null));
    return () => { live = false; };
  }, [folder, epoch]);

  const saved = useMemo(() => (disk ? editOf(disk) : null), [disk]);
  const dirty = !!edit && !!saved && JSON.stringify(edit) !== JSON.stringify(saved);
  const setEdit = useCallback((next: Edit) => {
    setEditState(next);
    if (saved && JSON.stringify(next) === JSON.stringify(saved)) drafts.delete(folder);
    else drafts.set(folder, next);
  }, [folder, saved]);

  // Its files changed on disk (the Palettes page, the Sprite Editor, a pull): read again when nothing is unsaved here
  useEffect(() => documents.onFiles((paths) => {
    if (!dirty && paths.some((p) => p.startsWith(`${folder}/`) && /\/(normal|shiny(_\d)?)\.pal$|\/shiny_variants\.json$/.test(p))) setEpoch((n) => n + 1);
  }), [folder, dirty]);

  if (!edit || !disk) {
    return <section className="pkm-card"><h3>Shiny variants</h3>{message ? <p className="pkm-error">{message.text}</p> : <p className="muted">Reading…</p>}</section>;
  }
  const count = edit.palettes.length;
  const weights = edit.weights;
  const problem = weights ? weightsProblem(weights) : null;
  const groupShares = weights && !problem ? shares(limits(weights)) : null;
  const summary = count === 1 ? "shiny.pal only" : `${count} variants${groupShares ? `: ${groupShares.map(percent).join(" · ")}` : ""}`;

  const add = () => { setEdit(addAlternate(edit)); setEditing(count + 1); setIndex(1); setMessage(null); };
  const remove = (variant: number) => {
    const later = count > variant ? ` ${variantFile(variant + 1)}${count > variant + 1 ? " and on" : ""} move down a number.` : "";
    if (!confirm(`Remove ${variantFile(variant)} from ${name}'s shinies?${later} Nothing is written until Save.`)) return;
    setEdit(removeAlternate(edit, variant));
    setEditing(null);
    setMessage(null);
  };
  const setWeight = (variant: number, value: number) => {
    if (!weights || !Number.isFinite(value)) return;
    setEdit({ ...edit, weights: weights.map((w, i) => (i === variant - 1 ? Math.max(MIN_WEIGHT, Math.min(MAX_WEIGHT, Math.round(value))) : w)) });
  };
  const setColours = (variant: number, colours: Rgb[]) => setEdit({ ...edit, palettes: edit.palettes.map((p, i) => (i === variant - 1 ? colours : p)) });
  const revert = () => { drafts.delete(folder); setEditState(editOf(disk)); setEditing(null); setMessage(null); };

  const save = async () => {
    if (problem) return setMessage({ ok: false, text: problem });
    setSaving(true);
    setMessage(null);
    try {
      const plan = planSave(folder, disk, { palettes: edit.palettes.map(writePal), weights: edit.weights });
      const versionOf = (path: string) => {
        if (path.endsWith(VARIANTS_FILE)) return disk.jsonVersion;
        const i = edit.palettes.findIndex((_, n) => path.endsWith(`/${variantFile(n + 1)}`));
        return disk.versions[i] ?? null;
      };
      for (const { path, text } of plan.write) {
        let result = await api.save({ path, text, baseVersion: versionOf(path) });
        if (!result.ok && result.reason === "conflict") {
          if (!confirm(`${path} changed on disk since it was read here. Replace it?`)) throw new Error(`Stopped at ${path}: read it again (Revert) to see the change`);
          result = await api.save({ path, text, baseVersion: null });
        }
        if (!result.ok) throw new Error(result.reason === "invalid" ? `${path}: ${result.message}` : `${path} not saved`);
      }
      for (const path of plan.remove) await api.removeFile(path);
      drafts.delete(folder);
      const written = plan.write.length + plan.remove.length;
      setMessage({ ok: true, text: written ? `Saved: ${[...plan.write.map((w) => w.path.slice(folder.length + 1)), ...plan.remove.map((p) => `${p.slice(folder.length + 1)} removed`)].join(", ")}. Build to see it in the game.` : "Nothing to save." });
      setEditing(null);
    } catch (e) {
      setMessage({ ok: false, text: (e as Error).message });
    } finally {
      setSaving(false);
      setEpoch((n) => n + 1);
    }
  };

  const row = (variant: number) => {
    const colours = edit.palettes[variant - 1];
    const file = variantFile(variant);
    const open = editing === variant;
    const share = groupShares?.[variant - 1];
    return (
      <Row key={variant} label={variant === 1 ? "shiny.pal" : file} hint={variant === 1
        ? "The first shiny; with no alternates, every shiny."
        : `Alternate ${variant - 1}: the same 16 index roles as normal.pal and shiny.pal.`}>
        <div className="shv-variant">
          <Previews art={art} colours={colours} group={group}
            onPick={open ? (i) => { if (i > 0 && i < 16) setIndex(i); } : undefined} />
          <div className="shv-side">
            {weights ? (
              <label className="shv-weight">
                <span className="muted">Weight</span>
                <input type="number" min={MIN_WEIGHT} max={MAX_WEIGHT} value={weights[variant - 1]} onChange={(e) => setWeight(variant, Number(e.target.value))} />
                <span className={share === 0 ? "pkm-error" : "muted"}>{share === undefined ? "—" : `${percent(share)} · ${share} of 256`}</span>
              </label>
            ) : <span className="muted pkm-hint">Every shiny (100%)</span>}
            <div className="shv-buttons">
              <button className={open ? "active" : ""} onClick={() => { setEditing(open ? null : variant); setIndex(1); }}>{open ? "Done" : "Edit colours"}</button>
              <button onClick={() => navigate("graphics", { page: "palettes", path: `${folder}/${file}` })}
                disabled={variant > disk.palettes.length || dirty}
                title={variant > disk.palettes.length ? "Save it first: it isn't on disk yet" : dirty ? "Save or revert first: the Palettes page edits the file on disk"
                  : "Ramps, hue shifts, import from an image editor's .pal or PNG, with normal.pal beside it"}>Palettes page…</button>
              {variant > 1 && <button className="danger" onClick={() => remove(variant)} title="Take it out; the later alternates move down a number">Remove</button>}
            </div>
          </div>
          {open && <ColourEditing colours={colours} index={index} onIndex={setIndex} onChange={(next) => setColours(variant, next)}
            resetLabel={variant === 1 ? "Copy normal.pal" : "Copy shiny.pal"}
            onReset={variant === 1 ? (normal ? () => setColours(1, normal) : undefined) : () => setColours(variant, edit.palettes[0])} />}
        </div>
      </Row>
    );
  };

  return (
    <section className="pkm-card">
      <div className="pkm-card-head">
        <h3>Shiny variants <span className="muted">{summary}{dirty ? " · unsaved" : ""}</span></h3>
        <span className="spacer" />
        <button onClick={add} disabled={count >= MAX_VARIANTS}
          title={count >= MAX_VARIANTS ? `${MAX_VARIANTS} shinies at most: shiny.pal and three alternates` : "A new alternate shiny palette, a copy of shiny.pal to recolour"}>+ Add alternate</button>
        <button onClick={revert} disabled={!dirty}>Revert</button>
        <button className="primary" onClick={() => void save()} disabled={!dirty || saving || !!problem}>{saving ? "Saving…" : "Save variants"}</button>
      </div>
      <p className="muted pkm-note">A shiny {name} shows one of these for life, picked by its PID's second byte against the weights, on its battle
        sprite, icon, follower and wanderer alike ({folder}/, {VARIANTS_FILE}). <b>Changing the weights or the number of variants reshuffles which
        variant existing shinies show.</b> Saved with this card's Save, not the editor's.</p>
      {disk.problem && <p className="pkm-error pkm-note">On disk: {disk.problem}. The build stops on it until it is fixed here (Save) or by hand.</p>}
      {problem && <p className="pkm-error pkm-note">{problem}</p>}
      {message && <p className={`pkm-note${message.ok ? "" : " pkm-error"}`}>{message.text}</p>}
      <div className="pkm-rows">
        {normal && (
          <Row label="normal.pal" hint="For comparison: the colours every non-shiny shows.">
            <div className="shv-variant"><Previews art={art} colours={normal} group={group} normal /></div>
          </Row>
        )}
        {edit.palettes.map((_, i) => row(i + 1))}
      </div>
    </section>
  );
}
