# Field memory: the DS main arena and what the hack keeps in it (2026-11-21)

On a DS the main arena, where the game makes its heaps, begins at the end of the highest overlay in main RAM and ends
at 0x023e0000; the game takes fixed heaps from it at boot (`tools/build/check_memory.py`, `build/w2_us/memory.txt`).
Every byte that ARM9 main or overlay 12 grows moves every overlay placed after them, so the arena's start, by the same
amount: in the hack's link the chain ARM9 → overlay 12 → ... → overlay 36 → ... ends at the arena, and each module of it
"grows 0x0 bytes before the arena moves". So a byte of code, data or BSS that the hack adds to ARM9 main or overlay 12
is a byte less of arena, whether or not the Entralink run is being played. Overlay 36 (the field) is in the same chain.

## The numbers

| Build | DS arena left after the heaps | Overlay 12 |
| --- | --- | --- |
| Before (the hub shop's commit, 19a999c525) | 0x4a00, 18,944 bytes (18.5 KB) | 0x2ba40 |
| After this change | 0x5e40, 24,128 bytes (23.6 KB) | 0x2a600 (−5,184) |
| The records' step 1 (prototype doc, "Records"), over 0x5ec0 / 0x2a580 before it | 0x5320, 21,280 bytes (20.8 KB) | 0x2b120 (+2,976) |
| The Entree's menu (prototype doc, "The Entree's menu"): overlay 143 only, +12 KB | 0x5320, unchanged | 0x2b120, unchanged |
| The ranks' rewards (prototype doc): ARM9 +64 bytes, overlay 12 +1.6 KB (the ranks moved from overlay 143, the hub's NPCs, fog, form and skip), overlay 36 +0.3 KB (the item shop) | 0x4b60, 19,296 bytes (18.8 KB) | 0x2b760 (+1,600) |
| Fair discovery and debug ranks (prototype doc): overlay 12 +384 bytes (the undiscovered weighting, the debug ranks); the Records page's counts in overlay 143 | 0x49e0, 18,912 bytes (18.5 KB) | 0x2b8e0 (+384) |
| Difficulty tiers (prototype doc, "Difficulty tiers"): overlay 12 +704 bytes (the tiers' tables, the tier NPC's words, the modifiers); ARM9 main unchanged (the run state's tier in its padding); overlay 143 +320 bytes | 0x4720, 18,208 bytes (17.8 KB) | 0x2bba0 (+704) |
| Overworld sheets on the battle palettes (follower-palette-remap.md section 9): overlay 36 +288 bytes (the slots read their battle palette, normal or shiny); no BSS | 0x4600, 17,920 bytes (17.5 KB) | 0x2bba0, unchanged |
| Icons on their battle palettes, phase 1 (icon-screens.md): ARM9 main +576 bytes (the icon palette API, `paperwhite2_icon_palettes.o`, with a 32-byte colour buffer in BSS); overlay 165 +32 bytes; ROM +0.95 MB in `a/0/0/7` (no RAM: the colours are read 32 bytes at a time) | 0x43c0, 17,344 bytes (16.9 KB) | 0x2bba0, unchanged |
| Icons on their battle palettes, phase 3, the Pokédex (icon-screens.md section 4): ARM9 main +0xe0 bytes (the shared extended-palette helpers, `paperwhite2_icon_ext.o`); overlays 299 +0.6 KB, 303 +0.5 KB and 298 (Evo, Area) a few hundred bytes, none of which moves the arena; the list's heap +3.1 KB, the Habitat list's +2 KB (+2 KB while an icon converts); main OBJ VRAM +16 KB on the list (71 KB still free) and +30 KB on the Habitat list (35 KB free); bank G as main OBJ extended palette while either list is open; Evo and Area no VRAM change | 0x42a0, 17,056 bytes (16.7 KB) | 0x2bba0, unchanged |
| Icons on their battle palettes, phase 2, the PC box (icon-screens.md section 3): ARM9 main +36 bytes (`PaperWhite2_ReadIconColoursOfPkm`, 64 with alignment); overlay 255 +0.6 KB, which doesn't move the arena; the box's work +6.6 KB of its own 512 KB heap; main OBJ VRAM +18 KB (34 KB still free) and bank G as OBJ extended palette while the box is open | 0x4380, 17,280 bytes (16.9 KB) | 0x2bba0, unchanged |
| Icons on their battle palettes, phase 4, the row screens (icon-screens.md section 5): no ARM9 main code; overlay 168 +0x20 (the battle command screen's icons) and overlay 169 +0x20 (their shininess), which are in the battle's chain that ends at the arena; the other screens' overlays (87, 197, 271, 280, 287, 288, 306, 313, 322, 325) grow by tens of bytes each without moving it; no heap or VRAM change (rows only) | 0x4260, 16,992 bytes (16.6 KB) | 0x2bba0, unchanged |
| Icons on their battle palettes, phase 5 (icon-screens.md section 8, wireless-shells.md): overlay 36 +0x20 (the PWT's team choice, in the arena's chain); overlay 303 +320 bytes (the DexNav: its work +1.1 KB of its heap, sub BG VRAM +18 KB, bank H while open) and 259 (the Xtransceiver) without moving it; the wireless shells drop most of overlays 171, 173, 180, 199 and 290, and overlay 290, the highest in main RAM, ends 0x13a0 lower, so the arena starts that much earlier | 0x55e0, 21,984 bytes (21.5 KB) | 0x2bba0, unchanged |
| Icons on their battle palettes, phase 6, the sweep (icon-screens.md section 9): overlay 268 +0.4 KB of code and data and +392 bytes of BSS (the Battle Recorder video screen's 8bpp icons and their colours), overlay 197 a few dozen bytes (an opened Wonder Card's icon colours), overlay 332 −32 bytes (the Dream Radar shell), none of them in the arena's chain; no heap change (each video icon's 2 KB of 8bpp characters (two frames) replaces its 1 KB of 4bpp ones in main OBJ VRAM, +12 KB for 12, in bank B's 128 KB); bank G as main OBJ extended palette while the video's icons show | 0x55e0, unchanged | 0x2bba0, unchanged |
| Roaming legendaries, phase 1 (roaming-legendaries.md section 10): overlay 12 +3.4 KB (the core `paperwhite2_roamers.o` 2.3 KB with its 0.3 KB of route and roamer tables, the debug menu's roamer actions 0.9 KB, the hooks), overlay 36 +0.5 KB (the roll and the battle's Pokémon, the hooks); no BSS, no heap; the save's World Trade block, which the GTS shell leaves unused | 0x46c0, 18,112 bytes (17.7 KB) | 0x2c8c0 (+3,360) |
| Harsh sun and the dry thunderstorm (harsh-sun.md section 13, plugins.md): overlay 36 +0x400 (the shimmer and flare, 0xd0 of BSS with the shimmer's table, the hooks), overlay 75 +0.6 KB and overlay 76 +0.4 KB (both in the arena's chain after overlay 36), ARM9 main +0x20, overlay 12 +0x20; no heap but the lens flare's model and animations on the field heap while harsh sun shows it | 0x4060, 16,480 bytes (16.1 KB) | 0x2c8e0 (+32) |
| The C-Gear's Pocket page (plugins.md, C-Gear, Pocket; design/cgear.md), over 0x3c60 before it: overlay 12 +0xc0 (the item-use and bag-on-item params in `event_field_proclink.c`, the direct shortcut's hook), overlay 36 +0x60 (Pocket's dispatch in `field_subscreen.c`); Pocket in overlay 84 (the beacon view's, a shell now), 0x3120 with its own host and bars from overlay 83's end, so the slot's top is now overlay 79's (0x4220, 0x200 under the beacon view's 0x4420): the arena gained; `HEAPID_FIELD_MENU` free on Pocket 32.9 KB with 18 items and the placeholders, 13.9 KB at the least while changing from Home | 0x3d40, 15,680 bytes (15.3 KB) | 0x2caa0 (+0xc0) |
| The C-Gear's Map page in its own overlay, connectors and roamer icons (plugins.md, C-Gear, Map, 2026-12-04), over 0x3b40 before it: Map moved from overlay 84 to 85 (the Funfest mission view's, a shell), 84 0x3dc0 → 0x3380 and 85 0x2c20 → 0x2400, both from 0x022222c0 under the slot's top (overlay 79's, 0x43c0); overlay 36 unchanged (the pages' dispatch a table now, 4 bytes smaller); overlay 12 +0x80 (the visited places' zones and their search, for the connectors) | 0x3ac0, 15,040 bytes (14.7 KB) | 0x2cba0 (+0x80) |
| The C-Gear's page changes' heap (plugins.md, C-Gear, "Changing pages' heap"; design/cgear.md, "The page changes' heap", 2026-12-04), over 0x3ac0 before it: the swap keeps only the two pieces' tiles (read again at its end) and Home's actor unit is 39, not 84; overlays 79, 82, 84 and 85 +0x40 each, and overlay 79 is the touch screen slot's top (0x02226100 → 0x02226140); `HEAPID_FIELD_MENU` at its least in a page change 3,168 bytes before (Home to Map), 9,432 after (DexNav to Map), on Home at rest 17,080 → 27,340 | 0x3a80, 14,976 bytes (14.6 KB) | unchanged |
| The C-Gear's Party menu (plugins.md, C-Gear, "Party's menu"; design/cgear.md, "Party's menu", 2026-12-05), over 0x3a80 before it: overlay 12 +0x80 (the bag's Give, the mail's view and the Town Map's fly params in `event_field_proclink.c`); Party moved to overlay 85 (0x3640, its own host and bars) and Map to 82 beside the DexNav (0x3e80), 84 0x3420, all under overlay 79's top (0x022261c0); overlay 165 +0x20 (`cgearGive`), outside the chain; `HEAPID_FIELD_MENU` on Party at rest 21,336 free (22,184), with its menu open 15,288, the page changes as before (the least 9,432, DexNav to Map) | 0x3a00, 14,848 bytes (14.5 KB) | 0x2cc20 (+0x80) |
| The C-Gear's Party, round 4 (plugins.md, C-Gear, "Party, round 4"; items.md, "RESTORE"), over 0x3600 before it: overlay 12 +0x3c0 (RESTORE, `paperwhite2_party_restore.o`, no BSS); overlay 85 0x3fe0 → 0x4360 (the HP bar, RESTORE's button, drag to switch), 0x200 past overlay 79's end (the slot's top); overlays 79, 82 and 84 unchanged; RESTORE's list about 1 KB of `HEAPID_FIELD_MENU` while it runs | 0x3040, 12,352 bytes (12.1 KB) | 0x2d200 (+0x3c0) |
| The C-Gear's Party, round 5, and the party screen's RESTORE and drag (plugins.md, C-Gear, "Party, round 5"; "The party screen: RESTORE and drag to switch"), over 0x3040 before it: overlay 36 +0x40 (the follower's switch to a new lead); overlay 85 0x4360 → 0x4480 (the press's look, the empty dragged slot, the lead's request, the bold level's font), 0x300 past overlay 79's end; overlay 165 +0x420, outside the chain; `HEAPID_FIELD_MENU` on Party at rest 19,664 free, with a menu 14,912, the least 12,872 | 0x2ee0, 12,000 bytes (11.7 KB) | 0x2d200, unchanged |
| The follower's lag on a switch (following-pokemon.md, "Performance", 2026-12-07), over 0x2980 before it: overlay 36 +0x320 (the effects' VBlank uploads, `FollowingEffects_PrepareNext`, `SelectFollower`'s cache with 0x48 of BSS), overlay 85 +0x80 (the Party slots' kept level); no heap or VRAM change | 0x25e0, 9,696 bytes (9.5 KB) | 0x2d2c0, unchanged |
| The C-Gear Party page's menu and reorder (following-pokemon.md, "Performance: the C-Gear Party page's menu and reorder", 2026-12-08): ARM9 main +0x80 (`GFL_FontPreloadGlyphs`), overlay 85 +0x280 (the kept menu and labels, the icons' swap, the slots' tiles in the VBlank; Party's copies of the host and bars without `DrawPiece` and `CGearPage_Format`); the page's heap at its least (RESTORE with the menu open) 11,988 -> 9,656 bytes free, at rest 19,188 -> 15,884 (the page font's glyphs ' ' to 'Z', 1,652); no VRAM change | 0x22e0, 8,928 bytes (8.7 KB) | 0x2d2c0, unchanged |
| The follower on rapid lead swaps (following-pokemon.md, "Rapid lead swaps"), over 0x2ee0 before it: overlay 36 +0x60 (`sLeadWanted`, `sCycleOut` and their checks in `UpdateBefore`) | 0x2e80, 11,904 bytes (11.6 KB) | 0x2d200, unchanged (with the visited-places fix merged the same day: 0x2e60, 11,872 bytes) |
| The C-Gear Map's visited places only in their own zones (plugins.md, C-Gear, "Visited only in a place's own zones"), over 0x2ee0 before it: overlay 12 +0x20 (`Roamers_MarkVisited`'s place name check) | 0x2ec0, 11,968 bytes (11.7 KB) | 0x2d240 (+0x20) |
| The C-Gear's X focus, pass 2b (plugins.md, C-Gear, "The X focus, pass 2b"; design/cgear.md), over 0x35c0 before it: overlay 36 +0xa0 (the follower switch under the focus: `IsCGearFocused`, the scene's switching flag), overlay 79 -0xe0 (Home's `FOLLOWER_SWITCH_*` path removed), the slot's top; overlays 82 (0x4320) and 84 (0x3b80) unchanged and 85 (0x3fe0) under 79's end by 0x180; no heap | 0x3600, 13,824 bytes (13.5 KB) | 0x2ce40, unchanged |
| The C-Gear's X focus, pass 2 (plugins.md, C-Gear, "The X focus, pass 2"; design/cgear.md), over 0x3700 before it: overlay 79 +0x140 (Home's side button fade and the follower switch while focused), which is the slot's top; overlays 82 (0x4320), 84 (0x3b80) and 85 (0x3fe0) under it; `HEAPID_FIELD_MENU` least 9,432 free and 8,076 the largest block (the page changes, unchanged), Party with a menu focused 15,816 | 0x35c0, 13,760 bytes (13.4 KB) | 0x2ce40, unchanged |
| The C-Gear's X focus, first pass, and the battery's reworked dots (plugins.md, C-Gear, "The X focus"; design/cgear.md, "The X focus", 2026-12-06), over 0x3de0 before it: overlay 12 +0x240 (the focus's event, the nearest-control search, 6 bytes of BSS: each page's last highlight and the app's cancel), overlay 36 +0xa0 (the X's hook, the touch screen's focus state, `FieldMenu_HasItem`), overlay 79 0x4300 → 0x4700 (Home's highlight, keys and pulse 0x3c0, the battery's dots 0x40), which is the slot's top; 82, 84 and 85 +0x80 under it; `HEAPID_FIELD_MENU` unchanged (Home 27,336 free focused and not; the focused change to DexNav's least 9,572, as before) | 0x3700, 14,080 bytes (13.8 KB) | 0x2ce40 (+0x240) |
| The C-Gear's whole-page art and loading screen (plugins.md, C-Gear, Pages; design/cgear.md, "Changing pages"), over 0x3cc0 before it (the pages' small font, `GFL_FontCreateWithMaps`, had taken ARM9 main +0xa0 from 0x3d60): overlay 36 +0x60 (`FieldSubscreen_ChangeCGearPage`, the no-wipe change), in the arena's chain; overlay 79 0x3d00 → 0x4080 and overlay 82 0x3140 → 0x3780, both under the touch screen slot's top (0x4420), so neither moves the arena; `HEAPID_FIELD_MENU` free with the placeholders Home 18.8 KB, DexNav 24.4 KB, Party 25.2 KB (13.3, 14.8 and 19.3 KB with every art at its budget; the least during a change 6.3 KB) | 0x3c60, 15,456 bytes (15.1 KB) | 0x2c9e0, unchanged |
| The C-Gear's pages (plugins.md, C-Gear, Pages; design/cgear.md), over 0x3e20 before it: overlay 12 +0x80 (the summary's slot and the Pokédex page from the field, the event with a param), overlay 36 +0x40 (the page's dispatch, the ringing's call gone); overlay 79 +2.1 KB (Home's bars, 0x3ca0) and overlay 82 0x1280 → 0x2da0 (the pages, the Union Room's shell), both under the touch screen slot's top, so neither moves the arena; `HEAPID_FIELD_MENU` free: Home 17.7 KB, DexNav 22.2 KB, Party 29.3 KB | 0x3d60, 15,712 bytes (15.3 KB) | 0x2c9e0 (+128) |
| Encounter chains (plugins.md, Encounter chains), over 0x4040 before it: ARM9 main +0x180 (`paperwhite2_encounter_chain.o` with its 4 bytes of BSS, the hidden ability's roll), overlay 12 +0x80 (the battle's end, the debug menu's action), overlay 36 +0x20 (the hooks); overlay 303 a few dozen bytes (the DexNav's line) without moving it; no heap | 0x3e20, 15,904 bytes (15.5 KB) | 0x2c960 (+128) |
| The debug tools trimmed (plugins.md, Debug menu, Crash report, Release builds; 2026-12-08), over 0x22e0 (8,928 bytes) before it: the crash report's code check gone (`sCodeSums` 5.6 KB of BSS, its code, the overlay loader's count), the Entralink records' readout and the Pokédex submenu gone; ARM9 main 0x157960 → 0x155ee0 (−6,784), overlay 36 unchanged | 0x4460, 17,504 bytes (17.1 KB) | 0x2cbc0 (−1,792) |
| The same as a release build (`--release` or `{"debugBuild": false}`): no `PAPERWHITE2_DEBUG_MENU`, so no debug menu, crash report, flag watch, Memory readout or their callees; ARM9 main 0x154cc0 (−11,424 from before), overlay 36 0x827c0 (−1,568) | 0x81c0, 33,216 bytes (32.4 KB) | 0x2a6a0 (−11,296 from before) |
| The final wireless pass, round 1 (design/wireless-shells.md, "The final pass, round 1", 2026-12-08), over 0x4460 (17,504 bytes) before it: overlay 36 0x82de0 → 0x7de20 (−0x4fc0: the IR menu, the wireless group menu, the Funfest mission display, the Union Room's chat, the link's field actors, the Wi-Fi script commands), overlay 12 0x2cbc0 → 0x2a040 (−0x2b80: the IR event, the link's players, the beacons' sending and search, the IR and beacon deliveries, the Colosseum's battle event), ARM9 main −0x180 (Game Sync Settings a shell, the boot's Wi-Fi start); `HEAPID_USER` +40,592 bytes free (no 40 KB network heap): the field 110,696 → 151,288; the release build 0x81c0 → 0xfe80 (65,152 bytes) | 0xc120, 49,440 bytes (48.3 KB) | 0x2a040 (−0x2b80) |
| The final wireless pass, round 2 (design/wireless-shells.md, "The final pass, round 2", 2026-12-08), over 0xc120 (49,440 bytes) before it: ARM9 main 0x155d60 → 0x144100 (−0x11c60, 72,800: DWC's Wi-Fi setup and backup, the NVRAM, WM, the game's network and its icon, the Wi-Fi beacon scan, all stubs for the wireless overlays; the beacons' receiving), overlay 12 0x2a040 → 0x29700 (−0x940: the Battle Subway's link, the musical's link commands); no heap changes (`HEAPID_USER` free the same); the release build 0xfe80 → 0x22400 (140,288 bytes) | 0x1e6c0, 124,608 bytes (121.7 KB) | 0x29700 (−0x940) |
| Unused follower code removed, and the C-Gear's Party and Pocket pages at the slot's start (plugins.md, Memory, "The original's layout is kept"; design/cgear.md, "The pages at the slot's start", 2026-12-08), over 0xc120 before it: overlay 36 0x7de20 → 0x7d600 (−0x820: seven of the render math's depth corrections, the trail's suppression counts and `FollowingTrail_Push`, the party's L and R cycle, `FollowingEffects_IsRecalling`); overlays 84 and 85 placed as overlay 79 is (`PLACED_AS` in `tools/build/plugin_lcf.py`), 0x600 lower, so the chain 85 → 94 → 285 → 287 → 290 ends 0x600 lower | 0xcf40, 53,056 bytes (51.8 KB) | 0x2a040, unchanged |
| Both of the above together (the wireless pass's round 2 and the follower cleanup, merged): the debug build; the release build 0x23200 (143,872 bytes) | 0x1f4e0, 128,224 bytes (125.2 KB) | 0x29700 |
| The radar chart renderer in ARM9 main (`paperwhite2_radar_chart.c`, 2026-12-15; the bag's berry chart uses it, and the summary's stats and the C-Gear's berry page will), over 0x1f440 before it: ARM9 main +0x5e0 (1,504 bytes) | 0x1ee60, 126,560 bytes (123.6 KB) | |
| The interaction menu, phase 1 (plugins.md, Pokémon interaction menu, 2026-12-16), over 0x1ee60 before it: ARM9 main (the berry strengths moved from overlay 142, the species' flavours, the area's memory, 0.2 KB of BSS) and overlay 12 (the command and menu) together +0xd00 (3,328 bytes) | 0x1e160, 123,232 bytes (120.3 KB) | |
| The C-Gear's berry page (plugins.md, "The C-Gear's berry page"; design/cgear.md, "The berry page", 2026-12-16), over 0x1dfc0 before it (the interaction menu's phase 2 part 1 took 0x1a0: the request in main, the save's bits): overlays 79 and 85, the touch screen slot's top, 0x4820 → 0x59c0 and 0x59a0 (+0x11a0: the berry page's copy in each page overlay, Home's hooks), 82 0x54a0 and 84 0x4fc0 under them; ARM9 main +0x40 (`PaperWhite2_Interact_GetSpeciesFlavours`, `RadarChart_DrawArea`); no BSS; `HEAPID_FIELDMAP` 64 KB while it shows (328 KB free before it on Route 19), `HEAPID_FIELD_MENU` untouched | 0x1cde0, 118,240 bytes (115.5 KB) | |
| The C-Gear's berry page's follow-ups (plugins.md, "The C-Gear's berry page", 2026-12-17: the grid's dots, the layout, the user's art, the pace), over 0x1cde0 before it: ARM9 main +0xaa0 (2,720 bytes: the radar chart's cache, `RadarChart_CreateCache`, `_FillCache`, `_DrawCached`, with its hot helpers `static inline`, 0x350 of it, for a fill about a third faster; `RadarChart_DrawArea` gone); overlays 79 and 85, the slot's top, 0x59c0 → 0x61c0 (+0x800: the background and berry layers, the text drawn a glyph row at a time, the tiles packed once each), 82 0x5cc0 and 84 0x57c0 under them; no BSS; `HEAPID_FIELDMAP` 98 KB while it shows (63 KB before, measured the same way), 15 KB more for a moment with the user's art | 0x1bb40, 113,472 bytes (110.8 KB) | |
| The interaction menu's hexagons (plugins.md, Pokémon interaction menu, "The art", 2026-12-18), over 0x1bb40 before it: overlay 12 +0x900 (2,304 bytes: the sprites, the looks' colour mixing, the lists' frameless text); the art itself (5.8 KB) is the item graphics archive's last member, read into the field heap while the menu opens and freed; 6 KB of main OBJ VRAM and sprite palette rows 5-8, BG palette row 7, while the menu is open | 0x1b240, 111,168 bytes (108.6 KB) | 0x2a9a0 |
| The hexagons' second round (the same day): overlay 12 +0x360 (the lists' rows before and after, arrows, shadow, the C-Gear's timing), overlay 36 +0x20 (the BG2 helpers) | 0x1aec0, 110,272 bytes (107.7 KB) | 0x2ad00 |
| The hexagons' third round (the same day): the list's shadow as a 3D oval, overlay 36 +0x360 (`paperwhite2_screen_shadow.c`, its hook), the BG2 shadow's helpers gone; overlay 12 −0x80; 4 KB of texture VRAM while a list shows | 0x1abe0, 109,536 bytes (107.0 KB) | 0x2ac80 |

The species' table also grew (the follower sprites let 597 species in instead of 523, and each row has a byte for the
female's sprite): kept in overlay 12 it would have cost 7.2 KB there, 2 KB more than before, so the arena would have
fallen to about 16.5 KB.

## The audit: the hack's objects in the modules that sit under the arena

Sizes from the hack build's map (`build/w2_us/arm9.o.xMAP`, the symbols of each `paperwhite2_*.o` summed by section),
before the move. Hooks inside original files (`#ifdef PAPERWHITE2`) aren't counted.

**ARM9 main**, 48.2 KB: code 18.3 KB, rodata 2.7 KB, data 0.2 KB, BSS 27.0 KB.

| Object | Size | What |
| --- | --- | --- |
| `paperwhite2_encounters.o` | 11.3 KB (BSS 8.1) | the wild encounters' runtime: `sBlock` 4 KB, `sOutbreaks` 1.8 KB, `sSpeciesOverworld` 1 KB, used in every field |
| `paperwhite2_crash_watch.o` | 7.3 KB (BSS 5.6) | the debug builds' crash report (`sCodeSums` 5.6 KB, the code check's, gone on 2026-12-08); `PAPERWHITE2_DEBUG_MENU` only |
| `paperwhite2_pokedex_save.o` | 5.6 KB (BSS 3.4) | the Pokédex's save (`sPalPadFriendList` 3.4 KB) |
| `paperwhite2_entralink_run_state.o` | 3.2 KB (BSS 2.9) | the run's state (`sRunState` 376 B) and its bag (`sRunBag` 2.5 KB) |
| `paperwhite2_entralink_run_party.o` | 3.2 KB (BSS 1.9) | the run's team (`sRunParty` 1.3 KB, `sSwaps` 512 B) |
| `paperwhite2_flag_watch.o` | 2.7 KB (BSS 2.0) | the debug menu's flag watch; `PAPERWHITE2_DEBUG_MENU` only |
| `paperwhite2_entralink_progress.o` | 2.4 KB (BSS 2.1) | the forest's original data for its old code (`sOldForest` 2.1 KB) |
| `paperwhite2_conditions.o` | 1.8 KB | the conditions' code |
| `paperwhite2_entralink_buffs.o` | 1.7 KB (rodata 0.9) | the buffs' values (`sValues` 856 B), read in battle |
| `paperwhite2_entralink_random_room.o` | 0.5 KB (BSS) | the random room made, kept through its battle |
| 22 others | 8.3 KB | under 1 KB each |

**Overlay 12** (the field's script commands), 53.5 KB: code 38.3 KB, rodata 14.5 KB, data 0.5 KB, BSS 0.2 KB.

| Object | Size | What |
| --- | --- | --- |
| `paperwhite2_entralink_run.o` | 13.1 KB (rodata 3.1) | the run's code and room tables (`sNpcs` 1.1 KB, `sEnemies` 650 B, `sClearings` 544 B, `sRooms` 280 B) |
| `paperwhite2_debug_commands.o` | 7.6 KB | the debug menu's commands; `PAPERWHITE2_DEBUG_MENU` only |
| `paperwhite2_entralink_random_rooms.o` | 7.2 KB (rodata 5.3) | random rooms: **the species' table, 5.2 KB, moved** |
| `paperwhite2_entralink_buff_offers.o` | 6.8 KB (rodata 2.6) | offers and the shops: `sBuffs` 1.9 KB, `sTeamMoves` 386 B, `sTeamAbilities` 98 B |
| `paperwhite2_wonder_trade.o` | 6.2 KB (rodata 2.9) | Wonder Trade: `sPreEvolutions` 1.4 KB, `sLeastLevels` 692 B, `sItems` 368 B |
| `paperwhite2_spawns.o` | 3.1 KB | the zones' NPC conditions |
| `paperwhite2_pokemon_center_commands.o` | 2.5 KB | the Pokémon Center's commands |
| `paperwhite2_entralink_reserve.o` | 1.6 KB | the Reserve Box |
| `paperwhite2_entralink_ambients.o` | 1.0 KB | room ambients |
| `paperwhite2_entralink_hub_shop.o` | 1.0 KB | the hub shop |
| 12 others | 3.4 KB | under 1 KB each |

**Overlay 36** (the field), 109.3 KB of the hack's: code 80.8 KB, BSS 26.6 KB (the follower's interactions 8.9 KB,
ambients 5.7 KB, the follower's field 4.6 KB, its dialogue 4.1 KB). The Following Pokémon runtime, out of this audit's
scope; `following-pokemon.md` has its memory.

## What moved: the random rooms' species table

`tools/paperwhite2/entralink_random.py archive` adds it to the model table's archive (a/0/4/7, `HACK_ARCHIVE_MEMBERS`
in `configure.py`) after the run's markers and item icons, as member `ENTRALINK_RANDOM_SPECIES_FILE` (59 today; the
header gives the number, and the tool refuses an archive whose member count isn't where the run's members end). 12
bytes a species (`EntralinkRandomSpecies`), 597 species, 7,164 bytes. `EntralinkRun_MakeRandomRoom` reads it into the
event heap's tail (`GFL_ArcSysReadHeapNew`, `HEAPID_GAMEEVENT`) as it makes a room, draws from it and frees it before
returning; the count is the member's length over the row's size.

- **Heap headroom** (py-desmume, the user's save copy): the event heap is 65,480 bytes, 65,464 free in the hub and in a
  room; at the draw, inside the map change's event and with the table allocated, 40,948 free (one block), so about
  48 KB were free before it. The field heap (1.2 MB) has about 375 KB free in a run room with markers and NPCs, and
  364 KB after a battle with the offer up: the table doesn't use it.
- **Cost:** about 60 bytes of code; a read of 7 KB from the card as a random room is entered (well under a frame's
  worth of the map change's own loading).

## Candidates left

| Candidate | Size | How | Why not now |
| --- | --- | --- | --- |
| The debug tooling (`crash_watch`, `flag_watch`, `vram_stats` in main, `debug_commands` in overlay 12, the hooks) | 15.7 KB more (0x4460 → 0x81c0) | a release build (`paperwhite2.options.json`'s `debugBuild` false, or `configure.py --hack --release`, plugins.md, Release builds) | built: the code check, the records' readout and the Pokédex submenu went on 2026-12-08 (8.4 KB back); the rest stays in debug builds as the user's testing tools |
| Wonder Trade's `sPreEvolutions` and `sLeastLevels` (overlay 12) | 2.0 KB | an archive member read a few bytes at a time (`GFL_ArcSysReadRange`, no heap) in `WonderTrade_Plan` | a/0/4/7's member tool is the random rooms'; another archive, or `HACK_ARCHIVE_MEMBERS` taking a chain of tools, is a design call; the next one to do |
| The run's RAM in main: `sRunBag` 2.5 KB, `sRunParty` 1.3 KB, `sSwaps` 0.5 KB, `sOldForest` 2.1 KB, `sRunState` 0.4 KB, the random room 0.5 KB | 7.3 KB BSS | a heap allocation for a run's length | it must outlive battles, field reloads and the save's writes; the event heap is per event, the field heap goes with the field at every battle; a heap that lasts (HEAPID_GAMESYSTEM) needs its headroom measured over a whole run, and any mistake loses the run |
| The run's room tables (`sNpcs`, `sEnemies`, `sClearings`, `sRooms`, `sBattles`, `sItems`) | 3.0 KB | members read for a run | read by pointer all through a run (`EntralinkRun_GetNpc` and the rest): a copy for the run would cost a heap the same, so only the 3 KB outside a run would come back |
| The buffs' catalogue `sBuffs` (overlay 12) | 1.9 KB | members | `EntralinkBuffs_GetBuff` hands out pointers to it to the offers, shops, viewer and text; same as the room tables |
| Team-aware offers' `sTeamMoves`, `sTeamAbilities` | 0.5 KB | a member read at the offer | small |
| Wild encounters' BSS in main (`sBlock`, `sOutbreaks`, `sSpeciesOverworld`) | 6.9 KB | | used in every field, not run-only |

## Risks avoided

- Nothing new on the field heap or in the battle's memory: the table is on the event heap's tail only inside the
  function that makes the room, freed before it returns (no other allocation of it outlives it), with 40 KB to spare.
- Nothing that is read by pointer across a run was moved (room tables, the buffs' catalogue, the run's state).
- The archive keeps every member's number: the table is appended after the run's members (followers 0-23, markers and
  icons from 24), and a/0/4/7's member 0 (the model table), which the game reads at offsets, is unchanged.
