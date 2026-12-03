// The C-Gear page's Map anchors: where each town map place is on the user's map (res/paperwhite2/cgear/
// map_anchors.json, shared/mapAnchors.ts). The map as the touch screen shows it (the art over the land over the grid,
// from tools/paperwhite2/cgear_import.py's preview) with every anchor a dot to drag, labelled by its place; a list
// beside it to filter and choose, the chosen anchor highlighted in both and its x and y to type or nudge with the
// arrow keys. Save writes the file as the data tools do; Undo writes back what the last save or restore replaced, and
// Restore puts back the last commit's.

import { useCallback, useEffect, useMemo, useRef, useState, type KeyboardEvent, type PointerEvent } from "react";
import { api } from "../../api.ts";
import type { JsonMap } from "../../../shared/json.ts";
import { ANCHORS_PATH, MAP_HEIGHT, MAP_WIDTH, anchorsText, clampAnchor, placeName, readAnchors, type Anchor } from "../../../shared/mapAnchors.ts";

const PLACE_SCHEMA = "res/town_map/place.schema.json";
// The town map's kinds of place (place.schema.json's type), by what the Map page does with them
const KINDS: Record<number, string> = { 0: "town", 1: "route", 2: "landmark", 3: "landmark", 4: "landmark", 5: "landmark" };

interface Loaded {
  data: JsonMap;
  version: string;
  text: string;
}

interface Saved {
  text: string;
  what: string;
}

export function CGearMapAnchors() {
  const [loaded, setLoaded] = useState<Loaded | null>(null);
  const [anchors, setAnchors] = useState<Anchor[]>([]);
  const [kinds, setKinds] = useState<Record<string, string>>({});
  const [map, setMap] = useState<string | null>(null);
  const [selected, setSelected] = useState<string | null>(null);
  const [filter, setFilter] = useState("");
  const [zoom, setZoom] = useState(3);
  const [labels, setLabels] = useState(true);
  const [message, setMessage] = useState<string | null>(null);
  const [busy, setBusy] = useState(false);
  const [history, setHistory] = useState<Saved[]>([]);
  const dragging = useRef<string | null>(null);
  const board = useRef<HTMLDivElement>(null);

  const read = useCallback(async () => {
    const file = await api.file(ANCHORS_PATH);
    const { data, anchors: list } = readAnchors(file.text);
    setLoaded({ data, version: file.version, text: file.text });
    setAnchors(list);
  }, []);

  useEffect(() => {
    read().catch((e) => setMessage((e as Error).message));
    api.data(PLACE_SCHEMA, ["zone", "type"]).then((files) => {
      const out: Record<string, string> = {};
      for (const { data } of files) out[String(data.zone)] = KINDS[Number(data.type)] ?? "landmark";
      setKinds(out);
    }).catch(() => setKinds({}));
    api.cgearArtCheck("map").then((check) => setMap(check.previews[0]?.png ?? null)).catch((e) => setMessage((e as Error).message));
  }, [read]);

  const dirty = loaded !== null && anchorsText(loaded.data, anchors) !== loaded.text;
  const chosen = anchors.find((a) => a.zone === selected) ?? null;
  const shown = useMemo(() => {
    const words = filter.toLowerCase().split(/\s+/).filter(Boolean);
    return anchors.filter((a) => words.every((w) => `${placeName(a.zone)} ${a.zone} ${kinds[a.zone] ?? ""}`.toLowerCase().includes(w)));
  }, [anchors, filter, kinds]);

  const move = (zone: string, x: number, y: number) => {
    const [cx, cy] = clampAnchor(x, y);
    setAnchors((list) => list.map((a) => (a.zone === zone ? { ...a, x: cx, y: cy } : a)));
  };

  const pointAt = (e: PointerEvent) => {
    const box = board.current!.getBoundingClientRect();
    return [(e.clientX - box.left) / zoom, (e.clientY - box.top) / zoom];
  };
  const onDown = (zone: string) => (e: PointerEvent) => {
    e.preventDefault();
    e.stopPropagation();
    dragging.current = zone;
    setSelected(zone);
    board.current?.setPointerCapture(e.pointerId);
    board.current?.focus();
  };
  const onMove = (e: PointerEvent) => {
    if (!dragging.current) return;
    const [x, y] = pointAt(e);
    move(dragging.current, x, y);
  };
  const onUp = () => {
    dragging.current = null;
  };
  const onKey = (e: KeyboardEvent) => {
    if (!chosen) return;
    const step = e.shiftKey ? 8 : 1;
    const delta: Record<string, [number, number]> = { ArrowLeft: [-step, 0], ArrowRight: [step, 0], ArrowUp: [0, -step], ArrowDown: [0, step] };
    const d = delta[e.key];
    if (!d) return;
    e.preventDefault();
    move(chosen.zone, chosen.x + d[0], chosen.y + d[1]);
  };

  // Writes text over the file, keeping what it replaced for Undo
  const write = async (text: string, what: string, undo: boolean) => {
    if (!loaded) return;
    setBusy(true);
    try {
      const result = await api.save({ path: ANCHORS_PATH, text, baseVersion: loaded.version });
      if (!result.ok) {
        setMessage(result.reason === "conflict" ? "map_anchors.json changed on disk since it was read: Discard changes to read it again."
                                                : `Not saved: ${result.message}`);
        return;
      }
      if (undo) setHistory((h) => h.slice(0, -1));
      else setHistory((h) => [...h, { text: loaded.text, what }]);
      await read();
      setMessage(`${undo ? "Undid" : what}: wrote ${ANCHORS_PATH}. Build (Ctrl+B) to see it in the game.`);
    } catch (e) {
      setMessage((e as Error).message);
    } finally {
      setBusy(false);
    }
  };

  const save = () => loaded && write(anchorsText(loaded.data, anchors), "Saved the anchors", false);
  const restore = async () => {
    if (!confirm("Put map_anchors.json back as the last commit has it?")) return;
    try {
      const text = await api.fileAt("HEAD", ANCHORS_PATH);
      if (loaded && text === loaded.text) {
        setMessage("map_anchors.json is already as the last commit has it.");
        if (dirty) await read();
        return;
      }
      await write(text, "Restored the last commit's", false);
    } catch (e) {
      setMessage((e as Error).message);
    }
  };
  const last = history[history.length - 1];

  if (!loaded) return <div className="pal-empty muted">{message ?? "Reading the anchors…"}</div>;

  return (
    <div className="cgart-body cgmap">
      <p className="muted cgart-about">Where each town map place is on your map: the player marker points there, a roamer's
        icon and a visited place's fill are centred there, and a touch in the fly mode hits round it. Drag a dot, or choose
        a place and type its x and y or nudge it with the arrow keys (Shift: 8 pixels). <code>{ANCHORS_PATH}</code>; the
        next build packs it.</p>
      {message && <div className="pal-message">{message} <button className="link" onClick={() => setMessage(null)}>✕</button></div>}

      <section className="pal-panel cgart-section">
        <h3>Anchors <span className="muted">{anchors.length} places{dirty ? ", changed and not saved" : ""}</span></h3>
        <div className="cgart-actions">
          <button className="primary" disabled={!dirty || busy} onClick={save}>Save anchors</button>
          <button disabled={busy} onClick={() => read().catch((e) => setMessage((e as Error).message))}
                  title="Back to the file as it is on disk">Discard changes</button>
          <span className="spacer" />
          <label className="pal-inline">Zoom
            <select value={zoom} onChange={(e) => setZoom(Number(e.target.value))}>
              {[2, 3, 4].map((z) => <option key={z} value={z}>{z}×</option>)}
            </select>
          </label>
          <label className="pal-inline"><input type="checkbox" checked={labels} onChange={(e) => setLabels(e.target.checked)} /> Labels</label>
        </div>
        <div className="cgmap-work">
          <div className="cgmap-board" ref={board} tabIndex={0} onKeyDown={onKey} onPointerMove={onMove} onPointerUp={onUp}
               onPointerDown={() => setSelected(null)}
               style={{ width: MAP_WIDTH * zoom, height: MAP_HEIGHT * zoom }}>
            {map && <img className="cgmap-image" alt="The Map page" src={`data:image/png;base64,${map}`} draggable={false}
                         style={{ width: MAP_WIDTH * zoom, height: MAP_HEIGHT * zoom }} />}
            {anchors.map((a) => (
              <div key={a.zone} className={`cgmap-dot ${kinds[a.zone] ?? ""}${a.zone === selected ? " selected" : ""}${shown.includes(a) ? "" : " filtered"}`}
                   style={{ left: (a.x + 0.5) * zoom, top: (a.y + 0.5) * zoom }} onPointerDown={onDown(a.zone)} title={`${placeName(a.zone)} (${a.x}, ${a.y})`}>
                {(labels || a.zone === selected) && <span className="cgmap-label">{placeName(a.zone)}</span>}
              </div>
            ))}
          </div>
          <div className="cgmap-side">
            <div className="cgart-grid">
              <span className="cgart-label">Filter</span>
              <input type="search" value={filter} placeholder="Name, zone or kind" onChange={(e) => setFilter(e.target.value)} />
              <span className="cgart-label">Place</span>
              <span>{chosen ? <><b>{placeName(chosen.zone)}</b> <span className="muted">{chosen.zone} · {kinds[chosen.zone] ?? "place"}</span></>
                            : <span className="muted">Choose a dot or a name</span>}</span>
              <span className="cgart-label">x, y</span>
              <span className="cgmap-xy">
                <input type="number" min={0} max={MAP_WIDTH - 1} disabled={!chosen} value={chosen?.x ?? ""}
                       onChange={(e) => chosen && move(chosen.zone, Number(e.target.value), chosen.y)} />
                <input type="number" min={0} max={MAP_HEIGHT - 1} disabled={!chosen} value={chosen?.y ?? ""}
                       onChange={(e) => chosen && move(chosen.zone, chosen.x, Number(e.target.value))} />
              </span>
            </div>
            <div className="cgmap-list">
              {shown.map((a) => (
                <button key={a.zone} className={`pal-item${a.zone === selected ? " selected" : ""}`}
                        onClick={() => { setSelected(a.zone); board.current?.focus(); }}>
                  <span className={`cgmap-swatch ${kinds[a.zone] ?? ""}`} />{placeName(a.zone)}
                  <span className="muted"> · {a.x}, {a.y}</span>
                </button>
              ))}
            </div>
          </div>
        </div>
      </section>

      <section className="pal-panel cgart-section">
        <h3>History <span className="muted">this session's saves, newest last</span></h3>
        <div className="cgart-actions">
          <button disabled={busy || !last} onClick={() => last && write(last.text, "Undo", true)}
                  title="Writes back the file as it was before the last Save or Restore">
            {last ? `Undo: ${last.what}` : "Undo"}</button>
          <button disabled={busy} onClick={restore}>Restore the anchors from the last commit</button>
        </div>
        {history.length > 0
          ? <ul className="cgart-lines muted">{history.map((h, i) => <li key={i}>{h.what}</li>)}</ul>
          : <p className="muted hint">Nothing saved yet.</p>}
      </section>
    </div>
  );
}
