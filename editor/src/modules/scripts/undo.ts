// The cards' undo (docs/paperwhite2/design/script-blocks.md, round 5): each edit a step, with the cards chosen then;
// the edits of one typing in a field (while it keeps the caret) or of one press of the pointer (a number's drag, a
// walk drawn on the map) one step together. A draft's history holds while its text is the one the cards printed last.

/** The cards as they were before an edit, and the cards chosen then. */
export interface Snapshot<D> { doc: D; selected: string[] }

/** A draft's undo and redo; text: what the cards printed last; key: what the last step came from, which later edits
 * with the same key join. */
export interface History<D> { undo: Snapshot<D>[]; redo: Snapshot<D>[]; text: string; key: string | null }

/** The most steps kept. */
export const UNDO_LIMIT = 200;

export const newHistory = <D>(text: string): History<D> => ({ undo: [], redo: [], text, key: null });

/** An edit from before: a new step, unless its key is the last step's (the same typing or drag); redo is gone. Whether
 * a step was added. */
export function record<D>(h: History<D>, before: D, selected: Iterable<string>, key: string | null): boolean {
  const joins = key !== null && key === h.key;
  h.key = key;
  if (joins) return false;
  h.undo.push({ doc: before, selected: [...selected] });
  if (h.undo.length > UNDO_LIMIT) h.undo.shift();
  h.redo = [];
  return true;
}

/** A step undone (back) or done again: the cards and the choice to show, the ones shown now kept for the other way;
 * null where there's none. */
export function travel<D>(h: History<D>, now: D, selected: Iterable<string>, back: boolean): Snapshot<D> | null {
  const to = (back ? h.undo : h.redo).pop();
  if (!to) return null;
  (back ? h.redo : h.undo).push({ doc: now, selected: [...selected] });
  h.key = null;
  return to;
}

/** A field the browser keeps its own undo for while it has the caret: a text box, a number field, a text area. */
export function isTextField(el: Element | null | undefined): boolean {
  if (!el) return false;
  if (el.tagName === "TEXTAREA" || (el as HTMLElement).isContentEditable) return true;
  return el.tagName === "INPUT" && !/^(checkbox|radio|button|submit|range|color|file)$/.test((el as HTMLInputElement).type);
}

// What an edit made now joins with: an edit of the same card from the same press of the pointer, or from the same
// field while it keeps the caret; else none (a step of its own)
let press = 0;
let held = false;
let focus = 0;
if (typeof window !== "undefined") {
  window.addEventListener("pointerdown", () => { press++; held = true; }, true);
  window.addEventListener("pointerup", () => { held = false; }, true);
  window.addEventListener("pointercancel", () => { held = false; }, true);
  window.addEventListener("focusin", () => { focus++; }, true);
}
export function editKey(id: string): string | null {
  if (held) return `press:${press}:${id}`;
  if (typeof document !== "undefined" && isTextField(document.activeElement)) return `field:${focus}:${id}`;
  return null;
}
