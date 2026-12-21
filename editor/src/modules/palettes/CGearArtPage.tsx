// The C-Gear page: the user's C-Gear art imported as it comes from Aseprite. Each target (tools/paperwhite2/
// cgear_import.py targets) is a page's working file (C-Gear-Home.png ... C-Gear-Loading.png, Party's with its slot's
// hexagon), a marks sheet, the grid, a side button's 16 by 16 icon (Home's six, the Map's one) or a Home marker's label
// (32 or 48 by 16, the same in every skin). A dropped or chosen
// PNG picks its target by its file name (shared/cgearArt.ts), the tool does the mechanical steps (Party's slot cut out, the marks
// cropped, an icon's colors matched to the buttons' palette) and the build's checks, and shows the result as the touch
// screen will; Apply writes the files, Undo writes back what they were, and Restore puts back the last commit's. The
// Map page's anchors have a tool of their own (CGearMapAnchors.tsx).

import { useCallback, useEffect, useState, type DragEvent } from "react";
import { api } from "../../api.ts";
import type { CGearArtCheck, CGearArtTarget } from "../../../shared/api.ts";
import { guessTarget, sizeFits, sizesText } from "../../../shared/cgearArt.ts";
import { CGearMapAnchors } from "./CGearMapAnchors.tsx";

interface Chosen {
  file: string;
  base64: string;
  size: [number, number];
}

interface Applied {
  target: string;
  title: string;
  files: Record<string, string>;
  what: string;
}

const GROUPS: { group: CGearArtTarget["group"]; title: string }[] = [
  { group: "page", title: "Pages" },
  { group: "piece", title: "Pieces" },
  { group: "button", title: "Side buttons (Home's and the Map's)" },
  { group: "label", title: "Home marker labels" },
];

async function toBase64(file: File): Promise<string> {
  const bytes = new Uint8Array(await file.arrayBuffer());
  let text = "";
  for (let i = 0; i < bytes.length; i += 0x8000) text += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
  return btoa(text);
}

async function pngSize(file: File): Promise<[number, number] | null> {
  const head = new DataView(await file.slice(0, 24).arrayBuffer());
  if (head.byteLength < 24 || head.getUint32(0) !== 0x89504e47 || head.getUint32(12) !== 0x49484452) return null;
  return [head.getUint32(16), head.getUint32(20)];
}

export function CGearArtPage({ requested }: { requested?: { name: string } } = {}) {
  const [targets, setTargets] = useState<CGearArtTarget[] | null>(null);
  const [error, setError] = useState<string | null>(null);
  const [name, setName] = useState<string | null>(null);
  const [current, setCurrent] = useState<CGearArtCheck | null>(null);
  const [chosen, setChosen] = useState<Chosen | null>(null);
  const [guessed, setGuessed] = useState<string | null>(null);
  const [result, setResult] = useState<CGearArtCheck | null>(null);
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState<string | null>(null);
  const [zoom, setZoom] = useState(2);
  const [history, setHistory] = useState<Applied[]>([]);
  const [dragging, setDragging] = useState(false);
  // The Map page's anchors tool shown in place of a target
  const [anchorsOpen, setAnchorsOpen] = useState(false);

  useEffect(() => {
    api.cgearArtTargets().then((list) => {
      setTargets(list);
      setName((n) => n ?? list[0]?.name ?? null);
    }).catch((e) => setError((e as Error).message));
  }, []);

  const target = targets?.find((t) => t.name === name) ?? null;

  // A target another editor asked for (a new object each time, so the same one can be asked for again)
  useEffect(() => {
    if (requested && targets?.some((t) => t.name === requested.name)) {
      setAnchorsOpen(false);
      setName(requested.name);
    }
  }, [requested, targets]);

  const readCurrent = useCallback(() => {
    if (!name) return;
    setCurrent(null);
    api.cgearArtCheck(name).then(setCurrent).catch((e) => setMessage((e as Error).message));
  }, [name]);

  useEffect(readCurrent, [readCurrent]);

  const check = async (forTarget: CGearArtTarget, file: Chosen) => {
    setResult(null);
    if (!sizeFits(forTarget, file.size)) {
      setResult({ ok: false, target: forTarget.name, steps: [], checks: [], notes: [], previews: [], files: [], unchanged: [],
        written: false, errors: [`${file.file} is ${file.size[0]}×${file.size[1]}; ${forTarget.title} takes ${sizesText(forTarget)}.`] });
      return;
    }
    setBusy(true);
    try {
      setResult(await api.cgearArtCheck(forTarget.name, file.base64));
    } catch (e) {
      setMessage((e as Error).message);
    } finally {
      setBusy(false);
    }
  };

  const choose = async (file: File) => {
    if (!targets) return;
    setMessage(null);
    const size = await pngSize(file);
    if (!size) {
      setMessage(`${file.name} isn't a PNG.`);
      return;
    }
    const next = { file: file.name, base64: await toBase64(file), size };
    const guess = guessTarget(file.name, targets, size);
    const forTarget = guess ?? target;
    if (!forTarget) return;
    setGuessed(guess ? guess.name : null);
    setName(forTarget.name);
    setChosen(next);
    await check(forTarget, next);
  };

  const retarget = async (next: string) => {
    const forTarget = targets?.find((t) => t.name === next);
    if (!forTarget) return;
    setName(next);
    if (chosen) await check(forTarget, chosen);
  };

  const pick = (next: string) => {
    if (chosen && !confirm("Leave the imported PNG without applying it?")) return;
    setAnchorsOpen(false);
    setChosen(null);
    setResult(null);
    setGuessed(null);
    setMessage(null);
    setName(next);
  };

  const apply = async () => {
    if (!target || !chosen) return;
    setBusy(true);
    try {
      const out = await api.cgearArtCheck(target.name, chosen.base64, true);
      if (out.written && out.previous) {
        setHistory((h) => [...h, { target: target.name, title: target.title, files: out.previous!, what: `Imported ${chosen.file}` }]);
        setMessage(`Wrote ${out.files.join(" and ")}. Build (Ctrl+B) to see it in the game.`);
        setChosen(null);
        setResult(null);
        setGuessed(null);
        readCurrent();
      } else {
        setResult(out);
      }
    } catch (e) {
      setMessage((e as Error).message);
    } finally {
      setBusy(false);
    }
  };

  const restore = async (undo?: Applied) => {
    const forTarget = undo ? targets?.find((t) => t.name === undo.target) : target;
    if (!forTarget) return;
    if (!undo && !confirm(`Put ${forTarget.title}'s ${forTarget.group === "button" ? "icon" : forTarget.group === "label" ? "label" : "files"} back as the last commit has them?`)) return;
    setBusy(true);
    try {
      const out = await api.cgearArtRestore(forTarget.name, undo?.files);
      if (undo) setHistory((h) => h.slice(0, -1));
      else if (out.written && out.previous) {
        setHistory((h) => [...h, { target: forTarget.name, title: forTarget.title, files: out.previous!, what: "Restored the last commit's" }]);
      }
      setMessage(out.written ? `${undo ? "Undid" : "Restored"} ${forTarget.title}: ${out.files.join(" and ")}.`
                             : `${forTarget.title} is already as ${undo ? "it was" : "the last commit has it"}.`);
      if (forTarget.name === name) setCurrent(out);
      else setName(forTarget.name);
    } catch (e) {
      setMessage((e as Error).message);
    } finally {
      setBusy(false);
    }
  };

  const onDrop = (e: DragEvent) => {
    e.preventDefault();
    setDragging(false);
    if (anchorsOpen) return;
    const file = e.dataTransfer.files?.[0];
    if (file) choose(file);
  };

  if (error) return <div className="pal-empty pal-error">{error}</div>;
  if (!targets) return <div className="pal-empty muted">Reading the C-Gear's targets…</div>;

  // Buttons and pieces larger than the pages; a button's Home beside its four buttons at 1:1
  const scaleOf = (width: number) =>
    width <= 120 ? zoom * 2 : target?.group === "button" ? 1 : zoom;
  const previews = (check: CGearArtCheck | null) => check && (
    <div className="pal-images">
      {check.previews.map((p) => (
        <figure key={p.caption}>
          <img className="pal-canvas cgart-canvas" style={{ width: p.width * scaleOf(p.width) }} alt="" src={`data:image/png;base64,${p.png}`} />
          <figcaption className="muted">{p.caption}</figcaption>
        </figure>
      ))}
    </div>
  );
  const lines = (items: string[], className: string) => items.length > 0 && (
    <ul className={`cgart-lines ${className}`}>{items.map((line, i) => <li key={i}>{line}</li>)}</ul>
  );
  const last = history[history.length - 1];

  return (
    <div className={`pal-editor cgart${dragging ? " cgart-dragging" : ""}`}
         onDragOver={(e) => { e.preventDefault(); setDragging(true); }} onDragLeave={() => setDragging(false)} onDrop={onDrop}>
      <div className="pal-list">
        <div className="pal-list-tools">
          <p className="muted pal-hint">The C-Gear's art, as you draw it. Drop a PNG anywhere on the page: its name chooses
            what it is (C-Gear-Party.png, pocket_marks.png, TrainerID.png...).</p>
        </div>
        <div className="pal-list-items">
          {GROUPS.map(({ group, title }) => (
            <div key={group}>
              <div className="cgart-group muted">{title}</div>
              {targets.filter((t) => t.group === group).map((t) => (
                <button key={t.name} className={`pal-item art-target${t.name === name && !anchorsOpen ? " selected" : ""}`} onClick={() => pick(t.name)}>
                  {t.title}<span className="muted"> · {sizesText(t)}</span>
                </button>
              ))}
            </div>
          ))}
          <div>
            <div className="cgart-group muted">Map page</div>
            <button className={`pal-item art-target${anchorsOpen ? " selected" : ""}`}
                    onClick={() => { if (!chosen || confirm("Leave the imported PNG without applying it?")) { setChosen(null); setResult(null); setAnchorsOpen(true); } }}>
              Map anchors<span className="muted"> · map_anchors.json</span>
            </button>
          </div>
        </div>
      </div>

      {anchorsOpen && (
        <div className="pal-main">
          <header className="pal-header">
            <h2>C-Gear: Map anchors</h2>
          </header>
          <CGearMapAnchors />
        </div>
      )}

      {target && !anchorsOpen && (
        <div className="pal-main">
          <header className="pal-header">
            <h2>C-Gear: {target.title}</h2>
            <span className="spacer" />
            <label className="pal-inline">Zoom
              <select value={zoom} onChange={(e) => setZoom(Number(e.target.value))}>
                {[1, 2, 3].map((z) => <option key={z} value={z}>{z}×</option>)}
              </select>
            </label>
          </header>
          {message && <div className="pal-message">{message} <button className="link" onClick={() => setMessage(null)}>✕</button></div>}
          <div className="cgart-body">
            <p className="muted cgart-about">{target.description} Writes <code>{target.files.join(", ")}</code>; the next
              build packs it.</p>

            <section className="pal-panel cgart-section">
              <h3>Import <span className="muted">a {sizesText(target)} indexed PNG, index 0 transparent</span></h3>
              <div className="cgart-actions">
                <label className="pal-file-button primary-ish" title="Or drop a PNG on the page">
                  {chosen ? "Choose another PNG…" : "Import PNG…"}
                  <input type="file" accept=".png" onChange={(e) => { const f = e.target.files?.[0]; if (f) choose(f); e.target.value = ""; }} />
                </label>
                <button className="primary" disabled={!result?.ok || busy || !chosen || result.files.length === 0} onClick={apply}>
                  Apply to the game's files</button>
                {chosen && <button disabled={busy} onClick={() => { setChosen(null); setResult(null); setGuessed(null); }}>Discard</button>}
              </div>
              <div className="cgart-grid">
                <span className="cgart-label">File</span>
                <span>{chosen ? `${chosen.file} (${chosen.size[0]}×${chosen.size[1]})` : <span className="muted">None yet: choose or drop a PNG</span>}</span>
                <span className="cgart-label">Target</span>
                <span>
                  <select value={target.name} disabled={busy} onChange={(e) => retarget(e.target.value)}>
                    {GROUPS.map(({ group, title }) => (
                      <optgroup key={group} label={title}>
                        {targets.filter((t) => t.group === group).map((t) => <option key={t.name} value={t.name}>{t.title}</option>)}
                      </optgroup>
                    ))}
                  </select>
                  {chosen && <span className="muted hint"> {guessed === target.name ? "chosen from the file's name" : guessed ? "changed by you" : "the file's name didn't say; check it"}</span>}
                </span>
                {result && result.steps.length > 0 && <>
                  <span className="cgart-label">Steps</span>
                  {lines(result.steps, "")}
                </>}
                {result && <>
                  <span className="cgart-label">Check</span>
                  <div>
                    {busy && <p className="muted">Checking…</p>}
                    {lines(result.errors, "pal-error")}
                    {lines(result.checks, result.ok ? "cgart-ok" : "")}
                    {lines(result.notes, "cgart-warn")}
                    {result.ok && result.files.length > 0 && <p className="muted hint">It passes: Apply writes {result.files.join(" and ")}.</p>}
                  </div>
                </>}
                {!result && busy && <><span className="cgart-label">Check</span><span className="muted">Checking…</span></>}
              </div>
            </section>

            <section className="pal-panel cgart-section">
              <h3>Preview <span className="muted">as the touch screen shows it, the bezel on top</span></h3>
              <div className="cgart-grid wide">
                {result && result.previews.length > 0 && <>
                  <span className="cgart-label">With the import</span>
                  {previews(result)}
                </>}
                <span className="cgart-label">In the game's files now</span>
                <div>
                  {current ? previews(current) : <p className="muted">Reading…</p>}
                  {current && lines(current.checks, "muted")}
                </div>
              </div>
            </section>

            <section className="pal-panel cgart-section">
              <h3>History <span className="muted">this session's imports, newest last</span></h3>
              <div className="cgart-actions">
                <button disabled={busy || !last} onClick={() => last && restore(last)}
                        title="Writes back the files as they were before the last Apply or Restore">
                  {last ? `Undo: ${last.what} (${last.title})` : "Undo"}</button>
                <button disabled={busy} onClick={() => restore()}
                        title={target.group === "button" ? "Only this button's icon; the other buttons stay"
                          : target.group === "label" ? "Only this label, in every skin; the other labels and the shapes stay"
                          : "This target's files as the last commit has them"}>
                  Restore {target.title} from the last commit</button>
              </div>
              {history.length > 0
                ? lines(history.map((h) => `${h.what}: ${h.title} (${Object.keys(h.files).join(", ")})`), "muted")
                : <p className="muted hint">Nothing applied yet. Restore takes the last commit's files (a button: only its icon).</p>}
            </section>
          </div>
        </div>
      )}
    </div>
  );
}
