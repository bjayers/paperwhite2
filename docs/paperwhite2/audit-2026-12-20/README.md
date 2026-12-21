# The hack's code review, 2026-12-20

A read-only pass over everything the hack added outside the editor and the original decomp: `src/paperwhite2/`,
`include/paperwhite2/`, the 1,438 `PAPERWHITE2` blocks in the original code, `tools/paperwhite2/` and the hack's parts
of `configure.py`, and the hack's field scripts. Six reviewers, one per area; their full reports are beside this file
(each finding with its file and line). This page is the combined list, by priority. Each item is marked when fixed or
decided.

## Bugs to fix

Player-visible:

1. **Interaction menu: A chooses a hidden button** (`1-main-ov012.md`, bug 1). After the last berry is fed, A still
   chooses Feed: an empty list opens and the script runs the reaction and ItemSub on item 0. — **Fixed 2026-12-21:** A
   acts only on an offered button, and `MENU_CHOOSE` moves the cursor off one no longer offered to the first offered of
   Feed and Interact (`KeepCursorOffered`).
2. **Entralink: Max-HP cards bought in the hub don't apply in the first room** (`1-main-ov012.md`, bug 2):
   `HoldBought` runs before `KeepParty`. — **Fixed 2026-12-21:** `EntralinkRun_RefreshMaxHP` after `KeepParty`.
3. **Entralink: Baton at rank 2 loses the stages when Attack is at -6** (`4-dex-entralink.md`, bug 1): 0 is both
   "Attack -6" and "nothing saved". — fixed 2026-12-21
4. **Castelia gate: weather colours go stale** after its map chunk reloads (`2-ov036.md`, bug 1), and the old
   pointers could patch another chunk's display list. — fixed 2026-12-21
5. **Ambients aren't reset when the field is rebuilt** at the same address (`2-ov036.md`, bug 2). — fixed 2026-12-21
6. **Berry page: the Enigma Berry's spicy 40 draws past the chart's cache** (`3-cgear-small.md`, bug 1) — fixed 2026-12-21.
7. **C-Gear DexNav and Pocket: two icons sharing a palette row share one canvas** (`3-cgear-small.md`, bugs 2-3) — fixed 2026-12-21.
8. **C-Gear Party:** its VBlank writes palette row 9 during a page change (bug 4); a label at character 662 lands on the
   clock's (bug 5); a form-only change doesn't reload the icon, and a Pokémon gained during an event isn't shown until
   the page is rebuilt (bug 6) — fixed 2026-12-21.
9. **C-Gear: the Save button flickers where there's no Save; a panel blend uses rows 5-6 instead of 7-8**
   (`5-hooks.md`) — fixed 2026-12-21.
10. **The Shiny Candy can flip Wurmple's evolution**, which `shiny_candy.h` says it can't (`1-main-ov012.md`, bug 5).
    — **Not reachable, 2026-12-21:** the review counted 2 choices (the vanilla threshold of 8); the hack's threshold of
    64 gives 16, which set bits 2-5 of the high half to every value, so its last digit takes every digit of its parity
    and one always keeps the side (checked by brute force). The sex, nature, ability slot and block order stay as the
    header says. The function's comment now says why; no code change.

Minor or hardening: the screen shadow's mid-frame texture upload and harsh sun's HBlank offsets (`2-ov036.md`, 3-4;
both fixed 2026-12-21);
Entralink ambients' room state between runs, `1 << 0xff`, `tierCount` unchecked, the debug page's load seed
(`1-main-ov012.md`; **2026-12-21:** the ambients reset at a run's start, the shift guarded, `tierCount` checked; the
load seed isn't a bug: word 4 is the keyed seed, "load, key 1", as its text says); unchecked tier lookups, `national` unset, the Area page's season loop (`4-dex-entralink.md`) — fixed 2026-12-21;
`pocket = work->pocket` twice in the plain build's `#else` (`5-hooks.md`) — fixed 2026-12-21; the build tools' silent drops and the
habitat file's missing dependency (`6-tools.md`) — fixed 2026-12-21; the Habitat List's 30-species cut (31 areas
exceed it, Pinwheel Forest has 78) — fixed 2026-12-21: the cut made the stamps, the area list's marks and the habitat
NPCs' `PokeDexCheckHabitatList` count only the first 30 (Pinwheel Forest stamped with 48 of 78 unseen, shown in the
emulator); they now count the Habitat Dex's full lists, and the build's note says so (encounters.md, Completion).

## Decisions for the user

- **Fairy and the Entralink's type cards:** `CARD_TYPES = 17`, so a type card is never Fairy; adding it changes the run
  save's layout. — decided (Fairy included) and fixed 2026-12-21 (the run state is RAM only, so no save changed)
- **The Shiny Candy at Virbank's Mart** ("for testing"): keep or remove. — **Removed 2026-12-21** (the user: the debug
  menu replaces it); that clerk's list is vanilla again.
- **The Nightmare Ball** uses the Dream Ball's icon and ball "for now".
- **A Repel turns a double battle into a single** when it keeps one Pokémon away: intended? (Undocumented.) —
  decided and done 2026-12-21: with level scaling, a Repel keeps every random step, surf and rod encounter away
  whatever its level, doubles included, and only the roaming legendaries come through (`encounters.md`, Repel)
- **The one-off trial importers** in `tools/paperwhite2/` (`import_res`, `import_trainers`, `json_diff`, `semantic_diff`,
  `map_sections`, `map_terrain_import`, `member_diff`, `narc_diff`, `events_lenient`): delete or keep. Deleted — fixed 2026-12-21.
- **The tools' tests** (10 `test_*.py`) need pytest, which isn't installed, and nothing runs them. pytest installed in `.venv`, all 261 pass (3 stale expectations fixed); still not in CI — fixed 2026-12-21.

## Features to finish (the wrap-up list)

- **A script command to warp into the Entralink.** A plain warp skips the return spot, the Entralink mode, the comm
  shutdown and the checks; the debug menu's warp (`DEBUG_ACTION_WARP_ENTRALINK`) does them but only exists in debug
  builds. Proposed: `ENTRALINK_RUN_ACTION_WARP_IN`, from a zone whose `entralink_warp` is true (`1-main-ov012.md`).
  — **Built 2026-12-21:** `ENTRALINK_RUN_ACTION_WARP_IN` (49); `scripting.md`'s "Warping into the Entralink".
- **The Entree's records and lists:** still the vanilla background (monolith screen files 5, 12, 14), and "a plain list
  for now" (`3-cgear-small.md`).
- **Roamer icons:** they're 8×8 on the C-Gear Map page (the design said 16×16), importable (Graphics & Palettes →
  C-Gear art → Map roamers), but the Sprite sheets page refuses a 24×8 sheet (fixed 2026-12-21: it takes every size the import does), the shapes have no pixel editor, and
  which roamer gets which colour and cell is a Python table (`ROAMER_ICONS`). No DexNav roamer page exists (the Map
  page's icons replaced it). The gate boards are still to build.
- **Battle-palette icons for Appletun and the Spiky-eared Pichu** (no `icon_battle.png`; a helper's unmerged files are
  in `~/pw2-worktree-leftovers/appletun/`).
- **Multiple shiny palettes per species**, picked from the personality's fixed parts.
- **Unused pieces:** `Spawns_Refresh` (empty), `EntralinkBuffs_GetCount`, `PaperWhite2_LoadIconExtPalette[OfPkm]`;
  EntralinkRun's `GET_ACTOR`, `GET_GIFT_ITEM`, `GIVE_GIFT` and the commands `GetPartyLevel`, `CheckCondition` have no
  script yet; `CGearPocket_Keys` always returns FALSE; the Area page's glow colours are placeholders.

Checked and fine everywhere: no stack buffer given to DMA, no leaked heap allocation, save layouts as documented (and
statically asserted), the script command tables, species bounds past 649, and the follower switch lag fix
(2026-12-07) still in place.

## Documentation (for the documentation step)

Each report's "Doc mismatches" and "Undocumented" sections list them. The largest: `scripting.md` lists only `Interact`
of the hack's 9 commands, and most `INTERACT_ACTION_*`, `ENTRALINK_RUN_ACTION_*` and `POKEMON_CENTER_ACTION_*` are only
in headers; `global-scripts.md` has 10499-10501 as unidentified; `plugins.md` has the wrong command IDs (0x2fa is
`Interact`, 0x2fb `Debug`), the Map page in overlay 85, a drag distance of 4 (6), the calendar zones' cap (179), 38
conditions (39) and a "Pokédex (in progress)" heading; there's no one index of `res/paperwhite2/`'s data files (now `data-files.md`, 2026-12-21; the four schema files are named in their features' docs, the "650 species" docstring and the misplaced `configure.py` comment fixed — fixed 2026-12-21).

Of these, fixed 2026-12-21: the 38 conditions (39 now, plugins.md, moves-and-abilities.md, `constants/battle.h`), the
"Pokédex (in progress)" heading, and report 4's doc mismatches and its "Undocumented" items (Alter Unova in the Season
app's table, `paperwhite2_move_preview.c`'s header, pokedex.md's Likes and Dislikes, Baton's ranks in
entralink-buffs.md and the rank-2 card's line, plugins.md's pointer to the Entralink's battle side and the inverse
chart's note, `BATTLE_BUFFS_MAX` and the Vampiric cap in entralink-buffs.md §5.7).

The C-Gear's (`3-cgear-small.md` and `5-hooks.md`: the Map page's overlay, Party's canvases and menu characters, the
drag distance, `CGearMapLines`, the roamer icons' size, the save button and `SetCommDark` text, the markers' comment,
`LAMP_PALETTE_COUNT`) — fixed 2026-12-21.
