// The Script Editor's Blocks view (docs/paperwhite2/design/script-blocks.md): a script as one-line cards over the script
// language's text (cards.ts), each a sentence with typed slots: texts with their preview and editing in place, flags
// and variables by number with their names, species, items and sounds from the constants, choices as dropdowns, and
// numbers with arrows that also change with a drag left or right. Blocks fold (Fold all, Unfold all); cards drag by
// their grip, into and out of blocks; / or a + between cards opens the search of the commands. A Move shows its walk on
// a small map of the zone, and Camera to its values in tiles, degrees and units (MapPreviews.tsx). The view edits the
// same draft as the Text view, so the two stay in step and saving goes through the language's own checks.

import { createContext, useCallback, useContext, useEffect, useLayoutEffect, useMemo, useRef, useState, type ReactNode } from "react";
import { INTERACTION_MENU_OPTIONS, INTERACTION_OPTIONS, INTERACTION_SECTIONS, LEAD_LEVEL, NO_DEX, NO_HINT, NO_PARTNER, POKEMON_GIFT_ARGS, WILD_FLAGS, WILD_SECTIONS, parseScript, trainerCanLose, type AssignOp,
  type Expr } from "../../../shared/scriptlang/lang.ts";
import type { Names } from "../../../shared/scriptlang/translate.ts";
import { numberOf } from "../../../shared/scriptlang/values.ts";
import { api } from "../../api.ts";
import { MessageEditor, addMessage } from "../text/TextEditor.tsx";
import { useNotes } from "../flags/notes.ts";
import {
  MSG_STYLE, MSG_STYLES, SEASONS, afterOf, allLists, argSpecs, blockIds, canDrop, childLists, conditionForm, containersOf, probeOf, probeWords, conditionOf, conditionText, countCards, dragFolds, findCard, flagIsSet,
  insertCard, isVariable, moveCard, newId, printDoc, printStep, problems, removeCard, removeCards, slotOk, textStatements, toDoc, updateCard, withAfter, withStyle,
  type ArgSpec, type Card, type ChoiceOption, type CloseCall, type ProbeCall, type ProbeWords, type Doc, type ListKind, type MsgBoxCard, type Problem, type SlotKind, type Step,
} from "./cards.ts";
import {
  AFTER, ARROWS, COMPARISONS, DIRS, INTERACT, INTERACT_ACTIONS, INTERACT_HEADER, INTERACTION_OPTION_WORDS, JOIN_ABILITY_CHOICES, JOIN_GENDER_CHOICES, OPS, POSITIONS,
  SECTION_CALL, SECTION_WORDS, SIGN_AFTER, STEP_VERBS, STYLE_WORDS, WILD_WORDS, categoryOf, defOf, movementGroups, palette, withChoice, pauseFrames, pausesOf,
  speedsOf, stepName, stepParts, tokens, withAction, type Category, type PaletteItem,
} from "./cardLabels.ts";
import type { LangEnv } from "./lang.ts";
import { CardSide, Icon, NpcSprite, chosenIn } from "./CardSide.tsx";
import { PLAYER, PLAYER_MODEL, actorModel, genderOfModel, modelName, type MapNpc } from "./npcs.ts";
import { countOf, nextFree, useRefSummary, type RefKind, type RefSummary } from "./refs.ts";
import { countDocRefs, fillActor, speciesIn } from "./slots.ts";
import { CLOSING, fitInto } from "./templates.ts";
import { CryButton, ItemIcon, SpeciesIcon, useItemIcons } from "./icons.tsx";
import { MiniMap, UnitField, startPlaces } from "./MapPreviews.tsx";
import { sceneAt, sceneEvents, type Place, type SceneEvent } from "./mapPreview.ts";
import { useZoneScene, type ZoneScene } from "./zoneScene.ts";
import { scriptId } from "../world/world.ts";
import { editKey, isTextField, newHistory, record, travel, type History } from "./undo.ts";
import "./cards.css";

export type LabelStyle = "short" | "full";

/** What the view reports to its window: how many slots are left to fill, and a way to show the first; its undo. */
export interface CardStatus {
  toFill: number;
  showFirst(): void;
  error: string | null;
  canUndo: boolean;
  canRedo: boolean;
  undo(): void;
  redo(): void;
}

// The cards of each draft as they were last shown, so the view comes back with its cards (and their folds) after the
// Text view, and a card whose slot isn't filled yet (which may not parse as text) isn't lost
const SHOWN = new Map<string, { text: string; doc: Doc }>();
const NO_NPCS: MapNpc[] = [];

// The drafts' undo (undo.ts), by draftKey
const HISTORY = new Map<string, History<Doc>>();

interface View {
  names: Names;
  env: LangEnv;
  bank: string | null;
  /** The text bank's messages by line. */
  lines: string[];
  labels: LabelStyle;
  bad: Set<string>;
  folded(id: string): boolean;
  toggleFold(id: string): void;
  edit(id: string, fn: (c: Card) => Card): void;
  remove(id: string): void;
  openPop(key: string, anchor: HTMLElement, render: () => ReactNode, wide?: boolean): void;
  closePop(): void;
  openPalette(anchor: HTMLElement, list: string, index: number, kind: ListKind): void;
  drag: DragState | null;
  startDrag(id: string, e: React.DragEvent): void;
  endDrag(): void;
  over(list: string, index: number, e: React.DragEvent): void;
  dropAt(e: React.DragEvent): void;
  holdOpen(id: string): () => void;
  drop: { list: string; index: number } | null;
  names2: NameBook;
  scripts: FileScript[];
  /** The cards chosen (a click on a card's empty part; Ctrl or Shift for several). */
  selected: ReadonlySet<string>;
  /** The cards inside a chosen block, chosen with it (Ctrl or Cmd on one lets it go). */
  chosenWith: ReadonlySet<string>;
  /** (inControl: a click in one of its slots or fields, which chooses it alone and never lets it go, Ctrl adding it) */
  select(id: string, e: { ctrlKey: boolean; metaKey: boolean; shiftKey: boolean }, inControl?: boolean): void;
  /** The map's NPCs, and the one whose script it is. */
  npcs: MapNpc[];
  self: number | null;
  /** Every flag's and variable's uses elsewhere (null until known) and in the cards on screen. */
  summary: RefSummary | null;
  local: ReadonlyMap<string, number>;
  /** The next free flag or saved variable (refs.ts's ranges), or null. */
  newRef(kind: RefKind): number | null;
  /** The zone's map and NPCs (null while it loads, or with no zone), where the actors start, and what moves them. */
  scene: ZoneScene | null;
  start: ReadonlyMap<number, Place>;
  events: SceneEvent[];
}

/** A script of the file, for Run script's picker: its number, its label and its first message. */
export interface FileScript { number: number; label: string; summary: string }

/** A card held: one of the script's (by its id), or new ones from the sidebar's bank (make, for a list of its kind). */
interface DragState { id: string; folds: Set<string>; make?: () => Card[]; kind?: ListKind }

/** The constants' names by value, for the slots' names and pickers. */
interface NameBook {
  byPrefix(prefix: string): { name: string; value: number }[];
  name(prefix: string, value: number): string | undefined;
  notes: Record<"flags" | "vars", Record<string, string>>;
}

/** Constant lists whose names start with another list's prefix, left out of it: the item icons (generated/item_icons.txt,
 * ITEM_ICON_) aren't items, and share their numbers (421 is HM02 and an icon). */
const OTHER_LISTS = ["ITEM_ICON_"];

const ViewContext = createContext<View | null>(null);
const useView = () => useContext(ViewContext)!;

// The Interact command's constants (INTERACT_ACTION_*, its emotes, marks and tiers), read once from its header, which
// the build's constants don't cover
let interactConstants: Promise<Map<string, number>> | null = null;
function loadInteractConstants(): Promise<Map<string, number>> {
  interactConstants ??= api.scan(INTERACT_HEADER, "^#define INTERACT_\\w+ ", { limit: 500 }).then((lines) => {
    const out = new Map<string, number>();
    for (const l of lines) {
      const m = /^#define (\w+) (0x[0-9a-f]+|\d+)\b/i.exec(l.text);
      if (m) out.set(m[1], m[2].startsWith("0x") ? parseInt(m[2], 16) : Number(m[2]));
    }
    return out;
  }, () => new Map());
  return interactConstants;
}
function useInteractConstants(): Map<string, number> {
  const [got, setGot] = useState<Map<string, number>>(new Map());
  useEffect(() => { loadInteractConstants().then(setGot); }, []);
  return got;
}

export function CardView({ text, onChange, env, bank, lines, labels, draftKey, onStatus, scripts = [], file = null, script = null, npcs = NO_NPCS, self = null,
  selfSpecies = null, onOpenScript, sideInfo, zone = null }: {
  /** The script in the language (the draft), and its change. */
  text: string;
  onChange(text: string): void;
  env: LangEnv;
  bank: string | null;
  lines: string[];
  labels: LabelStyle;
  /** The draft's file and script, for its cards' memory. */
  draftKey: string;
  onStatus?(status: CardStatus): void;
  /** The file's scripts, for Run script. */
  scripts?: FileScript[];
  /** The script's file and its number in it, for its flags' and variables' uses elsewhere. */
  file?: string | null;
  script?: number | null;
  /** The map's NPCs, the one whose script it is and its species (a walking Pokémon's). */
  npcs?: MapNpc[];
  self?: number | null;
  selfSpecies?: number | null;
  /** Opens another script (a flag's use). */
  onOpenScript?(file: string, script: number): void;
  /** About the script, in the sidebar's bank. */
  sideInfo?: ReactNode;
  /** The zone whose map the previews show (the one it was opened from, else the first whose file it is). */
  zone?: string | null;
}) {
  const [doc, setDoc] = useState<Doc | null>(null);
  const [error, setError] = useState<string | null>(null);
  const docRef = useRef<Doc | null>(null);
  const emitted = useRef<string | null>(null);
  const scroller = useRef<HTMLDivElement>(null);

  // The draft's undo (kept while its text is what these cards printed)
  const [, setHistoryShown] = useState(0);
  const history = useCallback((): History<Doc> => {
    let h = HISTORY.get(draftKey);
    if (!h) { h = newHistory<Doc>(text); HISTORY.set(draftKey, h); }
    return h;
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [draftKey]);
  // The draft read as cards, unless it's the text these cards printed
  useEffect(() => {
    if (HISTORY.get(draftKey)?.text !== text) HISTORY.delete(draftKey);
    if (text === emitted.current && docRef.current) return;
    const shown = SHOWN.get(draftKey);
    emitted.current = text;
    if (shown && shown.text === text) { docRef.current = shown.doc; setDoc(shown.doc); setError(null); return; }
    try {
      const next = toDoc(parseScript(text));
      docRef.current = next;
      setDoc(next);
      setError(null);
      SHOWN.set(draftKey, { text, doc: next });
    } catch (e) {
      docRef.current = null;
      setDoc(null);
      setError((e as Error).message);
    }
  }, [text, draftKey]);

  // The cards chosen, as an edit finds them (for its undo)
  const selectedRef = useRef<ReadonlySet<string>>(new Set());
  // (onChange read through a ref: the Script Editor makes a new one each render, and undo and redo, made from show,
  // go to it in onStatus; a new show each render made it render again for ever, each status holding the last)
  const onChangeRef = useRef(onChange);
  onChangeRef.current = onChange;
  /** The cards shown and put in the draft (an edit, or a step undone or done again). */
  const show = useCallback((next: Doc) => {
    docRef.current = next;
    setDoc(next);
    const printed = printDoc(next);
    emitted.current = printed;
    SHOWN.set(draftKey, { text: printed, doc: next });
    onChangeRef.current(printed);
    return printed;
  }, [draftKey]);
  /** An edit: a step to undo, or part of the last one where it comes from the same typing or drag (key). */
  const change = useCallback((next: Doc, key: string | null = null) => {
    const before = docRef.current;
    const h = history();
    if (before && before !== next && record(h, before, selectedRef.current, key)) setHistoryShown((n) => n + 1);
    h.text = show(next);
  }, [history, show]);

  // Folds, the popover, the drag
  const [folded, setFolded] = useState<Set<string>>(new Set());
  const [pop, setPop] = useState<{ key: string; anchor: HTMLElement; render: () => ReactNode; wide?: boolean } | null>(null);
  const [drag, setDrag] = useState<DragState | null>(null);
  const [drop, setDrop] = useState<{ list: string; index: number } | null>(null);
  const [opened, setOpened] = useState<Set<string>>(new Set());
  const landing = useRef<{ id: string; top: number } | null>(null);
  // The cards chosen, and the one a Shift+click runs from
  const [selected, setSelected] = useState<ReadonlySet<string>>(new Set());
  selectedRef.current = selected;
  const anchor = useRef<string | null>(null);
  useEffect(() => { setSelected(new Set()); anchor.current = null; }, [draftKey]);

  // Undo and redo: the cards back as they were, with the cards chosen then
  const step = useCallback((back: boolean) => {
    const h = history();
    const to = docRef.current && travel(h, docRef.current, selectedRef.current, back);
    if (!to) return;
    h.text = show(to.doc);
    setSelected(new Set(to.selected.filter((id) => findCard(to.doc, id))));
    anchor.current = to.selected[to.selected.length - 1] ?? null;
    setHistoryShown((n) => n + 1);
  }, [history, show]);
  const undo = useCallback(() => step(true), [step]);
  const redo = useCallback(() => step(false), [step]);

  const found = useMemo<Problem[]>(() => (doc ? problems(doc, env.names, lines.length || undefined) : []), [doc, env, lines.length]);
  const bad = useMemo(() => new Set(found.map((p) => p.id)), [found]);
  const showFirst = useCallback(() => {
    const first = found[0];
    if (!first || !docRef.current) return;
    // (its blocks unfolded, so it shows)
    const inside = new Set(containersIn(docRef.current, first.id));
    setFolded((f) => new Set([...f].filter((id) => !inside.has(id))));
    requestAnimationFrame(() => {
      const el = scroller.current?.querySelector<HTMLElement>(`[data-card="${first.id}"]`);
      if (!el) return;
      el.scrollIntoView({ block: "center" });
      el.classList.add("sb-flash");
      setTimeout(() => el.classList.remove("sb-flash"), 900);
      el.querySelector<HTMLElement>("input.sb-bad, input:placeholder-shown, button.sb-slot.sb-empty, button.sb-slot.sb-bad, textarea.invalid")?.focus();
    });
  }, [found]);
  // (a history its draft's text has left behind is let go)
  const held = HISTORY.get(draftKey);
  const h = held && held.text === text ? held : undefined;
  const canUndo = !!h?.undo.length, canRedo = !!h?.redo.length;
  useEffect(() => { onStatus?.({ toFill: found.length, showFirst, error, canUndo, canRedo, undo, redo }); }, [found, showFirst, error, onStatus, canUndo, canRedo, undo, redo]);
  // Ctrl+Z undoes, Ctrl+Y or Ctrl+Shift+Z does again; in a text box or a number field with the caret they're the
  // field's own (the browser's), and the field's typing is one step of the cards' once it's left
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (!(e.ctrlKey || e.metaKey) || e.altKey) return;
      const key = e.key.toLowerCase();
      if (key !== "z" && key !== "y") return;
      const root = scroller.current;
      if (!root?.offsetParent) return;
      const t = e.target as HTMLElement | null;
      // (not a window over the cards')
      if (t?.closest?.(".overlay, .fr-window, .scr-text-window, .code-colors")) return;
      // (the app's own undo, of the file open in its tab, isn't the cards')
      e.stopPropagation();
      if (isTextField(t)) return;
      e.preventDefault();
      if (key === "y" || e.shiftKey) redo(); else undo();
    };
    window.addEventListener("keydown", onKey, true);
    return () => window.removeEventListener("keydown", onKey, true);
  }, [undo, redo]);

  const notes = useNotes().notes;
  const interact = useInteractConstants();
  const book = useMemo<NameBook>(() => {
    const cache = new Map<string, { name: string; value: number }[]>();
    const byValue = new Map<string, Map<number, string>>();
    const byPrefix = (prefix: string) => {
      let list = cache.get(prefix);
      if (!list) {
        list = [...env.ctx.constants, ...interact].filter(([n]) => n.startsWith(prefix) && !OTHER_LISTS.some((o) => o.length > prefix.length && o.startsWith(prefix) && n.startsWith(o)))
          .map(([name, value]) => ({ name, value })).sort((a, b) => a.value - b.value);
        cache.set(prefix, list);
      }
      return list;
    };
    return {
      byPrefix,
      name(prefix, value) {
        let map = byValue.get(prefix);
        if (!map) { map = new Map(); for (const c of byPrefix(prefix)) if (!map.has(c.value)) map.set(c.value, c.name); byValue.set(prefix, map); }
        return map.get(value);
      },
      notes,
    };
  }, [env, notes, interact]);

  const edit = useCallback((id: string, fn: (c: Card) => Card) => { if (docRef.current) change(updateCard(docRef.current, id, fn), editKey(id)); }, [change]);
  const remove = useCallback((id: string) => { if (docRef.current) change(removeCard(docRef.current, id)); }, [change]);
  const openPop = useCallback((key: string, anchor: HTMLElement, render: () => ReactNode, wide?: boolean) => {
    setPop((p) => (p?.key === key ? null : { key, anchor, render, wide }));
  }, []);
  const closePop = useCallback(() => setPop(null), []);
  // The species of the NPC whose script it is, for new interactions (and the templates)
  const mySpecies = useMemo(() => selfSpecies ?? (self !== null && doc ? speciesIn(doc, self, env.ctx) : null), [selfSpecies, self, doc, env]);
  // (and its gender, where its sprite is a gendered Pokémon's: a new interaction's joining gender)
  const myGender = useMemo(() => genderOfModel(actorModel(self ?? undefined, npcs) ?? ""), [self, npcs]);
  const openPalette = useCallback((anchor: HTMLElement, list: string, index: number, kind: ListKind) => {
    openPop(`palette:${list}:${index}`, anchor, () => (
      <Palette names={env.names} steps={kind === "steps"} onPick={(item) => {
        setPop(null);
        if (docRef.current) change(insertCard(docRef.current, list, index, fillActor([item.make()], env.names, self, mySpecies, myGender)[0]));
      }} />
    ), true);
  }, [openPop, env, change, self, mySpecies, myGender]);

  // Dragging (the user's rules: cards.ts's dragFolds)
  const startDrag = useCallback((id: string, e: React.DragEvent) => {
    e.dataTransfer.effectAllowed = "move";
    e.dataTransfer.setData("text/plain", id);
    const row = (e.currentTarget as HTMLElement).closest<HTMLElement>("[data-card]");
    if (row) e.dataTransfer.setDragImage(row, 20, 12);
    setPop(null);
    // (a moment later: changing the page in dragstart itself ends the drag)
    setTimeout(() => { if (docRef.current) setDrag({ id, folds: dragFolds(docRef.current, id) }); setOpened(new Set()); }, 0);
  }, []);
  // (a new card from the bank: dropped in a list of its kind)
  const startNewDrag = useCallback((make: () => Card[], kind: ListKind, e: React.DragEvent) => {
    e.dataTransfer.effectAllowed = "copy";
    e.dataTransfer.setData("text/plain", "new");
    setPop(null);
    setTimeout(() => { setDrag({ id: "", folds: new Set(), make, kind }); setOpened(new Set()); }, 0);
  }, []);
  const endDrag = useCallback(() => { setDrag(null); setDrop(null); setOpened(new Set()); }, []);
  const over = useCallback((list: string, index: number, e: React.DragEvent) => {
    if (!drag || !docRef.current) return;
    if (drag.make ? allLists(docRef.current).find((l) => l.key === list)?.kind !== drag.kind : !canDrop(docRef.current, drag.id, list)) return;
    e.preventDefault();
    e.stopPropagation();
    e.dataTransfer.dropEffect = drag.make ? "copy" : "move";
    setDrop((d) => (d && d.list === list && d.index === index ? d : { list, index }));
  }, [drag]);
  const dropAt = useCallback((e: React.DragEvent) => {
    e.preventDefault();
    e.stopPropagation();
    if (drag?.make && drop && docRef.current) {
      const target = allLists(docRef.current).find((l) => l.key === drop.list);
      const cards = fitInto(target?.cards ?? [], drop.index, drag.make());
      let next = docRef.current;
      cards.forEach((c, i) => { next = insertCard(next, drop.list, drop.index + i, c); });
      if (cards.length) change(next);
    } else if (drag && drop && docRef.current) {
      // The card lands where it was let go: kept there once the blocks open again
      const row = scroller.current?.querySelector<HTMLElement>(`[data-card="${drag.id}"]`);
      landing.current = { id: drag.id, top: e.clientY - (row ? Math.min(row.offsetHeight / 2, 13) : 13) };
      change(moveCard(docRef.current, drag.id, drop.list, drop.index));
    }
    endDrag();
  }, [drag, drop, change, endDrag]);
  useLayoutEffect(() => {
    const l = landing.current;
    if (!l || drag) return;
    landing.current = null;
    const el = scroller.current?.querySelector<HTMLElement>(`[data-card="${l.id}"]`);
    if (el && scroller.current) scroller.current.scrollTop += el.getBoundingClientRect().top - l.top;
  });
  // A folded block held over for a moment opens
  const holdOpen = useCallback((id: string) => {
    const timer = setTimeout(() => {
      setOpened((o) => new Set(o).add(id));
      setFolded((f) => { const n = new Set(f); n.delete(id); return n; });
    }, 500);
    return () => clearTimeout(timer);
  }, []);

  const isFolded = useCallback((id: string) => (folded.has(id) || !!drag?.folds.has(id)) && !opened.has(id), [folded, drag, opened]);
  const toggleFold = useCallback((id: string) => setFolded((f) => { const n = new Set(f); if (n.has(id)) n.delete(id); else n.add(id); return n; }), []);

  // / opens the search at the script's end
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (e.key !== "/" || e.ctrlKey || e.metaKey || e.altKey) return;
      const t = e.target as HTMLElement | null;
      if (t && (/^(INPUT|TEXTAREA|SELECT)$/.test(t.tagName) || t.isContentEditable)) return;
      const root = scroller.current;
      if (!root || !root.offsetParent) return;
      const last = root.querySelector<HTMLElement>(":scope > .sb-doc > .sb-list > .sb-gap:last-child button, :scope > .sb-doc > .sb-list > .sb-empty-drop");
      if (!last || !docRef.current) return;
      e.preventDefault();
      last.scrollIntoView({ block: "nearest" });
      last.click();
    };
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, []);

  // Choosing cards: a click on a card's empty part chooses it (again, or a click outside the cards, lets it go);
  // Ctrl or Cmd adds or takes one, Shift a run of its list from the last clicked
  const select = useCallback((id: string, e: { ctrlKey: boolean; metaKey: boolean; shiftKey: boolean }, inControl = false) => {
    const d = docRef.current;
    if (!d) return;
    if (inControl && !e.shiftKey) {
      anchor.current = id;
      setSelected((s) => (s.has(id) && (s.size === 1 || e.ctrlKey || e.metaKey) ? s : e.ctrlKey || e.metaKey ? new Set(s).add(id) : new Set([id])));
      return;
    }
    if (e.shiftKey && anchor.current) {
      const from = findCard(d, anchor.current);
      const to = findCard(d, id);
      if (from && to && from.list === to.list) {
        const list = allLists(d).find((l) => l.key === to.list)!.cards;
        const [a, b] = [Math.min(from.index, to.index), Math.max(from.index, to.index)];
        setSelected(new Set(list.slice(a, b + 1).filter((c) => c.t !== "blank").map((c) => c.id)));
        return;
      }
    }
    anchor.current = id;
    if (e.ctrlKey || e.metaKey) {
      setSelected((s) => {
        const n = new Set(s);
        // A card inside a chosen block, chosen with it, leaves the choice: the block lets go, and its other cards
        // stay chosen (down to the card's own list)
        const path = containersOf(d, id);
        const at = path.findIndex((p) => n.has(p));
        if (at >= 0 && !n.has(id)) {
          const steps = [...path.slice(at), id];
          n.delete(steps[0]);
          for (let k = 0; k < steps.length - 1; k++) {
            const block = findCard(d, steps[k])?.card;
            for (const l of block ? childLists(block) : []) for (const c of l.cards) if (c.t !== "blank" && c.id !== steps[k + 1]) n.add(c.id);
          }
          return n;
        }
        if (n.has(id)) n.delete(id); else n.add(id);
        return n;
      });
      return;
    }
    setSelected((s) => (s.size === 1 && s.has(id) ? new Set() : new Set([id])));
  }, []);
  const deselect = useCallback(() => { setSelected(new Set()); anchor.current = null; }, []);
  // (a card deleted or moved out of the script: no longer chosen)
  useEffect(() => {
    if (!doc || !selected.size) return;
    const left = [...selected].filter((id) => findCard(doc, id));
    if (left.length !== selected.size) setSelected(new Set(left));
  }, [doc, selected]);
  // Esc lets the cards go (with nothing chosen, it goes on to close the window); the arrows move the choice; Delete or
  // Backspace takes the cards chosen out, one step to undo
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (pop || e.defaultPrevented || !selected.size) return;
      const t = e.target as HTMLElement | null;
      if (t && (/^(INPUT|TEXTAREA|SELECT)$/.test(t.tagName) || t.isContentEditable)) return;
      const root = scroller.current;
      if (!root?.offsetParent) return;
      if (e.key === "Escape") {
        e.preventDefault();
        e.stopPropagation();
        deselect();
      } else if ((e.key === "Delete" || e.key === "Backspace") && !e.ctrlKey && !e.metaKey && !e.altKey) {
        // (not from a window over the cards')
        if (t?.closest?.(".overlay, .fr-window, .scr-text-window, .code-colors") || !docRef.current) return;
        e.preventDefault();
        e.stopPropagation();
        change(removeCards(docRef.current, selected));
      } else if ((e.key === "ArrowUp" || e.key === "ArrowDown") && !e.ctrlKey && !e.metaKey && !e.altKey) {
        const rows = [...root.querySelectorAll<HTMLElement>(".sb-card[data-card]")];
        const at = rows.findIndex((r) => r.dataset.card === anchor.current) ;
        const next = rows[Math.max(0, Math.min(rows.length - 1, (at < 0 ? 0 : at) + (e.key === "ArrowUp" ? -1 : 1)))];
        if (!next) return;
        e.preventDefault();
        anchor.current = next.dataset.card!;
        setSelected(new Set([next.dataset.card!]));
        next.scrollIntoView({ block: "nearest" });
      }
    };
    window.addEventListener("keydown", onKey, true);
    return () => window.removeEventListener("keydown", onKey, true);
  }, [pop, selected, deselect, change]);

  // The flags' and variables' uses: the others' from the server, the script's own from its cards
  const summary = useRefSummary(file, script);
  const local = useMemo(() => (doc ? countDocRefs(doc, env.names, env.ctx) : new Map<string, number>()), [doc, env]);
  const newRef = useCallback((kind: RefKind) => (summary ? nextFree(kind, summary, local, kind === "flag" ? notes.flags : notes.vars) : null), [summary, local, notes]);

  // The map previews: the zone, where the actors start (the player where the user put it, a Shift+click on a Move's
  // map, else in front of this NPC) and the cards that move them
  const { scene } = useZoneScene(zone, env.ctx.constants);
  const [player, setPlayer] = useState<[number, number] | null>(null);
  useEffect(() => setPlayer(null), [draftKey]);
  const scriptNumber = file && script !== null ? scriptId(file, script) : null;
  const start = useMemo(() => (scene ? startPlaces(scene, self, player, scriptNumber) : new Map<number, Place>()), [scene, self, player, scriptNumber]);
  const events = useMemo(() => (doc ? sceneEvents(doc, env.ctx) : []), [doc, env]);

  /** Cards from the bank: after the cards chosen, else at the script's end before its closing cards; shown, flashing
   * (not chosen, so the bank stays for the next). */
  const insertCards = useCallback((made: Card[]) => {
    const d = docRef.current;
    if (!d || !made.length) return;
    let list = "body";
    let index = d.body.length;
    const last = [...selected].map((id) => findCard(d, id)).filter((w): w is NonNullable<typeof w> => !!w).pop();
    if (last && (allLists(d).find((l) => l.key === last.list)?.kind === "cards") === (made[0].t !== "step")) { list = last.list; index = last.index + 1; }
    else {
      while (index > 0 && ((d.body[index - 1].t === "call" && CLOSING.has((d.body[index - 1] as { name: string }).name)) || d.body[index - 1].t === "blank" || d.body[index - 1].t === "text")) index--;
    }
    // (a template's Lock and closing cards left out where the script has its own)
    const cards = fitInto(allLists(d).find((l) => l.key === list)?.cards ?? [], index, made);
    let next = d;
    cards.forEach((c, i) => { next = insertCard(next, list, index + i, c); });
    change(next);
    requestAnimationFrame(() => {
      const el = scroller.current?.querySelector<HTMLElement>(`[data-card="${cards[0].id}"]`);
      if (!el) return;
      el.scrollIntoView({ block: "nearest" });
      el.classList.add("sb-new");
      setTimeout(() => el.classList.remove("sb-new"), 900);
    });
  }, [selected, change]);
  const addSteps = useCallback((moveId: string, steps: Step[]) => {
    const d = docRef.current;
    const move = d && findCard(d, moveId);
    if (!d || !move) return;
    const list = `${moveId}/steps`;
    let next = d;
    steps.forEach((s, i) => { next = insertCard(next, list, (move.card as { steps: Step[] }).steps.length + i, s); });
    change(next);
  }, [change]);

  // (the cards inside a chosen block, chosen with it)
  const chosenWith = useMemo(() => {
    const out = new Set<string>();
    if (!doc || !selected.size) return out;
    const mark = (c: Card) => { for (const l of childLists(c)) for (const x of l.cards) { out.add(x.id); mark(x); } };
    for (const l of allLists(doc)) for (const c of l.cards) if (selected.has(c.id)) mark(c);
    return out;
  }, [doc, selected]);
  const view: View = {
    names: env.names, env, bank, lines, labels, bad, folded: isFolded, toggleFold, edit, remove, openPop, closePop, openPalette,
    drag, startDrag, endDrag, over, dropAt, holdOpen, drop, names2: book, scripts, selected, chosenWith, select, npcs, self, summary, local, newRef,
    scene, start, events,
  };
  const chosen = useMemo(() => (doc && selected.size ? chosenIn(doc, selected) : []), [doc, selected]);
  const nameOf = useCallback((kind: RefKind, n: number) => {
    if (kind === "flag") {
      const constant = book.name("EVENT_FLAG_", n);
      return book.notes.flags[String(n)] || (constant && !/^EVENT_FLAG_0x/i.test(constant) ? constant.replace(/^EVENT_FLAG_/, "") : undefined);
    }
    return book.notes.vars[`0x${n.toString(16).padStart(4, "0")}`] || book.name("EVENT_WORK_", n)?.replace(/^EVENT_WORK_/, "").replace(/^0x.*/, "") || undefined;
  }, [book]);

  if (error && !doc) {
    return (
      <div className="sb-view sb-error-view">
        <p className="scr-error">The script's text doesn't read as cards: {error}</p>
        <p className="muted">Fix it in the Text view; the cards come back once it parses.</p>
      </div>
    );
  }
  if (!doc) return <div className="sb-view"><p className="muted">Reading…</p></div>;
  return (
    <ViewContext.Provider value={view}>
      <div className="sb-shell">
      <div className={`sb-view${drag ? " sb-dragging" : ""}`} ref={scroller}
           onMouseDown={(e) => {
             // (a click outside every card lets the chosen ones go)
             const t = e.target as HTMLElement;
             if (selected.size && !t.closest("[data-card], .sb-branch, .sb-section, .sb-entry, .sb-toolbar, .sb-gap, .sb-empty-drop, .sb-inner")) deselect();
           }}>
        <div className="sb-toolbar">
          <span className="muted small"><kbd>/</kbd> or <b>+</b> between cards adds a command · drag <b>⠿</b> to move · click a slot to pick</span>
          <span className="spacer" />
          <button className="small" onClick={() => setFolded(new Set(blockIds(doc)))}>Fold all</button>
          <button className="small" onClick={() => setFolded(new Set())}>Unfold all</button>
        </div>
        <div className="sb-doc">
          <CardList list="body" kind="cards" cards={doc.body} />
          {doc.subs.map((s) => (
            <section key={s.id} className="sb-sub">
              <div className="sb-sub-head"><span className="sb-word">Routine</span> <code>{s.name}</code> <span className="muted small">a sub: its calls run it and come back at its return()</span></div>
              <CardList list={`sub:${s.id}`} kind="cards" cards={s.body} />
            </section>
          ))}
        </div>
      </div>
      <CardSide doc={doc} chosen={chosen} labels={labels} env={env} bank={bank} lines={lines} npcs={npcs} self={self} selfSpecies={mySpecies} catOf={(c) => catOf(c, env.names)}
                summary={summary} local={local} file={file} script={script} nameOf={nameOf} noted={book.notes} onOpenScript={onOpenScript}
                insert={insertCards} addSteps={addSteps} startDrag={startNewDrag} endDrag={endDrag} deselect={deselect} info={sideInfo}
                edit={edit} scene={scene} start={start} events={events} playerSet={!!player} setPlayer={setPlayer} />
      </div>
      {pop && <DocContext.Provider value={doc}><Popover anchor={pop.anchor} wide={pop.wide} onClose={closePop}>{pop.render()}</Popover></DocContext.Provider>}
    </ViewContext.Provider>
  );
}

/** The ids of the blocks a card is in. */
function containersIn(doc: Doc, id: string): string[] {
  const path: string[] = [];
  const walk = (cards: Card[]): boolean => {
    for (const c of cards) {
      if (c.id === id) return true;
      path.push(c.id);
      if (childLists(c).some((l) => walk(l.cards))) return true;
      path.pop();
    }
    return false;
  };
  return walk(doc.body) || doc.subs.some((s) => walk(s.body)) ? path : [];
}

// ---- Lists and cards

function CardList({ list, kind, cards }: { list: string; kind: ListKind; cards: Card[] }) {
  const v = useView();
  if (!cards.length) {
    return (
      <div className="sb-list">
        <button className={`sb-empty-drop${v.drop?.list === list ? " over" : ""}`} onClick={(e) => v.openPalette(e.currentTarget, list, 0, kind)}
                onDragOver={(e) => v.over(list, 0, e)} onDrop={v.dropAt}>
          {kind === "steps" ? "No steps: click to add one, or drop a step here" : "Empty: click to add a command, or drop one here"}
        </button>
      </div>
    );
  }
  return (
    <div className="sb-list">
      {cards.map((c, i) => (
        <div key={c.id} className="sb-item">
          <Gap list={list} index={i} kind={kind} />
          {v.drop?.list === list && v.drop.index === i && <div className="sb-drop-line" />}
          <CardNode card={c} list={list} index={i} />
        </div>
      ))}
      {v.drop?.list === list && v.drop.index === cards.length && <div className="sb-drop-line" />}
      <Gap list={list} index={cards.length} kind={kind} />
    </div>
  );
}

/** The + between two cards. */
function Gap({ list, index, kind }: { list: string; index: number; kind: ListKind }) {
  const v = useView();
  return (
    <div className="sb-gap">
      <button title="Add a command here" aria-label="Add a command here" onClick={(e) => v.openPalette(e.currentTarget, list, index, kind)}>+</button>
    </div>
  );
}

function catOf(c: Card, names: Names): Category {
  const def = defOf(c);
  if (def) return def.cat;
  switch (c.t) {
    case "call": return categoryOf(c.name, names);
    case "assign": return "data";
    case "if": case "switch": case "goto": case "label": case "ifgoto": case "run": return "flow";
    case "menu": case "msgbox": case "ask": case "choice": return "msg";
    case "wild": case "trainer": case "item_gift": case "pokemon_gift": return "poke";
    case "interaction": case "leave": return "interact";
    case "move": case "movement": case "step": case "talk": return "actor";
    default: return "custom";
  }
}

/** A card's row: its grip, its fold, its icon, its sentence, then its delete. */
function Row({ card, list, index, children, fold, extra, wrap }: { card: Card; list: string; index: number; children: ReactNode; fold?: boolean; extra?: ReactNode; wrap?: boolean }) {
  const v = useView();
  const folded = v.folded(card.id);
  const hold = useRef<(() => void) | null>(null);
  return (
    <div className={`sb-card${wrap ? " sb-wraps" : ""}${v.bad.has(card.id) ? " sb-has-bad" : ""}${v.drag?.id === card.id ? " sb-held" : ""}${v.selected.has(card.id) ? " sb-selected" : v.chosenWith.has(card.id) ? " sb-chosen-with" : ""}`}
         data-card={card.id} aria-selected={v.selected.has(card.id)}
         onClick={(e) => {
           const t = e.target as HTMLElement;
           // (not its grip, fold or delete; a slot, a control or a field chooses it too, and goes on working)
           if (t.closest(".sb-grip, .sb-caret, .sb-del, .sb-pop") || !e.currentTarget.contains(t)) return;
           v.select(card.id, e, !!t.closest("button, input, textarea, select, a, label"));
         }}
         onDragOver={(e) => {
           const r = e.currentTarget.getBoundingClientRect();
           v.over(list, index + (e.clientY > r.top + r.height / 2 ? 1 : 0), e);
         }}
         onDrop={v.dropAt}
         onDragEnter={() => { if (fold && folded && v.drag && !hold.current) hold.current = v.holdOpen(card.id); }}
         onDragLeave={() => { hold.current?.(); hold.current = null; }}>
      <span className="sb-grip" draggable title="Drag to move" onDragStart={(e) => { e.stopPropagation(); v.startDrag(card.id, e); }} onDragEnd={v.endDrag}>⠿</span>
      {fold ? (
        <button className="sb-caret" aria-expanded={!folded} title={folded ? "Unfold" : "Fold"} onClick={() => v.toggleFold(card.id)}>{folded ? "▸" : "▾"}</button>
      ) : <span className="sb-caret-space" />}
      <Icon cat={catOf(card, v.names)} />
      <span className={`sb-sentence${wrap ? " sb-wrap" : ""}`}>{children}</span>
      {extra}
      <button className="sb-del" title="Delete" aria-label="Delete" onClick={() => v.remove(card.id)}>×</button>
    </div>
  );
}

const Verb = ({ children }: { children: ReactNode }) => <span className="sb-verb">{children}</span>;
const Word = ({ children }: { children: ReactNode }) => <span className="sb-word">{children}</span>;
const L = (v: View, short: string, full: string) => (v.labels === "short" ? short : full);

function CardNode({ card, list, index }: { card: Card; list: string; index: number }) {
  const v = useView();
  switch (card.t) {
    case "blank":
      return <div className="sb-blank" data-card={card.id}><button className="sb-del" title="Remove the blank line" onClick={() => v.remove(card.id)}>×</button></div>;
    case "call": case "talk":
      return <Row card={card} list={list} index={index} wrap={card.t === "call" && (card.name === "move_camera" || card.args.length > 3 || (!defOf(card) && card.args.length > 2))}><CallSentence card={card} /></Row>;
    case "msgbox":
      return <Row card={card} list={list} index={index}><MsgBoxSentence card={card} /></Row>;
    case "run":
      return <Row card={card} list={list} index={index}><RunSentence card={card} /></Row>;
    case "wild": return <WildBlock card={card} list={list} index={index} />;
    case "trainer": return <TrainerBlock card={card} list={list} index={index} />;
    case "item_gift": case "pokemon_gift": return <GiftBlock card={card} list={list} index={index} />;
    case "ask": return <AskBlock card={card} list={list} index={index} />;
    case "choice": return <ChoiceBlock card={card} list={list} index={index} />;
    case "assign":
      return <Row card={card} list={list} index={index}><AssignSentence card={card} /></Row>;
    case "leave":
      return <Row card={card} list={list} index={index}><Verb>{L(v, "Leave", "Leave the interaction")}</Verb></Row>;
    case "label":
      return (
        <Row card={card} list={list} index={index}>
          <Verb>Label</Verb>
          <TextInput value={card.name} mono placeholder="name" bad={!/^[A-Za-z_]\w*$/.test(card.name)} onChange={(name) => v.edit(card.id, (c) => ({ ...c, name }))} />
        </Row>
      );
    case "goto":
      return (
        <Row card={card} list={list} index={index}>
          <Verb>{L(v, "Go to", "Go on at label")}</Verb>
          <TextInput value={card.target} mono placeholder="label" bad={!/^[A-Za-z_]\w*$/.test(card.target)} onChange={(target) => v.edit(card.id, (c) => ({ ...c, target }))} />
        </Row>
      );
    case "ifgoto":
      return (
        <Row card={card} list={list} index={index}>
          <Verb>If</Verb>
          <Condition cond={card.cond} onChange={(cond) => v.edit(card.id, (c) => ({ ...c, cond }))} />
          <Word>go to</Word>
          <TextInput value={card.target} mono placeholder="label" bad={!/^[A-Za-z_]\w*$/.test(card.target)} onChange={(target) => v.edit(card.id, (c) => ({ ...c, target }))} />
        </Row>
      );
    case "comment":
      return (
        <Row card={card} list={list} index={index}>
          <input className="sb-comment" value={card.text} spellCheck aria-label="Comment"
                 onChange={(e) => { const text = e.target.value.startsWith("//") ? e.target.value : `// ${e.target.value}`; v.edit(card.id, (c) => ({ ...c, text })); }} />
        </Row>
      );
    case "step":
      return <Row card={card} list={list} index={index}><StepSentence card={card} /></Row>;
    case "text": return <TextBlock card={card} list={list} index={index} />;
    case "if": return <IfBlock card={card} list={list} index={index} />;
    case "switch": return <SwitchBlock card={card} list={list} index={index} />;
    case "menu": return <MenuBlock card={card} list={list} index={index} />;
    case "move": case "movement": return <MoveBlock card={card} list={list} index={index} />;
    case "interaction": return <InteractionBlock card={card} list={list} index={index} />;
  }
}

/** A block's branch under its head: its words, and its cards (or what's folded). */
function Branch({ head, list, kind = "cards", cards, cat }: { head?: ReactNode; list: string; kind?: ListKind; cards: Card[]; cat: Category }) {
  return (
    <div className={`sb-inner sb-rail-${cat}`}>
      {head && <div className="sb-branch">{head}</div>}
      <CardList list={list} kind={kind} cards={cards} />
    </div>
  );
}

const Folded = ({ text }: { text: string }) => <div className="sb-inner sb-folded">{text}</div>;
const plural = (n: number, one: string, many = `${one}s`) => `${n} ${n === 1 ? one : many}`;

// ---- Commands

/** A call's sentence: a common command's words with its slots, or its name and a slot for each argument. */
function CallSentence({ card }: { card: Extract<Card, { t: "call" | "talk" }> }) {
  const v = useView();
  const def = defOf(card);
  if (card.t === "talk") return <Verb>{L(v, def!.short, def!.full)}</Verb>;
  const name = card.name;
  if (name === "move_camera" && card.args.length === 7) return <CameraSentence card={card} />;
  // (the card's own kinds over the command reference's: a parameter by its name, an Interact action's values)
  const isAction = name === INTERACT && !!def;
  // (an action's NPC, where it isn't a variable, is an NPC's slot with its sprite)
  const npcAction = isAction && /NPC \{1\}/.test(def!.short) && !isVariable(card.args[1] ?? "");
  const specs = argSpecs(name, v.names)?.map((s, n) => (npcAction && n === 1 ? { ...s, kind: "actor" as SlotKind } : def?.slots?.[n] ? { ...s, kind: def.slots[n] } : s)) ?? null;
  const setArg = (n: number, value: string) => v.edit(card.id, (c) => {
    const args = [...(c as { args: string[] }).args];
    // (arguments left out before it take their usual values)
    for (let i = args.length; i < n; i++) args[i] = specs?.[i]?.default ?? def?.quiet?.[i] ?? "";
    args[n] = value;
    return { ...c, args } as Card;
  });
  const count = Math.max(card.args.length, specs?.filter((s) => !s.optional).length ?? 0);
  const slot = (n: number) => (
    <Slot key={`s${n}`} spec={specs?.[n] ?? { name: `argument ${n + 1}`, kind: "value" }} value={card.args[n]} onChange={(value) => setArg(n, value)} />
  );
  if (!def) {
    // (its name kept with its first argument where the card wraps)
    return (
      <>
        <span className="sb-keep"><Verb>{name}</Verb>{count > 0 && slot(0)}</span>
        {Array.from({ length: count }, (_, n) => n > 0 && slot(n))}
      </>
    );
  }
  const parts = tokens(L(v, def.short, def.full));
  const shown = new Set(parts.flatMap((t) => ("slot" in t ? [t.slot] : [])));
  const out: ReactNode[] = [];
  let verb = true;
  // An Interact action's words before its first slot are its action's dropdown
  const lead = isAction ? parts.findIndex((t) => !("word" in t)) : -1;
  if (isAction) {
    const words = parts.slice(0, lead < 0 ? parts.length : lead).map((t) => (t as { word: string }).word).join(" ");
    out.push(<Choice key="action" value={words} verb chosen={card.args[0].trim()} search
                     options={Object.entries(INTERACT_ACTIONS).map(([a, d]) => ({ value: a, label: L(v, d.short, d.full).replace(/\s*\{\d+\}/g, " …").replace(/\s+/g, " "), sub: a.replace(/^INTERACT_ACTION_/, "") }))}
                     onPick={(a) => v.edit(card.id, (c) => ({ ...c, args: withAction((c as typeof card).args, a) }))} />);
    verb = false;
  }
  parts.forEach((t, i) => {
    if (isAction && i < (lead < 0 ? parts.length : lead)) return;
    if ("word" in t) { out.push(verb ? <Verb key={i}>{t.word}</Verb> : <Word key={i}>{t.word}</Word>); return; }
    verb = false;
    if ("slot" in t) out.push(slot(t.slot));
  });
  // The arguments the sentence doesn't show: the quiet ones where they aren't their usual value, and any others
  for (let n = isAction ? 1 : 0; n < count; n++) {
    if (shown.has(n)) continue;
    const quiet = def.quiet?.[n];
    if (quiet !== undefined && (card.args[n] === undefined || card.args[n].trim() === quiet)) continue;
    out.push(<Word key={`w${n}`}>{specs?.[n]?.name.replace(/_/g, " ") ?? `argument ${n + 1}`}</Word>, slot(n));
  }
  // A cry's ▶ (the editor can't play the game's sequences: its music and sound effects have none)
  if (name === "cry") {
    const n = numberOf(card.args[0] ?? "", v.env.ctx);
    out.push(<CryButton key="play" constant={n !== undefined ? v.names2.name("SPECIES_", n) : undefined} />);
  }
  return <>{out}</>;
}

/** move_camera in words: its target's tile and height, its pitch and yaw in degrees, its distance in units and its
 * time in frames (cameraUnits.ts), each written back in the game's units. */
function CameraSentence({ card }: { card: Extract<Card, { t: "call" }> }) {
  const v = useView();
  const set = (n: number) => (value: string) => v.edit(card.id, (c) => {
    const args = [...(c as typeof card).args];
    args[n] = value;
    return { ...c, args } as Card;
  });
  return (
    <>
      <Verb>{L(v, "Camera to", "Move the camera to look at")}</Verb>
      <Word>tile</Word><UnitField field="x" value={card.args[3]} onChange={set(3)} />
      <Word>,</Word><UnitField field="z" value={card.args[5]} onChange={set(5)} />
      <Word>height</Word><UnitField field="y" value={card.args[4]} onChange={set(4)} step={0.5} />
      <Word>pitch</Word><UnitField field="pitch" value={card.args[0]} onChange={set(0)} />
      <Word>yaw</Word><UnitField field="yaw" value={card.args[1]} onChange={set(1)} />
      <Word>{L(v, "dist.", "from")}</Word><UnitField field="distance" value={card.args[2]} onChange={set(2)} />
      <Word>in</Word><UnitField field="frames" value={card.args[6]} onChange={set(6)} />
    </>
  );
}

/** A Var card: the variable, its operation, and a number or another variable. */
function AssignSentence({ card }: { card: Extract<Card, { t: "assign" }> }) {
  const v = useView();
  const op = OPS.find((o) => o.value === card.op)!;
  return (
    <>
      <Verb>{L(v, "Var", "Set variable")}</Verb>
      <VarField value={card.target} onChange={(target) => v.edit(card.id, (c) => ({ ...c, target }))} />
      <Choice value={op.label} chosen={card.op} options={OPS.map((o) => ({ value: o.value, label: o.label }))}
              onPick={(value) => v.edit(card.id, (c) => ({ ...c, op: value as AssignOp }))} mono />
      <ValueField value={card.value} onChange={(value) => v.edit(card.id, (c) => ({ ...c, value }))} />
    </>
  );
}

/** A Message box card: its style, its own slots (an NPC, a place), its text, and what follows it; the window's position
 * and frame show where they aren't the usual, and its ⋯ sets them. */
function MsgBoxSentence({ card }: { card: Extract<Card, { t: "msgbox" }> }) {
  const v = useView();
  const style = MSG_STYLE.get(card.style)!;
  const after = afterOf(card);
  const afters = style.waits ? SIGN_AFTER : AFTER;
  const chosen = afters.find((a) => a.value === after) ?? afters[0];
  const styleWords = STYLE_WORDS[card.style];
  const quietShown = boxQuiet(card).filter((q) => q.shown);
  const text = <BoxSlot key="line" card={card} n={style.line} />;
  const own = (
    <>
      {style.npc !== undefined && <BoxSlot card={card} n={style.npc} />}
      {style.x !== undefined && <><Word>x</Word><BoxSlot card={card} n={style.x} /><Word>y</Word><BoxSlot card={card} n={style.y!} /></>}
      {style.window !== undefined && <><Word>{L(v, "window", "as window")}</Word><BoxSlot card={card} n={style.window} /></>}
    </>
  );
  const stylePick = (
    <Choice value={L(v, styleWords.short, styleWords.full)} chosen={card.style}
            options={MSG_STYLES.map((s) => ({ value: s.key, label: L(v, STYLE_WORDS[s.key].short, STYLE_WORDS[s.key].full) }))}
            onPick={(key) => v.edit(card.id, (c) => (key === (c as typeof card).style ? c : withStyle(c as typeof card, key)))} />
  );
  const afterPick = (
    <Choice value={L(v, chosen.short, chosen.full)} chosen={after} options={afters.map((a) => ({ value: a.value, label: L(v, a.short, a.full) }))}
            onPick={(value) => v.edit(card.id, (c) => withAfter(c as typeof card, value as never))} />
  );
  const extras = quietShown.map((q) => <span key={q.n} className="sb-keep"><Word>{q.word}</Word><BoxSlot card={card} n={q.n} /></span>);
  const more = <PickButton label="⋯" quiet title="The window's position and frame" render={() => <MsgBoxOptions id={card.id} />} />;
  return v.labels === "short"
    ? <><Verb>Message</Verb>{stylePick}{own}{text}{extras}{afterPick}{more}</>
    : <><Verb>Show</Verb>{text}{stylePick}{own}{extras}<Word>then</Word>{afterPick}{more}</>;
}

/** A message box's arguments that show only where they aren't their usual value: the message file, the position, the
 * frame. */
function boxQuiet(card: Extract<Card, { t: "msgbox" }>): { n: number; word: string; shown: boolean }[] {
  const style = MSG_STYLE.get(card.style)!;
  const out: { n: number; word: string; shown: boolean }[] = [];
  const add = (n: number | undefined, word: string) => {
    if (n === undefined || (n === style.window)) return;
    out.push({ n, word, shown: card.args[n] !== undefined && card.args[n].trim() !== style.blank[n] });
  };
  if (style.line === 1) add(0, "file");
  add(style.position, "at");
  add(style.frame, "frame");
  return out;
}

/** One argument of a message box, by its place in its style's command (its position as a dropdown). */
function BoxSlot({ card, n, edit }: { card: Extract<Card, { t: "msgbox" }>; n: number; edit?(fn: (box: MsgBoxCard) => MsgBoxCard): void }) {
  const v = useView();
  const style = MSG_STYLE.get(card.style)!;
  const specs = argSpecs(style.command, v.names);
  const spec: ArgSpec = n === style.position ? { name: "position", kind: { choices: POSITIONS } } : n === style.npc ? { name: "NPC", kind: "actor" }
    : specs?.[n] ?? { name: `argument ${n + 1}`, kind: "value" };
  // (a box of its own, or one inside another card: an Ask's question)
  const change = edit ?? ((fn: (box: MsgBoxCard) => MsgBoxCard) => v.edit(card.id, (c) => fn(c as MsgBoxCard)));
  return <Slot spec={spec} value={card.args[n]} onChange={(value) => change((c) => {
    const box = c as typeof card;
    const args = [...box.args];
    for (let i = args.length; i < n; i++) args[i] = style.blank[i] ?? "";
    args[n] = value;
    // (a box at a place's close names its window)
    const close = box.close && n === style.window && box.close.name === style.close ? { ...box.close, args: [value] } : box.close;
    return { ...box, args, ...(close ? { close } : {}) };
  })} />;
}

/** A message box's ⋯: its window's position and frame (and message file), whatever their values. */
function MsgBoxOptions({ id }: { id: string }) {
  const card = useDocCard(id);
  if (!card || card.t !== "msgbox") return null;
  const quiet = boxQuiet(card);
  return (
    <div className="sb-pop-body">
      {!quiet.length && <p className="muted small sb-pop-note">This style has no position or frame.</p>}
      {quiet.map((q) => (
        <div key={q.n} className="sb-pop-field"><span className="sb-word">{q.word === "at" ? "position" : q.word}</span><BoxSlot card={card} n={q.n} /></div>
      ))}
    </div>
  );
}

/** A Run script card: the file's script, called (coming back after it) or jumped to. */
function RunSentence({ card }: { card: Extract<Card, { t: "run" }> }) {
  const v = useView();
  const script = v.scripts.find((s) => s.label === card.label);
  const number = script?.number ?? /^Script_(\d+)$/.exec(card.label)?.[1];
  return (
    <>
      <Verb>{L(v, "Run script", "Run the file's script")}</Verb>
      <PickButton label={card.label ? <><span className="sb-q">{number ?? card.label}</span> {script?.summary ? preview(script.summary) : ""}</> : "script"}
                  empty={!card.label} text wide title={card.label || "Pick a script of this file"}
                  render={() => (
                    <ListPicker search groups={[{ title: "This file's scripts", items: v.scripts.map((s) => ({
                      value: s.label, label: s.summary ? preview(s.summary) : "(no message)", lead: <span className="sb-q">{s.number}</span>,
                    })) }]} chosen={card.label} onPick={(label) => v.edit(card.id, (c) => ({ ...c, label }))} />
                  )} />
      <Choice value={card.jump ? L(v, "no return", "and don't come back (a jump)") : L(v, "then come back", "and come back after it (a call)")}
              chosen={card.jump ? "jump" : "call"} options={[{ value: "call", label: "come back after it (a call)" }, { value: "jump", label: "don't come back (a jump)" }]}
              onPick={(w) => v.edit(card.id, (c) => ({ ...c, jump: w === "jump" }))} />
    </>
  );
}

// ---- Blocks

function WildBlock({ card, list, index }: { card: Extract<Card, { t: "wild" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  const lead = card.level === LEAD_LEVEL;
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold>
        <Verb>{L(v, "Wild battle", "A wild battle with")}</Verb>
        <Slot spec={{ name: "species", kind: "species" }} value={card.species} onChange={(species) => v.edit(card.id, (c) => ({ ...c, species }))} />
        <Word>{L(v, "Lv", "at level")}</Word>
        <Choice value={lead ? L(v, "4/5 lead's", "four fifths of the lead's") : L(v, "set", "a set level")} quiet chosen={lead ? "lead" : "set"}
                options={[{ value: "lead", label: "four fifths of the lead's level (as the global wild battle)" }, { value: "set", label: "a level or a variable" }]}
                onPick={(w) => v.edit(card.id, (c) => ({ ...c, level: w === "lead" ? LEAD_LEVEL : lead ? "5" : (c as typeof card).level }))} />
        {!lead && <ValueField value={card.level} onChange={(level) => v.edit(card.id, (c) => ({ ...c, level }))} title="The level, or a variable holding it" />}
        {card.flags.trim() !== WILD_FLAGS && <><Word>flags</Word><ValueField value={card.flags} onChange={(flags) => v.edit(card.id, (c) => ({ ...c, flags }))} /></>}
        <span className="muted small">{L(v, "loss: blackout", "a loss blacks out")}</span>
        <PickButton label="⋯" quiet title="The battle's flags" render={() => <WildOptions id={card.id} />} />
      </Row>
      {folded ? <Folded text={`Won, Caught, Ran away: ${plural(countCards([card]) - 1, "card")} folded`} /> : (
        <div className="sb-inner sb-rail-poke">
          {WILD_SECTIONS.map((s) => (
            <div key={s} className="sb-section">
              <div className="sb-section-label" title={WILD_WORDS[s].empty}>{WILD_WORDS[s].label}</div>
              <div className="sb-section-body">
                <CardList list={`${card.id}/${s}`} kind="cards" cards={card[s]} />
              </div>
            </div>
          ))}
        </div>
      )}
    </div>
  );
}

/** A wild battle's ⋯: its flags, whatever their value. */
function WildOptions({ id }: { id: string }) {
  const v = useView();
  const card = useDocCard(id);
  if (!card || card.t !== "wild") return null;
  return (
    <div className="sb-pop-body">
      <div className="sb-pop-field"><span className="sb-word">flags</span>
        <ValueField value={card.flags} onChange={(flags) => v.edit(id, (c) => ({ ...c, flags }))} title="The battle's flags" /></div>
      <p className="muted small sb-pop-note">CallWildBattle's flags: 1 as the game's own battles and the global wild battle have them.</p>
    </div>
  );
}

/** A block's labelled section: its words on the left, its cards (or a word for none) on the right. */
function Section({ label, title, list, cards, extra }: { label: ReactNode; title?: string; list: string; cards: Card[]; extra?: ReactNode }) {
  return (
    <div className="sb-section">
      <div className="sb-section-label" title={title}>{label}{extra}</div>
      <div className="sb-section-body"><CardList list={list} kind="cards" cards={cards} /></div>
    </div>
  );
}

/** A trainer battle: the trainer, what follows a win, and a loss's blackout, or what follows it where the flags let the
 * player lose; the second trainer and the flags in its ⋯. */
function TrainerBlock({ card, list, index }: { card: Extract<Card, { t: "trainer" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  const canLose = trainerCanLose(card.flags);
  const setLose = (lose: boolean) => v.edit(card.id, (c) => {
    const t = c as typeof card;
    const n = numberOf(t.flags, v.env.ctx) ?? 0;
    if (!lose && t.lost.length && !window.confirm("A loss will black out: remove the Lost section's cards?")) return c;
    return { ...t, flags: String(lose ? n | 1 : n & ~1), ...(lose ? {} : { lost: [] }) };
  });
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold>
        <Verb>{L(v, "Trainer battle", "A battle with trainer")}</Verb>
        <Slot spec={{ name: "trainer", kind: { prefix: "TRAINER_" } }} value={card.trainer} onChange={(trainer) => v.edit(card.id, (c) => ({ ...c, trainer }))} />
        {card.partner.trim() !== NO_PARTNER && <><Word>{L(v, "and", "and trainer")}</Word>
          <Slot spec={{ name: "second trainer", kind: { prefix: "TRAINER_" } }} value={card.partner} onChange={(partner) => v.edit(card.id, (c) => ({ ...c, partner }))} /></>}
        <Choice value={canLose ? L(v, "loss: go on", "the player may lose and go on") : L(v, "loss: blackout", "a loss blacks out")} quiet chosen={canLose ? "lose" : "blackout"}
                options={[{ value: "blackout", label: "a loss blacks out (the game's battles)" }, { value: "lose", label: "the player may lose and go on (as the rival's first battle)" }]}
                onPick={(w) => setLose(w === "lose")} />
        <PickButton label="⋯" quiet title="The second trainer and the battle's flags" render={() => <TrainerOptions id={card.id} />} />
      </Row>
      {folded ? <Folded text={`${canLose ? "Won, Lost" : "Won"}: ${plural(countCards([card]) - 1, "card")} folded`} /> : (
        <div className="sb-inner sb-rail-poke">
          <Section label="Won" title="The battle's scene ends, then these" list={`${card.id}/won`} cards={card.won} />
          {canLose ? <Section label="Lost" title="The battle's scene ends, then these (heal the party here, as the game does)" list={`${card.id}/lost`} cards={card.lost} />
            : <div className="sb-section"><div className="sb-section-label">Lost</div><div className="sb-section-body muted small sb-section-note">blacks out: the script ends</div></div>}
        </div>
      )}
    </div>
  );
}

/** A trainer battle's ⋯: a second trainer (a double battle's other, 0 for none) and the flags, whatever their value. */
function TrainerOptions({ id }: { id: string }) {
  const v = useView();
  const card = useDocCard(id);
  if (!card || card.t !== "trainer") return null;
  return (
    <div className="sb-pop-body">
      <div className="sb-pop-field"><span className="sb-word">second trainer</span>
        <Slot spec={{ name: "second trainer", kind: { prefix: "TRAINER_" } }} value={card.partner} onChange={(partner) => v.edit(id, (c) => ({ ...c, partner }))} /></div>
      <div className="sb-pop-field"><span className="sb-word">flags</span>
        <ValueField value={card.flags} onChange={(flags) => v.edit(id, (c) => ({ ...c, flags }))} title="The battle's flags" /></div>
      <p className="muted small sb-pop-note">CallTrainerBattle's second trainer is 0 for none (a double battle's trainer fights as both). Its flags: 1 lets the
        player lose and go on, 4 raises the foe's levels as Funfest's; 0 as the game's battles.</p>
    </div>
  );
}

/** An item or a Pokémon given as the game gives them, with what follows where there's no room (optional). */
function GiftBlock({ card, list, index }: { card: Extract<Card, { t: "item_gift" | "pokemon_gift" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  const item = card.t === "item_gift";
  const setArg = (n: number, value: string) => v.edit(card.id, (c) => ({ ...c, args: (c as Extract<Card, { t: "pokemon_gift" }>).args.map((a, i) => (i === n ? value : a)) }));
  const shiny = card.t === "pokemon_gift" ? SHINY.find(([s]) => s === card.args[3].trim()) : undefined;
  const noRoomWords = item ? "the bag is full" : "the party and the PC are full";
  const adds = !card.noRoom && (
    <span className="sb-adds"><button className="link small" onClick={() => v.edit(card.id, (c) => ({ ...c, noRoom: [] }) as Card)}>+ if {noRoomWords}</button></span>
  );
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold={!!card.noRoom} extra={adds}>
        {card.t === "item_gift" ? (
          <>
            <Verb>{L(v, "Give item", "Give the player")}</Verb>
            <Slot spec={{ name: "item", kind: "item" }} value={card.item} onChange={(it) => v.edit(card.id, (c) => ({ ...c, item: it }))} />
            <Word>×</Word><ValueField value={card.count} onChange={(count) => v.edit(card.id, (c) => ({ ...c, count }))} title="How many" />
            <span className="muted small">{L(v, "fanfare", "with its fanfare and message")}</span>
          </>
        ) : (
          <>
            <Verb>{L(v, "Give Pokémon", "Give the player")}</Verb>
            <Slot spec={{ name: "species", kind: "species" }} value={card.args[0]} onChange={(s) => setArg(0, s)} />
            <Word>{L(v, "Lv", "at level")}</Word><ValueField value={card.args[1]} onChange={(s) => setArg(1, s)} title="Its level" />
            <Choice value={shiny ? L(v, shiny[1], shiny[2]) : `shiny ${card.args[3]}`} quiet chosen={card.args[3].trim()}
                    options={SHINY.map(([value, , label]) => ({ value, label }))} onPick={(s) => setArg(3, s)} />
            {GIFT_QUIET.filter((n) => card.args[n].trim() !== POKEMON_GIFT_ARGS[n].usual).map((n) => (
              <span key={n} className="sb-keep"><Word>{POKEMON_GIFT_ARGS[n].name}</Word><GiftSlot card={card} n={n} /></span>
            ))}
            <PickButton label="⋯" quiet title="Its form, item, ball, ability and gender" render={() => <GiftOptions id={card.id} />} />
          </>
        )}
      </Row>
      {card.noRoom && (folded ? <Folded text={`${plural(countCards(card.noRoom), "card")} folded`} /> : (
        <Branch list={`${card.id}/noRoom`} cards={card.noRoom} cat="poke" head={(
          <>
            <span className="sb-verb" title="After the game's own message that there's no room">{L(v, item ? "If the bag is full" : "If there's no room", `If ${noRoomWords}`)}</span>
            <button className="sb-del" title="Remove the no-room section (its cards too)" onClick={() => {
              if (card.noRoom!.length && !window.confirm("Remove the no-room section and its cards?")) return;
              v.edit(card.id, (c) => { const { noRoom: _drop, ...rest } = c as typeof card; void _drop; return rest as Card; });
            }}>×</button>
          </>
        )} />
      ))}
    </div>
  );
}

/** A Pokémon gift's shiny choices: the value, its short words and its full. */
const SHINY: [string, string, string][] = [["0", "not shiny", "never shiny (as the game's gifts)"], ["1", "shiny", "always shiny"], ["2", "maybe shiny", "shiny by chance"]];
/** A Pokémon gift's arguments shown on its card where they aren't the usual (its form, item, ball, ability, gender). */
const GIFT_QUIET = [2, 4, 5, 6, 7];
const GIFT_CHOICES: Record<number, [string, string][]> = {
  6: [["0", "first"], ["1", "second"], ["2", "either"], ["3", "hidden"]],
  7: [["0", "male"], ["1", "female"], ["2", "by its ratio"]],
};

/** One of a Pokémon gift's arguments by its place. */
function GiftSlot({ card, n }: { card: Extract<Card, { t: "pokemon_gift" }>; n: number }) {
  const v = useView();
  const set = (value: string) => v.edit(card.id, (c) => ({ ...c, args: (c as typeof card).args.map((a, i) => (i === n ? value : a)) }));
  const spec: ArgSpec = n === 4 || n === 5 ? { name: POKEMON_GIFT_ARGS[n].name, kind: "item" } : GIFT_CHOICES[n] ? { name: POKEMON_GIFT_ARGS[n].name, kind: { choices: GIFT_CHOICES[n] } }
    : { name: POKEMON_GIFT_ARGS[n].name, kind: "value" };
  return <Slot spec={spec} value={card.args[n]} onChange={set} />;
}

/** A Pokémon gift's ⋯: its form, item, ball, ability and gender, whatever their values. */
function GiftOptions({ id }: { id: string }) {
  const card = useDocCard(id);
  if (!card || card.t !== "pokemon_gift") return null;
  return (
    <div className="sb-pop-body">
      {GIFT_QUIET.map((n) => <div key={n} className="sb-pop-field"><span className="sb-word">{POKEMON_GIFT_ARGS[n].name}</span><GiftSlot card={card} n={n} /></div>)}
      <p className="muted small sb-pop-note">PokePartyAddEx's (global 10256): form 0 the usual, item 0 none, ball 4 a Poké Ball. To the party with the fanfare and a
        nickname, or to the PC where the party is full.</p>
    </div>
  );
}

/** Ask yes or no: the question (a message box left up for the answer), the answer's variable, then Yes and No (B). */
function AskBlock({ card, list, index }: { card: Extract<Card, { t: "ask" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  const q = card.question;
  const style = q ? MSG_STYLE.get(q.style)! : undefined;
  const editQuestion = (fn: (b: MsgBoxCard) => MsgBoxCard) => v.edit(card.id, (c) => {
    const a = c as typeof card;
    return a.question ? { ...a, question: fn(a.question) } : a;
  });
  const setStyle = (key: string) => v.edit(card.id, (c) => {
    const a = c as typeof card;
    if (!a.question || a.question.style === key) return a;
    const box = withAfter(withStyle(a.question, key), "none");
    const { short: _s, ...question } = box;
    void _s;
    // (a close after the answer that was the old style's own becomes the new one's)
    const own = a.close && a.close.name === MSG_STYLE.get(a.question.style)!.close;
    const to = MSG_STYLE.get(key)!;
    return { ...a, question, ...(own ? { close: { name: to.close, args: to.window !== undefined ? [question.args[to.window] ?? ""] : [] } } : {}) };
  });
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold>
        <Verb>{L(v, "Ask", "Ask yes or no")}</Verb>
        {q && style ? (
          <>
            <BoxSlot card={q} n={style.line} edit={editQuestion} />
            <Choice value={L(v, STYLE_WORDS[q.style].short, STYLE_WORDS[q.style].full)} chosen={q.style}
                    options={MSG_STYLES.map((s) => ({ value: s.key, label: L(v, STYLE_WORDS[s.key].short, STYLE_WORDS[s.key].full) }))} onPick={setStyle} />
            {style.npc !== undefined && <BoxSlot card={q} n={style.npc} edit={editQuestion} />}
          </>
        ) : <span className="muted small">{L(v, "(no question)", "(after what's shown before)")}</span>}
        <Word>{L(v, "→", "the answer into")}</Word>
        <VarField value={card.var} wrap onChange={(x) => v.edit(card.id, (c) => ({ ...c, var: x }))} title="The answer: 0 Yes, 1 No (or B)" />
        <PickButton label="⋯" quiet title="The question and its close" render={() => <AskOptions id={card.id} />} />
      </Row>
      {folded ? <Folded text={`Yes, No: ${plural(countCards([card]) - 1, "card")} folded`} /> : (
        <>
          <Branch list={`${card.id}/yes`} cards={card.yes} cat="msg" head={<span className="sb-verb">{L(v, "Yes", "If the answer is Yes")}</span>} />
          <Branch list={`${card.id}/no`} cards={card.no} cat="msg" head={<span className="sb-verb" title="No, or B">{L(v, "No or B", "If it's No (or B)")}</span>} />
        </>
      )}
    </div>
  );
}

/** An Ask's ⋯: a question or none, and whether the question closes once answered. */
function AskOptions({ id }: { id: string }) {
  const v = useView();
  const card = useDocCard(id);
  if (!card || card.t !== "ask") return null;
  const style = card.question ? MSG_STYLE.get(card.question.style)! : MSG_STYLE.get("talk")!;
  const closeOf = (): CloseCall => ({ name: style.close, args: style.window !== undefined ? [card.question?.args[style.window] ?? ""] : [] });
  return (
    <div className="sb-pop-body">
      <label className="sb-check"><input type="checkbox" checked={!!card.question} onChange={(e) => v.edit(id, (c) => {
        const a = c as typeof card;
        if (e.target.checked) return { ...a, question: newQuestion() };
        const { question: _q, ...rest } = a;
        void _q;
        return rest as Card;
      })} /> a question first (its message box, left up for the answer)</label>
      <label className="sb-check"><input type="checkbox" checked={!!card.close} onChange={(e) => v.edit(id, (c) => {
        const a = c as typeof card;
        if (e.target.checked) return { ...a, close: closeOf() };
        const { close: _c, ...rest } = a;
        void _c;
        return rest as Card;
      })} /> close it once answered{card.close ? ` (${card.close.name})` : ""}</label>
      <p className="muted small sb-pop-note">YesNoWin puts 0 for Yes and 1 for No; B answers No.</p>
    </div>
  );
}

/** A new Ask's question: the talk window of the NPC talked to, its command alone (left up for the answer). */
export const newQuestion = (): MsgBoxCard => ({ id: newId(), t: "msgbox", style: "talk", args: [...MSG_STYLE.get("talk")!.blank] });

/** A choice list: the menu's place and variable, then each option's text and value with its cards, and what B (or no
 * option's case) does. */
function ChoiceBlock({ card, list, index }: { card: Extract<Card, { t: "choice" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  const specs = argSpecs(card.name, v.names);
  const setArg = (n: number, value: string) => v.edit(card.id, (c) => ({ ...c, args: (c as typeof card).args.map((a, i) => (i === n ? value : a)) }));
  const slot = (n: number) => <Slot spec={specs?.[n] ?? { name: `argument ${n + 1}`, kind: "value" }} value={card.args[n]} onChange={(value) => setArg(n, value)} />;
  const setOption = (oid: string, fn: (o: ChoiceOption) => ChoiceOption) => v.edit(card.id, (c) => ({ ...c, options: (c as typeof card).options.map((o) => (o.id === oid ? fn(o) : o)) }) as Card);
  const canCancel = card.args[3]?.trim() !== "0";
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold extra={(
        <span className="sb-adds">
          <button className="link small" onClick={() => v.edit(card.id, (c) => {
            const options = (c as typeof card).options;
            const next = String(Math.max(-1, ...options.map((o) => Number(o.value)).filter(Number.isFinite)) + 1);
            return { ...c, options: [...options, { id: newId(), line: "", hint: NO_HINT, value: next, body: [] }] } as Card;
          })}>+ option</button>
          {!card.else && <button className="link small" onClick={() => v.edit(card.id, (c) => ({ ...c, else: [] }))}>+ otherwise</button>}
        </span>
      )}>
        <Verb>{L(v, "Choice list", "A choice list")}</Verb>
        <Word>{L(v, "→", "its choice into")}</Word>{slot(4)}
        <PickButton label="⋯" quiet title="Where the list goes, the first chosen and B" render={() => <ChoiceOptions id={card.id} />} />
      </Row>
      {folded ? <Folded text={`${plural(card.options.length, "option")}, ${plural(countCards([card]) - 1, "card")} folded`} /> : (
        <>
          {card.options.map((o, i) => (
            <Branch key={o.id} list={`${card.id}/option:${o.id}`} cards={o.body} cat="msg" head={(
              <>
                <span className="sb-verb">{L(v, `Option ${i + 1}`, `Option ${i + 1},`)}</span>
                <MessageSlot value={o.line} onChange={(line) => setOption(o.id, (x) => ({ ...x, line }))} title="The option's text" />
                <span className="sb-keep"><Word>=</Word>
                  <NumberInput value={o.value} bad={!o.value.trim()} title="Its value, into the variable" onChange={(value) => setOption(o.id, (x) => ({ ...x, value }))} /></span>
                {o.noCase && !o.body.length && <span className="muted small" title="It has no case of its own in the script: it does what the last section does">as otherwise</span>}
                <button className="sb-del" title="Remove this option (its cards too)" onClick={() => {
                  if (o.body.length && !window.confirm("Remove this option and its cards?")) return;
                  v.edit(card.id, (c) => ({ ...c, options: (c as typeof card).options.filter((x) => x.id !== o.id) }) as Card);
                }}>×</button>
              </>
            )} />
          ))}
          {card.else && <Branch list={`${card.id}/else`} cards={card.else} cat="msg" head={(
            <span className="sb-verb" title="What B does (its value 65534, where it cancels), and any value without cards of its own">
              {canCancel ? L(v, "B, or else", "On B, or any other") : L(v, "Otherwise", "Any other")}</span>
          )} />}
        </>
      )}
    </div>
  );
}

/** A choice list's ⋯: where it goes, the first option chosen, whether B cancels it, each option's hint. */
function ChoiceOptions({ id }: { id: string }) {
  const v = useView();
  const card = useDocCard(id);
  if (!card || card.t !== "choice") return null;
  const specs = argSpecs(card.name, v.names);
  const setArg = (n: number, value: string) => v.edit(id, (c) => ({ ...c, args: (c as typeof card).args.map((a, i) => (i === n ? value : a)) }));
  const field = (n: number, word: string) => (
    <div className="sb-pop-field"><span className="sb-word">{word}</span>
      <Slot spec={specs?.[n] ?? { name: word, kind: "value" }} value={card.args[n]} onChange={(value) => setArg(n, value)} /></div>
  );
  return (
    <div className="sb-pop-body">
      {field(0, "x")}{field(1, "y")}{field(2, "first chosen")}{field(3, "B cancels (1)")}
      <div className="sb-pop-group">Hints</div>
      {card.options.map((o, i) => (
        <div key={o.id} className="sb-pop-field"><span className="sb-word">option {i + 1}</span>
          <MessageSlot value={o.hint} onChange={(hint) => v.edit(id, (c) => ({ ...c, options: (c as typeof card).options.map((x) => (x.id === o.id ? { ...x, hint } : x)) }) as Card)} title="Its hint (65535 for none)" /></div>
      ))}
      <p className="muted small sb-pop-note">B gives 65534 where it cancels: the B, or else section runs.</p>
    </div>
  );
}

function IfBlock({ card, list, index }: { card: Extract<Card, { t: "if" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  // The else-ifs: an else that is one If alone shows as a branch of this block
  const chain: Extract<Card, { t: "if" }>[] = [card];
  for (let n = card; n.else?.length === 1 && n.else[0].t === "if"; n = n.else[0] as Extract<Card, { t: "if" }>) chain.push(n.else[0] as Extract<Card, { t: "if" }>);
  const last = chain[chain.length - 1];
  const total = countCards([card]) - 1;
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold extra={!last.else && (
        // (shown while the pointer is over its head)
        <span className="sb-adds">
          <button className="link small" onClick={() => v.edit(last.id, (x) => ({ ...x, else: [{ id: newId(), t: "if", cond: emptyFlagTest(), then: [] }] }) as Card)}>+ else if</button>
          <button className="link small" onClick={() => v.edit(last.id, (x) => ({ ...x, else: [] }) as Card)}>+ otherwise</button>
        </span>
      )}>
        <Verb>If</Verb><Condition cond={card.cond} onChange={(cond) => v.edit(card.id, (c) => ({ ...c, cond }))} probe={card.probe}
                                  onProbe={(probe, cond) => v.edit(card.id, (c) => {
                                    const { probe: _p, ...rest } = c as typeof card;
                                    void _p;
                                    return { ...rest, cond, ...(probe ? { probe } : {}) };
                                  })} />
      </Row>
      {folded ? <Folded text={`${plural(total, "card")} folded`} /> : (
        <>
          <Branch list={`${card.id}/then`} cards={card.then} cat="flow" />
          {chain.slice(1).map((c, i) => (
            <Branch key={c.id} list={`${c.id}/then`} cards={c.then} cat="flow" head={(
              <>
                <span className="sb-verb">Else if</span>
                <Condition cond={c.cond} onChange={(cond) => v.edit(c.id, (x) => ({ ...x, cond }))} />
                <button className="sb-del" title="Remove this branch (its cards too)" onClick={() => {
                  if (c.then.length && !window.confirm("Remove this branch and its cards?")) return;
                  v.edit(chain[i].id, (x) => ({ ...(x as Extract<Card, { t: "if" }>), else: c.else }) as Card);
                }}>×</button>
              </>
            )} />
          ))}
          {last.else && (
            <Branch list={`${last.id}/else`} cards={last.else} cat="flow" head={(
              <>
                <span className="sb-verb">{L(v, "Else", "Otherwise")}</span>
                <button className="sb-del" title="Remove the otherwise branch (its cards too)" onClick={() => {
                  if (last.else!.length && !window.confirm("Remove the otherwise branch and its cards?")) return;
                  v.edit(last.id, (x) => { const { else: _drop, ...rest } = x as Extract<Card, { t: "if" }>; void _drop; return rest as Card; });
                }}>×</button>
              </>
            )} />
          )}
        </>
      )}
    </div>
  );
}

const emptyFlagTest = (): Expr => ({ k: "cmp", op: "==", l: { k: "flag", arg: "" }, r: { k: "const", text: "1" } });

function SwitchBlock({ card, list, index }: { card: Extract<Card, { t: "switch" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold extra={(
        <span className="sb-adds">
          <button className="link small" onClick={() => v.edit(card.id, (c) => {
            const cases = (c as typeof card).cases;
            const next = String(Math.max(-1, ...cases.map((x) => Number(x.value)).filter(Number.isFinite)) + 1);
            return { ...c, cases: [...cases, { id: newId(), value: next, body: [] }] };
          })}>+ case</button>
          {!card.else && <button className="link small" onClick={() => v.edit(card.id, (c) => ({ ...c, else: [] }))}>+ otherwise</button>}
        </span>
      )}>
        <Verb>{L(v, "Switch", "Depending on")}</Verb>
        {card.on.k === "var" ? <VarField value={card.on.text} onChange={(text) => v.edit(card.id, (c) => ({ ...c, on: { k: "var", text } }))} />
          : <ExprText cond={card.on} onChange={(on) => v.edit(card.id, (c) => ({ ...c, on }))} />}
      </Row>
      {folded ? <Folded text={`${plural(card.cases.length, "case")}, ${plural(countCards([card]) - 1, "card")} folded`} /> : (
        <>
          {card.cases.map((k) => (
            <Branch key={k.id} list={`${card.id}/case:${k.id}`} cards={k.body} cat="flow" head={(
              <>
                <span className="sb-verb">Case</span>
                <NumberInput value={k.value} bad={!k.value.trim()} onChange={(value) => v.edit(card.id, (c) => ({ ...c, cases: (c as typeof card).cases.map((x) => (x.id === k.id ? { ...x, value } : x)) }))} />
                <button className="sb-del" title="Remove this case (its cards too)" onClick={() => {
                  if (k.body.length && !window.confirm("Remove this case and its cards?")) return;
                  v.edit(card.id, (c) => ({ ...c, cases: (c as typeof card).cases.filter((x) => x.id !== k.id) }));
                }}>×</button>
              </>
            )} />
          ))}
          {card.else && <Branch list={`${card.id}/else`} cards={card.else} cat="flow" head={<span className="sb-verb">{L(v, "Else", "Otherwise")}</span>} />}
        </>
      )}
    </div>
  );
}

function MenuBlock({ card, list, index }: { card: Extract<Card, { t: "menu" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  const specs = argSpecs(card.name, v.names);
  const setArg = (n: number, value: string) => v.edit(card.id, (c) => ({ ...c, args: (c as typeof card).args.map((a, i) => (i === n ? value : a)) }));
  const slot = (n: number) => <Slot spec={specs?.[n] ?? { name: `argument ${n + 1}`, kind: "value" }} value={card.args[n]} onChange={(value) => setArg(n, value)} />;
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold>
        <Verb>{L(v, "Choices", "A choice list")}</Verb>
        <Word>{L(v, "→", "its choice into")}</Word>{slot(4)}
        <Word>{L(v, "at", "at")}</Word>{slot(0)}{slot(1)}
        <Word>{L(v, "first", "first chosen")}</Word>{slot(2)}
        <Word>{L(v, "B", "B cancels")}</Word>{slot(3)}
      </Row>
      {folded ? <Folded text={`${plural(countCards(card.body), "card")} folded`} /> : <Branch list={`${card.id}/body`} cards={card.body} cat="msg" />}
    </div>
  );
}

function TextBlock({ card, list, index }: { card: Extract<Card, { t: "text" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  const parsed = textStatements(card.text);
  const lines = card.text.split("\n").length;
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold>
        <Verb>Script text</Verb>
        <span className="muted small">{folded ? plural(lines, "line") : "kept as written; the Text view's language"}</span>
      </Row>
      {!folded && (
        <div className="sb-inner sb-rail-custom">
          <textarea className={`sb-script-text${parsed instanceof Error ? " invalid" : ""}`} spellCheck={false} value={card.text} rows={Math.max(2, lines)}
                    aria-label="Script text" onChange={(e) => v.edit(card.id, (c) => ({ ...c, text: e.target.value }))} />
          {parsed instanceof Error && <div className="scr-error small">{parsed.message}</div>}
        </div>
      )}
    </div>
  );
}

function MoveBlock({ card, list, index }: { card: Extract<Card, { t: "move" | "movement" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  const summary = card.steps.map((s) => stepSummary(s)).join(" ");
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold>
        {card.t === "move" ? (
          <>
            <Verb>{L(v, "Move", "Move actor")}</Verb>
            <Slot spec={{ name: "actor", kind: "actor" }} value={card.args[0]} onChange={(actor) => v.edit(card.id, (c) => ({ ...c, args: [actor, ...(c as typeof card & { args: string[] }).args.slice(1)] }))} />
            {folded && <span className="muted small sb-steps-sum">{summary}</span>}
            <MoveThumb id={card.id} />
          </>
        ) : (
          <>
            <Verb>{L(v, "Movement", "A named movement,")}</Verb>
            <TextInput value={card.name} mono bad={!/^[A-Za-z_]\w*$/.test(card.name)} onChange={(name) => v.edit(card.id, (c) => ({ ...c, name }))} />
            {folded && <span className="muted small sb-steps-sum">{summary}</span>}
          </>
        )}
      </Row>
      {!folded && <Branch list={`${card.id}/steps`} kind="steps" cards={card.steps} cat="actor" />}
    </div>
  );
}

/** A Move's walk on a small map of the zone, in its header; a click chooses the Move (the sidebar shows it bigger). */
function MoveThumb({ id }: { id: string }) {
  const v = useView();
  const at = useMemo(() => (v.scene ? sceneAt(v.start, v.events, id, v.names, true) : null), [v.scene, v.start, v.events, id, v.names]);
  if (!v.scene || !at || at.actor === undefined || !v.start.has(at.actor)) return null;
  return (
    <span className="sb-thumb">
      <MiniMap map={v.scene.map} places={at.places} hidden={at.hidden} walk={at.walk} actor={at.actor} width={64} height={22}
               title="Where it walks: choose the Move to see it bigger" onClick={(e) => { e.stopPropagation(); v.select(id, { ctrlKey: false, metaKey: false, shiftKey: false }); }} />
    </span>
  );
}

const stepSummary = (s: Step) => {
  const p = stepParts(s.name);
  const n = s.count && s.count !== "1" ? `×${s.count}` : "";
  if (p) return `${p.verb === "face" ? "face " : p.verb.startsWith("jump") ? "jump " : ""}${ARROWS[p.dir]}${n}`;
  const f = pauseFrames(s.name);
  return f ? `pause ${f}f${n}` : printStep(s);
};

/** A step card: Walk ↑ × 3, Face ↑, Jump ↑, Pause 8f, or any action by its name, × its count. */
function StepSentence({ card }: { card: Step }) {
  const v = useView();
  const p = stepParts(card.name);
  const frames = pauseFrames(card.name);
  const setName = (name: string) => v.edit(card.id, (c) => ({ ...c, name }));
  const count = (
    <>
      <Word>×</Word>
      <NumberInput value={card.count ?? "1"} min={1} onChange={(n) => v.edit(card.id, (c) => {
        const { count: _old, ...rest } = c as Step;
        void _old;
        return (n.trim() === "1" ? rest : { ...rest, count: n }) as Card;
      })} />
    </>
  );
  if (p) {
    const verb = STEP_VERBS.find((s) => s.verb === p.verb)!;
    const speeds = speedsOf(p.verb, p.dir, v.names);
    const pick = (next: Partial<typeof p>) => {
      const parts = { ...p, ...next };
      // (a speed this kind or way doesn't come in falls back to the plain one)
      if (!v.names.movements.has(stepName(parts))) parts.speed = "";
      setName(stepName(parts));
    };
    return (
      <>
        <Choice value={verb.label} verb chosen={card.name} search options={[]} onPick={setName}
                groups={[{ title: `${ARROWS[p.dir]} ${p.dir}`, items: STEP_VERBS.flatMap((s) => {
                  const name = stepName({ verb: s.verb, dir: p.dir, speed: "" });
                  return v.names.movements.has(name) ? [{ value: name, label: s.label, sub: name }] : [];
                }) }, ...movementGroups(v.names)]} />
        <Choice value={`${ARROWS[p.dir]} ${L(v, "", p.dir)}`.trim()} chosen={p.dir} options={DIRS.map((d) => ({ value: d, label: `${ARROWS[d]} ${d}` }))} onPick={(dir) => pick({ dir })} />
        {speeds.length > 1 && (
          <Choice value={p.speed || L(v, "normal", "normal speed")} chosen={p.speed}
                  options={speeds.map((s) => ({ value: s, label: s ? speedWords(s) : "normal" }))} onPick={(speed) => pick({ speed })} />
        )}
        {p.verb !== "face" && count}
      </>
    );
  }
  if (frames) {
    return (
      <>
        <Verb>Pause</Verb>
        <Choice value={`${frames} frames`} chosen={frames} options={pausesOf(v.names).map((f) => ({ value: f, label: `${f} frames` }))}
                onPick={(f) => setName(`wait_${f}f`)} />
        {count}
      </>
    );
  }
  return (
    <>
      <Verb>Step</Verb>
      <PickButton label={card.name || "step"} empty={!card.name} mono title={v.names.movements.get(card.name)?.description}
                  render={() => <ListPicker search groups={movementGroups(v.names)} chosen={card.name} onPick={setName} />} />
      {count}
    </>
  );
}

const speedWords = (s: string) => (/^\d+f$/.test(s) ? `${s.slice(0, -1)} frames a tile` : /^\d+$/.test(s) ? `${s} tiles` : s.replace(/_/g, " "));

function InteractionBlock({ card, list, index }: { card: Extract<Card, { t: "interaction" }>; list: string; index: number }) {
  const v = useView();
  const folded = v.folded(card.id);
  // (the menu's options in its button; the joining and the Pokédex's have their own row)
  const options = card.options.filter((o) => !INTERACTION_OPTIONS.includes(o) || INTERACTION_MENU_OPTIONS.includes(o))
    .map((o) => INTERACTION_OPTION_WORDS[o] ?? o).join(", ") || L(v, "standard menu", "the menu as standard");
  const chosenOf = (group: [string, string][]) => group.find(([o]) => o && card.options.includes(o))?.[0] ?? "";
  const choose = (group: [string, string][]) => (chosen: string) => v.edit(card.id, (c) => ({ ...c, options: withChoice((c as typeof card).options, group, chosen) }) as Card);
  return (
    <div className="sb-block">
      <Row card={card} list={list} index={index} fold>
        <Verb>{L(v, "Interaction", "Pokémon interaction with")}</Verb>
        <Word>NPC</Word>
        <Slot spec={{ name: "actor", kind: "actor" }} value={card.actor} onChange={(actor) => v.edit(card.id, (c) => ({ ...c, actor }))} />
        <Slot spec={{ name: "species", kind: "species" }} value={card.species} onChange={(species) => v.edit(card.id, (c) => ({ ...c, species }))} />
        <PickButton label={options} title="The menu's options"
                    render={() => <InteractionOptions id={card.id} />} />
      </Row>
      {folded ? <Folded text={`${plural(card.entries.length, "entry", "entries")}, Feed, Battle, B: ${plural(countCards([card]) - 1, "card")} folded`} /> : (
        <div className="sb-inner sb-rail-interact">
          <div className="sb-section">
            <div className="sb-section-label">Pokémon</div>
            <div className="sb-section-body">
              <div className="sb-entry-head">
                <Word>{L(v, "Joins with ability", "When it joins (pet), its ability")}</Word>
                <Slot spec={{ name: "ability", kind: { choices: JOIN_ABILITY_CHOICES } }} value={chosenOf(JOIN_ABILITY_CHOICES)} onChange={choose(JOIN_ABILITY_CHOICES)} />
                <Word>gender</Word>
                <Slot spec={{ name: "gender", kind: { choices: JOIN_GENDER_CHOICES } }} value={chosenOf(JOIN_GENDER_CHOICES)} onChange={choose(JOIN_GENDER_CHOICES)} />
              </div>
              <label className="sb-check"><input type="checkbox" checked={!card.options.includes(NO_DEX)}
                     onChange={() => v.edit(card.id, (c) => { const was = (c as typeof card).options; return { ...c, options: was.includes(NO_DEX) ? was.filter((o) => o !== NO_DEX) : [...was, NO_DEX] } as Card; })} /> Mark seen in the Pokédex</label>
            </div>
          </div>
          <div className="sb-section">
            <div className="sb-section-label">Interact list</div>
            <div className="sb-section-body">
              {card.entries.map((e) => (
                <div key={e.id} className="sb-entry">
                  <div className="sb-entry-head">
                    <Word>Entry</Word>
                    <Slot spec={{ name: "line", kind: "message" }} value={e.line}
                          onChange={(line) => v.edit(card.id, (c) => ({ ...c, entries: (c as typeof card).entries.map((x) => (x.id === e.id ? { ...x, line } : x)) }))} />
                    <label className="sb-check" title="Unticked, the entry is chosen once for each meeting (until you leave the area), then greyed">
                      <input type="checkbox" checked={!!e.repeat}
                             onChange={() => v.edit(card.id, (c) => ({ ...c, entries: (c as typeof card).entries.map((x) => {
                               if (x.id !== e.id) return x;
                               const { repeat: _, ...rest } = x;
                               return e.repeat ? rest : { ...x, repeat: true };
                             }) }))} /> again and again</label>
                    <span className="spacer" />
                    <button className="sb-del" title="Remove this entry (its cards too)" onClick={() => {
                      if (e.body.length && !window.confirm("Remove this entry and its cards?")) return;
                      v.edit(card.id, (c) => ({ ...c, entries: (c as typeof card).entries.filter((x) => x.id !== e.id) }));
                    }}>×</button>
                  </div>
                  <CardList list={`${card.id}/entry:${e.id}`} kind="cards" cards={e.body} />
                </div>
              ))}
              <button className="small" onClick={() => v.edit(card.id, (c) => ({ ...c, entries: [...(c as typeof card).entries, { id: newId(), line: "", body: [] }] }))}>+ Entry</button>
            </div>
          </div>
          {INTERACTION_SECTIONS.map((s) => {
            const body = card[s];
            const words = SECTION_WORDS[s];
            return (
              <div key={s} className="sb-section">
                <div className="sb-section-label">{words.label}</div>
                <div className="sb-section-body">
                  {body ? (
                    <>
                      <div className="sb-standard"><span className="sb-tag sb-custom">Custom</span>
                        <button className="small" onClick={() => {
                          if (body.length && !(body.length === 1 && body[0].t === "call" && body[0].name === SECTION_CALL[s]) && !window.confirm(`Use the standard ${words.label}? This section's cards go.`)) return;
                          v.edit(card.id, (c) => { const next = { ...c } as typeof card; delete next[s]; return next; });
                        }}>Use standard</button></div>
                      <CardList list={`${card.id}/${s}`} kind="cards" cards={body} />
                    </>
                  ) : (
                    <div className="sb-standard"><span className="sb-tag">Standard</span><span className="muted small">{words.standard}</span>
                      <button className="small" onClick={() => v.edit(card.id, (c) => ({ ...c, [s]: [{ id: newId(), t: "call", name: SECTION_CALL[s], args: [] }] }) as Card)}>Customize</button></div>
                  )}
                </div>
              </div>
            );
          })}
        </div>
      )}
    </div>
  );
}

/** An interaction's options: where the menu goes, whether it stays, Battle and Feed offered, Feed repeated. */
function InteractionOptions({ id }: { id: string }) {
  const v = useView();
  const doc = useDocCard(id);
  if (!doc || doc.t !== "interaction") return null;
  const has = (o: string) => doc.options.includes(o);
  const set = (options: string[]) => v.edit(id, (c) => ({ ...c, options }) as Card);
  const toggle = (o: string) => set(has(o) ? doc.options.filter((x) => x !== o) : [...doc.options, o]);
  const places = ["below", "above", "like_talk"];
  const place = places.find(has) ?? "";
  return (
    <div className="sb-pop-body">
      <div className="sb-pop-group">The menu</div>
      <label className="sb-check"><input type="checkbox" checked={has("stay")} onChange={() => toggle("stay")} /> stays up after a choice</label>
      <div className="sb-pop-group">Where it goes</div>
      {["", ...places].map((p) => (
        <label key={p} className="sb-check"><input type="radio" name={`${id}-place`} checked={place === p}
               onChange={() => set([...doc.options.filter((o) => !places.includes(o)), ...(p ? [p] : [])])} />
          {p ? INTERACTION_OPTION_WORDS[p] : "over the pair, unless the last message was at the top"}</label>
      ))}
      <div className="sb-pop-group">Offered</div>
      <label className="sb-check"><input type="checkbox" checked={!has("no_battle")} onChange={() => toggle("no_battle")} /> Battle</label>
      <label className="sb-check"><input type="checkbox" checked={!has("no_feed")} onChange={() => toggle("no_feed")} /> Feed</label>
      <div className="sb-pop-group">Used once a meeting, then greyed (the entries' own boxes say theirs)</div>
      <label className="sb-check"><input type="checkbox" checked={has("repeat_feed")} onChange={() => toggle("repeat_feed")} /> Feed again and again</label>
      {doc.options.some((o) => !INTERACTION_OPTIONS.includes(o)) && <p className="scr-error small">Unknown options: {doc.options.join(", ")}</p>}
    </div>
  );
}

/** A card as the doc has it now (for a popover that stays open while it changes). */
const DocContext = createContext<Doc | null>(null);
function useDocCard(id: string): Card | null {
  const doc = useContext(DocContext);
  return doc ? findCard(doc, id)?.card ?? null : null;
}

// ---- Conditions

/** A condition's fields: a flag set or clear, a variable compared with a number or a variable, or its text. */
/** A condition's fields by its form: a flag set or clear, a variable compared, an expression; and for an If's own (with
 * onProbe), the bag, the party and the season in words, each read by its command before the If (its probe). */
function Condition({ cond, onChange, probe, onProbe }: { cond: Expr; onChange(e: Expr): void; probe?: ProbeCall; onProbe?(probe: ProbeCall | null, cond: Expr): void }) {
  const v = useView();
  const words = probe ? probeWords(probe, cond) : null;
  const form = words?.key ?? conditionForm(cond);
  const forms = [{ value: "flag", label: "flag" }, { value: "var", label: "var" },
    ...(onProbe ? [{ value: "item", label: "the bag", sub: "has an item × a count" }, { value: "species", label: "the party", sub: "has a species" },
                   { value: "season", label: "the season", sub: "is spring, summer, autumn or winter" }] : []),
    { value: "text", label: "expression" }];
  const plain = (e: Expr) => (onProbe && probe ? onProbe(null, e) : onChange(e));
  const formPick = (
    <Choice value={forms.find((f) => f.value === form)!.label} chosen={form} options={forms} quiet onPick={(f) => {
      if (f === form) return;
      if (f === "item" || f === "species" || f === "season") {
        const made = probeOf({ key: f, holds: true });
        onProbe!(made.probe, made.cond);
      } else if (f === "flag") plain(emptyFlagTest());
      else if (f === "var") plain({ k: "cmp", op: "==", l: { k: "var", text: "" }, r: { k: "const", text: "0" } });
      else plain(cond);
    }} />
  );
  if (words && probe && onProbe) {
    const set = (next: Partial<ProbeWords>, args = probe.args) => { const made = probeOf({ ...words, ...next }, args); onProbe(made.probe, made.cond); };
    const setArg = (n: number, value: string) => set({}, probe.args.map((a, i) => (i === n ? value : a)));
    const holds = (yes: string, no: string, yesFull: string, noFull: string) => (
      <Choice value={words.holds ? L(v, yes, yesFull) : L(v, no, noFull)} chosen={words.holds ? "yes" : "no"}
              options={[{ value: "yes", label: yesFull }, { value: "no", label: noFull }]} onPick={(w) => set({ holds: w === "yes" })} />
    );
    if (words.key === "item") {
      return <>{formPick}{holds("has", "lacks", "has", "doesn't have")}
        <Slot spec={{ name: "item", kind: "item" }} value={probe.args[0]} onChange={(x) => setArg(0, x)} />
        <Word>×</Word><ValueField value={probe.args[1]} onChange={(x) => setArg(1, x)} title="At least this many" /></>;
    }
    if (words.key === "species") {
      return <>{formPick}{holds("has", "lacks", "has", "doesn't have")}
        <Slot spec={{ name: "species", kind: "species" }} value={probe.args[0]} onChange={(x) => setArg(0, x)} /></>;
    }
    return <>{formPick}{holds("is", "isn't", "is", "isn't")}
      <Choice value={SEASONS.find(([n]) => n === words.season)?.[1] ?? words.season ?? ""} chosen={words.season ?? ""}
              options={SEASONS.map(([value, label]) => ({ value, label }))} onPick={(season) => set({ season })} /></>;
  }
  if (form === "flag") {
    const c = cond as Extract<Expr, { k: "cmp" }>;
    const set = flagIsSet(cond);
    return (
      <>
        {formPick}
        <FlagField value={(c.l as { arg: string }).arg} onChange={(arg) => onChange({ ...c, l: { k: "flag", arg } })} />
        <Choice value={set ? L(v, "on", "is set") : L(v, "off", "is clear")} chosen={set ? "set" : "clear"}
                options={[{ value: "set", label: "is set" }, { value: "clear", label: "is clear" }]}
                onPick={(s) => onChange({ ...c, op: "==", r: { k: "const", text: s === "set" ? "1" : "0" } })} />
      </>
    );
  }
  if (form === "var") {
    const c = cond as Extract<Expr, { k: "cmp" }>;
    const right = c.r.k === "var" ? `var(${c.r.text})` : (c.r as { text: string }).text;
    return (
      <>
        {formPick}
        <VarField value={(c.l as { text: string }).text} onChange={(text) => onChange({ ...c, l: { k: "var", text } })} />
        <Choice value={c.op} chosen={c.op} mono options={COMPARISONS.map((o) => ({ value: o, label: o }))}
                onPick={(op) => onChange({ ...c, op: op as typeof c.op })} />
        <ValueField value={right} onChange={(value) => {
          const inner = value.replace(/^var\((.*)\)$/, "$1").trim();
          onChange({ ...c, r: /^var\(/.test(value) ? { k: "var", text: inner } : { k: "const", text: value } });
        }} />
      </>
    );
  }
  return <>{formPick}<ExprText cond={cond} onChange={onChange} /></>;
}

/** A condition as its text, parsed as it's typed (what doesn't parse is kept, marked, until it does). */
function ExprText({ cond, onChange }: { cond: Expr; onChange(e: Expr): void }) {
  const shown = conditionText(cond);
  const [typed, setTyped] = useState<string | null>(null);
  const value = typed ?? shown;
  const ok = typed === null || conditionOf(typed) !== null;
  return (
    <input className={`sb-input sb-mono${ok ? "" : " sb-bad"}`} value={value} size={Math.max(8, value.length + 1)} spellCheck={false} aria-label="Condition"
           onChange={(e) => { setTyped(e.target.value); const parsed = conditionOf(e.target.value); if (parsed) onChange(parsed); }}
           onBlur={() => { if (typed !== null && conditionOf(typed)) setTyped(null); }} />
  );
}

// ---- Slots

/** A slot for an argument, by its kind. */
function Slot({ spec, value, onChange }: { spec: ArgSpec; value: string | undefined; onChange(v: string): void }) {
  const v = useView();
  const text = value ?? "";
  const kind: SlotKind = spec.kind;
  if (kind === "flag") return <FlagField value={text} onChange={onChange} title={spec.name} />;
  if (kind === "var") return <VarField value={text} onChange={onChange} wrap title={spec.name} />;
  if (kind === "message") return <MessageSlot value={text} onChange={onChange} title={spec.name} />;
  if (kind === "value") return <ValueField value={text} onChange={onChange} title={spec.name} />;
  if (kind === "actor") return <ActorField value={text} onChange={onChange} title={spec.name} />;
  if (kind === "number") return <NumberInput value={text} onChange={onChange} title={spec.name} bad={!slotOk(text, kind)} placeholder={spec.name} />;
  if (kind === "text") return <TextInput value={text} onChange={onChange} mono placeholder={spec.name} bad={!text.trim()} />;
  if (typeof kind === "object" && "choices" in kind) {
    // (a value the choices don't name shows as itself, and stays)
    const named = kind.choices.find(([value]) => value === text.trim());
    return <Choice value={named ? named[1] : text || spec.name} chosen={text.trim()} quiet options={kind.choices.map(([value, label]) => ({ value, label, sub: value }))}
                   onPick={onChange} />;
  }
  const prefix = kind === "species" ? "SPECIES_" : kind === "item" ? "ITEM_" : kind === "sound" ? "SEQ_" : kind === "msgfile" ? "MSGFILE_" : kind.prefix;
  const byNumber = kind === "species" || (typeof kind === "object" && !!kind.byNumber);
  const only = typeof kind === "object" ? kind.only : undefined;
  return <ConstSlot prefix={prefix} byNumber={byNumber} only={only} value={text} onChange={onChange} title={spec.name} names={v.names2} />;
}

/** An NPC by its number, its sprite beside it (the map's NPCs, the player for 255), which opens the map's NPCs. */
function ActorField({ value, onChange, title }: { value: string; onChange(v: string): void; title?: string }) {
  const v = useView();
  const n = numberOf(value, v.env.ctx);
  const npc = n !== undefined ? v.npcs.find((x) => x.id === n) : undefined;
  const who = n === PLAYER ? "the player" : npc ? `NPC ${n}: ${modelName(npc.model)}${n === v.self ? " (this NPC)" : ""}` : n !== undefined ? `NPC ${n}` : "an NPC";
  return (
    <span className="sb-typed sb-actor">
      <PickButton label={<NpcSprite model={actorModel(n, v.npcs)} />} quiet title={`${who}: the map's NPCs`}
                  render={() => (
                    <ListPicker search groups={[{ title: v.npcs.length ? "This map's NPCs" : "This map's NPCs aren't known here: type the number", items: [
                      ...v.npcs.map((x) => ({ value: String(x.id), label: `${modelName(x.model)}${x.id === v.self ? " (this NPC)" : ""}`, lead: <><span className="sb-q">{x.id}</span><NpcSprite model={x.model} /></> })),
                      { value: String(PLAYER), label: "The player", lead: <><span className="sb-q">{PLAYER}</span><NpcSprite model={PLAYER_MODEL} /></> },
                    ] }]} chosen={value.trim()} onPick={onChange} typed={(t) => t} />
                  )} />
      <NumberInput value={value} onChange={onChange} title={title ? `${title}: ${who}` : who} bad={!slotOk(value, "actor")} placeholder="NPC" />
    </span>
  );
}

/** A constant's pretty name: SPECIES_PATRAT is Patrat. */
const pretty = (name: string, prefix: string) => {
  const t = name.slice(prefix.length).toLowerCase().replace(/_/g, " ");
  return t.charAt(0).toUpperCase() + t.slice(1);
};

/** A species, an item, a sound or any constant by its name (a species by its number, as the language writes it). */
function ConstSlot({ prefix, byNumber, only, value, onChange, title, names }: {
  prefix: string; byNumber: boolean; only?: string[]; value: string; onChange(v: string): void; title: string; names: NameBook;
}) {
  const v = useView();
  const n = numberOf(value, v.env.ctx);
  // (a number where a name is usual, as the game's item gifts write the item, by its name too)
  const numbered = byNumber || /^\d+$/.test(value.trim());
  const name = numbered && n !== undefined ? names.name(prefix, n) : value.startsWith(prefix) ? value : undefined;
  const label = !value.trim() ? title.replace(/_/g, " ") : name ? `${pretty(name, prefix)}${numbered ? ` #${n}` : ""}` : value;
  const choices = only ? names.byPrefix(prefix).filter((c) => only.includes(c.name)) : names.byPrefix(prefix);
  // Species and items with their icons, in the slot and the picker
  const items = useItemIcons(prefix === "ITEM_");
  const icon = (constant: string | undefined) => (prefix === "SPECIES_" ? <SpeciesIcon constant={constant} />
    : prefix === "ITEM_" ? <ItemIcon src={constant ? items.get(constant) : undefined} /> : null);
  return (
    <PickButton label={<>{icon(name)}{label}</>} empty={!value.trim()} title={`${title}: ${value || "empty"}`}
                render={() => (
                  <ListPicker search groups={[{ title: pretty(prefix.replace(/_$/, ""), ""), items: choices.map((c) => ({
                    value: byNumber ? String(c.value) : c.name, label: pretty(c.name, prefix), sub: byNumber ? `#${c.value}` : c.name, lead: icon(c.name) ?? undefined,
                  })) }]} chosen={value} onPick={onChange} typed={(t) => t} />
                )} />
  );
}

/** A message's line: its number and its text; the picker lists the file's text, with the line to edit in place. */
function MessageSlot({ value, onChange, title }: { value: string; onChange(v: string): void; title: string }) {
  const v = useView();
  const n = /^\d+$/.test(value.trim()) ? Number(value) : undefined;
  const said = n !== undefined ? v.lines[n] : undefined;
  const ok = slotOk(value, "message", v.lines.length || undefined);
  const label = !value.trim() ? "text" : said !== undefined ? preview(said) || "(empty line)" : value === NO_HINT ? "none" : value;
  return (
    <PickButton empty={!value.trim()} bad={!ok} title={`${title}: line ${value}${said ? `: ${preview(said)}` : ""}`} wide text
                label={<>{n !== undefined && <span className="sb-q">#{n}</span>} {label}</>}
                render={() => <MessagePicker value={value} onChange={onChange} />} />
  );
}

const preview = (text: string) => text.replace(/\{[^}]*\}/g, " ").replace(/\\n|\\r|\\f/g, " ").replace(/\s+/g, " ").trim();

function MessagePicker({ value, onChange }: { value: string; onChange(v: string): void }) {
  const v = useView();
  const n = /^\d+$/.test(value.trim()) ? Number(value) : undefined;
  const ids = v.env.ctx.messages;
  return (
    <div className="sb-pop-body">
      <ListPicker search groups={[{ title: "This file's text", items: v.lines.map((t, i) => ({ value: String(i), label: preview(t) || "(empty)", lead: <span className="sb-q">{i}</span> })) }]}
                  chosen={value} onPick={onChange} keepOpen />
      {v.bank && n !== undefined && ids[n] && (
        <div className="sb-line-edit">
          <div className="sb-pop-group">Line {n}, edited here (in the text file)</div>
          <MessageEditor path={v.bank} id={ids[n]} />
        </div>
      )}
      {v.bank && (
        <div className="sb-pop-row">
          <button className="small" onClick={() => { const line = addMessage(v.bank!); if (line !== null) onChange(String(ids.length)); }}>+ New line</button>
        </div>
      )}
    </div>
  );
}

/** A flag by its number, with its name beside it (the constant's, or the user's note), which opens the named ones. */
function FlagField({ value, onChange, title }: { value: string; onChange(v: string): void; title?: string }) {
  const v = useView();
  const n = numberOf(value, v.env.ctx);
  const constant = n !== undefined ? v.names2.name("EVENT_FLAG_", n) : undefined;
  const note = n !== undefined ? v.names2.notes.flags[String(n)] : undefined;
  const name = note || (constant && !/^EVENT_FLAG_0x/i.test(constant) ? constant.replace(/^EVENT_FLAG_/, "") : undefined);
  return (
    <span className="sb-typed">
      <NumberInput value={value} onChange={onChange} bad={!slotOk(value, "flag")} placeholder="flag" title={title ?? "Flag number"} />
      <PickButton label={name ?? "unnamed"} name title="The named flags, and a new one"
                  render={() => <NamedPicker kind="flag" onPick={onChange} chosen={n} />} />
      <UsageTag kind="flag" n={n !== undefined && n > 0 && n < 0x4000 ? n : undefined} />
    </span>
  );
}

/** How many places use a flag or a saved variable: none but this script ("only here"), or the count with this script's
 * (its cards as they are now); the sidebar lists them when the card is chosen. */
function UsageTag({ kind, n }: { kind: RefKind; n: number | undefined }) {
  const v = useView();
  if (n === undefined || (kind === "var" && n >= 0x8000)) return null;
  const { others, here } = countOf(v.summary, v.local, kind, n);
  if (others === null) return null;
  const what = kind === "flag" ? "flag" : "variable";
  const title = others === 0
    ? `No other script, zone event or the hack's code uses this ${what}${here > 1 ? `; ${here} uses in this script` : ""}. Choose the card to see its uses.`
    : `Used in ${others} other place${others === 1 ? "" : "s"}${here ? ` and ${here} in this script` : ""}. Choose the card to see where.`;
  return <span className={`sb-uses-tag${others === 0 ? " sb-only" : ""}`} title={title}>{others === 0 ? L(v, "only here", "used only here") : L(v, `${others + here} uses`, `used in ${others + here} places`)}</span>;
}

/** A variable by its hex number (0x4060), with its name beside it. */
function VarField({ value, onChange, wrap, title }: { value: string; onChange(v: string): void; wrap?: boolean; title?: string }) {
  const v = useView();
  const wrapped = /^var\(/.test(value.trim()) || !!wrap;
  const inner = value.trim().replace(/^var\((.*)\)$/, "$1").trim();
  const n = /^0x[0-9a-f]+$/i.test(inner) ? parseInt(inner, 16) : numberOf(inner, v.env.ctx);
  const note = n !== undefined ? v.names2.notes.vars[`0x${n.toString(16).padStart(4, "0")}`] : undefined;
  const constant = n !== undefined ? v.names2.name("EVENT_WORK_", n) : undefined;
  const name = note || constant?.replace(/^EVENT_WORK_/, "") || (n !== undefined && n >= 0x8000 ? "the script's" : undefined);
  const set = (t: string) => onChange(wrapped && t.trim() ? `var(${t.trim()})` : t);
  return (
    <span className="sb-typed">
      <NumberInput value={inner} hex onChange={set} bad={!slotOk(inner, "var")} placeholder="0x…" title={title ?? "Variable: 0x4000 to 0x41AE are saved, 0x8000 to 0x8061 the script's own"} />
      <PickButton label={name ?? "unnamed"} name title="The named variables, and a new one"
                  render={() => <NamedPicker kind="var" onPick={(x) => set(x)} chosen={n} />} />
      <UsageTag kind="var" n={n !== undefined && isVariable(`0x${n.toString(16)}`) ? n : undefined} />
    </span>
  );
}

/** A value: a number, or a variable (shown with its name). */
function ValueField({ value, onChange, title }: { value: string; onChange(v: string): void; title?: string }) {
  const t = value.trim();
  if (/^var\(/.test(t) || isVariable(t)) return <VarField value={t} wrap onChange={onChange} title={title} />;
  return <NumberInput value={value} onChange={(x) => onChange(isVariable(x) ? `var(${x.trim()})` : x)} bad={!slotOk(value, "value")} placeholder="0" title={title ?? "A number, or a variable (0x…)"} />;
}

/** The named flags or variables: the constants' names and the user's notes. */
function NamedPicker({ kind, onPick, chosen }: { kind: "flag" | "var"; onPick(v: string): void; chosen?: number }) {
  const v = useView();
  const items = useMemo(() => {
    const out = new Map<number, { value: string; label: string; sub?: string }>();
    const notes = kind === "flag" ? v.names2.notes.flags : v.names2.notes.vars;
    for (const [key, note] of Object.entries(notes)) {
      const n = kind === "flag" ? Number(key) : parseInt(key, 16);
      if (Number.isFinite(n) && note) out.set(n, { value: kind === "flag" ? String(n) : `0x${n.toString(16).padStart(4, "0")}`, label: note, sub: key });
    }
    for (const c of v.names2.byPrefix(kind === "flag" ? "EVENT_FLAG_" : "EVENT_WORK_")) {
      if (out.has(c.value) || /_0x[0-9a-f]+$/i.test(c.name)) continue;
      const value = kind === "flag" ? String(c.value) : `0x${c.value.toString(16).padStart(4, "0")}`;
      out.set(c.value, { value, label: c.name.replace(/^EVENT_(FLAG|WORK)_/, ""), sub: value });
    }
    return [...out.values()];
  }, [kind, v.names2]);
  // The next free one, in the ranges kept for the hack's own (refs.ts)
  const fresh = v.newRef(kind);
  const freshValue = fresh === null ? null : kind === "flag" ? String(fresh) : `0x${fresh.toString(16).padStart(4, "0")}`;
  return (
    <div className="sb-pop-body">
      <div className="sb-pop-row sb-new-ref">
        {freshValue ? (
          <button className="small" onClick={() => { onPick(freshValue); v.closePop(); }}
                  title={kind === "flag" ? "The first flag nothing uses, saved and never cleared by the game" : "The first saved variable nothing uses"}>
            + New {kind === "flag" ? "flag" : "variable"}: {freshValue}{kind === "flag" ? ` (0x${fresh!.toString(16)})` : ""}</button>
        ) : <span className="muted small">{v.summary ? `No free ${kind === "flag" ? "flag" : "variable"} left in the hack's ranges` : "Finding the next free one…"}</span>}
      </div>
      <ListPicker search groups={[{ title: kind === "flag" ? "Named flags (constants and your notes)" : "Named variables (constants and your notes)", items }]}
                  chosen={chosen === undefined ? undefined : kind === "flag" ? String(chosen) : `0x${chosen.toString(16).padStart(4, "0")}`} onPick={onPick} />
      {!items.length && <p className="muted small sb-pop-note">No {kind === "flag" ? "flag" : "variable"} has a name yet: type its number. Notes made in the Flags & vars reference name them here.</p>}
    </div>
  );
}

/** A number box: typed in, stepped by its arrows, or dragged left and right (as Figma's fields); a hex one steps in hex. */
function NumberInput({ value, onChange, hex, bad, placeholder, title, min = 0 }: {
  value: string; onChange(v: string): void; hex?: boolean; bad?: boolean; placeholder?: string; title?: string; min?: number;
}) {
  const input = useRef<HTMLInputElement>(null);
  const drag = useRef<{ x: number; start: number; moved: boolean } | null>(null);
  const t = value.trim();
  const isHex = /^0x[0-9a-f]+$/i.test(t) || (hex && !t);
  const n = /^0x[0-9a-f]+$/i.test(t) ? parseInt(t, 16) : /^-?\d+$/.test(t) ? Number(t) : undefined;
  const format = (x: number) => (isHex ? `0x${Math.max(0, x).toString(16).padStart(4, "0")}` : String(Math.max(min, x)));
  const step = (d: number) => onChange(format((n ?? (hex ? 0x8000 : 0)) + d));
  return (
    <span className={`sb-num${bad ? " sb-bad" : ""}`} title={title}>
      <input ref={input} className={`sb-input sb-mono${bad ? " sb-bad" : ""}`} value={value} placeholder={placeholder} size={Math.max(2, value.length + 1, value ? 0 : (placeholder ?? "").length + 1)} spellCheck={false}
             aria-label={title ?? placeholder}
             onChange={(e) => onChange(e.target.value)}
             onKeyDown={(e) => {
               if (e.key === "ArrowUp") { e.preventDefault(); step(1); } else if (e.key === "ArrowDown") { e.preventDefault(); step(-1); } else if (e.key === "Enter") input.current?.blur();
             }}
             onPointerDown={(e) => {
               // A drag left or right changes it; a click without one puts the caret in
               if (document.activeElement === input.current || n === undefined || e.button !== 0) return;
               e.preventDefault();
               (e.target as HTMLElement).setPointerCapture(e.pointerId);
               drag.current = { x: e.clientX, start: n, moved: false };
             }}
             onPointerMove={(e) => {
               const d = drag.current;
               if (!d) return;
               const dx = e.clientX - d.x;
               if (!d.moved && Math.abs(dx) < 4) return;
               d.moved = true;
               const next = format(d.start + Math.round(dx / 6) * (e.shiftKey ? 10 : 1));
               if (next !== value) onChange(next);
             }}
             onPointerUp={() => {
               const d = drag.current;
               drag.current = null;
               if (d && !d.moved) { input.current?.focus(); input.current?.select(); }
             }} />
      <span className="sb-arrows">
        <button tabIndex={-1} aria-label="Up" disabled={n === undefined && !!t} onClick={() => step(1)}>▴</button>
        <button tabIndex={-1} aria-label="Down" disabled={n === undefined && !!t} onClick={() => step(-1)}>▾</button>
      </span>
    </span>
  );
}

function TextInput({ value, onChange, mono, placeholder, bad }: { value: string; onChange(v: string): void; mono?: boolean; placeholder?: string; bad?: boolean }) {
  return <input className={`sb-input${mono ? " sb-mono" : ""}${bad ? " sb-bad" : ""}`} value={value} placeholder={placeholder} size={Math.max(4, value.length + 1)}
                spellCheck={false} aria-label={placeholder} onChange={(e) => onChange(e.target.value)} />;
}

/** A dropdown's button: its list opens under it, and closes when it's clicked again. */
function Choice({ value, options, chosen, onPick, mono, verb, quiet, search, groups }: {
  value: string; options: ListItem[]; chosen: string; onPick(v: string): void; mono?: boolean; verb?: boolean; quiet?: boolean;
  /** A search over a long list. */
  search?: boolean;
  /** The options in groups, in place of options. */
  groups?: { title: string; items: ListItem[] }[];
}) {
  return <PickButton label={value} mono={mono} verb={verb} quiet={quiet} wide={search}
                     render={() => <ListPicker search={search} groups={groups ?? [{ title: "", items: options }]} chosen={chosen} onPick={onPick} />} />;
}

let buttons = 0;

/** A slot's button, which opens its picker (and closes it when clicked again). */
function PickButton({ label, render, empty, bad, mono, title, name, wide, verb, quiet, text }: {
  label: ReactNode; render(): ReactNode; empty?: boolean; bad?: boolean; mono?: boolean; title?: string; name?: boolean; wide?: boolean; verb?: boolean; quiet?: boolean;
  /** A text's slot, which shrinks to its ellipsis where the line is full. */
  text?: boolean;
}) {
  const v = useView();
  // (one key for the button's life, so a second click finds its popover open and closes it)
  const key = useRef(`pick${++buttons}`).current;
  return (
    <button className={`sb-slot${empty ? " sb-empty" : ""}${bad && !empty ? " sb-bad" : ""}${mono ? " sb-mono" : ""}${name ? " sb-name" : ""}${verb ? " sb-verb-slot" : ""}${quiet ? " sb-quiet" : ""}${text ? " sb-text" : ""}`}
            title={title} onClick={(e) => v.openPop(key, e.currentTarget, render, wide)}>
      {label}
    </button>
  );
}

interface ListItem { value: string; label: string; sub?: string; lead?: ReactNode }

/** A popover's list: searched where it's long, the chosen one marked, Enter picking the first. */
function ListPicker({ groups, chosen, onPick, search, keepOpen, typed }: {
  groups: { title: string; items: ListItem[] }[]; chosen?: string; onPick(v: string): void; search?: boolean; keepOpen?: boolean;
  /** What typed text picks where nothing matches it (a number typed in). */
  typed?: (text: string) => string;
}) {
  const v = useView();
  const [q, setQ] = useState("");
  const [hl, setHl] = useState(0);
  const query = q.trim().toLowerCase();
  const shown = groups.map((g) => ({ ...g, items: query ? g.items.filter((it) => `${it.label} ${it.sub ?? ""} ${it.value}`.toLowerCase().includes(query)) : g.items }))
    .filter((g) => g.items.length);
  const flat = shown.flatMap((g) => g.items).slice(0, 400);
  const pick = (value: string) => { onPick(value); if (!keepOpen) v.closePop(); };
  const list = useRef<HTMLDivElement>(null);
  useEffect(() => { list.current?.querySelector(".sb-opt.hl")?.scrollIntoView({ block: "nearest" }); }, [hl]);
  // (the chosen one shown when it opens)
  useEffect(() => { list.current?.querySelector(".sb-opt.chosen")?.scrollIntoView({ block: "center" }); }, []);
  let n = -1;
  return (
    <>
      {search && (
        <input className="sb-search" autoFocus placeholder="Search" value={q} aria-label="Search"
               onChange={(e) => { setQ(e.target.value); setHl(0); }}
               onKeyDown={(e) => {
                 if (e.key === "ArrowDown") { e.preventDefault(); setHl((h) => Math.min(h + 1, flat.length - 1)); }
                 else if (e.key === "ArrowUp") { e.preventDefault(); setHl((h) => Math.max(h - 1, 0)); }
                 else if (e.key === "Enter") { e.preventDefault(); if (flat[hl]) pick(flat[hl].value); else if (typed && q.trim()) pick(typed(q.trim())); }
               }} />
      )}
      <div className="sb-opts" ref={list}>
        {shown.map((g, gi) => (
          <div key={gi}>
            {g.title && <div className="sb-pop-group">{g.title}</div>}
            {g.items.slice(0, 400).map((it) => {
              n++;
              const i = n;
              return (
                <button key={`${gi}:${it.value}`} className={`sb-opt${i === hl && search ? " hl" : ""}${it.value === chosen ? " chosen" : ""}`}
                        onMouseEnter={() => setHl(i)} onClick={() => pick(it.value)}>
                  {it.lead}<span className="sb-opt-label">{it.label}</span>{it.sub && <span className="sb-opt-sub">{it.sub}</span>}
                </button>
              );
            })}
          </div>
        ))}
        {!flat.length && <p className="muted small sb-pop-note">Nothing matches{typed ? "; Enter puts in what you typed" : ""}.</p>}
      </div>
    </>
  );
}

/** The add-command search: grouped, the most used first; every command while searching. */
function Palette({ names, steps, onPick }: { names: Names; steps: boolean; onPick(item: PaletteItem): void }) {
  const [q, setQ] = useState("");
  const [hl, setHl] = useState(0);
  const groups = useMemo(() => palette(names, steps), [names, steps]);
  const query = q.trim().toLowerCase();
  const shown = useMemo(() => {
    if (!query) return groups.filter((g) => g.title !== "Every command" && g.title !== "Every movement action");
    // (searching: each match once, in the first group that has it)
    const seen = new Set<string>();
    return groups.map((g) => ({ ...g, items: g.items.filter((it) => {
      if (seen.has(it.key) || !`${it.label} ${it.key} ${it.sub ?? ""}`.toLowerCase().includes(query)) return false;
      seen.add(it.key);
      return true;
    }).slice(0, 60) })).filter((g) => g.items.length);
  }, [groups, query]);
  const flat = shown.flatMap((g) => g.items);
  const list = useRef<HTMLDivElement>(null);
  useEffect(() => { list.current?.querySelector(".sb-opt.hl")?.scrollIntoView({ block: "nearest" }); }, [hl]);
  let n = -1;
  return (
    <>
      <input className="sb-search" autoFocus placeholder={steps ? "Search the steps" : "Search the commands"} value={q} aria-label="Search the commands"
             onChange={(e) => { setQ(e.target.value); setHl(0); }}
             onKeyDown={(e) => {
               if (e.key === "ArrowDown") { e.preventDefault(); setHl((h) => Math.min(h + 1, flat.length - 1)); }
               else if (e.key === "ArrowUp") { e.preventDefault(); setHl((h) => Math.max(h - 1, 0)); }
               else if (e.key === "Enter") { e.preventDefault(); if (flat[hl]) onPick(flat[hl]); }
             }} />
      <div className="sb-opts" ref={list}>
        {shown.map((g) => (
          <div key={g.title}>
            <div className="sb-pop-group">{g.title}</div>
            {g.items.map((it) => {
              n++;
              const i = n;
              return (
                <button key={`${g.title}:${it.key}`} className={`sb-opt${i === hl ? " hl" : ""}`} onMouseEnter={() => setHl(i)} onClick={() => onPick(it)}>
                  <Icon cat={it.cat} /><span className="sb-opt-label">{it.label}</span>{it.sub && <span className="sb-opt-sub">{it.sub}</span>}
                </button>
              );
            })}
          </div>
        ))}
        {!flat.length && <p className="muted small sb-pop-note">No command matches. A Script text card takes anything the language does.</p>}
      </div>
    </>
  );
}

/** A popover under its anchor (over it where there's no room), closed by a click elsewhere or Esc. */
function Popover({ anchor, wide, onClose, children }: { anchor: HTMLElement; wide?: boolean; onClose(): void; children: ReactNode }) {
  const box = useRef<HTMLDivElement>(null);
  const [pos, setPos] = useState<{ left: number; top: number } | null>(null);
  useLayoutEffect(() => {
    const el = box.current;
    if (!el) return;
    const r = anchor.getBoundingClientRect();
    const w = el.offsetWidth;
    const h = el.offsetHeight;
    const left = Math.max(8, Math.min(r.left, window.innerWidth - w - 8));
    const below = r.bottom + h + 8 < window.innerHeight;
    // (kept on the screen whatever the anchor's place)
    const top = Math.max(8, Math.min(below ? r.bottom + 4 : r.top - h - 4, window.innerHeight - h - 8));
    setPos((p) => (p && p.left === left && p.top === top ? p : { left, top }));
  });
  useEffect(() => {
    const down = (e: MouseEvent) => {
      const t = e.target as Node;
      if (box.current?.contains(t) || anchor.contains(t)) return;
      onClose();
    };
    const key = (e: KeyboardEvent) => {
      if (e.key !== "Escape") return;
      e.preventDefault();
      e.stopPropagation();
      onClose();
    };
    document.addEventListener("mousedown", down);
    window.addEventListener("keydown", key, true);
    return () => { document.removeEventListener("mousedown", down); window.removeEventListener("keydown", key, true); };
  }, [anchor, onClose]);
  return (
    <div ref={box} className={`sb-pop${wide ? " wide" : ""}`} style={pos ? { left: pos.left, top: pos.top } : { left: -9999, top: 0 }}>
      {children}
    </div>
  );
}
