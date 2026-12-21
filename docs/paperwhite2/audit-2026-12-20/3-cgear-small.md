# Review 3: C-Gear pages (ov079/082/084/085) and small overlays (ov075, 137, 140, 142, 143, 162, 165, 207, 255, 268, 299)

This is a read-only review. I read the following in full myself: cgear_pages.c, cgear_bars.c, cgear_map.c, cgear_dexnav.c, the overlay wrapper files, harsh_sun, join_avenue, following_options, berry_chart, boot_screen, shiny_candy, pokelist_field_moves, pstatus_pokedex, box2_pokedex, box_icons, br_record_icons and pokedex_list_icons, plus the Entree menu's screen loading.

Two helper reviews covered the rest. cgear_party.c was read by one helper; cgear_pocket.c and cgear_berry_page.c by another. I re-checked the key lines of every finding I kept from them.

Checked and clean, with no stack (DTCM) buffer given to DMA:
- Every GXS_Load* source is heap or static and flushed first.
- ClActSys_WriteCharData, GFL_BGSysUploadStdPalette and IconExt_Upload flush their sources themselves.
- Every page Create has a matching Free.
- harsh_sun's motes buffer is static, and its upload is immediate.

## Bugs

1. **The berry page's chart reads and writes one row before its cache for a spicy strength of 40 (the Enigma Berry).** Confidence: high on the arithmetic, medium on what shows on screen.
   - Where: `src/paperwhite2/ov082/paperwhite2_cgear_berry_page.c:912-929` (shapeBox), :937 (`RadarChart_DrawCached`), and `paperwhite2_radar_chart.c:515-517`.
   - Cause: strength 40 gives step 4, so `sScale[4]` = 1000 and the length is `RADIUS*8`. Axis 0 points straight up, so the corner's y is -32. Subtracting `SHAPE_MARGIN` (2) makes `shapeBox[1]` -34. The cache only reaches ±`CHART_REACH` (33), and the box is never clamped to it.
   - Effect: `DrawCached` reads `cache->pixels[(-34+33)*size]` and `cache->rowSampled[-1]`. The record pointer then comes from a junk byte, so stray pixels may be drawn.
   - Failure case: highlight the Enigma Berry in the interaction menu's berry list. `res/paperwhite2/berry_flavours.json:63` has spicy 40.
   - The other strength-40 berries lie on axes 1-4 and stay within ±33.
   - Fix: clamp shapeBox to ±CHART_REACH.

2. **DexNav: two "?" icons on the BG rows share one canvas.** Confidence: medium. It needs a page whose first 16 icons are all seen and whose 17th and 18th are both unseen.
   - Where: `src/paperwhite2/ov082/paperwhite2_cgear_dexnav.c:535-556` (FindRow) and :608-623 (LoadCell's BG branch).
   - Cause: `FindRow` gives an unseen cell the row of an earlier unseen cell, even when that row is a BG row (16 or more). `LoadCell` then reuses canvas `row-16`, which already belongs to the earlier cell. It moves that canvas to the new cell and redraws it with a different `x % 8`.
   - Failure case:
     - Cells 0-15 are seen. Cell 16 is unseen and gets row 16, canvas 0. Cell 17 is unseen and shares row 16, so canvas 0 moves to cell 17.
     - Cell 16's screen cells still point at canvas 0's characters, now drawn 4 pixels off: x 164 % 8 = 4 against x 200 % 8 = 0. Cell 16 shows a cut, shifted "?".
     - `iconCanvasCells[0]` now says 17, so `ResetGrid` (:510-517) clears only cell 17's area. Cell 16's 5×4 BG cells stay on screen after a page or method change.

3. **Pocket has the same shared-canvas bug, for items that share a palette file.** Confidence: medium (seen by the helper, and I confirmed the code).
   - Where: `src/paperwhite2/ov084/paperwhite2_cgear_pocket.c:757-781` (FindRow) and :830-847 (LoadIcon's BG branch).
   - Failure case: a page of 18 items where slots 0-15 use 16 different palettes and slots 16 and 17 share one. TMs of the same type do this.
   - The 17th icon is lost or misdrawn, and `iconCanvasSlots` is overwritten.
   - Fix, for 2 and 3: when the shared row is a BG row, give the icon a canvas of its own (or never share BG rows).

4. **Party: its VBlank keeps rewriting BG palette row 9 while the loading screen is up.** Confidence: medium.
   - Where: `src/paperwhite2/ov085/paperwhite2_cgear_party.c:607-610` with `src/paperwhite2/ov082/paperwhite2_cgear_pages.c:363-366` and :562-569.
   - Cause:
     - `CGearParty_VBlank` runs whenever `pages->visible` is true, which includes during a page change.
     - With the X focus on, Party always has a hovered slot (`:1987-1991`), and its `else if (state != SLOTS || hovered < SLOT_COUNT)` branch writes the selected look to row `CGEAR_PAGE_ROW_PANELS+1` = 9 every VBlank.
     - Row 9 is one of the loading screen's status-icon rows, 8-11 (`CGearSwap_VBlank` loads them once).
     - `CGearParty_IsBusy` doesn't cover hovering in the SLOTS state, so L, R or START (focused) can start a change.
   - Failure case: press X on Party, then R. Any status icon in row 9 shows the slot's pulsing colours for as long as the next page loads.
   - Fix: skip the page's VBlank work while `pages->swap != NULL`.

5. **Party: a menu label's characters can land on the clock's.** Confidence: low-medium. It depends on the menu piece's tile count, which needs a build to check.
   - Where: `src/paperwhite2/ov085/paperwhite2_cgear_party.c:1333-1336`.
   - Cause: the jump to the loading screen's characters only happens when `nextChar < CGEAR_SWAP_CLOCK_FIRST_CHAR (662)` and the label would cross 662.
   - Failure case: an allocation ends exactly at 662. The next label then starts at 662-685, the status bar clock's characters on Party, and overwrites the clock until its next minute.
   - Fix: also jump when `nextChar` is in [662, 686).

6. **Party: changing only a Pokémon's form doesn't reload its icon.** Confidence: medium (helper's finding; I didn't re-trace it).
   - Where: `src/paperwhite2/ov085/paperwhite2_cgear_party.c:1927-1960`. The reload test compares species and personality only, though the icon key holds the form.
   - Failure case: TAKE the Griseous Orb from Giratina (`CGearParty_Take` calls `PokeParty_ChangeForme`, :2053). The slot keeps the Origin Forme icon until the page reloads.

7. **Party: `party->count` is read once at Create (:973) and never again.** Confidence: medium.
   - The page stays alive while events run. A Pokémon the party gains during one (a gift, an egg, a trade) gets no frame and isn't shown until the page is rebuilt (a tab change or leaving the field).
   - A Pokémon removed while the page is up leaves a slot that reads an empty `PartyPkm`.
   - I didn't check whether every such event frees the touch screen; if the field always rebuilds it, this can't happen.

8. **Low confidence or cosmetic** (helper's findings):
   - Party `:2105`: sharing HP checks HP cached up to 30 frames earlier, so a poison tick in between could underflow the giver's HP.
   - Party `:901`: a held item's mark shows for one frame before its icon after a refresh.
   - Pocket `:1071-1119`: a Repel plays both SEQ_SE_DECIDE3 (from the host) and SEQ_SE_SYS_92.
   - Entree `src/paperwhite2/ov143/paperwhite2_entree_menu.c:571, 615, 620, 653`: `rows[rowCount-1].indent = TRUE` after an `AddRow` that silently refuses at `PAGES_ROWS_MAX` (24) marks the wrong row. This is unreachable with today's row counts.

## Unfinished

- `src/paperwhite2/ov142/paperwhite2_berry_chart.c:18` says "a first look to be polished". plugins.md:3870 records a second pass (2026-12-15), so this comment is stale, or the polish is still owed.
- `src/paperwhite2/ov143/paperwhite2_entree_lists.c:33-34` says "A plain list for now; a Pokédex-like screen with art may take its place". This matches ROADMAP:33 and :172, which list the Entree screens' art as left to do.
- Entree's menu, pages and lists still use the monolith's vanilla backgrounds. See the Entree records answer below.
- `CGearPocket_Keys` (`src/paperwhite2/ov084/paperwhite2_cgear_pocket.c:914-978`) always returns FALSE and never uses `request`. The `&& CGearPocket_Keys(...)` at :1365 is dead as a return path. This is harmless but misleading.
- The DexNav's "Roamers page" (roaming-legendaries.md §11) was never built. The design moved to the Map page's icons on 2026-12-02, and the doc says so. There is no roamer code in the DexNav.
- Nothing in these overlays is marked TODO, FIXME or stub.

## Doc mismatches

- **The Map page's overlay is stale in several places.** It has been in overlay 82 since 2026-12-05, but these still say overlay 85 or 84:
  - `include/paperwhite2/cgear_pages.h:62` ("the Map page's (overlay 85)") and `:221` ("paperwhite2_cgear_map.c, overlay 85").
  - `docs/paperwhite2/plugins.md:2566` gives the path `src/paperwhite2/ov085/paperwhite2_cgear_map.c`, which doesn't exist.
  - `tools/paperwhite2/cgear_pages.py:175` (ov085 path).
  - `tools/paperwhite2/cgear_templates.py:196` (ov085) and `:333` (ov084).
  - `docs/paperwhite2/design/cgear.md:143-147` (the overlay table, e.g. "82, 0x3a40 with Party").
- **Party's character budget:** `docs/paperwhite2/design/cgear.md:145` says the six slots' canvases are 318 (53 each) and end at 571. The code and `cgear_bars.h:280` say 342 (57 each), ending at 595.
- **Drag threshold:** plugins.md's "Party, round 4" still gives `DRAG_DISTANCE` as 4. The code has 6 (`paperwhite2_cgear_party.c:259`, changed 2026-12-07).
- **Map routes struct name:** `include/paperwhite2/cgear_bars.h:174` and `cgear_pages.h:221` name the struct `CGearMapRoutes`. It is `CGearMapLines` (`cgear_pages.h:268-284`).
- **Roamer icon size:** `docs/paperwhite2/design/roaming-legendaries.md:399-401` says each roamer is a "16 by 16 icon … its trio's silhouette". The installed sheet is 24×8 with 8×8 cells (README.md:454-470). The page centres either size.
- **Party menu overlap:** Party's menu piece and labels use characters 620-661 and 686-767, the page change's own (party.c labels; the piece runs past 620). It's safe only because the menu is closed during a change. No doc mentions it, against cgear_bars.h:267-284's claim that every page ends below 620.
- **Stale file name:** `paperwhite2_cgear_dexnav.c:126` says "(paperwhite2_bars.c)". The grey copies come from `tools/paperwhite2/pokedex_area.py`, and no such file exists.

## Undocumented for reference (for the docs step)

Covered already:
- The art budgets, palettes and pieces: `res/paperwhite2/cgear/README.md`, cgear_bars.h:267-304, design/cgear.md.
- Map anchors and routes: README and the editor's Map anchors tool.
- The roamer icon rules: README:454-470 and cgear_pages.py.
- The Party menu actions: plugins.md, "Party's menu".
- The berry page's text boxes and heap: plugins.md:4017-4110 and cgear.md:1176-1260.

Only in the code (worth a reference table):
- Map page:
  - `REFRESH_FRAMES` 30: places, roamers and Fly are re-read every half second.
  - `FILLS_MAX` 28, `MINORS_MAX` 32, `MAP_ACTOR_MAX` 73.
  - OBJ palette rows: roamers 0-7, status icons 8-11, marks 12, fills 13, Fly button 14-15.
  - `CGEAR_MAP_LINES_MAX` 64 and `CGEAR_MAP_ROUTE_INDEX` 12. The route index is in the README; the max isn't.
- DexNav:
  - 18 cells a page; 16 OBJ rows plus 2 BG rows, with the "?" sharing one.
  - `CHECK_FRAMES` 30.
  - The method bar's order (Grass, Dark Grass, Surf, Fishing) and its star methods.
- Party:
  - `SLOT_COUNT` 6 and the slot geometry (`SLOT_TOP` 33, stagger 8, 13×5 cells).
  - `MENU_BUTTON_MAX` 8.
  - `PRELOADED_GLYPHS` 59: the labels are limited to ' '..'Z'.
  - The `PARTY_REQUEST` packing (`arg` is 16 bits).
  - The heap floors (only a code comment).
  - Its labels in the dexnav text bank (CGearPartyRestore, Recall, Follow).
- Pocket:
  - At most 18 items a page; icons use 16 OBJ rows plus 2 BG rows.
  - A 30-update recheck.
  - The Repel steps' yellow and red thresholds (50 and 20).
- Berry page: the per-page character pools (Home 503, DexNav 436, Party 623, Pocket 502, Map 412) and `SCALE_STEP`/`sScale`.
- Harsh sun's motes (interval, life, sizes): only in the code and design/harsh-sun.md.
- The following options row assumes `OPTION_COUNT` is 5 (rows 14-16 copied to 17-19, `paperwhite2_following_options.c:118-133`). Adding an option would need this changed; nothing documents it.

## Roamer icons answer

- **Where they show:** only on the C-Gear's **Map page** (`src/paperwhite2/ov082/paperwhite2_cgear_map.c:390-401` and :322-332). There is no DexNav roamer page; it was superseded on 2026-12-02 (roaming-legendaries.md §11).
- **Source art:** `res/paperwhite2/cgear/map_roamers.png`, an indexed PNG, **24×8 in the repo**: three 8×8 cells, the birds, the beasts and the forces of nature.
  - The tool also accepts 48×16 (16×16 cells), a cell for each roamer (72×8 or 144×16; 64×8 and 128×16 are also listed in the import), and the user's original 64×32 `roamers.png`. With the last, the import cuts the second row's 8×8 shapes into the 24×8 sheet; if that row is empty, the old 16×16 silhouettes are used.
  - Rules: `tools/paperwhite2/cgear_pages.py:173-290` (`SPRITES`, `ROAMER_ICONS`, `roamer_layout`, `roamer_rects`) and `analyse_sprites`/`pack_sprites` (:788-857).
  - The build packs each roamer as one 32×32 OBJ frame, using the Pokémon icons' 32×32 cell. The cell sits so its middle is a 16×16 cell's middle, and the page puts the frame's (7, 7) on the route's anchor.
- **Palettes:** the PNG has one 16-colour palette. Each shape is drawn in index 1; indices 2-7 hold the roamers' colours, and 8-15 are shared outlines and shading.
  - The colours are 2 Zapdos/Raikou, 3 Moltres/Entei, 4 Articuno/Suicune, 5 Tornadus, 6 Thundurus, 7 Landorus (`ROAMER_ICONS`).
  - The build makes **one OBJ palette per roamer** (8 for the 8 roamers in roamers.json): a copy of the PNG's palette with that roamer's colour copied into index 1. The page loads them to sub OBJ rows 0-7 (`ROW_ROAMERS + i`).
  - So yes, each legendary has its own palette at runtime. In the source, though, they all come from the one PNG palette, and roamers given the same index (Zapdos and Raikou, for example) are the same colour. A roamer can't have unique shading; only index 1 differs.
- **Editor, importing:** yes.
  - Graphics & Palettes → **C-Gear art** page (`editor/src/modules/palettes/CGearArtPage.tsx`) runs `tools/paperwhite2/cgear_import.py`, whose target "Map roamers" (`map_roamers`, :112-121) takes all the sizes above, cuts the 64×32 file and runs the build's checks with a preview.
  - The editor has no roamer-specific code (a grep for "roamer" in `editor/src` only finds the anchors tool and a ROM-options string). Everything goes through these generic C-Gear tools.
- **Editor, editing:** palette only.
  - The **Sprite sheets** page lists "C-Gear: Map roamers" through `cgear_pages.py list` and lets the 16 colours be edited and written back.
  - **Problem:** that entry declares the sheet as **144×16** (`SPRITES`' width and height, cgear_pages.py:189). `SpriteSheetsPage.tsx:28-31` (`sizeFits`) rejects any PNG that isn't exactly 144×16, so a new 24×8 sheet chosen there is refused with "the sheet must be 144×16", though 24×8 is the game's real size. Import new shapes through the C-Gear art page instead.
  - There is no pixel editor for the shapes; they are drawn in an external tool.
  - `ROAMER_ICONS` (which roamer gets which colour and cell) is a Python table, not editable in the editor.

## Entree records answer

The Entree's Records screen background is **still vanilla**:
- The hack's Entree menu (overlay 143, `src/paperwhite2/ov143/paperwhite2_entree_menu.c`) draws its Records and Status rows page with the monolith's own records screen: `PAGES_SCREEN_FILE 5` from `ARCID_MONOLITH` (`:464-467`, `:707`).
- The top Status screen uses member 12 (`:99`, `:189`), the lists' top info uses member 14 and the list itself member 5 again (`paperwhite2_entree_lists.c:66, 122, 167, 792`).
- `git diff w2-original --stat -- res/graphics/monolith` is empty, so all of these are the original monolith graphics.
- The hack only replaces the text (windows over the BG; `BtlMainTitle_Text_Entree*` messages) and the screens' code (the procs in place of sMonolithScreens).
- ROADMAP:33 and :172 list "the proper buff and Entree screens with the user's art" as left to do.
