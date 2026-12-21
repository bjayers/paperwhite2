// The Blocks view's sidebar (docs/paperwhite2/design/script-blocks.md, round 2), on the right of the cards, resizable
// by its edge and folding to a thin strip. With a card chosen, its preview: a message as the game's window shows it
// (and its text to edit), its NPCs with their sprites, its flags' and variables' other uses (each a link to its
// script), a Move's steps with the movements to add, and a command's description and arguments from the command
// reference; Save as template from there. With nothing chosen, the bank: the commands (searched, grouped as the
// command search, the most used first), the movements and the templates, each clicked in (before the script's closing
// cards) or dragged to a place.

import { useEffect, useMemo, useRef, useState, type ReactNode } from "react";
import type { Names } from "../../../shared/scriptlang/translate.ts";
import { numberOf } from "../../../shared/scriptlang/values.ts";
import { MessageEditor } from "../text/TextEditor.tsx";
import type { BoxLook } from "../text/TextBox.tsx";
import { scriptId } from "../world/world.ts";
import { CATEGORY_NAMES, ICONS, defOf, movementGroups, palette, stepParts, ARROWS, pauseFrames, type Category, type PaletteItem } from "./cardLabels.ts";
import { MSG_STYLE, RUN_MOVEMENT, childLists, containersOf, findCard, newId, printStep, type Card, type Doc, type ListKind, type Step } from "./cards.ts";
import type { LangEnv } from "./lang.ts";
import { PLAYER, actorModel, genderOfModel, modelName, useNpcSprite, type MapNpc } from "./npcs.ts";
import { countOf, nextFree, useRefUses, type RefKind, type RefSummary, type RefUse } from "./refs.ts";
import { fillActor, ownSlots, refKey } from "./slots.ts";
import { chosenCards, fillTemplate, placeholders, templateText, useTemplates, type Template } from "./templates.ts";
import { CAMERA_COMMANDS, CameraPreview, MovePreview, NoZone, WARPS, WarpPreview } from "./MapPreviews.tsx";
import { cardsInOrder, type Place, type SceneEvent } from "./mapPreview.ts";
import type { ZoneScene } from "./zoneScene.ts";
import type { LabelStyle } from "./CardView.tsx";

export function Icon({ cat }: { cat: Category }) {
  return (
    <span className={`sb-ico sb-c-${cat}`} title={CATEGORY_NAMES[cat]}>
      <svg viewBox="0 0 16 16" aria-hidden="true"><path d={ICONS[cat]} /></svg>
    </span>
  );
}

/** An NPC's sprite, small (a slot's) or large (the sidebar's); a box of its size while it loads or where it has none. */
export function NpcSprite({ model, large, title }: { model: string | undefined; large?: boolean; title?: string }) {
  const url = useNpcSprite(model);
  // (large: twice its pixels, sharp)
  return <span className={`sb-sprite${large ? " large" : ""}`} title={title}>{url && <img src={url} alt="" draggable={false}
    onLoad={large ? (e) => { const i = e.currentTarget; i.style.width = `${i.naturalWidth * 2}px`; } : undefined} />}</span>;
}

export interface SideProps {
  doc: Doc;
  /** The cards chosen (the top ones of a block chosen with its cards), in page order. */
  chosen: Card[];
  env: LangEnv;
  bank: string | null;
  /** The text bank's lines and their ids. */
  lines: string[];
  npcs: MapNpc[];
  self: number | null;
  selfSpecies: number | null;
  /** How the cards are labelled: the bank's commands by their names in the language (short) or in words. */
  labels: LabelStyle;
  /** Category of a card, as its icon shows it. */
  catOf(c: Card): Category;
  summary: RefSummary | null;
  /** The flags' and variables' counts in the cards on screen. */
  local: ReadonlyMap<string, number>;
  file: string | null;
  script: number | null;
  /** A flag's or variable's name: the user's note or the constant's. */
  nameOf(kind: RefKind, n: number): string | undefined;
  noted: Record<"flags" | "vars", Record<string, string>>;
  onOpenScript?(file: string, script: number): void;
  /** Puts cards in the script (at the end, before its closing cards), and chooses the first. */
  insert(cards: Card[]): void;
  addSteps(moveId: string, steps: Step[]): void;
  startDrag(make: () => Card[], kind: ListKind, e: React.DragEvent): void;
  endDrag(): void;
  deselect(): void;
  /** About the script, at the bank's top (the Script Editor's page: its zones, its trainer, what runs it). */
  info?: ReactNode;
  /** Changes a card (the map previews' clicks and buttons). */
  edit(id: string, fn: (c: Card) => Card): void;
  /** The zone's map and NPCs, where the actors start, what moves them; the player put by the user (or not). */
  scene: ZoneScene | null;
  start: ReadonlyMap<number, Place>;
  events: SceneEvent[];
  playerSet: boolean;
  setPlayer(at: [number, number] | null): void;
}

function remembered(key: string, fallback: string): string {
  try { return localStorage.getItem(key) ?? fallback; } catch { return fallback; }
}
function remember(key: string, value: string) {
  try { localStorage.setItem(key, value); } catch { /* private window */ }
}

export function CardSide(p: SideProps) {
  const [open, setOpen] = useState(() => remembered("script-side-open", "1") === "1");
  const [width, setWidth] = useState(() => Math.min(640, Math.max(240, Number(remembered("script-side-width", "330")) || 330)));
  const resizing = useRef<{ x: number; w: number } | null>(null);
  const toggle = () => { setOpen(!open); remember("script-side-open", open ? "0" : "1"); };
  if (!open) {
    return (
      <aside className="sb-side folded" aria-label="The sidebar, folded">
        <button className="sb-side-open" onClick={toggle} title="Show the sidebar: the chosen card's preview, or the commands, movements and templates">‹</button>
        <span className="sb-side-label">{p.chosen.length ? "Preview" : "Commands · Movements · Templates"}</span>
      </aside>
    );
  }
  return (
    <aside className="sb-side" style={{ width }} aria-label={p.chosen.length ? "The chosen card's preview" : "The bank"}>
      <div className="sb-side-edge" title="Drag to resize"
           onPointerDown={(e) => { (e.target as HTMLElement).setPointerCapture(e.pointerId); resizing.current = { x: e.clientX, w: width }; }}
           onPointerMove={(e) => { const r = resizing.current; if (r) setWidth(Math.min(640, Math.max(240, r.w - (e.clientX - r.x)))); }}
           onPointerUp={() => { if (resizing.current) remember("script-side-width", String(width)); resizing.current = null; }} />
      <div className="sb-side-head">
        <strong>{p.chosen.length === 1 ? "Preview" : p.chosen.length ? `${p.chosen.length} cards chosen` : "Bank"}</strong>
        <span className="spacer" />
        {p.chosen.length > 0 && <button className="small" onClick={p.deselect} title="Esc">Deselect</button>}
        <button className="icon sb-side-fold" onClick={toggle} title="Fold the sidebar to a strip" aria-label="Fold the sidebar">›</button>
      </div>
      <div className="sb-side-body">
        {p.chosen.length === 1 ? <Preview {...p} card={p.chosen[0]} key={p.chosen[0].id} />
          : p.chosen.length ? <Several {...p} /> : <Bank {...p} />}
      </div>
    </aside>
  );
}

// ---- The preview

/** A card's name, as its sentence starts. */
function cardTitle(c: Card): string {
  const def = defOf(c);
  // (the words before its first slot, less a dangling word: "Warp to {0}" is Warp, "Camera to normal in {0}" Camera to normal)
  if (def) return def.short.split(/\s*\{\d+\}/)[0].replace(/\s*(in|at|of|to|by|from)?\s*[→×,]?\s*$/, "").trim() || def.full;
  switch (c.t) {
    case "call": return c.name === "move_camera" ? "Move camera" : c.name;
    case "msgbox": return "Message box";
    case "run": return c.jump ? "Run script (no return)" : "Run script";
    case "move": return "Move";
    case "movement": return `Movement ${c.name}`;
    case "step": return "Step";
    case "assign": return "Var";
    case "if": return "If";
    case "switch": return "Switch";
    case "menu": return "Choices";
    case "interaction": return "Interaction";
    case "leave": return "Leave";
    case "wild": return "Wild battle";
    case "trainer": return "Trainer battle";
    case "item_gift": return "Give item";
    case "pokemon_gift": return "Give Pokémon";
    case "ask": return "Ask yes or no";
    case "choice": return "Choice list";
    case "label": return `Label ${c.name}`;
    case "goto": return `Go to ${c.target}`;
    case "ifgoto": return "If … go to";
    case "comment": return "Comment";
    case "text": return "Script text";
    default: return c.t;
  }
}

/** What a card that isn't a command does, in words. */
const ABOUT: Partial<Record<Card["t"], string>> = {
  run: "Runs another script of this file: a call comes back after its end, a jump doesn't.",
  assign: "Sets a variable, or adds to it, takes from it, multiplies, divides or takes the remainder, by a number or another variable's value.",
  if: "Runs its cards when the condition holds (a flag set or clear, a variable compared), else the otherwise branch's.",
  switch: "Runs the case whose number the variable holds, else the otherwise branch.",
  menu: "A list of choices; the chosen one's value goes into the variable, for a Switch after it.",
  interaction: "A Pokémon NPC's interaction menu: Feed, Battle and the Interact list, each standard or custom (docs/paperwhite2/scripting.md).",
  leave: "Ends the interaction.",
  wild: "A wild battle as the global wild battle runs it, then what follows a win, a catch or running away; a loss blacks out.",
  trainer: "A trainer battle as the game's scripts write one: the battle, then what follows a win; a loss blacks out, or, with flags that let the player lose (1), what follows it.",
  item_gift: "Gives an item as the game's scripts do (global 2805): its fanfare and the message of the pocket it goes in, or the game's message that the bag is full; then, where it was full, the No room section.",
  pokemon_gift: "Gives a Pokémon (global 10256): to the party with the fanfare and a nickname, or to the PC where the party is full; where both are full, the game's message, then the No room section.",
  ask: "Asks yes or no: the question's message box stays up for the Yes/No window, the answer goes into the variable (0 Yes, 1 No; B is No), then Yes or No runs.",
  choice: "A list of choices: the chosen option's value goes into the variable and its section runs; B (where it cancels, 65534) or an option without cards runs the otherwise section.",
  label: "A place in the script that a Go to jumps to.",
  goto: "Goes on at the label.",
  ifgoto: "Goes on at the label when the condition holds.",
  comment: "A note in the script; the game never sees it.",
  text: "Statements in the script language as written: anything the cards don't show.",
  talk: "Pauses every actor and turns the NPC talked to towards the player (lock_all, then face_player).",
  move: "Moves an actor by its steps; Wait: moves waits for it to end.",
  movement: "A named movement, which a Move can run by its name.",
};

/** The message box look a style shows in. */
const LOOKS: Record<string, BoxLook> = { talk: "talk", npc: "talk", event: "event", info: "bubble", sign: "event", shout: "yell", checker: "event", at: "event" };

/** The Move (or named movement) a step card is in. */
function moveOfStep(doc: Doc, id: string): Extract<Card, { t: "move" | "movement" }> | null {
  const owner = containersOf(doc, id).at(-1);
  const card = owner ? findCard(doc, owner)?.card : undefined;
  return card && (card.t === "move" || card.t === "movement") ? card : null;
}

function Preview(p: SideProps & { card: Card }) {
  const { card, env } = p;
  // A step shows its Move's map and steps, itself marked
  const move = card.t === "step" ? moveOfStep(p.doc, card.id) : null;
  const names = env.names;
  const slots = useMemo(() => ownSlots(card, names), [card, names]);
  const actors = [...new Set(slots.filter((s) => s.kind === "actor" && s.text.trim()).map((s) => s.text.trim()))];
  const refs = [...new Map(slots.flatMap((s) => {
    if (s.kind !== "flag" && s.kind !== "var") return [];
    const n = numberOf(s.text, env.ctx);
    return n === undefined ? [] : [[refKey(s.kind, n), { kind: s.kind as RefKind, n }] as const];
  })).values()];
  const texts = slots.filter((s) => s.kind === "message").map((s) => s.text.trim()).filter((t) => /^\d+$/.test(t));
  const look = card.t === "msgbox" ? LOOKS[card.style] : card.t === "ask" && card.question ? LOOKS[card.question.style] : "talk";
  return (
    <div className="sb-preview">
      <div className="sb-preview-title"><Icon cat={p.catOf(card)} /><strong>{cardTitle(card)}</strong></div>
      {texts.map((t, i) => {
        const id = env.ctx.messages[Number(t)];
        return p.bank && id ? (
          <section key={`${t}:${i}`} className="sb-side-section">
            <h4>Text, line {t}</h4>
            <MessageEditor path={p.bank} id={id} look={look} />
          </section>
        ) : null;
      })}
      {actors.map((a) => <NpcInfo key={a} {...p} actor={a} />)}
      {refs.map((r) => <RefInfo key={refKey(r.kind, r.n)} {...p} kind={r.kind} n={r.n} />)}
      <MapInfo {...p} card={move ?? card} step={move ? card.id : undefined} />
      {(card.t === "move" || card.t === "movement") && <MoveInfo {...p} card={card} />}
      {move && <MoveInfo {...p} card={move} step={card.id} />}
      <Reference card={card} names={names} />
      <TemplateMaker {...p} cards={[card]} />
    </div>
  );
}

function NpcInfo(p: SideProps & { actor: string }) {
  const n = numberOf(p.actor, p.env.ctx);
  const npc = n !== undefined ? p.npcs.find((x) => x.id === n) : undefined;
  return (
    <section className="sb-side-section">
      <h4>NPC</h4>
      <div className="sb-npc">
        <NpcSprite model={actorModel(n, p.npcs)} large />
        <div>
          <div><strong>{n === PLAYER ? "The player" : n !== undefined ? `NPC ${n}` : p.actor}</strong>{n === p.self && n !== undefined && <span className="sb-chip">this NPC</span>}</div>
          <div className="muted small">{npc ? modelName(npc.model) : n === PLAYER ? "" : n === undefined ? "a variable's NPC" : p.npcs.length ? "not on this map" : "the map's NPCs aren't known here"}</div>
        </div>
      </div>
    </section>
  );
}

/** A flag's or a variable's uses: in the cards on screen (unsaved), and every other script's, event's and code's. */
function RefInfo(p: SideProps & { kind: RefKind; n: number }) {
  const { kind, n } = p;
  const uses = useRefUses(kind, n, { file: p.file, script: p.script });
  const { here } = countOf(p.summary, p.local, kind, n);
  const name = p.nameOf(kind, n);
  const label = kind === "flag" ? `Flag ${n}` : `Var 0x${n.toString(16)}`;
  const local = kind === "var" && n >= 0x8000;
  return (
    <section className="sb-side-section">
      <h4>{label}{name && <span className="muted"> · {name}</span>}</h4>
      {local && <p className="muted small">The script's own variable: it lasts while the script runs.</p>}
      <p className="small">{uses === null ? "Reading its uses…" : `${here} here${uses.length ? `, ${uses.length} elsewhere` : ", nowhere else"}`}</p>
      {uses && uses.length > 0 && (
        <ul className="sb-uses">
          {uses.slice(0, 200).map((u, i) => <UseRow key={i} use={u} open={p.onOpenScript} />)}
          {uses.length > 200 && <li className="muted small">and {uses.length - 200} more</li>}
        </ul>
      )}
    </section>
  );
}

function UseRow({ use, open }: { use: RefUse; open?(file: string, script: number): void }) {
  const file = use.file.slice(use.file.lastIndexOf("/") + 1);
  const isScript = use.file.startsWith("res/field/scripts/") && use.script > 0;
  const where = isScript ? `${file.replace(/\.s$/, "")} · script ${scriptId(use.file, use.script)}` : file;
  return (
    <li title={use.text}>
      {isScript && open ? <button className="link" onClick={() => open(use.file, use.script)}>{where}</button> : <span>{where}</span>}
      {use.line > 0 && <span className="muted">:{use.line}</span>}
      <span className={`sb-how sb-how-${use.how}`}>{use.how === "event" || use.how === "code" ? use.command : `${use.command}`}</span>
    </li>
  );
}

/** A Move's walk, a camera command's view or a warp's landing, on the map (MapPreviews.tsx). */
function MapInfo(p: SideProps & { card: Card; step?: string }) {
  const { card } = p;
  const setArgs = (args: string[]) => p.edit(card.id, (c) => ({ ...c, args } as Card));
  if (card.t === "move") {
    return (
      <section className="sb-side-section">
        <h4>On the map</h4>
        {p.scene ? <MovePreview scene={p.scene} start={p.start} events={p.events} card={card} names={p.env.names} playerSet={p.playerSet} setPlayer={p.setPlayer} step={p.step}
                                setSteps={(steps) => p.edit(card.id, (c) => ({ ...c, steps } as Card))} /> : <NoZone />}
      </section>
    );
  }
  if (card.t !== "call") return null;
  if (CAMERA_COMMANDS.has(card.name)) {
    const order = cardsInOrder(p.doc);
    const before = order.slice(0, order.findIndex((c) => c.id === card.id)).flatMap((c) => (c.t === "call" ? [c.name] : []));
    return (
      <section className="sb-side-section">
        <h4>Through the game's camera</h4>
        {p.scene ? <CameraPreview scene={p.scene} start={p.start} events={p.events} names={p.env.names} card={card} before={before} setArgs={setArgs} setPlayer={p.setPlayer} /> : <NoZone />}
      </section>
    );
  }
  if (WARPS[card.name]) {
    return (
      <section className="sb-side-section">
        <h4>Where it lands</h4>
        <WarpPreview card={card} constants={p.env.ctx.constants} setArgs={setArgs} />
      </section>
    );
  }
  return null;
}

/** A Move's steps as a list (the step chosen, if one is, marked), and the movements to add to it. */
function MoveInfo(p: SideProps & { card: Extract<Card, { t: "move" | "movement" }>; step?: string }) {
  return (
    <section className="sb-side-section">
      <h4>Steps{p.step && <span className="muted"> · of the {p.card.t === "move" ? "Move" : `movement ${p.card.name}`}</span>}</h4>
      <ol className="sb-steps">
        {p.card.steps.map((s) => <li key={s.id} className={s.id === p.step ? "sb-step-on" : undefined}>{stepWords(s)}</li>)}
        {!p.card.steps.length && <li className="muted">none yet</li>}
      </ol>
      <h4>Add a step</h4>
      <MovementList names={p.env.names} onPick={(name) => p.addSteps(p.card.id, [{ id: newId(), t: "step", name }])} onDrag={(name, e) => p.startDrag(() => [{ id: newId(), t: "step", name }], "steps", e)} onDragEnd={p.endDrag} />
    </section>
  );
}

function stepWords(s: Step): string {
  const parts = stepParts(s.name);
  const n = s.count && s.count !== "1" ? ` × ${s.count}` : "";
  if (parts) return `${parts.verb.replace(/_/g, " ")} ${ARROWS[parts.dir]}${parts.speed ? ` (${parts.speed})` : ""}${n}`;
  const f = pauseFrames(s.name);
  return f ? `pause ${f} frames${n}` : printStep(s);
}

/** The command reference's description of a card's command and its arguments. */
function Reference({ card, names }: { card: Card; names: Names }) {
  const command = card.t === "call" || card.t === "move" || card.t === "menu" || card.t === "choice" ? card.name : card.t === "msgbox" ? MSG_STYLE.get(card.style)!.command
    : card.t === "pokemon_gift" ? "pokemon_gift" : card.t === "if" && card.probe ? card.probe.name : null;
  const ref = command ? names.commands.get(names.toMacro.get(command) ?? "") : undefined;
  const global = command ? names.globals.get(command) : undefined;
  const about = ABOUT[card.t];
  if (!ref && !global && !about) return null;
  return (
    <section className="sb-side-section sb-ref">
      <h4>{ref ? <code>{ref.name}</code> : global ? <code>{global.name}</code> : "What it does"}{global && <span className="muted"> · global {global.script}</span>}</h4>
      {about && <p className="small">{about}</p>}
      {ref?.description && <p className="small">{ref.description}</p>}
      {global?.description && <p className="small">{global.description}</p>}
      {(ref?.args.length ?? 0) > 0 && (
        <dl className="sb-args">
          {ref!.args.map((a, i) => <div key={i}><dt>{a.name.replace(/_/g, " ")}</dt><dd className="muted">{a.description ?? a.kind}</dd></div>)}
        </dl>
      )}
      {global && global.inputs.length > 0 && (
        <dl className="sb-args">
          {global.inputs.map((a, i) => <div key={i}><dt>{a.name.replace(/_/g, " ")}</dt><dd className="muted">{a.description ?? a.kind ?? a.var}</dd></div>)}
          {global.result && <div><dt>result</dt><dd className="muted">{global.result}</dd></div>}
        </dl>
      )}
    </section>
  );
}

/** Several cards chosen: what they are, and Save as template. */
function Several(p: SideProps) {
  return (
    <div className="sb-preview">
      <ul className="sb-chosen">
        {p.chosen.map((c) => <li key={c.id}><Icon cat={p.catOf(c)} /> {cardTitle(c)}</li>)}
      </ul>
      <TemplateMaker {...p} cards={p.chosen} open />
    </div>
  );
}

/** Save as template: a name, and which of the cards' values fill in when it's dropped. */
/** The gender of the NPC whose script it is, where its sprite is a gendered Pokémon's (male, female; null for any
 * other): a new interaction's joining gender, and a template's $gender. */
const selfGender = (p: SideProps) => (p.self !== null ? genderOfModel(actorModel(p.self, p.npcs) ?? "") : null);

function TemplateMaker(p: SideProps & { cards: Card[]; open?: boolean }) {
  const { templates, add } = useTemplates();
  const [shown, setShown] = useState(!!p.open);
  const [name, setName] = useState("");
  const [description, setDescription] = useState("");
  const names = p.env.names;
  const found = useMemo(() => {
    const all = p.cards.flatMap((c) => collect(c, names));
    const nums = (kind: string) => [...new Set(all.filter((s) => s.kind === kind).map((s) => numberOf(s.text, p.env.ctx)).filter((n): n is number => n !== undefined))];
    return { actors: nums("actor"), species: nums("species"), texts: all.some((s) => s.kind === "message" && s.text.trim()), flags: nums("flag").filter((n) => n > 0 && n < 0x4000),
             vars: nums("var").filter((n) => n >= 0x4000 && n < 0x8000) };
  }, [p.cards, names, p.env.ctx]);
  const [texts, setTexts] = useState(true);
  const [npc, setNpc] = useState(true);
  const [species, setSpecies] = useState(true);
  const [flags, setFlags] = useState<Set<number>>(() => new Set(found.flags));
  const [vars, setVars] = useState<Set<number>>(() => new Set(found.vars));
  const [done, setDone] = useState<string | null>(null);
  if (!shown) return <div className="sb-side-actions"><button className="small" onClick={() => setShown(true)}>Save as template…</button></div>;
  const toggle = (set: Set<number>, n: number, put: (s: Set<number>) => void) => { const s = new Set(set); if (s.has(n)) s.delete(n); else s.add(n); put(s); };
  const save = () => {
    const script = templateText(p.cards, names, p.env.ctx, {
      npc: npc ? p.self : null, species: species ? p.selfSpecies : null, gender: species ? selfGender(p) : null, texts, flags, vars,
    });
    add({ name: name.trim(), ...(description.trim() ? { description: description.trim() } : {}), script });
    setDone(name.trim());
    setName("");
    setDescription("");
  };
  const clash = templates.some((t) => t.name === name.trim());
  return (
    <section className="sb-side-section sb-maker">
      <h4>Save as template</h4>
      <input placeholder="Its name" value={name} onChange={(e) => { setName(e.target.value); setDone(null); }} aria-label="The template's name" />
      <input placeholder="What it does (optional)" value={description} onChange={(e) => setDescription(e.target.value)} aria-label="What it does" />
      <div className="muted small">Filled in where it's dropped:</div>
      {p.self !== null && found.actors.includes(p.self) && <label className="sb-check"><input type="checkbox" checked={npc} onChange={() => setNpc(!npc)} /> NPC {p.self} as the NPC whose script it is</label>}
      {p.selfSpecies !== null && found.species.includes(p.selfSpecies) && <label className="sb-check"><input type="checkbox" checked={species} onChange={() => setSpecies(!species)} /> species {p.selfSpecies} as that NPC's species{selfGender(p) ? `, ${selfGender(p)} as its sprite's gender` : ""}</label>}
      {found.texts && <label className="sb-check"><input type="checkbox" checked={texts} onChange={() => setTexts(!texts)} /> the texts, to pick</label>}
      {found.flags.map((f) => <label key={`f${f}`} className="sb-check"><input type="checkbox" checked={flags.has(f)} onChange={() => toggle(flags, f, setFlags)} /> flag {f} as a new flag{p.nameOf("flag", f) ? ` (${p.nameOf("flag", f)})` : ""}</label>)}
      {found.vars.map((v) => <label key={`v${v}`} className="sb-check"><input type="checkbox" checked={vars.has(v)} onChange={() => toggle(vars, v, setVars)} /> var 0x{v.toString(16)} as a new variable</label>)}
      <div className="sb-side-actions">
        <button className="primary small" disabled={!name.trim() || clash} onClick={save} title={clash ? "A template has that name" : "Into templates.json: Save writes it, with the scripts"}>Save template</button>
        {!p.open && <button className="small" onClick={() => setShown(false)}>Cancel</button>}
        {done && <span className="muted small">Saved “{done}”: Save writes templates.json.</span>}
      </div>
    </section>
  );
}

/** A card's slots and its blocks' cards'. */
function collect(c: Card, names: Names): { kind: string; text: string }[] {
  const out: { kind: string; text: string }[] = [...ownSlots(c, names)];
  for (const l of childLists(c)) for (const x of l.cards) out.push(...collect(x, names));
  return out;
}

// ---- The bank

type Tab = "commands" | "movements" | "templates";

function Bank(p: SideProps) {
  const [tab, setTabState] = useState<Tab>(() => remembered("script-bank-tab", "commands") as Tab);
  const setTab = (t: Tab) => { setTabState(t); remember("script-bank-tab", t); };
  return (
    <div className="sb-bank">
      {p.info && <details className="sb-side-info"><summary>This script</summary>{p.info}</details>}
      <div className="view-switch sb-tabs" role="tablist">
        {(["commands", "movements", "templates"] as Tab[]).map((t) => (
          <button key={t} role="tab" aria-selected={tab === t} className={tab === t ? "active" : ""} onClick={() => setTab(t)}>{t[0].toUpperCase() + t.slice(1)}</button>
        ))}
      </div>
      <p className="muted small sb-bank-hint">Click to add at the script's end (before its closing cards), or drag to a place. Click a card to see it here.</p>
      {tab === "commands" ? <Commands {...p} /> : tab === "movements" ? <Movements {...p} /> : <Templates {...p} />}
    </div>
  );
}

function Commands(p: SideProps) {
  const [q, setQ] = useState("");
  const [otherOpen, setOtherOpen] = useState(false);
  const groups = useMemo(() => palette(p.env.names, false), [p.env.names]);
  const query = q.trim().toLowerCase();
  const shown = useMemo(() => {
    if (!query) {
      // (the rest of the commands, in their own folded group at the end: every command is there to fall back on)
      const listed = new Set(groups.filter((g) => g.title !== "Every command").flatMap((g) => g.items.map((it) => it.key)));
      return groups.map((g) => g.title !== "Every command" ? g
        : { ...g, title: "Other commands", items: g.items.filter((it) => !listed.has(it.key)).sort((a, b) => a.code.localeCompare(b.code)) });
    }
    const seen = new Set<string>();
    return groups.map((g) => ({ ...g, items: g.items.filter((it) => {
      if (seen.has(it.key) || !`${it.label} ${it.code} ${it.key} ${it.sub ?? ""}`.toLowerCase().includes(query)) return false;
      seen.add(it.key);
      return true;
    }).slice(0, 80) })).filter((g) => g.items.length);
  }, [groups, query]);
  const make = (it: PaletteItem) => () => fillActor([it.make()], p.env.names, p.self, p.selfSpecies, selfGender(p));
  return (
    <>
      <input className="sb-search sb-side-search" placeholder="Search the commands" value={q} onChange={(e) => setQ(e.target.value)} aria-label="Search the commands" />
      <div className="sb-bank-list">
        {shown.map((g) => {
          const items = (list: PaletteItem[]) => list.map((it) => (
            <button key={`${g.title}:${it.key}`} className="sb-opt sb-bank-item" draggable
                    title={p.labels === "short" ? [it.label, it.sub].filter(Boolean).join(": ") : it.sub}
                    onDragStart={(e) => p.startDrag(make(it), "cards", e)} onDragEnd={p.endDrag} onClick={() => p.insert(make(it)())}>
              <Icon cat={it.cat} />{p.labels === "short" ? <span className="sb-opt-label sb-code">{it.code}</span> : <span className="sb-opt-label">{it.label}</span>}
            </button>
          ));
          return g.title === "Other commands" ? (
            <details key={g.title} className="sb-bank-other" open={otherOpen} onToggle={(e) => setOtherOpen(e.currentTarget.open)}>
              <summary className="sb-pop-group">{g.title} ({g.items.length})</summary>
              {otherOpen && items(g.items)}
            </details>
          ) : (
            <div key={g.title}>
              <div className="sb-pop-group">{g.title}</div>
              {items(g.items)}
            </div>
          );
        })}
        {!shown.length && <p className="muted small sb-pop-note">No command matches.</p>}
      </div>
    </>
  );
}

/** Every movement, grouped as the step picker groups them; a click or a drag gives its name. */
function MovementList({ names, onPick, onDrag, onDragEnd }: { names: Names; onPick(name: string): void; onDrag(name: string, e: React.DragEvent): void; onDragEnd(): void }) {
  const [q, setQ] = useState("");
  const groups = useMemo(() => movementGroups(names), [names]);
  const query = q.trim().toLowerCase();
  const shown = query ? groups.map((g) => ({ ...g, items: g.items.filter((it) => `${it.label} ${it.value} ${it.sub ?? ""}`.toLowerCase().includes(query)) })).filter((g) => g.items.length) : groups;
  return (
    <>
      <input className="sb-search sb-side-search" placeholder="Search the movements" value={q} onChange={(e) => setQ(e.target.value)} aria-label="Search the movements" />
      <div className="sb-bank-list">
        {shown.map((g) => (
          <div key={g.title}>
            <div className="sb-pop-group">{g.title}</div>
            {g.items.map((it) => (
              <button key={it.value} className="sb-opt sb-bank-item" draggable title={it.sub} onDragStart={(e) => onDrag(it.value, e)} onDragEnd={onDragEnd} onClick={() => onPick(it.value)}>
                <span className="sb-opt-label">{it.label}</span>
              </button>
            ))}
          </div>
        ))}
      </div>
    </>
  );
}

function Movements(p: SideProps) {
  // (a click makes a Move of the NPC whose script it is, with its wait; a drag puts the step into a Move)
  const moveOf = (name: string): Card[] => [
    { id: newId(), t: "move", name: RUN_MOVEMENT, args: [p.self !== null ? String(p.self) : "", "[]"], steps: [{ id: newId(), t: "step", name }] },
    { id: newId(), t: "call", name: "wait_movement", args: [] },
  ];
  return (
    <>
      <p className="muted small sb-bank-hint">A click adds a Move{p.self !== null ? ` of NPC ${p.self}` : ""} with that step; drag a step into a Move's steps, or choose a Move to add to it.</p>
      <MovementList names={p.env.names} onPick={(name) => p.insert(moveOf(name))} onDrag={(name, e) => p.startDrag(() => [{ id: newId(), t: "step", name }], "steps", e)} onDragEnd={p.endDrag} />
    </>
  );
}

function Templates(p: SideProps) {
  const { templates, remove } = useTemplates();
  const [note, setNote] = useState<string | null>(null);
  useEffect(() => setNote(null), [templates.length]);
  const make = (t: Template) => (): Card[] => {
    const made = fillTemplate(t, {
      npc: p.self, species: p.selfSpecies, gender: selfGender(p),
      newFlag: (taken) => (p.summary ? nextFree("flag", p.summary, p.local, p.noted.flags, taken) : null),
      newVar: (taken) => (p.summary ? nextFree("var", p.summary, p.local, p.noted.vars, taken) : null),
    });
    if (made instanceof Error) { setNote(`“${t.name}” doesn't read: ${made.message}`); return []; }
    return made;
  };
  return (
    <div className="sb-bank-list">
      {note && <p className="scr-error small">{note}</p>}
      {templates.map((t, i) => {
        const holes = placeholders(t.script);
        return (
          <div key={`${t.name}:${i}`} className="sb-template" draggable onDragStart={(e) => p.startDrag(make(t), "cards", e)} onDragEnd={p.endDrag}>
            <button className="sb-template-main" onClick={() => { const cards = make(t)(); if (cards.length) p.insert(cards); }} title={t.script}>
              <strong>{t.name}</strong>
              {t.description && <span className="muted small">{t.description}</span>}
              {holes.length > 0 && <span className="sb-holes">{holes.map((h) => <span key={h} className="sb-chip">{HOLE_WORDS[h.replace(/\d+$/, "")] ?? h}{/\d$/.test(h) ? ` ${h.replace(/^\D+/, "")}` : ""}</span>)}</span>}
            </button>
            <button className="sb-del" title="Remove this template (Save writes templates.json)" onClick={() => { if (window.confirm(`Remove the template “${t.name}”?`)) remove(i); }}>×</button>
          </div>
        );
      })}
      {!templates.length && <p className="muted small">No templates yet: choose some cards (Ctrl+click for several) and Save as template.</p>}
      <p className="muted small">Choose cards (a click; Ctrl or Shift for several) to save them as a template. Templates are in res/paperwhite2/scripts/templates.json, saved with the scripts.</p>
    </div>
  );
}

const HOLE_WORDS: Record<string, string> = { npc: "this NPC", species: "its species", text: "a text", new_flag: "new flag", new_var: "new var" };

/** The cards chosen in a doc, in page order (a chosen block's cards with it, not twice). */
export const chosenIn = (doc: Doc, ids: ReadonlySet<string>) => chosenCards(doc, ids);
