# Review 1: src/paperwhite2/main/, src/paperwhite2/ov012/, their headers, the hack's field scripts

Read-only. Repo at 1a2a6894f9. Every finding was read in the code; confidence in brackets.
Files read in full by three reviewers (Entralink files, the other ov012 files with the scripts that call them, and the
main/ files); the top findings were checked again here.

## Bugs

1. **Interact menu: A can choose a button that is no longer offered** [high]
   `src/paperwhite2/ov012/paperwhite2_interact_commands.c:1086-1090` (UpdateChoice). The A branch checks only
   `menu->cursor != CURSOR_NONE`; the direction keys check `IsOffered` (line 1067). The cursor is set only at creation
   (line 610) and by MoveCursor (1010), so it stays on Feed/Interact across MENU_CHOOSE calls after that button stops
   being offered (IsOffered, line 329: no berries left, or the entry list cleared).
   Failure: route_19.s's Patrat with exactly one berry: open Feed, feed it (10251 eats it, the script loops to
   MENU_CHOOSE), Feed is hidden but the cursor is on it; A opens PANEL_BERRIES with no berries. PrintBerry passes an
   unset `count` to WordSetNumber (garbage number), and A there returns FEED with sBerryFed = ITEM_NONE, so the script
   runs BERRY_REACTION / ItemSub on item 0 and prints "ate the berry" with no name. Same for Interact after LIST_CLEAR
   (shows a stale sEntries[0]).
   Fix: require `IsOffered(menu, menu->cursor)` for A, or reset the cursor in MENU_CHOOSE when its button isn't offered.

2. **Entralink run: max-HP buffs bought in the hub shop don't apply at the run's start** [high]
   `src/paperwhite2/ov012/paperwhite2_entralink_run.c:961` vs `:971`. `EntralinkHubShop_HoldBought` runs before
   `EntralinkRun_KeepParty`; its `EntralinkRun_RefreshMaxHP` (`main/paperwhite2_entralink_run_party.c:270`) returns at
   once because `sRealParty` is still NULL (set at line 79), and `EntralinkRun_GetMaxHP` (hook at
   `src/system/poke_tool.c:1377`) also gives the unbuffed value while KeepParty's copies are made.
   Failure: buy the blue "hp" card in the hub shop, start a run: the copies have vanilla max HP for the first room's
   battle (until the first `EntralinkBuffs_Take` refreshes).
   Fix: call `EntralinkRun_RefreshMaxHP()` after `EntralinkRun_KeepParty`, or move HoldBought after it.

3. **Type cards never roll Fairy** [medium: may be intended, but nothing says so]
   `tools/paperwhite2/entralink_buffs.py:88` `CARD_TYPES = 17` ("TYPE_NORMAL to TYPE_DARK"), used by
   `EntralinkBuffs_DrawType` / `GetTypeWeight` (`ov012/paperwhite2_entralink_buff_offers.c:224-262`) and
   `GetTypeCount` (`main/paperwhite2_entralink_buffs.c`). The hack has TYPE_FAIRY = 18 and ROADMAP lists Fairy done.
   Failure: Type Affinity never offers Fairy; a pure-Fairy team's team-type weights are all 0, falling back to a
   uniform roll over types 0-16. `design/entralink-buffs.md:395` ("any of the 17 types") predates Fairy.

4. **Entralink ambients' state can carry into the next run** [low-medium]
   `ov012/paperwhite2_entralink_ambients.c:233-236`: `sRoomAmbients` resets only when `state->room` changes, never at
   a run's start/end. Failure: lose a run in room 1 while an ambient is fading/fleeing; the next run's room 1 has the
   same number, so the new room's ambient at that index starts mid-fade/flee. Fix: reset it in EntralinkRun_Start/End.

5. **Shiny Candy can flip Wurmple's evolution side, against its header** [high on logic, low impact]
   `main/paperwhite2_shiny_pid.c:19-35`: SHINY_CANDY_CHOICES = 2, the candidates are c and c^4; when both miss the
   `%10 < 5` side the function returns `first` anyway (e.g. old side < 5, candidates 25 and 29). The function's comment
   says "where one does", but `include/paperwhite2/shiny_candy.h:13-14` promises the side always stays. Fix the header
   or widen the search.

6. **Undefined shift for themeless golds** [low; no visible effect on ARM]
   `ov012/paperwhite2_entralink_buff_offers.c:303`: `heldThemes & (1 << entry->theme)` with theme
   ENTRALINK_BUFF_THEME_NONE (0xff); GetHeldThemes (102) and GetTeamWeight (211) guard NONE, this line doesn't.

7. **Encounter data's tierCount isn't bounds-checked** [high that the check is missing, low that it happens]
   `main/paperwhite2_encounters.c:85-87` validates magic, version and outbreakCount but not `tierCount`; the stack
   array `tierCounts[ENCOUNTERS_TIER_MAX]` (line 241) is indexed up to `sHeader.tierCount` (196, 266, 288, 295, 301).
   Only bad packer output triggers it. Similar, lower: `main/paperwhite2_conditions.c:70-93` (`Conditions_IsTableValid`)
   doesn't bound the lists that `Conditions_InList` (292) walks by their stored count.

8. **Debug only: info page's load seed doesn't match its picks** [medium]
   `ov012/paperwhite2_debug_commands.c:~1209-1216`: word 4 shows key 1's load seed while words 2-3's picks use key 0.

Possible, unconfirmed: `main/paperwhite2_pokedex_shortcut.c:42-44` returns `slots[detail.index]` even when no slot
was written (count 0, all eggs / hidden species) or when the opened Pokémon was skipped (index stays 0); not confirmed
the shortcut can be offered then.

Checked and fine: script command IDs 0x2f3-0x2fb (scrcmd_vm.c:871-881, script_sys.c perm rows) match
field_script.inc 755-763 and their argument orders; every EntralinkRun action called by global_10490.s and
entralink.s matches the C's args/results; global_10100.s's Wonder Trade flow (results, variables, money window)
matches pokemon_center_commands.c; global_10250/10850 interaction scripts; save layouts (EntralinkRecords 0x454,
EntralinkProgress ends 0x850, pokedex save's additions within its reserved 0x160, RoamersSave = 0xf8 block); heap
allocations freed everywhere looked (wonder trade, random rooms, reserve pick, battle party); no DMA from stack
buffers; no VBlank code touching run state; type chart incl. Fairy; season maths; prestige packing; trainer scaling.

## Unfinished / dead code

- `Spawns_Refresh` (`ov012/paperwhite2_spawns.c`, declared `include/paperwhite2/spawns.h:162`): empty body, no caller.
- `EntralinkBuffs_GetCount` (`main/paperwhite2_entralink_buffs.c:108`, `entralink_buffs.h:139`): no caller.
- `PaperWhite2_LoadIconExtPalette` / `PaperWhite2_LoadIconExtPaletteOfPkm` (`main/paperwhite2_icon_palettes.c:96-119`,
  `icon_palettes.h:50-52`): no caller outside each other (box, BR and habitat icons use IconExt_Upload).
- EntralinkRun actions handled in `Scrcmd_PaperWhite2_EntralinkRun` but used by no script nor the editor:
  `GET_ACTOR` (10, run.c:2170), `GET_GIFT_ITEM` (17, :2221), `GIVE_GIFT` (18, :2224). GIVE_GIFT would add an item
  without the choice or removing the card: superseded by ADD_CARDS GIFT + TAKE_CARD.
- `GetPartyLevel` (755) and `CheckCondition` (756): no script in res/field/scripts uses them (only the editor's
  command lists), so untested in game.
- `Roamers` (761) is called only from the debug menu (global_10200.s): roamers can't be released in normal play yet
  (ROADMAP.md lists the story part as left, so known).
- Not dead (no direct grep hit): `PaperWhite2_GetAddedDisplayNumber`, `PaperWhite2_IsHiddenSpecies` are used through
  macros in `include/paperwhite2/species.h:43,52,78`.
- No TODO/FIXME/"not yet" markers in scope.

## Doc mismatches

- `docs/paperwhite2/global-scripts.md:103-105`: 10499-10501 are "Not identified", but they are the hack's: 10499
  the run's hidden item (global_10490.s Script_10), 10500 `SCRID_ENTRALINK_RUN_BUFFS` (SELECT's buff list, Script_11),
  10501 `SCRID_ENTRALINK_RUN_START` (skip-round start, Script_12); defines in `include/paperwhite2/entralink_run_actions.h:180,229`.
- `include/paperwhite2/shiny_candy.h:13-14` vs the code (bug 5).
- `include/paperwhite2/interact_actions.h:6-7` says signed values are given and taken as INTERACT_VALUE_ZERO plus the
  value; ADD_MOOD takes arg2 as a plain s16 (scripts do `Interact ADD_MOOD, x, 1`), only results are offset.
- `design/entralink-buffs.md:395` "any of the 17 types" vs Fairy being in the game (bug 3).
- `include/paperwhite2/debug_actions.h:159-163` says the Entralink warp refuses "on a trigger or an NPC": the check
  (`src/ov033/entralink_warp.c` EventEntralinkWarpIn_CheckAllowed) is the player standing *on* a trigger or *inside* an
  NPC's collision box, not next to one; talking to an NPC passes.

## Undocumented for reference (for the documentation step)

New script commands (macros in include/asm/field_script.inc 3800-3870, table scrcmd_vm.c:871-881):

| Command | ID | scripting.md | plugins.md |
| --- | --- | --- | --- |
| GetPartyLevel | 755 | no | yes (brief) |
| CheckCondition | 756 | no | yes |
| ReloadMapHere | 757 | no (only `zone_reload()` global 2823) | yes |
| PartyFieldMoveUser | 758 | no | yes |
| PokemonCenter | 759 | no | yes |
| EntralinkRun | 760 | no | yes (brief) |
| Roamers | 761 | no | yes |
| Interact | 762 | yes (interaction block + action names) | yes |
| Debug (PAPERWHITE2_DEBUG_MENU only) | 763 | no | yes |

scripting.md has no section listing the hack's commands at all; only Interact is covered.

Actions/constants documented only in their headers (no mention in scripting.md or plugins.md by name):
- INTERACT_ACTION_* (all 21: MENU_OPEN/CHOOSE/CLOSE/HIDE/SHOW/SPECIES, GET_BERRY, GET_ENTRY, LIST_CLEAR, LIST_ADD,
  BERRY_REACTION, GET_SCORE, ADD_MOOD, FEED_MOOD, GET_MARKS, SET_MARK, CLEAR_MARK, EMOTE, ACTOR_IN_FRONT,
  SET_CATCH_BONUS, CATCH_BONUS_FROM_MOOD); scripting.md names a few by short name (GET_MOOD, ADD_MOOD, GET_MARKS,
  SET_MARK, EMOTE) and the INTERACT_MOOD_* names.
- INTERACT_MASK_*, INTERACT_CHOICE_*, INTERACT_REACTION_*, INTERACT_MARK_* (FED, FED_LIKED, PETTED, TALKED, ANGERED,
  GONE, SCRIPT_1, SCRIPT_2), INTERACT_EMOTE_* (HEART, HAPPY, SAD, ANGRY, NOTE, POISON, ELLIPSIS).
- ENTRALINK_RUN_ACTION_* (all ~48, 0-47: CAN_LEAVE ... TIER) in include/paperwhite2/entralink_run_actions.h.
- POKEMON_CENTER_ACTION_* (GET_FEE, PAY_FEE, WORD_SET_FEE, HAS_FEE, PAY_BP, GET_BP, *_RELEARNER_FEE, WORD_SET_STAT,
  GET_IV, CHECK_HYPER_TRAINING, MAX_IV, GET_EV, RESET_EV, plus the WONDER_TRADE_* and GET_CHAMPION_DISCOUNT ones
  global_10100.s uses) in include/paperwhite2/pokemon_center.h.
- ROAMERS_ACTION_GET_STATE, ROAMERS_ACTION_GET_ZONE (the release actions are in plugins.md).
- PARTY_LEVEL_* (condition_script.h), SCRIPT_CONDITION_* (generated from res/paperwhite2/conditions/script_conditions.json).
- DEBUG_ACTION_* (debug only; debug_actions.h).

Script IDs: SCRID_POKEMON_CENTER_ATTENDANT_TUBE 2111 (global-scripts.md yes, plugins.md yes);
SCRID_ENTRALINK_RUN_BUFFS 10500 and SCRID_ENTRALINK_RUN_START 10501 (neither doc; see mismatch); SCRID_ENTRALINK_RUN_ENEMY
10498 (global-scripts.md yes). Named globals 10251-10256, 10851-10859, 2823: global-scripts.md and scripting.md's
table, yes.

Flags/variables: EVENT_FLAG_WONDER_TRADE_EXPLAINED (plugins.md yes, scripting.md no); EVENT_FLAG_DAILY_0x0af0
(lottery, global-scripts.md yes); the interaction's 0x8010-0x8018 inputs (global-scripts.md yes); the Wonder Trade's
0x8020-0x8028 (only in global_10100.s's comment); Entralink scripts' 0x8000-0x8004 scratch (only in the scripts).
No new item IDs are defined in this scope (items used: ITEM_XTRANSCEIVER_* in cgear_event.c are vanilla).

## Entralink warp answer

**An ordinary warp command (MapChangeWarp / TeleportWarp to ZONE_ENTRALINK) is not enough.** The C-Gear's and Pass
Power's Entralink entry go through `func_ov033_021773e4` (`src/ov033/entralink_warp.c:56`) →
`EventEntralinkWarpIn_Create(gsys, 0x117, {511, 32, 584}, 0)` (`src/ov035/event_mapchange.c:1239`) →
`EventEntralinkWarpIn_Callback` (:1760), which sets state no plain map change sets:

1. `GameData_SetEntralinkParentSpawnInfo` with where the player stands (EventEntralinkWarp_CreateReturnLocation,
   :1271). The hub's exit (CallEntralinkWarpOut, cmd 651 → EventEntralinkWarp_CreateOut, :1254) and the hack's hub NPC
   (entralink.s:520) return there. After a plain warp it's stale: the last real entry's spot, or an empty spawn on a
   save that never entered.
2. `GameData_SetForceSeasonSync(TRUE)`: the "in the Entralink" switch. It makes the field menu the Entralink's
   (field_menu.c:573), the touch screen the Entralink's subscreen 3 (event_mapchange.c:1620), freezes the season
   (season.c:20), turns off HMs and tile interactions (hm_event.c:109, fieldmap_event.c:1565), blocks the
   Xtransceiver (paperwhite2_cgear_event.c:80), etc. CreateOut clears it again.
3. Shuts the C-Gear comm down (`GameCommSys_ExitReq`, waits for BootCheck, `func_0202be00`), sets the net ID, and
   counts High Link play seconds.
4. Plays the Entralink warp effect, and refuses (script 0x279c) where the zone's `entralink_warp` flag is false
   (res/field/zones/*.json), with a partner (0x27a1), surfing/diving, or standing on a trigger or inside an NPC's box.

The debug menu's warp (`DEBUG_ACTION_WARP_ENTRALINK`, `ov012/paperwhite2_debug_commands.c:559-567`) does exactly
this: `GameEvent_ChainNext(GSYS_GetNowEvent(gsys), func_ov033_021773e4(gsys, GSYS_GetField(gsys)))` with `*wait`,
refusing in the Union Room zones. But it lives in the `Debug` command (763), compiled only with
PAPERWHITE2_DEBUG_MENU, so a release NPC script can't use it.

What a script needs: a release command (e.g. a new `ENTRALINK_RUN_ACTION_WARP_IN` in `Scrcmd_PaperWhite2_EntralinkRun`,
copying the debug case, including its wait for the chained event), called as the script's last action before its end
(the warp event replaces the field; release the NPC/locks first). The NPC must stand in a zone whose `entralink_warp`
is true (e.g. route_1.json yes; aspertia_city_pokemon_center.json false; Pokémon Centers and most indoor zones are
false), else the player sees the "can't warp here" message. Talking to an NPC doesn't trip the NPC/trigger checks
(they test the player's own tile). The script must not run with a partner following (pair flag) or while surfing.
Alternatively set the zone flag in the editor for the NPC's zone, or skip the check by calling
`EventEntralinkWarpIn_CreateCore`-level code directly (not recommended: the checks keep the return spot valid).
