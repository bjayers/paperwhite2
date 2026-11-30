// "Revert to vanilla…": a modal that re-maps the vanilla sheet (as it was before the battle-palette remap, from git)
// onto the battle palette by hand, colour by colour, so no two original colours merge by accident. Left: the vanilla
// sheet and the battle sprite with its swatches (clicking either picks the selected row's battle index). Middle: one
// frame large, vanilla and re-indexed, where a click selects the colour under it (the hover shows its pixels, as the
// Replace tool does), then each original colour and the battle index it becomes. Right: a live preview of the re-indexed sheet, normal and shiny.
// The logic (suggestions, duplicates, applying) is model.ts's; applying is the page's (an undoable edit).

import { useEffect, useMemo, useState } from "react";
import { toHex as rgbHex } from "../palettes/pal.ts";
import { SpriteCanvas } from "./SpriteCanvas.tsx";
import { SHEET_FRAME_NAMES, applyMapping, currentRemap, framesOf, mappingState, suggestMapping, usedIndices,
  type ColourMapping, type Rgb, type Sprite } from "./model.ts";

/** Preview index for a colour not mapped yet, drawn magenta. */
const UNMAPPED = 16;
const MAGENTA: Rgb = [255, 0, 255];

export interface RevertProps {
  vanilla: { sprite: Sprite; colours: (Rgb | null)[] };
  current: Sprite;
  battle: Sprite | null;
  normal: Rgb[];
  shiny: Rgb[] | null;
  onApply(pixels: Uint8Array): void;
  onClose(): void;
}

const chip = (c: Rgb | null | undefined) => (c ? { background: rgbHex(c) } : undefined);

export function RevertToVanilla({ vanilla, current, battle, normal, shiny, onApply, onClose }: RevertProps) {
  const used = useMemo(() => usedIndices(vanilla.sprite.pixels), [vanilla]);
  const sameSize = vanilla.sprite.width === current.width && vanilla.sprite.height === current.height;
  const remap = useMemo(() => currentRemap(vanilla.sprite, current), [vanilla, current]);
  const suggestions = useMemo(() => suggestMapping(vanilla.sprite, current), [vanilla, current]);
  // The suggestions start the table, marked as such until the row is chosen by hand
  const [mapping, setMapping] = useState<ColourMapping>(() => new Map(suggestions));
  const [suggested, setSuggested] = useState<Set<number>>(() => new Set(suggestions.keys()));
  const [selected, setSelected] = useState<number>(() => used.find((u) => !suggestions.has(u.index))?.index ?? used[0]?.index ?? 0);
  const [mergeOk, setMergeOk] = useState(false);
  const [isolate, setIsolate] = useState(false);
  // The frame shown large (Down when the sheet has one), and the original colour under the pointer there
  const [frameIndex, setFrameIndex] = useState(2);
  const [hovered, setHovered] = useState<number | null>(null);
  // An original colour's row under the pointer, marked on the big frames as a pixel there is
  const [rowHover, setRowHover] = useState<number | null>(null);
  // The battle index under the pointer on the battle sprite (its swatch is marked) or on a swatch (its pixels are)
  const [battleHover, setBattleHover] = useState<number | null>(null);
  const [swatchHover, setSwatchHover] = useState<number | null>(null);
  // The battle sprite, its swatches and the big re-indexed frame in shiny.pal instead of normal.pal
  const [showShiny, setShowShiny] = useState(false);

  const state = useMemo(() => mappingState(used.map((u) => u.index), mapping), [used, mapping]);
  const merged = [...state.duplicates.values()].reduce((n, froms) => n + froms.length, 0);
  useEffect(() => { if (!state.duplicates.size) setMergeOk(false); }, [state.duplicates.size]);
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => { if (e.key === "Escape") onClose(); };
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, [onClose]);

  const vFrames = framesOf(vanilla.sprite, "sheet");
  const pFrames = framesOf(vanilla.sprite, "sheet");
  const previewPixels = useMemo(() => applyMapping(vanilla.sprite.pixels, mapping, UNMAPPED), [vanilla, mapping]);
  const preview: Sprite = { width: vanilla.sprite.width, height: vanilla.sprite.height, pixels: previewPixels };
  const previewColours = (palette: Rgb[]): (Rgb | null)[] => [null, ...Array.from({ length: 15 }, (_, i) => palette[i + 1] ?? null), MAGENTA];
  // The vanilla sheet, with every colour but the selected one faded when isolating
  const vanillaColours = vanilla.colours.map((c, i) => (isolate && i !== selected && c
    ? ([Math.round(c[0] * 0.25 + 150 * 0.75), Math.round(c[1] * 0.25 + 150 * 0.75), Math.round(c[2] * 0.25 + 150 * 0.75)] as Rgb) : c));

  const big = vFrames[Math.min(frameIndex, vFrames.length - 1)];
  const bigScale = big ? Math.max(3, Math.floor(224 / big.width)) : 3;
  const originalAt = (x: number, y: number) => vanilla.sprite.pixels[y * vanilla.sprite.width + x];
  // The big frames' pointer: the hover shows every pixel of the original colour under it in the frame, a click selects
  // that colour's row
  const bigPointer = {
    cursor: "crosshair",
    onStroke: (x: number, y: number, phase: "start" | "move" | "end") => {
      if (phase !== "start") return;
      const index = originalAt(x, y);
      if (index) setSelected(index);
    },
    onHover: (x: number | null, y: number | null) => setHovered(x === null || y === null ? null : originalAt(x, y) || null),
  };
  // Every pixel of an index in a frame (or the whole sprite)
  const pixelsOf = (sprite: Sprite, index: number | null, area?: { x: number; y: number; width: number; height: number }) => {
    if (!index) return null;
    const a = area ?? { x: 0, y: 0, width: sprite.width, height: sprite.height };
    const points: [number, number][] = [];
    for (let py = a.y; py < a.y + a.height; py++)
      for (let px = a.x; px < a.x + a.width; px++) if (sprite.pixels[py * sprite.width + px] === index) points.push([px, py]);
    return points;
  };
  // The original colour marked on both big frames: the hovered row's, else the one under the pointer there
  const bigMarks = big ? pixelsOf(vanilla.sprite, rowHover ?? hovered, big) : null;
  const battlePalette = showShiny && shiny ? shiny : normal;
  const otherPalette = showShiny ? normal : shiny;
  const battleAt = (x: number, y: number) => (battle ? battle.pixels[y * battle.width + x] : 0);

  const pick = (battleIndex: number) => {
    if (!selected) return;
    const wasMapped = mapping.has(selected);
    setMapping((m) => new Map(m).set(selected, battleIndex));
    setSuggested((s) => { const n = new Set(s); n.delete(selected); return n; });
    // On to the next colour with nothing chosen, when this one had none
    if (wasMapped) return;
    const at = used.findIndex((u) => u.index === selected);
    const next = [...used.slice(at + 1), ...used.slice(0, at)].find((u) => !mapping.has(u.index));
    if (next) setSelected(next.index);
  };
  const useSuggestions = () => {
    const fresh = [...suggestions.keys()].filter((k) => !mapping.has(k));
    setMapping((m) => { const n = new Map(m); for (const k of fresh) n.set(k, suggestions.get(k)!); return n; });
    setSuggested((s) => new Set([...s, ...fresh]));
  };
  const clearAll = () => { setMapping(new Map()); setSuggested(new Set()); setMergeOk(false); };

  const complete = !state.unmapped.length;
  const canApply = sameSize && complete && (!state.duplicates.size || mergeOk);
  const why = !sameSize ? "The vanilla sheet's size differs from this sheet's, so it can't replace it."
    : !complete ? `${state.unmapped.length} colour${state.unmapped.length === 1 ? "" : "s"} not mapped yet (flagged in the table).`
    : state.duplicates.size && !mergeOk ? "Tick the box to apply with merged colours." : "";

  const dupOf = (index: number): string => {
    const to = mapping.get(index);
    const others = (to === undefined ? undefined : state.duplicates.get(to))?.filter((x) => x !== index);
    return others?.length ? `also #${others.join(", #")}` : "";
  };

  return (
    <div className="se-modal-back" onMouseDown={(e) => { if (e.target === e.currentTarget) onClose(); }}>
      <div className="se-modal" role="dialog" aria-label="Revert to vanilla">
        <div className="se-modal-head">
          <h3>Revert to vanilla <span className="muted small">re-map the sheet from before the remap onto the battle palette, colour by colour</span></h3>
          <div className="se-actions">
            <button className="primary" disabled={!canApply} onClick={() => onApply(previewPixels)}
                    title="Replaces the sheet's pixels in the editor (Undo restores them); Save writes the file">Apply to the sheet</button>
            <button onClick={onClose}>Cancel</button>
            <button onClick={useSuggestions} disabled={![...suggestions.keys()].some((k) => !mapping.has(k))}
                    title="Fills the colours with nothing chosen with the index the current remap gave all their pixels">Use suggestions</button>
            <button onClick={clearAll} disabled={!mapping.size}>Clear all</button>
            {state.duplicates.size > 0 && (
              <label className="se-inline se-warning">
                <input type="checkbox" checked={mergeOk} onChange={(e) => setMergeOk(e.target.checked)} />
                {" "}Apply with {merged} colours merged into {state.duplicates.size} {state.duplicates.size === 1 ? "index" : "indices"} on purpose
              </label>
            )}
            {shiny && (
              <span className="view-switch" title="The battle sprite, its swatches and the big re-indexed frame in this palette">
                <button className={showShiny ? "" : "active"} onClick={() => setShowShiny(false)}>Normal</button>
                <button className={showShiny ? "active" : ""} onClick={() => setShowShiny(true)}>Shiny</button>
              </span>
            )}
            <span className={canApply ? "muted small" : "se-error"}>{canApply ? "Ready to apply." : why}</span>
          </div>
        </div>
        <div className="se-modal-cols">
          <div className="se-modal-col">
            <section className="se-section">
              <h5>Vanilla sheet <span className="muted">before the remap, in its own colours</span></h5>
              <div className="se-row se-frames">
                {vFrames.map((f, i) => (
                  <figure key={i} className={`se-ref${i === frameIndex ? " se-ref-active" : ""}`} title="Show this frame large">
                    <SpriteCanvas sprite={vanilla.sprite} frame={f} colours={vanillaColours} scale={2} onClick={() => setFrameIndex(i)} />
                    <figcaption className="muted small">{SHEET_FRAME_NAMES[i] ?? i + 1}</figcaption>
                  </figure>
                ))}
              </div>
              <label className="se-inline"><input type="checkbox" checked={isolate} onChange={(e) => setIsolate(e.target.checked)} />
                {" "}Fade all but the selected colour (#{selected})</label>
            </section>
            <section className="se-section">
              <h5>Battle sprite <span className="muted">click a pixel or a swatch to pick the selected colour's index</span></h5>
              {battle
                ? <SpriteCanvas sprite={battle} colours={[null, ...battlePalette.slice(1)]} scale={battle.width > 128 ? 2 : 3}
                                marks={pixelsOf(battle, swatchHover)}
                                pointer={{ cursor: "crosshair", onStroke: (x, y, phase) => {
                                  if (phase !== "start") return;
                                  const i = battleAt(x, y);
                                  if (i) pick(i);
                                },
                                preview: (x, y) => { const points = pixelsOf(battle, battleAt(x, y)); return points ? { points, colour: null } : null; },
                                onHover: (x, y) => setBattleHover(x === null || y === null ? null : battleAt(x, y) || null) }} />
                : <p className="muted small">No battle art for this group: pick from the swatches.</p>}
              <div className="se-swatches">
                {Array.from({ length: 15 }, (_, i) => i + 1).map((i) => (
                  <button key={i} className={`se-swatch${mapping.get(selected) === i ? " active" : ""}${battleHover === i ? " hovered" : ""}`}
                          onClick={() => pick(i)} onMouseEnter={() => setSwatchHover(i)} onMouseLeave={() => setSwatchHover(null)}
                          title={`Battle index ${i}: ${rgbHex(normal[i] ?? [0, 0, 0])}${shiny ? `, shiny ${rgbHex(shiny[i] ?? [0, 0, 0])}` : ""}`}>
                    <span className="se-chip" style={chip(battlePalette[i])} />
                    {otherPalette && <span className="se-chip se-chip-small" style={chip(otherPalette[i])} />}
                    <span className="se-chip-label">{i}</span>
                  </button>
                ))}
              </div>
              <p className="muted small">Large chip: {showShiny ? "shiny.pal" : "normal.pal"}{otherPalette ? `, small chip: ${showShiny ? "normal.pal" : "shiny.pal"}` : ""}. The swatch under the pointer's colour is outlined, and hovering a swatch marks its pixels.</p>
            </section>
          </div>

          <div className="se-modal-col">
            {big && (
              <section className="se-section">
                <h5>Pick a colour <span className="muted">{SHEET_FRAME_NAMES[frameIndex] ?? frameIndex + 1}; click a pixel in either to select its colour</span></h5>
                <div className="se-row se-big-pair">
                  <figure className="se-big">
                    <SpriteCanvas sprite={vanilla.sprite} frame={big} colours={vanillaColours} scale={bigScale} pointer={bigPointer} marks={bigMarks} />
                    <figcaption className="muted small">Vanilla</figcaption>
                  </figure>
                  <figure className="se-big">
                    <SpriteCanvas sprite={preview} frame={big} colours={previewColours(battlePalette)} scale={bigScale} pointer={bigPointer} marks={bigMarks} />
                    <figcaption className="muted small">Re-indexed{showShiny && shiny ? " (shiny)" : ""}</figcaption>
                  </figure>
                </div>
                <p className="muted small">
                  {rowHover ?? hovered ? <>Marked: <b>#{rowHover ?? hovered}</b>{mapping.has((rowHover ?? hovered)!) ? <> → #{mapping.get((rowHover ?? hovered)!)}</> : " (not mapped)"}. </> : null}
                  Another frame: click it in the vanilla sheet or the preview.
                </p>
              </section>
            )}
            <section className="se-section">
              <h5>Colours <span className="muted">{used.length} original · {mapping.size} mapped</span></h5>
              {!sameSize && <p className="se-error small">The vanilla sheet is {vanilla.sprite.width}×{vanilla.sprite.height} and this one {current.width}×{current.height}: it can't be applied.</p>}
              <p className="muted small">Transparent (0) stays 0. A <span className="se-warning">suggested</span> index is the one the current remap gave all of
                that colour's pixels; a colour it split has none (the selected row shows what it made of it).</p>
              <div className="se-map">
                {used.map(({ index, count }) => {
                  const to = mapping.get(index);
                  const dup = dupOf(index);
                  const unmapped = to === undefined;
                  const was = remap.get(index) ?? [];
                  return (
                    <div key={index} className={`se-map-row${selected === index ? " selected" : ""}${dup ? " dup" : ""}${unmapped ? " unmapped" : ""}`}
                         onClick={() => setSelected(index)} onMouseEnter={() => setRowHover(index)} onMouseLeave={() => setRowHover(null)}>
                      <span className="se-chip" style={chip(vanilla.colours[index])} />
                      <span className="se-chip-label">#{index}</span>
                      <span className="muted small se-map-count">{count} px</span>
                      <span className="se-arrow">→</span>
                      {unmapped
                        ? <span className="se-chip se-chip-empty" title="Not mapped yet" />
                        : <><span className="se-chip" style={chip(normal[to])} />
                          {shiny && <span className="se-chip se-chip-small" style={chip(shiny[to])} title="Shiny" />}</>}
                      <span className="se-chip-label">{unmapped ? "—" : `#${to}`}</span>
                      <span className="small se-map-note">
                        {unmapped && <span className="se-error">not mapped</span>}
                        {suggested.has(index) && <span className="se-warning">suggested</span>}
                        {dup && <span className="se-error">merged: {dup}</span>}
                        {!suggested.has(index) && !dup && !unmapped && <span className="muted">chosen</span>}
                      </span>
                      {selected === index && was.length > 0 && (
                        <span className="muted small se-map-was" title="What the current remap made of this colour's pixels">
                          now {was.map((s) => `${s.index ? `#${s.index}` : "transparent"} (${s.count})`).join(", ")}
                        </span>
                      )}
                    </div>
                  );
                })}
              </div>
            </section>
          </div>

          <div className="se-modal-col">
            <section className="se-section">
              <h5>Preview <span className="muted">normal.pal; unmapped colours show magenta</span></h5>
              <div className="se-row se-frames">
                {pFrames.map((f, i) => (
                  <figure key={i} className={`se-ref${i === frameIndex ? " se-ref-active" : ""}`} title="Show this frame large">
                    <SpriteCanvas sprite={preview} frame={f} colours={previewColours(normal)} scale={2} onClick={() => setFrameIndex(i)} />
                    <figcaption className="muted small">{SHEET_FRAME_NAMES[i] ?? i + 1}</figcaption>
                  </figure>
                ))}
              </div>
            </section>
            {shiny && (
              <section className="se-section">
                <h5>Shiny preview <span className="muted">the same indices through shiny.pal</span></h5>
                <div className="se-row se-frames">
                  {pFrames.map((f, i) => (
                    <figure key={i} className={`se-ref${i === frameIndex ? " se-ref-active" : ""}`} title="Show this frame large">
                      <SpriteCanvas sprite={preview} frame={f} colours={previewColours(shiny)} scale={2} onClick={() => setFrameIndex(i)} />
                      <figcaption className="muted small">{SHEET_FRAME_NAMES[i] ?? i + 1}</figcaption>
                    </figure>
                  ))}
                </div>
              </section>
            )}
          </div>
        </div>
      </div>
    </div>
  );
}
