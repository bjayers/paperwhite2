// The cards' species and item icons (round 4): a species' menu icon (res/pokemon/<species>/icon.png, its first frame,
// as the Encounter Editor shows it) and an item's bag icon (the Graphics Editor's previews, /api/item-icons, read once).
// A cry's ▶ plays the species' cry.wav; the game's music and sound effects are sequences (SSEQ with their banks and
// wave archives), which the editor has no synthesizer for, so they have no ▶.

import { useEffect, useState } from "react";
import { api } from "../../api.ts";

/** A species constant's folder: SPECIES_MR_MIME is mr_mime. */
export const speciesFolder = (constant: string) => constant.replace(/^SPECIES_/, "").toLowerCase();

/** A species' icon (its first frame), small; nothing where it has none. */
export function SpeciesIcon({ constant, size = 24 }: { constant: string | undefined; size?: number }) {
  const [failed, setFailed] = useState<string | null>(null);
  if (!constant || !/^SPECIES_/.test(constant) || constant === "SPECIES_NONE" || failed === constant) return null;
  return (
    <img className="sb-icon-img" src={api.assetUrl(`res/pokemon/${speciesFolder(constant)}/icon.png`)} alt="" loading="lazy" draggable={false}
         style={{ width: size, height: size }} onError={() => setFailed(constant)} />
  );
}

let itemIcons: Promise<Map<string, string>> | null = null;
function loadItemIcons(): Promise<Map<string, string>> {
  itemIcons ??= api.itemIcons().then((r) => new Map(r.items.flatMap((i) => (i.preview ? [[i.constant, `data:image/png;base64,${i.preview}`] as const] : []))), () => {
    itemIcons = null;
    return new Map<string, string>();
  });
  return itemIcons;
}

/** Every item's icon by its constant, empty until read (or where not wanted). */
export function useItemIcons(wanted = true): ReadonlyMap<string, string> {
  const [got, setGot] = useState<ReadonlyMap<string, string>>(new Map());
  useEffect(() => {
    if (!wanted) return;
    let live = true;
    loadItemIcons().then((m) => { if (live) setGot(m); });
    return () => { live = false; };
  }, [wanted]);
  return got;
}

/** An item's icon, small. */
export function ItemIcon({ src, size = 24 }: { src: string | undefined; size?: number }) {
  return src ? <img className="sb-icon-img" src={src} alt="" draggable={false} style={{ width: size, height: size }} /> : null;
}

// One cry at a time: a new ▶ stops the last
let playing: HTMLAudioElement | null = null;

/** A ▶ that plays a species' cry. */
export function CryButton({ constant }: { constant: string | undefined }) {
  if (!constant || !/^SPECIES_/.test(constant)) return null;
  const play = (e: React.MouseEvent) => {
    e.stopPropagation();
    playing?.pause();
    playing = new Audio(api.assetUrl(`res/pokemon/${speciesFolder(constant)}/cry.wav`));
    void playing.play().catch(() => undefined);
  };
  return <button className="sb-play" onClick={play} title="Play its cry (cry.wav)" aria-label="Play the cry">▶</button>;
}
