// Graphics & Palettes: the Screens page turns art from an image editor into the game's screens, the Sprite sheets page
// imports sheets of OBJ art that the build packs whole, the C-Gear page the C-Gear's pages, pieces and button icons, the Item icons page imports an item's bag icon, the Type icons page the type labels' art and colors, the Palettes page edits every palette of res/, and the Shinies
// page shows every Pokémon's normal and shiny colors side by side, with its alternate shinies.

import { useEffect, useState } from "react";
import { useToolParams } from "../../navigation.ts";
import type { ToolProps } from "../types.ts";
import { CGearArtPage } from "./CGearArtPage.tsx";
import { ItemIconsPage } from "./ItemIconsPage.tsx";
import { PaletteEditor } from "./PaletteEditor.tsx";
import { ScreensPage } from "./ScreensPage.tsx";
import { TypeIconsPage } from "./TypeIconsPage.tsx";
import { ShiniesPage } from "./ShiniesPage.tsx";
import { SpriteSheetsPage } from "./SpriteSheetsPage.tsx";

type Page = "screens" | "sheets" | "cgear" | "items" | "types" | "palettes" | "shinies";

export function GraphicsEditor({ constants }: ToolProps) {
  const [page, setPage] = useState<Page>("screens");
  const [requested, setRequested] = useState<{ path: string } | undefined>();
  const [itemsSeen, setItemsSeen] = useState(false);
  const [typesSeen, setTypesSeen] = useState(false);
  const [cgearSeen, setCgearSeen] = useState(false);
  // A link from another editor (#tool/graphics?page=cgear&target=map_roamers) opens a page, and the C-Gear page a target
  const params = useToolParams("graphics");
  const [cgearTarget, setCgearTarget] = useState<{ name: string } | undefined>();
  useEffect(() => {
    // #tool/graphics?page=palettes&path=res/... opens a palette (the Pokémon Editor's Shiny variants), page=shinies the Shinies
    const path = params.get("path");
    if (params.get("page") === "palettes" && path) { setRequested({ path }); setPage("palettes"); return; }
    if (params.get("page") === "shinies") { setPage("shinies"); return; }
    if (params.get("page") !== "cgear") return;
    setPage("cgear");
    setCgearSeen(true);
    const target = params.get("target");
    if (target) setCgearTarget({ name: target });
  }, [params]);
  return (
    <div className="gfx-editor">
      <nav className="gfx-pages view-switch">
        <button className={page === "screens" ? "active" : ""} onClick={() => setPage("screens")}>Screens</button>
        <button className={page === "sheets" ? "active" : ""} onClick={() => setPage("sheets")}>Sprite sheets</button>
        <button className={page === "cgear" ? "active" : ""} onClick={() => { setPage("cgear"); setCgearSeen(true); }}>C-Gear</button>
        <button className={page === "items" ? "active" : ""} onClick={() => { setPage("items"); setItemsSeen(true); }}>Item icons</button>
        <button className={page === "types" ? "active" : ""} onClick={() => { setPage("types"); setTypesSeen(true); }}>Type icons</button>
        <button className={page === "palettes" ? "active" : ""} onClick={() => setPage("palettes")}>Palettes</button>
        <button className={page === "shinies" ? "active" : ""} onClick={() => setPage("shinies")}>Shinies</button>
      </nav>
      {/* These stay mounted, so a page keeps its work while another is shown */}
      <div className={`gfx-page${page === "screens" ? "" : " hidden"}`}>
        <ScreensPage onOpenPalette={(path) => { setRequested({ path }); setPage("palettes"); }} />
      </div>
      <div className={`gfx-page${page === "sheets" ? "" : " hidden"}`}>
        <SpriteSheetsPage />
      </div>
      {cgearSeen && (
        <div className={`gfx-page${page === "cgear" ? "" : " hidden"}`}>
          <CGearArtPage requested={cgearTarget} />
        </div>
      )}
      {/* Read when first shown (the list takes the build's Python a moment), then kept */}
      {itemsSeen && (
        <div className={`gfx-page${page === "items" ? "" : " hidden"}`}>
          <ItemIconsPage />
        </div>
      )}
      {typesSeen && (
        <div className={`gfx-page${page === "types" ? "" : " hidden"}`}>
          <TypeIconsPage />
        </div>
      )}
      <div className={`gfx-page${page === "palettes" ? "" : " hidden"}`}>
        <PaletteEditor requested={requested} />
      </div>
      {page === "shinies" && (
        <div className="gfx-page">
          <ShiniesPage constants={constants} onOpenPalette={(path) => { setRequested({ path }); setPage("palettes"); }} />
        </div>
      )}
    </div>
  );
}
