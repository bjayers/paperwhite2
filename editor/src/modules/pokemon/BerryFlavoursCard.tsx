// A species' Berry flavours card: the flavours it likes (up to two), the one it dislikes and its favourite berry
// (res/paperwhite2/interact/species_flavours.json, held in the document store; a species with none of them has no
// entry). The interaction menu's feeding scores a berry by them. The file has its own Save here, and is saved with
// the page's Save too.

import { documents, useDocuments } from "../../documents.ts";
import type { JsonValue } from "../../../shared/json.ts";
import type { Constants } from "../../../shared/schema.ts";
import {
  FLAVOURS, FLAVOUR_NAMES, MAX_LIKED, SPECIES_FLAVOURS, isBerryConstant, speciesEntry, speciesFlavours, speciesProblem,
  type Flavour, type SpeciesFlavours,
} from "../../../shared/berryFlavours.ts";
import { SearchSelect } from "../../shell/SearchSelect.tsx";
import { constantOptions } from "../schema-form/form.tsx";
import { useHeld } from "../followers/DocForm.tsx";

export function BerryFlavoursCard({ species, constants }: { species: string; constants: Constants }) {
  const { data, error, dirty } = useHeld(SPECIES_FLAVOURS);
  const { docs } = useDocuments();
  const doc = docs.get(SPECIES_FLAVOURS);
  if (error) return <p className="pkm-error">{SPECIES_FLAVOURS}: {error}</p>;
  if (data === null) return <section className="pkm-card"><h3>Berry flavours</h3><p className="muted">Reading {SPECIES_FLAVOURS}…</p></section>;
  const value = speciesFlavours(data, species);
  const problem = speciesProblem(value);
  const change = (next: SpeciesFlavours) => {
    if (speciesProblem(next)) return;
    documents.edit(SPECIES_FLAVOURS, ["species", species], speciesEntry(next) as JsonValue | undefined);
  };
  const toggle = (f: Flavour) => {
    const liked = value.liked.includes(f) ? value.liked.filter((x) => x !== f) : [...value.liked, f];
    if (liked.length > MAX_LIKED) return;
    // Liking the disliked flavour clears the dislike
    change({ ...value, liked, disliked: value.disliked && liked.includes(value.disliked) ? null : value.disliked });
  };
  const berries = constantOptions(constants, "ITEM_").filter((o) => isBerryConstant(o.value));
  return (
    <section className="pkm-card">
      <div className="pkm-card-head">
        <h3>Berry flavours</h3>
        <span className="muted">{SPECIES_FLAVOURS}</span>
        <span className="spacer" />
        {dirty && <span className="muted">unsaved</span>}
        <button onClick={() => documents.undo(SPECIES_FLAVOURS)} disabled={!doc?.past.length}>Undo</button>
        <button className="primary" onClick={() => documents.save(SPECIES_FLAVOURS)} disabled={!dirty || doc?.saving}
                title="Saves the flavours file, with the build's check">Save flavours</button>
      </div>
      {doc?.saveError && <div className="pkm-error pkm-bar">Not saved: {doc.saveError}</div>}
      <div className="berry-species-fields">
        <span className="muted">Liked (up to two)</span>
        <div className="checks">
          {FLAVOURS.map((f) => (
            <label key={f} className="pkm-check">
              <input type="checkbox" checked={value.liked.includes(f)}
                     disabled={!value.liked.includes(f) && value.liked.length >= MAX_LIKED} onChange={() => toggle(f)} />
              {FLAVOUR_NAMES[f]}
            </label>
          ))}
        </div>
        <span className="muted">Disliked</span>
        <select value={value.disliked ?? ""} onChange={(e) => change({ ...value, disliked: (e.target.value || null) as Flavour | null })}>
          <option value="">None</option>
          {FLAVOURS.map((f) => <option key={f} value={f} disabled={value.liked.includes(f)}>{FLAVOUR_NAMES[f]}</option>)}
        </select>
        <span className="muted">Favourite berry</span>
        <div>
          <SearchSelect value={value.favourite ?? ""} options={[{ value: "", label: "None" }, ...berries]} placeholder="None"
                        onChange={(v) => change({ ...value, favourite: v || null })} />
        </div>
      </div>
      {problem && <p className="pkm-error">{problem}</p>}
      <p className="muted pkm-note">A species with none of these has no entry in the file, and every berry is neutral to it.</p>
    </section>
  );
}
