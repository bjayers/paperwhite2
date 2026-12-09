# Wireless-only screens kept as shells (2026-11-23)

Paper White 2 is fully local. A screen that every path of which needs wireless (DS wireless, infrared or Wi-Fi), with
no local purpose at all, is **emptied but kept as a shell**: its process's table (`GameProcFunctions`) stays, under
the same name, but in hack builds its Init, Main and Exit are one function that returns TRUE at once, so the process
ends the frame it starts, draws nothing, allocates nothing and leaves its caller's parameters as they were (each
caller's "nothing happened" value, below). Nothing that refers to the table dangles; the linker drops the code that
only the old functions reached, so most shells shrink their overlay to a few bytes. The plain build is unchanged
(`#ifdef PAPERWHITE2`, the original in `#else`). A screen with any local use is converted instead (icon-screens.md).

Found while converting the party icons (icon-screens.md, phase 5, section 8). How the field's paths were already cut:
the C-Gear's IR, Xtransceiver and Game Sync markers are replaced by the hack's apps (`src/ov079/c_gear_sw.c`,
`sMarkerActions`), and the Pokémon Centers' upstairs counters run the Day Care attendant (script 2101, was the Union
Room), the Wonder Trade (10100, was the Wi-Fi Club) and Training Services (10105, was the Global Terminal): the
wireless script commands (`MapChangeUnionRoom`, `NetConnectWiFiClub`, `NetConnectWiFiBattle`, `NetConnectGTS`,
`NetConnectGTSNegotiation`, `NetConnectBattleVideo`) are only in those scripts' `#else` branches, and no other
script uses them.

**To reuse a shell:** put the original functions back in the table (delete the `#ifdef PAPERWHITE2` branch), then give
it a path: a script command, a C-Gear marker (`CGearSw_GetActionApp`) or a title menu item. Its icons are still on the
fallback (the banks; icon-screens.md section 1), so convert them as the other screens were.

## The shells

| Screen | Files and overlay | What was kept | How it was reached | Proof it is wireless-only |
| --- | --- | --- | --- | --- |
| **Linked trades: the trade box and the offer** | `src/ov194/pokemontrade_proc.c` (the tables), `pokemontrade_2d.c`, `pokemontrade_nego.c`; overlay 194 | the four network tables (`data_ov194_021c63dc` IR, `data_ov194_021c640c` Union Room, `POKEMONTRADE_WIFICLUB_PROC_FUNCTIONS`, `POKEMONTRADE_PROC_FUNCTIONS` GTS Negotiations) point at `PokemonTrade_Shell`; the in-game and Wonder Trades' table (`data_ov194_021c63ac`, `PokemonTrade_StartRequest4`, the trade scene only) and the GTS's demo tables are unchanged, so the overlay keeps its code | IR (`ov012/event_ircbattle.c`), Union Room (`ov028/union_subproc.c`), Wi-Fi Club (`ov008/event_wificlub.c`), GTS Negotiations (`ov001/event_gtsnego.c`) | each of the four is a network link; in-game trades (`ov033/fld_trade.c`) and the Wonder Trade (`paperwhite2_wonder_trade.c`) use type 4, which skips the box (`PokemonTrade_Init`: `type < 4` loads the box) |
| **Wi-Fi Club** | `src/ov173/wifi_p2pmatch.c`, overlay 173 (43.6 KB → 9 KB) | `WIFICLUB_PROC_FUNCTIONS` → `WifiP2PMatch_Shell`; the club's `mode` stays 0, which the event takes as leaving | `ov036/scrcmd_net.c` `NetConnectWiFiClub` ← `global_10100.s` (`#else`) | Wi-Fi only |
| **IR ranking** (the Feeling Check's ranking) | `src/ov180/irc_ranking.c`, overlay 180 (8.5 KB → 64 B) | `IRC_RANKING_PROC_FUNCTIONS` → `IrcRanking_Shell`; its parameter has no result | `ov175/irc_compatible.c` ← the IR menu ← `CallIRC` ← the C-Gear's IR marker | infrared only; the marker is gone |
| **Game Sync** (its process and menu) | `src/ov199/gsync_state.c`, `gsync_menu.c` (`gsync_disp.c` drew the icon), overlay 199 (27.8 KB → 12.8 KB) | `GSYNC_PROC_FUNCTIONS` → `GSync_Shell`, `GSYNC_MENU_PROC_FUNCTIONS` → `GSyncMenu_Shell`; the event's result stays none (leave) | `ov000/event_gsync.c` ← the C-Gear's Game Sync marker | Wi-Fi only; the marker is gone. The title's Game Sync Settings is another process (`game_sync_settings_proc.c`), untouched |
| **GTS** | `src/ov214/worldtrade.c` (`worldtrade_box.c` drew the box), overlay 214 | `WORLDTRADE_PROC_FUNCTIONS` → `WorldTradeProc_Shell`; the event reads no result | `ov004/event_worldtrade.c` ← `NetConnectGTS` ← `global_10105.s` (`#else`) | Wi-Fi only |
| **The beacon view** (the C-Gear's log, touch screen mode `FLD_SUBSCREEN_ID_ENTRALINK`) | `src/ov084/beacon_view*.c`, overlay 84 (15.6 KB of the beacon view → the C-Gear's Pocket page) | `beacon_view.c`'s five entry points (`BeaconView_Init`, `_Exit`, `_Update`, `_Draw`, `_CheckEvent`) do nothing; the other three files build nothing in hack builds; overlay 84 holds the C-Gear's Pocket page (plugins.md, C-Gear, Pocket) | only the C-Gear's log button (`TOUCH_LOG`), gone (design/entralink.md, "Getting in and out") | the passer-by log, Pass Powers and missions came from beacons; nothing else sets the mode |
| **The Funfest mission view** (the touch screen during a mission, mode `FLD_SUBSCREEN_ID_FUNFEST`; 2026-12-04) | `src/ov085/fmission_view.c`, `fmission_view_setup.c`, `fmission_log_accessor_fv.c`, overlay 85 (11 KB of the view → the C-Gear's Map page; its Party page since 2026-12-05) | `fmission_view.c`'s five entry points (`FMissionView_Create`, `_Free`, `_Update`, `_IsPrinting`, `_CheckEvent`) do nothing; the other two files build nothing in hack builds; overlay 85 holds the C-Gear's Party page (plugins.md, C-Gear, "Party's menu"; the Map page until 2026-12-05, now in overlay 82) | only `FieldSubscreen_GetOverrideScreen` while `getStatusOfFesMission` is non-zero, which needs `LinkFestival_StartMission`: the monolith's mission select (not in the hack's screen table, the Entree's menu), overlay 157's start event (the beacon view, a shell, and `FunfestMissionStart`, only after `entralink.s`'s hack `VMReturn`); the festival is made fresh at boot | no mission can start: the Entralink's are gone (the roguelike uses the hub, not missions) and joining one needs beacons |
| **Multi battle list** | `src/ov171/vs_multi_list.c`, overlay 171 (5 KB → 32 B) | `VS_MULTI_LIST_PROC_FUNCTIONS` → `VsMultiList_Shell`; its parameter is input only | `ov010/event_make.c`, after the link's timing sync, from the Union Room's and IR's battles | DS wireless or IR only |
| **Battle video rankings** (the Battle Recorder's online list) | `src/ov268/br_bvrank_proc.c`, overlay 268 (shared with the local video screen, which is kept) | `BR_BVRANK_PROC_FUNCTIONS` → `BrBvRank_Shell`; the Battle Recorder's process stack goes back to its menu | only the Global Link mode's menu 7 (`ov271/br_btn_data.c`), set by `ov003/event_battle_video.c` ← `NetConnectBattleVideo` ← `global_10105.s` (`#else`); the Vs. Recorder's own menus never push it | Wi-Fi only |
| **Battle Competition** (Wi-Fi and live; its cards and team lists in `ov262/wifibattlematch_view.c`) | `src/ov290/wifibattlematch_sys.c`, overlay 290 (6 KB → 1.1 KB), and the title menu (`src/ov162/startmenu.c`) | `WIFIBATTLEMATCH_PROC_FUNCTIONS` → `WifiBattleMatchSys_Shell`; the title menu no longer lists Battle Competition (as Unova Link) | the title menu's Battle Competition (unlocked by `aspertia_city.s`'s `StartMenuUnlockItem 1`), and the field's `NetConnectWiFiBattle` ← `global_10105.s` (`#else`) | every card and team screen needs a cup entry, which only Wi-Fi or a live tournament's infrared delivery gives (`digitalcardcheck.c`: "no card" while the cup's ID is 0) |

| **Dream Radar** (phase 6; Unova Link's receiving of what the 3DS app wrote, its legend scenes and the 12 icons of the Pokémon it brings, `cygnus_flow.c`) | `src/ov332/key_system_main.c` (the top menu), `cygnus_flow.c`; overlay 332, shared with the Key System and Memory Link, which are kept | Unova Link's process and top menu are unchanged; in hack builds the top menu's Dream Radar item goes straight back to the menu, and the Dream Radar's work is never made (`CygnusFlow_Init`/`_Exit` and the `CygnusFlow_SeqMenu` push under `#ifndef PAPERWHITE2`). Its code stays in the overlay (global functions, so the linker keeps them; −32 bytes) | only Unova Link's top menu, which only the title menu's Unova Link opens: gone from the hack's title menu (`ov162/startmenu.c`); the game clear (`ov012/event_game_clear.c`) and the Key System script command (`ov012/scrcmd_keysystem.c`) open Unova Link in its game-clear mode, which starts at the Key System's game-clear flow (only a wireless error in a key exchange pops back to the top menu, and so to the shell) | it only receives what the 3DS app Pokémon Dream Radar wrote to a retail card (`src/system/cygnus_save_control.c`, `CYGNUS_DATA_CARD_OFFSET`); a hack's card (flashcart, TWiLight Menu++, an emulator) never gets that, so it has no local use |

Overlay 290 was the highest overlay in main RAM, so the DS arena, which starts at its end, gains its 5 KB: 0x4240 →
0x55e0 (memory.md).

**Kept as they are:** the party list's partner parties (`ov165/plist_battle.c`, `showPartners`): a mode of a local
screen, set only by the Union Room, the Battle Competition and the Wi-Fi Club's battles, all shells or unreachable
now; the battle party list without partners is local and converted. Other wireless screens with no Pokémon icons (the
IR menu, the Union Room, the wireless Xtransceiver, Mystery Gift's receiving, Game Sync Settings) are outside this
pass: wireless-removal-approach's final pass.

**The info bar's lamps** (2026-12-06): the bar along the top of the field menu's touch screen, the battle's, dowsing's
and the Pokéwood briefing's (`InfoWin`, `src/system/infowin.c`) no longer draws its IR, ONLINE and WIRELESS lamps
or reads the network's state: only the clock and the battery (plugins.md, C-Gear, "The info bar without
wireless").

**Tested** (py-desmume, a copy of the save): the ROM boots, the title menu lists Continue, New Game, Mystery Gift,
Game Sync Settings, Nintendo WFC Settings and Mic Test, the game continues to the field, the save report, the party,
the C-Gear and a Center's PC box open and close as before. The shells themselves can't be reached, which is the point.

## The final pass, round 1 (2026-12-08)

The first round of the final wireless removal (ROADMAP, "Final wireless removal"): code that is strictly for wireless
and that nothing local needs, in the overlays under the field's arena (12 and 36), the boot, and the title menu. Every
cut is `#ifdef PAPERWHITE2` (a stub or nothing) with the original in `#else`, so the plain build is unchanged. A file
whose definitions are all cut keeps only the stubs that other code still references; the linker keeps what is linked
(`-nodead`), so only emptied definitions free bytes. **To restore** one, delete its `#ifdef PAPERWHITE2` branch (and,
for the IR menu, the `#ifndef PAPERWHITE2` around `ACTION_IRC`'s case in `c_gear_sw.c`; for the Funfest display, the
four guards in `fieldmap.c`; for the boot, the guard in `main.c`), then give the screen a path again.

### What was cut

| Group | Files | What the hack build has | Why it is wireless-only | Arena (debug build) |
| --- | --- | --- | --- | --- |
| 1a, field menus and the link's field | `ov036/ircbattlemenu.c`, `ov012/event_ircbattle.c` | nothing; `ACTION_IRC`'s case gone from `CGearSw_EventMain` (`ov079/c_gear_sw.c`) | only `CallIRC`, from the C-Gear's IR marker, which the hack's `sMarkerActions` replaced | 0x4460 → 0xa1a0, +23,872 bytes (overlay 36 −0x4f00, overlay 12 −0xe40) |
| | `ov036/comm_entry_menu.c` | stubs: `CommEntryMenu_Create` NULL, `_Update` `COMM_ENTRY_MENU_CANCELLED`, the rest nothing | the Union Room (unreachable), the musical's "with friends" desk (`global_10450.s`: `MusicalComm 12/13` only after "Launch DS Wireless Communications?", `L_0556`) and the Battle Subway's multi with a friend (`global_10330.s`: `Tool 403/404` only after `Tool 400`, `BSubwayComm_InitNet`, on the modes 6 and 7 path); the local musical (`MusicalCall`) and the local Subway, NPC partner included, never use it. A cancel is what each caller takes as backing out | |
| | `ov036/field_fmission_info.c` | nothing; `fieldmap.c` keeps `fmissionInfo` NULL and skips its four calls | the Funfest mission's time and score sprites; no mission can start (the mission view's shell, above). It ran at every field load (its actors and a task manager) and every frame | |
| | `ov036/union_mine_pms.c` | stubs (no lines) | the Union Room's chat (`ov034`, `ov082/union_subdisp.c`), unreachable: no `MapChangeUnionRoom` | |
| | `ov012/comm_player.c`, `ov036/field_comm_actor.c` | stubs that do nothing and find nobody; the comm actor's three move code functions empty, for `field_actor_movedata.c`'s table | the link's players on the field, made only by the Union Room and the Colosseum (`ov028`, `ov034`); no actor uses `MOVE_CODE_COMM_ACTOR` | |
| 1b, beacons and deliveries | `ov012/game_beacon_set.c` | the 43 `GameBeacon_Broadcast*` functions empty; their ~40 local callers stay | each only filled this player's beacon to send (`GameBeaconSys->mine`) or scored a Funfest mission; nothing local reads `mine` | 0xa1a0 → 0xbee0, +7,488 (overlay 12) |
| | `ov012/game_beacon_search.c` | stubs for the game comm table (`system/game_comm.c`) and `height_ex.c`: nothing made, finished at once | the beacon search, which `GSYS_CanBootGameComm` (FALSE) never starts | |
| | `ov012/delivery_irc.c`, `ov012/delivery_beacon.c` | stubs whose receiving never starts | Mystery Gift (gone from the title), the live Battle Competition (a shell), the download play (ov196); the Trial House's download (Black 2's) takes a failed start as nothing received, as the original does | |
| | `ov012/event_colosseum_battle.c` | `EventColosseumBattle_Create` NULL | the Union Room's battles (`ov028/union_subproc.c`), unreachable | |
| | `ov036/scrcmd_net.c`'s `NetConnectWiFiClub`, `NetConnectGTS`, `NetConnectGTSNegotiation` | each returns FALSE, doing nothing | only in `global_10100.s`'s and `global_10105.s`'s `#else` branches | 0xbee0 → 0xbfa0, +192 |
| 3, the title menu | `ov162/startmenu.c` (`StartMenu_InitItems`; the WFC icon starts hidden), `system/game_sync_settings_proc.c`, `ov197/mystery.c`, `ov182/dwc_raputil.c` | the menu: Continue, New Game, Mic Test. `GAME_SYNC_SETTINGS_PROC_FUNCTIONS` → `GameSyncSettings_Shell` (ARM9 main), `MYSTERY_GIFT_PROC_FUNCTIONS` → `MysteryProc_Shell` (overlay 197), `DWC_UTILITY_RESET_PROC_FUNCTIONS` → `DwcRapUtil_Shell` (overlay 182; `DWC_UTILITY_PROC_FUNCTIONS`, the Game Sync event's, unchanged) | Mystery Gift receives by wireless, infrared or Wi-Fi only; Game Sync Settings and Nintendo WFC Settings only set up Wi-Fi. The leave cases in `StartMenu_Leave` stay, unreachable | 0xbfa0 → 0xc100, +352 (ARM9 main) |
| 2, the boot | `system/main.c` (`GameInit`) | no `GFL_NetBoot`, `setupDownloadPlayConfig`, `downloadPlayConfigForWifi` | they started the Wi-Fi library (DWC's check of the console's Wi-Fi settings, with its overlays swapped in and out), made the 40 KB child heap that the network's sessions are made in (`HEAPID_DLP`, 0x9e80 of `HEAPID_USER`) and the wireless config in it (`wih_dwc.c`'s `_localcfg`, used only by the wireless init). Nothing else allocates from `HEAPID_DLP`; `GFL_NetInit` falls back to its caller's parent heap without it | 0xc100 → 0xc120, +32; `HEAPID_USER` +40,592 bytes free |

**In all:** the debug build's arena 0x4460 (17,504 bytes) → 0xc120 (49,440), +31,936; the release build's 0x81c0
(33,216) → 0xfe80 (65,152), the same +31,936. `HEAPID_USER` free (py-desmume, a copy of the user's save): the title
menu 972,952 → 1,013,544 bytes, the field 110,696 → 151,288, +40,592 everywhere (the DLP heap and its header).

### Kept, with the evidence (the hack check)

Every file above was checked with `git diff w2-original` (only the decomp's renames since the tag, no hack change),
for `PAPERWHITE2` hooks (none), and against `src/paperwhite2/`, `include/paperwhite2/`, the hack's scripts and the
plugins doc (no calls). Kept:

- **The assertion screen's reserve:** `GFL_NetHeapInit` (`HEAPID_NET`, 0x4920 of `HEAPID_USER`) and
  `GFL_NetErrInit` (its buffers, inside that heap). A failed `GFL_ASSERT` calls `AssertFailErrorDisp`, which frees
  this heap so that the "An error has occurred" screen can load its font and text from `HEAPID_USER`, and
  `GFL_NetErrIsReady` needs the buffer pointer set; the hack relies on that screen (STATUS.md 2026-10-29, the script
  ID 2820; plugins.md, "Adding global scripts"). Without it a failed assertion would go on silently.
- **The beacon system** (`GameBeaconSys_Create`, `_Update`, ARM9 main): the Join Avenue's field (`ov137/resort_field.c`)
  calls `GameBeaconSys_SetAvenuePeople` and `_SetEnabled`, many beacon functions assert the system exists, and its
  update returns at once while the network isn't initialized. The avenue's visitors are the hack's own
  (`PaperWhite2_JoinAvenue_AddOwner`, `ResortField_AddInitialEntries`; `JoinAvenue_MergeExisting` turns away beacon
  visitors), so emptying the broadcasts (above) changes nothing there.
- **The game comm system and the festival:** `GameCommSys_*` and `LinkFestival` stay as they are: the Entralink's
  warp (`ov033/entralink_warp.c`) waits for `GameCommSys_BootCheck` to say no connection, the Funfest levels' gimmick
  (`ov130/gimmick_funfest_levels.c`) has hack hooks, and the per-frame calls (`GameCommSys_Main`,
  `LinkFestival_Update`, `GFL_NetErrUpdate`, `GFL_NetErrShow(0)`, the field's `GameCommSys_FieldCreate`/`_FieldDelete`,
  `GFL_NetHoldScan`, `Field_GetCommKind` for the `GameCommGetStatus` script command, `fieldmap_proc.c`'s
  `SEQ_END_COMM`) each return at once with no comm booted; their code is shared, so cutting them frees nothing.
- **`ov012/intrude_work.c`** (144 bytes; the Entralink's reads), **`ov036/field_wfbc.c`** (White Forest's city state for
  the map loader, `field_g3d_mapper.c`; local), **`ov012/scrcmd_network.c`** (`FieldSubscreenDisable` and the comm
  pause commands that local scripts use; it has hack hooks).
- **`ov012/mystery_gift_pokemon.c`:** the Pokémon Centers' delivery person (`ov033/pdw_postman.c`) still hands out the
  gifts stored in the save (`PdwPostman_FindMysteryCard`).
- **`ov012/bsubway_comm.c`** (1.3 KB) for now: `Tool 400` (`BSubwayComm_InitNet`) and its sends and timing waits
  follow the multi-with-a-friend choice in `global_10330.s`; stubbing them safely means cutting that choice in the
  script too (round 2).
- **Mic Test** (Chatot's Chatter), the local Xtransceiver (overlay 259), the Key System and Memory Link (overlay 332),
  the IR genuine-card check at New Game (`GameBeaconSys_CheckGenuineCard`, overlay 338, the IR port directly).

**Left for round 2:** the wireless libraries in ARM9 main (about 70 KB: NitroWiFi, DWC, the WM and IR layers, `net.c`
and its devices), with the per-frame calls above once their callees go; `bsubway_comm.c` with its script choice; the
musical's and the Battle Subway's wireless menu choices themselves (their entry menu now cancels at once).

**Tested** (py-desmume, a copy of the user's save; `c-gear-templates/screenshots/wireless1_*.png`): the title menu
lists Continue, New Game and Mic Test only (the WFC icon hidden), the cursor moves through the three, Mic Test runs
and goes back to the title; Continue to the field (Route 4), walking, the C-Gear's X focus, the Xtransceiver from
the C-Gear (the contacts list), the C-Gear's Save (saved), Options, the Party page and its menu, the Join Avenue
with its visitors (the same as the main build's), the debug menu's warp to the Entralink (the hub as the main
build's, then walked north into the forest), a wild battle on Route 5 (Gothita).

## The final pass, round 2 (2026-12-08)

The wireless libraries linked into ARM9 main, the Battle Subway's and the musical's wireless choices, and the beacon
receiving left in main. As in round 1, every cut is `#ifdef PAPERWHITE2` with the original in `#else` (the plain build's
modules still match), and a file whose code nothing local reaches keeps only stubs for the symbols that other objects
(mostly the wireless overlays 11, 30, 31, 181, 182, 189 and 260, whose wireless code never runs on a local path:
overlay 11 is loaded while the Wi-Fi list is made, `initWifi`, for its user data through `dwc_account.c`, and 189
for an in-game trade, but neither reaches these) still link to. The link keeps everything (`-nodead`), so only
emptied definitions free bytes. The symbols each file still had to give were listed from the hack link's objects (each
object's undefined symbols against what the cut files define).
**To restore** one, delete its `#ifdef PAPERWHITE2` branch (or `#ifndef` guards); for the two scripts, their `#ifdef`.

### What was cut

| Group | Files | What the hack build has | Why it is wireless-only | Arena (debug build) |
| --- | --- | --- | --- | --- |
| 1, the wireless libraries in ARM9 main | DWC's Wi-Fi setup and backup (`lib/dwc/src/ac/*`, `bm/*`, `wds/wds.c`, `base/dwc_base64.c`, `dwc_connectinet.c`, `dwc_error.c`, `dwc_init.c`, `dwc_init_version.c`, `dwc_memfunc.c`, `dwc_wdsscan.c`), NitroSDK's NVRAM (`lib/nitro/src/nvram/nvram.c`) and WM (`lib/nitro/src/wm/wm_system.c`, `wm_sync.c`, `wm_standard.c`, `wm_mp.c`, `wm_dcf.c`, `wm_ds.c`, `wm_ks.c`, `wm_etc.c`) | stubs for what the wireless overlays link to, each returning 0, FALSE or NULL; `WMi_CheckInitialized` says not initialized (`WM_ERRCODE_ILLEGAL_STATE`, for `WM_CheckInitialized`, which the DSi's wireless setup in the LTD module calls); `DWC_Auth_GetId` gives zero IDs and `DWCi_GetGameCode` 0, as the originals do with DWC never started (the save's Wi-Fi user data, `wifilist.c`, still makes its profile through overlay 11's `DWCRapCommon_ResetUserData` and `dwc_account.c`, which is kept) | only `DWC_InitForProduction` (overlay 11, the Wi-Fi device's start) read the console's Wi-Fi settings from the NVRAM, and only the wireless overlays call `WM_Init` and the rest of WM; nothing else references the NVRAM functions (the owner's name, birthday and language come from the OS's copy, `OS_GetOwnerInfo`) | 0xc120 → 0x1d240, +69,920 (ARM9 main 0x155d60 → 0x144c40) |
| | the game's network (`src/gfl/net.c`, `net_system.c`, `net_state.c`, `net_handle.c`, `net_command.c`, `net_lower_data.c`, `net_queue.c`, `net_ring_buff.c`, `net_irc_wireless.c`), its signal icon (`wm_icon.c`) and the Wi-Fi beacon scan (`src/system/wih_dwc.c`) | each function returns what the original does with no network (`sNet.pNet` NULL): `GFL_NetIsInitialized` FALSE, `GFL_NetIsEnded`, `GFL_NetIsNotInitialized`, `GFL_NetMainWhileWaiting` and `GFL_NetIsParent` TRUE, `NetHandle_GetOwn` NULL, `NetHandle_IsTimingPairRecv` TRUE (its NULL handle's answer), `NetHandle_GetState` 8, `NetSystem_GetNetId` 0, `WmIcon_GetEngine` 1, `WihDwc_FindFriendInvite` -1; BG 1's offset (the error screen restores it) and the aligned allocations (the camera, the drawing, the party's demo) are kept as they were. `GFL_NetInit` does nothing | `GFL_NetInit` is reached only from wireless screens (the Union Room, the IR and wireless battles and trades, the wireless Xtransceiver, the musical's and the Subway's link, Mystery Gift, the Key System's sharing); round 1 already took `GFL_NetBoot` out of the boot. The hack's own hiding of the icon (`WmIcon_WriteOam`) is gone with it: the icon is never made | |
| 2, the Battle Subway's and the musical's wireless choices | `res/field/scripts/global_10330.s` (`L_09D6`), `src/ov012/bsubway_comm.c` | the Multi and Super Multi Trains no longer ask "Would you like to communicate with a friend...?": they go on with a Trainer partner, as a No did. `BSubwayComm_*` are stubs (a wait finishes at once) for `scrcmd_bsubway.c`'s `Tool 400-406` | the friend's choice led only to `GameCommCheckDSiWiFi`, the IR or DS Wireless menu and `Tool 400` (`BSubwayComm_InitNet`) | 0x1d240 → 0x1db80, +2,368 (overlay 12 0x2a040 → 0x29700) |
| | `res/field/scripts/global_10450.s` (`Script_2`), `src/ov012/scrcmd_musical.c` | the musical theatre's desk for friends (script 10451) runs the solo desk's script (10450, `MusicalCall`); `MusicalComm` 10-20 and the waits only they set are gone | the desk only offered IR or DS Wireless (`MusicalComm 12/13`, the group menu); the solo musical uses `MusicalComm` 0, 21 and 22, which stay | |
| 3, the beacons' receiving in ARM9 main | `src/system/game_beacon.c` (`GameBeaconSys_Receive` and the helpers only it used: the survey count, the log, the mission check, the notices), `fest_mission_beacon.c` (a beacon's mission check, its offers and Pass Powers), `link_festival.c` (`LinkFestival_UpdateMember`, `FestMissionEntry_Clear`), `fest_mission.c` (`FestMissionConfig_FromBeacon`) | nothing | `GameBeaconSys_Receive` was called only by the beacon search (`ov012/game_beacon_search.c`), a stub since round 1, so the receive log stays empty | 0x1db80 → 0x1e6c0, +2,880 (ARM9 main 0x144c40 → 0x144100) |

**In all:** the debug build's arena 0xc120 (49,440 bytes) → 0x1e6c0 (124,608), +75,168; the release build's 0xfe80
(65,152) → 0x22400 (140,288), +75,136. `HEAPID_USER` free is unchanged (title menu 1,013,544, field 151,288): the
heaps are fixed sizes, and the gain is the arena's margin after them.

### Kept, with the evidence (the hack check)

No cut file had a hack change (`git diff w2-original`: renames only) except `wm_icon.c`, whose hook hid the icon that
can no longer be made; nothing in `src/paperwhite2/`, `include/paperwhite2/` or the hack's tools calls them. Kept:

- **`dwc_account.c`** (2.8 KB): the save's Wi-Fi list (`wifilist.c`: its user data, made by `initWifi` through
  overlay 11's `DWCRapCommon_ResetUserData`, the friend checks), the Pal Pad (`ov204/wifi_note.c`, reachable from
  the bag) and `wifi_friend.c` use its friend keys and profile checks, all local. **`wifi_friend.c`** too (the Pal Pad's
  `WifiList_FindFriendKey`).
- **The library version strings** (`cps_version.c`, `socl_startup_version.c`, `ssl_version.c`, `vct_version.c`, 112
  bytes) that the overlays' libraries refer to, and `card_backup_version.c` (the save's card library).
- **`wm_common.c`**: `WM_CheckInitialized` and `NWM_CheckInitialized`, which the DSi's wireless setup (`nwm_setup.c`,
  LTD module) calls; the first now always says not initialized, as it did. `verify_dsi_rom.py` passes.
- **`net_err.c`** whole: the error screen (`AssertFailErrorDisp`, `GFL_NetErrShow`, its shutdown and restore) and the
  per-frame `GFL_NetErrUpdate` (which returns at once, `GFL_NetIsInitialized` being FALSE) share its code.
- **`game_comm.c`, `net_define.c`, `game_beacon.c`'s other functions, `game_beacon_accessor.c`, `link_festival.c`'s
  other functions, `fest_mission.c`'s other functions:** the Entralink's warp, the Funfest levels (overlay 130, with
  hack hooks), the Join Avenue (`GameBeaconSys_SetAvenuePeople`, `_SetEnabled`, `GameBeaconSys_AddAvenueVisitor` kept
  though only the receiving used it) and the field's per-frame checks use them; the accessors are read by the medal
  box's and the C-Gear log's screens, which show what was received (nothing).
- **The script commands `GameCommTryBoot`, `GameCommCheckDSiWiFi`, `GameCommDisconnect`, `WifiListOperation`:** local
  scripts use them (`global_2000.s`, the save; `global_2100.s`, the Pokémon Centers; the Battle Institute, Poké Transfer
  and the Battle Subway's rooms), each a no-op with no connection.
- **The Union Room's code** (overlays 28 and 34) and the Battle Subway's Wi-Fi Train: their overlays don't set the
  arena, so cutting them frees nothing; the Wi-Fi Train's desk is unchanged.

**Tested** (py-desmume, a copy of the user's save; `c-gear-templates/screenshots/wireless2_*.png`): the debug build
boots to the title menu (Continue, New Game, Mic Test; the player's name, Riku, and the save's summary), Mic Test,
Continue to the field (Route 4), walking, the C-Gear's X focus, the Xtransceiver's contacts, Options, the Party page and
its menu, the C-Gear's Save, a save then a reset and Continue, the Join Avenue with the same visitors as the main
build's, the debug warp to the Entralink and its hub, a wild battle (Trubbish on Route 5); the release build boots to
the field and walks. Built and checked, not played: the musical's desk for friends (the built script's `Script_2` jumps
to `Script_1`) and the Multi Train's desk (py-desmume's debug warp leaves the player stuck on the platforms); DSi mode
(py-desmume runs DS mode only; `verify_dsi_rom.py` passes); the error screen (no cheap way to fail an assertion; its
path, `AssertFailErrorDisp` → `GFL_NetErrShow` → `GFL_NetErrShutdown`, only asks `GFL_NetIsInitialized`, FALSE as
before).
