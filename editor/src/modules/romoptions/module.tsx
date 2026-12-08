// ROM Options: whether the next build is a debug build or a release build (paperwhite2.options.json, which
// configure.py reads on every --hack configure; server/romOptions.ts).

import { useEffect, useState } from "react";
import type { ToolModule } from "../types.ts";
import type { RomOptions } from "../../../server/romOptions.ts";
import { api } from "../../api.ts";
import "./romoptions.css";

/** What a debug build costs, shown on the page. A placeholder until the ROM side measures it: update it here. */
export const DEBUG_MEMORY_COST = "about 15 KB";

const DEBUG_ADDS = [
  "The debug menu on START in the field: party, items, world, encounters, roamers, follower, conditions, memory pages and more.",
  "The crash screen that shows the registers if the game freezes.",
  "The flag watch.",
  "The debug hooks those need.",
];

function when(ms: number | null): string {
  return ms === null ? "never" : new Date(ms).toLocaleString();
}

function RomOptionsPage() {
  const [options, setOptions] = useState<RomOptions | null>(null);
  const [problem, setProblem] = useState<string | null>(null);

  useEffect(() => {
    api.romOptions().then(setOptions, (e: Error) => setProblem(e.message));
  }, []);

  const choose = (debugBuild: boolean) => {
    setProblem(null);
    api.setRomOptions(debugBuild).then(setOptions, (e: Error) => setProblem(e.message));
  };

  // The file is written when a choice is made, so a choice made after the last ROM was built waits for the next build
  const waiting = options !== null && options.savedAt !== null && (options.romBuiltAt === null || options.savedAt > options.romBuiltAt);

  return (
    <div className="ro-page">
      <div className="ro-page-head"><strong>ROM Options</strong>
        <span className="muted small">Choices that change what the next build of the ROM contains</span></div>
      <div className="ro-body">
        {problem && <div className="notice error">{problem}</div>}
        <section className="ro-section">
          <h3>Build type</h3>
          <div className="ro-row">
            <span className="ro-label">Next build</span>
            <div className="view-switch" role="radiogroup" aria-label="Build type">
              <button className={options?.debugBuild === true ? "active" : ""} disabled={options === null}
                role="radio" aria-checked={options?.debugBuild === true} onClick={() => choose(true)}>Debug build</button>
              <button className={options?.debugBuild === false ? "active" : ""} disabled={options === null}
                role="radio" aria-checked={options?.debugBuild === false} onClick={() => choose(false)}>Release build</button>
            </div>
            <span className="muted small">Saved as soon as you choose.</span>
          </div>
          <div className="ro-row">
            <span className="ro-label">Applies</span>
            <span>The next time the ROM is built (the Build button).
              {waiting && <strong className="ro-waiting"> Changed since the last build.</strong>}</span>
          </div>
          <div className="ro-row">
            <span className="ro-label">Last build</span>
            <span className="muted">{options ? when(options.romBuiltAt) : "…"}</span>
          </div>
        </section>

        <section className="ro-section">
          <h3>A debug build adds</h3>
          <ul>
            {DEBUG_ADDS.map((line) => <li key={line}>{line}</li>)}
          </ul>
          <p className="muted">It costs {DEBUG_MEMORY_COST} of the field's memory headroom.</p>
        </section>

        <section className="ro-section">
          <h3>A release build is</h3>
          <p>The same game without any of that. START does nothing in the field. Use it for sharing the ROM or for a final playtest.</p>
        </section>
      </div>
    </div>
  );
}

const module: ToolModule = {
  kind: "tool",
  id: "romoptions",
  title: "ROM Options",
  icon: "⚙",
  section: "tools",
  View: RomOptionsPage,
};

export default module;
