# Review 5: Paper White 2 hooks in original code

Scope: 1438 `PAPERWHITE2*` conditional blocks in 315 files under src/ and include/ (excluding src/paperwhite2, include/paperwhite2).
Method: block inventory (scratchpad/blocks.json); plain w2_us `compile_all.py` (all 1878 original files compile, no warnings; the 58 failures are only src/paperwhite2 files, which plain builds don't compile); each file's text with PAPERWHITE2 undefined diffed against the file before its first hack commit (review/nopwdiff_*.diff); six partition reviews (sections A-F below). A matching ninja build was NOT run (read-only); build/w2_us/stamps/modules.ok dates from 2026-12-04.

## Summary of confirmed findings

### Bugs
- src/ov142/itemmenu.c:1151/1156, 1164/1169, ~2116, ~2130 (high that it's not the original; medium on impact): the plain build's #else runs `pocket = work->pocket;` twice: the hook copied the line before `#ifdef PAPERWHITE2` but left it in the `#else` too. Pre-hack file has it once per site. A dead duplicate store of a local likely compiles away under MWCC -O4, but the #else is no longer the original text; confirm with a matching build or delete the copy above the #ifdef / inside the #else.
- src/ov079/c_gear_sw.c ~2362-2376 (medium): CGearSw_SetPanelVisible case 4 shows ACTOR_POWER (save button) without checking whether Save is usable; where the field menu has no Save it flickers visible ~20 frames until ShowPanels hides it (touch stays gated).
- src/ov079/c_gear_sw.c ~2327-2333 (medium, cosmetic): CGearSw_BlendPanel blends rows `panel*16+0x21` for markers; with the hack's 4th/5th markers on palette rows 7-8, rows 5-6 are blended instead.

### Temporary/unfinished
- src/ov036/scrcmd_shop.c:169-173, 1267-1285 (high): Virbank City's second Mart clerk (SHOP_ID_VIRBANK_CITY 22) sells ITEM_SHINY_CANDY "for testing". Player-visible; items.md's Shiny Candy "Obtained" doesn't mention it.
- src/system/pml_item.c:302, 1200-1206 (medium): Nightmare Ball uses the Dream Ball's icon and ball "for now".

### Undocumented / uncommented hooks
- 188 code blocks have no `// Paper White 2:` comment within 12 lines; nearly all are prototypes, table entries or whole-function `#ifndef` wireless removals covered by a nearby or file-level comment. Behaviour-bearing ones without a comment: src/ov162/game_start.c:264-266 (introParam.difficulty), src/ov142/itemmenu.c:2321-2325 (openItem). Both are parts of documented features.
- plugins.md "Wild encounters" doesn't list src/ov036/field_encount.c (encounters.md does); the `count < pokeCount` rule at field_encount.c:227-245 (a Repel that keeps one Pokémon away turns a double into a single) isn't documented anywhere.

### Doc mismatches
- plugins.md:463, 473, 491: `Debug` script command is 0x2fa; the code (scrcmd_vm.c, script_sys.c, field_commands.json, field_script.inc) has Interact at 0x2fa and Debug at 0x2fb; the list at 459-463 omits Interact (plugins.md:1453, 3976 are right).
- plugins.md:678-681: calendar zones capped at 24 (CALENDAR_ZONE_MAX); in hack builds the cap is 179 and Calendar_Preload reads the count (design/weather-editor.md is right).
- plugins.md:4375, design/moves-and-abilities.md:885, include/constants/battle.h:191-192: say 38 conditions; include/battle/btl_pokeparam.h:105 has CONDITION_ID_COUNT 39 (Syrup 37, Frostbite 38); plugins.md lists only Syrup in sConditionsAdded.
- plugins.md "The party screen": drag starts after 4 px; src/ov165/plist_sys.c:2984 PLIST_DRAG_DISTANCE 6.
- plugins.md "Pokédex shortcuts": INFO button at x 84-115 in one place, 74-106 in another; code has BUTTON_X 74.
- design/form-evolutions.md:62 (and 159, 196): TV doctor "form-aware: No"; local_tvt_person_doctor.c:386-391 calls PaperWhite2_GetFormEvolution.
- plugins.md ~4271 "Save expansion" Bounds: says POKEDEX_SPECIES_MAX is 649 until new species exist; the Applin line exists.
- plugins.md "Pokédex (in progress)" step 1: "three checks in pokedex_info.c"; it now has ~35 blocks.
- plugins.md:3048: save button "in its pressed palette" where no Save; code hides it. plugins.md:3002: SetCommDark "does nothing"; it's removed in hack builds.
- c_gear_sw.c:2419 comment swaps yellow/blue markers' default places; LAMP_PALETTE_COUNT comment (nine plus two) vs value 13.

### Undocumented player-visible changes
- Shiny Candy for sale at Virbank (above).
- Repel/double-battle rule (above).
- C-Gear: background picture blank when the heap is low, while the saved picture index still advances (low).

### Checked and fine
- No hunk of the PAPERWHITE2-undefined diff changes plain-build semantics except the itemmenu.c duplicate (renames, constants with equal values - battle's 223 checked with static asserts - moved structs, reformatting).
- Save layouts: CGearSettings 0x34, PokeDexSave 0xd54 = Pal Pad block (static assert), WildPkmParam same size.
- Script command tables line up; species bounds (<= 649 for vanilla counts, added species 687-1023 < 1504 capacity); battle hooks return vanilla results outside an Entralink run; no custom battle mechanics outside documented Fairy/new moves/bug fixes.

---
# Partition reports
# Hook review, partition A: the C-Gear

Scope read: every block in files_A_cgear.txt (src/ov079/c_gear_sw.c, include/field/c_gear_sw.h,
include/save/c_gear_savedata.h, src/system/c_gear_savedata.c), the no-PAPERWHITE2 diff, plugins.md "### C-Gear"
(1879-3140) and "The C-Gear's berry page" (4017).

Plain-build diff: only the LAMP_PALETTE_COUNT constant (9 in the plain build, same array size and loop bound) and
clang-format re-wrapping of sDarkActors, the last row of sActorData and sMarkerPositions. Nothing changes the plain
build's code or data.

Layout check: CGearSettings stays 0x34 in both builds (hack fields at 0x0f-0x16 sit inside padding0F[0x25];
padding17[0x25 - 2 - 6] is right for the 8 bytes used; CGearSettings_Init zero-fills the whole struct, so old saves
read 0 = none yet). GetColor gives 0xff for an unset extra marker, matching CGEAR_COLOR_NONE.

## Bugs

1. src/ov079/c_gear_sw.c:2362-2376 (CGearSw_SetPanelVisible case 4, original loop that now interacts with the hack's
   saveUsable hunks at 2015-2020 and CGearSw_UpdateUsable). Confidence medium.
   Panel 4's reveal shows every actor from ACTOR_CLOCK_DIGIT to ACTOR_RADAR except the title, including ACTOR_POWER,
   without checking work->saveUsable. CGearSw_SetActorsVisible hides the save button where the field menu has no Save,
   but runs again only at the end of CGearSw_OpenPanels (ShowPanels). Failure case: start-up (continue, or power-on
   event) in a place with no Save (Union Room, Royal Unova, forced season sync): panel 4's task (delay 0) turns the save
   button on and it stays visible for the other panels' stagger and fades (roughly 20 frames) until ShowPanels hides it.
   Touch is still gated by GetTouchedButton, so it is a brief visual flicker.

2. src/ov079/c_gear_sw.c:2327-2333 (CGearSw_BlendPanel: the unchanged `panel * 16 + 0x21` marker blend, outside the
   hook that rewrites the line above it). Confidence medium, low impact.
   The original blends OBJ row panel + 2 for a marker on that panel, not the marker's own row. In the hack the markers'
   rows are sMarkerPalettes = 2, 3, 4, 7, 8, so the green and purple markers' rows 7 and 8 are never blended by a panel
   fade or flash, and rows 5 and 6 (panels 3 and 4) are blended instead. CGearSw_LoadMarkerColors was converted to
   sMarkerPalettes; this blend wasn't. Markers only become visible when the fade reaches 0, so the effect is small.

## Temporary/unfinished

None found: no TODO, test values or hard-coded test species/zones. ACTION_HELP, ACTION_POWER_OFF, ACTION_TVT,
ACTION_GSYNC, ACTION_RADAR and ACTION_LOG cases stay compiled in the hack but nothing sets them (dead, not unfinished;
docs say the survey and log are gone).

## Undocumented hooks

None that change behaviour. The 47 #ifndef PAPERWHITE2 blocks without a nearby `// Paper White 2:` comment are the
prototypes and bodies of the removed wireless functions (IsCalled, SetAlert, ShowAlert, UpdateBeacons, GetBatteryFrame,
SleepCallback, WakeCallback, SetCommDark, ClearCommDark, UpdateAlert, UpdateIntrudeAlert, UpdateCallAlert,
UpdateNotices, sBatteryFrames, and the IsStartingTvt/StopRinging exports in the header). plugins.md "No wireless left
on the C-Gear" (3000) and design/wireless-shells.md list exactly these, so they are documented. The uncommented
`#ifdef PAPERWHITE2` calls (UpdateUsable/UpdateFocus in CGearSw_UpdateMain at 2928-2931; the sMarkerPalettes and
sMarkerBaseAnims index changes) belong to commented hooks.

## Doc mismatches

1. docs/paperwhite2/plugins.md:3048 ("Power saves, help changes the background") says the save button "shows in its
   pressed palette where the menu has no Save". The code hides it (saveUsable in SetActorsVisible, GetTouchedButton,
   UpdateUsable), and plugins.md:2013 and ROADMAP.md say hidden. Stale sentence. High.
2. docs/paperwhite2/plugins.md:3002 ("No networking, always lit") says "CGearSw_SetCommDark does nothing", but the
   function and its call in CGearSw_SetActive are #ifndef PAPERWHITE2 (c_gear_sw.c:3922), and the bullet at 2998 says
   it is gone. Stale. High.
3. src/ov079/c_gear_sw.c:2419-2421 (comment on sDefaultMarkerPos): "below the red and the blue, and the yellow's in the
   middle". The array puts marker 2 (the party, blue per plugins.md) at 42 (128, 96), the middle, and marker 1 (yellow,
   the bag) at 21 (188, 60). Colours named the wrong way round; the code matches the original defaults
   (CGearSettings_Init: 12, 21, 9). Medium.
4. src/ov079/c_gear_sw.c:56-58: LAMP_PALETTE_COUNT comment says "the original's nine and the new markers' dark green and
   dark purple" (11), but the value is 13 because the new palettes are rows 11 and 12 (rows 9-10 hold the original's
   beacon colours, read in CGearSw_LoadObjRes). Value right, comment imprecise. High.

## Undocumented player-visible changes

None found for the C-Gear itself; the five markers, usable/dimmed markers, 48 places and relocation of covered places,
side buttons, status bar toggles, picture cycling, X focus, berry page pause, always-on C-Gear and the ClActUnit shrink
are all in plugins.md or design/cgear.md. One small silent behaviour: CGearSw_ShowPicture (c_gear_sw.c:3009-3013)
shows no picture when HEAPID_FIELD_MENU has under sizeof(CGearPictureSave) + 0x400 free, while the saved setting
still advances, so the help button can land on a blank background. Not documented in docs/paperwhite2. Medium, low
impact.
# Review 5-hooks-B: the Pokédex partition (ov290/294 shells, ov296-303, pokedex_savedata)

Scope read: every block in files_B_pokedex.txt with context, the callees' declarations, the nopw diff, plugins.md
(Habitat Dex, Pokédex in progress, Pokédex list, Save expansion, Difficulty), design/save-expansion.md and new-species.md.

## Bugs

None confirmed.

Checked and found correct:
- Plain-build diff (nopwdiff_B_pokedex.diff): only renames to constants with the same value (POKEDEX_LAST_SPECIES =
  SPECIES_GENESECT, TOUCHBAR_*, POKEDEX_INFO_TYPE_*, CELL_TILE_*), PokeDexFormEntry moved to the header (same layout),
  and re-wrapping. The extra `{ }` around `row--`/`row++` and the `}` / `else if` split in ov303/pokedex_habitat.c are
  scaffolding left by the hooks and do not change the code. No change of expression or statement order.
- Save layout: PokeDexSave (hack) is 4+2+2+4+2+2+4+12+188+752+752+256+256+256+568+188+164 = 0xd54 = sizeof(PalPadFriendList),
  asserted in paperwhite2_pokedex_save.c:378. PokeDexVanillaSave is 0x4dc. The plain PokeDexSave is untouched (#else).
  Language bytes 0x238 = ceil(649*7/8); SetLanguageSeen/HasLanguage cap at 649, so bit index max 4541 < 4544.
- Species bounds: PML_PkmIsBadMonsNo uses PaperWhite2_IsPokedexSpecies; added species are 687..1023, below the 1504 bit capacity.
  Completion counts and the evaluation stay on 1..SPECIES_GENESECT as the comments say. UNOVA_DEX_COMPLETE 156 =
  Victini (494) to Genesect (649). Evaluation tables: Unova seen drops message 14, caught drops 29, as plugins.md says.
  The `a && b ? x : y` in the NATIONAL_CAUGHT evaluation parses as intended.
- Search: type list (Fairy in slot 17, "none" message after it) and the POKEDEX_SEARCH_NONE (0xff) guards in
  pokedex_search_bmp.c mean TYPE_NULL never reaches GetTypeMsg; engine tables for added species come from the generated archive files (new-species.md 3.4).
- Habitat touch tables: LIST_TOUCH_COUNT = 10 + 30 rects, CURSOR_TOUCH_COUNT = 2 + 30; both end with TOUCH_RECT_END in the hack; the
  cell order (row * 6 + column) matches the icon index. The grid-fade mask 0xf8bc = 0x38b8 plus rows 2, 14, 15 as commented.
- ov294 intro menu: the window height count*2 at y 17 - count*2 reproduces the original (13, 4) for two items and keeps the bottom edge for three.

## Temporary/unfinished

None found (grepped every scope file for TODO, FIXME, XXX, testing, debug, printf, placeholder; no hits in hook code).

## Undocumented hooks

None of substance. Every behaviour-changing block has a `// Paper White 2:` comment or sits directly under one, and each is
described in plugins.md or a design doc:
- Pokédex info/detail engine swap, bank/VRAM changes, heap 0xb0000, unit 128, texture palette slot: plugins.md "Pokédex (in progress)".
- Habitat Dex hooks: plugins.md "Habitat Dex". Unova/no-opening/evaluations: "Pokédex list". Save: "Save expansion".
- Intro difficulty (intro_cmd/msg/script): plugins.md "Difficulty". Battle Competition shell (ov290): design/wireless-shells.md line 36.
- Vanilla Area page Bulbasaur fallback (pokedex_detail_map.c): new-species.md lines 649, 691 and plugins.md "New species".
- Minor, comment-less but trivial and covered by the neighbouring hook: pokedex_habitat.c:1848-1858 (arrows visible by HasArrows),
  pokedex_list_main.c:109-111 and 384-386 (VBlank/free of the icon buffers).

## Doc mismatches

1. docs/paperwhite2/plugins.md, "Save expansion", the "Bounds" bullet (about line 4271): says `PML_PkmIsBadMonsNo` and the national
   counts stop at `POKEDEX_SPECIES_MAX` "(the generated last species, 649)" and that completion/evaluations stay the original's "until new
   species exist". The Applin line (res/pokemon/applin, dipplin, ...) exists, so POKEDEX_SPECIES_MAX is the last added species
   (pokemon_forms.py `pokedex_species_max`, the code comment in pokedex_savedata.c:32-35), and the completion numbers stay on 1..649 by design
   now (pokedex_savedata.c:738-744, plugins.md "New species"). Stale; confidence high, low impact.
2. plugins.md "Pokédex (in progress)", Step 1 (about line 3270): "three checks in src/ov296/pokedex_info.c". The file now has about 35
   PAPERWHITE2 blocks (text freeing, other text, flush in VBlank, sex symbol, Fairy label skip, other slots). Later paragraphs cover most of them, but the
   Step 1 count is out of date. Confidence medium, cosmetic.

## Undocumented player-visible changes

None found. Not-obvious ones that are documented: Unova counts of 156 natives (plugins.md "Pokédex list"), Select/L/R/arrows/touch in the Habitat Dex, the
sex symbol after the name on the Info page (plugins.md line 3687-3689), the new-game difficulty question.

Notes (not findings): `pokedex_info.c:1701` `if (FALSE) {` in PokedexHabitat_UpdateNewMark is intentional dead code under PAPERWHITE2 (commented). In
ov294/intro_msg.c the re-created menu window is not cleared with GFL_BitmapFill as the first one is (line 77); the menu draw overwrites it, so no visible
fault could be shown from the code alone (not reported).
# Partition C: battle (overlays 167-169, battle headers, btl_setup.c)

Scope: every block in files_C_battle.txt, read with context; the outside-a-run paths of every Entralink helper the
hooks call (`src/paperwhite2/ov167/paperwhite2_entralink_battle.c`: `IsTeamMon`/`IsFoeMon`/`IsBossMon` all require
`sBattle.run`, `GetHealLimit` returns max HP for an unscaled mon, `GetResidualMaxHP`/`DivideResidualHP`/
`GetLeechSeedDamage` fall back to `DivideMaxHPZeroCheck`'s value, `IsSureCritical`/`CapRecoil`/`ClampDamage` gate on
`sBattle.run`, `GetAIFlags`/`ScaleMon` on the setup flag), plus the plugins.md sections named in the brief.

Plain-build diff (nopwdiff_C_battle.diff): every hunk checked. Non-rename hunks are only line reflows and the
gauge/input structs moved from the .c files to `btlv_gauge.h`/`btlv_input.h` (identical fields; the hack's fields are
under `#ifdef PAPERWHITE2`). All 223 number-to-constant renames were checked with `_Static_assert`s compiled by clang
against the project headers: every value is equal (`METRONOME_MOVE_COUNT` 0x230 and `BTL_TYPE_CHART_SIZE` 17 are
local `#define`s, read by eye). The plain row counts of `sItemEventAddTable` (172 = 0xac) and
`sAbilityEventAddTable` (158 = 0x9e) match the loops' original bounds now spelled `NELEMS`, and `sConditionsAll` has
35 entries (the original's bound). The `#if defined(BUGFIX) || ...` blocks (Shed Shell, critStage) add code only when
defined. No hunk changes the plain build's code.

## Bugs

None confirmed.

## Temporary/unfinished

None in the scope's blocks (no TODO, test value or debug leftover).

## Undocumented hooks

None. Every behaviour-changing block has a `// Paper White 2:` comment, and each one's behaviour is documented:
- roamer escape (`btl_server_flow.c:1278-1316`): plugins.md "Roaming legendaries", Fleeing;
- Exp. Share (`btl_server_flow_sub.c:542-606`): plugins.md and items.md;
- critStage clear and Baton Pass (`btl_pokeparam.c:1390/1423/1467`): plugins.md:4380, moves-and-abilities.md:884;
- Shed Shell fix (`btl_client.c:3373`): fairy-type.md:590 (the bug is proven there);
- wild triple AI and intro (`btl_main.c:3215`, `btlv_scu.c`): encounters.md:141 and 163;
- HP drain speed in every battle (`btlv_gauge.c:728`): entralink-buffs.md:1219;
- `fixed_round` saturating in every build (`btl_calc.c:273`): entralink-buffs.md:643;
- difficulty (`btl_setup.c:460`), trainer scaling (`btl_setup.c:178`): plugins.md "Difficulty", "Trainer scaling";
- Eviolite by form (`btl_server_flow.c:7708`): form-evolutions.md and plugins.md:4225;
- battle palette variation (`btlv_mcss.c`): design/palette-variation.md.

## Doc mismatches

1. **`CONDITION_ID_COUNT` is 39 in the hack, the docs say 38** (confidence: high).
   `include/battle/btl_pokeparam.h:105` defines `CONDITION_ID_COUNT = 39` under `PAPERWHITE2` (Syrup 37 and
   Frostbite 38). Three places still give the count from before frostbite:
   - `docs/paperwhite2/plugins.md:4375`: "`CONDITION_SYRUP` (37): `CONDITION_ID_COUNT` 38 in the hack";
   - `docs/paperwhite2/design/moves-and-abilities.md:885`: "`CONDITION_ID_COUNT` is 38 under `PAPERWHITE2`";
   - `include/constants/battle.h:191-192`, the comment above `CONDITION_SYRUP`: "the hack's battle build counts 38
     conditions, 36 unused".
   entralink-buffs.md:736 has the right figure ("the battle counts 39"). What goes wrong: someone adding the next
   condition from plugins.md would size it from 38 and could reuse ID 38 (frostbite's). The plugins.md row about
   `sConditionsAdded` also lists only Syrup Bomb's condition, but the table has frostbite too (`btl_tables.c:227`).

## Undocumented player-visible changes

None found. Outside an Entralink run, the only battle-mechanics changes in normal play are:
- Fairy, the added moves and abilities, and their items, all documented;
- the critStage bug fix (Dire Hit 2/3 stages no longer survive a switch; Baton Pass passes them), documented as the
  fix Dragon Cheer needs;
- the Shed Shell fix, documented as an original bug;
- roamers' flee rule, a hack feature, documented;
- the party-wide Exp. Share, documented;
- `fixed_round` saturating instead of wrapping, documented, and only different when a product passes 2^32;
- Eviolite checked by form, documented.

None of these goes against the vanilla-mechanics memory rule beyond what the docs already describe. The battle
weather that carries over to the field (and from there into the next battle there) is its own documented feature
(plugins.md "Battle weather").
# Hooks review, partition D (field: overlays 33, 35, 36; include/field)

Method: read every PAPERWHITE2 / PAPERWHITE2_DEBUG_MENU block of the scope (blocks.py dump with context), the headers' hook blocks, the whole nopwdiff, and checked the docs (plugins.md, encounters.md, STATUS.md, design/*.md). Wireless-removal stubs (field_comm_actor.c, union_mine_pms.c, scrcmd_net.c, field_fmission_info.c, comm_entry_menu.c, ircbattlemenu.c) were checked only for shape and docs (design/wireless-shells.md).

## Bugs
None confirmed. Checked and found correct: every #else branch is the original (nopwdiff harmless: renames, STATIC_LOADED_FIELD_EFFECT_COUNT, ZONE_FOG_NONE 0x0fffffff = old 0xfffffff, struct moves, weather table reformat); WildPkmParam's pid/fixedPid/unk0D[3] replace unk08[8] (same 8 bytes, aligned); other added struct fields (MapReplaceVariables.black2Places, FieldSubscreen 4 u32 for unused[2], FieldFog, EmotionBubbleTaskParams.pos, EventWildBattleCallWork.candyFoe, app_call.h and event_save.h fields, itemuse paperWhite2Shortcut, CalenderWork) are in runtime work structs allocated with sizeof, not saved or ROM-read; params arrays sized ENCOUNTERS_WILD_MAX where GenWilds is called (EventWildBattleCall_CreateStatic's params[2] only runs SetupNormal with pokeCount <= 2); the Always shiny bound 0x4000 rolls is consistent with PID_RARE_THRESHOLD 64 (1/1024).

## Temporary/unfinished
- Already known, not re-reported: scrcmd_shop.c:169-173, 1267-1285 (Virbank Shiny Candy "for testing").
- Nothing else: grep for TODO/FIXME/testing/temporary/placeholder in the scope found no other leftovers.

## Undocumented hooks
None found; each behavioural hook has a `// Paper White 2:` comment and an entry in plugins.md, encounters.md, STATUS.md or a design doc.
- Low (medium confidence it is a gap, not a bug): plugins.md "Wild encounters" (line ~1763) lists the hooks as eventdata_system.c, enc_pokeset.c, effect_encount.c, omitting field_encount.c. encounters.md "The hooks" does list field_encount.c (room for three, triple style), but not field_encount.c's `count < manager.pokeCount` rule (lines 227-245: a Repel keeping a Pokémon away turns a double into a single battle, a partner's double into no battle) nor the pokeCount-based SetupNormal loop and SetWildNormal style argument (lines 440-458). STATUS/plugins mention the triple battle but not this rule.

## Doc mismatches
- None confirmed. All identifiers in plugins.md lines that mention ov033/035/036 files still exist in src/include.

## Undocumented player-visible changes
- None confirmed. Spot checks that are documented (STATUS.md or design docs): camera yaw short way round (STATUS 2026-10-31), Entralink SELECT buff list and run shops, Dream Shards shop, C-Gear page changes and first-showing reset to Home (plugins.md ~1891), chaos season no banner, Black City / Opelucid flags, Sweet Scent in harsh sun (plugins.md 967), Funfest display removed (wireless-shells.md).
# Partition E: overlay 12, src/system, src/gfl, remaining include/ headers

Read every non-wireless block in SCOPE_FILE and the DIFF_FILE. The DIFF_FILE holds only renames, moved typedefs and
formatting, with no change to the plain build's code. Script command tables line up (details below). The src/gfl net
files, wih_dwc.c and the wireless blocks of game_beacon.c, fest_mission*.c, link_festival.c and scrcmd_musical.c were
checked only for caller breakage. Their callers sit in the matching `#ifndef` blocks, and design/wireless-shells.md
describes them.

## Bugs
None confirmed.

Checked and found fine:
- scrcmd_vm.c `EVCMD_TABLE` 0x2f3-0x2fa, with Debug at 0x2fb, against script_sys.c `EVCMD_PERM_TABLE` (3 rows to 0x2f2,
  then 8 rows for 0x2f3-0x2fa, then 1 under PAPERWHITE2_DEBUG_MENU for 0x2fb), against tools/script/field_commands.json
  and `FieldCommand 755..763` in include/asm/field_script.inc.
- calender.c: `zoneCount` is read from file 1 offset 0 and the zones start at offset 2.
- The `event_battle.c` DS Protect states 5-7.
- The 30-bit prestige packing: `unk1A_2:14`, `unk1D` and `unk1E` are 8 bits each.
- ORIGINAL_TYPE_COUNT = TYPE_NULL = 17 against `typeCounts[17]`; TYPE_FAIRY = 18.
- The `MapReplaceVariables.black2Places` shift: `VERSION_PLACE_COUNT` is 5, so the shift is below 8.
- Every added struct field is under `#ifdef PAPERWHITE2`.
- The `config.h` bitfield stays 16 bits (`followersOff:1` plus `:4` replaces `:5`).
- The bag/pokelist/mail/town-map `appParam` bands (0x10000, 0x20000) are ordered correctly.
- `PID_RARE_THRESHOLD` 64 gives 64/65536 = 1/1024.

## Temporary/unfinished
- src/system/pml_item.c:302-305 and 1200-1206 (`PML_ItemGetMonsBallID`), medium. The Nightmare Ball's icon is "for now a
  copy of the Dream Ball's" and its ball is the Dream Ball's "until it has a ball of its own". A placeholder is shipped.
  The hook comments say so; docs/paperwhite2/items.md mentions the item but I did not confirm that it says this is
  provisional.

## Undocumented hooks
None found. Every hook block has a `// Paper White 2:` comment, and each feature has an entry in plugins.md or a design
doc. The least findable are `PaperWhite2_Interact_IsGone` in `SpawnAllZoneNPCs` (plugins.md:3985 covers it) and the
`EntralinkRun_*` hooks in scrcmd_entree_forest.c/zone_change.c. The latter are only in
design/entralink-roguelike-prototype.md, not plugins.md.

## Doc mismatches
1. docs/paperwhite2/plugins.md:463 ("then `Debug` (0x2fa) under `PAPERWHITE2_DEBUG_MENU`"), :473 (the table row
   "`Debug ...` | 0x2fa (762)") and :491 ("no `Debug` command (0x2fa)"), high. The code has `Scrcmd_PaperWhite2_Debug` at
   0x2fb (763), after `Interact` at 0x2fa (scrcmd_vm.c:870-881, script_sys.c:227-236, field_script.inc `Debug` =
   `FieldCommand 763`). plugins.md:1453 and :3976 already say 0x2fb, so the file contradicts itself. The list at
   :459-463 omits `Interact` (0x2fa) entirely. A reader following :473 would assign the wrong ID to the Debug command.
2. docs/paperwhite2/plugins.md:678-681 ("not added past 24: `Calendar_Preload` reads `CALENDAR_ZONE_MAX` (24) entries
   into `Calendar.zones[24]`, so a 25th zone needs both raised in `calender.c` and `field/calender.h`"), high. In the
   hack build `calender.c` has `CALENDAR_ZONE_MAX` 179. `Calendar_Preload` reads only the count, and
   `Calendar_GetOffsetForZone` reads the table 16 entries at a time. design/weather-editor.md:108-114 describes this
   correctly, so plugins.md is stale. The editor's zone limit is already 179, and the doc contradicts that.

## Undocumented player-visible changes
None found. The shiny rate (1/1024, include/pml/poke_party.h:134-139) appears only in STATUS.md/ROADMAP.md and the
`PID_RARE_THRESHOLD` comment, not in plugins.md. It is documented in docs/paperwhite2, so I did not count it.
# Hook review, partition F (remaining overlays, include/app, include/demo)

## Bugs

1. src/ov142/itemmenu.c:1151, 1164, 2116, 2130 (medium-high). Four pocket-step sites have `pocket = work->pocket;`
   twice in the plain build: once before `#ifdef PAPERWHITE2`, again inside `#else`. The diff against the pre-hack
   file shows the first as added code outside any hook. The plain build's source no longer equals the original. The
   duplicate store of the same value probably compiles away, but this is a leftover that should be removed (keep the
   one before the `#ifdef`, drop the one in `#else`, or the reverse), and the byte-match should be checked.
   Failure case: the plain build's ItemMenu functions differ from the ROM if MWCC keeps the store.

No other confirmed bugs. Checked and fine: Castelia balloon lines (u8 ids fit the 256-message bank), the Dowsing
run item, openItem (BagParam_Create allocates zeroed, ITEM_NONE is 0), Chelen/Cheren pair index (153 pairs + 18 Fairy
ones), the PokeList menu array (7 entries + the 16 terminator fit `items[8]`), the config panel's counts
(LABEL_COUNT 17, ITEM_COUNT 12), Box2 chrRes/actors sizes (130/146) and the NONE-guarded free loop, shells'
callers (field_subscreen takes NULL works).

## Temporary/unfinished

None found. No TODO, test species/zones or debug leftovers in these blocks.

## Undocumented hooks

None that change behaviour without a doc. Minor: no `// Paper White 2:` comment on src/ov162/game_start.c:264-266
(`introParam.difficulty = GAME_DIFFICULTY_NORMAL`; documented in plugins.md "Difficulty") and
src/ov142/itemmenu.c:2321-2325 (`openItem` call; documented in design/cgear.md and plugins.md). Both are tiny parts
of commented, documented hooks.

## Doc mismatches

1. docs/paperwhite2/plugins.md, "The party screen: RESTORE and drag to switch" (~line 3836): says a press "released
   before it moves 4 pixels (`PLIST_DRAG_DISTANCE`)". src/ov165/plist_sys.c:2984 has `#define PLIST_DRAG_DISTANCE 6`,
   with a comment "6 pixels since 2026-12-07 (4 before ...)". The doc was not updated. (high)
2. docs/paperwhite2/plugins.md, "Pokédex shortcuts from the party and the summary" (~line 3746): the INFO button is
   "on the bottom bar at x 84-115", but the same section later says "the button is at 74-106", and
   src/paperwhite2/ov207/paperwhite2_pstatus_pokedex.c has BUTTON_X 74 with width 32 (74-106). The first figure is stale
   (from before the bar was squeezed). (high)
3. docs/paperwhite2/design/form-evolutions.md:62 (readers table): "The TV doctor (`ov259/local_tvt_person_doctor.c:367`)
   | entry 0's method and param | Form-aware: No". src/ov259/local_tvt_person_doctor.c:386-391 now reads
   `PaperWhite2_GetFormEvolution(file, species, form, &evolution)`, so it is form-aware. Line 159 and line 196 of the same
   doc still describe the doctor as masking the high byte or as a to-do. The row is stale. (medium-high)

## Undocumented player-visible changes

None found. Checked against docs: the Entralink run bag (pockets, greyed tabs, no Free Space, Dowsing MCHN),
Exp. Share, DexNav and Version Key in the bag, difficulty (new game, Options), the title menu without Mystery Gift,
Unova Link, Battle Competition and the WFC settings, the boot screen (art.md), the Shiny Candy on release, the Box
Wonder Trade/Reserve picks, the summary's hidden stats and prestige, the party screen's POKéDEX, RESTORE, FIELD MOVES
and drag, the Fairy type's label, Type Expert, Hall of Fame and Cheren, the name entry without the word filter,
and the wireless shells (design/wireless-shells.md). The Hall of Fame Fairy→Psychic palette is in design/fairy-type.md:44.

---

# Hook review, partition A: the C-Gear

Scope read: every block in files_A_cgear.txt (src/ov079/c_gear_sw.c, include/field/c_gear_sw.h,
include/save/c_gear_savedata.h, src/system/c_gear_savedata.c), the no-PAPERWHITE2 diff, plugins.md "### C-Gear"
(1879-3140) and "The C-Gear's berry page" (4017).

Plain-build diff: only the LAMP_PALETTE_COUNT constant (9 in the plain build, same array size and loop bound) and
clang-format re-wrapping of sDarkActors, the last row of sActorData and sMarkerPositions. Nothing changes the plain
build's code or data.

Layout check: CGearSettings stays 0x34 in both builds (hack fields at 0x0f-0x16 sit inside padding0F[0x25];
padding17[0x25 - 2 - 6] is right for the 8 bytes used; CGearSettings_Init zero-fills the whole struct, so old saves
read 0 = none yet). GetColor gives 0xff for an unset extra marker, matching CGEAR_COLOR_NONE.

## Bugs

1. src/ov079/c_gear_sw.c:2362-2376 (CGearSw_SetPanelVisible case 4, original loop that now interacts with the hack's
   saveUsable hunks at 2015-2020 and CGearSw_UpdateUsable). Confidence medium.
   Panel 4's reveal shows every actor from ACTOR_CLOCK_DIGIT to ACTOR_RADAR except the title, including ACTOR_POWER,
   without checking work->saveUsable. CGearSw_SetActorsVisible hides the save button where the field menu has no Save,
   but runs again only at the end of CGearSw_OpenPanels (ShowPanels). Failure case: start-up (continue, or power-on
   event) in a place with no Save (Union Room, Royal Unova, forced season sync): panel 4's task (delay 0) turns the save
   button on and it stays visible for the other panels' stagger and fades (roughly 20 frames) until ShowPanels hides it.
   Touch is still gated by GetTouchedButton, so it is a brief visual flicker.

2. src/ov079/c_gear_sw.c:2327-2333 (CGearSw_BlendPanel: the unchanged `panel * 16 + 0x21` marker blend, outside the
   hook that rewrites the line above it). Confidence medium, low impact.
   The original blends OBJ row panel + 2 for a marker on that panel, not the marker's own row. In the hack the markers'
   rows are sMarkerPalettes = 2, 3, 4, 7, 8, so the green and purple markers' rows 7 and 8 are never blended by a panel
   fade or flash, and rows 5 and 6 (panels 3 and 4) are blended instead. CGearSw_LoadMarkerColors was converted to
   sMarkerPalettes; this blend wasn't. Markers only become visible when the fade reaches 0, so the effect is small.

## Temporary/unfinished

None found: no TODO, test values or hard-coded test species/zones. ACTION_HELP, ACTION_POWER_OFF, ACTION_TVT,
ACTION_GSYNC, ACTION_RADAR and ACTION_LOG cases stay compiled in the hack but nothing sets them (dead, not unfinished;
docs say the survey and log are gone).

## Undocumented hooks

None that change behaviour. The 47 #ifndef PAPERWHITE2 blocks without a nearby `// Paper White 2:` comment are the
prototypes and bodies of the removed wireless functions (IsCalled, SetAlert, ShowAlert, UpdateBeacons, GetBatteryFrame,
SleepCallback, WakeCallback, SetCommDark, ClearCommDark, UpdateAlert, UpdateIntrudeAlert, UpdateCallAlert,
UpdateNotices, sBatteryFrames, and the IsStartingTvt/StopRinging exports in the header). plugins.md "No wireless left
on the C-Gear" (3000) and design/wireless-shells.md list exactly these, so they are documented. The uncommented
`#ifdef PAPERWHITE2` calls (UpdateUsable/UpdateFocus in CGearSw_UpdateMain at 2928-2931; the sMarkerPalettes and
sMarkerBaseAnims index changes) belong to commented hooks.

## Doc mismatches

1. docs/paperwhite2/plugins.md:3048 ("Power saves, help changes the background") says the save button "shows in its
   pressed palette where the menu has no Save". The code hides it (saveUsable in SetActorsVisible, GetTouchedButton,
   UpdateUsable), and plugins.md:2013 and ROADMAP.md say hidden. Stale sentence. High.
2. docs/paperwhite2/plugins.md:3002 ("No networking, always lit") says "CGearSw_SetCommDark does nothing", but the
   function and its call in CGearSw_SetActive are #ifndef PAPERWHITE2 (c_gear_sw.c:3922), and the bullet at 2998 says
   it is gone. Stale. High.
3. src/ov079/c_gear_sw.c:2419-2421 (comment on sDefaultMarkerPos): "below the red and the blue, and the yellow's in the
   middle". The array puts marker 2 (the party, blue per plugins.md) at 42 (128, 96), the middle, and marker 1 (yellow,
   the bag) at 21 (188, 60). Colours named the wrong way round; the code matches the original defaults
   (CGearSettings_Init: 12, 21, 9). Medium.
4. src/ov079/c_gear_sw.c:56-58: LAMP_PALETTE_COUNT comment says "the original's nine and the new markers' dark green and
   dark purple" (11), but the value is 13 because the new palettes are rows 11 and 12 (rows 9-10 hold the original's
   beacon colours, read in CGearSw_LoadObjRes). Value right, comment imprecise. High.

## Undocumented player-visible changes

None found for the C-Gear itself; the five markers, usable/dimmed markers, 48 places and relocation of covered places,
side buttons, status bar toggles, picture cycling, X focus, berry page pause, always-on C-Gear and the ClActUnit shrink
are all in plugins.md or design/cgear.md. One small silent behaviour: CGearSw_ShowPicture (c_gear_sw.c:3009-3013)
shows no picture when HEAPID_FIELD_MENU has under sizeof(CGearPictureSave) + 0x400 free, while the saved setting
still advances, so the help button can land on a blank background. Not documented in docs/paperwhite2. Medium, low
impact.

---

# Review 5-hooks-B: the Pokédex partition (ov290/294 shells, ov296-303, pokedex_savedata)

Scope read: every block in files_B_pokedex.txt with context, the callees' declarations, the nopw diff, plugins.md
(Habitat Dex, Pokédex in progress, Pokédex list, Save expansion, Difficulty), design/save-expansion.md and new-species.md.

## Bugs

None confirmed.

Checked and found correct:
- Plain-build diff (nopwdiff_B_pokedex.diff): only renames to constants with the same value (POKEDEX_LAST_SPECIES =
  SPECIES_GENESECT, TOUCHBAR_*, POKEDEX_INFO_TYPE_*, CELL_TILE_*), PokeDexFormEntry moved to the header (same layout),
  and re-wrapping. The extra `{ }` around `row--`/`row++` and the `}` / `else if` split in ov303/pokedex_habitat.c are
  scaffolding left by the hooks and do not change the code. No change of expression or statement order.
- Save layout: PokeDexSave (hack) is 4+2+2+4+2+2+4+12+188+752+752+256+256+256+568+188+164 = 0xd54 = sizeof(PalPadFriendList),
  asserted in paperwhite2_pokedex_save.c:378. PokeDexVanillaSave is 0x4dc. The plain PokeDexSave is untouched (#else).
  Language bytes 0x238 = ceil(649*7/8); SetLanguageSeen/HasLanguage cap at 649, so bit index max 4541 < 4544.
- Species bounds: PML_PkmIsBadMonsNo uses PaperWhite2_IsPokedexSpecies; added species are 687..1023, below the 1504 bit capacity.
  Completion counts and the evaluation stay on 1..SPECIES_GENESECT as the comments say. UNOVA_DEX_COMPLETE 156 =
  Victini (494) to Genesect (649). Evaluation tables: Unova seen drops message 14, caught drops 29, as plugins.md says.
  The `a && b ? x : y` in the NATIONAL_CAUGHT evaluation parses as intended.
- Search: type list (Fairy in slot 17, "none" message after it) and the POKEDEX_SEARCH_NONE (0xff) guards in
  pokedex_search_bmp.c mean TYPE_NULL never reaches GetTypeMsg; engine tables for added species come from the generated archive files (new-species.md 3.4).
- Habitat touch tables: LIST_TOUCH_COUNT = 10 + 30 rects, CURSOR_TOUCH_COUNT = 2 + 30; both end with TOUCH_RECT_END in the hack; the
  cell order (row * 6 + column) matches the icon index. The grid-fade mask 0xf8bc = 0x38b8 plus rows 2, 14, 15 as commented.
- ov294 intro menu: the window height count*2 at y 17 - count*2 reproduces the original (13, 4) for two items and keeps the bottom edge for three.

## Temporary/unfinished

None found (grepped every scope file for TODO, FIXME, XXX, testing, debug, printf, placeholder; no hits in hook code).

## Undocumented hooks

None of substance. Every behaviour-changing block has a `// Paper White 2:` comment or sits directly under one, and each is
described in plugins.md or a design doc:
- Pokédex info/detail engine swap, bank/VRAM changes, heap 0xb0000, unit 128, texture palette slot: plugins.md "Pokédex (in progress)".
- Habitat Dex hooks: plugins.md "Habitat Dex". Unova/no-opening/evaluations: "Pokédex list". Save: "Save expansion".
- Intro difficulty (intro_cmd/msg/script): plugins.md "Difficulty". Battle Competition shell (ov290): design/wireless-shells.md line 36.
- Vanilla Area page Bulbasaur fallback (pokedex_detail_map.c): new-species.md lines 649, 691 and plugins.md "New species".
- Minor, comment-less but trivial and covered by the neighbouring hook: pokedex_habitat.c:1848-1858 (arrows visible by HasArrows),
  pokedex_list_main.c:109-111 and 384-386 (VBlank/free of the icon buffers).

## Doc mismatches

1. docs/paperwhite2/plugins.md, "Save expansion", the "Bounds" bullet (about line 4271): says `PML_PkmIsBadMonsNo` and the national
   counts stop at `POKEDEX_SPECIES_MAX` "(the generated last species, 649)" and that completion/evaluations stay the original's "until new
   species exist". The Applin line (res/pokemon/applin, dipplin, ...) exists, so POKEDEX_SPECIES_MAX is the last added species
   (pokemon_forms.py `pokedex_species_max`, the code comment in pokedex_savedata.c:32-35), and the completion numbers stay on 1..649 by design
   now (pokedex_savedata.c:738-744, plugins.md "New species"). Stale; confidence high, low impact.
2. plugins.md "Pokédex (in progress)", Step 1 (about line 3270): "three checks in src/ov296/pokedex_info.c". The file now has about 35
   PAPERWHITE2 blocks (text freeing, other text, flush in VBlank, sex symbol, Fairy label skip, other slots). Later paragraphs cover most of them, but the
   Step 1 count is out of date. Confidence medium, cosmetic.

## Undocumented player-visible changes

None found. Not-obvious ones that are documented: Unova counts of 156 natives (plugins.md "Pokédex list"), Select/L/R/arrows/touch in the Habitat Dex, the
sex symbol after the name on the Info page (plugins.md line 3687-3689), the new-game difficulty question.

Notes (not findings): `pokedex_info.c:1701` `if (FALSE) {` in PokedexHabitat_UpdateNewMark is intentional dead code under PAPERWHITE2 (commented). In
ov294/intro_msg.c the re-created menu window is not cleared with GFL_BitmapFill as the first one is (line 77); the menu draw overwrites it, so no visible
fault could be shown from the code alone (not reported).

---

# Partition C: battle (overlays 167-169, battle headers, btl_setup.c)

Scope: every block in files_C_battle.txt, read with context; the outside-a-run paths of every Entralink helper the
hooks call (`src/paperwhite2/ov167/paperwhite2_entralink_battle.c`: `IsTeamMon`/`IsFoeMon`/`IsBossMon` all require
`sBattle.run`, `GetHealLimit` returns max HP for an unscaled mon, `GetResidualMaxHP`/`DivideResidualHP`/
`GetLeechSeedDamage` fall back to `DivideMaxHPZeroCheck`'s value, `IsSureCritical`/`CapRecoil`/`ClampDamage` gate on
`sBattle.run`, `GetAIFlags`/`ScaleMon` on the setup flag), plus the plugins.md sections named in the brief.

Plain-build diff (nopwdiff_C_battle.diff): every hunk checked. Non-rename hunks are only line reflows and the
gauge/input structs moved from the .c files to `btlv_gauge.h`/`btlv_input.h` (identical fields; the hack's fields are
under `#ifdef PAPERWHITE2`). All 223 number-to-constant renames were checked with `_Static_assert`s compiled by clang
against the project headers: every value is equal (`METRONOME_MOVE_COUNT` 0x230 and `BTL_TYPE_CHART_SIZE` 17 are
local `#define`s, read by eye). The plain row counts of `sItemEventAddTable` (172 = 0xac) and
`sAbilityEventAddTable` (158 = 0x9e) match the loops' original bounds now spelled `NELEMS`, and `sConditionsAll` has
35 entries (the original's bound). The `#if defined(BUGFIX) || ...` blocks (Shed Shell, critStage) add code only when
defined. No hunk changes the plain build's code.

## Bugs

None confirmed.

## Temporary/unfinished

None in the scope's blocks (no TODO, test value or debug leftover).

## Undocumented hooks

None. Every behaviour-changing block has a `// Paper White 2:` comment, and each one's behaviour is documented:
- roamer escape (`btl_server_flow.c:1278-1316`): plugins.md "Roaming legendaries", Fleeing;
- Exp. Share (`btl_server_flow_sub.c:542-606`): plugins.md and items.md;
- critStage clear and Baton Pass (`btl_pokeparam.c:1390/1423/1467`): plugins.md:4380, moves-and-abilities.md:884;
- Shed Shell fix (`btl_client.c:3373`): fairy-type.md:590 (the bug is proven there);
- wild triple AI and intro (`btl_main.c:3215`, `btlv_scu.c`): encounters.md:141 and 163;
- HP drain speed in every battle (`btlv_gauge.c:728`): entralink-buffs.md:1219;
- `fixed_round` saturating in every build (`btl_calc.c:273`): entralink-buffs.md:643;
- difficulty (`btl_setup.c:460`), trainer scaling (`btl_setup.c:178`): plugins.md "Difficulty", "Trainer scaling";
- Eviolite by form (`btl_server_flow.c:7708`): form-evolutions.md and plugins.md:4225;
- battle palette variation (`btlv_mcss.c`): design/palette-variation.md.

## Doc mismatches

1. **`CONDITION_ID_COUNT` is 39 in the hack, the docs say 38** (confidence: high).
   `include/battle/btl_pokeparam.h:105` defines `CONDITION_ID_COUNT = 39` under `PAPERWHITE2` (Syrup 37 and
   Frostbite 38). Three places still give the count from before frostbite:
   - `docs/paperwhite2/plugins.md:4375`: "`CONDITION_SYRUP` (37): `CONDITION_ID_COUNT` 38 in the hack";
   - `docs/paperwhite2/design/moves-and-abilities.md:885`: "`CONDITION_ID_COUNT` is 38 under `PAPERWHITE2`";
   - `include/constants/battle.h:191-192`, the comment above `CONDITION_SYRUP`: "the hack's battle build counts 38
     conditions, 36 unused".
   entralink-buffs.md:736 has the right figure ("the battle counts 39"). What goes wrong: someone adding the next
   condition from plugins.md would size it from 38 and could reuse ID 38 (frostbite's). The plugins.md row about
   `sConditionsAdded` also lists only Syrup Bomb's condition, but the table has frostbite too (`btl_tables.c:227`).

## Undocumented player-visible changes

None found. Outside an Entralink run, the only battle-mechanics changes in normal play are:
- Fairy, the added moves and abilities, and their items, all documented;
- the critStage bug fix (Dire Hit 2/3 stages no longer survive a switch; Baton Pass passes them), documented as the
  fix Dragon Cheer needs;
- the Shed Shell fix, documented as an original bug;
- roamers' flee rule, a hack feature, documented;
- the party-wide Exp. Share, documented;
- `fixed_round` saturating instead of wrapping, documented, and only different when a product passes 2^32;
- Eviolite checked by form, documented.

None of these goes against the vanilla-mechanics memory rule beyond what the docs already describe. The battle
weather that carries over to the field (and from there into the next battle there) is its own documented feature
(plugins.md "Battle weather").

---

# Hooks review, partition D (field: overlays 33, 35, 36; include/field)

Method: read every PAPERWHITE2 / PAPERWHITE2_DEBUG_MENU block of the scope (blocks.py dump with context), the headers' hook blocks, the whole nopwdiff, and checked the docs (plugins.md, encounters.md, STATUS.md, design/*.md). Wireless-removal stubs (field_comm_actor.c, union_mine_pms.c, scrcmd_net.c, field_fmission_info.c, comm_entry_menu.c, ircbattlemenu.c) were checked only for shape and docs (design/wireless-shells.md).

## Bugs
None confirmed. Checked and found correct: every #else branch is the original (nopwdiff harmless: renames, STATIC_LOADED_FIELD_EFFECT_COUNT, ZONE_FOG_NONE 0x0fffffff = old 0xfffffff, struct moves, weather table reformat); WildPkmParam's pid/fixedPid/unk0D[3] replace unk08[8] (same 8 bytes, aligned); other added struct fields (MapReplaceVariables.black2Places, FieldSubscreen 4 u32 for unused[2], FieldFog, EmotionBubbleTaskParams.pos, EventWildBattleCallWork.candyFoe, app_call.h and event_save.h fields, itemuse paperWhite2Shortcut, CalenderWork) are in runtime work structs allocated with sizeof, not saved or ROM-read; params arrays sized ENCOUNTERS_WILD_MAX where GenWilds is called (EventWildBattleCall_CreateStatic's params[2] only runs SetupNormal with pokeCount <= 2); the Always shiny bound 0x4000 rolls is consistent with PID_RARE_THRESHOLD 64 (1/1024).

## Temporary/unfinished
- Already known, not re-reported: scrcmd_shop.c:169-173, 1267-1285 (Virbank Shiny Candy "for testing").
- Nothing else: grep for TODO/FIXME/testing/temporary/placeholder in the scope found no other leftovers.

## Undocumented hooks
None found; each behavioural hook has a `// Paper White 2:` comment and an entry in plugins.md, encounters.md, STATUS.md or a design doc.
- Low (medium confidence it is a gap, not a bug): plugins.md "Wild encounters" (line ~1763) lists the hooks as eventdata_system.c, enc_pokeset.c, effect_encount.c, omitting field_encount.c. encounters.md "The hooks" does list field_encount.c (room for three, triple style), but not field_encount.c's `count < manager.pokeCount` rule (lines 227-245: a Repel keeping a Pokémon away turns a double into a single battle, a partner's double into no battle) nor the pokeCount-based SetupNormal loop and SetWildNormal style argument (lines 440-458). STATUS/plugins mention the triple battle but not this rule.

## Doc mismatches
- None confirmed. All identifiers in plugins.md lines that mention ov033/035/036 files still exist in src/include.

## Undocumented player-visible changes
- None confirmed. Spot checks that are documented (STATUS.md or design docs): camera yaw short way round (STATUS 2026-10-31), Entralink SELECT buff list and run shops, Dream Shards shop, C-Gear page changes and first-showing reset to Home (plugins.md ~1891), chaos season no banner, Black City / Opelucid flags, Sweet Scent in harsh sun (plugins.md 967), Funfest display removed (wireless-shells.md).

---

# Partition E: overlay 12, src/system, src/gfl, remaining include/ headers

Read every non-wireless block in SCOPE_FILE and the DIFF_FILE. The DIFF_FILE holds only renames, moved typedefs and
formatting, with no change to the plain build's code. Script command tables line up (details below). The src/gfl net
files, wih_dwc.c and the wireless blocks of game_beacon.c, fest_mission*.c, link_festival.c and scrcmd_musical.c were
checked only for caller breakage. Their callers sit in the matching `#ifndef` blocks, and design/wireless-shells.md
describes them.

## Bugs
None confirmed.

Checked and found fine:
- scrcmd_vm.c `EVCMD_TABLE` 0x2f3-0x2fa, with Debug at 0x2fb, against script_sys.c `EVCMD_PERM_TABLE` (3 rows to 0x2f2,
  then 8 rows for 0x2f3-0x2fa, then 1 under PAPERWHITE2_DEBUG_MENU for 0x2fb), against tools/script/field_commands.json
  and `FieldCommand 755..763` in include/asm/field_script.inc.
- calender.c: `zoneCount` is read from file 1 offset 0 and the zones start at offset 2.
- The `event_battle.c` DS Protect states 5-7.
- The 30-bit prestige packing: `unk1A_2:14`, `unk1D` and `unk1E` are 8 bits each.
- ORIGINAL_TYPE_COUNT = TYPE_NULL = 17 against `typeCounts[17]`; TYPE_FAIRY = 18.
- The `MapReplaceVariables.black2Places` shift: `VERSION_PLACE_COUNT` is 5, so the shift is below 8.
- Every added struct field is under `#ifdef PAPERWHITE2`.
- The `config.h` bitfield stays 16 bits (`followersOff:1` plus `:4` replaces `:5`).
- The bag/pokelist/mail/town-map `appParam` bands (0x10000, 0x20000) are ordered correctly.
- `PID_RARE_THRESHOLD` 64 gives 64/65536 = 1/1024.

## Temporary/unfinished
- src/system/pml_item.c:302-305 and 1200-1206 (`PML_ItemGetMonsBallID`), medium. The Nightmare Ball's icon is "for now a
  copy of the Dream Ball's" and its ball is the Dream Ball's "until it has a ball of its own". A placeholder is shipped.
  The hook comments say so; docs/paperwhite2/items.md mentions the item but I did not confirm that it says this is
  provisional.

## Undocumented hooks
None found. Every hook block has a `// Paper White 2:` comment, and each feature has an entry in plugins.md or a design
doc. The least findable are `PaperWhite2_Interact_IsGone` in `SpawnAllZoneNPCs` (plugins.md:3985 covers it) and the
`EntralinkRun_*` hooks in scrcmd_entree_forest.c/zone_change.c. The latter are only in
design/entralink-roguelike-prototype.md, not plugins.md.

## Doc mismatches
1. docs/paperwhite2/plugins.md:463 ("then `Debug` (0x2fa) under `PAPERWHITE2_DEBUG_MENU`"), :473 (the table row
   "`Debug ...` | 0x2fa (762)") and :491 ("no `Debug` command (0x2fa)"), high. The code has `Scrcmd_PaperWhite2_Debug` at
   0x2fb (763), after `Interact` at 0x2fa (scrcmd_vm.c:870-881, script_sys.c:227-236, field_script.inc `Debug` =
   `FieldCommand 763`). plugins.md:1453 and :3976 already say 0x2fb, so the file contradicts itself. The list at
   :459-463 omits `Interact` (0x2fa) entirely. A reader following :473 would assign the wrong ID to the Debug command.
2. docs/paperwhite2/plugins.md:678-681 ("not added past 24: `Calendar_Preload` reads `CALENDAR_ZONE_MAX` (24) entries
   into `Calendar.zones[24]`, so a 25th zone needs both raised in `calender.c` and `field/calender.h`"), high. In the
   hack build `calender.c` has `CALENDAR_ZONE_MAX` 179. `Calendar_Preload` reads only the count, and
   `Calendar_GetOffsetForZone` reads the table 16 entries at a time. design/weather-editor.md:108-114 describes this
   correctly, so plugins.md is stale. The editor's zone limit is already 179, and the doc contradicts that.

## Undocumented player-visible changes
None found. The shiny rate (1/1024, include/pml/poke_party.h:134-139) appears only in STATUS.md/ROADMAP.md and the
`PID_RARE_THRESHOLD` comment, not in plugins.md. It is documented in docs/paperwhite2, so I did not count it.

---

# Hook review, partition F (remaining overlays, include/app, include/demo)

## Bugs

1. src/ov142/itemmenu.c:1151, 1164, 2116, 2130 (medium-high). Four pocket-step sites have `pocket = work->pocket;`
   twice in the plain build: once before `#ifdef PAPERWHITE2`, again inside `#else`. The diff against the pre-hack
   file shows the first as added code outside any hook. The plain build's source no longer equals the original. The
   duplicate store of the same value probably compiles away, but this is a leftover that should be removed (keep the
   one before the `#ifdef`, drop the one in `#else`, or the reverse), and the byte-match should be checked.
   Failure case: the plain build's ItemMenu functions differ from the ROM if MWCC keeps the store.

No other confirmed bugs. Checked and fine: Castelia balloon lines (u8 ids fit the 256-message bank), the Dowsing
run item, openItem (BagParam_Create allocates zeroed, ITEM_NONE is 0), Chelen/Cheren pair index (153 pairs + 18 Fairy
ones), the PokeList menu array (7 entries + the 16 terminator fit `items[8]`), the config panel's counts
(LABEL_COUNT 17, ITEM_COUNT 12), Box2 chrRes/actors sizes (130/146) and the NONE-guarded free loop, shells'
callers (field_subscreen takes NULL works).

## Temporary/unfinished

None found. No TODO, test species/zones or debug leftovers in these blocks.

## Undocumented hooks

None that change behaviour without a doc. Minor: no `// Paper White 2:` comment on src/ov162/game_start.c:264-266
(`introParam.difficulty = GAME_DIFFICULTY_NORMAL`; documented in plugins.md "Difficulty") and
src/ov142/itemmenu.c:2321-2325 (`openItem` call; documented in design/cgear.md and plugins.md). Both are tiny parts
of commented, documented hooks.

## Doc mismatches

1. docs/paperwhite2/plugins.md, "The party screen: RESTORE and drag to switch" (~line 3836): says a press "released
   before it moves 4 pixels (`PLIST_DRAG_DISTANCE`)". src/ov165/plist_sys.c:2984 has `#define PLIST_DRAG_DISTANCE 6`,
   with a comment "6 pixels since 2026-12-07 (4 before ...)". The doc was not updated. (high)
2. docs/paperwhite2/plugins.md, "Pokédex shortcuts from the party and the summary" (~line 3746): the INFO button is
   "on the bottom bar at x 84-115", but the same section later says "the button is at 74-106", and
   src/paperwhite2/ov207/paperwhite2_pstatus_pokedex.c has BUTTON_X 74 with width 32 (74-106). The first figure is stale
   (from before the bar was squeezed). (high)
3. docs/paperwhite2/design/form-evolutions.md:62 (readers table): "The TV doctor (`ov259/local_tvt_person_doctor.c:367`)
   | entry 0's method and param | Form-aware: No". src/ov259/local_tvt_person_doctor.c:386-391 now reads
   `PaperWhite2_GetFormEvolution(file, species, form, &evolution)`, so it is form-aware. Line 159 and line 196 of the same
   doc still describe the doctor as masking the high byte or as a to-do. The row is stale. (medium-high)

## Undocumented player-visible changes

None found. Checked against docs: the Entralink run bag (pockets, greyed tabs, no Free Space, Dowsing MCHN),
Exp. Share, DexNav and Version Key in the bag, difficulty (new game, Options), the title menu without Mystery Gift,
Unova Link, Battle Competition and the WFC settings, the boot screen (art.md), the Shiny Candy on release, the Box
Wonder Trade/Reserve picks, the summary's hidden stats and prestige, the party screen's POKéDEX, RESTORE, FIELD MOVES
and drag, the Fairy type's label, Type Expert, Hall of Fame and Cheren, the name entry without the word filter,
and the wireless shells (design/wireless-shells.md). The Hall of Fame Fairy→Psychic palette is in design/fairy-type.md:44.
