// The script window (docs/paperwhite2/design/script-blocks.md): a script opened from another editor (the Overworld
// Editor's Show script) in a large window over it, rather than in a panel: the file's scripts in a narrow list, the
// script as cards (or as text) in the rest, Save and Revert in its header. Minimize shrinks it to a bar at the
// bottom, to see the map; Restore brings it back as it was, and Esc or × closes it.

import { useEffect, useState } from "react";
import type { Constants } from "../../../shared/schema.ts";
import { ScriptEditor } from "./ScriptEditor.tsx";
import "./cards.css";

export function ScriptWindow({ file, script, constants, open, onClose, zone, npc }: {
  /** A script file's path under res/field/scripts/, and the script's number in it (from 1). */
  file: string;
  script: number;
  /** The zone it was opened from, and the NPC whose script it is (the Overworld Editor's), for the cards' NPCs. */
  zone?: string | null;
  npc?: number | null;
  constants?: Constants;
  open?(path: string): void;
  onClose(): void;
}) {
  const [minimized, setMinimized] = useState(false);
  const [title, setTitle] = useState({ title: "Script", name: "" });
  // Esc closes it (a picker open in it takes its Esc first)
  useEffect(() => {
    if (minimized) return;
    const onKey = (e: KeyboardEvent) => {
      if (e.key !== "Escape" || e.defaultPrevented) return;
      const t = e.target as HTMLElement | null;
      // (not while a field of the page under it, or a window over it, has the key)
      if (t && t.closest(".overlay, .fr-window, .scr-text-window, .code-colors")) return;
      onClose();
    };
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, [minimized, onClose]);
  return (
    <>
      <div className={`sw-scrim${minimized ? " minimized" : ""}`}>
        <section className="sw-window" role="dialog" aria-modal="true" aria-label={title.title}>
          <ScriptEditor file={file} script={script} embedded constants={constants} open={open} zone={zone} npc={npc}
                        windowed={{ onClose, onMinimize: () => setMinimized(true), onTitle: (t, name) => setTitle((o) => (o.title === t && o.name === name ? o : { title: t, name })) }} />
        </section>
      </div>
      {minimized && (
        <div className="sw-dock" role="region" aria-label="The minimized script">
          <strong>{title.title}</strong>
          {title.name && <span className="muted scr-name">{title.name}</span>}
          <button className="primary" onClick={() => setMinimized(false)}>Restore</button>
          <button className="icon" onClick={onClose} title="Close" aria-label="Close">×</button>
        </div>
      )}
    </>
  );
}
