// A species' water cut as a wanderer on water (its overworld block's "water_cut"): how many of its sprite's drawn
// pixels the water cuts off its bottom, one number for every facing or one a facing, each facing's frame previewed with
// its waterline. The default is the game's (src/paperwhite2/ov036/paperwhite2_wanderers.c, Wanderers_SetWaterCut):
// 40% of that facing's drawn rows.

import { useEffect, useRef, useState } from "react";
import { spriteFrame } from "../overworld/sprites.ts";
import { WATER_CUT_FACINGS, type Overworld, type WaterCut, type WaterCutFacing } from "./model.ts";

/** The game's default cut of a frame's drawn rows, in pixels: WANDERER_WATER_CUT (FX32_CONST(0.4)) of them, rounded
 * as the fixed-point product is. */
export function defaultWaterCut(drawnRows: number): number {
  return Math.floor((drawnRows * 1638 + 2048) / 4096);
}

/** A facing's cut in pixels as set (undefined for the default). */
export function waterCutOf(cut: WaterCut | undefined, facing: WaterCutFacing): number | undefined {
  return typeof cut === "number" ? cut : cut?.[facing];
}

const FACING_LABELS: Record<WaterCutFacing, string> = { down: "Down", up: "Up", left: "Left", right: "Right" };
const DIRECTIONS: Record<WaterCutFacing, string> = { down: "DIR_DOWN", up: "DIR_UP", left: "DIR_LEFT", right: "DIR_RIGHT" };
const SCALE = 2;

/** One facing's frame, drawn larger, the rows the water cuts off shaded under a waterline; its drawn rows reported. */
function WaterlinePreview({ model, facing, pixels, onRows }: {
  model: string; facing: WaterCutFacing; pixels: number | undefined; onRows(rows: { top: number; bottom: number } | null): void;
}) {
  const ref = useRef<HTMLCanvasElement>(null);
  const [frame, setFrame] = useState<HTMLCanvasElement | null>(null);
  useEffect(() => {
    let live = true;
    spriteFrame(model, DIRECTIONS[facing]).then((c) => { if (live) setFrame(c); });
    return () => { live = false; };
  }, [model, facing]);
  const size = frame?.width ?? 32;
  let rows: { top: number; bottom: number } | null = null;
  if (frame) {
    const data = frame.getContext("2d")!.getImageData(0, 0, size, size).data;
    for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
      if (data[(y * size + x) * 4 + 3]) {
        if (!rows) rows = { top: y, bottom: y };
        rows.bottom = y;
      }
    }
  }
  const drawn = rows ? rows.bottom - rows.top + 1 : 0;
  const cut = rows ? Math.min(size, size - 1 - rows.bottom + (pixels ?? defaultWaterCut(drawn))) : 0;
  const key = rows ? `${rows.top}:${rows.bottom}` : "";
  useEffect(() => { onRows(rows); }, [key]); // eslint-disable-line react-hooks/exhaustive-deps
  useEffect(() => {
    const canvas = ref.current;
    if (!canvas || !frame) return;
    const ctx = canvas.getContext("2d")!;
    ctx.imageSmoothingEnabled = false;
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    ctx.drawImage(frame, 0, 0, size * SCALE, size * SCALE);
    const line = (size - cut) * SCALE;
    ctx.fillStyle = "rgba(40, 120, 200, 0.55)";
    ctx.fillRect(0, line, size * SCALE, cut * SCALE);
    ctx.fillStyle = "rgb(20, 90, 170)";
    ctx.fillRect(0, line, size * SCALE, 1);
  }, [frame, cut, size]);
  return <canvas ref={ref} className="enc-water-cut-frame" width={size * SCALE} height={size * SCALE} />;
}

/** The Overworld card's Water row: the cut by default, one for all facings or one a facing, with each facing's preview. */
export function WaterCutRow({ o, model, disabled, set }: {
  o: Overworld; model: string | null; disabled: boolean; set(value: WaterCut | undefined): void;
}) {
  const cut = o.water_cut;
  const mode = cut === undefined ? "default" : typeof cut === "number" ? "one" : "each";
  const [rows, setRows] = useState<Partial<Record<WaterCutFacing, { top: number; bottom: number } | null>>>({});
  /** A facing's shown value: as set, else its default from its frame's drawn rows. */
  const shown = (facing: WaterCutFacing) => {
    const own = waterCutOf(cut, facing);
    if (own !== undefined) return own;
    const r = rows[facing];
    return r ? defaultWaterCut(r.bottom - r.top + 1) : 0;
  };
  const clamp = (n: number) => Math.max(0, Math.min(63, Math.round(n) || 0));
  const setFacing = (facing: WaterCutFacing, value: number | undefined) => {
    const next: Partial<Record<WaterCutFacing, number>> = typeof cut === "object" ? { ...cut } : {};
    if (value === undefined) delete next[facing];
    else next[facing] = clamp(value);
    // (in the file's order: down, up, left, right)
    const ordered = Object.fromEntries(WATER_CUT_FACINGS.filter((f) => next[f] !== undefined).map((f) => [f, next[f]!]));
    set(Object.keys(ordered).length ? ordered : undefined);
  };
  return (
    <div>
      <span className="view-switch">
        <button className={mode === "default" ? "active" : ""} disabled={disabled} onClick={() => set(undefined)}>Default</button>
        <button className={mode === "one" ? "active" : ""} disabled={disabled}
                onClick={() => set(clamp(shown("down")))}>One for all</button>
        <button className={mode === "each" ? "active" : ""} disabled={disabled}
                onClick={() => set(Object.fromEntries(WATER_CUT_FACINGS.map((f) => [f, shown(f)])))}>Each facing</button>
      </span>
      {mode === "one" && (
        <label className="enc-inline enc-water-cut-one">Pixels cut
          <input type="number" min={0} max={63} value={cut as number} disabled={disabled}
                 onChange={(e) => set(clamp(Number(e.target.value)))} />
        </label>
      )}
      <div className="enc-water-cut-facings">
        {WATER_CUT_FACINGS.map((f) => {
          const own = waterCutOf(cut, f);
          return (
            <div key={f} className="enc-water-cut-facing">
              <span className="small">{FACING_LABELS[f]}</span>
              {model ? <WaterlinePreview model={model} facing={f} pixels={own} onRows={(r) => setRows((p) => ({ ...p, [f]: r }))} />
                : <span className="muted small">no sprite</span>}
              {mode === "each" ? (
                <span className="enc-water-cut-input">
                  <input type="number" min={0} max={63} value={own ?? ""} placeholder={String(shown(f))} disabled={disabled}
                         title="Pixels cut facing this way; empty for the default"
                         onChange={(e) => setFacing(f, e.target.value === "" ? undefined : Number(e.target.value))} />
                </span>
              ) : <span className="small muted">{shown(f)} px{own === undefined ? " (default)" : ""}</span>}
            </div>
          );
        })}
      </div>
      <p className="small muted">
        {o.grass === false ? "It floats over its grass, so it hovers over the water uncut; this applies only if it stands in its grass. " : ""}
        On water it sits in it with its bottom cut off at the waterline (the blue line): this many of its sprite's drawn
        pixels, counted up from its lowest. By default 40% of each facing's drawn rows; set one number for every facing,
        or one a facing (an empty one takes the default).
      </p>
    </div>
  );
}
