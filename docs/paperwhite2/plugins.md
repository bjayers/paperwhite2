# Paper White 2's own code

The hack's features that were PMC code-injection DLLs (fixed-address hooks) become ordinary C in this source,
compiled with the game's compiler and flags into the module that uses them. Only the hack's build compiles it:
`python3 configure.py w2_us --hack && ninja`. A plain `configure.py w2_us` writes the same `build.ninja` as before
this existed, and its code still passes `ninja build/w2_us/stamps/modules.ok`.

## Where things go

| What | Where |
| --- | --- |
| Code that one overlay uses | `src/paperwhite2/ovNNN/`, linked into overlay NNN (the field is `ov036`) |
| Code that several modules use | `src/paperwhite2/main/`, linked into ARM9 main, which is always loaded |
| Headers | `include/paperwhite2/`, included as `"paperwhite2/name.h"` |
| Data files that the code loads | `res/paperwhite2/<feature>/` (the banner is `res/paperwhite2/banner/`) |

A C file in another directory under `src/paperwhite2/` stops `configure.py`. ITCM, DTCM and the autoloads take no new
code.

## Adding a file

1. Write `src/paperwhite2/ov036/<name>.c` with its header in `include/paperwhite2/`. The linker script names objects
   by their file name alone, so the name can't be one that the game already uses: start it with `paperwhite2_`, as in
   `paperwhite2_field.c`. Follow `docs/code-standards.md`, and write names in English.
2. Run `python3 configure.py w2_us --hack && ninja`. Nothing else is registered: no `delinks.txt` entry, no
   `add_source_file.py`. The build also reconfigures by itself when a file is added.

`configure.py` compiles every C file under `src/paperwhite2/` with the game's flags and `-d PAPERWHITE2`, and
`tools/build/plugin_lcf.py` adds it to dsd's linker script and object list: its `.text`, `.rodata`, `.data` and
`.bss` after the module's original objects in each section, and the object at the end of the module's objects (in its
`-overlay` group for an overlay). So nothing original moves within its module, and only what is placed after the
module moves, which relocations follow, as with `--shift`. The linker runs with `-nodead`, so nothing is dropped even
if nothing calls it. A file with other sections (C++ constructors, for one) stops the build.

## Hooking an original function

The hack's build defines `PAPERWHITE2` for every file it compiles, the game's, the libraries' and the scripts'. A hook
is an edit at the call site in the original C, under `#ifdef PAPERWHITE2` with the original in `#else`, and a
`// Paper White 2:` comment saying what changed and why. The header goes in the same way, after the file's includes.
The example, in `src/ov036/fieldmap.c`:

```c
#ifdef PAPERWHITE2
    // Paper White 2: the example of a call into the hack's code, which counts the frame as the original does
    field->framesSinceStart = PaperWhite2_NextFieldFrame(field->framesSinceStart);
#else
    field->framesSinceStart++;
#endif
```

`PaperWhite2_NextFieldFrame` (`src/paperwhite2/ov036/paperwhite2_field.c`) returns its argument plus one, so the
field behaves as before. Only a complete file (`complete` in `delinks.txt`) is linked from its C, so a hook goes in a
complete file; an incomplete one would have to be finished first. The original function grows by the hook, so the
code after it in its module moves, which is fine.

## The ARM7 BIOS

Any change to ARM9 main's bytes changes its first 0x4000 bytes, the secure area, since the build info there holds
main's compressed size, and a hook in an overlay usually changes main too, since main calls into the overlays. dsd
then needs the Blowfish key from a DS's ARM7 BIOS to compute the DSi header's values again. Put your own dump, 16 KB,
at `orig/bios7.bin` (ignored, never committed) and run `configure.py` again; the hack's build passes it to
`dsd rom build --arm7-bios`. Without it the build stops at `build/paperwhite2.nds` with dsd's message about the
secure area, after the link and the memory check.

## DS Protect

Hack builds never run DS Protect, the game's anti-piracy library (`lib/dsprot`: overlay 337, and a copy linked into
the party list's overlay 165). Loaders such as nds-bootstrap (TWiLight Menu++ on a 3DS) disarm it with patches at
the original game's addresses. Once the hack's code moves (any growth of ARM9 main moves every overlay, and
`--shift` moves everything), those patches miss, DS Protect sees the loader, and its responses break the game: a
`--shift 0x100` build went black on loading the save, the first map change, which runs it, while melonDS ran it.

Each site does under `PAPERWHITE2` what it does when DS Protect finds nothing: the checks then call the callback the
game put first in the pair (`DSProtCheckArgs.nop`, or overlay 165's `callback`) once, with the same arguments, and
return what it returns. So overlay 337 is never loaded and `DSProt_Init` and the checksum loops are gone, but the
callbacks still run:

| Site | What runs instead |
| --- | --- |
| `GameSystem_Init` (`src/system/game_system.c`), at boot | `GameSystem_DSProtNop1` (creates and deletes the trial house's heap) and `GameSystem_DSProtNop2`; `seed`, `flag` and `size` keep their values, so the badge loop doesn't run |
| `EventBattleCall_Callback` (`src/ov012/event_battle.c`), states 5 to 7 | `EventBattleCall_DSProtNop1` (two `GFL_RandomMT` calls) and `EventBattleCall_DSProtNop3`; `seed` stays a multiple of 0x1933 |
| `EventMapChangeCore_Callback` (`src/ov035/event_mapchange.c`), states 1 and 3 | `EventMapChange_DSProtNop` twice, which does nothing |
| `PokeListProc_Exit` (`src/ov165/pokelist.c`) | `PokeListProc_DeleteHeap`, which deletes the list's heap and returns `&result` (TRUE) |

Nothing outside `lib/dsprot` references `DSProt_Init` or `DSProt_CallRunChecks*` in a hack build. Overlay 337 is
still in the ROM, and overlay 165's copy still decrypts itself when that overlay loads, which checks nothing.

## Memory

`ninja` writes `build/w2_us/memory.txt` and stops if the program doesn't fit (`tools/build/check_memory.py`).

- On a DS the main arena starts at the end of the highest overlay in main memory, and the game takes heaps of a fixed
  size from it at boot (`HEAP_SETUP_NTR` in `src/system/gfl_use.c`, 0x1a9e00 bytes, plus about 8 KB of tables). In
  the original the arena starts at overlay 290's end, `0x021fd0c0`, and runs to `0x023e0000`, so about **220 KB**
  (`0x37140`) after the heaps is unused. That is the budget for all of the hack's code and data together.
- NitroSDK reads the arena's start from `OV290_BSS_END`, a linker symbol of the highest overlay in the original. Once
  another overlay grows past it, it would end inside the heaps, so the hack's build defines the SDK's
  `SDK_MAIN_ARENA_LO` (the end of the highest overlay, whichever it is) and `OS_GetInitArenaLo`
  (`lib/nitro/src/os/os_arena.c`) returns that under `PAPERWHITE2`.
- Every byte added to ARM9 main moves every overlay and the arena, so it costs the budget. An overlay costs it only
  once it, or an overlay placed after it, ends above the highest one: overlay 36 can grow **0x4d40 bytes (19 KB)**
  before that, then takes the budget. Overlays that are never loaded together are placed side by side, so their growth
  doesn't add up, only the highest counts.
- On a DSi the arena starts after the LTD module, at `0x02700000`, so there the overlays have about 5 MB.

- **The original's layout is kept** (`tools/build/plugin_lcf.py`, `keep_original_order`): each overlay is placed after
  every overlay wholly below it in the original ROM (the extract's `arm9_overlays/overlays.yaml`), not only after the
  ones dsd's script names, so two overlays apart in the original stay apart however much one grows. Without it the
  field overlay (ov036) grew into the battle menus' memory (ov285-ov290), and melonDS DS's JIT with literal
  optimisations froze after battles while hardware didn't (STATUS.md, 2026-11-05). It cost about 9 KB of the budget.
  Since 2026-12-08 the user targets hardware and emulators with that JIT setting off, and one exception is made:
  `PLACED_AS` places the C-Gear's Pocket (84) and Party (85) pages as Home (79) is, at the slot's start, rather than
  after overlay 83 (the beacon view's common code, 0x600 bytes), which they were loaded with in the original. The
  hack loads each page's overlay alone (`src/ov036/field_subscreen.c`, `sCGearPagesCode`, where Home would be) and
  the two modes that load 83 with 84 or 85, the beacon view and the Funfest mission view, can't be reached
  (`design/wireless-shells.md`); `GFL_OvlLoad` would refuse the overlap and assert if one ever were. Overlays placed
  after 84 and 85 (89-137 but 121, and 210) get 79-88 in their `AFTER`, so they still never overlap what they didn't in the
  original. The arena gained 0x600 (the chain 85 → 94 → 285 → 287 → 290 ends at it).

- **Never hand VRAM or palette loads a stack buffer.** The stack is in DTCM, which DMA can't read, and the GX loads
  (`GX_LoadBGPltt`, `GFL_BGSysUploadStdPalette`, character and screen loads) copy by DMA: from a local array they
  load whatever main memory holds at that address. Build the data in the work (the heap) or a static table. Found
  when the Pokédex's dimmed head bar came out green (2026-11-07).

- **A heap that runs out halts the game.** `GFL_HeapAllocate` calls `OS_Terminate` on a failure, which looks like a
  freeze with the screen still drawn. The Pokédex detail screen's heap (`HEAPID_POKEDEX_DETAIL`, `pokedex_detail.c`)
  is 0xa0000 in the hack, 64 KB over the original: the info page had about 25 KB free with a caught Dewott shown, and
  its next sprite (about 11 KB, plus 16 KB for its characters while they load) didn't fit (2026-11-07). It now has
  about 90 KB free on every sub-page. To measure a heap, walk its NitroSystem block lists in an emulator (the free
  list at the heap handle + 0x24, the used list at + 0x2c; each used block's GFL header names the file and line).

So a large plugin goes in the overlay that runs it (the field's in `ov036`, a battle feature in the battle's
overlay), and only what every module needs goes in main. The Following Pokémon runtime fits in the field's overlay
plus the budget.

A new overlay isn't practical yet: dsd builds every module from one in the extracted ROM (its `config.yaml`, delinks
and the extract's `overlays.yaml`), the overlay digests in main's `.data` have room for the 344 original overlays
only, and a new overlay file would take a file ID before the game's files.

## Port order

1. MoveEffectiveness and TypeIcons (battle): done, see below.
2. ToggleableSeasons: done, see below (Seasons), with the Season app at the Centers' globe (Season app).
3. Following Pokémon (`bjayers/pokeweb-serverless`, `runtime/following-pokemon/`), with its data in
   `res/paperwhite2/following/`.

## Ported plugins

Both battle plugins came from `bjayers/pokeweb-serverless`, `runtime/battle-type-hud/` (bundle 0.4.24), White 2 only.
Their code runs in the battle view's overlay 168, so it is in `src/paperwhite2/ov168/`. Each plugin is one file and one
header, and each hook calls it where the plugin's DLL redirected a call (`THUMB_BRANCH_LINK`) or a function pointer in
a literal pool (`OFFSET`). The plugins' checks that they were in the game they were built for are gone: pointers
aren't checked against main RAM's DS and DSi bounds, and the game's functions and structs replace the addresses and
offsets. For that, `BtlvGauge` (with `BtlvGaugeEntry` and `BtlvGaugeMon`), `BtlvInput` and `PaletteFade` (with
`PaletteBuffer` and `FadeControl`) moved from their `.c` files into their headers, unchanged. Together the two cost
about 10 KB of the memory budget (overlay 168 is the highest overlay of the battle).

### Type Icons (angular wedges)

The "Solid" style, TypeIconsSolidW2 0.3.24-solid (`battle_type_hud.cpp` with `ICON_VARIANT_SOLID`, `hud_common.h`,
`assets-solid.h`), the DLL in the hack's ROM. It colors the light face at the left of each battler's name box with its
types, in single, double and triple battles, and shifts the header's text to make room.

- `src/paperwhite2/ov168/paperwhite2_type_icons.c`, `include/paperwhite2/battle_type_icons.h`. The wedges' masks and the
  name boxes' native pixels are tables in the C file, copied from `assets-solid.h`; the types' colors are data,
  `res/paperwhite2/type_colors.json` (a fill and an edge, 8-bit RGB, for every type, with `type_colors.schema.json`),
  which `tools/paperwhite2/type_colors.py` packs into `paperwhite2/type_colors_config.h` (BGR555, in the build's
  generated includes) and the editor's Graphics & Palettes > Type icons edits.
- Data: the installer's panel expansion (`panel_expansion.py`, `panel-expansion.json`) is in `res/graphics/btlv/`:
  `438.png` (the player's name box in single and double battles) has 8 more blank tiles (32x144 instead of 32x128),
  and `439.ncer` a third OAM piece (`0x40f4, 0x81bc, 0x20`). Packed, `a/0/1/1` members 438 and 439 equal the hack
  ROM's. The code checks for that piece and draws nothing on a box without it.

| Hook (White 2) | Where | What |
| --- | --- | --- |
| `0x021dfa6a`, `0x021dfa7c`, `0x021dfa8e` | `BtlvEffect_AddGauge` → `BtlvGauge_SetBattleMon` | `PaperWhite2_TypeIconsSetBattleMon`: takes the old wedge off, sets the mon, attaches to it |
| `0x021dfabe`, `0x021dfad0`, `0x021dfae2` | `BtlvEffect_AddGaugeByPkm` → `BtlvGauge_SetPartyPkm` | `PaperWhite2_TypeIconsSetPartyPkm`: takes the wedge off |
| `0x021df2b4` | `BtlvEffect_Main` → `BtlvGauge_Update` | `PaperWhite2_TypeIconsUpdate`: paints again what changed |
| `0x021f0070`, `0x021dfb00` (pointer) | `BtlvGauge_FreeResources`, `BtlvEffect_DelGauge` → `BtlvGauge_Hide` | `PaperWhite2_TypeIconsHide`: takes the wedge off |
| `0x021ef884` | `BtlvGauge_Delete` → `BtlvGauge_FreeResources` | `PaperWhite2_TypeIconsRelease` before it: takes every wedge off |
| `0x021efc78`, `0x021efe2a`, `0x021dfc00` (pointer) | `BtlvGauge_SetBattleMon`, `BtlvGauge_SetPartyPkm`, `BtlvEffect_SetGaugeStatus` → `BtlvGauge_SetStatus` | `PaperWhite2_TypeIconsSetStatus`: hides the wedge under a status, paints it after a cure |
| `0x021f0614`, `0x021f061c`, `0x021f062e`, `0x021f1602` | `BtlvGauge_Show` → `BtlvGauge_DrawName`, `DrawSex`, `DrawLevel`; `BtlvGauge_UpdateLevelUp` → `DrawLevel` | `PaperWhite2_TypeIconsBeforeText` and `AfterText` around each |

### Move Effectiveness Preview

MoveEffectivenessW2 0.4.1 (`move_effectiveness.cpp`, `move_colors.h`, `move_immunity.h`, `move_layout.h`). It colors
damaging moves' names by their matchup against the opponent: on the move screen in single and rotation battles, and in
double and triple battles on the selected move's name, which it carries above the target cards.

- `src/paperwhite2/ov168/paperwhite2_move_preview.c`, `include/paperwhite2/battle_move_preview.h`.
- The colors are the ones the hack's installer wrote into its DLL (its six configurable bytes, at file offset
  `0xba4`): super effective `0x7ecc` (light blue), resisted `0x2f7e` (yellow), immune `0x4210` (gray), in place of the
  plugin's yellow `0x2b5e`, grayish blue `0x62b3` and red `0x211f`. They are `MOVE_PREVIEW_COLORS` in the C file.
- The matchups come from the battle's `BtlCalc_GetTypePairEffectiveness`, so in an Entralink run with the inverse type
  chart (`EntralinkBattle_IsInverse`, the hook in `btl_calc.c`) the preview shows the inverse matchups too.

| Hook (White 2) | Where | What |
| --- | --- | --- |
| `0x021eadc4`, `0x021ee018` | `BtlvInput_SetScreen` (move screen), `BtlvInput_SetupMoveScreen` → `BtlvInput_DrawMoveTiles` | `PaperWhite2_MovePreviewAfterDrawMoves`: reads the moves' types and colors their names |
| `0x021eaa86` | `BtlvInput_SetScreen` → `BtlvInput_ClearScreen` | `PaperWhite2_MovePreviewBeforeClear` and `AfterClear`: carries the selected move's name to the target screen |
| `0x021eb2a6`, `0x021eb65c` | `BtlvInput_CheckInput`, `BtlvInput_MoveScreenMain` (both calls) → `BtlvInput_KeyInput` | `PaperWhite2_MovePreviewAfterKeyInput`: colors again for the cursor's target |

### Hidden stats on the summary screen

The summary's skill page (`src/ov207/p_sta_skill.c`, overlay 207) shows HP and the five stats on the top screen, with
"« STATS »" in its title bar. L or R switches the six rows to their EVs and IVs: in each row's part of the white panel,
a blue EV bar (0-252), the EV and the IV, and a red IV bar (0-31), the bars rounded, with a dark outline round a white
track, drawn into the rows' windows with fills (`PStaSkill_DrawHiddenBar`). Each EV bar's track is white up to the most
that stat can still reach, min(252, EV + 510 - the six EVs' sum), and grey from there to 252, the part it can no
longer reach: no grey while the sum is low, the right ends grey near 510, and at 510 each bar is grey past its blue. The
bars are 20 pixels wide, so the EV's column (bar 122-142, EV ending at 163) and the IV's (IV ending at 185, bar 190-210)
stand apart. "EV" and "IV" stand over their columns in the title bar, in the small font (font 1, `smallFont`), where
the empty bar's tiles cover « STATS »; the title's text is in the bar's own palette row (sub BG row 1, the window's
`HIDDEN_TITLE_PALETTE`), white (index 1) with the bar's dark red (index 4, 15,1,2) as its shadow, since the font's row
14 has no dark red; the HP bar and its frame are hidden. The rows' windows are 19 tiles wide in hack
builds instead of 16 and 14, to the panel's edge on the HP's row (x 216), which BG 4's 768 tiles allow (754 used). L
or R again switches back, and the view stays across Pokémon and pages until the summary closes. What L and R do is a
small "L" and "R" in the title bar, 15 pixels either side of "EV IV", or of « STATS » with the stats: the game's archives
have no L or R button art that the summary could use. L stands at the same place in both views (x 134, its right end
at "EV"'s left less 15): with the stats, « STATS »'s 7 tiles show 3 tiles left of their place (`HIDDEN_PAGE_NAME_SHOWN_X`,
the letters at 152-205, R 15 pixels after them at 223, `HIDDEN_PAGE_NAME_RIGHT`), the empty bar's tiles in the 3 they
leave, so the gap between L and « is 14 pixels, the tiles' nearest to 15. R can't line up too: « STATS » is 54 pixels
wide and "EV IV" 30, so with the EVs and IVs R is at 201. Everything
is under `PAPERWHITE2` in that file (`showHidden`, `PStaSkill_PrintStatRows`, `PStaSkill_PrintHiddenTitle` and the
`HIDDEN_` constants at the top: the columns and bars in screen pixels, the title's places, the colors of the font's
palette), and the text is at the end of the summary's bank, `res/text/system/p_sta_sys.txt`. The rows use `PKM_PARAM_EV_*`/`PKM_PARAM_IV_*` of their own stat, the same parameters
the stat calculation (`PokeParty_RecalcStats`) and Hidden Power read.

### Debug menu

`PAPERWHITE2_DEBUG_MENU`, defined in every hack build but a release build (`configure.py`, beside `PAPERWHITE2`;
Release builds, below): START in the field, on grid maps and rails, starts `Script_2` of `res/field/scripts/global_10200.s` (script 10201,
`SCRID_PAPERWHITE2_DEBUG_MENU` in `src/ov036/fieldmap_event.c`), where the original's field doesn't use START. That
file is the original's `dummy.ev`, whose range 10200-10249 (`GLOBAL_SCRIPT_TABLE`) held only its empty Script_1, which
no script, zone or code starts; the menu moved there from `field_event.ev` (`global_10130.s`), which had 3 IDs left and
is back to the original's. Its text is the end of `global_10200.txt`, the file's own bank: a new bank would be a new
member of the script text archive and a line in `generated/script_text_banks.txt`, which the matching build packs
too. Every menu is a labeled block of the one script, so the submenus take no script IDs:

```
DEBUG                           L_DebugMenu
  Party...                        L_DebugParty: "Target: <species> (slot n)"
    Next target                     the party's next Pokémon, after the last the first
    Set EVs...                      the six stats, then 0 / 128 / 252 (the 510 total isn't enforced)
    Set IVs...                      the six stats and All, then 0 / 15 / 31
    Set level...                    number: the level's first experience, then the stats; the moves stay
    Nature...                       number (0-24), with the nature's name
    Make shiny                      the Shiny Candy's PID (PaperWhite2_MakeShinyPID); not an Egg; on a shiny of a
                                    group with alternate shiny palettes, its next one (Shiny variants, below)
    Friendship...                   0 / 70 / 255
    Heal party                      PokeParty_RecoverAll, as a Center
    Give Pokémon...                 number: species, its form (only for a species with more than one), then level;
                                    to the party, or the PC when it is full
    Level 100                       the target to level 100's experience and stats; the moves stay
    Party to level 100              the same for every Pokémon of the party but Eggs
    Add prestige                    the target's Prestige level up by one, at level 100 (Prestige levels, below)
  Items...
    Give item...                    number: item (with its name), then how many (1-999)
    Give key items                  the safe ones (below), each the Bag doesn't have
  World...
    Time: <Off|period>              Off / Morning / Day / Evening / Night / Late night
    Season: <Off|mode>              Off / Spring / Summer / Autumn / Winter
    Weather: <Off|weather>          Off / Clear ... Diamond dust, then White mist (9), Tints 10, 11, Sandstorm 2, Tints 13, 14
                                    (WEATHER_SUNNY to WEATHER_TINT_14; the tints and the dark ones, below)
    Flag get/set...                 number (1-0xbf7), then its state with Set / Clear
    Variable get/set...             number (0x4000-0x41ae), then its value with Change value...
  Encounters...
    Always shiny: ON/OFF            EVENT_FLAG_DEBUG_ALWAYS_SHINY
    No wild encounters: ON/OFF      EVENT_FLAG_DEBUG_NO_WILD_ENCOUNTERS
    Fewer step encounters: ON/OFF   EVENT_FLAG_DEBUG_FEWER_WILD_ENCOUNTERS: a quarter of the step rate
    No wanderers: ON/OFF            EVENT_FLAG_DEBUG_NO_WANDERERS (Wanderers, below)
    Triple battles: ON/OFF          EVENT_FLAG_DEBUG_FORCE_TRIPLE (0xbde): every wild encounter the new encounter data
                                    makes (not fishing) is a triple battle, partners from the whole area
                                    (PaperWhite2_Encounters_RollPartner), a double with two able Pokémon, a single
                                    with one; a wanderer's battle takes two partners too (CreateWanderer)
    Wanderers now                   the first 3 drawn: how many, and each one's species, level, shininess and state
    Force species: <Off|species>    number, 0 for Off; then its form, for a species with more than one
    Wild form: <Off|form>           number: the forced species' form, 0 to its forms count - 1 (Off after a new species)
    Wild level: <Off|level>         number, 0 for Off
    Roamers...                      the roaming legendaries (Roaming legendaries, below):
      Release all                     the script command's release of every roamer not released yet
      Roamers now                     each roamer's route and state, four a page (the clocks counted first)
      Bring one here                  a roamer picked from their list onto the player's route, if one of its own
      Heal one                        full HP, no status; a knocked out one back now
      Respawn the knocked out         every knocked out roamer back now, rerolled
      Freeze movement: ON/OFF         the roamers' clocks stop counting (a field of their save)
      Run out their clocks            the next zone change moves each roamer off the player's route
      Reset all (unreleased)          the roamers' save cleared
  Player...
    Warp to last Pokémon Center     the town of the last Center used, at its fly spot, as Teleport
    Warp to zone...                 number (0-614, with its place name), at the zone's fly spot
    Entralink                       the Pass Power app's warp in, and its refusal where vanilla refused (below)
    Walk through walls: ON/OFF      EVENT_FLAG_DEBUG_WALK_THROUGH_WALLS
    Money...                        Set money... (number, 0-9999999) / +100000
    Entralink buffs...              a buff set to a level (entralink-roguelike-prototype.md)
    Entralink records...            Reset records; Entree White / Black Lv +1; Entree ranks: reset
    Player poses...                 the player's special forms as the original's scripts play them, held until A:
                                    Item received (sequence 16, form 4), Saving (32, form 5), Center counter (64,
                                    form 6, facing up, its only direction), Ball throw (128, form 9); then sequence 8.
                                    The forms set the player's extra state, so the follower is recalled and comes back
                                    on the next step, as after the original's item and Center poses
    Interaction test                the Pokémon interaction menu on the actor in front (Pokémon interaction menu)
    Swap boy/girl sprite            the player's field sprites only (DEBUG_OVERRIDE_PLAYER_SEX, until a reset): the
                                    model changes at once (FieldPlayer_DebugSetSex) and the field's next load keeps it
                                    (MAP_LOAD_PLAYER); the save's sex, the C-Gear and everything else stay
  Info                            zone and place, x/y/z (or the rail's line, front and side), season and mode,
                                  time of day, weather, follower
  Conditions                      All pages, or one: World and tiles / Party and seeds / Sample rules (each debug
                                  sample's match) / Sample pick (Conditions, below)
  Follower...                     the Following Pokémon's steps and waiting item, Set steps..., Force a pickup,
                                  Clear waiting item, Rules now (following-pokemon.md, Dialogue rules, gifts and steps)
  Memory                          the sprite cache, texture and palette VRAM, billboards and materials, with peaks;
                                  Reset peaks (Memory readout, below)
  Close
```

**Sprite limits** (`include/paperwhite2/sprites.h`, `#ifdef PAPERWHITE2` in `fieldmap.c` and
`field_actor_billboard.c`): the sprite cache holds 48 object codes (the original's 32) and the field billboard system
96 materials (64). A sprite loaded on demand is asked for only where a cache entry is free past the loads on their
way and a 32 KB block of texture VRAM is free (`FldBillboardActor_HasRoom`, which tries one through the linked-list
manager and frees it); otherwise its actor waits, and `FldBillboardActor_UpdateAsyncActorSetup` asks again once there
is room. The original asked anyway, and a sprite that found no entry kept its VRAM and never showed. The Overworld
Editor's sprite bar reads the cache's size from the header.

**Memory readout.** What the field has loaded, to see how near it is to its limits: the sprite cache's entries in use
of 32, those loaded on demand, the most in use at once and the sprites that found no entry (and so never showed); the
field billboard system's billboards (of 128) and materials (of 64); the texture VRAM in use (of 384 KB: 3 slots, as
`FieldRoutine_Open` makes the G3D system), the most in use at once, the largest block that could be allocated now and
the allocations that failed; and the palette VRAM's the same, in bytes (of 16 KB). The peaks count from when the field
was made (a warp, a battle or a menu makes it again) or Reset peaks. The VRAM is counted by wrapping NitroSystem's
default allocation functions after the field's `GFL_G3DSysCreate` (`src/paperwhite2/main/paperwhite2_vram_stats.c`),
which every allocation goes through; the largest free block is found by trying sizes through the managers' own
functions. The sprite counts are `#ifdef PAPERWHITE2_DEBUG_MENU` lines in `field_actor_billboard.c`.

A block shows its list, compares the result in 0x8020 with its entries and jumps to each one's block; B, Back and
anything else go back to the menu above it (B on the top menu closes it). A list entry's label is formatted with the
script's words like a message, so a block runs a `..._WORDS` action before its list to put each entry's state in them
("Always shiny: ON", "Time: Evening"). A toggle flips its flag and shows its list again, with the new state. The
script's work variables are listed at the top of its Script_2.

**One command, many actions.** The menu's work is done by one script command, `Debug action, arg1, arg2, result`
(0x2fb), which runs the action with the two arguments, each a value or a variable, and puts what it returns in the
variable result (the script uses 0x8025). So a new option needs a new action, not a new opcode. The actions are
`#define`s in `include/paperwhite2/debug_actions.h`, not an enum, since the script includes the header too; the handler
is `Scrcmd_PaperWhite2_Debug` (`src/paperwhite2/ov012/paperwhite2_debug_commands.c`), a switch on the action. The
EV command that this replaced, `PokePartySetEV slot, param, value`, is now `DEBUG_ACTION_PARTY_SET_EV`. "The target" is
the party's Pokémon that the Party menu changes, the first until Next target picks another; "the number" is the value
of the last number entry.

| Action | Arguments | What it does, and what it returns |
| --- | --- | --- |
| `FLAG_WORD` (0) | word, flag | ON or OFF in the word; the flag |
| `FLAG_TOGGLE` (1) | flag | flips it; its new state |
| `PARTY_WORDS` (2) | | the target's species in word 0, its slot (from 1) in word 1; FALSE without a target |
| `PARTY_NEXT` (3) | | the next party slot becomes the target |
| `PARTY_SET_EV` (4) | stat (`DEBUG_STAT_*`), value | the EV, then `PokeParty_RecalcStats`; value in word 2, stat's name in word 3 |
| `PARTY_SET_IV` (5) | stat or `DEBUG_STAT_ALL`, value | the same for IVs (0-31) |
| `PARTY_SET_LEVEL` (6) | | the number's level: `setLevel` (the level's first experience, then the stats); moves unchanged |
| `PARTY_SET_NATURE` (7) | | the number's nature (`PokeParty_SetNature`), then the stats; its name in word 3 |
| `PARTY_MAKE_SHINY` (8) | | the Shiny Candy's PID (`PaperWhite2_MakeShinyPID`, now in main); `DEBUG_SHINY_DONE`, `_ALREADY` or `_EGG` |
| `PARTY_SET_FRIENDSHIP` (9) | value | `PKM_PARAM_HAPPINESS`; not on an Egg (whose field is its steps) |
| `PARTY_HEAL` (10) | | `PokeParty_RecoverAll` |
| `PARTY_LEVEL_100` (49) | | the target to level 100 (`setLevel`) |
| `PARTY_ALL_LEVEL_100` (50) | | every Pokémon but Eggs to level 100 |
| `PARTY_ADD_PRESTIGE` (51) | | the target's prestige level + 1, its shown level in word 2; FALSE below level 100 or at the greatest |
| `GIVE_POKEMON` (11) | species | at the number's level, made as `PokePartyAdd` makes one (`addPkmToParty`, else `GameData_AddBoxPkm`); `DEBUG_GIVE_PARTY`, `_BOX` or `_FULL` |
| `GIVE_ITEM` (12) | item | the number of them, `BagSave_AddItem`; name in word 0, count in word 2; whether it fit |
| `GIVE_KEY_ITEMS` (13) | | each of `sDebugKeyItems` the Bag lacks; how many, also in word 0 |
| `WORLD_WORDS` (14) | | the time, season and weather overrides' states in words 0-2 |
| `SET_DAY_PERIOD` (15) | 0 off, or a `DAY_PERIOD_*` + 1 | the time of day override |
| `SET_SEASON` (16) | 0 off, or a season + 1 | locks the season mode (`PaperWhite2_SetSeasonMode`), saving the replaced mode; 0 sets it again |
| `SET_WEATHER` (17) | 0 off, or a `WEATHER_*` + 1 | the weather override, and the field's weather at once (`GetWeatherAll`, `FieldWeather_RequestChange`, `SetNowWeather`) |
| `FLAG_GET` (18) | | the number's flag in words 0 (decimal) and 1 (hex), ON/OFF in word 2; its state |
| `FLAG_SET` (19) | set | sets or clears the number's flag |
| `VAR_GET` (20) | variable | its ID in words 0 and 1, its value in word 2; its value |
| `VAR_SET` (21) | variable | sets it to the number |
| `ENCOUNTER_WORDS` (22) | | the species and level overrides' states in words 2 and 3 |
| `SET_WILD_SPECIES` (23), `SET_WILD_LEVEL` (24) | | the override to the number, 0 for off |
| `WARP_LAST_CENTER` (25) | | `EventMapChangeTeleport_Create`, chained after the script, which waits a frame and ends |
| `WARP_ZONE` (26) | | the number's zone at its fly spot (`LoadZoneSpawnInfoCheckRail`, `EventMapChange_CreateForFly`); FALSE, without a warp, for a zone whose fly spot is 0, 0, 0 |
| `WARP_ENTRALINK` (54) | | `func_ov033_021773e4` chained after the script, the Pass Power app's Entralink button: it waits for any connection to close, then `EventEntralinkWarpIn_Create` at (511, 32, 584), which saves where the player was and plays vanilla's "warped to the Entralink" script, or its "can't warp here" one where `EventEntralinkWarpIn_CheckAllowed` refuses (the zone's `entralink_warp` flag, surfing, on a trigger or an NPC) or with a partner. Walking south off the hub's walkway asks to go back (`entralink.s` Script_14) and returns there. FALSE in the Union Room's zones, whose field loads overlay 34 instead of 33 |
| `MONEY_SET` (27), `MONEY_ADD_THOUSANDS` (28) | -, thousands | the money to the number, or plus arg1 thousand up to 9,999,999; in word 0 |
| `INFO` (29) | | the Info message's words 0-9; whether the player is on rails |
| `NUMBER_BEGIN` (30) | kind (`DEBUG_NUMBER_*`), start | starts a number entry; its first value (below) |
| `NUMBER_SHOW` (31) | | the number in word 0, its name in word 1, the step in word 2; the kind's message |
| `NUMBER_ADJUST` (32) | change (`DEBUG_NUMBER_STEP_*`) | plus or minus the step, or the step times or over ten |
| `NUMBER_GET` (33) | | the number, kept as the kind's last |
| `CONDITIONS_WORLD` (34) | | the conditions' world in words 0-10 (season, time, weather, zone, parent, exterior, terrain under the player and the follower, the follower) |
| `CONDITIONS_PARTY` (35) | | the lead in words 0-4, the party level, adjusted level and wild range in 5-8, the zone loads and seeds in 9-12; FALSE without a lead |
| `CONDITIONS_RULES` (36) | first | up to three debug samples from first: names in words 0, 2, 4, yes/no in 1, 3, 5; how many |
| `CONDITIONS_PICK` (37) | | the samples' pick with a check seed (0, its seed in 1), with the load seed twice (2, 3), a keyed seed (4) |
| `FOLLOWER_WORDS` (38) | | the follower's species, steps, total steps and waiting item in words 0-3; FALSE without one |
| `FOLLOWER_SET_STEPS` (39) | | its steps since its last gift to the number (kept up to 4095) |
| `FOLLOWER_PICKUP` (40) | | `FollowingDebug_ForcePickup`: the item in word 3; whether one was found |
| `FOLLOWER_CLEAR_ITEM` (41) | | forgets its waiting item |
| `FOLLOWER_RULES` (42) | | the talk rule that would be chosen now (0), its priority (1), the matches (2), the ambient (3) and pickup (4) rules |
| `ROAMERS_RELEASE_ALL` (65) | | `Roamers_Release(ROAMERS_TARGET_ALL)`, then the field's weather again; how many, also in word 0 |
| `ROAMERS_PAGE` (66) | page | four roamers' species, route (place name, or none) and state in words 3n to 3n + 2; FALSE past the last |
| `ROAMERS_WORDS` (67) | | the roamers' species in words 0-7 (the pick list's labels), Freeze movement's state in word 8 |
| `ROAMER_BRING` (68), `ROAMER_HEAL` (69) | roamer | `Roamers_DebugBringHere` (FALSE off its routes, or caught), `Roamers_DebugHeal` |
| `ROAMERS_RESPAWN` (70), `ROAMERS_FREEZE` (71), `ROAMERS_RESET` (72), `ROAMERS_EXPIRE` (73) | | every knocked out one back (how many); Freeze movement turned over; the save cleared; every clock at 0 |

**Number entry.** The game has no number input that a script can open: the Bag's and the shops' quantity selectors are
parts of their apps, and no script command asks for a number. So the menu has its own, `L_DebugNumber`, a subroutine
that every number uses: after `Debug DEBUG_ACTION_NUMBER_BEGIN, kind, start, 0x8025` it shows the kind's message
("Species 25: Pikachu", "Zone 427: Aspertia City", "Flag 3033 (0x0bd9): OFF") and a list of +step, -step, Step x10,
Step /10, Done and Cancel, with the cursor kept on the entry last picked, until Done (0x8024 1, the number in 0x8025)
or Cancel or B (0x8024 0). The step starts at 1 and stays within the range's largest power of ten; plus or minus stops
at the range's end, and from the end goes round to the other end. The kinds (`sDebugNumberKinds`) give the range, the
message and the name: level 1-100, nature 0-24 (its name), species 1-649 (its name), item 1-638 (its name), count
1-999, flag 1-0xbf7 (its hex and state), variable 0x4000-0x41ae (its hex), value 0-65535, money 0-9999999, zone 0-614
(its place name), wild species 0-649 and wild level 0-100 (0 shows "(off)"), and a form, 0 to the last form of its
species (the species' personal form count; Give Pokémon's species or the forced wild species), with the species' name
and the last form shown. An entry starts at the target's level or
nature, the money, the current zone, the override, a variable's value, or else the last number entered of the kind.
The state lives in overlay 12 (`sDebugNumber`), which stays loaded while the script runs. A two-number option keeps the
first in 0x8026.

**Overrides and their hooks.** The overrides that hold a value (the time of day, the weather, the wild species and
level, and the season mode a lock replaced) are RAM in main (`src/paperwhite2/main/paperwhite2_debug.c`,
`include/paperwhite2/debug.h`), so a reset turns them off; the on/off toggles are flags (below), which the save keeps.
Each hook is under `PAPERWHITE2_DEBUG_MENU` with the original in `#else`:

| Option | Hook | What changes |
| --- | --- | --- |
| Time | `GetRealTimeDayPeriod` (`src/system/rtc.c`, main) | returns the override's period: every caller of the field's time of day (NPCs, encounters, `IsDayPeriodNight`). The save's adventure time (`GameData_GetDayPeriod`, ov012) isn't changed |
| Time (lights) | the field's two `FieldLight_Update`/`FieldLight_Create` seconds (`src/ov036/fieldmap.c`) | `PaperWhite2_Debug_GetDaySeconds`: half an hour into the period's first hour in the season (`GetLightChangeHoursForSeasons`), so the lights match |
| Season | none: `PaperWhite2_SetSeasonMode` | a locked mode, as the Season app sets it; the season changes at the next map change into an exterior. Off sets the saved mode again; after a reset there is none to restore, and the lock stays as a normal setting |
| Weather | `GetWeatherAll` (`src/system/zone_weather.c`, main) | returns the override before every other source, so every zone, indoors too, has it on entry and on a seamless zone change; set from the menu it also changes the field's weather at once |
| Flag/variable | none | `EventWork_FlagGet/Set/Reset`, `EventWork_GetWkPtr` |
| Always shiny | `FieldEncount_CreateWildPkm` (`src/ov036/enc_pokeset.c`) | rolls the PID up to `ALWAYS_SHINY_ROLLS` (0x4000) times until it is shiny: grass, surfing, fishing and `EventWildBattleCall_CreateStatic`'s scripted encounters. Gifts, eggs and trainers' Pokémon aren't affected |
| No wild encounters | `EventWildBattleCall_CreateRandom` (`src/ov036/field_encount.c`) | returns no battle before the step's roll; Sweet Scent and other forced encounters still happen |
| Force species, wild level | `EventWildBattleCall_CreateRandom`, after `FieldEncount_GenWilds` | `PaperWhite2_Debug_OverrideWilds`: each wild Pokémon's species (with the forced form where the species has it, else form 0, no item, a random sex and no hidden ability) and level; the wanderers take it too. Roaming Pokémon, N's Pokémon and scripted battles keep theirs |
| Walk through walls | `FieldPlayerGrid_UpdateMovement` (`src/ov036/field_player_grid.c`) and `FieldPlayerRail_GetHitBits` (`src/ov036/field_player_nogrid.c`) | the player's step only. On grids it turns on the grid's forced step (`GridMoveInput.force`, always off in the original), which clears every collision bit but the map's edge (`ACTOR_COLL_OUT_OF_BOUNDS`) and lets the player walk onto water and surf onto land; ledges are walked over, not jumped. On rails every bit but the rail's ends (bit 1). Other actors still collide |
| Warp to last Pokémon Center | none: `EventMapChangeTeleport_Create` (ov035) | the respawn index of the last Center (`GetReturnLocationIdx`), its town's fly spot, as Teleport and a blackout use |
| Warp to zone | none: `EventMapChange_CreateForFly` | the zone's fly spot (`ZoneHeader`'s flyX/Y/Z, the same `LoadZoneSpawnInfoCheckRail` as Teleport): the only entry point a zone's header has without loading its events. 600 of the 616 zones' headers (`fly` in `res/field/zones/*.json`) have one, interiors too; the 16 at 0, 0, 0 (some of Castelia City's buildings among them) are refused with a message |
| Info's follower | `PaperWhite2_FollowingGetSpecies` (`src/paperwhite2/ov036/paperwhite2_following_field.c`) | the follower's species, or none |

**Give key items** adds the Bicycle, Dowsing MCHN, Super Rod, VS Recorder, Gracidea, Reveal Glass, both DNA Splicers,
the Permit, the Oval and Shiny Charms, the Exp. Share, the DexNav and the Version Key (`sDebugKeyItems`; the hack's
items are in [items.md](items.md)). It leaves out, as its message says, the
items that events give, check or take back (the Light and Dark Stones, the Dragon Skull, the Grams, the Plasma Card,
the Colress Machine, the Grubby Hanky, the Dropped Items), those that come with their feature's setup (the Medal Box,
the Prop Case), the Liberty Pass, the Xtransceivers (given at the start, one per sex), and the Key Items pocket's
leftovers from the other games.

The Pokédex submenu (Fill Pokédex, Give National Pokédex, actions 52 and 53) and the Entralink records' readout (Show
records, action 60) were removed on 2026-12-08 to give the field memory back; their numbers stay unused.

**Adding an option.** For a new action: its `DEBUG_ACTION_*` number in `debug_actions.h` (after the last), its `case` in
`DebugCommands_Run`, and its messages at the end of `global_10200.txt`. Then in the script: an entry in its menu's
list (`ListMenuAdd <text>, 65535, <value>`, a value under 0x4000 other than `DEBUG_LIST_BACK`), its `WorkCmpConst` and
`VMJumpIf` after `ListMenuShow`, and its block, which runs `Debug DEBUG_ACTION_<NAME>, arg1, arg2, 0x8025` and jumps
back to the menu. For a number, the block calls `Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_<KIND>, 0, 0x8025`,
`VMCall L_DebugNumber`, and checks 0x8024 (a new kind is a `DEBUG_NUMBER_*` and a row of `sDebugNumberKinds`, with its
message). For a toggle: a flag from the debug block (Flags, below) named in `generated/flags.txt`, a
`Debug DEBUG_ACTION_FLAG_WORD, <word>, <flag>, 0x8025` before the list with `{0100:<word>}` in its label, and a block
with `Debug DEBUG_ACTION_FLAG_TOGGLE, <flag>, 0, 0x8025`. For a submenu: an entry in the list above and a block, whose
Back and B jump back up. Removing the define from `configure.py` removes the menu, its command, its code and its
hooks; the text stays.

The hack's script commands follow the original's last, 0x2f2, in `EVCMD_TABLE` (`src/ov012/scrcmd_vm.c`), each with
its row in `EVCMD_PERM_TABLE` (`src/ov012/script_sys.c`): the conditions' two (0x2f3, 0x2f4) and `ReloadMapHere`
(0x2f5, Version places below), `PartyFieldMoveUser` (0x2f6, HMs by learners below), `PokemonCenter` (0x2f7) and
`EntralinkRun` (0x2f8, Entralink roguelike below), `Roamers` (0x2f9, Roaming legendaries below) and `Interact`
(0x2fa, Pokémon interaction below) under `PAPERWHITE2`, then `Debug` (0x2fb) under `PAPERWHITE2_DEBUG_MENU`, last, so
that a build without the menu keeps the others' IDs. The user's reference for all of them is
`reference/script-commands.md`. Its entry in
`tools/script/field_commands.json` has a `"hack"` key, which `field_command_table.py` keeps when it writes the table
again from the original ROM and `field_script.py inc` writes above the macro. To add another command (rarely needed
now): its handler under `src/paperwhite2/`, its declaration in `include/paperwhite2/debug_commands.h`, its rows in
both tables, its entry in the JSON, then `python3 tools/script/field_script.py inc include/asm/field_script.inc`.

| Command | ID | Arguments | Handler |
| --- | --- | --- | --- |
| `Debug action, arg1, arg2, result` | 0x2fb (763) | a `DEBUG_ACTION_*`, two arguments, each a value or a variable, and the variable for the result | `Scrcmd_PaperWhite2_Debug` (`src/paperwhite2/ov012/paperwhite2_debug_commands.c`); the actions above. A warp action waits a frame, as the map change commands do |

**Memory.** The menu costs about 4 KB of the budget (the main arena had 159 KB left before it, 155 KB after): the
command's code and tables in overlay 12, the overrides and the shiny PID in main, the hooks. With everything the define
gates since (the flag watch, the Memory readout, the crash report, the roamers', ranks' and spawns' debug functions),
a release build has 0x81c0 bytes (32 KB) of arena left where the debug build has 0x4460 (17 KB), 2026-12-08.

### Release builds

`paperwhite2.options.json` at the repository's root, never committed (`.gitignore`), holds the hack build's options as
one JSON object; the editor's ROM Options page reads and writes it:

```json
{"debugBuild": false}
```

`debugBuild` (`true` when the file or the key is missing, so a plain checkout builds as before) decides whether
`configure.py --hack` defines `PAPERWHITE2_DEBUG_MENU`. `false` is a release build: no debug menu (START does nothing in
the field), no `Debug` command (0x2fb) and no script 10201, no crash report, flag watch or Memory readout, and none of
the functions only they call (`Roamers_Debug*`, `EntralinkRanks_DebugRaise` and `_DebugReset`,
`EntralinkRecords_Clear`, `Spawns_GetGroupInfo`, `PaperWhite2_WanderersGetInfo`, `PaperWhite2_AddPrestigeLevel`,
`FollowingRender_ApplyCamera`, the follower's `FollowingDebug_*`). The save's layout is the same in both (the Entralink
progress keeps `debugMilestones`, which a release build only reads). `python3 configure.py w2_us --hack --release`
makes a release build whatever the file says, and keeps `--release` when ninja configures again. configure prints
`Paper White 2: debug build` or `Paper White 2: release build (no debug menu)`. A hack configure writes the file with
`"debugBuild": true` when it is missing, so that the build depends on it: a change to it configures again at the next
`ninja`. The
Version Key (`ITEM_GALACTIC_KEY`) is given only by the debug menu (Give key items, Give item), so a release build's
player can't get it.

### Crash report

Every debug build (`PAPERWHITE2_DEBUG_MENU`) draws what went wrong over the main engine as a VRAM bitmap, 8-digit hex
words two to a row (`include/paperwhite2/crash_watch.h`, `src/paperwhite2/main/paperwhite2_crash_watch.c`, hooked in
`src/system/main.c`):

- **Red, a freeze:** no main-loop frame for 300 VBlanks. Row 1 the address the interrupt came in at (+ 4) and r12,
  rows 2-3 r0-r3 (the BIOS frame at the top of the IRQ stack); rows 5-8 the main thread's saved pc + 4, lr, sp,
  cpsr, r0-r3; row 10 the running thread and the main thread.
- **Blue, an exception:** through NitroSDK's `OS_SetUserExceptionHandler` (added to `lib/nitro/src/os/os_exception.c`;
  the original drops it). Rows 1-4 the first exception's pc + 4, lr, sp, cpsr (the SPSR, the mode it came from), r0-r3;
  rows 6-9 the main thread's; row 11 the count of exceptions and the context's next words.

Look the addresses up in that build's `build/w2_us/arm9.o.xMAP`: overlays share addresses, so several functions may
match; the module that was loaded tells which. The code check that drew magenta when a loaded module's code changed
(5.6 KB of checksums) was removed on 2026-12-08, with its overlay loader hooks.

### Version places

Each place Unova has as Black 2 or as White 2, and the Underground Ruins' Regi chamber, has a flag or a variable of
its own, which an NPC's script can set (`include/paperwhite2/version_places.h`; design/version-key.md). Set while the
place is as Black 2 has it, clear as White 2 has it:

| Place | Flag or variable | What it switches |
| --- | --- | --- |
| Route 4 | `EVENT_FLAG_BLACK2_ROUTE_4` (0x931, 2353) | the route's zone and map pieces (City Route, Black 2's; Desert Route, White 2's), the warp Castelia Gate and Join Avenue lead to, the Desert Resort's textures, the Dowsing Machine's |
| Reversal Mountain | `EVENT_FLAG_BLACK2_REVERSAL_MOUNTAIN` (0x932, 2354) | the cave its outside and Undella Town lead to (Damp Caves, Black 2's; Fiery Caves, White 2's) |
| Mistralton City | `EVENT_FLAG_BLACK2_MISTRALTON_CITY` (0x933, 2355) | the city's and its gate's map pieces (Greenhouses, Black 2's; Farmland, White 2's) |
| Opelucid City | `EVENT_FLAG_BLACK2_OPELUCID_CITY` (0x934, 2356) | the city's, its gate's and three interiors' map pieces, its textures in the Kyurem freeze, its people's lines (Modern City, Black 2's; Old Town, White 2's) |
| Black City / White Forest | `EVENT_FLAG_BLACK2_BLACK_CITY` (0x935, 2357) | Black City while set, White Forest while clear: the city, its gate and the way back from its Pokémon Center |
| Underground Ruins | `EVENT_WORK_REGI_CHAMBER` (0x4059) | the chamber, in Unova Link's chamber key's place: 0 as White 2 has it, 1 as the Iron Chamber's key has it, 2 as the Iceberg Chamber's (`REGI_CHAMBER_*`; `KeyInfoGetChamberKey` reads it) |

In every place's zones the scripts' version checks (`GameGetVersion`, `ActorMsgVersioned`) see the place's version.
A flag takes effect at the next map change; where the player stands now, the map has to load again:

- **Script 2823** (`global_2800.s`, `SCRID_RELOAD_MAP_HERE`): `RTCallGlobal 2823` after setting the flag or the
  variable loads the map again where the player stands, as the Version Key does, with a fade, so the zone's look and
  its level scripts (the gates' and the Pokémon Centers' exits) follow. 0x8000 is 1 where it did, 0 where it can't (on
  rails, cycling, surfing, the Union Room, the Entralink). It's the script's last thing: the map's actors are new
  after it. In the script language: `set_flag(2353); zone_reload(); end();` (`res/paperwhite2/scripts/globals.json`).
- **The command** `ReloadMapHere result` (0x2f5, 757), which script 2823 runs: `Scrcmd_PaperWhite2_ReloadMapHere`
  (`src/paperwhite2/ov012/paperwhite2_version_key_event.c`).

### What resets flags and variables

Read from the code; the usage tools (`tools/paperwhite2/flag_usage.py`, `var_usage.py`) and the editor's Flag and Var
Reference mark each one's region by it:

| What | When | Where |
| --- | --- | --- |
| Flags 1-0x63 (1-99) | every map change | `FieldScript_ResetMapLocalEvents`, `src/ov012/script_sys.c` (`EventWork_FlagResetRange`, both ends in) |
| Variables 0x4000-0x401e | every map change | the same, `EventWork_WorkResetRange(0x4000, 0x401f)`, whose last isn't cleared: 0x401f is a saved variable |
| Flags 0xaa0-0xb03 (2720-2819), `EVENT_FLAG_DAILY_*` | each day, at midnight | `EventWork_ResetDailyFlags`, `src/system/event_work.c`, from `midnight` (`src/ov012/ev_time.c`); no variable resets daily |
| The defeats of the 12 re-battle trainers (the Pokémon Breeders and four Black Tower bosses) | every map change | `resetRebattleTrainers`, `src/ov012/trainer_script.c` |
| Flags 0x3a1-0x3ac (929-940) | a Funfest mission's start | `ClearFesEventFlags`, `src/ov036/fes_gimmick.c` |
| Flags from 0x4000 (temporary) | never saved | `EventWork_GetFlagBytePtr`, `src/system/event_work.c` |

Not reset, but not free either: variables 0x4031-0x403a are the map replacements' events
(`EVENT_MAP_REPLACE_TABLE`, `src/ov012/map_replace.c`; event 0, 0x4031, is Opelucid City's Kyurem freeze, on while it
holds 0x1220), which `MapReplaceSetEvent` sets by event number, so no script names the variable; and 0x4020-0x402f
are the object codes of the NPCs whose model is `OBJ_CODE_WORK_00` to `_0F` (`src/ov012/field_actor.c`; `_00` to `_0E`
are used, `_0F`, 0x402f's, isn't).

### Flags

The save's event flags that the hack uses, from the blocks the user found unused (`generated/flags.txt`, where each
used one is named with a `# Paper White 2:` comment). New features take theirs from these blocks.

| Block | Purpose | Used |
| --- | --- | --- |
| 0x1f4-0x257 | the hack's seasonal NPC spawns (Frost's editor) | all; don't touch |
| 0x41b | Keldeo | in use |
| 0x41c-0x44b | free | |
| 0x754 | free (was the old season NPC's) | |
| 0x755-0x757 | free | |
| 0x92f-0x95f | the hack's features | 0x92f `EVENT_FLAG_EXP_SHARE_OFF`, 0x930 `EVENT_FLAG_SPAWN_HIDDEN`, 0x931-0x935 `EVENT_FLAG_BLACK2_*` (the places as Black 2's, `paperwhite2/version_places.h`), 0x936 `EVENT_FLAG_DAYCARE_COUNTER_EXPLAINED` (the Centers' Day Care attendant, `design/pokemon-center.md`), 0x937 `EVENT_FLAG_WONDER_TRADE_EXPLAINED` and 0x938 `EVENT_FLAG_WONDER_TRADE_SPECIAL_RECEIVED` (the Wonder Trade's) |
| 0xaef | the user's: the Wurmple daily-feeding mini-event (`route_20.s`), a daily flag | `EVENT_FLAG_DAILY_0x0aef`; don't touch |
| 0xaf0 | the user's: the Pokémon Center lottery girl (`global_10850.s`, set in `aspertia_city.s` too), a daily flag | `EVENT_FLAG_DAILY_0x0af0`; don't touch |
| 0xbd9-0xbde | the debug menu's toggles (0xbdf-0xbf7 freed for the user's events, 2026-12-21) | 0xbd9 `EVENT_FLAG_DEBUG_ALWAYS_SHINY`, 0xbda `EVENT_FLAG_DEBUG_NO_WILD_ENCOUNTERS`, 0xbdb `EVENT_FLAG_DEBUG_WALK_THROUGH_WALLS`, 0xbdc `EVENT_FLAG_DEBUG_FEWER_WILD_ENCOUNTERS`, 0xbdd `EVENT_FLAG_DEBUG_NO_WANDERERS`, 0xbde `EVENT_FLAG_DEBUG_FORCE_TRIPLE` |

Flags elsewhere, even ones no text search finds, may be reached by a base plus an index (hidden items, trainers), so
don't take them. 0x5d0, which the Exp. Share used first, is back to its original name.

### Variables

The saved event variables (0x4000-0x41ae) that the hack's own features use, each found unused by
`tools/paperwhite2/var_usage.py` and named with a `# Paper White 2:` comment in `generated/vars.txt`. New features take
the next unused one (`var_usage.py --check` says whether it is).

| Variable | Name | Use |
| --- | --- | --- |
| 0x4050 | `EVENT_WORK_SEASON_SETTING` | the season's mode (Seasons) |
| 0x4051 | `EVENT_WORK_ZONE_LOAD_COUNTER` | the zone loads, for the conditions' load seed (Conditions) |
| 0x4052-0x4057 | `EVENT_WORK_FOLLOWER_TALK_DAY_0`-`_5` | the Following Pokémon's daily friendship from a talk |
| 0x4058 | `EVENT_WORK_SPAWN_PICK` | the key the zone's NPC spawns were picked for (NPC spawns) |
| 0x4059 | `EVENT_WORK_REGI_CHAMBER` | the Underground Ruins' chamber (Version places) |
| 0x405a | `EVENT_WORK_WONDER_TRADE_COUNT` | the Wonder Trades made, at most 65535, the special reward's pity count (Pokémon Center attendants) |
| 0x405b-0x406f | | free (0x405b-0x405d held the Entralink roguelike's run until step 3, which keeps it in RAM) |

### Seasons

The hack's season setting, revised from the PMC plugin ToggleableSeasons (`gen5-seasons-patch`, `Seasons.cpp`,
northern build), which hooked `Season_GetRealTime`, `Season_GetNext`, `Season_GetPrevious` and
`Calendar_GetDayOfYear`. The revision keeps the plugin's setting and its modes 0-7, so old saves keep their mode, and
drops its workarounds: the banner's walk is decided in one place instead of bending `Season_GetNext` and
`GetPrevious` (the original's again), and the division is the compiler's.

- `src/paperwhite2/main/paperwhite2_season.c`, `include/paperwhite2/season.h`: the setting and the season. In ARM9
  main, since the season is asked for by main (`season.c`, `zone_weather.c`) and by overlays 12, 35, 36 and 302. The
  header is the API that the Season app uses: get and set the mode and the hemisphere, the current season, and the
  `SEASON_MODE_` constants.
- `src/paperwhite2/ov012/paperwhite2_weather.c`, `include/paperwhite2/weather.h`: the weather's date of the day, in
  overlay 12 beside `calender.c`.
- `res/field/weather_calendar/`: the original's weather calendar (`a/0/9/6`), the source to edit, a JSON file per
  zone. `tools/data/weather_calendar_data.py` dumped it and packs it in every build, the matching one too, whose check
  proves it byte for byte (docs/data.md). The hack hasn't changed it yet.

**The setting** is `EVENT_WORK_SEASON_SETTING`, which the original game doesn't use: bits 0-3 the mode, bit 4 the hemisphere
(0 northern, 1 southern, read by the real-time mode only). A mode past 8 is taken as monthly.

| Mode | Season | Banner when it changes |
| --- | --- | --- |
| 0 monthly | The original's: `(month - 1) % 4`, spring in January, May and September | One, of the new season |
| 1-4 | Spring, summer, autumn or winter, always | One |
| 5 weekly | The weeks from Monday, counted from the one 2000-01-01 is in, `% 4`: it changes each Monday | One |
| 6 daily | The days since 2000-01-01 (`RTC_ConvertDateToDay`) `% 4`: it changes each midnight | One |
| 7 real time | Spring from March 21st, summer from June 21st, autumn from September 21st, winter from December 21st; in the southern hemisphere spring and autumn change places, and summer and winter | The original's walk, from the season after the saved one to the new one |
| 8 chaos | A random season other than the game's (`GFL_RandomLC(3)` of the other three), drawn at each map change with a loading screen, so every one into an exterior changes it | None, also on loading a save, on a new game and from the script command |

**When the season changes.** As in the original, only on a map change that closes the field (a warp, Fly, an Escape
Rope, Dig, a fake warp) into an exterior: `EventMapChange_LoadSeasons` asks `GameData_GetSeasons` for the new season
and `EventMapChangeCore_Callback` sets it, before the new zone is loaded, so its seasonal graphics come with it. A
seamless walk from one zone into the next never changes it: `Field_SwapZoneByMatrix` (`src/ov036/fieldmap.c`) only
reads the season, and `Season_Set` (`GameData_SetSeason`) is called from `EventGameOpening_Callback` and the map
change's core only. A new setting therefore shows at the next such map change.

**Chaos draws once.** Only `GameData_GetSeasons`, which only the map change calls, draws a season
(`PaperWhite2_GetSeasonForMapChange`). Every other place that asks for the season of the date asks
`PaperWhite2_GetCurrentSeason`, which for chaos is the season the game has (`GameData_GetSeason`, saved with the game):
the Pokédex's habitats, the 3D demos, the weather's check that the season is current, and the new game's season. The
draw happens on every map change with a loading screen, also into an interior, where it is thrown away, as the
original's season of the date is there. The draw is among the three seasons other than the game's (`(GameData_GetSeason
+ 1 + GFL_RandomLC(3)) % 4`), and the game's is the one the last exterior got, since a draw thrown away doesn't change
it: two exteriors in a row never have the same season. A forced season sync (`GameData_IsForceSeasonSync`) keeps the
season without a draw, as in the original. `GameData_Create` keeps the original's monthly season: it is the season only
until the save's is loaded, and a new game's setting is 0, monthly.

**The banner** is decided by `PaperWhite2_GetSeasonBanner` alone (none, one, or the walk). For none, the map change's
`seasonChanged`, which picks the season's fade and banner on every path (the warp sequences, the fake warp, Escape
Rope, Dig and their spin), stays `FALSE`, and the core compares the two seasons instead, so the season changes with
the ordinary fades. For one, `EventSeasonBanner_CreateFieldTransition` and `...Ex` start at the last season, so each
caller's walk becomes its last banner.

**The weather.** The 24 zones of the original's calendar (`res/field/weather_calendar/`) have a weather for each day
of the year, and neighbors share it on the same dates: Virbank City and both Virbank Complex zones snow on the same
winter days. The original reads today's date, whose month is always the season's there; with the hack's other modes
it isn't, so the hack keeps the calendar and changes the date it reads: each real day picks one date of the original's
year, from the days of the months of the season the game has (by the original's months, `(month - 1) % 4`: spring is
the 92 days of January, May and September, summer the 90 of February with its 29th, June and October, and so on), and
every calendar zone reads its weather of that date through the original's `Calendar_ReadWeatherValue`. The pick is a
hash of the day number of the save's clock (`getAddressAdventureTimeBlk`, as the original read, through
`RTC_ConvertDateToDay`) and the season, uniform over the season's days, so it holds all day and after a reload, the
zones always agree, and it changes with the season. A zone missing from the calendar has its zone header's weather, as
in the original. The original's rules before the calendar stay (`GetWeatherAll`: forced weather, the Entralink, Route
7's event, the birthday on Routes 14 and 15), and the calendar applies only while the game's season is the current one.
In the calendar: snow (`FLAKE`, with `FLUTTER` in Driftveil, Route 6, Chargestone Cave, Mistralton, Route 7 and Twist
Mountain) in winter in the north and in Floccesy, Pledge Grove, Route 20 and Virbank; blizzards in winter in Icirrus,
Dragonspiral Tower and Route 8 (with one day of diamond dust in Icirrus); rain in the other seasons in most zones
(Route 12 also in winter); sandstorms in Lentimas and Reversal Mountain all year but autumn; `TINT_9` most days on
Routes 14 and 15.

To give a zone more rain or snow, add days to its file: each month lists its days with weather, by `"day"` or
`"first-last"`, and every other day is sunny, so `"april": { "1-30": "WEATHER_FLAKE" }` snows on every day of April,
which is one of winter's three months. Since a winter day picks one of winter's 92 dates, a weather on N of them comes
on N / 92 of winter's days. A zone can be taken out of the calendar or swapped for another (its file, and
`order.json`), but not added past 24: `Calendar_Preload` reads `CALENDAR_ZONE_MAX` (24) entries into
`Calendar.zones[24]`, so a 25th zone needs both raised in `calender.c` and `field/calender.h`, and the packer's
`ZONE_MAX` with them (the u16 offsets allow up to 179 zones).

| Hook | Where | What |
| --- | --- | --- |
| `GameData_GetSeasons` (`src/system/season.c`) | `Season_GetRealTime` | `PaperWhite2_GetSeasonForMapChange`: the setting's season, drawn for chaos |
| `IsSeasonCurrent` (`src/system/zone_weather.c`) | `Season_GetRealTime` | `PaperWhite2_GetCurrentSeason` |
| `Pokedex_Init`, `Pokedex_StateAfterAwards` (`src/ov302/pokedex.c`) | `Season_GetRealTime` | `PaperWhite2_GetCurrentSeason` for the habitats |
| `SetupPlaySequenceEventRealTime` (`src/ov012/event_3d_demo.c`) | `Season_GetRealTime` | `PaperWhite2_GetCurrentSeason` |
| `EventGameOpening_Callback` (`src/ov035/event_mapchange.c`) | the new game's season and banner | `PaperWhite2_GetCurrentSeason`; no banner for chaos |
| `EventFieldContinue_Callback` (same) | the banner on loading a save | a fade from black for chaos |
| `EventMapChange_LoadSeasons` (same) | `seasonChanged = TRUE` | `FALSE` for chaos, whose season changes without the banner |
| `EventMapChangeCore_Callback` (same) | `if (unk40 && seasonChanged)` before `Season_Set` | `if (unk40 && season != prevSeason)` |
| `EventSeasonBanner_CreateFieldTransition`, `...Ex` (`src/ov035/event_season_banner.c`) | the walk's first season | `PaperWhite2_GetSeasonBannerStart`: the last one but for real time |
| `Scrcmd_Fade_CallSeasonBanner` (`src/ov036/scrcmd_fade.c`) | the script's banner | a fade from black for chaos |
| `Calendar_GetWeatherCore` (`src/ov012/calender.c`) | today's month and day | `PaperWhite2_GetWeatherDate`'s, for `Calendar_ReadWeatherValue` |

Together they cost about 700 bytes: about 470 in main and 200 in overlay 12. The date math has host tests, not
committed: the seasons (every day of 2000-2099: weekly changes exactly on Mondays, daily every day across months, years
and February 29th, real time on the 21sts in both hemispheres) and the weather's date (every day of 2000-2099 in each
season: the pick is a real date of the season's months, the same on every call, and spread evenly, each of the season's
dates picked 347 to 459 times against a mean of 397 to 406, a chi-squared test passes). The Season app (below) sets the
mode and the hemisphere.

### Battle weather

A battle that ends with a weather that a move or an ability set (Rain Dance, Sunny Day, Sandstorm, Hail, Drizzle,
Drought, Sand Stream, Snow Warning) leaves it in the zone: for `BATTLE_WEATHER_SECONDS` (5 minutes of real time,
`include/paperwhite2/battle_weather.h`), until the player is in another zone, or until another battle ends with another
weather, which replaces it. It goes over the zone's own weather (the calendar's or the header's) and under the debug
menu's Force weather. Design and the weathers: `docs/paperwhite2/design/weather-editor.md`, "Battle weather".

| Battle's weather | Field weather |
| --- | --- |
| rain | `WEATHER_RAIN` |
| sun | `WEATHER_HARSH_SUN` (since 2026-11-27; before, `WEATHER_SUNNY`), so Sunny Day and Drought leave harsh sun, which gives sun again |
| sandstorm | `WEATHER_SANDSTORM` |
| hail | `WEATHER_FLUTTER`, the snow that `ConvFieldWeatherToBtl` gives hail for, so the next battle there has hail again |

**How.** The battle server's own field (`sField`, `btl_field.c`) holds the weather to the end; `BtlMain_ProcMain`
gives it to `PaperWhite2_BattleWeather_SetBattleEnd` with the result, or none on a machine without the server (link
battles). After the battle, `EventBattleCall_SyncGameDataOnReturn` (`event_battle.c`) calls
`PaperWhite2_BattleWeather_OnBattleReturn` before the original's `ResetWeather`: it starts the weather in the player's
zone when the end weather isn't none, isn't the one the field gave the battle (`fieldSituation.env.weather`, so a
battle in the zone's own rain changes nothing) and the zone is an exterior (`AreaData_IsExterior`) outside the
Entralink. `GetWeatherAll` (`zone_weather.c`) then returns it, so `ResetWeather` sets `GetNowWeather` to it and the
field opens with it (`SetWeatherInit`), and the encounter engine's conditions (`GetNowWeather`), the next battle's
weather (`ConvFieldWeatherToBtl`, the field's shown weather), the DexNav and the readouts all see it: a Pokémon whose
habitat lists `WEATHER_RAIN` can appear after Rain Dance. A zone change asks `GetWeatherAll` for the new zone, which
ends it (the map change's `ResetWeather`, the seamless `Field_SwapWeather`). When its time is up, the field's frame
(`FieldRoutine_Run`, outside events) calls `Field_SwapWeather` for the zone, which fades to the zone's own weather as
a zone change does. The state is a static in main, never saved: loading a save, or a reset, starts without it.

**Cost.** Main about 190 bytes (`src/paperwhite2/main/paperwhite2_battle_weather.c` and the hook), overlay 12 about
170 (`src/paperwhite2/ov012/paperwhite2_battle_weather_event.c`), overlays 36 and 167 about 20 each; no heap but a
10-byte `AreaData` for a moment on `HEAPID_GAMEEVENT`'s tail.

**Tested (DeSmuME, 2026-11-10):** a trainer battle on Route 6 with Rain Dance (and a Damp Rock) ended in rain, and the
field rained after it (state: `WEATHER_RAIN`, zone 331); with its start time moved back, the rain faded out to the
zone's clear sky within a few frames; and a warp to Castelia ended it there. Not tested: a seamless zone change (the
same `GetWeatherAll` path), sun, sandstorm and hail.

### Weather

Weather that looks right under any camera, made for Castelia (research and options:
`docs/paperwhite2/design/castelia-weather.md`). Four parts:

**Fog that follows the player** (`src/paperwhite2/ov036/paperwhite2_weather_fog.c`, `include/paperwhite2/weather_fog.h`).
A weather's fog shift and offset are depth-buffer values that suit a normal town's camera (defaults 0: Z-buffered, near
1, far 1024, its target 237 units away). The weathers keep setting and animating them as in the original, and
`FieldFog_Flush` maps them to the current camera when the fog is a falling weather's (rain, thunderstorm, gusty rain,
snow, blizzard, flutter, speck, sandstorm, the dry thunderstorm; `PaperWhite2_WeatherFog_FollowsPlayer`): the depth at the camera's target
on the reference camera goes to the depth at the target on this one, and the fog's steps scale by the power of two
nearest the ratio of how fast depth grows with distance at the target on the two (W-buffering: 8 a unit; Z-buffering:
`0x7fff f n / (d^2 (f - n))`). So the density at the target is the same as in a normal town (rain 41%, thunderstorm
31%) and the ramp around it is as long within a factor of 1.4. Offsets above the thunderstorm's `0x7f80`, the fades'
ends, run on to `0x7fff`, so a fade still ends with no fog on a far plane past 1024. The target stands in for the
player: it follows the player, and where the camera stops at a map's edge a normal town's fog stays with the camera
too. Each frame (`fieldmap.c`'s `FieldG3D_Update`, after `FieldFog_Update`) `PaperWhite2_WeatherFog_Update` reads the
camera (its near and far planes and buffering from its defaults, read again only when the defaults index changes; the
eye-to-target distance) and has the fog flushed again when the mapped values change, so rail cameras, camera areas and
event cameras move the fog with them. A camera on the reference's planes within 1 unit of 237 keeps the weather's
values untouched, so normal towns write the same fog registers as the original. The hooks: `field_fog.c` (the flag,
the flushed values, `FieldFog_SetPlayerRelative`, `FieldFog_UpdatePlayerRelative`; `FieldFog_SetDepthShift` and
`FieldFog_SetOffset` clear the flag, so a gym's or a zone's fog is untouched), `weather_task.c` (`WeatherTask_InitFog`,
`WeatherTask_ChangeFog`, `WeatherTask_ChangeFogOffset` and a crossfade's queued change set it by the weather). The
sunny weather's zone fog and the tints (weathers 9-14, which already pick theirs by camera) aren't mapped.

| Camera | Rain (shift / offset) | Thunderstorm |
| --- | --- | --- |
| normal town (0) | 8 / `0x7f5f` (unchanged) | 9 / `0x7f80` (unchanged) |
| `castelia_city` waterfront (2, W; target 680-840 on its rail) | 4 / `0x1090`-`0x14c3` | 5 / `0x13a0`-`0x1693` |
| `castelia_city_2` plaza (7) | 8 / `0x7f17` | 9 / `0x7f38` |
| `castelia_city_3` (8) | 9 / `0x7f9c` | 10 / `0x7fac` |
| `castelia_city_4`, `_5` (13, 15) | 8 / `0x7f54`, `0x7f48` | 9 / `0x7f75`, `0x7f69` |
| `castelia_city_6` (14) | 9 / `0x7fa7` | 10 / `0x7fb7` |
| `castelia_city_7` (6) | 7 / `0x7eda` | 8 / `0x7f1c` |
| piers `_8`-`_12` (25) | 9 / `0x7fae` | 10 / `0x7fbe` |

Other places it changes: any zone whose camera isn't 237 units from its target on near 1 / far 1024 / Z when a falling
weather fogs there. Of the zones the original gives weather, that is chiefly Route 4's camera area by the Castelia gate
(the camera pulls back from 237 to 397: its sandstorm no longer thickens there) and any camera area or event camera
that zooms while it rains. Indoor cameras never have weather.

**W-buffered cameras** (`W_BUFFER_DEPTH_PER_UNIT`, `W_BUFFER_FOG_EXTRA_STEPS` at the top of
`paperwhite2_weather_fog.c`). The W-buffer's depth is taken as 8 a unit of distance (GBATEK: the 24-bit depth is w,
which the projection makes the distance in 1/4096 units). DeSmuME's W-buffer fog doesn't follow any one scale (it fogs
the waterfront wholly or not at all from one place to the next), so only hardware tells. The 3DS showed the waterfront's
fog visible but a bit far, then (at 6) a tad far, so a W-buffered camera's fog is 8 of the 32 steps thicker at its
target than a normal town's (rain 66%, thunderstorm 56%). To tune it: more extra steps bring the fog closer a little (0 is a normal town's
density); if the fog is still far by much more than a few steps, the depth scale is what's off, and a lower
`W_BUFFER_DEPTH_PER_UNIT` (4 halves every distance) brings all of it in. Besides the waterfront this affects the
W-buffered bridges' weather (Skyarrow, Tubeline, Marvelous is Z) and Victory Road's and Marine Tube's cameras when a
falling weather fogs there.

**Sky gaps take the fog** (`field_light.c`'s `FieldLight_FlushCore`): in Castelia's outdoor zones (`castelia_city`,
`_2`-`_12`, `_31`, `_32`, `sRearPlaneFogZones`) the clear colour has rear-plane fog on, so where no polygon is drawn
(past a street's end) the screen is the fog's colour in a weather, not the light file's sky blue. It does nothing while
the fog is off, so sunny Castelia is as before. `PaperWhite2_WeatherFog_Update` flushes the light again when the zone
enters or leaves the list.

**The sky's light takes the fog** (same hook, `PaperWhite2_WeatherFog_IsSkyFogged`): Castelia's light file (field
lights 144) gives light 2 the sky's colour, its clear colour, in every period, and the materials lit by light 2 alone
are the sky and the skyline billboards of the waterfront (`c3_sky2`, `c3_billboard`), the white gradients at doorways
and at the streets' ends (`gra_w`, `gra_w_3`, `pasted__gra_w`), the shadows (`h_kage`), `building4` and `castelia_city_7`'s `c3_test_1`. A weather's
light file gives light 2 a blue instead (rain and thunderstorm: (8, 3, 29) at night, (11, 15, 22) by day), which made
those blue against the grey fog: the blue skyline in the waterfront's distance and the bright blue gradient at the
bottom of each street (seen in DeSmuME at `castelia_city_5`'s south end in a night rain). So in the same zones, while
the fog is on, light 2 is the fog's colour; the light is flushed again when that changes.

**The waterfront's green gate** (`PaperWhite2_WeatherFog_UpdateMapModel`, called by `field_g3d_map.c`'s
`FieldChunk_RenderMap` before each map model is drawn). The gate to Skyarrow Bridge by Thumb Pier is part of
`castelia_city_c3_00_01`'s `c3_kanban` shape `polygon3`, which also draws the waterfront's signboards: its frame and
green panel are the vertices at x 802-906, y 8-82, z -380 to -219 of the chunk textured left of texel 128 of
`c3_kanban` (the green-and-grey panel, the same design as the streets' `gate_1`), and its glass, the doorway's light, the
ones from texel 128 (the texture's white glass column). It is lit: each vertex follows a normal command, with light 0
only and the material's full ambient (31) and diffuse (25). A weather's light file leaves light 0 by day as bright as
Castelia's own ((22, 22, 20) in rain against (24, 22, 20)), so the gate stays saturated white in rain as in sun, and the
fog, which is all that greys Castelia's lit walls in a weather, wasn't enough beside the player. In Castelia's zones,
while the sky's light is the fog's colour, the normal commands before the frame's and panel's vertices become colour
commands of the fog's colour and the colour commands there are scaled by it, as if lit by the sky's light alone; they
are put back when it isn't. The walk finds the shape through the model's render commands, follows the display list's
vertex and texture commands to tell whose each command is (a box in the list's own units, the position scale being
128), and keeps each command's own value, read again when the model is loaded again. The glass keeps the game's light
and fades with the fog only, as the doorway glows do. In DeSmuME (rain, waterfront) the hook found the 50 commands and
rewrote them to the fog's colour `0x4a52` (and black to black); DeSmuME doesn't draw the waterfront usably from the fly
spot (all but the edges in the clear colour, with or without fog), so how it looks is for the 3DS.

Earlier rounds, for the record: the first lit the streets' gate light boxes (`castelia_city_4`'s `gate_4`,
`castelia_city_5`'s `c3_gate_2`) by light 0 through `data.json`'s `material_lights`, which changed nothing, since their
shapes have no normals (their display lists give each vertex its colour); the second scaled those colours by the fog's
colour, which made the north gate's doorway light dark in rain; the third tinted `polygon11` of `c3_kanban`, which is a
signboard on posts beside the green gate (a picture panel at texels 64-128 by 192-244), not the gate. All three are
undone: `gate_4` and `c3_gate_2` keep their colours and, with the fog bit on as the game has it, glow up close and fade
with distance. `material_lights` (`map_model.schema.json`) still sets any material's lights, though no model uses it.

**Fog on Castelia's roads, trees and benches** (data): `res/field/maps/models/<model>/data.json`'s `material_fog`
(`map_model.schema.json`, `tools/data/map_model_data.py`'s `patch_material_attributes`) sets or clears a Nitro
material's fog bit (bit 15 of its polygon attributes) by name. Castelia's street, pier and waterfront models turn it on
for `c3_road1`, `c3_yuka`, `c3bay_yuka1`, `c3_test_1`, `c3_tree3`, `c3_manhole`, `c3_g_dust2`, `bench`, `h_kage`,
`building4_2` and `castelia_city_6`'s `h_mado_1` (a shop's doorway: in DeSmuME its dark inside and red mat were the
same with and without fog, while the street around greyed) and the unlit doorway glows (`gra_w_1`, `gra_w_4`,
`castelia_city_4`'s `gra_w`), which stay bright up close and fade into the fog with distance as the user asked after
the second 3DS test. The translucent sea (`sea_mizu1_1`) is the only material left without the fog. The field props of
Castelia's bundles (doors, lamps, ships, signs) already have the fog on, but the warp gradients `outwarp01`-`03`, which
Castelia's maps don't place.

**The rain sheet past the near plane** (`field_3dbg.c`'s `Field3DBG_CalcQuadGeometry`): the weather's two 3D sheets
(the thunderstorm's, gusty rain's, sandstorm's and blizzard's dense layer) are drawn 80 and 88 units in front of the
camera. A camera whose near plane is at least that far (Castelia's waterfront at 100, Entree Forest's at 112) clipped
them away; they now move past the near plane by its distance (180 and 188, or 192 and 200), which keeps their order and
still fills the screen, since the quad scales with its distance. Other cameras are unchanged (near 1 or 19).

**Cost.** Overlay 36 about 2.5 KB of code and 0.9 KB of BSS (`paperwhite2_weather_fog.c`) and about 0.2 KB of hooks;
per frame one distance (a square root) and a few 64-bit divisions.

**Tested (DeSmuME, 2026-11-10):** forced thunderstorm and rain from the debug menu. On the Route 4 street south of
Castelia (camera 0) the fog registers were the original's (shift 9, `FOG_OFFSET` `0x7f80`; clear colour without
rear-plane fog). On the waterfront (camera 2) the thunderstorm wrote shift 5 and an offset that followed the rail camera
(`0x1403`-`0x151a` as it moved from 680 to 715 units), the clear colour had rear-plane fog, and the fine diagonal sheet
showed, which it didn't before. In `castelia_city_6` the thunderstorm wrote 10 / `0x7fb7` and the rain 9 / `0x7fa7`, as
computed; the player stands in light fog with the street's end grey, and the pink tiles and planters are fogged with the
rest. **Needs a hardware (or melonDS) check:** the waterfront's W-buffer fog, since DeSmuME's W-buffer fog isn't the
hardware's (the design note's section 3); the W depth assumed is 8 a unit (GBATEK, the projection's W scale 1). Not
tested: the piers, the plaza, Entree Forest's sheet, a crossfade between two falling weathers.

**After the 3DS test (2026-11-10):** normal routes looked right. The follow-ups above (the sky's light, the gate's
lights, `h_mado_1`'s fog, the W-buffer's extra steps) are built; in DeSmuME the waterfront's rain then wrote shift 4
and `0x1543` at a target 834 units away (the extra steps' 384 below `0x16c3`). Not seen yet in the emulator: the
street ends and the gate with the change (DeSmuME's debug warp reaches only the waterfront, and walking to them didn't
work out); all of it wants the 3DS.

**After the second 3DS test:** the blue skyline was gone and the waterfront's fog worked (now 8 extra steps, rain 4 /
`0x14c3` at 834 units). The gate stayed bright (the light box above, now scaled), and the doorway glows were turned
foggy. Reached in DeSmuME this time by walking from the save's spot on Route 4 south through Castelia Gate into
`castelia_city_4`.

**After the third 3DS test:** the streets, the doorways and `castelia_city_4`'s gate looked right; the gate the user
meant was the waterfront's green one to Skyarrow Bridge.

**After the fourth 3DS test:** the north gate's doorway light was dark in rain under the tint, so the streets' gates
keep their own colours again; the waterfront's tint moved from the signboard `polygon11` to the gate itself in
`polygon3`, its frame and panel only (above).

### Camera areas

A zone's camera areas (`res/field/cameras/areas/`, the Overworld Editor's Cameras tab) are checked against the
player's position each frame (`FieldCameraArea_Update`, `src/ov036/fld_scenearea.c`); a rectangle blends its pitch,
yaw, distance, target offset and FOV from its first setting to its second across its length
(`src/ov036/fld_scenearea_loader.c`), and when the player leaves, the camera keeps what the area's exit function set.
The hack changes three things:

- **Any zone can have areas:** which zones use which file is a table that `camera_data.py` appends to a/1/5/6
  (`PaperWhite2_GetCameraIDForZone`, in place of `ZONE_CAMERA_ASSIGNMENTS`).
- **Yaw the short way round:** 0 to 300 degrees turns 60 back, not 300 on.
- **Leaving restores the end's setting exactly** (an original bug, `// BUG:` in `CalcFieldDynCameraLerpFactors`,
  fixed under `BUGFIX` or `PAPERWHITE2`): the exit function runs with the position already outside, and across the
  first setting's edge that is a frame's movement past it, so the blend ran 2 units (walking) or 4 (running) beyond
  it and the camera stayed slightly off (Virbank City's turned area left the yaw at 67 or 135, 0.4 or 0.7 degrees,
  rather than 0). The progress is now clamped to the area's length; inside an area it is always within it, so areas
  look the same as before while you are in them.

### Custom tints

The hack's own field weathers that tint the map, made for a darker Entree Forest (2026-11-17):
`WEATHER_CUSTOM_TINT_1` to `_12` (`include/system/zone_weather.h`, after the original's 15, under `PAPERWHITE2`),
each the slot of the same number in **`res/paperwhite2/field_tints/tints.json`** (`tints.schema.json`). A tint has a
`name` (for people), an 8-bit RGB `color`, a `strength` in percent and a `style`; a slot past the list's end is clear.
`tools/paperwhite2/field_tints.py` checks the file and writes `paperwhite2/field_tints_config.h` (as the type colours
are packed); edit the file and rebuild, no code. Slots 1-9 hold black, dark purple and pink, each flat light, flat
heavy and fog.

**What a tint is.** The original's tints (9-14, `src/ov078/weather_tint.c`) are the hardware's **depth fog**, not a
flat fade: the game's ramp table (`FieldFog_SetDefaultTable`), a shift and offset by the camera's defaults index, and
the fog's colour from the weather's own light file (material 4), which also relights the map. The custom ones
(`src/paperwhite2/ov036/paperwhite2_field_tint.c`) keep the zone's lights and fog in their own colour:

- **flat**: every entry of the fog table is the strength's density (0-127), at shift and offset 0, so every depth takes
  the same share of the colour: a screen fade over the map, its actors and the sky gaps.
- **fog**: the game's ramp scaled to the strength, at `fog_shift`/`fog_offset` (8 and `0x7f55` by default, on a normal
  town's camera: the player half way into it, all of it about 420 units off), mapped to each map's camera as the rain's
  fog is (`PaperWhite2_WeatherFog_FollowsPlayer`, Weather above), so distant ground fades more than the trees by the
  camera.

Both fade in over 90 frames and out over 60 by scaling the table. `field_light.c`'s flush gives the fog the tint's
colour while one is on (`PaperWhite2_FieldTint_GetFogColor`) and turns on the sky gaps' fog; `WeatherTask_GetData`,
`WeatherTask_GetFog` and `WeatherTask_FlushLight` (`weather_task.c`) are the tint's way in. The tint's exit, also run
when the field closes, clears its state, so a battle or the next map never takes its colour; the field's next weather
starts it again. Other places that take the new weathers: the weather groups (clear; conditions and encounters count a
custom tint as `WEATHER_SUNNY`, which keeps the encounter tables' 16-bit masks), a battle's light
(`FieldLightStatus_Get`: as in the clear), Castelia gates' forecast (shown as a tint), the debug menu's World > Weather
("Custom tint 1" to 12), the weather calendar's and `run.json`'s `field_weather` enums, and the editor's weather lists.

**Cost.** Overlay 36 about 1.5 KB (12 `WeatherData`, the table and the code); no heap.

**Tested (py-desmume, the user's save copy, 2026-11-17):** each of the nine in the Entree Forest's first run room and
four in Castelia (screenshots in the session's scratchpad `tints/shots/`, `m_forest.png`, `m_town.png`); a tint, then
Off, back to the forest's own look; a tint kept through a run battle's loss and the warp to the hub. Not tested: real
hardware (DeSmuME's fog is close for a Z-buffered camera), a W-buffered camera.

### Harsh sun and the dry thunderstorm

Two field weathers of the hack's own (2026-11-27; research, prototypes and the user's decisions in
`docs/paperwhite2/design/harsh-sun.md`), `WEATHER_HARSH_SUN` (27) and `WEATHER_DRY_THUNDERSTORM` (28) after the custom
tints in `include/system/zone_weather.h`. Debug menu: **START > World... > Weather > Harsh sun / Dry thunderstorm** (the
list's last two entries); the debug menu's Time of day override changes harsh sun's look too.

**Harsh sun** (`include/paperwhite2/harsh_sun.h`): one weather whose look follows the time of day
(`GetRealTimeDayPeriod`).
- Light: its own weather light file, `res/lighting/battle/010.json` (`HARSH_SUN_LIGHT_FILE`), faded in as the rain's
  is and reset on exit: summer's field lights (`res/lighting/field/141.json`) made warm and bright by day, orange in
  the evening and warmer at night (the formulas in the design note's section 13). It replaces the zone's light set
  while it plays, as every weather's light does. Tuning is data.
- Morning and day: a **heat shimmer**, the 3D layer (BG0) moved a pixel left or right per line from the HBlank
  interrupt (an HBlank TCB, `GFL_HBlankTCBAdd`), a sine wave 28 lines long drifting slowly, full on lines 0-39 and
  fading to none by line 64, so the player and the ground near them never move (the offsets double-buffered: the
  update writes the back set, which the HBlank task takes at the frame's start, so a frame never mixes two waves); and the **vanilla lens flare**
  (`field_goout_effect.c`'s scene 3, archive 0xe8: the season's day flare), loaded by harsh sun when the field has
  none, placed before the camera each frame and held between animation frames 6 and 16 on a slow cosine (about 7
  seconds a pulse in DeSmuME), so it pulses. A building exit's own flare is left to play.
- Evening: the evening flare (flare 4), pulsing; no shimmer.
- Night: **motes of light** (since 2026-11-28; first embers, which read as autumn leaves), the weather's OBJs at
  priority 3 as the snow's flakes (so the place name banner and the message boxes draw over them). Round points with a
  warm white core and a gold halo, the glow as opaque pixels brighter than the night around them (no blending: the
  blend registers are the menus' and the banner's): three sizes (a 1-pixel core 5 pixels across with its halo, a
  plus-shaped core 5 across, a 3x3 core 7 across; half small, three in eight medium, one in eight large), each in two
  halos (the twinkle: a mote swaps halos every 8-15 frames) and four brightness levels, 24 tiles that
  `Mote_DrawCells` draws from rings (`sMoteRings`, squared distances from the middle pixel) over the diamond dust's
  speck tiles (archive 0x37 members 0x19-0x1c, whose 24 cells it keeps; `WeatherTask_WriteParticleChars`), on six
  light colours from (31,31,28) to (22,16,8) (`WeatherTask_SetParticlePalette`); a dimmer level shifts every ring a
  colour down and drops what passes the last. One every 4 frames, each living 45-85
  frames, rising 0.6-1.5 px a frame with a sine sway of 2-3 px, lighting up and fading through the levels
  (`Mote_Move`, a new routine: the specks' own move never sets the position, a `// BUG:` of the original).
- Code: the weather in overlay 75 with the particle weathers (`src/paperwhite2/ov075/paperwhite2_harsh_sun.c`); the
  shimmer and the flare in overlay 36 (`src/paperwhite2/ov036/paperwhite2_harsh_sun_field.c`), driven by the strength
  the weather sets (`PaperWhite2_HarshSun_SetLevel`, faded over 60 frames in and 40 out) and updated each frame from
  `fieldmap.c`'s `FieldG3D_Update` after the lens flare's own update. The weather's exit (also when the field closes)
  removes the HBlank task and writes BG0's offset back to 0; `PaperWhite2_HarshSun_FieldEnd`, before the field frees
  its 3D objects, does the same and frees the flare. `weather_task.c` gains `WeatherTask_GetSeason` and
  `WeatherTask_SetParticlePalette` and `WeatherTask_WriteParticleChars`.
- Battle: sun (`ConvFieldWeatherToBtl`), so the battle starts with the vanilla sun animation and "The sunlight turned
  harsh!"; every sun rule follows. The battle is lit by harsh sun's light file: `FieldLightStatus_Get` gets the
  battle's own weather (a `BTL_WEATHER_*`, which the original reads as a field weather's index), and sun now takes
  file 10 instead of field weather 1's light (the snow's). An Entree run battle whose climate is sun gets the same
  light. After a battle, sun is harsh sun (Battle weather above), so Sunny Day or Drought leave harsh sun for
  `BATTLE_WEATHER_SECONDS` in a zone that had another weather.
- Encounters: clear (`WEATHER_GROUP_CLEAR`; the conditions context counts it as `WEATHER_SUNNY`, so the 16-bit
  weather masks hold); Sweet Scent works in it as in the clear (`EventSweetScent_CheckWeatherClear`; not tested).

**The dry thunderstorm** (`include/field/weather_rain.h`, `DRY_THUNDERSTORM_WEATHER` at the end of
`src/ov076/weather_rain.c` under `PAPERWHITE2`, using the thunderstorm's static `Lightning_*`): the thunderstorm's fog,
light file (6) and dark light colour, its lightning (the yellow flashes) and thunder claps, with no drops, no sheet and
no rain loop. No wind loop either: the weathers' one wind sound (0x6e3, the sandstorm's and the blizzard's) is a
full-volume howl that would read as a sandstorm. Its fog follows the player as the thunderstorm's does. No battle
weather, and the battle is lit as in the clear; for encounters it is the thunderstorm (`WEATHER_GROUP_THUNDERSTORM`,
the conditions context maps it to `WEATHER_THUNDERSTORM`, so the DexNav names it Thunderstorm).

**Wiring.** `weather.c`'s `WEATHER_OVERLAYS` (overlays 75 and 76); the weather groups (`weather_groups.h`, the editor's
`WEATHER_GROUPS`); the calendar's and `run.schema.json`'s weather enums (the calendar packer reads the header);
the Weather Editor's labels and swatches (`editor/src/modules/weather/weathers.ts`); the roamers
(`roamers.json`: Entei and Moltres `harsh_sun`, Raikou and Zapdos `dry_thunderstorm`; `tools/paperwhite2/roamers.py`);
the gates' board (`field_gimmick_gate.c`: "Harsh sunlight", `GymInsect_Text_HarshSunlight`, and the dry thunderstorm
as the thunderstorm's message); the debug menu's names. `PAPERWHITE2_CUSTOM_TINT_SLOTS` now counts the tints alone.
Unchanged on purpose: the Xtransceiver's weather object (`local_tvt_calldata.c`) gives both new weathers none, as in
the clear; the encounter abilities (`enc_pokeset.c`) have no sun case.

**Cost.** Overlay 36 about 1 KB (the field side, 0xd0 of BSS with the shimmer's table, the hooks), overlay 75 about
0.6 KB, overlay 76 about 0.4 KB, ARM9 main a few dozen bytes: the DS arena 0x46c0 → 0x4060 (16 KB); a 0.5 KB light
file; the flare's model and animations on the field heap while shown (the vanilla flare's 15,000-byte floor applies).
Per frame: the shimmer's 192-line table and one store per HBlank.

**Tested (py-desmume, a copy of the user's save, 2026-11-27; `Pokemon Paper White\harsh_sun\built_*`):** Route 19 by
day (`built_day_clear.png` / `built_day_harsh_sun.png`, the shimmer `built_day_shimmer.gif` on the top 64 lines only,
the flare pulsing `built_day_flare_pulse.gif`; the HBlank task ran 263 times a frame), evening (`built_evening_*`, the
evening flare) and night (`built_night_harsh_sun.png`, `built_night_embers.gif`, 19 ember OBJs at priority 3); the
banner and the debug menu's message box over each (`built_*_banner_a.png`, `built_*_menu.png`); a wild battle in harsh
sun starting in sun (`built_battle_sun_start.gif`); Sunny Day used by Klink in a clear zone's double battle
(`built_sunny_day_in_battle.gif`), then fleeing: the field came back in harsh sun (`built_after_sunny_day_field.png`,
battle weather 27 for the zone); the roamers brought here (debug menu): Entei's harsh sun, Raikou's dry thunderstorm
(`built_roamer_*.png`); the dry thunderstorm's dark and flash (`built_dry_thunderstorm_*`, three flashes in its first
seconds, no OBJs). A weather change from harsh sun to the dry thunderstorm ended the shimmer and the flare. **On
hardware:** the shimmer's per-line BG0 scroll (DeSmuME draws it; the 3DS and the user's melonDS core are unchecked),
and the single backdrop-coloured column a shifted line shows at the screen's edge.

### Season app

The Pokémon Centers' globe opens a touch-screen app that sets the season setting, in Geonet's place: hack builds have
no Geonet. It is Geonet's process slot and overlay with Geonet's parts, without the globe.

- `src/paperwhite2/ov312/paperwhite2_season_app.c`, `include/paperwhite2/season_app.h` (`SEASON_APP_PROC_FUNCTIONS`).
  It is linked into overlay 312, Geonet's, which `CallGeonet` loads, so it is in memory only while the app runs.
- `src/system/app_taskmenu.c` gains `AppTaskMenuRes_CreateFromArchive` under `PAPERWHITE2` (96 bytes in main): the
  task menus' button resources with the frame and palettes from another archive, so the app's buttons have art of
  their own; and `AppTaskMenuWin_SetRes`, which moves one button to another resource's palettes without drawing it
  again.
- Text: `res/text/system/season_app.txt`, bank `TEXT_BANK_SEASON_APP`, a new last file of `a/0/0/2`
  (`generated/text_banks.txt`). Every label, status line and confirmation is there.
- Graphics: Geonet's archive (`ARCID_GEONET`, `res/graphics/geonet/`) gains three members, see below. The banners
  are the game's own (`ARCID_SEASON_BANNER`, `res/graphics/season_banner/`), unchanged.
- **Alter Unova** (the menu's fourth button): a row for each place of `paperwhite2/version_places.h`, White 2's look
  on the left and Black 2's on the right (Desert Route / City Route, Old Town / Modern City, White Forest / Black
  City, Farmland / Greenhouses, Fiery Caves / Damp Caves), each row's current one in the current colors. A pick sets
  the place's flag; the place changes at the next map change there (`FieldMapControl_LoadZone` sets the city and the
  zones from the flags at every map change). The place the player is in changes too: Black City's and White
  Forest's Pokémon Centers each have an exit to both cities, and their level scripts (type 2 and 3, `Script_4`) put
  the one the flag picks on the doorway (tiles 6-8, 19) and the other off it. Both are set each time, since the
  type 3 run after the app works on the warps as the last run left them (the field reloads a zone's warps only at a
  map change); Opelucid City's Center leads to the same zone in both versions. The
  preview shows the place under the cursor as that button has it, in the season the app shows, without the season's
  banner or the shadow behind it (`SeasonApp_IsBannerShown`, `SeasonPreview_SetShadowHidden`). The spots (2026-11-05,
  the user's): Route 4 at tile 428, 553; Opelucid at 418, 156 (distance 360); White Forest at 28, 30 and Black City
  at 27, 21, from above (distance 600);
  Mistralton's farm at 85, 338 (distance 280); and Reversal Mountain's lava room (reversal_mountain_10, Black 2's
  reversal_mountain_4) at 21, 19; the angled ones as the season page's camera (distance 300, yaw 20, pitch 40), each
  target at its tile's ground height.
- **The preview's props:** up to 48 from 24 models of the area's bundle (each only if the heap has room), of those
  within 384 units of the target across and from 512 beyond it to 256 before it, so a city's buildings fit.
- **The preview's spots:** `res/paperwhite2/season_preview.json` (the season pages') and
  `res/paperwhite2/version_preview.json` (each place as White 2 and as Black 2 has it, in `places`), both read by
  `tools/paperwhite2/season_preview.py` into one table of spots; each spot has its area, chunks, props, lights and
  camera, and a place's chunks take its version's map pieces by the game's map replacements. The places' cameras are
  first placements, to be tuned.

| Hook | Where | What |
| --- | --- | --- |
| `Script_9` of `res/field/scripts/global_2100.s` | the globe of every Center: `EVENT_FLAG_0x006a` set gave "It seems you can't use it yet." | always `CallGeonet`; the flag and the Castelia Geonet girl's event stay as they were |
| `Scrcmd_ProcFld_CallGeonet` (`src/ov036/scrcmd_proc_fld.c`) | `GEONET_PROC_FUNCTIONS` in `OVERLAY_GEONET` | `SEASON_APP_PROC_FUNCTIONS` in the same overlay |

**Screens.** Unlike Geonet's, the top screen is the main engine, since only the main engine has the 3D on its BG 0,
and the touch screen the sub engine (`GX_DISP_SELECT_MAIN_SUB`, as the field has them), BG mode 0 on both and no OBJs.
VRAM B is the top screen's BGs and VRAM C the touch screen's (each: screens at 0x0000-0x17ff, text characters at 0x4000,
the banner's at 0x8000, the grid's at 0x10000); VRAM A is the preview's textures (texture slot 0) and VRAM F their
palettes (palette slot 0), which the 3D system manages as linked lists (`GFL_G3DSysCreate(FALSE, 1, FALSE, 1, ...)`);
VRAM E and I stay the engines' OBJ VRAM, unused.

| Screen | BG (priority) | What |
| --- | --- | --- |
| Top | 2 (0) | Geonet's message window (2,19, 28 by 4 tiles, message frame): the setting ("Seasons: Weekly", "Seasons: Locked to Winter", "Seasons: Real time (Northern)") and "Season outside: X" (the season the next map change into an exterior brings by the setting, `PaperWhite2_GetCurrentSeason`: the locked one, the date's in the mode; "Season outside: ???" for chaos, whose season is rolled at the map change), or the hemisphere on its page, or a confirmation after a change |
| Top | 1 (2) | the season's banner, the game's art, in palette 8 with its black background (color 1) made transparent; over the preview it is moved up 22 pixels (`BANNER_PREVIEW_OFFSET_Y`), so that the season's name is centered in the view above the message window (line 72), over the preview's shadow |
| Top | 0 (3) | the 3D preview (below) |
| Top | 3 (3) | Geonet's grid, only if the preview didn't load |
| Touch | 6 (0) | the menu's buttons (Set Season, Dynamic Options, Set Hemisphere, Alter Unova, and QUIT), or a page's buttons |
| Touch | 7 (3) | Geonet's grid |

The banner and the preview show the season the message window talks about: with the status and after a change, the
one the next map change into an exterior brings (`PaperWhite2_GetCurrentSeason`; for chaos the game's own). With the
key cursor on a page's button, they show the season that button would give now (`SeasonApp_UpdatePreview`): on Set
Season its season, on Dynamic Options its mode's of today's date (`PaperWhite2_GetSeasonOfDate`; Chaos the game's
own), and on Set Hemisphere, only while the mode is real time, the real-time season of that hemisphere; in other modes
the hemisphere changes nothing outside, so the top screen keeps the season outside. On BACK, or with the touch screen
in use, the message's season again. A hovered season equal to the one shown loads nothing.

**The preview.** `src/paperwhite2/ov312/paperwhite2_season_preview.c`, `include/paperwhite2/season_preview.h`, in
overlay 312 with the app. It draws the southern stretch of Route 1 (the chunk of matrix cell 24,22, whose southern edge
is Nuvema Town's border with Professor Juniper's orange-roofed lab just south of it, and cell 24,21 north of it to fill
the far corner): the sand path north from Nuvema, the tall grass across it, the yellow flower patches, the trees, the
pond, the two signs, and the falling petals or leaves. The field's overlay 36 isn't loaded with the app, so the preview
does again, in a few lines each, what the field does:

- the area's record of the season (`AreaData_Create` with the season as the variant, as `Field_Create` reads it): its
  texture set (ARCID 14, `shared_dansa01a_2` to `_5` for Route 1's spring to winter) uploaded and trimmed as
  `FieldG3DMapper_LoadMapTextures` does, its SRT animation (ARCID 68, file 0: the water's and the grass edges' scroll)
  bound to each chunk's model, its texture pattern animation (ARCID 69, file 0: the yellow flowers' `hana01`, the sea's
  `sea_simi` and others, as `field_ground_anime.c` uploads their frames over the area's textures at VBlank), and its
  lights;
- each chunk's model section and props section of its file (ARCID 8; the terrain isn't read), with the model swapped for
  its season's by the game's map replacements (archive 10, the entries by season only), which for Route 1 changes only
  the petals' prop;
- the chunks' props from the area's prop bundle (ARCID 225 and its textures, ARCID 174): only the props' own entries are
  read from the bundle, and an ambient prop's animations loop (`FieldPropAnmController_Ambient_Init`). Route 1's
  `r01_a_<season>` and `r01_b_<season>` props (resource IDs 295 to 302) are the falling petals in spring and the
  leaves in autumn: planes the size of the chunk with an SRT animation that scrolls their textures. Doors aren't
  placed, and time-of-day props don't animate;
- the lights of the time of day (`RTC_ConvertDaySecondsCached`), the area's light set (ARCID 60, Route 1's 140 to 143)
  picked as `FieldLight_Create` picks it, with its material colors and clear color, without the fog.

For that, three of the field's file layouts moved, unchanged, from their `.c` files into their headers:
`FieldLightEntry` (`field_light.c` to `field/field_environment.h`), and `GFBTPValue`, `GFBTPController` and the
texture pattern animation file's `FieldTerrainTexPatAnimationPack` (`field_ground_anime.c` to
`field/field_terrain_animator.h`).

The 3D setup is the field's (`FieldG3D_InitCallback`, Z buffer as the field camera's setups have it) without fog or edge
marking. When the previewed season changes, everything the preview loaded is freed and the new season loaded again
(about 200 KB from the card), with the 3D layer darkened (`G2x_SetBlendBrightness_` on BG 0) for 2 frames and faded in
over 6, so the frame drawn with the old textures isn't seen. The banner changes after the preview's load: its palette
and characters go to VRAM at once, but its screen and scroll (`GFL_BGSysQueueScrLoad`, `GFL_BGSysMoveBGReq`) only at the
next VBlank, so its BG is off from the load until the frame after that VBlank, and the new name is first seen in its
place (its own `sBannerNameAdjustY` over `BANNER_PREVIEW_OFFSET_Y`) rather than at the last one's scroll. If a file
doesn't fit in the heap (`GFL_HeapGetHighestAllocatableSize` with a 16 KB margin, as the field's effects check) or the
textures don't fit in VRAM, the preview is freed and the top screen is the banner over the grid, as before.

**The spot and the camera** are `res/paperwhite2/season_preview.json`, which `tools/paperwhite2/season_preview.py`
turns into `build/include/generated/paperwhite2/season_preview_config.h` in a `--hack` build (its docstring has every
field): `area` (its textures, animations, lights and props), `chunks` (one to four map models and their matrix cells),
`props`, `camera` and `light_hour` (null for the time of day, or a fixed hour). A header from the JSON at build time,
rather than a file read at run time: a new file in the ROM would take a file ID before the game's or a new archive
member and its loader, while the header costs nothing at run time and is checked when it is built. The camera has the
field camera's parameters (`FieldCameraApply_TransRot`): `target` (world units, 16 a tile; a chunk's center is at
x * 512 + 256 and z * 512 + 256), `distance`, `yaw` (degrees about the target, from the south, positive to the
right), `pitch` (degrees down from the horizontal), `fov` (half the vertical angle) and `near`/`far`. Route 1's own
field camera (camera 0 of ARCID 59) is distance 237, yaw 0, pitch 53.2, fov 20, near 1, far 1024. The preview's is
target (12586, 4, 11448), 42 units east and 72 north of cell 24,22's center, distance 300, yaw 20 (the camera turned
to the right, looking a little to the left, north-west), pitch 40 (lower than the field's 53.2, so it looks a little
further), fov 20. The target is where the ground the earlier camera (yaw 30, pitch 45, target 12592, 11440) showed
stays at about the same places on the screen, so the view keeps the same stretch; the two chunks still cover the frame,
whose far corner on the left is behind the trees at the chunks' west edge.

**The shadow.** Behind the banner, the preview draws a soft shadow over the map, so that the season's name reads on the
bright grass: a dark ellipse, 208 by 80 pixels, at alpha 18 of 31 over the middle of it (within half its radius) and
fading to nothing at its edge (`SeasonPreview_LoadShadow`, the `SHADOW_` constants). It is a quad in the screen's
coordinates, in front of the map with identity matrices, with an A5I3 texture that the code makes when a season loads:
a quarter of the ellipse, 128 by 64 texels of 5-bit alpha over a black palette (8 KB of texture VRAM and 16 bytes of
palette VRAM), repeated flipped to make the whole, a texel a pixel. The app gives the preview the line of its center,
2 pixels below the banner's name's (`BANNER_SHADOW_DROP_Y`, `SeasonPreview_Create`): the lowercase letters carry most
of a name's weight. Without the preview, over the grid, there is no shadow, and without room
for it in the heap or VRAM the preview is drawn without it.

To move the spot, change `target` (x east, z south) and keep `chunks` covering what the camera sees (the zone's
matrix is `res/field/matrices/`, its models' names `generated/map_models.txt`); for a closer view lower `distance`; to
look from more to the side raise `yaw`; to look down more steeply raise `pitch` (the field's is 53.2). Another
area's spot needs that area's `area` too (`res/field/zones/<zone>.json`). Then rebuild with `--hack`.

**The menu** is the first page: Set Season, Dynamic Options, Set Hemisphere and Alter Unova, one above the other (8,3,
8,7, 8,11 and 8,15, 16 by 3 tiles, a tile apart), each opening its page, and Geonet's Quit button, labeled QUIT as Geonet's, at its place (23,21), which
closes the app.

**Pages.** Set Season: Spring, Summer, Autumn, Winter (a 2 by 2 grid), locking that season. Dynamic Options: Monthly,
Weekly, Daily, Real-time (two rows of two) and Chaos (centered below). Set Hemisphere: Northern, Southern (stored apart
from the mode; only real time reads it). Each has Geonet's Quit button, labeled BACK, at its place (23,21, 9 tiles wide,
with the return arrow). The current mode's or hemisphere's button is drawn in the current palette pair. The buttons are
13 by 3 tiles, with their labels centered; their places are the tables `sSeasonApp*Buttons`.

**Input.** The menu and the pages alike: a touch picks a button; the D-pad moves the cursor (up and down to the nearest
row, left and right within the row) and A picks; B picks QUIT or BACK; after a touch the first key only brings the
cursor back, as the game's task menus do. A picked button flashes, then the menu opens its page, or a page's setting is
set, the current setting's colors move to its button and the message window confirms ("The season will change to Winter
when you go outside.", "The seasons will now change each week, on Mondays."); the page stays open. BACK returns to the
menu, with the cursor on the button of the page it came from, and QUIT fades out to the field. The setting shows at the
next map change into an exterior, as the Seasons section says.

The buttons are made again only when the set of buttons changes: the menu opening a page, and Back to the menu. Their
characters go to VRAM at once, over the last buttons' (freed in the same frame), but the touch BG's screen only at the
next VBlank, and a preview's load before that VBlank takes frames: those frames showed the new characters through the
old screen, pieces of both sets. So the buttons are made last, after the message and the preview's load
(`SeasonApp_OpenPage`; until then the old buttons show whole, since the freed ones' screen and characters stay in VRAM),
and `SeasonApp_CreateButtons` turns the buttons' BG off until the frame after that VBlank (`buttonsHidden`, as
`bannerHidden` for the banner): one frame without buttons, then the new ones. A pick that keeps the page (a season, a
mode or a hemisphere) makes nothing again and hides nothing (`SeasonApp_ApplyButton`, `SeasonApp_MoveCurrentButton`):
the picked button's flash ends, and only the old and the new current buttons and the cursor's change palettes.
`AppTaskMenuWin_SetRes`, under `PAPERWHITE2` in `src/system/app_taskmenu.c` (main), moves a button to the other
resource's pair of palettes, as `AppTaskMenuWin_SetActive` shows it, so only its screen's palette numbers change, at the
next VBlank; the two resources share the frame's characters. The cursor shows on the picked button again unless the
touch screen is in use, as when a page opens.

**Replacing the button art.** The buttons are the task menus' (`AppTaskMenuWin`, `app_taskmenu.c`), with their frame
from the app's own files:

- `res/graphics/geonet/08.png`: the frame, a copy of the menus' common archive's (`res/graphics/app_menu_common/032.png`),
  24 by 72 pixels, 4bpp (at most 16 colors in its palette, or the packer makes it 8bpp, which the buttons can't use).
  Its 8 by 8 tiles, row by row: the top left corner, top, top right corner; left, middle, right; bottom left corner,
  bottom, bottom right corner; then three tiles for each icon, of which the first two are drawn at the right end of an
  icon's button (the return arrow, the BACK button's, first). A button of any width and height repeats the edges and
  the middle tile, so the frame tiles must tile. Color 0 is transparent; the label is printed over it in colors 14
  (text), 15 (shadow).
- `res/graphics/geonet/09.pal`: 32 colors, the cursor's palette, then the other buttons'. Color 6 of the cursor's
  palette pulses between two blues while the cursor is on a button (the task menus' code sets it each frame).
- `res/graphics/geonet/10.pal`: the same for the button of the current setting: with the cursor on it, then without.
  The first version's are the common palettes with amber fills and gold bevels for the current button.

Edit the PNG in indexed mode (its pixels are the palettes' indices) and the palettes as JASC files; the build packs
them (`graphics_archive.py`). Icons for the season buttons would need a new item type in the frame sheet and the
app's code to use it. The banners are the game's `res/graphics/season_banner/` (four 256 by 192, 16-color screens,
palette, characters and screen for each season), which the field's season change shows too.

**Memory.** In hack builds overlay 312 is the app and the preview only (Geonet is compiled out): 0x21e0 bytes, of
which the preview is 0x11e0. Overlay 312 shares its address with overlays 35, 69, 253, 338 and others, which are never
loaded with it; overlay 35 (0x2c40) is the largest of them, so overlays 36, 170 and 337, placed after the largest, don't
move, and overlay 312 can grow 0xa60 more before it moves them (`memory.txt` then gives the room left). The DS arena
moved only by main's 0x60 for the task menus' function.

**Heap and exit.** The app takes Geonet's heap ID (0x7c) from `HEAPID_USER`, at 384 KB (it was 256 KB; Geonet's own was
512 KB, in the same place). The preview takes about 90 KB of it for Route 1: the area's textures trimmed to 6 KB after
their upload (53 KB read), the SRT animation 13 KB, the prop bundle's textures trimmed to 4 KB (64 KB read), the two
chunks' models 41 KB, the four props 16 KB (signs, petals), the texture pattern animations 4 KB, and the 3D system's and
models' small allocations; its peak while it loads is the 64 KB of the props' textures over what is already loaded. In
VRAM the textures take 104 KB of VRAM A's 128 KB (45 KB the area's, 59 KB the props') and their palettes 4 KB of VRAM
F's 16 KB. On Quit the app frees, in order, the buttons (after their text is printed), the preview (its props, chunks,
animations, textures and VRAM, the camera and the 3D system), the button resources, the windows, the BGs, the font and
the message bank, then the BG system and the heap, and puts the display layout back (main engine on top, as the field
has it).


### Prestige levels

A trophy past level 100, the user's idea of 2026-11-05. A level 100 Pokémon in the party keeps the Exp. it would have
gained as prestige; its level stays 100 in every calculation, and only the screens show 100 plus its prestige level,
in gold, up to 999. `include/paperwhite2/prestige.h`, `src/paperwhite2/main/paperwhite2_prestige.c`.

- **Stored** in 30 bits the game never writes, `PKM_PARAM_PRESTIGE` (`poke_tool.c`): block B's 14 bits after the
  hidden ability and N's flags (PK5 0x42-0x43) and block D's two bytes before the Pokéstar fame (PK5 0x85-0x86). Bits
  0-9 are the prestige level above 100, bits 10-29 the Prestige Points toward the next: one per 10 Exp. (rounded),
  what the summary and the battle show, so the numbers stay short. The Following Pokémon's
  record uses other bytes (block B's u32 and block C's byte).
- **The curve:** the first prestige level costs the species' level 99 to 100 Exp. in points (2,970 for Medium Fast),
  and each one after costs `level_scaling.json`'s `prestige_growth_percent` (4) more, until a level costs what 20 bits
  hold (about prestige 245); `prestige_max` is 999. Medium Fast at 5,000 Exp. a battle: 101 after about 6 battles, 110
  after 70, 150 after 900, 200 after 7,000.
- **Gained** only in battle, by the party: `ServerControl_GiveExp` (`src/ov167/btl_server_flow.c`), which skips a
  level 100 Pokémon, gives its Exp. (the battlers' and the Exp. Share's, as `AddExpAndEVs` worked it out) to
  `PaperWhite2_AddPrestigeExp`. Not the Day Care. Each gain is said as Exp. is, `Bank0019_Text_GainedPrestigePoints`
  ("X gained N Prestige Points!", N the points), and a new prestige level queues `Bank0019_Text_PrestigeRose` ("X's Prestige rose
  to Lv. N!", `res/text/system/0019.txt`, the battle's standard messages) with the level in gold.
- **Gold:** a message's `{ff00:N}` with N of 256 or more is a color of its own, 256 + letter × 16 + shadow
  (`GFL_TextRndExecColorCmd`, `src/system/printsys.c`); the battle message window's palette is grays only, so
  `btlv_scu.c` puts gold in its color 15, a second black, and the message uses `{ff00:505}` (15 and 9, the text's
  gray shadow); a field system window (palette 7, the debug menu's) takes `{ff00:450}`, a talk window (palette 5)
  `{ff00:433}`. The summary and the PC box print in `PRESTIGE_PRINT_COLOR`: the standard font palette's gold (11)
  with its dark gray (1) as the shadow; the party list's plates have a palette of their own (archive 75's 0, where 11
  is green and 1 white), so `PRESTIGE_PLATE_PRINT_COLOR`, its HP bar's gold (13) and black (7). The HP box draws its
  digits in its palette's gold (9, the HP bar's) with its near-black (4).
- **The progress:** at level 100 the summary's Exp. page shows Prestige Points (all gained as prestige), To Next Lv.
  and the bar in gold (`p_sta_info.c`, `PaperWhite2_GetPrestigeProgress`); the battle's Exp. bar shows the progress
  with its blue drawn as the HP bar's gold (colors 11 and 12 to 9 and 10). A gain fills it as Exp. does: the server,
  after the "gained" message, sends `SC_PRESTIGE_FROM` (the prestige before) and `SC_PRESTIGE_GAIN` (the Exp.), and
  the client (`BattleClient_ScPrestigeGain`, `btl_client.c`) fills the gauge a prestige level at a time; at each it
  shows the new level and an empty bar (`BtlvGauge_SetPrestige`, with Type Icons' wedge off the box while the level is
  drawn, as every level redraw has it) with the level-up's sound and sparkle (effect 0x25d), then
  the "rose" message follows. A Pokémon without a gauge on the field (an Exp. Share one) gains without it.
- **Shown** in the battle HP box (`btlv_gauge.c`, set when the gauge is set, so a prestige level gained mid-battle
  shows from the next), the party list (`plist_plate.c`), the summary (`p_sta_sub.c`) and the PC box's upper screen
  (`box2_bmp.c`, from `Box2PokeInfo`). Other screens (trades, the Day Care, Join Avenue) still show 100.

### Trainer scaling

Trainers' Pokémon scale to the player's party level by their tier (`design/trainer-scaling.md` for the research and
the decisions). `include/paperwhite2/trainer_scaling.h`, `src/paperwhite2/main/paperwhite2_trainer_scaling.c`, called
by `BtlSetup_LoadTrainer` (`src/system/btl_setup.c`) right after `TrainerUtil_LoadParty`, so every battle with a
trainer of `ARCID_TRDATA` takes it, a wild multi battle's partner too.

- **The data:** `res/paperwhite2/trainer_scaling/trainer_scaling.json` (its schema beside it), made into
  `paperwhite2/trainer_scaling_config.h` by `tools/paperwhite2/trainer_scaling.py`, whose `preview TRAINER PARTY_LEVEL
  [BADGES]` prints a trainer's party scaled. Its tiers: `normal` (ace 2 below the party level, none lower than 5
  below), `strong` (0 and 3 below: the Gym Leaders, Hugh, Cheren and Bianca as trainers, N, Colress, Zinzolin, the
  Shadow Triad), `boss` (1 above and 2 below: the Elite Four, the Champion, Ghetsis) and `ally`; every other class is
  `normal`, and the guest and facility classes (Subway Bosses, Boss Trainers, Benga, the other regions' leaders and
  champions, Alder, Cynthia, Lenora) are `fixed`. A trainer can take another tier (`trainers`).
- **The rule:** the basis is the party's level (`Conditions_PartyLevel`), at least `badge_floor` for the badges
  (`setup->unk98`, which `BtlSetup_LoadGameData` sets): 5, 11, 16, 22, 28, 31, 37, 46, 49, the lowest level of the
  last Gym Leader beaten. The team's highest level goes to the basis + `top`; each other Pokémon keeps its original
  gap below it but goes no lower than the basis + `bottom`; with `below_original` false it stays at least at its own
  level (true for every tier now); all from 1 to 100, with the Exp. of the level and the stats
  (`PokeParty_RecalcStats`). Species, moves, items, abilities and the PID stay as loaded. Client 2, a partner on the
  player's side, takes `ally_tier`.
- **Left alone:** trainer ID 0 (facilities, Pokéstar Studios) and Battle Institute IDs (from 0x500), a zone of an area
  that `AreaData_IsInfinityDungeon` (the Black Tower's and White Treehollow's bosses), the PWT (its own loader), link
  battles. Funfest mission battles do scale, then add the mission's levels (the Entralink is to be reworked).
- **Then the difficulty** (below) adds its levels to the opponents, not the partner.
- **The editor:** the Trainer Editor's Level scaling card shows the trainer's tier (set apart from its class's there,
  saved with the trainer) and its party at a party level and badge count on each difficulty
  (`editor/src/modules/trainers/scaling.ts`, with a test).

### Difficulty

Easy, Normal or Challenge, the key system's `GAME_DIFFICULTY_*`, kept where it kept it (`GetGameDifficulty`), so the
original's scripts that give the Gym Leaders, the Elite Four and the Champion their Challenge Mode teams
(`GameGetDifficulty`, 13 scripts) see it. `include/paperwhite2/difficulty.h`,
`src/paperwhite2/main/paperwhite2_difficulty.c`.

- **The new game asks** once the rival's name is right (`src/ov294/intro_script.c`, `sScriptDifficulty`, with the
  command `INTRO_CMD_CHOOSE_DIFFICULTY` in `intro_cmd.c` and a menu window as tall as its items in `intro_msg.c`);
  `game_start.c` puts the choice in the save after the outside data. Its text is
  `res/text/system/game_start.txt`'s `GameStart_Text_Difficulty*` (the question, EASY, NORMAL, HARD, and the line
  after); the menu lists NORMAL first, so pressing A through it keeps the default.
- **The Options screen** (`src/ov140/config_panel.c`) has DIFFICULTY: EASY / NORM / HARD on Save Before IR's row,
  laid out as the text speed's (`config_panel_work.h`: 12 values, `OPTION_DIFFICULTY`). Its text is
  `res/text/system/title_2.txt`'s `Title2_Text_Difficulty`, `_Easy`, `_Norm`, `_Hard` and `_CanChooseDifficulty`.
  Save Before IR is gone with the wireless modes: `Config_GetSaveBeforeIR` is always 0 (no save) and a new config
  starts at 0.
- **Levels:** the original's change of the shown level by the zone's offset (`adjustPkmLvForChallengeKeys`), which
  left the stats as they were, is off. `PaperWhite2_ApplyDifficulty`, after it in `EventTrainerBattleCall_Create`
  (`src/ov012/event_battle.c`), changes the opponents' Pokémon (clients 1 and 3, not a multi battle's ally) by
  `res/paperwhite2/level_scaling.json`'s `difficulty_easy` (−4), `difficulty_normal` (−1) or `difficulty_challenge`
  (+2), from 1 to 100, with the Exp. and stats of the level, after trainer scaling. The Trial House's battles are
  left alone.
- The Continue screen still shows a difficulty other than Normal in its key system box.

### Conditions

The shared conditions engine of `design/conditions.md` (phase 1: the engine, the script commands and the debug
readout; no consumer uses it yet). It answers "does this apply right now?" for the encounters, the NPC spawns, the
follower's rules and the Dexnav to come, with one condition format, one binary encoding and one matcher.

**Weather groups.** Every field weather is in one group (`include/paperwhite2/weather_groups.h`, the user's choice of
2026-11-10), and a weather in a condition or a habitat stands for its whole group: `conditions.py` compiles a
`weather` list to the mask of every weather of the listed ones' groups (`weather_mask`), so a rain habitat or rule
also holds in gusty rain, and a snow one in flutter, blizzard and diamond dust. The matcher still tests the zone's
exact weather against the mask, so nothing changes at runtime. The Habitat List's filter, the Area page and the
DexNav's readout use the same groups, from the same header; the battle weather's mapping is apart (Battle weather).

| Group | Weathers |
| --- | --- |
| clear | `SUNNY`, `TINT_9` (Giant Chasm's and Routes 14/15's mist), `TINT_10`, `TINT_11`, `TINT_13`, `TINT_14` (the Entralink's tints) |
| rain | `RAIN`, `GUSTY_RAIN` (the heavy rain with gusts) |
| thunderstorm | `THUNDERSTORM` |
| snow | `FLAKE`, `BLIZZARD`, `FLUTTER`, `DIAMOND_DUST` |
| sandstorm | `SANDSTORM`, `SANDSTORM_2` |

**The format.** `res/paperwhite2/conditions/condition.schema.json` defines `$defs/condition` (every field optional,
all of them must hold, a list is any of its items), `$defs/rule` (`when`, `priority` 0-255, default 0, `weight`
1-65535, default 1), `$defs/rule_set` (a table's `share` and named `rules`), and the files beside it:

| Field | Reads | Example |
| --- | --- | --- |
| `season` | the field's season, `GameData_GetSeason` | `["spring", "summer"]` |
| `time` | `GetRealTimeDayPeriod(season)`: morning, day, evening, night, late_night | `["night", "late_night"]` |
| `weather` | the zone's computed weather, `GetNowWeather`, by its group (below) | `["WEATHER_RAIN"]` |
| `flags` | `set` and `unset` lists of event flags | `{"set": ["EVENT_FLAG_DEBUG_ALWAYS_SHINY"]}` |
| `vars` | saved variables against values, `=`, `!=`, `>=`, `<=`, `>`, `<` | `[{"var": "EVENT_WORK_...", "op": ">=", "value": 3}]` |
| `zone`, `zone_group` | the zone; a group of `zone_groups.json` (zones whose header's parent is listed, plus `zones`) | `["castelia"]` |
| `exterior` | `AreaData_IsExterior`, from the field | `true` |
| `terrain` | the groups of `terrain_groups.json` of the subject's tile, from the field | `["grass", "dark_grass"]` |
| `party_level`, `scaled_level` | the party's level, the adjusted party level | `{"min": 20, "max": 40}` |
| `level`, `species` (with an optional `form`), `type`, `nature`, `hp` (percent), `status`, `friendship`, `steps` | the subject: the lead (party slot 0) for encounters and spawns, the follower for its rules | `{"min": 20}` |
| `follower` | `true` (one is out), `false`, or species | `["SPECIES_PIKACHU"]` |
| `total_steps`, `item_waiting` | the subject's total steps and whether it keeps an item, which the consumer gives (the follower's record, following-pokemon.md) | `{"min": 1000}`, `true` |
| `facing`, `tile_x`, `tile_y` | the position the consumer gives: the subject's facing (the follower's, toward the player) and the player's tile; a part of its own (`CONDITION_CONTEXT_POSITION`) | `["left", "right"]`, `{"min": 10, "max": 14}` |
| `chance` | a percent rolled each check | `25` |

`terrain_groups.json` lists the 18 groups in bit order (grass, dark_grass, tall_grass, surf_water, shore,
shallow_water, puddle, swamp, sand, snow, ice, cave, leaves, bridge, ground, indoor, outdoor, encounter), each by tile
classes, tile flags (`TILE_FLAG_WATER`, `TILE_FLAG_ENCOUNT`) or the area's exterior, so a tile can be in several.
`zone_groups.json` has `castelia` (Castelia City's parent group, 37 zones) and `castelia_sewers`; custom groups come
with the editor.

**The compiler,** `tools/paperwhite2/conditions.py`, is a library for the consumers' packers and the build's commands:
`archive` (below), `table` and `dump` for one table, and `terrain-header`, `level-scaling-header` and `script-header`
for the generated headers in `build/include/generated/paperwhite2/`. It resolves names through `generated/` and
`include/constants/` (`tools/data/datajson.py`), the weathers from `include/system/zone_weather.h`, the tile names from
`include/field/field_map.h`, and the kinds' and ops' numbers from `include/paperwhite2/conditions.h`, so the C and the
compiler can't disagree. `configure.py --hack` wires it: `HACK_ARCHIVE_MEMBERS` packs the weather calendar apart and
then runs `archive` on it, and the three headers are `constants_headers`. The matching build runs none of it.

**The binary layout** (little-endian):

| Part | Layout |
| --- | --- |
| Table header, 12 bytes (`ConditionTable`) | u32 magic `PWCT` (0x54435750), u8 version 1, u8 share (percent), u16 rule count, u16 list count, u16 size in bytes |
| Offsets | a u16 per rule then per list, from the table's start, each a multiple of 4; padded to 4 |
| Rule (`ConditionRule`) | u8 clause count, u8 priority, u16 weight; the clauses; the consumer's payload up to the next rule, the first list or the size (a rule set's is the rule's ASCII name and a 0, padded to 4) |
| Clause, 8 bytes (`Condition`) | u8 kind (`CONDITION_KIND_*`), u8 op (`CONDITION_OP_*`), u16 arg, u32 value |
| List | u16 count, that many sorted u16s (zones, or species entries), padded to 4 |

Each field compiles to one clause: the season, time, weather, terrain, type, nature and status to `MASK` (a bit per
value in `value`); a flag to `SET` or `UNSET` with the flag in `arg`; a variable to `EQ`...`LT` with the variable in
`arg` and the value in `value`; one zone, species or follower species to `EQ` with it in `arg`, several to `IN_LIST`
with the list's number in `arg` (identical lists are shared, and a zone group is its zones' list); the exterior to `EQ`
with 1 or 0; `follower: true` and `item_waiting: true` to `ANY`; the facing to `MASK`; a range to `RANGE`, the least in `arg` (0 by default) and the greatest in
`value` (0xffffffff by default); a chance to its percent in `value`, always the last clause. A species entry is the
species, plus (form + 1) << 11 for one form. A table holds 256 rules at most.

**Where the tables are.** New members of the weather calendar's archive, `a/0/9/6` (`ARCID_CALENDAR`,
`CONDITION_TABLE_ARCHIVE`), after its two files, which `Calendar_Preload` reads as before: member 2
(`CONDITION_TABLE_MEMBER_DEBUG_SAMPLES`) is `debug_samples.json`, member 3 (`CONDITION_TABLE_MEMBER_SCRIPT`)
`script_conditions.json`. It is the world-state archive (weather by date), small, and loaded only on demand. The
consumers' own tables will go with their data (the encounters' and spawns' in their archives).

**The C API** (`include/paperwhite2/conditions.h`):

- `src/paperwhite2/main/paperwhite2_conditions.c` (main): `Conditions_Hash` (MurmurHash3's finalizer of
  `a * 0x9e3779b1 + b`, now also the weather date's), `Conditions_Random` (an LCG step whose state is mixed by the hash),
  `Conditions_Seed`, the table's checks and accessors, `Conditions_MatchRule`, `Conditions_Select`,
  `Conditions_PartyLevel`, `Conditions_ScaledLevel` and the wild range. It reads nothing but the context and the table.
- `src/paperwhite2/main/paperwhite2_conditions_context.c` (main): `ConditionContext_Init`, `FillWorld` (season,
  period, weather, zone, parent, the event work, the zone-load counter, the save clock's day number and the seeds),
  `FillSubject`/`FillLead` (species, form, level, types, nature, friendship, HP %, status, steps), `FillParty` (party
  level, adjusted level), `FillGame` (all three), `Conditions_OnZoneInit` and `Conditions_LoadTable`.
- `src/paperwhite2/ov036/paperwhite2_conditions_field.c` (the field): `Conditions_TerrainGroups(tile, exterior)`,
  `ConditionContext_FillField` (the exterior, the terrain under the player, `FieldPlayer_GetTileTypeUnder`, and under
  the follower, `PaperWhite2_FollowingGetTile`, which the follower's terrain update keeps; its species) and
  `ConditionContext_SetTerrain`.

A caller fills the parts it needs; a clause on an unfilled part fails. **Selection:** the matching rules are grouped
by priority, highest first; a group is picked from by weight in `share` percent of the checks (100 always), else the
next lower group is tried, and the lowest group that matches is always picked from. **Seeds:** `CONDITION_SEED_LOAD`
is `Conditions_Hash(loadSeed, key)` with `loadSeed = Conditions_Hash(zoneLoadCounter, zone)`; `CONDITION_SEED_DAY`
the same with `Conditions_Hash(dayNumber, zone)`; `CONDITION_SEED_CHECK` draws `GFL_RandomLC(0)`. A key shared by
groups gives them the same pick (the keyed seed).

**The zone-load counter** is `EVENT_WORK_ZONE_LOAD_COUNTER` (0x4051), which `tools/paperwhite2/var_usage.py` (the
variables' survey, beside `flag_usage.py`) found unused with 0x4052-0x406f. `FieldScript_CallOnZoneInit`
(`src/ov012/script_sys.c`) bumps it under `PAPERWHITE2` before the zone's init scripts: every map change and seamless
zone change, not a battle or a menu, so the load seed holds until the next zone load, and after a save and continue.

**Level scaling.** `res/paperwhite2/level_scaling.json` (`paperwhite2/level_scaling_config.h`).

- **The party's level** (`Conditions_PartyLevel`) is the level of the Pokémon doing the battling, Eggs left out. Of
  the `party_top` (3) highest levels, the highest is the ace. Each of the others pulls it down by its gap from the ace
  while the gap is within `party_band` (20) percent of the ace's level, then less and less, to nothing at twice that;
  the average pull, rounded up, comes off the ace's level. So close battlers lower it for a fair fight, and a Pokémon
  too weak to battle doesn't: 80, 74, 73 gives 75; 80, 64, 64 gives 69, the most it can fall (about 13%); 80, 7, 5
  gives 80; 62 and five Eggs gives 62. A missing member pulls nothing. The user chose it on 2026-11-04 for playtesting
  (`design/trainer-scaling.md`); the Encounter Editor's Settings tunes both numbers and tries a party.
- **The adjusted party level** (`Conditions_ScaledLevel`) is the party's level changed by `percent` of it (rounded
  toward it) but by no more than `cap` levels, plus `offset`, from `min` to `max`: a percent at low levels, a flat
  change at high ones. Wild levels go `spread_percent` of the party's level (rounded, from `spread_min` to
  `spread_max`, `Conditions_WildSpread`) either side of it, within 1 to 100. The file has 60%, a cap of 10, offset 0,
  2-100, and a spread of 15% from 1 to 5, to fit the user's table (2026-11-05): a party level of 5 gives wild levels
  2-4, 10 gives 4-8, 20 9-15, 30 15-25, 50 35-45, 80 65-75, 100 85-95.

**Script commands,** in every hack build, before the debug menu's so its removal leaves their IDs:

| Command | ID | What |
| --- | --- | --- |
| `GetPartyLevel kind, result` | 0x2f3 (755) | `PARTY_LEVEL_BASE` (0, the party's level), `_ADJUSTED` (1), `_WILD_MIN` (2), `_WILD_MAX` (3) (`paperwhite2/condition_script.h`) into the variable |
| `CheckCondition id, result` | 0x2f4 (756) | 1 if the condition holds now, else 0; `id` is a `SCRIPT_CONDITION_*` of `paperwhite2/script_conditions.h` |

`res/paperwhite2/conditions/script_conditions.json` names CheckCondition's conditions: `night`, `daytime`, `raining`,
`snowing`, `outdoors`, `in_grass`, `on_water`, `spring` to `winter` (`SCRIPT_CONDITION_NIGHT` 0 and so on, by place:
add new ones at the end). The context is the world, the lead, the party and the field. A script includes the headers
under `PAPERWHITE2`, since only the hack's build generates the second:

```
#ifdef PAPERWHITE2
#include "paperwhite2/condition_script.h"
#include "paperwhite2/script_conditions.h"
#endif
    GetPartyLevel PARTY_LEVEL_ADJUSTED, 0x8000
    CheckCondition SCRIPT_CONDITION_NIGHT, 0x8001
```

The handlers are `src/paperwhite2/ov012/paperwhite2_condition_commands.c`, declared in
`include/paperwhite2/condition_commands.h`, with rows in `EVCMD_TABLE` and `EVCMD_PERM_TABLE` under `PAPERWHITE2` and
`"hack"` entries in `tools/script/field_commands.json`; the debug menu's `Debug` moved to 0x2f5 (757), then to 0x2f6
(758) for `ReloadMapHere`, then to 0x2f7 (759) for `PartyFieldMoveUser`, and is 0x2fb (763) since `Interact` (0x2fa, 762, the interaction menu's, 2026-12-16).

**The debug readout:** Conditions in the START menu (Debug menu, above): the world (season, time, weather, zone and
place, parent zone and place, indoors or outdoors, the terrain groups under the player and under the follower, the
follower), then the lead (species, level, HP %, status, nature), the party level, the adjusted level and the wild
range, the zone loads, the load seed, the day number and the day seed; then each of `debug_samples.json`'s rules (night,
rain, spring or summer, Castelia, lead level 20+, Always shiny on, zone loads 10+, grass outdoors, and a default at
priority 0) with yes or no, three a message; then the pick of `Conditions_Select` with a check seed (and the seed), with
the load seed twice (the same pick) and a keyed seed. Its actions are `DEBUG_ACTION_CONDITIONS_WORLD` to `_PICK`
(34-37). To test: open it outdoors and in a building (Outdoors/Indoors, `outdoor`/`indoor`); in Route 20's grass and
dark grass, on Virbank's puddles, in a cave, on Desert Resort's sand, in Icirrus's snow (the terrain); set the time and
weather overrides in World (Night and Rain become yes); toggle Always shiny (its rule); walk through ten zone changes
(Zone loads 10+; the load seed changes with each, and stays across a battle); in Castelia's buildings (Castelia yes);
reorder the party (the lead and its level); compare the party level and adjusted level with the party's levels.

**Tests.** `python3 -m unittest tools.paperwhite2.test_conditions` compiles `paperwhite2_conditions.c` unchanged with
the host's clang or gcc against stubs of the game's headers (u32 32 bits wide) and drives it through ctypes: every
clause kind at its edges (each season and period, each variable op at the value and either side of it, ranges at their
bounds, species by form, either type, unfilled parts), the samples' tables, the chance's and the weights' distributions
by chi-squared, the share's fraction, priority order, stability under a seed, the party level (the user's examples), the level scaling's defaults,
the hash's identity with the weather date's, and the compiler's round trip, layout and bad names.

**Memory.** About 4.8 KB of the arena's budget (155 KB left before, 150 KB after): main 0x920 bytes (the matcher and
selection 1.6 KB, the fills and loading 0.7 KB), overlay 12 0x720 (the commands 0.25 KB, the spawns' empty stubs, the debug readout about
1.5 KB, which goes with `PAPERWHITE2_DEBUG_MENU`), overlay 36 0x2e0 (the terrain table and the field fill). The tables
are read into the script's heap for each check and freed: 332 and 268 bytes now. `Conditions_Select` keeps 32 bytes
of match bits on the stack.

### NPC spawns

The zones' NPCs' conditions and instances (`docs/paperwhite2/design/overworld-editor.md`, the research's option C),
edited in the Overworld Editor.

- **Data:** `res/paperwhite2/overworld/<zone>.json` (`overworld.schema.json`): for an NPC of the zone's events, by
  its id, a `when` (the conditions' format) under which it appears, and `instances`, the NPCs its record can be, each
  with a `when`, a `weight` and a whole NPC record (`res/field/events/events.schema.json#/$defs/npc`). An NPC with
  instances is their host: its own fields are unused.
- **Packing:** `tools/paperwhite2/overworld.py archive` (`HACK_ARCHIVE_MEMBERS`) adds a member after the events'
  archive's own files (a/1/2/6): a header, a zone's entry each, then a conditions table a zone, whose rules' payloads
  name the NPC (a condition) or the host and carry the instance's 36-byte record. `overworld.py dump MEMBER` lists one.
- **At zone entry,** `Spawns_OnZoneInit` (`src/paperwhite2/ov012/paperwhite2_spawns.c`, from
  `FieldScript_CallOnZoneInit` after the zone-load counter and before the init scripts and `SpawnAllZoneNPCs`) reads
  the zone's table into the game event heap's tail, fills a context (the world, the lead, the party), and gives each
  NPC with rules (its condition, then its instances, one after another) the record it should have now:
  - hidden, with `EVENT_FLAG_SPAWN_HIDDEN` (0x930, set at every zone entry) as its spawn flag, where its condition
    fails, or for a host where no instance holds;
  - for a host, an instance written into its record (its id kept), picked by weight among those whose conditions hold
    and whose own spawn flags aren't set.
  Its rolls (a chance's and the pick) start from the seed its `rolls` names, keyed by its id, a byte of each payload:
  the hour's (`CONDITION_SEED_HOUR`, the default), the day's, the time of day's or each entry's (the load seed). The
  hour's and the time of day's seeds mix in the day. It stores the picks' key, `Spawns_PickKey` (the day, the hour
  and the time of day, hashed), in `EVENT_WORK_SPAWN_PICK` (0x4058). The field then creates, talks to and saves the
  NPCs as its own; a continued game takes them from the save, and a battle or a menu keeps them.
- **In the zone,** `PaperWhite2_SpawnsUpdate` (`src/paperwhite2/ov036/paperwhite2_spawns_field.c`, from the field's
  update after the actors') compares the key for now with the stored one once a second while no event runs (a script,
  a talk, a trainer's sight, a menu). On a change, `Spawns_Repick` reads the table again and works out each NPC's record
  for now. An NPC whose record should change is changed only while it, and where it would appear, are out of the
  camera's view: its box's middle tested against the field camera's perspective, two tiles past its edges, so camera
  areas and the vanilla camera alike; a rail NPC without an actor counts as in view. Its actor is removed
  (`DeleteActor`), its record written, and its actor made again if it shows (`SpawnZoneNPCByUID`). An NPC with only a
  condition has only its spawn flag changed, its original one read back from the zone's entity file, so an init
  script's changes to its record stay. The key is stored once every NPC has its record; until then the rest are tried
  again each second.
- **Groups** (`res/paperwhite2/overworld/groups.json`, `groups.schema.json`; docs/paperwhite2/design/overworld-editor.md,
  Groups): at most one member of a group appears at a time. A member, an NPC's entry (the whole NPC), an instance or
  an ambient, names its group with `"group": {"id", "weight"}`; a group has a name, an optional home zone, `rolls` and
  a `nobody` weight. `overworld.py` adds to each zone's table, after its own rules, each group it has a member of: a
  header rule (payload kind 4: its seed, its index in groups.json, its nobody weight and members' count), then every
  member's parts (kind 5), the rules its own zone works out for it in that zone's order, wherever it is. Before the
  NPCs and ambients are worked out (`Spawns_OnZoneInit`, `Spawns_Repick`, `Spawns_GetAmbients`), `Spawns_GroupDenied`
  works out each member as its own zone would (`ConditionContext_SetSeedZone`: that zone's seeds, the same key and
  order of rolls, so its chance is the same everywhere), picks one by weight or nobody from the group's seed with no
  zone (`SPAWNS_GROUP_SEED_ZONE`, keyed `SPAWNS_GROUP_KEY` plus its index), and denies the zone's members it didn't
  pick: an NPC is hidden, an instance leaves its NPC's pool, an ambient doesn't show and takes none of the 8 places.
  A group with members in several zones can't roll each entry (the packer refuses it); a zone has at most 64 members
  of groups. The debug menu's Conditions, Spawn groups lists the zone's groups: each one's index, how many of its
  members can appear and its pick.
- **Not yet:** a script's `SpawnRefresh`, and NPCs walking off when their time is over.

### Ambients

Sprites drawn without an actor on paths round their places (`docs/paperwhite2/design/overworld-editor.md`, Ambients),
edited in the Overworld Editor's Ambients tab.

- **Data:** `ambients` in `res/paperwhite2/overworld/<zone>.json` (`overworld.schema.json`): each a sprite (an
  `OBJ_CODE_*`) or a set of up to 4, a tile, an offset in it and a height in the world in units, a facing, a path (`perch`, `hover`,
  `ellipse`, `line`, `eight`, with its width, depth, speed and start, or a perch's turns, hops and how often), a shadow
  (none, under its feet, or on the ground below), a `when` and `rolls`. A zone has up to 32 (`SPAWNS_AMBIENT_LIST_MAX`) and
  shows at most 8 at once (`SPAWNS_AMBIENT_MAX`), streamed: those whose conditions hold and whose paths come nearest
  the player, a group's one at most (below); the Overworld Editor warns where more than 8 can hold near one place.
- **Packing:** `overworld.py` adds each as a rule of the zone's table: payload kind 2, its seed, its index, then its
  36-byte record (`SpawnAmbient`, `include/paperwhite2/spawns.h`). `Spawns_GetAmbients` picks a set's sprite with the
  roll its chance was rolled with, so the pick holds as long as the chance does.
- **Streaming** (`Ambients_Stream`, every 8 frames): at the zone's entry, or the field's making again, the ambients
  whose rules hold are its candidates (up to 32), each with its path's area round its place (`Ambients_Area`: an
  ellipse's, an eight's, a wander's and a surface's sizes either way, a line's to its end, a waypoints' points, a
  fly-over's range). A candidate joins, nearest first, while fewer than 8 are made, once its area comes within 14
  tiles east or west and 11 north or south of the player, where its place on its path is out of view (more than 9 and
  7 tiles off; a loop joins where it would be had it run since the zone's entry, `Ambients_JoinPos`; at the entry, in
  view too, behind the fade). One leaves once its area is past 16 and 13 tiles, never while it reacts or a fly-over
  passes: its billboards deleted, its sprites given back (`Ambients_Leave`). One that fled and doesn't return stays
  gone until the zone is entered again; one that returns is back at its place when it joins again.
- **Reset:** `PaperWhite2_AmbientsReset`, from `fieldmap.c`'s open and unload beside the wanderers' reset, clears the
  list, so its handles and object codes (`PaperWhite2_AmbientsUseObjCode`) never outlive the field's billboard system.
  The new system is very likely at the old one's address (py-desmume, 2026-12-21: the same address after the Bag), so
  the address alone didn't tell (until 2026-12-21 it was the only check).
- **In the field,** `PaperWhite2_AmbientsUpdate` (`src/paperwhite2/ov036/paperwhite2_ambients.c`, from the field's
  update after the actors'): when the zone, or the field (after a battle or a menu), is new, the zone's ambients whose rules hold (`Spawns_GetAmbients`, keyed past every NPC's id) each get a billboard of
  their sprite from the actor system's cache, as reflections are (`FldBillboardActor_AddActorPosOrReserve`, with the
  object code's config from `GetNPCMdlInfoForOBJCODE`). Every frame each is placed on its path, at the field's actor
  height offset, and given its animation (standing or walking, by its facing turned by the camera's angle, set only
  when it changes). A shadow is the actors' oval (`FldeffShadow_GetMaterial`, an `#ifdef PAPERWHITE2` accessor in
  `fldeff_shadow.c`, gives the effects' billboard system and the shadow material), made as `FldeffShadow_Init` makes
  one and placed each frame: at its place's height (under its feet, a hop leaving it), or on the highest collision
  layer at or below it (`FieldG3DMapper_GetTerrainAll`), hidden where there's none. No actor, task, event or save
  entry; nothing collides with them.
- **Sprites not loaded** (`#ifdef PAPERWHITE2` in `field_actor_billboard.c`): reflections always find their actor's
  sprite loaded, so the original `FldBillboardActor_AddActorPosOrReserve` drew a billboard with no material for a code
  that isn't (an empty slot's or another sprite's). It now waits for the sprite, loaded on demand as an NPC's is. An
  ambient is made only where `FldBillboardActor_CanLoadObjCode` finds its sprite loaded, on its way, or a cache entry
  free (counting loads still on their way); where the cache is full it doesn't show. An NPC's going keeps a sprite an
  ambient uses (`PaperWhite2_AmbientsUseObjCode`, checked in `FieldBillboardActor_UnbindActorObjCode`), and a zone
  change cancels an ambient's load still waiting (`FldBillboardActor_CancelPendingPos`) and unloads a sprite loaded on
  demand that no actor, ambient or waiting actor uses (`FldBillboardActor_ReleaseObjCode`).
- **Sprites by condition:** a sprite of its set can have a condition (`{ "sprite", "when" }`), packed as a rule of its
  own straight after the ambient's (`SPAWN_KIND_AMBIENT_SPRITE`, its payload the object code): while any of those
  holds, `Spawns_GetAmbients` picks among them by its roll, otherwise among the plain ones (none: it doesn't show). A
  Taillow in spring and a Pidove otherwise is a Taillow with a spring condition and a plain Pidove.
- **Traveling paths** (`Ambients_Travel`): `wander`, tile to tile on the ground (its height over the ground kept)
  within `width` and `depth` of its place, a pause of about `every` seconds (3); `waypoints`, from its place to each
  of up to 6 `points` (units from it) and round, or `back` the way it came, at its `pace` (tiles a second, 2), waiting
  `wait` seconds at each; `peek`, under the ground for `wait` and up for `up` seconds (4 each), rising and sinking
  over 8 frames, out of sight (no sprite, no shadow, no reaction) while down; `surface`, as a peek, bobbing while up
  and coming up elsewhere in its area; `flyover`, while the player is within `range` tiles (12) of its place, every
  `wait` seconds or so, across the screen from 14 tiles before the player to 14 past, `height` units over it (64), at
  its `pace`, on its `heading` or a new one each pass, its shadow on the ground. The Overworld Editor draws a wander's
  or a surface's area and a waypoints path's stops, and previews them all (a fly-over over its own place).
- **Reactions** (`react`): when the player comes within `near` tiles (3), or `startle` (near + 2) while it runs or
  cycles, and no event runs, it flies away (up at its `climb`, 30 degrees, its shadow on the ground), runs away (along
  the ground) or hides (sinks 20 units over 12 frames): on its heading, away from the player
  (`FX_Atan2Idx` of the way from the player to it) or its `direction` (degrees clockwise from north), varied at random
  by its `spread` either way (20), at its `speed` (6 tiles a second). It may change to another sprite as it reacts
  (`sprite`, loaded with it and hidden until then, so a sitting Pidove becomes the follower's flying one), show a
  bubble (`emote`: the field's four, over it with `FldeffEmotionBubble_SetPos`) and give a cry (`cry`, a species). It's
  gone after 4 seconds or 12 tiles from the player; with `returns`, it comes back after `min` to `max` seconds counted
  while the player is past its startle radius and 2 tiles more from its place, unseen once that's off the screen;
  without, not until the zone is entered again. A line can also climb (`path.height`, units), straight up with no width
  or depth.
- **Chained reactions** (`react.chain`, `AMBIENT_FLAG_CHAIN` in the record's flags, off by default so a zone without it
  packs the same bytes): whenever an ambient starts to react, for the player or for another, each other ambient at home
  with the flag whose own `near` radius (tiles, square as the player's is) holds the reacting one's place
  (`Ambients_AlertOthers`) waits 2 to 8 frames at random (`AMBIENT_CHAIN_DELAY_MIN`/`MAX`, counted while no event runs)
  and then reacts by the same code (`Ambients_StartReaction`: its kind, heading away from the player, sprite, emote and
  cry), so a flock lifts off in a ripple, and the chain carries on as those alert theirs. A delay waiting isn't set
  again, and one that reacts first for the player drops it. The work is a loop over at most 8 ambients on a reaction
  only. The Reaction section's **Chain** checkbox sets it.
- **A perch's turns** go to the directions its `faces` names (all four without it): a bit each in the record's flags
  from `AMBIENT_FLAG_FACES_SHIFT`, which `Ambients_PickFacing` picks among at random.
- **In the editor:** each ambient's path is drawn round its place at its height (brighter when chosen), and the map's
  Movement preview moves them as the game does (`editor/src/modules/overworld/ambientPath.ts`, after `Ambients_Move`:
  the paths, the facing from the way it goes, a perch's turns among its faces and its hops, a walking Pokémon's two
  frames always playing); `tests/ambient-path.test.ts` checks it against the formulas.
- **Not yet:** flying off when the player comes near, picking again in the zone, and sprites from the encounters.
- The Entralink run's **room ambients** (NPCs of type `ambient`, which fade or run away as the player comes near) are
  the rooms' own actors, not these: `docs/paperwhite2/design/entralink-roguelike-prototype.md`, "Room ambients".

### Wanderers

Wild Pokémon seen in tall and dark grass (`docs/paperwhite2/design/overworld-editor.md`, Overworld encounters), a
zone's population spread over the area round the player and kept through menus and battles, those near the screen
drawn as the ambients are, without an actor (`src/paperwhite2/ov036/paperwhite2_wanderers.c`,
`include/paperwhite2/wanderers.h`, from the field's update after the ambients'; the records in ARM9 main,
`src/paperwhite2/main/paperwhite2_wanderer_store.c`). Stage 1: spawning, rising and sinking, random wandering, the
touch and the battle; 2026-12-21: kept, and the route's population (`encounters.md`, "Wanderers: kept, and the
route's population", has the design and its numbers); later that day, how they come and go by species (rising,
landing, appearing; running, flying, teleporting, burrowing), going after the player runs from their battle, and kept
clear of NPCs (`encounters.md`, "Wanderers: how they come and go").

- **Spawning:** a sweep of the area (49 by 49 tiles round the player, a row a frame) counts the zone's tiles whose
  encounter type is `ENCTYPE_GRASS` or `ENCTYPE_GRASS_RARE` (`EncSys_GetTileEncType`, the step's
  `FieldEncount_DecideTypeByTerrain`; only the chunks' spawn tiles, which `tools/paperwhite2/tree_tiles.py` marks, have
  their terrain read) and wants one wanderer for each 16 (16 at most); at its end as many as it lacks are placed on
  such tiles, one a frame (`encounters.md`, "Wanderers: the frame's cost"), at least 3 tiles from the player and 5 from each other, more than 2 from any NPC (any
  actor but the player and the follower, `WANDERER_NPC_CLEAR`), never where a screen round the tile
  already holds 3, those ahead of the player (the way it faces) 3 times as likely and those 8 or more tiles from the
  nearest other twice, 11 or more four times. One placed off the screen is data only, standing still until the player
  comes near; one placed in view comes in one of its species' ways, at most one every 2 to 4 seconds. Its Pokémon is the one a step there would
  bring (`EventWildBattleCall_PickWanderer` in `field_encount.c`: `FieldEncount_GenWilds` with one Pokémon, no
  partner and through a Repel, the new encounter data's context and the debug overrides). Its whole PID is rolled
  then as the battle would roll a wild one's (`FieldEncount_RollWildPID`: the lead's Cute Charm, the Shiny Charm and
  the Pass Power's rolls, the debug Always shiny), and kept in its `WildPkmParam` (`pid`, `fixedPid`), which
  `FieldEncount_CreateWildPkm` uses for the battle's Pokémon: its shininess and sex are the PID's, and the Pokémon
  caught is the one seen (its nature is still picked by the battle, Synchronize included). Its sprite is its follower
  sprite for its species, form, sex and shininess (`PaperWhite2_FollowingCodeFor`, the follower's registry match
  without its side effects), loaded on demand where the sprite cache has room (`FldBillboardActor_CanLoadObjCode`),
  with a palette of its own varied by its PID (`paperwhite2_actor_palettes.c`, a slot for each of the 5 actor slots;
  palette-variation.md, Field sprites). In view by where the field camera shows its feet (`Wanderers_ViewAt`, its
  tile's ground projected through the camera's matrices, so lower ground farther up the screen counts): drawn within 32
  pixels of the screen, forgotten past 64 with its data kept; one that reaches the screen with no slot free or no room
  for its sprite goes, unseen. While the view is full (3 wanderers drawn within the 32 pixels, or 8 sprites of the
  field's billboard scene on the screen, `WANDERER_CROWD`: the player, the follower, NPCs, ambients and wanderers), none is drawn as it comes
  near and none rises in view: it waits as data, and one not drawn blocks no one (`encounters.md`, "A full view").
- **Rising and sinking:** from 20 units under its tile's ground over 12 frames (the ground hides what's under it),
  and back down at the end of its 20 to 40 seconds, where its tile has grass (`0x20`). Where it has none (a cave's
  floor, sand), it appears in a dust cloud instead, cut off after a second as it shows. It goes from sand or snow
  (tiles that take marks, `0x08`) by sinking in as from grass, in the landing puff (`FldeffDust_StartAt`), and from
  other ground (a cave's floor) in a whole dust cloud, gone a third of the way in: the rustling spots' dust cloud
  played once, silent both ways (the real one's `SEQ_SE_FLD_73` is played by its spot's own task,
  `EncountTask_PlaySound`, and stays the sign of a real one), by `EncountTask_PlayOnceAt`, an `#ifdef PAPERWHITE2`
  task in `fldeff_encount.c` that draws the phenomenon's shared model at its own frames and puts the model's back after, so a real dust cloud nearby plays on
  as it was. Where a field has no dust cloud, the landing actors' puff (`FldeffDust_StartAt` in `fldeff_dust.c`) for 4
  frames. How it goes is by the tile it's on then. One not drawn goes unseen when its time is up. These are the
  `rise` and `burrow` ways; a species may instead land, appear, run, fly or teleport (below).
- **Coming and going** (`overworld.arrives` and `.leaves`, a way picked at random each time; `encounters.md`, "Wanderers:
  how they come and go", has the looks and the constants): `land` swoops in from the distance with the actors' shadow
  under it (`FldeffShadow_GetMaterial`, a billboard of the effects' system as the ambients' shadows), `appear` blinks
  in in the Join Avenue's sparkle; `run` runs along a path searched for once (`Wanderers_Search`, over the tiles an
  actor's step may take, `Wanderers_CanRunTo`: no blocking or water tile, ledge or actor) to a goal off the screen
  straight away from the player, a little faster than the bicycle, gone past the screen, or going where it is (as
  `burrow`) with no path, at 3 seconds or when the player catches up (`encounters.md`, "Wanderers: fleeing that
  works"), or, by a chance that falls with the distance (85% a step away, 25% at 5), into the nearest tree within 5
  steps, away from the player: it heads for it, dashes onto it and up to a tile further into the wood, and vanishes
  with the rustle (since 2026-12-22, `Wanderers_PickTree`; the
  chunks' tree tiles, a member of the map models' archive that `tools/paperwhite2/tree_tiles.py` derives from their
  tree textures and collision; `encounters.md`, "Wanderers: into the trees"); a slow species lumbers a tile or two, then sinks; `fly` lifts off and climbs away from the player on the
  screen with its shadow under it (`Wanderers_FlyHeading`: never toward the camera), `teleport` blinks out. A flight's
  and a landing's path is checked against every terrain layer and the trees as it starts (`Wanderers_PickFlight`:
  turned, shortened or straight up or down where blocked, else a sparkle; `encounters.md`, "Wanderers: flight paths
  clear of the terrain"). The ways of
  going play faster than those of coming. One going is no wall for the player. By default a Flying type or one that
  floats flies and lands, any other runs and rises.
- **Wandering:** a step every 20 to 80 frames onto a neighbouring tile of the same encounter type, at most 8 units
  higher or lower, that no actor or other wanderer is on or walking to, not beside the player (where the
  follower walks) and not within 2 tiles of an NPC (one already that near steps only away), over 12 frames, facing its
  way, its animation always playing.
- **Solid, and the touch:** `CheckActorNewPosOtherActorCollision` (ov012's `field_actor_tool.c`) blocks any actor's
  step onto a wanderer's tile or the one it walks to (`PaperWhite2_WanderersCheckGridCollision`); the player's step
  onto one touches it, as one stepping into the player does. The touch waits for the player to be free (no event, not
  mid-step; given up after 2 seconds), then the grid's event check (`fieldmap_event.c`, after the follower's) starts
  its event: the two face each other, its cry plays with a "!" over the one walked into, the surprised one (over the
  wanderer `FldeffEmotionBubble_SetPos`, an `#ifdef PAPERWHITE2` bubble over a place in `fldeff_emotion_bubble.c` that
  ends itself; over the player the actor's bubble), and as the "!" ends (36 frames) the single
  battle with it (`EventWildBattleCall_CreateWanderer`: `FieldEncount_SetupNormal` with one Pokémon, then
  `EventWildBattleCall_CreateCore`). It stays on the field through the battle's transition, and in the store through
  the battle; back on the field, the last battle's result settles it: the player ran, it's drawn again and goes in
  its way of going once the fade-in is done, so it isn't walked into again (`leaveNow`; untouchable meanwhile);
  beaten, caught, fled or a draw, it's gone.
- **Kept:** the field's going and making (`PaperWhite2_WanderersReset` in `FieldRoutine_Open` and before
  `FieldEffects_Free`) only forget their billboards and effects (a step ends on its tile, a rise is done, a sink
  gone); the next field draws those near the screen where they were, the same Pokémon in the same state. So menus,
  the Bag, the party, the C-Gear's apps, saves and battles keep them; a soft reset doesn't.
- **None** on rails, with a partner, or with the debug menu's No wanderers; all go at a zone change, which starts a new
  population. At a seam (`Field_SwapZoneByMatrix`, the same field) those on the screen leave in their own ways instead,
  marked `leaving`, no part of the new zone's population, spacing or view count, in 5 spare records
  (`WANDERER_RECORDS`); a warp, a gate or a fade still drops them all (`encounters.md`, "Wanderers: leaving at a
  seam"). A freed palette copy's VRAM is held for 3 field frames (`PaperWhite2_ActorPalettes_Tick`), so a wanderer
  that goes never shows another sprite's colours on the frames the screen still draws it.
- **Effects:** it stands in its grass as an actor does: the actors' grass (`FLDEFF_GRASS`) at its tile
  (`GrassTask_StartAt`, an `#ifdef PAPERWHITE2` grass without an actor in `fldeff_grass.c` that stays until its owner
  deletes it), its kind by the tile and the season (`ActorTerrainEffect_GetGrassKind`: dark, the C grasses, snowy).
  It shakes as one rises (with the rustle's sound, `SEQ_SE_FLD_70`), as it sinks (again with the sound) and on each
  tile it steps onto, on one tile only, as an actor's: going down or sideways it moves to the new tile as the step
  starts, going up once it's there. On ground that takes marks (`0x08`) a step leaves one on the tile it starts
  from, as an actor's (`ActorTerrainEffect_Footmark`'s choice, by the ground, the season and the model's footprint
  type; `Footmark_StartAt`, an `#ifdef PAPERWHITE2` mark at a tile in `fldeff_footmark.c`): tracks in deep sand,
  footprints in sand and snow. In deep sand it stands 7 units sunk in, as actors do (`ActorTerrainEffect_DeepSand`),
  from each step's start; like them, it has no shadow there (none of its tiles has the shadow flag, `0x80`), as it has
  none anywhere. One that floats (`grass` false) leaves no marks and doesn't sink. A shiny one sparkles (the Join Avenue's sparkle,
  `FldeffFesSparkle_Start` and `_Show`, which every field loads) for half a second as it rises and every 5 seconds
  while it's out; silent for now.
- **Shiny sprites:** 975 of the followers' shiny rows are placeholders (`"placeholder": true`), the normal sprite in
  the registry, from the imported pack; a shiny wanderer (or follower) of such a species looks normal but sparkles.
- **Per species** (`res/paperwhite2/encounters/species/<species>.json`'s `overworld`, the Encounter Editor's
  Overworld card; packed as a byte a species in the encounter member's species table,
  `PaperWhite2_Encounters_GetSpeciesOverworld`): `appears` both (by default), steps (a wanderer's slots leave it out,
  `PaperWhite2_Encounters_SetForWanderer` around the pick) or overworld (a step's leave it out), the others' weights
  filling its share; `leaves` and `arrives` (Coming and going, above; a second byte a species, version 3,
  `PaperWhite2_Encounters_GetSpeciesStyles`); `wanders` random (by default), aggressive (within 5 tiles of the player, steps that bring it
  nearer, at 8 frames a tile with pauses of 6 to 20, and may come beside the player to walk into it) or passive
  (within 4 tiles, steps that take it away, never into the player); `grass` false for no grass under it;
  `flee_speed` normal, fast or slow (bits 5 and 6, `ENCOUNTERS_FLEE_*`; slow by default from 200 kg; a run keeps
  a fifth ahead of the player's pace, walking, running or riding, and a fast one half as fast again); `sprite` and
  `fly_sprite`, its own walking and flying sprites (`encounters.md`, "Wanderers: walking and flying sprites"; a table
  after the species table, version 4, `PaperWhite2_Encounters_GetSpeciesSprites`; with `water_cut`, its pixels cut
  at the waterline by facing, version 5, `PaperWhite2_Encounters_GetSpeciesWaterCut`): one with a flying sprite has both
  billboards while it's drawn and shows the flying one while it swoops in and flies away. A walking sheet's code has
  its battle group's palettes in the model table's member 24 (version 3, the walking codes after the followers'), so a
  shiny one shows shiny on its walking sprite too; only on an opted-out sheet does it keep its follower sprite.
- **On water** (`encounters.md`, "Wanderers on water"): surf tiles are swept too (one in 4 counting for the
  density); one there is a surf encounter's Pokémon, drawn cut at the waterline (40% of its sprite's drawn rows cut
  off its bottom, the rest lowered by as much: `paperwhite2_billboard_cuts.c`, hooked in `BillboardActorScene_Draw`),
  keeps to the water, rises out and dives in as the cut takes less or all of it, with the rippling water phenomenon's
  ring under it, one looping task moved with it every frame and drawn with the actors' shadows so the sprite covers its
  back half (`sWaterLook`: the ring, the actors' shadow, the shallow water's ripple or none). One that floats over
  its grass (`grass: false`) hovers 4 units over the water instead, uncut, with the actors' shadow under it, and
  comes and goes in its ways as on land (2026-12-22). The ring is the wanderers' own copy of the phenomenon's model
  (`tools/paperwhite2/wanderer_ripple.py`, `res/paperwhite2/wanderer_ripple/ripple.png`, two members of a/1/2/7 before
  the encounter data's; `EncountTask_LoadModelCopy`), so its art can differ from the real rippling spots'. Its
  textures are sent by the field's VBlank task (`PaperWhite2_WanderersVBlank`, from `FldActSys_AsyncMatLoadTCBFunc`
  as the follower's and the screen shadow's; the rings drawn once they're sent), not from the update, where they
  blanked lines on a 3DS (2026-12-23, `encounters.md`, "Wanderers: VRAM only at the VBlank")
- **Repel:** while one is on, a wanderer weaker than the first Pokémon that can battle wanders as a passive one does
  and never walks into the player (who can still walk into it), as a Repel keeps a step's away. None goes onto the
  tile behind the player, where the follower walks.
- **Friendly ones** (2026-12-21, the user's design; `encounters.md`, "Wanderers: a rare friendly one", has the
  reactions): 1 passive one in 100 (`WANDERER_FRIENDLY_PERCENT`, rolled at its spawn) is friendly, kept in its record
  (`friendly`, `met`, `noteNext`, `gender`; the record 84 bytes then, 88 with the ways of coming and going). It wanders at random, never away
  from nor into the player, lives 20 seconds longer, and while it stands a music note (the field's own
  `EMOTION_BUBBLE_NOTE`, silent) pops over it every 4 seconds, holding it still for 40 frames; since 2026-12-22 its
  bubbles stand 3 pixels over its sprite as drawn (its facing's face's first drawn row, less the water's cut; the lift
  `FldeffEmotionBubble_SetPos` takes, and the rows over its head `FollowingEffects_EmoteBeginQuad` takes). A step into
  it, or A in front of it (`Wanderers_CheckTalk`, the grid event's check, now before the follower's A; since
  2026-12-22 A at any wanderer, below), touches it:
  the two face each other, a note (with its sound) and its cry, then global script 10257 (`SCRID_WANDERER_FRIENDLY`,
  `global_10250.s`) with its species, level, actor ID, form, shininess, ability and sex in 0x8020-0x8026. Its actor
  ID in the interaction's memory and commands is `WANDERER_ACTOR_FIRST` (0xf000) plus its record's index; its first
  meeting starts that memory afresh at mood 2 (`PaperWhite2_Interact_Reset`). The interaction's bubbles show over its
  billboard (`FollowingEffects_EmoteBeginQuad`, the follower's bubble over a scene billboard no actor owns). The
  script ends the meeting with `Interact INTERACT_ACTION_WANDERER_END` (22): it stays (back to wandering, and met again
  on the next touch with its used choices greyed), runs off (it goes at once in its way of going, while the script's
  message shows),
  joined (gone; the script first sends it into its Poké Ball with `RECALL`, below, which takes it away, then it
  joins with its PID through Interact's `JOIN`, Pokémon interaction menu below), or its battle
  once the script is done (the wanderer's own, `store->battle`, with the catch bonus the
  script set), or enraged: friendly no more, its battle with `PaperWhite2_Interact_SetEnraged`, which
  `PaperWhite2_EnragedBattle_Start` (`src/paperwhite2/ov167/paperwhite2_enraged_battle.c`, from
  `BtlServerFlow_InitWork`) turns into an event item raising each foe's Attack and Sp. Atk by 1 as it first comes in
  (`ENRAGED_STAT_STAGES`), with the usual stat-rise animation and messages. This is the user's approved exception to
  vanilla battle mechanics (2026-12-21: "it's using existing mechanics to add more flavour and personality to Pokémon
  interactions, a pillar of this hack"), on the precedent of Gen 7's totem Pokémon. After its battle it's as any
  wanderer's: the player ran, it goes in its way of going.
- **A to meet one** (2026-12-22, the user's design; `encounters.md`, "Wanderers: A to meet one", has the shares and
  moods): A in front of any wanderer (`Wanderers_CheckTalk`) touches it with a kind (`WANDERER_TOUCH_*`, from
  `Wanderers_TalkKind`): a friendly or met one is met; a shiny one battles; any other rolls meet, battle or run off,
  60/30/10 for a passive or random one and 20/70/10 for an aggressive one (`WANDERER_MEET_*SHARE`). Met: the same
  touch event with a "?", global script 10257 with 0x8028 = 0 (its curious greeting), its memory started at its tier's
  and wandering's mood (`Wanderers_MetMood`: 0, -1 or -2) instead of 2. Run off: the event sets `leaveNow` and ends at
  once. A walk into one is still `WANDERER_TOUCH_BATTLE` (a friendly one's `MEET`). One met that stayed wanders as a
  friendly one does (at random, never into the player). The grid event runs after the field's NPC and sign checks and
  before the follower's, so neither is shadowed.
- **Shy common ones** (2026-12-22): a passive one whose candidate was of the common tier (the record's `tier`, from
  `PaperWhite2_Encounters_GetPickedTier` in `paperwhite2_encounters.c` right after `EventWildBattleCall_PickWanderer`)
  sets `leaveNow` at 5% (`WANDERER_SHY_PERCENT`) when the player first comes within 2 tiles (`Wanderers_CheckShy`,
  `playerNear` so once an approach); never a shiny, friendly, met or leaving one.
- **Not yet:** the zone's switch, a "!" for an aggressive one noticing the player, a sparkle sound, the sparkle's
  height by the sprite; keeping them past a soft reset (they aren't saved); a debug toggle for friendly ones.

### Roaming legendaries

Phase 1 of `design/roaming-legendaries.md` (sections 9 and 9.2 are the user's decisions): Articuno, Zapdos, Moltres,
Raikou, Entei, Suicune, Tornadus and Thundurus roam Routes 1-23 once released, one to a route. Header
`include/paperwhite2/roamers.h`; the core in overlay 12 (`src/paperwhite2/ov012/paperwhite2_roamers.c`), the roll and
the battle's Pokémon in overlay 36 (`src/paperwhite2/ov036/paperwhite2_roamers_field.c`).

- **Data:** `res/paperwhite2/roamers/roamers.json` (each roamer's species, form, level, group, odds, methods and
  weather; the clock's minutes, the most moves counted at once, the scatter's links) and `routes.json` (the route
  graph: each route is a town map place of `res/town_map/` with its outdoor zones, map type 0, by their headers'
  place; the links are a hand list, taken both ways), with schemas. `tools/paperwhite2/roamers.py` checks them and
  writes `paperwhite2/roamers_config.h` (only `#define`s: the `ROAMER_*` and `ROAMER_GROUP_*` IDs for the scripts,
  and the `ROAMERS_DATA` and `ROAMERS_ROUTES` initializers). A roamer's routes are those of its list (all when it
  lists none) on which one of its methods has a step rate in some season (`res/paperwhite2/encounters/areas/`): Routes
  17 and 21 are water only, so the walkers (the beasts but Suicune, and the forces) never go there. Route 10 has no
  town map place in White 2, so 22 routes. Tests: `tools/paperwhite2/test_roamers.py` (fixtures, and the real data
  packs).
- **Save:** the World Trade block (`SAVE_BLOCK_WORLDTRADE`, 0xf8 bytes), which only the GTS used and whose code is a
  shell. `RoamersSave`: magic, version, the battle's roamer, Freeze movement, the clock of the last count, the
  player's zone then, and 8 slots of 0x18 (species, form, level, HP or `ROAMERS_HP_FULL`, status, state, zone, timer,
  PID, IVs, nature, the seen flag, the day it was knocked out): 0xd0 bytes, the rest reserved. A block without the
  magic and version (the GTS's zeros) is cleared on first use. The original's `EncountSave` slots stay unused.
- **Release:** the script command `Roamers action, arg1, arg2, result` (0x2f9, `paperwhite2/roamer_actions.h`):
  `ROAMERS_ACTION_RELEASE` with a roamer (`ROAMER_*`), a group (`ROAMERS_TARGET_GROUP + ROAMER_GROUP_*`) or all
  (`ROAMERS_TARGET_ALL`) releases each one not released yet onto a free route, with a PID (the Shiny Charm's and Pass
  Power's rolls, and the debug menu's Always shiny), IVs and nature rolled; `GET_STATE` and `GET_ZONE` read a roamer.
  A script includes `paperwhite2/roamer_actions.h` and `paperwhite2/roamers_config.h` for the names. The debug menu's
  Release all calls the same function.
- **Movement, "settle, then scatter":** `PaperWhite2_Roamers_OnZoneChange` counts the clock's seconds since the last
  count (`RTC_ConvertDateTimeToSecond`, the cached clock) on each roaming roamer's timer, except the one on the route
  the player was on, which waits; each time a timer runs out (15 minutes) the roamer moves to a free neighbouring
  route (the nearest free one of its own when its neighbours are taken). Never onto another roamer's route or the
  player's (both the zone being left and the one entered). At most 4 moves' time is counted at once, so a long break
  moves each roamer 4 routes at most; a clock set back counts nothing. It is called by `ZoneChange_OnMapChange`
  (warps, before the new zone's weather), the field's seamless zone change (`fieldmap.c`, before
  `Field_SwapWeather`) and `ZoneChange_OnFieldLoad` (every field that opens, which is how a continued save, which
  opens its field without a zone change, counts the time the game was off). Nothing counts while Freeze movement is
  on or an Entralink run is (`EntralinkRun_IsActive`); their time isn't counted later.
- **Encounter:** in `EventWildBattleCall_CreateRandom` (`src/ov036/field_encount.c`) `PaperWhite2_Roamers_Roll` takes
  the original's `FieldEncount_RndCheckRoaming`'s place: after a step's encounter has passed its rate check, the
  roamer on the player's route, if the encounter's type is one of its methods (walk: grass, dark grass, a cave's floor
  and rustling spots; surf; fish; none of them fish), the lead's Intimidate or Keen Eye doesn't keep it off
  (`FieldEncount_PaperWhite2_IsLevelRepelled`; a Repel never does since 2026-12-21) and its odds come up (50%), is the battle: a single battle
  (`FieldEncount_SetupRoamer`, the original's `SetupRoaming` with the setup's flag 8, so the roaming AI) of the
  Pokémon its slot makes (`PaperWhite2_Roamers_MakePkm`: species, level, the trainer's ID, IVs, PID, form, nature,
  the stats, then the HP kept and the status). It comes before N's Pokémon. Its seen flag is set.
- **After the battle** (`EventBattleCall_SyncGameDataOnReturn`, `src/ov012/event_battle.c`, before the zone's weather
  is set again): caught, the roamer is gone (`ROAMER_STATE_CAUGHT`); knocked out, it is back on any other day
  (`ROAMER_STATE_KNOCKED_OUT` with the day), at full HP with a new PID, IVs and nature, so its shininess is rolled
  again; otherwise (it fled, the player ran or lost) its HP and status are kept and it scatters at once, at least 2
  links away.
- **Fleeing:** the roaming AI (`res/trainers/ai/roaming_pokemon.s`) tries to flee every turn unless trapped. In
  `ServerControl_EscapeSub` (`src/ov167/btl_server_flow.c`) a roaming battle's wild Pokémon now escapes by the
  player's rule against the player's Pokémon (always when it is the faster, else speed × 128 / the other's speed in
  256, Run Away and the Smoke Ball as for the player), without the player's tries' bonus; the original let a wild
  Pokémon always flee. Trapping moves, abilities and items hold it as before; a failed try says "The wild ... can't
  escape!" and takes its turn.
- **Weather:** `GetDefaultWeatherValue`, the first source of `GetWeatherAll`, returns a roaming roamer's weather on
  its route: Tornadus gusty rain, Thundurus, Zapdos and Raikou thunderstorm, Suicune snow (`WEATHER_FLAKE`), Articuno
  hail (`WEATHER_BLIZZARD`, the heavier snow). Entei's and Moltres' harsh sun is a later phase's new weather: they have
  none for now. The weather comes and goes with the zone's next weather reset (entering it, a battle's end, the debug
  menu's Release all and Bring one here).
- **Gate boards** (2026-12-21, `design/roaming-legendaries.md` section 12): when the player enters a gate, its
  electronic board (`src/ov104/field_gimmick_gate.c`) may show, among its news, a hint at a roaming roamer: one of its
  `hints` in `roamers.json` (the text bank `roamer_hints`, `res/text/system/roamer_hints.txt`, `\from{roamers.hints}`,
  which `tools/text/text_sources.py` takes from `roamers.py`'s `hint_lines`), `{route}` its route's place name (the
  WordSet's word 0, `{0105:0}` in the bank). `PaperWhite2_GateHints_Pick` (`src/paperwhite2/ov104/
  paperwhite2_gate_hints.c`, header `paperwhite2/gate_hints.h`), at `hint_chance` percent (100 for now), picks a
  roaming roamer with hints, weighted by its route's links from the gate's routes (the gate's parent zone's and its
  board's weather zones', `Roamers_GetDistances` from a set of routes): 8 on the gate's route, 4 a link away, 2 two
  away, else 1; then one of its hints at random. The choice is kept in the gate's save (`GimmickGateSave`'s padding,
  `roamerHint`), which the map change clears, so a menu or a reload in the gate shows the same hint. On the usual
  board the hint takes the place of one of the three local news (textures 3-5, the weekday messages), which one
  following from the hint; after the Hall of Fame it follows the Hall of Fame's news on texture 4, which that board
  leaves free. A board with a story event's news (`GimmickGate_SetupEntryMessages`) shows none. A roamer no longer
  roaming when the board is built (caught in between) gives the local news back.
- **Memory:** overlay 12 +3.4 KB (the core 2.3 KB with its 0.3 KB of tables, the debug menu's actions 0.9 KB), overlay
  36 +0.5 KB, overlay 167 a few dozen bytes; the DS arena 0x55e0 → 0x46c0 (17.7 KB). No heap or RAM besides the save
  block's 0xd0 bytes. The gate boards: overlay 104 +0x300 (under overlay 94's end, so it doesn't move the arena),
  overlay 12 +0x20 (the distances from a set of routes), so the arena 0x194e0 → 0x194c0; while a board is built, a
  WordSet and the place names' bank on the field heap for a moment.
- **Not in phase 1:** the DexNav's Roamers page, the story's releases; harsh sun, the editor's page and the gate
  boards came later.

### Wild encounters

The slot tables are replaced by per-species data packed by area: `docs/paperwhite2/encounters.md`.
- **Runtime:** `src/paperwhite2/main/paperwhite2_encounters.c`.
- **Packer:** `tools/paperwhite2/encounters.py`, which adds a member after `a/1/2/7`'s tables.
- **Data:** `res/paperwhite2/encounters/`.
- **Hooks:** `src/ov012/eventdata_system.c`, `src/ov036/enc_pokeset.c` and `src/ov036/effect_encount.c`.

Where no Pokémon can appear there is no encounter, and an original table's empty slot gives none either. A Repel
keeps every random step and surf encounter away (a rod's bite still comes) whatever its level, and lets only the roaming legendaries through
(2026-12-21; `encounters.md`, Repel).

### Encounter chains

Consecutive wild battles with one species, each ended by catching or knocking it out, make the next Pokémon of that
species better; the chain never makes the species more likely to appear. The user's decisions of 2026-11-30. Header
`include/paperwhite2/encounter_chain.h`, the code in main (`src/paperwhite2/main/paperwhite2_encounter_chain.c`), so
the field, the battle's end, the DexNav and the debug menu share one chain.

- **State:** `sChain` (species, count), 4 bytes of main's BSS, RAM only: a reset or power-off ends it. Species only:
  forms and sexes are one chain. The count stops at `ENCOUNTER_CHAIN_MAX` 999.
- **What counts:** a battle that `FieldEncount_SetupNormal` (`src/ov036/field_encount.c`) makes with an encounter type
  gets the setup flag `ENCOUNTER_CHAIN_BTL_SETUP_FLAG` (1 << 22, which the battle doesn't read): a step's encounter
  (grass, dark grass, cave floors, surf, rustling spots and the other effect spots, Sweet Scent, the hack's triples),
  a fishing rod's and a wanderer's. A static battle (`EventWildBattleCall_CreateStatic`, the scripts' wild battles,
  made with `ENCTYPE_NONE`), a roamer's, N's Pokémon, the Entralink run's battles (their own setup) and trainers'
  don't, and neither count nor break it; nor does changing zone.
- **After the battle** (`EventBattleCall_SyncGameDataOnReturn`, `src/ov012/event_battle.c`, after the roamers'):
  `PaperWhite2_EncounterChain_OnBattleEnd` reads a flagged wild battle's result. Won or caught (`BTL_RESULT_VICTORY`,
  `BTL_RESULT_CAPTURE`: every wild Pokémon knocked out or caught) with the setup's foe party all one species: +1 when
  it is the chain's, else a new chain at 1 of it. A double or triple of two species ends the chain, as do running,
  the foe fleeing and a loss (any other result). A battle is one link, however many of the species it had.
- **Bonuses**, for a Pokémon of the chain's species made by a counting encounter (the manager's encounter type isn't
  `ENCTYPE_NONE`), with the count as it is when the Pokémon is made:
  - **Shiny:** `FieldEncount_RollPID` (`src/ov036/enc_pokeset.c`) adds one PID roll per 4 links up to 40 (10 rolls) to
    the base roll, the Shiny Charm's 2 and the Pass Power's. A step's Pokémon rolls when the battle is made; a
    wanderer at its spawn (`EventWildBattleCall_PickWanderer`), so a chain's shiny wanderer shows its shiny colours.
  - **IVs:** `FieldEncount_CreateWildPkm` makes the Pokémon with random IVs, then `PaperWhite2_EncounterChain_RollIVs`
    keeps each IV's best of 1 + min(count, 30) / 10 rolls of 0-31 (2 from 10 links, 4 from 30), before the stats are
    recalculated. A wanderer's IVs are made when its battle starts.
  - **Hidden ability:** `PaperWhite2_Encounters_SetupParam` (`src/paperwhite2/main/paperwhite2_encounters.c`) rolls
    the candidate's chance (the encounter data's `hiddenAbility`, in percent) in tenths, chance × 10 plus 5 tenths a
    link up to 40 (+20 points), when the species (and form) has a hidden ability. A wanderer's is rolled at its spawn.
    The debug menu's Force species replaces the species after this roll, so the forced species gets the bonus only
    when the area's own Pokémon is the chain's.
- **DexNav:** a placeholder "Chain: Pidove ×12" at the right of the top screen's title while a chain exists
  (`Dexnav_DrawTitle`, `Dexnav_Text_Chain`), until the DexNav's redesign.
- **Debug menu:** Encounters... has "Chain: <species> ×<count> (+10)", which adds 10 links (with no chain, it starts
  one of the forced species, else of the party's first Pokémon), and "End the chain" (`DEBUG_ACTION_CHAIN_ADD`).
- **Memory:** ARM9 main +0x180, overlay 12 +0x80 (the hook and the debug menu's action), overlay 36 +0x20; the DS arena
  0x4040 → 0x3e20 (15.5 KB).

### Habitat Dex

The Pokédex's Habitat List (overlay 303, `src/ov303/pokedex_habitat.c` and `pokedex_habitat_graphic.c`, hooks under
`PAPERWHITE2`) shows the wild encounters' data: `src/paperwhite2/ov303/paperwhite2_habitat_dex.c`,
`include/paperwhite2/habitat_dex.h`, the lists from `encounters.py habitats` (`docs/paperwhite2/encounters.md`). As
redesigned on 2026-11-09 with the Area icons:

- **The grid** is 6 by 5 (`POKEDEX_HABITAT_COLUMNS` 6, all 30 of the original's icon slots, a page of
  `HABITAT_DEX_PAGE_SIZE` 30), inside the original's green box (screen 128: its frame in tiles 1 and 30, its inside
  x 14-241, from y 48 under its top border, the bar art's y 46-47, down to the touch bar at y 168), with the box's
  frame left as it is. The cells (`HABITAT_DEX_CELL_*` in `habitat_dex.h`) are boxes of 30 by 20 with the original
  cell's look, 37 px apart across from x 20 (x 20-234: 7 px between them, 6 and 7 inside the box's sides) and in rows
  24 px apart from y 48, each box 2 px down its row (y 50-69 ... 146-165: 4 px between the rows, 2 inside the box's
  top and bottom). `PaperWhite2_HabitatDex_LoadGrid` draws them on BG 2 in palette row 9 into characters of their own
  after the bar's (448 on), as many as differ (a box doesn't sit on whole tiles); a tile's edge falls in every gap, so
  each cell has its own 4 or 5 tiles across and 3 down for its state's palette (`PokedexHabitatGraphic_SetCellPalette`;
  the gaps' colour, index 2, is the same in rows 9-11). Each icon is centred across its box and 8 below its row's top
  as the original's; a touch takes the box and half the gaps beside it (x-3 to x+33). A party icon's pixels are in its
  rows 7-31 (every icon in `res/pokemon`, measured), so a 24 px pitch keeps the icons apart. The rows can't be further
  apart: 5 rows of whole tiles fill the box's 120 px. More than 30 turn the
  pages: L and R, the arrows, or the cursor past the first or last row; the touch tables end with `TOUCH_RECT_END`.
- **The filter bar** (y 0-47, the original's text box) is the user's art (`pokedex_habitat_bar`, `docs/paperwhite2/art.md`)
  on BG 2 after its 256 characters, in main BG row 13 (row 12 is the stamps' message box's), with the Area icons
  (`pokedex_area.py`'s member, main OBJ rows 2, 4, 14 and 15, which no OBJ of the screen uses, loaded in the VBlank
  and added to the fade's mask). Its **top row** shows the methods the area has, spread evenly over x 8-183, 8 px
  clear of the screen's left edge as the bottom row and of the stamp (the i-th of n centred at 8 + 176 (2i + 1) / 2n, a
  touch at x the ((x - 8) n / 176)-th): "List All" as the walking icon, always first;
  walking as the area's terrain (grass, cave floor, sand or puddles, `encounters.py`'s `habitat_terrain`, by most of
  its encounter areas with walking Pokémon); dark grass; surfing; fishing. The chosen method is in colour, the others
  their grey copies; a method the area hasn't isn't shown. **The special methods** have no icons of their own: since
  2026-12-21 walking lists its special version too (shaking grass, dust clouds, bridge shadows), and surfing and
  fishing theirs (rippling water), as the Area page's rows have them (`sMethodTypes`, bits of `ENCTYPE_*`), and "List
  All" lists every method, so the grid has exactly the Pokémon that completion counts (`encounters.py`'s
  `habitat_dex_check` fails the build where they differ, in any area or kind). A Pokémon met only by a special method
  under the chosen method and filters (Audino in most areas, a dust cloud's Drilbur, the bridges' birds) shakes its
  icon side to side every 87 frames, as the Area page's rows do for theirs (`PaperWhite2_HabitatDex_Main`, each frame
  from `PokedexHabitat_ProcMain`); a Pokémon met both ways is listed by its plain method and doesn't shake. Marvelous
  Bridge and the Driftveil Drawbridge, which have only bridge shadows, show walking as the bridge. Its **bottom row** has the season, time and weather filters at x 8, 48 and 88, y 28, each
  icon cycling "any" (the sheet's last slot) and its values as it's touched. Every filter starts on "any" whenever an
  area loads, as the screen opens and on each change of area (`PaperWhite2_HabitatDex_NewArea`): the list is the
  area's Pokémon under every condition (the DexNav is the one for the current conditions). The filters' icons are at
  y 22, and right of each a column of **page dots**, one for each state it cycles through in that order ("any" at the
  top: 5 for the season, 6 for the time and the weather), the current one red and the others grey (the font's
  palette row, colours 3 and 2), as the user drew them (2026-11-10): 3 by 1 px, 2 px apart, 33 px right of the icon's
  left (x 41, 81, 121), from y 24 down (six at y 24-34, five at 24-32). They are pixels of the text window (BG 0,
  `HabitatDex_DrawDots`), whose tile rows 2 to 4 the VBlank sends with the icons (`HabitatDex_LoadDots`). Then the page arrows (the season arrows' actors, at x 136 and 184, y 30) and
  the page between them, centred at x 160, y 22; the stamp at x 224, y 21. Left, Right and Select step through the
  methods.
- **An empty grid says why:** where the chosen method's list (only the Pokémon the player has seen) is empty, the
  grid's boxes are hidden under the gaps' colour (the grid's first character, `HabitatDex_SetGridShown`) and a note
  is centred in the box (y 100, white): "Undiscovered" where the method and filters have Pokémon but none seen (Route
  20's fishing), "None under these conditions" where the filters leave none (only walking in winter in the Moor of
  Icirrus and Icirrus City, 2026-11-10). A list with some Pokémon unseen shows only the seen ones and gives no hint
  of the others.
- **The grid's colours** follow the chosen method (`PaperWhite2_HabitatDex_GetGridColors`): the original's green for
  walking, blue for surfing and dark blue for fishing, as the tabs' did, and the hack's grey for all and a darker green
  for dark grass. Those two are `ARCID_POKEDEX_GRA`'s member 165 (`GRID_COLORS_FILE` in `pokedex_habitat_graphic.c`,
  member 50's layout: rows 0-2 all's, 3-5 dark grass's), which `pokedex_evo.py` adds and `habitat_grid.py` derives
  from member 49's green rows 9-11 at build time: colours 1-4 of each row (the cell's line, the gaps, the shade, the
  box) become the grey of their luma for all, and the green times 0.72 for dark grass, so each keeps the green's
  shades and the cursor's contrast (it fades between rows 9 and 10). The stamp shown is the chosen method's kind
  of habitat's (`PaperWhite2_HabitatDex_GetKind`); since 2026-12-21 the stamps count every Pokémon of the area, from
  the Habitat Dex's lists, not the original list's 30 (`PaperWhite2_HabitatDex_GetStates`, in main, hooked in
  `pokedex_common.c` for the stamps and the area list's marks and in `scrcmd_leaves.c` for `PokeDexCheckHabitatList`;
  encounters.md, Completion). The touch bar's tabs and their "new" marks are hidden.
- **A touched Pokémon** opens its page at once (through the Info button's animation), and the Info page opens on
  Area (`PaperWhite2_HabitatDex_TakeInfoArea`, in main beside the list it leaves, taken once by
  `paperwhite2_pokedex_info.c`); every other way in opens on Stats. A then A on the cursor does the same.
- **Memory:** the screen's heap (`HEAPID_POKEDEX_HABITAT`, 0x60000) had 166,096 bytes free (one block of 166,004) on
  Pinwheel Forest's list with the bar shown (2026-11-09). The actor unit holds 128 (94 before), for the bar's 8
  icons beside the map's places.

### DexNav

What can appear in the current area now, by method, with the encounter rules' shares and levels:
docs/paperwhite2/design/dexnav.md ("As built").
- **The item:** the Poké Radar, a key item that can be registered to Y.
- **The app:** `FIELD_APP_DEXNAV`, in overlay 303 beside the Habitat List.
- **The code:** `src/paperwhite2/ov303/paperwhite2_dexnav{,_data}.c` and `src/paperwhite2/ov012/paperwhite2_dexnav_event.c`.

### C-Gear

The redesign's research and plan: `docs/paperwhite2/design/cgear.md`. Done so far:

- **The berry page (2026-12-16):** while the interaction menu's berry list is open, any page lends the touch screen to
  a page of the berry's chart and text and gets it back as it was: "The C-Gear's berry page", below.
- **Pages (2026-11-30; whole-page art and the loading screen 2026-12-01; Pocket 2026-12-01; the user's art
  2026-12-01; Map, only its art, 2026-12-01):** the touch screen is a
  watch of pages, Home, DexNav, Party, Pocket and Map, each one picture of the whole screen drawn by the user with its own tab lit (the time, the
  date and the season, time of day and weather icons of the Area tab's sheet over it; five tabs from the left: Map,
  DexNav, Home (raised, in the middle), Party and Pocket). Tapping a tab saves the page in `CGearSettings`' unused bytes (`page`; the DexNav page's
  method in `dexnavMethod`), shows the loading screen over the next page's art and changes the touch screen to it
  without a wipe; the page comes back after battles, menus and saving, as the C-Gear did. The C-Gear's own startup (the
  power-on event) is always Home. Before the C-Gear is had the touch screen stays NoGear's. Design and limits:
  design/cgear.md, "The pages"; art: `res/paperwhite2/cgear/README.md`.
  - **How:** the C-Gear's mode (`FLD_SUBSCREEN_ID_DEFAULT`, `src/ov036/field_subscreen.c`) shows the saved page:
    Home is the C-Gear (overlay 79); DexNav and Map are `CGearPages` in overlay 82 (Pocket in overlay 84, Party in 85
    since 2026-12-05, below), the Union Room's touch screen's
    (a shell now, `src/ov082/union_subdisp.c`; the Union Room can't be reached), which loads at the C-Gear's address,
    so the pages cost the DS arena nothing up to that slot's size. `FieldSubscreen_GetCGear` is NULL on the other
    pages. A new overlay isn't possible (Memory, above).
  - **The art** (`include/paperwhite2/cgear_bars.h`, `src/paperwhite2/ov082/paperwhite2_cgear_bars.c`): one member of
    the C-Gear's archive (`tools/paperwhite2/cgear_pages.py`, version 6): each page's whole picture (`home_art.png`,
    `dexnav_art.png`, `party_art.png`, `pocket_art.png`: the user's since 2026-12-01; Party's slot frame a piece of
    its own, `party_slot.png`), `loading.png`, the grid, the DexNav's and Pocket's marks and the game's own colours
    (`map_art.png`, the Map tab's, is checked and listed but not packed until Map has a page), each
    up to its palettes (blocks of 16 in the PNG, each tile in one; the page arts 4, the loading screen 2) and its
    budget of different tiles (flips and the same pattern in another palette once), read one piece at a time
    (`CGearArt_Read`). Every palette's **13-15 are the theme's**: the bezel's colours 1, 2 and 8 as the skin and the
    gender show it (`CGearTheme_Read`; the pages from the C-Gear archive's palette 7 by gender and the settings' sixth
    panel, Home from its `skinColors`, also when its customize changes the colour, `CGearSw_LoadSkinColors`). The text
    is printed **into the art**, on canvases over its cells, in the art's colours **1 (letters) and 2 (shadow)**; what
    needs colours the art shouldn't give up is drawn over the art on the bezel's BG in palettes of its own (the HP
    bars and a prestige level in `game_colours.png`'s, the icons, the ball, the arrows and the star).
  - **One layout on every page** (`CGEAR_BG_*`, `CGEAR_ROW_*`, the characters' ranges in `cgear_bars.h`): the bezel's
    BG (sub BG0, priority 0, screen 0x7000) with the bezel (the C-Gear's first 40 characters, palette row 0) and on
    the pages the icons and game colours; the art's BG (BG2, screen 0x6800, priority 1, `CGEAR_ART_PRIORITY`) with
    the page's art (palette rows 4-7) and its text; BG1 (screen 0x7800) Home's picture (priority 2, under the art),
    the DexNav's cursor or Party's slot frames; BG3 (screen 0x6000) Home's rings and vignette, merged into one layer,
    or the grid.
  - **Home's rings and vignette, one layer (2026-12-01):** so that Home's art can be above the picture, which shows
    through every clear pixel of it, the rings (`11.nscr` on, `10.nscr` off, rows 1 and 2) and the vignette
    (`12.nscr`, row 3) are merged by the build into one layer on the vignette's BG (`cgear_pages_rings.py`: two
    pieces of the art member, `CGEAR_ART_RINGS_ON`/`OFF`; `CGearSw_LoadRings`): in each cell the ring's pixel where it
    has one, the vignette's elsewhere. Every cell of the rings has one panel's colours (checked by the tool), so each
    of the five panels has a palette row of its own, the vignette's colours with the panel's three in 1-3
    (`HOME_ROW_RINGS`, rows 8-12; the vignette's 2 and 3 move to its unused 4 and 8): each ring keeps its own colour
    in the edit mode (`CGearSw_LoadPanelColors`, `CGearSw_BlendPanel` and the notice glow write a panel's row,
    `HOME_PANEL_COLOUR`), and off they keep the off screen's grey. The merged characters (153 on, 161 off) follow the
    bezel's in the C-Gear's sheet's place (only the bezel's 40 of its 307 are loaded now). Priorities: the bezel 0,
    the art 1, the picture 2 (still the blend's first target, over BG3 and the OBJs), the rings 3; the markers and
    buttons (OBJ priority 1) stay above the picture and the art, the markers' touch effects (now OBJ priority 3)
    under the picture as before. No picture cells are cleared any more (`HOME_PICTURE_BLANK_TILE` and
    `CGearSw_ClearUnderArt` are gone): before, the picture's cells were cleared and the rings' cells moved under the
    art in every cell it touched, which showed as dark boxes round the raised tab and the status bar's lower edge.
    py-desmume, with the user's art, compared with the build before: outside the art's cells 0 pixels differ with no
    picture and each of pictures 1-6, through every step of recolouring each ring and the bezel in the edit mode and
    with the event darkening; the art's opaque pixels are the same with every picture; in the art's cells the art's
    clear pixels now show the picture (or the vignette, which the old layout hid there). Overlay 79 0x4200 (0x4220
    before), the arena unchanged; `HEAPID_FIELD_MENU` on Home unchanged (18,160 bytes free), its peak while loading
    lower (the merged piece, 6.6 KB, read in place of the sheet's 10 KB).
  - **The five tabs (2026-12-01):** the user's tab bar (`home_art.png`, y 168-191) has Map, DexNav, Home (raised from
    y 167, with the C-Gear logo), Party and a fifth (probably Settings later). Their touch areas (`sTabRects` in
    `paperwhite2_cgear_bars.c`, shared by Home's copy) follow the art's separators, the index-4 lines at x 59, 90,
    165 and 196: Map x 24-58, DexNav 59-90, Home 91-164 (y 167-191), Party 165-196, the fifth 197-231 (y 168-191; the
    outer ones from the slanted outer edges at the bar's middle). `CGearBars_GetTouchedPage` gives the tab's page
    (`sTabPages`): Map's is the Map page (below; until then -1, which did nothing), the fifth is Pocket (below). py-desmume: Map and the fifth
    (before Pocket) changed nothing on Home, DexNav or Party; DexNav, Home and Party change pages from each. The DexNav and Party placeholders' tab
    bars have the five tabs at the same separators (`cgear_templates.py placeholders` leaves `home_art.png`, the
    user's, alone now).
  - **Changing pages** (`CGearSwap`, `FieldSubscreen_ChangeCGearPage`): the page left reads the loading screen and the
    next page's art and, in one VBlank (a task), sends their characters (the loading screen's to 680-767, the art's
    where the next page keeps it) and colours (rows 14-15, 4-7), puts the bezel and the loading screen on the bezel's
    BG and the next page's art on the art's BG, with the loading screen's cells in the bezel's own cells there instead
    (under the bezel, so that it shows through the bezel's clear pixels: before, the next art's bars and the backdrop
    showed through them, 72 cells at the screen's corners and edges, read from VRAM in py-desmume), and leaves only
    those two BGs on (no grid, cursor, picture,
    rings or OBJs). **The status bar's contents stay** (2026-12-01): the same VBlank shows the time and the date
    drawn into the next page's art and the season, time of day and weather icons on the bezel's BG (as the DexNav
    draws them, BG rows 8-11), drawn with the page left's bars (`CGearSwap_Create` takes them) on canvases whose
    characters the VBlank sends: the change's characters, the last of the 768 (`CGEAR_SWAP_FIRST_CHAR`: the icons'
    620-661, the clock's 662-685, the loading screen's 686-767, 82 of them since the review of 2026-12-01: 676-711,
    712-735 and 736-767 with 32 before, 620-655, 656-679 and 680-767 with 88), which no page writes while it loads: at
    their budgets the pages end at Party 571, DexNav 617, Pocket 616 and Home 511. The pages keep
    their own clock (and the DexNav its status icons) in those same characters, drawing the same pictures there as
    they load; Home's clock stays at 488 and its picture (from 512) loads when it shows. Party sends its slot frames'
    colours (rows 8-11) when it shows. So the status bar never blanks between pages (swap.py, all six directions: the
    status bar's pixels are the same on every frame of each change); the tab bar shows the next page's, its tab lit,
    where `loading.png` is clear. The status icons moved to x 112 and 144 (from 113 and 146) so that each has whole
    cells: as BG tiles the second's last column shared the third's cell and showed in its palette row (two pixels,
    read from the screen on DexNav and the loading screen). Since the review of 2026-12-01 the first and third are a
    pixel further out, x 79 and 145 (the user's spacing): no cell has two icons still (the first's left column and the
    third's right one have cells 9 and 22 to themselves), and their canvas is 14 cells (x 72-183, 42 characters, 6
    more, from the loading screen's budget, 88 to 82). In its next update it asks the field's touch screen to change pages without the sub screen's wipe
    (the state swan had no use for, `FLD_SUBSCREEN_STATE_UNUSED`): the page left ends and the next starts in one frame,
    as before, but `FieldSubscreen_IsCGearPageChange` tells both to leave those BGs, their registers and the loading
    screen's characters and colours alone. The next page loads around them: its own characters and screens where
    nothing shown reads them, its art's identical characters, its BGs' screens into their buffers, and **shows in one
    VBlank** once it is ready (`CGearPages_Show`, `CGearSw_Show`: the art's colours, the BGs and OBJs, the queued
    screens, Home's palette fade and picture). Party prints its slots over its first updates behind the loading
    screen, one a frame, holding its screens until the last (`CGearScreens_Hold`), so the top screen pauses less. The
    bezel never leaves the screen, and no frame shows a half-loaded layer (design/cgear.md, "Changing pages"). A
    change the field forces meanwhile (the menu, an event's screen) wipes as before. The VBlank tasks set the whole
    plane mask (`GFL_BGSysSetEnabledBGsB`): the system's copy of it can be out of date (the field clears it without
    the register), and toggling planes from it turned every BG off on the first try. A DMA can't read the stack
    (DTCM): colours sent with `GFL_BGSysUploadStdPalette` must be in main RAM (the grid's and the marks' are sent from
    their pieces; from a stack array they arrived as zeros).
  - **Changing pages' heap (2026-12-04, fix):** the swap is made while the page left is whole, so it sets the change's
    lowest point in `HEAPID_FIELD_MENU`. It kept the loading screen's and the next art's whole pieces until the
    VBlank: from Home to Map 3,168 bytes were left free, the largest block 2,596, and the bezel's screen read had 956
    bytes to spare (Map's art is 10 KB; Home held a unit of 84 actors, 19 KB, for the 39 it makes). Now
    `CGearSwap_Create` reads each piece whole at the heap's tail, one at a time, takes its colours and map, frees it,
    and keeps only the two pieces' tiles, read back at the end (`CGearArt_ReadEnd`, a piece's last bytes), and Home's
    unit is `ACTOR_COUNT + TOUCH_EFFECT_COUNT + CGEAR_STATUS_ICON_COUNT` (39; `c_gear_sw.c`, 10 KB less). In all 20
    directions, with and without a background picture, the least free is 9,432 (DexNav to Map; 9,572 to DexNav, its
    own load) and every allocation leaves at least 8,092 bytes in its largest block; the loading frame is pixel for
    pixel the same and the bezel never changes (py-desmume; the table and the proof in design/cgear.md, "The page
    changes' heap"). The tiles' second read costs about half a frame in the touch's frame. Overlays 79, 82, 84 and 85
    +0x40 each; overlay 79 is the slot's top, so the arena 0x3ac0 → 0x3a80.
  - **The X focus (2026-12-06, first pass; design/cgear.md, "The X focus"):** on the C-Gear's pages X focuses the
    touch screen instead of opening the field menu (`PaperWhite2_EventCGearFocus_Create` in
    `src/paperwhite2/ov012/paperwhite2_cgear_focus.c`, started where the field menu's event would be, so X is refused
    where the menu's is; NoGear, the Entralink and every other touch screen still open the field menu). The field
    pauses, the top screen darkens and shows the arrow bar as for the field menu (`FieldSubscreen_LoadBackdrop`), and
    the field's touch screen keeps the focus (`FieldSubscreen_SetCGearFocus`: none, on, or ending, which keeps the
    page lit until the event has ended), which the pages read. X ends it from anywhere, B at a page's top level,
    START goes to Home (on Home it saves where Save shows), L and R change tabs, touches work. An event a touch or A
    starts ends the focus and runs; an app closed as the field menu's apps return to the menu (B out of the bag, No at
    the save) focuses again. On Home the D-pad moves a highlight between the five markers and the six side buttons
    (the nearest within 45 degrees, the markers where they are; the side buttons up and down their column and toward
    the rings to the nearest marker), A presses it as a touch, a touch moves it, B leaves the edit mode or ends the
    focus; a highlighted marker shows its edit-mode rings and a side button pulses between its normal and pressed
    palettes; the edit mode keeps it on the edit button. The restrictions are the field menu's own
    (`FieldMenu_HasItem` on `FieldMenu_GetMenuType`'s kind of menu, for the Pokédex, party, bag, trainer card,
    options and save in `PaperWhite2_CGearEvent_CanOpen`), and where the menu has no Save Home hides the save button.
    DexNav, Party, Pocket and Map took only B and START in this pass (their highlights: pass 2, below). Overlay 12 +0x240, 36 +0xa0, 79 +0x3c0; the arena 0x3de0 → 0x3740
    (0x3700 with the battery's rework); no heap. Proof (py-desmume, booted fresh, a copy of the save; `focus_*.png`):
    every control reached by the D-pad, the pulse, B and X X back to the field (the player moves after), the edit
    mode and a moved marker found, START to the save and No back focused, A on the bag and the trainer card and B back
    focused, L/R through every page focused and START to Home, a touch of the pictures button, Save hidden and START
    doing nothing while the season syncs (`forceSeasonSync` set in RAM), and with the C-Gear off (NoGear) X opening the
    field menu.
  - **The X focus, pass 2 (2026-12-06; design/cgear.md, "The X focus, pass 2"):** the other pages. The pages' host
    tells each page whether it is focused this update (`CGearPageContext`'s `focused`: taking touches, no request
    pending) and leaves B, START, L and R to a page that took this update's keys (`keysTaken`); B at a page's top level
    ends the focus; a page's highlight goes when the focus ends (X with a menu open closes it).
    - **Home:** a highlighted side button moves to OBJ row 14 (free: Home's palette fade has 0-13), which each VBlank
      fills from its pressed colours towards its normal ones and back (64 VBlanks, the square of a triangle, so dark
      from the first frame and most of the cycle; `CGearSw_ShowFocusFade`). The **follower switch** pressed while focused
      switches under the focus (since pass 2b, below): the top screen stays dark, the player can't move and the button
      keeps the highlight.
    - **Map:** the Fly button, where it shows (out of the fly mode), takes the highlight, its pressed row fading as
      Home's side buttons (`CGearMap_UpdateHighlight`); A opens the Town Map to fly as the party's Fly does
      (`CGEAR_MAP_FLY_TOWN_MAP`); a touch still enters the C-Gear's fly mode. Without the button nothing is highlighted.
    - **DexNav:** focused, a Pokémon is always chosen (the first of the page shown, also after the method or the page
      changes); the D-pad moves it, past the left or right edge to the page before or after (the same row's far end);
      SELECT the next method of the bar (wrapping), Y the star, A a seen Pokémon's Pokédex page (as its name's touch;
      a touch of the chosen cell does nothing), refused for one not seen. Down to a shorter last row goes to its
      nearest cell (pass 2b).
    - **Party:** focusing hovers the first Pokémon (the selected look without the menu, `CGearParty_Hover`); the D-pad
      through the staggered columns; A opens its menu, the first button highlighted in the pressed look, up/down move
      it, A presses; B: a submenu back to the menu on its button, the menu to hovering, then the end; with the menu
      open L/R open the next or last Pokémon's (in the party's order, the column following), START waits; SWITCH and
      sharing HP: the cursor on another Pokémon, A chooses, B cancels. The pressed or highlighted button is on two
      canvases used in turn, and the labels' characters go round their range, so a menu shown in place of another no
      longer shows mixed labels for two frames (by touch too, before).
    - **Pocket:** focusing highlights the item last highlighted, kept in the save (`CGearSettings`' `pocketItem`) and
      shown on its page, else the first, or with none the Items pocket; the D-pad through a row (past its ends to the
      page before or after), across rows to the nearest, down from the last row to the nearest pocket, along the bar,
      up back; A uses the item or opens the pocket. An item's hexagon fades to `pocket_marks.png`'s hover look and
      back (its own BG row after the bar's highlight; since 2026-12-07, "Pocket's looks" below, before it pulsed
      towards the theme's highlight); a pocket's icon shows in a copy of the bar's palette with its dark grey and its
      bands the art's white (1), the medium grey round it (and the Free Space icon's lines) the art's light grey (7),
      and the bar's grey kept (pass 2b; white since 2026-12-07), in its own cells (`sPocketIconCells`; `cgear_pages.py`
      checks the art: pocket_art.png at most 2 palettes, each icon only in its cells, which hold only icon and bar
      colours). A touched pocket (focused or not) flashes in that look for 6 updates before its bag opens.
    - **Cost:** overlay 79 +0x140 (the slot's top: the arena 0x3700 → 0x35c0), 82 0x3f80 → 0x4320, 84 0x3560 → 0x3b80,
      85 0x3c60 → 0x3fe0 (all under 79's end, 85 by 0x260); `HEAPID_FIELD_MENU` least 9,432 free and 8,076 the largest
      block (the page changes, as before), Party with a menu focused 15,816, DexNav 18,228, Pocket 23,080.
    - **Proof (py-desmume, booted fresh, a copy of the save, e24/):** Home's side button row frame by frame (pressed in
      the first frame its OAM shows row 14, the move to another button in one frame), the follower switched focused
      with left held (the player still, focused again after), an unfocused touch still switching; the Map with Fly
      (HM02 and the move put in RAM, Fly's badge flag forced): A to "Fly to where?", B back focused, B to the end;
      DexNav's moves, SELECT, Y, A refused and A to the Pokédex; Party's hover, menu, FIELD MOVES and B, R and L, B,
      SWITCH and its cancel, a switch made, X with the menu open, frame by frame the highlight's move, a submenu and B;
      Pocket's moves and page flip, the bar, the empty Free Space, the tap's flash frame by frame, the item kept
      through a save and a reload; START from DexNav to Home; DexNav's paging (no area of the save has more than 18
      Pokémon in a method, so the shown list was made 25 long in RAM): right past the row's end to the next page's
      first, left back to the last page's row end, and on. Screenshots `focus2_*.png`.
  - **Pocket's looks (2026-12-07; design/cgear.md, "Pocket's looks"; the user's `pocket_marks.png` of the day):**
    the sheet is 120 by 96: the pieces (normal look), then the two hexagons' **hover look** (y 32-63, dark blue fill in
    the theme's colours) and **tap look** (y 64-95, white), each the same shape recoloured. The build packs only the
    normal tiles and each look as an index map (`CGearPocketMarkLooks`, `CGEAR_ART_POCKET_MARK_LOOKS`, the member's
    last piece, version 18), as Party's slot looks; the lit hexagon (one at most: pressed, else highlighted) takes the
    row after the bar's highlight, whose colours `CGearPocket_VBlank` writes each VBlank from the marks' row (so the
    theme's slots follow the bezel): the tap look, or the normal look mixed towards the hover look by Party's sine
    (`HEX_PULSE_ANGLE_STEP` 0x400, 64 VBlanks a cycle, from the normal look). **A touch** on an item lights it in the
    tap look from the first frame the game sees the touch and holds it while pressed (focused, the highlight moves to
    it); **on release** the item is used, as the touch did before on its press; a press the page stops following (not
    active) is dropped. **A** on a highlighted item shows the tap look for 6 updates (`ITEM_PRESS_UPDATES`, as the
    pockets' flash), then uses it. **The meeting cells** of a row 4 pixels off the grid hold two hexagons' halves: the
    build packs them three times (as drawn, the first's half in spare indices, the second's half in them;
    `MARK_JOIN_SECOND_LIT`, `MARK_JOIN_FIRST_LIT`), the lit hexagon's own meeting cells take the version with the
    neighbour's half in the spare indices, and the lit row gives those the normal colours (`spare`), so the lit
    hexagon changes whole, tips too (before, its shared columns stayed unlit) and its neighbours not at all. A pixel
    whose index a look colours differently from that index's other pixels gets an index of its own (`alias`, its
    normal colour copied from the index drawn at runtime): the user's wide hexagon's top-right pixel (55, 1) is 13
    where its other corners are 2 and both looks colour it as the 2s, so it is index 7; 2, 13 and 15 have the spare
    indices 8-10. The sheet's extra columns (x 120-159, the old bag button) were cut by the import; the arrows are
    unchanged, and the normal row's only change is the short hexagon's right edge (3 stray pixel pairs at y 17, 19,
    21 fixed in the user's art). Tiles 13 of 88 (14 before). `cgear_import.py` takes 120 or 160 by 96;
    `cgear_templates.py` writes `pocket_marks_layout.png` (and a placeholder with looks).
    - **Cost:** overlay 84 0x3b80 → 0x3e60 (ends 0x02226740, under overlay 85's 0x02226d60 and 79's 0x02226a40); the
      arena 0x2e60 unchanged; the page's heap 64 bytes more (the looks) and the marks' piece about 1 KB more while
      the page shows.
    - **Proof (py-desmume, booted fresh, a copy of the save, 25 items put in the Free Space in RAM: three pages, rows
      on and 4 pixels off the grid, every kind of meeting):** the BG1 cells in the lit row and the lit row's colours
      read every frame: a touch on a wide item between a wide and a short one in an off-grid row and on a short one,
      the tap look in the first frame after the touch, only that item's cells (32 and 20, the meeting cells included),
      held until release, off when the item is used; focused, the highlight's hexagon normal → hover → normal every
      64 frames, the hover look exact at its peak; 16 D-pad moves and 9 more through the pages (wide and short, on and
      off the grid, the bar, the page before and after): in every frame the lit cells were exactly one item's or none,
      never the tap look, and the spare indices always the normal colours; A on an item, the tap look for 10 frames
      (6 updates) then its use; a touch while focused moves the highlight to the touched item (the Bicycle: rides,
      the page back normal as the event ends the focus). Screenshots `pocket7_*.png`.
  - **The X focus, pass 2b (2026-12-06; design/cgear.md, "The X focus, pass 2b"):** three fixes. **Pocket:** a
    highlighted or tapped pocket's icon changes only the icon's colours (then 5 → the theme's darkest 15, 9 → its
    brightest 13, 6 → its middle 14; since 2026-12-07 5 and 6 → the art's white 1, 9 → its light grey 7, the user's
    choice: the theme's colours didn't work there); the bar's light grey 8 is kept, so the cells no longer show as a box. **DexNav:** Down from
    a cell with none below goes to the shorter last row's nearest cell (its last). **Follower:** the follower's update
    lets a switch through under the C-Gear's focus event (`IsCGearFocused` in `paperwhite2_following_field.c`, the only
    exception to "no switch while an event pauses the follower"; `FollowingScene_SetSwitching` keeps the scene from
    taking the old actor's delete as the event's, and the new follower is built and paused under the focus), so Home's
    follower button switches without ending the focus: the top screen stays dark, the player can't move or start events,
    the highlight stays on the button. The 2.3 s unfocus path (`FOLLOWER_SWITCH_*`, the grid's hold) is removed.
    Overlay 36 +0xa0, 79 −0xe0 (the arena 0x35c0 → 0x3600). Proof (py-desmume, booted fresh, a copy of the save):
    `focus2b_*.png`.
  - **The bars' code** (`paperwhite2_cgear_bars.c`): the art, canvases of BG tiles drawn in RAM (text and icons at any
    pixel, over the art's cells or clear), the clock, the date, the status icons and the tabs' touch areas. Home's copy
    is the same file compiled into overlay 79 (`src/paperwhite2/ov079/paperwhite2_cgear_home_bars.c`) under the names
    `CGEAR_BARS_HOME` gives it: two overlays at one address never load together, and a file that includes the bars'
    header must name them the same way, or the link resolves a call to the other overlay's copy (found as a jump into
    the wrong overlay on the first try). The text is the game's small font (`ARCID_FONT` 1, lines 10 pixels apart),
    which the bars make with `GFL_FontCreateWithMaps` (`src/system/gf_font.c`, the hack's): fonts 0 to 2 have the same
    18 KB character maps, so it reads its glyphs from the file and shares the field's font's maps
    (`MsgBGPrinter_GetFont`), 1.5 KB in all; a font with its own maps takes 21 KB of `HEAPID_FIELD_MENU`, and Home has
    17 KB. Its letters sit 2 pixels higher in their line than the large font's, so every place it is printed is 2 lower
    than the text's box (`CGEAR_FONT_DROP`, the rule for each layout's y). The Pokémon and type icons' cells put their
    OBJ 11 pixels left of the actor (`CGEAR_ICON_OBJ_LEFT`, as the sub OAM shows), which had Home's status icons and
    every page's Pokémon icons 5 pixels right. The status icons (x 79, 112, 145) are sprites on Home, Party and Map
    (OBJ rows 10-13 and 8-11), BG tiles on the bezel's BG on DexNav (whose OBJ rows its icons take).
  - **Home** (`src/ov079/c_gear_sw.c`): the picture and rings as before, with Home's art (above); the status icons as
    sprites in OBJ rows 10-13; no clock, date, battery or title strip (their actors are kept off the screen and no longer
    updated, `CGearSw_UpdateClock` empty in hack builds since 2026-12-06; their touch areas skipped, the clock's two the status bar's time and date in the edit mode since 2026-12-02); the
    help and edit buttons up the right side of the circle (240, 96), (236, 70), the options under them (236, 121),
    and up the left the trainer card (19, 70), the follower (15, 96) and the save button (19, 121) (the save and
    options swapped places on 2026-12-02, below; the left ones since the review of 2026-12-01). Marker places under the bars or at those
    buttons can't be taken (`CGearSw_IsPlaceCovered`), and a marker
    saved at one moves to a free place; the yellow marker's first place is the middle. Home's palettes go through its
    palette fade, which the VBlank that shows it sends whole (the art's rows 4-7 and the merged rings' 8-12 with the
    C-Gear's, `startColours`); an event darkens the art with the rings (rows 1-12).
  - **Party** (`paperwhite2_cgear_party.c`): six slots (each with a Pokémon framed by `party_slot.png`, below), each the Pokémon's icon (its own
    colours, both frames, animated, its art centred), nickname, level, HP bar and HP after the mockup in the small font;
    the nickname and the line (level, HP) printed into the art, the HP bar and a prestige level on the bezel's BG in
    the game's colours; a slot whose Pokémon changed hides its icon and loads the new one in the next update; touching
    one opened its summary until 2026-12-05 (`FIELD_APP_POKESTATUS` with `CGEAR_SUMMARY_SLOT_PARAM` plus the slot,
    `FieldAppCall_CreatePStatusParam`); now it selects the Pokémon and opens its menu ("Party's menu", below; since 2026-12-07 on release, and a drag switches two Pokémon: "Party, round 4"). The slots check the party every 30 frames (poison while walking; a change of form alone loads the icon too, and a party that grew or shrank while the page was up starts the page again as a change to itself, 2026-12-21); since 2026-12-07 each slot keeps its level by Exp., prestige value, species and form and decrypts once, so a check reads nothing from the ROM unless a level can have changed (it read 12 growth files, a 3.5-VBlank field frame: following-pokemon.md, "Performance"). Since 2026-12-08 (following-pokemon.md, "Performance: the C-Gear Party page's menu and reorder") the page loads its font's ' ' to 'Z' with it (`GFL_FontPreloadGlyphs`), keeps the menu's piece, texts and the Pokémon's menu's labels from the first updates after it shows (`CGearParty_LoadMenu`, `_GetLabel`) and its slots' text formats, a swap's levels and icons go with the Pokémon (`CGearParty_SwapIcons`), and a slot redrawn on the screen sends its tiles in the VBlank that sends its cells: the menu's opening 1,076 -> 398 lines, a reorder's 792 + 698 -> 380 + 118, the same looks (the torn frames of a swap gone). The real party
    screen's and the bag's Medicine buttons are left out: the party screen is the blue marker on Home already (the bag
    can now open on a pocket or an item, Pocket below, if the button is wanted). The level is the party list's (`PaperWhite2_GetShownLevel`): a
    prestige level in the plates' gold and black (`game_colours.png`'s 5 and 6, `CGEAR_GAME_PRESTIGE_LETTER` and
    `_SHADOW`, archive 75's palette 0's 13 and 7; printed since 2026-12-02 in a copy of them in the status badges' row,
    below). A status condition shows the party list's badge in the level's place (2026-12-02, below).
  - **Party's menu (2026-12-05, the user's design, reworked the same night; `src/paperwhite2/ov085/paperwhite2_cgear_party.c`):**
    touching a Pokémon **selects** it (its frame's cells in the next BG row after the frame's,
    `CGearParty_SetSlotSelected`, which **flashes to the bright look and pulses** between two, the user's
    `party_slot.png` looks: "The selected frame", below; its icon 2 right and 3 down and **bouncing** 6 up every 10
    VBlanks, as
    `plist_plate.c`'s selected plate, not with a status condition or fainted: the party list counts its 10 frames at 60
    a second, the field's touch screen updates at 30, so the bounce counts VBlanks) and **fades every other slot**
    (below). `party_menu.png`'s buttons (README) go in **one column over the other column's slots**, edge to edge with no
    panel: x 136-199 for a Pokémon on the left, 56-119 for one on the right (since 2026-12-06 a cell nearer the
    selected Pokémon's side; 144-207 and 48-111 before), centred down on the slots (`MENU_MIDDLE_ROW` 12 less a cell a button; the
    tallest, 8, y 32-159). In the party screen's order (`plist_menu.c` with the hack's FIELD MOVES): **SUMMARY,
    POKéDEX** (when the species is in the Pokédex), **FIELD MOVES** (when it has one: `CGearParty_HasFieldMoves`, as
    `PaperWhite2_PokeList_HasFieldMoves`), **SWITCH, ITEM** (MAIL when it holds mail); an egg's SUMMARY and SWITCH.
    FIELD MOVES swaps the column for the field moves and **CANCEL** (`MENU_BACK`, back to the Pokémon's menu, as the
    party screen's own FIELD MOVES menu ends): the known moves usable outside battle (`sFieldMoves`, `plist_sys.c`'s
    `sHMMoves`, by their kind), then the HMs' moves the Pokémon can use by learning them with the HM in the bag
    (`PaperWhite2_FieldMoves_CanUseHM`), 7 at most, those usable here first when they don't fit (as
    `PaperWhite2_PokeList_AddLearnableHMs`). ITEM swaps it for GIVE, TAKE, CANCEL (mail: READ, CANCEL). There is no
    CANCEL in the Pokémon's own menu: touching the selected Pokémon again, or anything that isn't a button or a
    Pokémon, ends the selection; touching another Pokémon beside the buttons selects it (the column moves to the other
    side when it is in the other column); B goes back from a submenu, else ends it. Each label is the party screen's
    word (`TEXT_BANK_BTL_MAIN_11`) or the move's name, in the small font centred on the button, on a canvas of the cells
    its letters cover (`CGearParty_DrawButton`), **white** with the page text's shadow (since 2026-12-06: printed in the
    button palette's 1 and 3, `MENU_LABEL_LETTER` and `_SHADOW`, which the page fills with the art's text colours; they
    printed in 1 and 2 before, which the user's sheet has as a dark grey and the button's grey edge, so the labels
    showed grey; the build refuses a `party_menu.png` drawn with 1 or 3); a pressed button's label is a canvas of its own characters (sent at
    once, its cells with the screen, so the button changes in one VBlank) in the pressed button's row. The buttons are
    on the bezel's BG, BG rows 10 (the button) and 11 (pressed, `party_menu.png`'s second palette), after the frame's
    two. The labels' characters come after the page's, up to the change's clock, then the loading screen's. A pressed
    button shows its pressed art for 8 updates, then acts. The tabs and L/R wait while a Pokémon is selected
    (`CGearParty_IsBusy`); an event ends the selection.
    - **The fade:** the other slots' text and level (the art's BG), HP bars and badges or prestige levels (the bezel's)
      and frames (BG1) go to faded copies of their rows (`CGEAR_PAGE_ROW_PARTY_FADED_*`: the frames' in row 2, the
      DexNav marks', the text's in 13, the HP bars' and the badges' in 14 and 15, the loading screen's, which the
      next change sends again before it shows), each colour half its red, green and blue (`FADE_SIXTEENTHS`), made
      from palette RAM in the first VBlank after the page shows; their icons' OBJ rows are written over with faded
      colours and back in the VBlank (`CGearParty_VBlank`, from the host's VBlank task, `CGearPages_Show`) that sends
      the cells' screens, and their item marks take OBJ row 7, a faded copy of 6. No colour-effect register is used
      (the frames' blend stays). py-desmume, frame by frame (`flick.py`): in every selection, change of selection,
      close and SWITCH, each slot's icon, name and frame change in the same frame.
    - **The selected frame (2026-12-06, the user's four hexagons):** as the party screen's selected plate
      (`plist_sys.c`'s `PokeList_UpdateGlow`): on each selection a flash to the bright look, 6 VBlanks up and 6 back
      (the plate's `flashTimer` 12, its levels 1-6-0), over a pulse between the two pulse states for as long as it is
      selected, a sine of 64 VBlanks a cycle from the first (the plate's glow: 0x400 an angle a frame, held at 0xc000),
      each colour mixed channel by channel (in-between colours between the looks). `party_slot.png` is four frames, the
      slot and its looks (bright flash, first and second pulse state), each the slot's shape recoloured, so the tiles
      are the slot's and a look is the index each of the slot's 16 colours takes (`CGearPartySlotLooks`, the member's
      last piece, `CGEAR_ART_PARTY_SLOT_LOOKS`; `cgear_pages.py`'s `party_slot_looks()` checks the shape and the one
      colour an index). `CGearParty_VBlank` writes the selected row (BG row 9) from the slot's row in palette RAM every
      VBlank while one is selected (`CGearParty_ShowSelectedLook`), so the theme's slots follow the bezel in every look.
      The import cuts the four from the user's `C-Gear-Party.png` (the slot at x 24-127, y 32-71, the flash below it,
      the pulses right of the two, wherever between the bars) and clears them from the art.
    - **The stagger (2026-12-06):** the right column's slots are 8 pixels lower than the left's, whole (frame, icon,
      text, HP bar, badge, item mark, touch area), as the party screen's plates (`plist_plate.c`'s `sPlatePos`: a tile
      lower), the block centred between the bars as before (`SLOT_TOP` 33, `SLOT_STAGGER` 8: the hexagons y 34-159, 8
      rows clear above and 9 below). A whole cell keeps both columns the same pixel under the grid, so the frames' one
      BG scroll (1 pixel) serves both and the slot's tiles need no shifted copies; the user's art is unchanged.
    - **SWITCH**: the buttons go, every slot shows unfaded, and the selected slot shows the drag's white look steadily
      (the flash look at its peak; it flashed on and off, 8 updates each way, until 2026-12-07, "Final touches 2")
      until the second Pokémon is touched: they swap places (`PokeParty_SwapPkms`, `SEQ_SE_SYS_03`, as the party screen's
      switch), held items with them, and the slots show it in the next update, with no selection; the same Pokémon, a
      touch elsewhere or B ends it. A new lead switches the follower with its recall and send-out (since 2026-12-07,
      "Party, round 5"; before, the old one went at once and the new one came out on the player's next step); swaps
      made while that switch runs are one more switch at its end ("Party, round 6").
    - **SUMMARY** and **POKéDEX**: the summary on the slot and the species' Pokédex page (`FIELD_APP_POKEDEX_INFO`),
      as before.
    - **ITEM** (`MENU_ITEM`): GIVE, TAKE, CANCEL (back to the Pokémon's menu); for mail READ, CANCEL. **GIVE** opens
      the bag in the party's Give mode (`FIELD_APP_BAG` with `PAPERWHITE2_BAG_GIVE_PARAM` plus the slot:
      `FieldAppCall_CreateBagParam` makes bag mode 2 with the slot and sets `pocketItemUse`); the item chosen goes to
      the party screen as from its own Give (mode 10: "was given the ... to hold", the question when it holds one, the
      Griseous Orb's and plates' forms), which ends after its message (`PokeListParam`'s new `cgearGive`:
      `PokeList_MessageDoneSelect` and the question's No end the screen) and the chain goes back to the field; B in the
      bag goes back too (`FieldAppCall_GetBagResult`). **TAKE** happens in the field: the item into the bag
      ("Received the ... from ...", or "isn't holding anything", or "The Bag is full." for 999 or no room); Arceus,
      Genesect and Giratina go back to their first form (the party screen's plate, drive and Griseous Orb rules; the
      Giratina demo isn't shown). **READ** opens the mail's view as the party screen's (`FIELD_APP_MAIL` with
      `PAPERWHITE2_MAIL_READ_PARAM`: `MailTool_CreatePokemonViewParam`, back to the field). Mail's TAKE and the item's
      MOVE aren't offered (the party screen has them).
    - **A field move** runs as from the party screen (`CGearParty_CreateEvent`, in the field's event check):
      `CheckAllowHMEvent` with the field's action possibilities, then `CreateHMEvent` (Cut, Surf, Strength,
      Waterfall, Dive, Flash, Teleport, Dig, Sweet Scent, Chatter) or, for **Fly**, the Town Map in its fly mode with
      this Pokémon (`PAPERWHITE2_TOWNMAP_FLY_PARAM`: `FieldAppCall_FlyFromTownMap` takes its slot instead of the first
      that can fly); a failure shows the party screen's message (can't use here, a new Badge, with someone, already
      surfing). **Milk Drink and Soft-Boiled** check the zone and that the user has more than a fifth of its HP, then
      the slot flashes until the Pokémon to share with is touched: a fifth of the user's most HP, no more than the
      target lacks, not on itself, a fainted Pokémon or one at full HP ("This can't be used on that Pokémon."), with
      `SEQ_SE_RECOVERY` and "...'s HP was restored by N point(s).".
    - **Messages:** in the field's window, global scripts 10148 (`SCRID_CGEAR_PARTY_MESSAGE`: one of
      `Global10130_Text_CGearParty*`, the party screen's words, with a slot's nickname, an item and a number) and 10149
      (`SCRID_CGEAR_PARTY_WITH_SOMEONE`, with the move).
    - **Held items:** each slot shows the party list's held item mark (`app_menu_common`'s item icon: a capsule, an
      envelope for mail; OBJ row 6), 8 pixels right of and below the icon's sprite as the plates put it, in front of
      the icon, hidden with it while it reloads.
    - **The button art:** the party screen has no small button: its menu's are the menus' common 104 by 24 hexagon
      (`app_menu_common`'s `032.png`, 3 by 3 tiles stretched across, `031.pal`'s row 1, chosen row 0).
      `templates/party_menu_button_large.png` (also in `c-gear-templates/`) is it at its size, normal over chosen; the
      user drew the small one from it (2026-12-05, `party_menu_layout.png` in `c-gear-templates/`, 64 by 32 with the
      pressed button in the second palette, 4 tiles). The widest label, Sweet Scent, is 52 pixels; the button's fill
      is 54 at its narrowest rows.
    - **Where it lives:** Party with its menu didn't fit in overlay 82 beside the DexNav or in 85 beside Map, so
      **Party is overlay 85** (its own copies of the host and bars, `paperwhite2_cgear_party_pages.c` and `_bars.c`,
      the names `CGEAR_PAGES_PARTY` gives them) and **Map moved to overlay 82** with the DexNav
      (`src/paperwhite2/ov082/paperwhite2_cgear_map.c`; the host's actor unit is 73 only on Map, 40 on the others).
      `sCGearPagesCode` is by page from DexNav: 82, 85, 84, 82. Overlays 82 0x3e80 (DexNav and Map), 84 0x3420, 85
      0x39c0 (Party, 0x3640 before the rework), under overlay 79's 0x4400 (the slot's top); overlay 12 +0x80 (the bag's,
      mail's and Town Map's params), so the arena 0x3a80 → 0x3a00; overlay 165 +0x20 (`cgearGive`), outside the chain.
    - **Heap (py-desmume, the e16 method; e21/menuheap.py and measure.py):** Party at rest 21,388 bytes free, with a
      menu open 16,124 at its least (the field moves' 8 buttons and back; the item menu, a switch's choosing and a
      change of selection more); in the 16 page changes to and from Party the least is 9,572 (Party to DexNav,
      DexNav's own load), to Party at least 15,576. The page change after the menu faded the slots shows the same
      loading screen as one without, frame by frame (`swapcheck.py`). design/cgear.md, "Party's menu".
    - **Proof (py-desmume, booted fresh, a copy of the save):** a left (Oinkums, Keldeo) and a right (Klink, Swinub,
      Flaaffy) Pokémon selected, the column on the other side and the rest faded; Keldeo's bounce (OAM: y 77 and 71,
      10 VBlanks each); another on the same side and on the other; the selected again and a touch elsewhere and B end
      it; FIELD MOVES (Keldeo: Cut, Strength) back with CANCEL and with B; the tallest list (Flash, Teleport, Dig,
      Sweet Scent, Surf, Strength, Waterfall, CANCEL); ITEM; SWITCH (Oinkums and Klink swapped); Teleport used;
      SUMMARY, POKéDEX, GIVE cancelled in the bag, TAKE. Screenshots `c-gear-templates/screenshots/party_menu2_*.png`
      (and the first version's `party_menu_*.png`). The looks, labels, stagger and column (2026-12-06, e22/t1.py, t2.py,
      flick.py, menuheap.py): the selected row frame by frame (the flash's peak 6 VBlanks after the selection, gone at
      12, the pulse's cycle 64), the cells and the row in the same frame; the labels' 1 and 3 white and (16, 16, 16) in
      both rows, normal and pressed; every slot's icon, name and frame changing in the same frame in each selection,
      close and switch; heap at rest 21,340, a menu open at least 16,076; overlay 85 0x3b40 (under 0x4400), the arena
      0x3a00. Screenshots `party_menu3_*.png` (rest, left and right selected, pressed, field moves, and
      `party_menu3_flash_pulse_frames.png`, the selected slot's first 72 frames).
  - **Party, round 4 (2026-12-07, the user's; design/cgear.md, "Party, round 4"):**
    - **The HP bar is the party screen's** (`plist_plate.c`'s): the "HP" label, 15 by 7 (its two characters read from
      `ARCID_APP_MENU_COMMON`'s HP bar, `AppMenuCommon_GetHpBarCharFile`), left of a 50 by 4 outline round a 48 by 2
      fill, the colour's row over its darker row, the empty part the label's black. Fill and colour are the party
      screen's own `HPGauge_GetFill` (at least a pixel while any HP is left) and `HPGauge_GetColor` (above half green,
      above a fifth yellow, else red). The colours are in `game_colours.png` in the HP bar file's own indices, so the
      label is drawn as read: white 1, black 4 (also the empty part), outline 13, grey 14 (app_menu_common's palette 0),
      the fills 7-12 (green, yellow, red, each a row and its darker row: the party list's plate palette, archive 75's
      palette 0's 10-15); 2, 3, 5 and 6 as before (`CGEAR_GAME_YELLOW`, `_RED` for Pocket's Repel steps). In the slot:
      the label from (31, 15), the fill from (47, 18), on a canvas of the slot's cell row 2 (9 cells); the HP
      right-aligned to the bar's end (96, was 89) and the icon 2 pixels left (its centre at 20, was 22) to clear the
      label. The vanilla bar's fill is 2 rows, not 3: copied as it is. The faded slots' bars follow (the game row's
      faded copy). py-desmume (`e26/hpbar.py`, `cmpbar.py`): full, just above half, half, just above a fifth, a fifth, 1
      and 0 HP, each slot's label and box against the real party screen's with the same HP: all 291 pixels the same
      (`party4_hpbar_levels.png`, `_fainted.png`, `_vanilla.png`).
    - **Drag to switch** (touch, unfocused): a press on a Pokémon that moves `DRAG_DISTANCE` (6 since 2026-12-07; 4 before) pixels, across and
      down added, before it is released is a drag; otherwise it is a tap, which selects the Pokémon **on release** (the
      menu opens then; focused, A and a touch still open it at once). While dragged, its slot shows the bright flash
      look steadily (row 9, the look at the flash's peak) and the slot under the stylus the pulse (`DRAG_TARGET_ROW`,
      the menu's first row, which no button uses while no menu is open; its sine from the drag's start); the icon and
      its item mark follow the stylus, centred under it, over every BG (`DRAGGED_ICON_BG_PRIORITY`). Released over
      another Pokémon the two swap as SWITCH does (`CGearParty_Swap`: `PokeParty_SwapPkms`, `SEQ_SE_SYS_03`, held items
      with them, the follower in its next check); anywhere else the cancel sound and nothing. The tabs and L/R wait
      while a press is held (`CGearParty_IsBusy`); an event or the X focus ends a drag. py-desmume (`e26/drag.py`),
      frame by frame: Oinkums onto Klink swapped, Keldeo dropped between the slots changed nothing, a press moved 2
      pixels opened the menu (`party4_drag_*.png`).
    - **RESTORE** (items.md, "RESTORE"): a button after POKéDEX, when the Pokémon isn't an egg and lacks HP (fainted
      too) or has a status condition. It heals it with the bag's medicine at once (`PaperWhite2_PartyRestore_Use`,
      overlay 12, `paperwhite2_party_restore.c`; the party screen can call it later), with the recovery sound and no
      message; with nothing that helps, the refused sound and "There is no suitable medicine in the Bag." (10148).
      **Items in the Free Space are never used**, so the player keeps an item from RESTORE by moving it there. The label
      is the page's text (`Dexnav_Text_CGearPartyRestore`).
    - **Room:** RESTORE's logic is overlay 12 (+0x3c0); overlay 85 0x4360 (the HP bar +0x20, RESTORE's button +0x80,
      the drag +0x280 less 0x40 of sharing: GIVE, TAKE and READ one case, one icon placement), 0x200 past overlay 79's
      end (the slot's top): the arena 0x3600 → 0x3040, 1,472 bytes in all (the agreed budget was about 1.5 KB). The
      field-side actions (TAKE, field moves, sharing HP) stay in overlay 85: moved to overlay 12 they would cost the
      same arena. Heap (`e26/heap.py`: X, R to Party, A, Down, Down, A on RESTORE, B): Party at rest 20,836 bytes free,
      with the menu 15,412, the least 14,044 while RESTORE ran.
  - **Party, round 5 (2026-12-07, the user's; design/cgear.md, "Party, round 5"):**
    - **The press's look:** a press on a Pokémon (unfocused) shows its slot in the bright flash look from its first
      frame (`CGearParty_VBlank` writes the flash's peak into the selected row while `dragFrom` holds a slot), before a
      tap or a drag is known; a drag keeps it, and a tap's selection goes on from that peak into the pulse
      (`bounceStart` set `FLASH_PEAK` back). A press ended by an event or the X focus unselects its slot.
    - **The dragged slot is empty:** while a Pokémon is dragged its name, level or badge, HP bar and HP are hidden
      (`CGearParty_ShowSlotText`: the four canvases' cells blank, character 0; back by `CGearCanvas_Flush`), leaving
      the white hexagon, its icon and item mark under the stylus; back on the drop or the cancel, in the same frame as
      the frame and icon. A refresh while dragging keeps them hidden.
    - **The follower on a new lead:** a swap with the first slot (a drag or SWITCH, focused or not) asks the follower
      to switch (`PaperWhite2_FollowingRequestLead`; following-pokemon.md, "A new lead from the C-Gear"): the old one
      is recalled into its ball and the new lead sent out with the flash, as the follower button's switch, under the
      darkened field when focused; before, the old one vanished and the new one came out on the next step.
    - **The held item's mark** 2 right and 2 up (`ITEM_MARK_X` 10, `ITEM_MARK_Y` 6 from the icon's sprite), off the
      "Lv".
    - **The HP bar's fit:** 2 left and 1 down: the label from the slot's (29, 16), the fill from (45, 19); the outline
      ends at x 93, 4 pixels inside the hexagon's inner edge on its rows (`party_slot.png`: the inner light colour to
      97 on rows 18-21, the dark lining at 98); still one cell row (`HP_LABEL_HEIGHT` 7). The HP is right-aligned to
      the bar's new end (94); the icon a pixel left (its centre at 19) to stay clear of the label.
    - **The level is the party screen's:** its "Lv" glyph and bold digits, `ARCID_FONT`'s font 3 (the party list's
      small font, whose "L" is the "Lv" glyph: `LEVEL_FONT_FILE`), with `Dexnav_Text_CGearPartyLevel` now
      `L{0202:0}` as `btl_main_11`'s, printed on the prestige level's canvas on the bezel's BG in `game_colours.png`'s
      white 1 and black 4 (the game's row), a prestige level in its gold and black at the same indices of the badges'
      row (`LEVEL_COLOR`); the canvas's faded row follows its own (the game's or the badges'). Three digits and a
      prestige level ("Lv.107") fit in the canvas's 40 pixels; the badge still replaces it.
    - **Proof** (py-desmume after a fresh boot, `e27/t27c.py`, `t27f.py`, `t27l.py`): every bar's end clear of the
      border, the capsule and envelope off the "Lv" (`party5_hpbar_fit*.png`); a press frame by frame: the selected
      row goes from its rest colour straight to the flash's peak (0x6b05) in the press's first frame, holds it, and
      fades into the pulse after the release (`party5_press_tap_frames.png`); Keldeo dragged: its slot white and
      empty, back on the cancel (`party5_drag_empty*.png`); Oinkums dragged onto Klink: Oinkums recalled and Klink sent
      out (`party5_follow_unfocused_frames.png`); focused, SWITCH from Klink to Oinkums: the same under the darkened
      field, Oinkums following after the focus (`party5_follow_focused_frames.png`); the bold level beside the real
      screen's, Zekrom's prestige 107 in gold, faded with a menu open, hidden in a drag (`party5_level_*.png`).
    - **Room:** overlay 85 0x4360 → 0x4480 (the press's look, the empty slot, the lead's request and the level's
      font), 0x300 past overlay 79's end; with overlay 36's +0x40 (the follower's lead switch) the arena 0x3040 →
      0x2ee0 (352 bytes). Heap (`e27/heap.py`: X, R to Party, A, Down, Down, A, B, B): Party at rest 19,664 bytes free
      (the level's font about 1.2 KB), with the menu 14,912, the least 12,872.
  - **Party, round 6 (2026-12-07, the user's):**
    - **Rapid lead swaps:** swapping the lead again before the follower's recall and send-out ended left the wrong
      follower out, or none until the player stepped (following-pokemon.md, "Rapid lead swaps", has the proof). The
      page still asks `PaperWhite2_FollowingRequestLead` on every swap that changes the first slot and is never held
      back; the follower runs one switch at a time, remembers a change during it, and at its end makes one more recall
      and send-out to the current lead if the follower differs. Overlay 36 +0x60: the arena 0x2ee0 → 0x2e80.
      py-desmume: `party6_follow_single_frames.png` (one drag, as before), `party6_follow_rapid_frames.png` (5 drags 17
      frames apart: one switch, then one more to the last lead), `party6_follow_rapid_focused_frames.png` (under the X
      focus, 3 swaps 10 frames apart: Klink out, then one switch to Swinub).
    - **The level and HP 2 pixels left** (the user measured that this centres them in the slot): the bold level, or the
      status badge in its place, from the slot's (14, 27) (the badge (14, 28)), the HP numbers right-aligned to 92;
      the HP bar and its label stay at (29, 16) and (45, 19). The level's canvas starts a cell left (`PRESTIGE_COLUMN`
      1) and is a cell wider (`PRESTIGE_WIDTH` 6, a prestige level's three digits reach x 49): 12 more characters for
      the six slots (Party's canvases 342, the page to 595, below the change's 620), 384 bytes more of the page's heap
      (at rest 19,280 free, a menu open 14,528, the least 12,488); overlay 85 the same 0x4480, the arena unchanged.
      The badge moves with the level: it lines up with it as before. py-desmume after a fresh boot (Zekrom prestige
      107, Flaaffy level 5, Oinkums paralysed): every slot's level, badge and HP 2 pixels left of round 5's and the
      bars where they were (measured against `party5_level_bold.png`), the faded slots with a menu open and the
      dragged slot's emptiness as before (`party6_level_hp*.png`).
  - **Final touches (2026-12-07, from the user's test on a real 3DS; design/cgear.md, "Final touches"):**
    - **Pocket's sheet:** the user's `pocket_marks.png` of 18:32 (128 by 96: the bag icon cropped off, the stray
      pixel (55, 1) of the wide hexagon 2 like its other corners). `cgear_import.py` takes 128 wide too (cut to the
      left 120, x 120-127 clear). No pixel needs an index of its own now (`alias` all 0; the mechanism stays for a
      sheet that needs it); 2, 13 and 15 have the spare indices 7-9. Tiles 11 of 88 (13).
    - **Pocket's focused hover starts at the hover look:** a highlighted item's hexagon shows the hover look in its
      first VBlank and fades to the normal look and back as Home's side buttons do (`HEX_FADE_FRAMES` 64, the square of
      a triangle, so near the hover look most of the cycle; a sine from the normal look before). py-desmume after a
      fresh boot (25 items in the Free Space, the lit row's colours against the build's looks every frame): X, the
      hover look exact in the first lit frame, the normal look exactly at frame 32, back at 64; after each of Right,
      Down and Left the next item exact in its first frame (`final_pocket_hover_frames.png`).
    - **Party's touches the same focused or not:** under the X focus a touch on a Pokémon opened its menu at once, so
      it couldn't be dragged. Now `CGearParty_UpdateDrag` takes the touches focused too: the press shows the white
      look (the cursor taken away, its row being the press's), a drag of `DRAG_DISTANCE` switches as unfocused, a
      release without one selects the Pokémon and opens its menu (its first button highlighted; B back hovers that
      Pokémon); after a drag the cursor is on the dragged Pokémon where it landed. A drag ends when the focus starts or
      ends (before, any focused update ended it). Keys as before. py-desmume after a fresh boot: focused, Keldeo
      dragged onto Swinub swapped them, the cursor on Keldeo after (`final_party_focused_drag_*.png`); a tap opened
      the menu on release and B hovered Keldeo (`final_party_focused_tap_*.png`).
    - **The drag's threshold 6 pixels** (4 before; across and down added), for fingers: the C-Gear's Party page
      (`DRAG_DISTANCE`) and the real party screen (`PLIST_DRAG_DISTANCE`, plist_sys.c). py-desmume: a press moved 5
      pixels is a tap (the menu) and 6 a drag, on the page unfocused and focused (`final_party_threshold_5_6.png`) and
      on the party screen (`final_plist_threshold_5_6.png`).
    - **Saving from the X focus keeps the top screen dark.** Proven in py-desmume (a copy of the save, booted fresh;
      the top screen's mean brightness, `FieldSubscreen_ResumeField` and `_LoadBackdrop` logged every frame; the field
      dimmed with the arrow bar reads 65.2, dimmed without the bar 45.8, undimmed 68.1): START on Home (focused)
      chained the save as the focus's event, whose start ended the focus with `CGearFocus_End`, and its
      `FieldSubscreen_ResumeField` undimmed the field for the save button's animation (frames 2-31 after START: 26
      bright frames); then the save's event dimmed it again (`FieldSubscreen_LoadBackdrop`). On No the save's event
      undid its dimming (`ResumeField`) and the focus that came back dimmed it once the C-Gear's screen was ready, 5
      frames later (2 without the bar, 1 bright, 2 with the bar bright): the flash. Now Home tells the focus that its
      event is the save (`PaperWhite2_CGearFocus_KeepBackdrop`, focused only): the focus's end leaves the dimming, and
      the save's No leaves it for the focus that comes back (`PaperWhite2_CGearFocus_KeepsBackdrop`), so the top screen
      stays dimmed from the focus through the question and back (every frame 65.2). A completed save still ends the
      focus and undims once, as the save from the C-Gear unfocused (the bar cleared, the brightness 11 frames
      later, as before). `final_save_focused_no_*_frames.png` (before and after),
      `final_save_focused_yes_after_frames.png`.
    - **Home's left middle button opens the Xtransceiver** (the follower's switch before, which the Party page's
      FOLLOW and RECALL replace): `ACTION_XTRANSCEIVER` opens `FIELD_APP_XTRANSCEIVER` through
      `PaperWhite2_CGearEvent_Create`, as its registered use in the Y menu does (`ShortcutMenu_SetKeyItemID`), with the
      button's pressed animation; B out of it comes back to the field, or to the focus when it opened focused.
      `PaperWhite2_CGearEvent_CanOpen` allows it with either Xtransceiver in the bag, not while the season syncs, and
      where its field action (10, the Y menu's) isn't blocked; otherwise the button shows dimmed (OBJ row 15, which each
      VBlank fills with Home's faded normal row at 8/16 towards black, so it follows Home's fades) and a touch or A
      gets the refused sound. The icon is the user's `Xtransceiver.png` (16×16), installed with `cgear_sprites.py button
      xtransceiver` into the follower's tiles (16.png's 388-391): both colours exact in the buttons' row (#108bb4 → 2,
      #005273 → 3), no approximation. The button's name in the tools and the editor's import is `xtransceiver`
      (`Xtransceiver.png` or `x-transceiver` in a file's name). The old button's code is gone from Home (its touch case
      and the include); `PaperWhite2_FollowingRequestCycle`, left in the follower's runtime with no caller, was removed
      on 2026-12-08 with the cycle's code (`SelectFollower`'s direction, `FollowingParty_CycleSlot`).
    - **The Party page's FOLLOW and RECALL**, after SWITCH (before ITEM): RECALL on the follower turns following off
      exactly as SELECT does; FOLLOW on another party member makes it the follower with the recall and send-out (under
      the X focus too), as the follower button's switch did, the choice kept through lead changes, menus and battles
      until an area change (any warp: "Final touches 2") or it can't follow; with following off it turns following on with that
      Pokémon (focused, it comes out when the focus ends). No button on an Egg or a fainted Pokémon (a fainted one
      follows only when every one has fainted). following-pokemon.md, "FOLLOW and RECALL", has the runtime's side and
      the results. Labels in the page's text (`Dexnav_Text_CGearPartyRecall`, `_Follow`).
    - **Cost:** overlay 12 +0xa0 (the Xtransceiver's check and the save's dimming), 36 +0x220 (FOLLOW, RECALL and the
      party button), 79 +0xc0 (the Xtransceiver's button, under overlay 85's end), 84 −0x40, 85 +0xa0 (the touches
      under the focus and the two buttons; 0x4520): the arena 0x2e60 → 0x2b00 (864 bytes). Party's heap
      (`heap.py`: X, Down, A on Keldeo, Down to FOLLOW, A): at rest 19,280 bytes free, a menu open 13,988, the least
      13,376. py-desmume after a fresh boot: the Xtransceiver opened by a touch and by the focus's A, B back (focused
      again), dimmed and refused with the item taken in RAM (`final_xtransceiver_*.png`); FOLLOW and RECALL unfocused
      and focused (`final_follow_*.png`).
  - **Final touches 2 (2026-12-07, the user's; design/cgear.md, "Final touches"):**
    - **SWITCH's first Pokémon steady white, the cursor in the pulse:** choosing the second Pokémon of SWITCH (or of
      sharing HP) looks as a drag does: the first in the flash look at its peak, steady (CGearParty_VBlank shows
      `CGEAR_PAGE_ROW_PANELS + 1` at `FLASH_PEAK`), and the X focus's cursor in the drag's target row
      (`DRAG_TARGET_ROW`, the menu's first row, free while no button shows; the menu's colours are loaded again when it
      next opens) with the pulse alone (the elapsed time plus `FLASH_PEAK * 2`, as the drag's target). Unfocused, a
      touch chooses as before. The blink (`flashWait`, `flashOn`, `CHOOSE_FLASH_FRAMES`) is gone.
    - **The white flash while choosing, proven:** the first Pokémon blinked by moving its frame between the slot's row
      (8) and the selected row (9) every 8 updates, and the focus's cursor was on row 9 too (`CGearParty_Hover`); each
      cursor move restarted row 9's selection flash (`bounceStart` reset, 12 VBlanks to the flash look's peak at 6 and
      back), the hover's flash meant for the cursor alone. Both slots share the row, so whenever the first was lit
      during those 12 VBlanks it flashed white too, and not otherwise: "sometimes". py-desmume after a fresh boot
      (X, Keldeo's SWITCH, the cursor moved right, down, left, down, right, up, up, left 20 frames apart;
      `CGearParty_SetFrameRow`, `_Hover` and `_ShowSelectedLook`'s elapsed time logged every frame): before, 50 frames
      of the first Pokémon on row 9 inside a flash (levels 1 to 6, the peak 4 times; 79 flash frames in all), its row
      changing 12 times, and the cursor flashing on every move; after, the first on row 9 at the peak in all 203
      frames (its row never changing) and the cursor on row 10 with the pulse in all 203, none in a flash. The fix is
      the rows (each slot its own), not the steady white. A cancelled choice goes back to the hover on the first
      Pokémon (the slots' hover, with its flash, as before); unfocused, Keldeo held white until Flaaffy was touched
      and they swapped; a focused drag as before (`final2_switch_*.png`, the logs `final2_switch_focused_*_log.txt`).
      Overlay 85 the same size (0x4520).
    - **FOLLOW's pick lasts until an area change:** kept through menus (SUMMARY, POKéDEX, the bag), battles and the
      save, dropped by any warp (a door, Fly, Dig, a whiteout); RAM only, in the resident `FOLLOWING_TOKEN_PICK`.
      following-pokemon.md, "FOLLOW's pick lasts until an area change"; main +0x20, overlay 36 +0x160, the arena 0x2b00
      → 0x2980 (`final2_pick_*.png`).
  - **Party's blended slot frames (2026-12-01; one piece a slot the same day):** the frames are `party_slot.png`
    (104 by 40, the user's hexagon), put at each slot that has a Pokémon (`CGearParty_PutFrames`; an empty slot has
    none; before, `party_panels.png` was a whole layer with all six), on BG1 (free on Party) under the
    art, blended over the grid as the summary screen's panels are (`p_sta_sys.c`: the panels' BG the first target
    over the grid, 13/16 plus 16/16, which adds them): BG1 the first target, BG3 the second, `PANEL_EVA`/`PANEL_EVB`
    (13, 16) in `paperwhite2_cgear_pages.c`. The bars (`party_art.png`) and the text printed into it (BG2), the HP
    bars and a prestige level (BG0) and the icons (OBJs) aren't first targets, so they stay solid. The slots' text is
    printed on the art's BG over cells where `party_art.png` is clear, so it takes the art's palette 1's colours 1
    and 2 (`CGearCanvas`'s own row, `CGEAR_ROW_ART`). The frames' characters follow the art's
    (`CGearPages_LoadPanels`, at the page's start, where nothing shown reads them) and their colours go in BG rows
    8-11 (`CGEAR_PAGE_ROW_PANELS`: the status icons' on DexNav, OBJs on Party); the art and the frames share Party's
    150 tiles, 85 and 65 (`CGEAR_PARTY_ART_TILES_MAX`, `CGEAR_PARTY_SLOT_TILES_MAX`: 65 is all of the slot's 13 by
    5 cells, so the slot can't be over; the art's was 135 until the loading screen took 50, the user's art is 71). The blend is set with the
    rest in the VBlank that shows the page (`CGearPages_SetBlend`), given back after the event darkening, and turned
    off by the loading screen's VBlank, which also hides BG1 (swap.py: the blend and the layers change in the same
    frame, both ways); Home sets its picture's own, the DexNav its cursor's (since 2026-12-02, below), Map its land's (since 2026-12-02).
  - **DexNav** (`paperwhite2_cgear_dexnav.c`): the info bar (its text printed into the art; the area; on the right
    the chosen Pokémon's caught, seen or not seen ball (on the bezel's BG), name, share and levels, or with none chosen the chain, "Chain: Caterpie ×12", nothing at 0;
    the area's name left out while it would come within 8 pixels of the right-hand text, both measured), a 6 by 3 grid
    of the method's icons (sprites in their own OBJ rows, the "?"
    icon sharing one, then BG rows 12-13 on canvases for any past 16; each icon's art centred in its cell, both frames
    together, by `CGearPage_CentreIcon`; only the chosen one moves, over the cursor BG, which scrolls under it; arrows
    page through more than 18), and the method bar: of Grass, Dark Grass, Surf and Fishing the ones the area has
    (colour shown, grey otherwise; centred since the review of 2026-12-01, below), 40 pixels apart so that each icon
    has whole BG cells
    (35 apart, two icons shared a cell, whose one palette row showed one icon's last 3 columns in the other's
    colours), then the star for the special method (Rustling, Surf Ripple, Rod Ripple; disabled for Dark Grass or when
    it has none here). **No Pokémon is chosen** when the page opens (after battles, menus and page switches too):
    no cursor, every icon still. Touching an icon chooses it; touching the page off the icons and the controls (an
    empty cell, the bars' free parts), paging or another method leaves none chosen (`CGearDexnav_Unchoose`, which
    only points the icons at their first frames). The chosen icon's second
    frame has one set of characters for whichever is chosen: a new choice points every icon at its first frame, and
    the next update writes the new one's second frame (`chosenPending`), so no icon shows another's frame in its
    colours (design/icon-screens.md 4.2's rule; writing it at once had the last chosen icon show the new one's frame
    in its own colours until its next frame step). Touching the
    name of a seen Pokémon opens its Pokédex page (`FIELD_APP_POKEDEX_INFO` from the field, appParam the species,
    back to the field after). The lists are the DexNav app's (`Dexnav_Build`), compiled into overlay 82 too
    (`paperwhite2_cgear_dexnav_data.c`, `cgear_dexnav_names.h`), built again when the zone, the area, the season,
    the time of day or the weather changes (checked every 30 frames); icons load one a frame. A dust cloud's items
    aren't shown.
  - **Pocket** (2026-12-01, `src/paperwhite2/ov084/paperwhite2_cgear_pocket.c`, the user's mockup of the day): the
    bag's Free Space, every item in the bag's own order (its "All": by name, `BAG_ITEM_NAME_ORDER_INIT`, which
    `include/app/bag_item_order.h` now holds for both), each item's icon on a hexagon of `pocket_marks.png`: the wide
    one (64 by 32) with the count "x999" (a plain x, as the bag's, since 2026-12-01) for an item the bag stacks, the short one (40 by 32) for a key item, a TM or an
    HM. Up to three rows of as many as fit in the 240 pixels between the arrows, **edge to edge** (the user draws the
    spacing inside the pieces), each row centred across the screen and the block of rows centred between the art's
    status bar (to y 25) and its bar of the bag's pockets (y 144-167), **to the pixel** since 2026-12-02 (below; three
    rows at y 37, 69 and 101, two at 53 and 85, one at 69; `CGearPocket_LayOut`). The hexagons are BG cells (BG1,
    blended over the grid as Party's frames are: BG1 the first target, BG3 the second, 13 + 16 sixteenths); arrows page
    through more (each page laid out from its first item).
    The icons are OBJs placed to the pixel, the art (the icon's upper-left 24 by 24) at the hexagon's (8, 4), one
    loaded an update, the OBJ rows first (16) and BG rows 12-13 past them on the bezel's BG (as the DexNav's), items
    with the same palette file sharing a row. The counts are printed into the art (its colours 1 and 2); a Repel's
    count is the encounter save's steps left while one lasts (`repelSteps`, read every update, drawn only when it
    changes): above 50 in the art's colours, at 50 or fewer in `game_colours.png`'s yellow and at 20 or fewer its red,
    on the bezel's BG (BG row 3, the DexNav's balls' row). The Free Space and the counts are read again every 30
    updates (a page change when items came or went, the counts' text otherwise); the page is made again after the bag,
    the party screen or any app. The status icons are BG tiles as on DexNav (its OBJ rows are the icons').
    - **A touch** (`CGearPocket_UseItem`, by the item's kind): a key item the Y button can register
      (`ShortcutUtil_GetItemShortcut`) starts its shortcut exactly as Y does with one registered: the direct call's
      event (`EventShortcutCallDirect_Callback`), which takes the shortcut from `ShortcutMenuWork`'s new
      `paperWhite2Shortcut`, with its own checks and "can't use it here" messages (the Bicycle, the Super Rod, the
      Dowsing MCHN, the Town Map, the Xtransceiver, the Medal Box, the Pal Pad, the Gracidea, the DNA Splicers, the
      Reveal Glass, the Exp. Share, the DexNav, the Version Key); a Repel is used as the bag uses it (its steps set, the
      item taken, "<player> used the Repel!" or "The effects of the last Repel are still lingering." from global scripts
      10146 and 10147); the Escape Rope and Honey take one and run their common events where the player may
      (`PlayerActionPerms` 3 and 4, as the bag's), else the field's "There's a time and place" (script 0x7d6); an item
      with a field use outside the Key Items (the bag shows Use only for those: medicine, berries, vitamins, TMs and
      HMs, evolution stones) opens the party screen in the bag's mode for it, 6 for a TM or HM, 16 for an evolution
      item, 5 otherwise (`PAPERWHITE2_POKELIST_USE_ITEM_PARAM` plus the item, `FieldAppCall_CreatePokeListParam`), and
      everything after it that would go back to the bag goes back to the field (`FieldAppCallWork`'s `pocketItemUse`:
      the party's results 0, 3 and 10, the evolution demo's); anything else (Poké Balls, held items, mail, the Light
      Stone...) opens the bag on it. Where the bag can't be used (the Black Tower and White Treehollow) such a touch
      plays the refused sound; in the Union Room and zones 150-151 (the bag's other modes) every non-key item opens the
      bag, which says what can't be used.
    - **The bag on an item** (`PAPERWHITE2_BAG_ITEM_PARAM` plus the item, `FieldAppCall_CreateBagParam`):
      `BagProcessData`'s new `openItem`; the bag opens on the Free Space with every item shown when the item is there
      (else its own pocket) and `ItemMenu_PaperWhite2_ShowOpenItem` puts the cursor on it, the list scrolled as far as
      it can to show it. The bag's normal opening (no param) is unchanged.
    - **The pockets' bar (the user's art, 2026-12-01):** `pocket_art.png` has a bar at y 144-167 with the bag's six
      pockets' icons (Items, Medicine, TMs & HMs, Berries, Key Items, Free Space) and no separators: their touch
      areas' edges are halfway between the icons' middles (x 52, 81, 111, 143, 173, 203), the outer ones at the bar's
      slanted ends at its middle (`sPocketButtonEdges`: 24, 67, 96, 127, 158, 188, 232); each opens the bag on its
      pocket (the existing pocket param, `BAG_POCKET_ITEMS` to `BAG_POCKET_FREE_SPACE`, in the bag's order). The
      placeholder bag button (its piece in `pocket_marks.png`, now 120 by 32, and its touch area) is gone.
      py-desmume: each of the six opened the bag on its pocket (the bag's pocket name read on the screen).
    - **Where it lives:** overlay 82 had 0xa40 bytes left under the slot's top, too few for a third page, so Pocket is
      overlay 84, the beacon view's, which the hack can't reach (the C-Gear's log is gone, `design/entralink.md`):
      its four files are a shell under `PAPERWHITE2` (`beacon_view.c` keeps five empty entry points; the others build
      nothing). Overlays 82 and 84 never load together, so overlay 84 has its own copies of the pages' host and bars
      (`paperwhite2_cgear_pocket_pages.c`, `paperwhite2_cgear_pocket_bars.c`, the same source under the names
      `CGEAR_PAGES_POCKET` gives them, as Home's bars are), and `FieldSubscreen` loads it for the Pocket page
      (`OVERLAY_CGEAR_POCKET`). Overlay 84 is 0x3120 from overlay 83's end, under overlay 79's 0x4220 (now the
      slot's top: the beacon view had been it), so the arena gained 0xe0 overall (overlay 12 +0xc0, overlay 36 +0x60,
      the slot 0x200 lower).
    - **Proof (py-desmume, the save copy, items put in the Free Space in RAM):** 1 item (one row at y 80), 7 (two
      rows at 64 and 96), 10 and 12 (three rows), 52 (five pages), 18 key items with their own palettes (16 OBJ rows
      and 2 BG icons); each kind touched: the Bicycle (rides), the Town Map (opens), the Exp. Share (turned off, its
      message), a Repel (message, 5 to 4, its steps shown), Honey (taken, Sweet Scent: "nothing here"), the Escape
      Rope in a town ("time and place", not taken), a Potion (the party screen, HP 53 to 73, back to the field with
      the count one less), a TM (the party's teach mode), an evolution stone (its mode, "UNABLE!"), a Poké Ball and
      the bag button (the bag on the Free Space, the cursor on the ball); the Repel's steps 100 white, 45 and 22
      yellow, 21 to 20 red as the player walks, the count back when it wore off; icons frame by frame while paging
      fast and slowly (562 frames, 0 OBJs whose characters or colours changed while shown; the BG icons' cells and
      colours never mismatched); changes Home, Party and DexNav to and from Pocket, every frame: the bezel and the
      status bar never change (top screen held 6-9 frames, as the other pages). Screenshots
      `c-gear-templates/screenshots/pocket_*.png`.
  - **Map** (2026-12-01 its art; the page 2026-12-02, `CGEAR_PAGE_MAP`, the first tab;
    `src/paperwhite2/ov082/paperwhite2_cgear_map.c`; design/cgear.md, "The Map page"): the user's map, `map_art.png` on
    the art's BG over Home's vignette, `map_vignette.png` on BG1 (`CGEAR_ART_MAP_VIGNETTE`, `CGearPages_LoadPanels` with
    the whole piece, its colours in rows 8-11 sent when it shows), blended at `MAP_VIGNETTE_EVA` 8 + `MAP_VIGNETTE_EVB` 8
    sixteenths over the page's **still bottom layer** on BG3 in the grid's place (`CGEAR_ART_MAP_BG`, not scrolled; Map
    has no grid): `map_land.png` mixed over `map_bg.png` (the scanlines) by the build, 14/16 + 4/16 in 5 bits as the DS
    blended them before (`cgear_pages.py`'s `map_bottom`, `MAP_LAND_MIX`; one palette of at most 12 colours, no theme
    colours) — version B of the vignette experiment, the user's pick of 2026-12-03; Party's and Pocket's blends stay
    13 + 16. And the page's sprites (the Pokémon icons' 32 by 32 cell, each picture at its frame's top left: the cell
    puts its OBJ 16 pixels left of and above the actor, measured):
    - **`map_marks.png` is 128 by 48** (2026-12-03, the user's sheet): the marker, the fills and (2026-12-04) the minor places' marker are read; the old Fly
      button's places and rows 24-47 (the user's first Local/Regional toggle) are unused; a 128 by 24 sheet is still
      taken (`cgear_pages.py`'s `SPRITE_OLD_HEIGHTS`), and the editor's import makes it 48 high.
    - **The player marker** (the town map's, recoloured to the theme's 13-15 in `map_marks.png`) with its point on the
      anchor of the town map's place for the player's zone (`TownMap_GetMapZone`: indoors their town's), bobbing.
    - **The roamers' icons** (`map_roamers.png`: since 2026-12-04 a cell for each trio, the user's 8 by 8 birds, beasts
      and forces of nature, below; the user's first sheet, their trio's silhouette, still taken; index 1 in each roamer's colour; OBJ rows 0-7, one a roamer, made by
      the build) on their routes (`Roamers_GetSave`'s slots, `ROAMER_STATE_ROAMING`
      only).
    - **Visited fills** (the user's, 2026-12-03) on each place the player can fly to that is shown and arrived at
      (`TownMap_CheckFlag` of its flags; Black City or White Forest by `PaperWhite2_IsPlaceBlack2`), a big one on the
      towns' circles and a small one on the PWT's, Pokéstar Studios', Join Avenue's, Victory Road's and the Unity
      Tower's, in an OBJ row of their own (13; the marks' is 12).
    - **The Fly button** (the user's `Fly.png` installed 2026-12-04, its colours the buttons' row's own, none
      approximated; `map_buttons.png` is the Fly icon alone, 16×16, since the Local mode was dropped, below), a round side button like Home's since 2026-12-03 (Home's circle with `map_buttons.png`'s
      16 by 16 icon, packed by the build as the marks' first frame with four palettes after the marks', the boy's and
      the girl's rows 0 and 1 of 14.pal and 15.pal, loaded by the player's gender to OBJ rows 14 and 15), its middle at
      Home's Trainer Card's (19, 70), over the bezel, its touch area the circle (radius 10), where Fly can be used and
      a party Pokémon can use it (`CalcPlayerActionPossibilities`, `PaperWhite2_FieldMoves_FindFlyUser`: the HM in the
      bag and a Pokémon that knows or can learn Fly). Touched, the **fly mode**: the button pressed (its pressed row,
      `ClActor_SetPalette`), the roamers hidden, the fills pulsing
      (`BlendColors` towards the theme's highlight); a touch of a visited place asks the host for
      `CGEAR_REQUEST_FLY` with its zone, and the host's event check flies with the party's Fly event
      (`CGearMap_CreateFlyEvent`: `CreateHMEvent(HM_EVENT_FLY)`, the record of flights; refused, the refused sound, if
      Fly can no longer be used). Touched again, or any event, ends it.
    - Everything is read again every 30 updates (a zone change, a roamer's move, the bag, the party). The anchors and
      the places' flags are one piece of the art member (`CGEAR_ART_MAP_PLACES`, `cgear_pages.py`'s `places_blob`,
      from `map_anchors.json` and `res/town_map/`), the sprites two (`CGEAR_ART_MAP_MARKS`, `_ROAMERS`, as OBJ frames).
      When the map's art moves, `cgear_templates.py shift-anchors DX DY` moves every anchor (2026-12-03: the user's map
      and land 4 pixels left, all 85 by -4).
    - **Vignette B, the round buttons and the 4 pixel shift (2026-12-03, design/cgear.md, "The Map page"):** Map
      together 263 (art) + 128 (vignette) + 110 (the land over the background, 4 colours) = **501 of 580** (default
      shares 296, 140 and 144); member version 11. The build's bottom layer matches `map_current.png` to the pixel
      outside the sprites (25659 of 25659). The user's shifted art is the last at dx -4 but 21 pixels on rows 24 and
      167 beside the bars, the bars unchanged; the land exactly. The editor's Map targets are relabelled (land, the
      bottom layer; background, the scanlines; vignette) and the Fly icon is imported as Home's are. Overlay 84 0x3ca0
      (end 0x02225ee0) and 82 0x3d60, the arena 0x3bc0: all unchanged (the round button's palette switch is shorter
      than the frame switch it replaces). **Proof (py-desmume, booted fresh, a copy of the save):** `map_b88.png`,
      `map_fills.png` (the HM in the bag: the button, the visited fills), `map_fly_round.png` (pressed, the fills
      pulsing; `_0` its first frame), flown to Virbank City (zone 448, `map_fly_round_landed.png`); Home to Map and back
      frame by frame, 0 status bar and 0 bezel pixels changed; the editor's preview the same as the game's page outside
      the sprites (`editor_map_targets.png`, `editor_map_fly_icon.png`).
    - **Visited routes (2026-12-03, design/cgear.md, "Visited routes light up"):** a route the player has been on
      shows its line (the art's index 12) in the theme's highlight (13): `visitedRoutes` in the roamers' save (the
      World Trade block's 0xd0, a bit for each of the town map's 30 routes), set by `PaperWhite2_Roamers_OnZoneChange`
      (`Roamers_MarkRoute`, by `TownMap_GetMapZone`; since 2026-12-07 only in the route's own zones, below); each route's cells from `cgear_routes.py`
      (`CGEAR_ART_MAP_ROUTES`, member version 12; overrides in `map_routes.json`; the check image
      `templates/map_routes_check.png`); the cells put again in BG palette row 5, the art's first with 12 in the
      highlight (`CGearMap_LoadRouteColours`, `CGearMap_ShowRoutes`). 30 routes found, every anchor on its line; 1069
      of the 1114 line pixels claimed, 108 cells; 45 pixels in 5 short pieces no route takes (between Victory Road and
      the League, either side of Reversal Mountain, one under Clay Tunnel, four over Join Avenue). The user's
      `C-Gear-Map.png` and `C-Gear-Map-vignette.png` of 18:49 in: 263 + 59 + 110 = 432 of 580; Anville Town's anchor
      (the user's "Nature Preserve" circle) (21, 44) to (30, 44). Overlay 12 +0x80 (the arena 0x3b40), overlay 84
      0x3dc0, at the slot's top exactly; 82 unchanged. **Proof (py-desmume, booted fresh, a copy of the save):** the
      save's bits 0 before, Route 4 at the field's load (0x20); warped by the debug menu to Route 19, Route 20 and
      Anville Town: 0x3000020; the Map: 85 of 85 index 12 pixels in the two routes' cells in the highlight (32, 112,
      176), nothing else but the marker changed (`map_routes_visited.png`); the bezel's colour changed in RAM, then
      DexNav and back: the lines in the new highlight (168, 112, 8) (`map_routes_skin.png`); saved, rebooted from the
      backup: 0x3000020 and the same lines (`map_routes_reloaded.png`); the marker on Anville's circle
      (`map_anville_marker.png`); the vignette (`map_vignette_user.png`); Home to Map, Map to DexNav and back, Map to
      Home and back frame by frame: 0 status bar and 0 bezel pixels changed.
    - **Its own overlay, connectors and one icon a roamer (2026-12-04, design/cgear.md, "The Map's own overlay,
      connectors and roamer icons"):**
      - **Overlay 85**, the Funfest mission view's (`FLD_SUBSCREEN_ID_FUNFEST`), a shell now (wireless-shells.md)
        (since 2026-12-05 Party's, and the Map page in overlay 82 with the DexNav: "Party's menu", below):
        `fmission_view.c`'s five entry points do nothing and its other two files build nothing under `PAPERWHITE2`. Map
        has its own copies of the pages' host and bars there (`src/paperwhite2/ov085/paperwhite2_cgear_map_pages.c`,
        `_bars.c`, the names `CGEAR_PAGES_MAP` gives them; the host's Map and Pocket branches are per copy now), and
        `field_subscreen.c` picks each page's overlay and host from a table (`sCGearPagesCode`: 82 for DexNav and Party,
        84 Pocket, 85 Map; the shown page's kept in the subscreen), 4 bytes smaller than the two branches it replaces.
        **Unreachable:** the field shows mode 10 only while `getStatusOfFesMission` is non-zero
        (`FieldSubscreen_GetOverrideScreen`); no caller asks for it (the script command's table has only the save
        report; the menus and the report return to the screen already shown); the status is the festival's config,
        set only by `FestMissionConfig_Start` from `LinkFestival_StartMission`, whose callers are the monolith's mission
        select (not in the hack's screen table: the Entree's menu), overlay 157's fest mission event (from the beacon
        view, a shell, and `FunfestMissionStart`, only in `entralink.s` after the hack's `VMReturn`); the festival is
        made at boot and never loaded from the save. Overlay 85 is loaded nowhere else. **Sizes:** overlay 84 0x3dc0 to
        0x3380 (Pocket alone), 85 0x2c20 (the mission view) to 0x2400 (Map), both from 0x022222c0; overlay 36
        unchanged; the arena unchanged by the move (0x3b40).
      - **Connectors:** a piece of index 12 line no route takes (`cgear_routes.py`) is lit once both its ends are
        visited. Ends: the circles it comes within 2 pixels of (indices 5 and 6, each the place whose anchor is nearest
        its middle) or a route line it touches. Found: the Pokémon League and Victory Road (8 pixels), Lentimas Town
        and Reversal Mountain (18), Undella Town and Reversal Mountain (14), Driftveil City and Clay Tunnel (1, (76,
        94); gone with that pixel from the user's map of 2026-12-05 18:48), Nimbasa City and Join Avenue (4); nothing
        unclaimed. `map_routes.json`'s `connectors` (cells, ends) give
        one by hand. The member's routes are now lines (`CGearMapLines`, member version 13): two ends each
        (`CGEAR_MAP_END_*`: a route's visited bit, a flagless place's, or a place of the places blob, its arrival flag as
        its fill reads it); a route's ends are itself. The page lights each line once (`shownLines`, 64 at most),
        checked every 30 updates. Reversal Mountain and Clay Tunnel have no arrival flag, so the roamers' save has
        `visitedPlaces` (0xd4, reserved and zero in older saves): the town map's 30 places that aren't routes and have
        no flag (`ROAMERS_VISITED_PLACE_ZONES`), set by `Roamers_MarkVisited`. Overlay 12 +0x80 (the arena 0x3b40 to
        0x3ac0). A connector lights whole cells, as routes do: the Clay Tunnel pixel's cell holds Route 6's end and Join
        Avenue's the Desert Resort's, and the two Reversal Mountain connectors share two cells.
      - **Roamer icons:** `map_roamers.png` has a cell for each roamer (Articuno to Thundurus, Landorus optional),
        16×16 in a sheet 16 high or 8×8 in one 8 high; each roamer's `icon` in `roamers.json` gives its colour and its
        cell (several may share one; `cgear_pages.py`'s `ROAMER_ICONS` table until 2026-12-21, the editor's Roamers
        page now). **Installed 2026-12-04 (the user's 8×8 shapes):** `ROAMER_ICONS` points
        the birds (Articuno, Zapdos, Moltres) at cell 0, the beasts (Raikou, Entei, Suicune) at 1 and the forces
        (Tornadus, Thundurus, Landorus) at 2, `res/.../map_roamers.png` is the 24×8 sheet cut from the second row
        (y 16-23) of the user's 64×32 `roamers.png`; the packer reads that 64×32 file itself when its second row has a
        pixel (`roamer_trio()`), the editor's import cuts it to 24×8, and with the row empty the old silhouettes are
        the icons. The colours (`ROAMER_COLOURS`) are unchanged. No code growth (arena 0x3ac0). The build makes a frame for each roamer (`MAP_FRAME_ROAMERS` + the
        roamer), an 8×8 cell centred on the frame's (7, 7) as a 16×16 one's middle is; the old 64×32 sheet is still
        taken (each roamer its group's silhouette). Checker, editor import (`roamers.png`, five sizes) and the templates
        (`map_roamers_layout.png`, `_8.png`).
      - **Proof (py-desmume, booted fresh, a copy of the save):** the Map in overlay 85 (`map_overlay85.png`); Map to
        and from Pocket, DexNav, Party and Home, every frame: 0 status bar and 0 bezel pixels changed; the page back
        after the menu; Victory Road's flag and Reversal Mountain's bit set in RAM: no connector pixel lit
        (`map_connectors_one_end.png`); the League's and Lentimas Town's flags too: the League's 8 pixels and Lentimas's
        18 (22 in its cells) in the highlight (`map_connectors.png`; the arrival flags show those places' fills too);
        the HM in the bag: the round button, the fly mode, Virbank City touched: landed in zone 448 with the Map shown
        (`map_overlay85_fly_button.png`, `map_overlay85_landed.png`); the roamers put on eight routes in RAM with the
        old sheet (`map_roamers_old_sheet.png`), a test sheet of 8×8 cells and one of 16×16, a letter each in its colour
        with a shared white outline (`map_roamers_8.png`, `map_roamers_16.png`): each centred on its route's anchor.
    - **Minor places' markers; the Local mode dropped (2026-12-04, design/cgear.md, "Minor places' markers"):**
      - **The marker:** the user's (`map_marks_guide.png` of 20:19, RGBA, every colour the marks' palette's, converted;
        21 pixels new, all at (97-101, 9-13)): **8×8 at (96, 8)** of `map_marks.png`, a lighter small fill (an index 8
        ring round 6), its pixel (3, 3) on the anchor (`MINOR_MIDDLE`), frame `MAP_FRAME_MINOR`.
      - **Which places:** the places blob's new kind `CGEAR_MAP_KIND_MINOR` (`cgear_pages.py`'s `KIND_MINOR`): every
        place with an anchor that isn't a fly place or a route, which is exactly `roamers.py`'s `visited_places()`
        (the 30 with no arrival flag); the entry's spare byte is now its bit there (`visitedPlace`). So each one's
        visit is known from `visitedPlaces` (0xd4 of the roamers' save, `Roamers_MarkVisited`); no bit was needed:
        Anville Town, the Entralink, the Poké Transfer Lab, the Dreamyard, Pinwheel Forest, the Relic Castle,
        Chargestone Cave, Twist Mountain, Dragonspiral Tower, Giant Chasm, Liberty Garden, the P2 Laboratory, Wellspring
        Cave, Mistralton Cave, Celestial Tower, the Moor of Icirrus, the Abundant Shrine, Lostlorn Forest, the Castelia
        Sewers, Floccesy Ranch, the Virbank Complex, Reversal Mountain, the Strange House, the Relic Passage, Seaside
        Cave, Clay Tunnel, the Cave of Being, N's Castle, the Plasma Frigate and the Abyssal Ruins (the last three also
        need their shown flag, `CGearMap_IsShown`). Member version 14.
      - **On the page:** one actor a minor place (`minors`, `MINORS_MAX` 32), in the marks' OBJ row (12), so it doesn't
        pulse; shown when visited (`CGearMap_IsMinorVisited`), read with the rest every 30 updates; in the fly mode it
        stays shown and still, and `CGearMap_GetTouchedPlace` checks only the fills, so a touch on it does nothing. The
        Map's host makes its unit 73 actors (`ACTOR_MAX` under `CGEAR_PAGES_MAP`: 3 status icons, the button, the
        marker, 8 roamers, 28 fills, 32 markers; 68 used); the other pages keep 40. OBJ VRAM unchanged (the toggle's
        frame became the marker's: 5 marks frames and 8 roamers'). Overlay 85 0x2400 to 0x24e0 (0x02222340 to
        0x02224840, under the slot's top, overlay 79's end 0x02226100); the arena unchanged (0x3ac0).
        `HEAPID_FIELD_MENU` (a ClActor is 0xe4 bytes, 33 more): 22,368 bytes free on Map, 17,676 at the least while
        it loads; the change's lowest point, 2,768 (3,224 the second time), is while Home and the loading screen are
        both up, before the Map's host is made, so not the markers'. (Measured again on 2026-12-04, "Changing pages'
        heap" above: 3,168, the 2,768 a sample taken inside the heap's code; 16,628 since.)
      - **The Local mode is dropped** (the user's decision: not useful enough, it would make small areas trivial):
        `MAP_FRAME_TOGGLE_BUTTON`, the toggle's place, the page's `MAP_MODE_*` and `mode` field are gone;
        `map_buttons.png` is the Fly icon alone (16×16; the user keeps `Local.png` and `Region.png`), the editor's
        `map_button_toggle` and `map_button_region` targets and the templates' boxes too; `map_marks.png`'s rows 24-47
        (the user's toggle drawings) stay, unread.
      - **Proof (py-desmume, booted fresh, a copy of the save):** `visitedPlaces` 0 in the save; set in RAM to the
        Dreamyard, Pinwheel Forest, Chargestone Cave, Giant Chasm, the Castelia Sewers, Floccesy Ranch, Anville Town
        and N's Castle: 21 pixels changed round each of the seven, none round the other 23 nor N's Castle (its flag
        unset) (`map_minor_markers.png`); the HM in the bag, the fly mode: the seven markers the same in all of 40
        frames while the fills pulse (12 looks) (`map_minor_markers_fly.png`); Anville Town's marker touched (41 pixels
        from any fill): the zone unchanged, the fly mode still on; Home to Map, Map to Home and back frame by frame:
        0 status bar and 0 bezel pixels changed.
    - **Visited only in a place's own zones (2026-12-07, the user's report; design/cgear.md, "Visited routes light
      up"):** entering Castelia's gate to Skyarrow Bridge lit the bridge on the Map from the third badge, though the
      bridge is post-game. **Cause (proven):** the zone change marked the town map place of `TownMap_GetMapZone`, which
      is the zone's parent (`GetZoneParentZone`) for any ordinary zone, and every gate's parent is the route or bridge
      beyond it: zone 252 (the gate, `PLACE_BRIDGE_GATE`) has parent `ZONE_SKYARROW_BRIDGE`. py-desmume on the build
      before the fix, booted fresh with a copy of the save: in the gate `visitedRoutes` 0x20 → 0x80020 (bit 19, the
      bridge), and again when the bit was cleared in Castelia and the player walked back into the gate; the guard
      ("Please wait to cross.") keeps the player off the bridge. **The rule:** `Roamers_MarkVisited`
      (`src/paperwhite2/ov012/paperwhite2_roamers.c`) takes the zone itself and marks its parent's place only when
      the zone has the parent's place name (`ZoneData_GetPlaceNameID`): every gate has its own name (Castelia Gate,
      Bridge Gate, Route Gate...), while a route's houses, a cave's floors, a forest's or tower's levels and N's
      Castle's halls have their place's. Map type wasn't usable: the Desert Resort's gate (`ZONE_ROUTE_GATE`) is type
      0 as routes are, and Skyarrow Bridge (1), the drawbridges (11), Tubeline Bridge (13), Village Bridge (18) and the
      Marine Tube (21) aren't 0. `TownMap_GetMapZone`'s own cases no longer matter here: the Plasma Frigate now marks
      itself aboard (it used to mark the PWT, Route 21 or Giant Chasm by where it was docked, and itself only at its
      own place); a Hidden Grotto marks nothing (it marked its route, which the player had just left); the Union
      Room, the Black Tower or White Treehollow and their gates were never in the lists. **Every place checked**
      (`res/field/zones/*.json`, each zone whose parent is one of the 30 routes or 30 minor places): no zone of a
      place's name has another parent, so nothing is lost; the zones that no longer mark are the 24 gates (Accumula,
      Aspertia, Black Gate ×2, Bridge Gate ×9 (three of them Skyarrow Bridge's), Castelia, Nacrene, Nimbasa ×3,
      Opelucid ×2, Route Gate ×2 (the Desert Resort's and Route 1's), Undella, Virbank) and seven places inside
      another, each reached only through it: Pinwheel Forest's Rumination Field, Route 9's Shopping Mall (2 zones),
      Mistralton Cave's Guidance Chamber, Clay Tunnel's Underground Ruins (3) and its Rock Peak, Iceberg and Iron
      Chambers, and the Entralink's Entree Forest (10). Undella Bay, the Marine Tube and the drawbridges are one zone
      each, their own; the Desert Resort's two zones and the Relic Castle's 31 floors have their place's name. **Older
      saves:** a bit a gate set stays set: the save has no history to tell a gate's bit from a visit, so no clean-up
      is possible; clearing a wrong bit needs the debug menu or a save editor (0xd0 of the World Trade block).
      Overlay 12 +0x20 (the arena 0x2ee0 → 0x2ec0, 0x2d220 → 0x2d240). **Proof (py-desmume, booted fresh, a copy of
      the save, the player put beside a door by the debug warp and walking through it):** Castelia's Skyarrow Bridge
      gate (zone 252), in and out to Castelia and back in on foot: `visitedRoutes` stays 0x20; the Pinwheel side's
      gate (251) 0x20, then up onto the bridge (249) 0x80020; with the bits cleared, Castelia's gate to Route 4 (51)
      from Castelia on foot: 0, then onto Route 4 (326): 0x20; the Castelia Sewers (495): `visitedPlaces` 0x40000,
      then up into the Relic Passage (503): 0x840000 (bit 23); Castelia's Pokémon Center (41), out and back in on
      foot: both 0.
    - **Where (until 2026-12-04, above):** overlay 84 with Pocket (82 had 0x640 under the slot's top, the page is 0x840): the pages from
      `CGEAR_PAGE_POCKET` on are overlay 84's (`field_subscreen.c`), whose host copy dispatches Pocket and Map. The see-
      through prototype is gone (the Map's land has the blend). Overlays 79 0x43c0, 82 0x3d60, 84 0x3c60, the arena
      0x3bc0 (all as before but 84).
    - **The background and the budget (2026-12-03, design/cgear.md, "The Map's still background"):** the host reads
      the background instead of the grid on Map (`CGearPages_GetBackPiece`), puts it at its own size and skips the
      drift; the blend is set by page (`CGearPages_SetBlend(pages)`, on show and after an event's darkening; the
      loading screen turns it off as before). The placeholder is the grid's background with a scanline every 2 pixels
      in the grid's major lines' colour (the user's choice with 14/4; first the minor lines', which vanished under the
      land), 1 tile (`cgear_templates.py map-bg [--period 4]`). The art, land and
      background share 580 characters (`CGEAR_MAP_TILES_MAX`, 620 less the bezel's 40): 296, 200 and 64 are default
      shares and any split passes whose total fits (`cgear_pages.py`'s `map_total`, in the build, `check` and the
      editor's import: 230 + 108 + 1 = 339, and 263 + 108 + 1 = 372 with the user's thicker
      art of 2026-12-03). The editor's C-Gear page imports it (`C-Gear-Map-bg.png` or
      `map_bg.png`; `C-Gear-Map-bkg.png` stays the land). Overlay 84 0x3ca0 (end 0x02225ee0), 82 0x3d60, the arena
      0x3bc0. **Proof (py-desmume, booted fresh):** the page (`map_bg_scanlines.png`), the 4 pixel lines by the
      background's tile rewritten in VRAM (`map_bg_scanlines_4px.png`); the map's area 0 pixels changed over 64
      frames (still); Home to Map and back frame by frame, 0 status bar pixels changed, the loading screen as before
      (`map_bg_change_from_home.png`); the mixes by BLDALPHA (`map_blend_12_4.png`, `_14_2`, `_10_6`, `_13_16`, and with
      the major lines' colour `_14_4_major_lines`, `_12_4_major_lines`): at 12/4, 14/2 and 10/6 the land's main colour,
      drawn (32, 40, 48), shows (24, 32, 40) on and off the lines (the DS rounds a mix down), at 13/16 (40, 56, 64)
      and (48, 64, 72). Editor: the import with the shared budget's line (`editor_map_bg_import.png`).
    - **Proof (py-desmume, booted fresh, a copy of the save):** the page with the user's art and land, the marker on
      Route 4 (`map_page.png`); the debug menu's Release all, the eight on eight routes in their colours
      (`map_roamers.png`); no Fly button without the HM, the HM put in the bag in RAM (a party Pokémon can learn Fly): the button
      (`map_fly_button.png`); the fly mode, roamers hidden, fills pulsing (`map_fly_mode_0.png`, `_16.png`); Virbank
      City touched: the fly event, landing in Virbank City (zone 448) with the C-Gear back on Map and the marker there
      (`map_landed_virbank.png`); into its Pokémon Center (zone 454): the button hidden, the marker on Virbank
      (`map_indoors.png`); Map to and from DexNav, Party, Pocket and Home frame by frame: 0 bezel and 0 status bar
      pixels changed (`map_change_from_home.png`). Screenshots in `c-gear-templates/screenshots/`.
  - **The review of 2026-12-01 (the user's list):**
    - **The user's art again** (`C-Gear-Party`, `-Pocket`, `-Map`, `-Loading`, `dexnav_marks.png`, `pocket_marks.png`;
      Home and DexNav unchanged): Party's hexagon cut out again into `party_slot.png` (x 24-127, y 32-71 of the
      picture; nothing else of it in the slots' area), `pocket_marks.png` cut from 160 to 120 wide (the old bag
      button's place). Tiles: Home 59 of 181, DexNav 84 of 272, Party 71 + 7 of 150, Pocket 119 of 206, Map 74 of 296,
      loading 81 of 82, the marks 18 of 32 and 9 of 96; one palette each, no rule broken.
    - **The status icons** a pixel apart on every page (above, "Changing pages"), the change's copy the same.
    - **DexNav:** the method bar's icons and the star **centred** across the screen, 40 apart, to the 8 pixel grid
      (`methodsLeft`; x 40, 80, 120, 160 and the star 200 with four; three from 56 and one from 96, 4 pixels left of
      the exact middle, which would split cells); with **no Pokémon** here by any method, "No Pokémon Found"
      (`Dexnav_Text_CGearNoPokemon`) in the middle of the grid's area in the art's colours 1 and 2 and no icons or
      star (its canvas x 80-175, y 88-103, `CGearDexnav_DrawEmpty`); the methods' **grey copies 8 steps darker**
      than the Pokédex's (greys 22-27 of 31 to 14-19, the Area rows' entries no coloured icon uses,
      `CGearDexnav_DarkenGreys`: only on the C-Gear, the Pokédex's Area tab keeps its faint greys); the **info bar's
      text in the art's colours 5 and 9** (`INFO_TEXT_COLOR`, the user's for that bar), all other text 1 and 2. Its
      art budget gave the text's 24 characters (296 to 272).
    - **Party:** the six slots **centred down** between the user's bars (art to y 25, tab bar from y 169): y 37, 77,
      117 (`SLOT_TOP`), the hexagons y 38-155. The frames' BG (BG1) is scrolled 5 pixels down
      (`CGearParty_PutFrames`), and every canvas is the cells its text covers at the slot's place, the text placed
      to the pixel in it (`CELL_ROW`, `CELL_ROWS`): the name rows 1-2 of the slot's grid row, the HP bar row 3, the
      line and a prestige level rows 4-5, so a slot takes 53 characters (61 before; Party ends at 571). Touch areas
      follow.
    - **Home's buttons:** the three right ones centred on the rings' outer circle (its middle (127.5, 95.5), radius
      112, measured from the screen: x 239.5 at y 96 and 236.6 at y 70 and 121), and three more mirrored up the
      left (`SIDE_BUTTON_*`): the **trainer card** (19, 70) and the **options** (19, 121) open as the field menu's do,
      through `PaperWhite2_CGearEvent_Create` (`FIELD_APP_TRAINER_CARD`, `FIELD_APP_CONFIG`, always openable), with the
      save button's press; the **follower** button (15, 96) switches the follower to the next party member as R did
      (`PaperWhite2_FollowingRequestCycle`, which the follower's next update takes where a switch can happen, else
      drops; the button went on 2026-12-07 and the function on 2026-12-08). Their art is the user's icons since 2026-12-02 (below, "The left buttons' icons"). Marker places
      left of x 24 can't be taken now (the (16, 96) one). Overlay 79 grew 0x100 (0x4320), the arena 0xe0 smaller
      (0x3c60).
    - **L and R change tabs:** L the tab to the left, R to the right (Map, DexNav, Home, Party, Pocket), **wrapping
      round** since 2026-12-02 (R on Pocket is Map, L on Map is Pocket; they stopped at the ends before)
      (`CGearBars_GetKeyedPage`, with the touched tab in each page's update and Home's), only where a
      touch of a tab would: the C-Gear showing its pages, no event, no edit mode on Home, not while the loading screen
      shows (a second press then is ignored), not with the start menu open (its own touch screen). R no longer
      switches the follower (the Home button does), and L no longer did either. The game's options have **no button
      mode** (BW2 dropped HGSS's; the keys' remap table, `KeyRemap`'s L = A list, is never chosen), so L is always L.
      Nothing else in the field read L or R (the registered item is Y).
    - **Pocket:** the count's "x" (above); with the Free Space empty, "No items in Free Space." and "Move items there
      in the Bag for quick use." centred in the items' area (y 76-92, `CGearPocket_DrawEmpty`; the second line fits
      whole, x 39-215 on the screen, the bezel clear across at that height, so it kept its words), cleared (the art back) as soon as there is an item. Its art
      budget gave the text's 90 characters (296 to 206).
    - **Proof (py-desmume, a copy of the save):** every page at 1:1 with the new art (`review_*.png`), the status
      icons at x 79-110, 112-143 and 145-176 on all five; the DexNav bar with 4, 3, 2 and 0 methods (the lists
      changed in RAM as the page redraws: `review_dexnav_methods_*.png`, `review_dexnav_no_pokemon.png`), the greys
      before and after (`review_dexnav_grey_before_after*.png`); Party with 6 and 3; Pocket empty and with counts;
      the trainer card and the options opened and B came back to the field on Home; the follower button switched
      Tepig to Klink and then on; R, R, R from Home: Party, Pocket, Pocket; L five times: Party, Home, DexNav, Map,
      Map (as they stopped then); R twice within 6 frames moved one tab; R with the start menu open did nothing; R while walking changed the
      tab; every frame of those ten L/R changes and eight tab touches: 0 bezel and 0 status bar pixels changed.
  - **The round of 2026-12-02 (the user's):**
    - **The status bar's settings:** in Home's edit mode the status bar has three touch areas, inside the bezel
      (`STATUS_BAR_*`, `*_TOUCH_*` in `c_gear_sw.c`, y 0-23): the **time** (x 24-78, the clock's old `TOUCH_CLOCK_LEFT`
      place in `sCGearSwButtonRects`) toggles **24 and 12 hours**, the **status icons** (x 79-176, `TOUCH_SKIN`) cycle
      the markers' shapes as the whole bar did, the **date** (x 177-231, `TOUCH_CLOCK_RIGHT`) toggles the time's and
      the date's **letters white** (the art's colour 1) **or the theme's highlight** (13, the bezel's colour 1 as the
      skin and gender show it); the shadow stays 2. Each plays the edit taps' sound (`SEQ_SE_MSCL_07`); outside the
      edit mode none does anything. The time letters measured on the screen: x 41-61 (shadow to 62), y 9-15; the
      date's x 191-211. Both settings are **saved** in `CGearSettings`' unused byte 0x14 (`statusBar`, bit 0
      `CGEAR_STATUS_BAR_12_HOUR`, bit 1 `CGEAR_STATUS_BAR_HIGHLIGHT`; 0, as in every save before, is 24 hours and
      white). The bars read them from the save each update (`CGearBars_GetStyle`, `CGearBars_PrintClock`) and print
      again when they change (`shownStyle`), so they hold on **every page** and in the change's copy of the clock
      (`CGearSwap_Create` prints with the page left's bars, from the same byte). 12 hours: 1 to 12 with no AM or PM
      (the time of day icon shows it), 0:xx as 12:xx and 13:xx as 1:xx, the hour unpadded; **left-aligned from x 40
      as the 24 hours are** (the small font's digits aren't one width, so right-aligning would move the colon too, and
      24 hours keeps exactly its pixels).
    - **The battery (2026-12-06):** three dots under the date on every page's status bar, 2 by 2 pixels at x 195,
      199 and 203, y 20-21 (the letters end at y 18, the bar's art at y 22), drawn into the date's canvas
      (`CGearBars_DrawBattery`, `paperwhite2_cgear_bars.c`), so the page changes' copy of the date (`CGearSwap_Create`
      prints it with the page left's bars) carries them: nothing changes during a change. Lit from the left in the
      art's **colour 1** (white), the others in its **2** (the text's shadow), the warning one dot in the theme's
      highlight **13** and two in 2; the date's letters setting doesn't change them (13 is the warning's). The bars
      print again when the dots change (`shownBattery`), the update reading the level each frame (a table look-up).
      **Reworked the same day (the user's; design/cgear.md, "The battery's dots, reworked"):** the group is 11 pixels
      wide and centred under the date's letters (x 196-206 under "Dec 6"); three 3 by 2 dots in DSi mode, two 5 by 2
      bars in DS mode, 1 apart; lit in the letters' own colour (1, or 13 with the highlighted date); the warning the
      first dot or bar in red, the arts' colour 10 (232, 56, 56), the rest empty.
      **The level** is what the original C-Gear read, `GCTX_HIDGetBatteryLevel` (`src/gfl/ui.c`, read by the system
      every 600 VBlanks, 10 s; 5 until the first read): in **DSi mode** (`OS_IsRunOnTwl`) `PM_GetBatteryLevel`'s 0-5,
      which the C-Gear showed as its DSi battery icon's four frames (`sBatteryFrames` { 0, 0, 1, 1, 2, 3 }): 5 is 3
      dots, 4 is 2, 3 and 2 are 1, 1 and 0 the warning; in **DS mode** `PM_GetBattery`'s high or low only, stored as 5
      or 1 (the C-Gear's DS icon had two frames, OK and low): 3 dots or the warning. One table (`sBatteryDots`) serves
      both. A 3DS runs DS and DSi games in its own DS/DSi firmware, which emulates the power chip; what it reports
      isn't documented in the SDKs, so expect the same two (DS mode) or six (DSi mode) values. The game's own low
      battery callback runs at 2 or less (`GetIsShouldUICallback`); in the hack it leaves the C-Gear on. Cost: the
      bars' copies grew about 0x60 each (now overlays 82 0x3f00, 84 0x3480, 85 0x3ba0 from 0x3b40), and Home's empty
      `CGearSw_UpdateClock` took overlay 79 from 0x4400 to 0x4300, so the arena grew (with the info bar's change,
      below) from 0x3a00 to 0x3de0. **Proof** (py-desmume, which runs DS mode only: its level was 5; the level forced
      in RAM, `SystemUI`'s `batteryLevel`, every frame): levels 5 to 0 on Home (`prep_battery_levels_home.png`), Party
      with 3 (`prep_battery_party_3dots.png`), DexNav with 1, Pocket with the warning; a change shows within 3 frames;
      seven page changes frame by frame with every state (Home to Party, DexNav, Map, Pocket, Home, Map, Home): 0
      status bar pixels outside the time's canvas and 0 bezel corner pixels changed.
    - **Save and options swapped:** the save button (power, `ACTOR_POWER`, its own icon) is at the left side's bottom
      (19, 121) and the options (`ACTOR_OPTIONS`, the plain circle) at the right side's (236, 121); their touch areas
      (`sCGearSwButtonRects`) and actors (`sActorData`) moved, nothing else (the trainer card and follower on the left,
      edit and help on the right, stay).
    - **Cost:** overlay 79 0x4320 to 0x43a0 (within the slot's 0x4420), the arena 0x80 smaller (0x3c60 to 0x3be0);
      overlays 82 0x3c80 and 84 0x3260 now.
    - **Proof (py-desmume, a copy of the save, the clock held at 23:20 by a hook on `RTC_GetCachedDateTime`):** outside
      the edit mode taps of the time, the icons and the date changed no pixel of the bar and not the byte; in it the
      time made "11:20" (byte 1), the date the letters the theme's highlight (byte 3), the icons the next shape (skin 0
      to 1, the byte kept); 0:05 showed 12:05, 13:07 1:07; with the bezel's colour set in RAM to each of the six and
      Home and DexNav made again, the letters took each theme's colour 13 on both (pink (216, 56, 112) on the fourth);
      the byte set in RAM reprinted the bar in the next update; ten tab changes among the five pages frame by frame
      with both settings on: 0 bezel and 0 status bar pixels changed on any frame, and Home's bar the same after; the
      options from (236, 121) and back; the save button at (19, 121) saved, and the exported save booted again showed
      "1:32" highlighted in pink (byte 3, the colour 4). Screenshots in `c-gear-templates/screenshots/`:
      `topbar_12hour.png`, `topbar_highlight.png`, `topbar_other_page.png` (Party), `home_buttons_swapped.png`.
    - **Pocket centred to the pixel** (the user's; before, rows and the block were centred to the 8 pixel grid, up to 4
      pixels off): the block between the art's status bar (opaque to y 25) and the pockets' bar (from y 144), y 26-143,
      and each row across the screen. Down, the block's top is (26 + 144 - 32 × rows) / 2, 37, 53 or 69, always 5
      under the 8 pixel grid since a row moves it 16: BG1 is scrolled 5 down (`LAYER_SHIFT`, as Party's slot frames),
      its cells' rows the grid's above. Across, a row is a sum of 64 and 40, so its left edge, 128 - width / 2, is on the
      grid or 4 pixels right of it (an odd number of short hexagons). One scroll can't serve both kinds of row, so the
      hexagons have **copies 4 pixels right**, made at build time by `cgear_pages.py` (`pocket_marks_packed`, the
      member's version 8) after the user's 120 by 32: the wide one in 9 cells at tile 15, the short one in 6 at 24, and
      the four columns where two copies meet in a row (the first's last 4 pixel columns beside the second's first 4:
      wide-wide, wide-short, short-wide, short-short) from 30. A row 4 off puts each slot's copy and then the meeting
      column over the cell it shares with the slot before (`CGearPocket_PutHexagon`). The copies cost **5 tiles** (the
      user's marks 9 to 14; the hexagons' flat middles and mirrored edges dedupe). A per-scanline BG1 scroll (HBlank)
      was the alternative: it needs an HBlank handler or HDMA on the sub engine, beside the field's own HBlank users,
      for what the tiles do with 5 characters and no runtime cost, so tiles. Everything else is placed from the slot's
      pixels: the icons' OBJs; a count's canvas is the 4 by 2 cells from the one under the text's first pixel (the
      hexagon's x 34 and its letters' y 13), the text printed at its offset in it (x 2 or 6, y 2), a Repel's steps
      the same on the bezel's BG; an icon past the OBJ rows is a canvas of 4 by 4 cells (3 by 4 before: in a row 4 off
      its art covers 4 columns), back from its art's last column so that on the grid it stays clear of a wide hexagon's
      steps (in a row 4 off only a wide one's own steps could share a column, and such a row holds at most four items,
      so its slots are never the page's 17th or 18th, the BG icons); the touch areas are the hexagons' pixels. The
      empty Free Space's two lines stay at y 76 (`EMPTY_TEXT_Y` now from the area: their letters' pixels, y 76-92,
      centred in y 26-143, 50 above and 51 below). The BG icons' 8 more characters came from the marks' budget (96 to
      88): Pocket still ends at 616 at its budgets. Overlay 84 0x3260 to 0x3380 (its end 0x022255c0, in the slot), the
      arena unchanged (0x3be0).
    - **Proof (py-desmume, a copy of the save, the Free Space set in RAM):** with the hexagon layer shown alone for a
      frame (the sub engine's DISPCNT), every row's left and right margins and the block's top and bottom margins
      measured, all equal: one row W S (77, 77; block 43, 43), two rows W W S W and W S S (13, 13 and 57, 57; 27, 27),
      three rows W W S W, W S S W and S S S S S (13, 25, 29 each side; 11, 11), W W S W, S×6 and S S (13, 9, 89), a
      second page's rows W S S S S, S×6, S S S (17, 9, 69) and the first's S W S S (37); every hexagon's pixels identical
      to its kind's elsewhere, so no seam at any of the four meeting columns; the counts' letters at the hexagon's x 35,
      y 13 in every wide one, on the grid or off, "x999" x 35-52 inside its canvas (28-59) off the grid; 17 and 18 key
      items (the 17th's and 18th's icons on the BG, off the grid and on it) at the same place in the hexagon; paging and
      Home, Party, DexNav and Map to Pocket and back frame by frame: 0 bezel pixels and 0 status bar pixels changed (the
      clock's minute aside), the first frame of Pocket already in its final places, the grid seen through the hexagons
      as before. Screenshots in `c-gear-templates/screenshots/`: `pocket_centred_one_row.png`, `_two_rows`,
      `_three_rows`, `_mixed`, `_second_page`, `_second_page_2`, `_x999`, `_17_keys`, `_18_keys`, `_empty`.
  - **The last polish round (2026-12-02, the user's):**
    - **The DexNav's cursor blended** over the grid as Party's frames and Pocket's hexagons are: BG1 (the cursor's
      layer) the first target, BG3 (the grid) the second, `PANEL_EVA`/`PANEL_EVB` (13 + 16); the icons (OBJs), the
      info bar, the ball, the method bar (BG0) and the art and its text (BG2) aren't first targets, so they stay
      solid. `CGearPages_SetBlend` sets it on every page but Map (`pages->shown != CGEAR_PAGE_MAP`), so the
      loading screen's VBlank turns it off and the event darkening gives it back as for Party. The off
      `SEE_THROUGH_ART` prototype now reaches only Map.
    - **The method remembered is the user's choice** (`CGearSettings`' `dexnavMethod`, the method plus one with
      `SETTING_SPECIAL`): only a touch of a method or the star changes it (`CGearDexnav_ShowMethod`), also a touch of
      the method already shown when it was shown in place of another choice (on a water-only route the Surf shown for
      a Grass choice: touching it makes Surf the choice). Entering an area (`CGearDexnav_ChooseMethod`, from the page's
      start and its 30-frame zone check): the choice if it has Pokémon here; else its plain method (the special one
      is part of the choice: Rustling chosen, a grass area without it shows Grass, and Rustling again where it is);
      else the first method that has, **without changing the choice**. The old code also only saved on a touch, but
      a touch of the shown method did nothing, and a special choice unavailable went to the first method, not its
      own plain one; the user's "back on grass it stays on Surf" wasn't reproduced from the code (it follows a Surf
      choice, which now is what the user asked: Surf chosen stays Surf wherever there's water).
    - **The info bar's ball 2 lower** (`BALL_Y` 3 to 5 in its 2 by 3 cell canvas on the bezel's BG): y 29-44, its
      art's rows y 31-42 in the middle of the bar's light band (y 26-46).
    - **The time centred** in the slot "23:20" fills (letters x 40-61): `CGearBars_PrintClock` prints from
      `(TIME_TEXT_X * 2 + TIME_SLOT_WIDTH - width) / 2` (`TIME_SLOT_WIDTH` 22, the small font's width of "23:20"), so
      "23:20" keeps its pixels, "9:05" is at x 42-58 and "1:32" at 43-58 (the middles 50 and 50.5, the slot's 50.5).
      **The hour is unpadded in 24 hours too** ("9:05", not "09:05", as the user wrote it). One function prints the
      clock for every page, Home's copy and the page change's copy, so all show it the same. Unsigned arithmetic and
      one modulo for 12 hours (`(hour + 11) % 12 + 1`) kept overlay 79 at 0x43a0: the first spelling (a signed
      halving and the old `if`) put its constructors' end 8 bytes past 0x...f80 and the overlay at 0x43c0, the arena
      0x20 smaller. The edit mode's touch areas are unchanged.
    - **The DexNav art again** (`C-Gear-DexNav.png`, one pixel: x 71, y 176 from colour 6 to 7, and palette entry 10,
      unused, changed): 84 of 272 tiles, one palette.
    - **Party: status conditions** (the coordinator's item 6): poison, burn, paralysis, sleep, freeze and fainted
      (HP 0) show the party list's badge (`ARCID_APP_MENU_COMMON`'s status icons, 32 by 8, indexed by
      `AppMenuCommon_GetStatusIcon`, the summary's mapping, the party list's in its own switch) **in place of the level**, prestige or not, at the slot's (14, 28) (16 before round 6): its six rows of art (y 28-33) on the
      level's letters (27-33), its left column on theirs (x 17); the HP stays. The badge is BG tiles drawn on the
      prestige level's canvas (bezel BG, the slot's 5 by 2 cells), read once at the page's start (the char file
      kept, 1 KB of the page's heap). That canvas's palette row is `CGEAR_PAGE_ROW_PARTY_CONDITIONS` (the DexNav's
      balls' row 3, free on Party): the badges' colours with the prestige level's gold and black copied into their
      free entries 1 and 4 (`PRESTIGE_COLOR`), so neither a badge nor a level ever changes a cell's row. With a row
      of its own a new badge first showed as a black box for 4 frames (its characters land at once, the cells' new
      row only with the queued screen), py-desmume; with the shared row the level and the badge change in the same
      frame both ways. The condition is part of the slot's compared state, so the 30-update refresh redraws it.
      Overlay 82 0x3cc0 to 0x3d80 (in the slot), the arena unchanged.
    - **Cost:** overlay 79 0x43a0 (unchanged, 0x80 under the 0x4420 ceiling), 82 0x3c80 to 0x3d80 (the blend and
      the method 0x40, Party 0xc0), 84 0x3380 to 0x33a0 (its copy of the bars and pages), the arena 0x3be0 unchanged.
    - **Proof (py-desmume, a copy of the save, booted fresh):** the cursor over the grid's lines with the icon solid
      (`final_dexnav_cursor_blend.png`); the ball's art y 31-42 against the bar's y 26-46
      (`final_dexnav_ball_centred.png`); the method with the lists set in RAM as `CGearDexnav_ChooseMethod` starts
      (entering by leaving the page and by the 30-frame zone check): Grass chosen (byte 1), water only Surf (byte 1),
      grass only Grass, both Grass; Surf chosen (byte 3): grass only Grass, both Surf, water Surf; Grass chosen, on
      water only the shown Surf touched: byte 3; Grass and the star (17): water only Surf, both Rustling, no Rustling
      Grass (byte 17 throughout); Fishing chosen on Route 4 (byte 4), saved with the save button, the exported save
      booted again: byte 4 and Fishing shown (`final_dexnav_method_*.png`). The time: letters x 40-61 ("23:20"), 42-58
      ("9:05"), 43-58 ("1:32", 12 hours) on Home and Party (`final_clock_*.png`), and twelve tab changes frame by
      frame with 1:32 and 9:05: 0 status bar pixels changed on any frame. Party: all six badges (PSN, BRN, PAR, SLP,
      FRZ, FNT; `final_party_status.png`), a cleared status (badge to Lv.24), a new one (Lv.24 to BRN) and a prestige
      level to BRN, each in one frame; Lv.107 in gold as before (`final_party_prestige.png`).
  - **No wireless left on the C-Gear:** in the hack's build the beacons' colors and notices, the call and intrusion
    alerts (`CGearSw_SetAlert`, `ShowAlert`, `UpdateAlert`, `UpdateIntrudeAlert`, `UpdateCallAlert`, `UpdateNotices`,
    `IsCalled`), the communication's darkening (`SetCommDark`, `ClearCommDark`), the sleep callbacks, the touch lock
    without beacons and the exported `CGearSw_IsStartingTvt`/`StopRinging` (and their call in `fieldmap_event.c`) are
    gone; the plain build keeps them.

- **No question on Continue:** `StartMenu_Continue` (`src/ov162/startmenu.c`) starts the C-Gear as Yes did whenever
  the save has it on, without asking, whatever the console's wireless setting (it uses no wireless). Aspertia's
  C-Gear scene (`aspertia_city.s`) no longer checks the setting either, so it powers the C-Gear on with wireless off;
  the Pokémon Centers' wireless rooms still check it.
- **No networking, always lit:** `GSYS_CanBootGameComm` (`src/system/game_system.c`) is always FALSE, so "on" never
  starts the beacon search or the Entralink's connection, and `CGearSw_SetCommDark` is gone (with its call in
  `CGearSw_SetActive`), so the C-Gear doesn't dim for the missing connection (it still dims while an event runs, as the original does). Nothing turns it
  off any more: not a low battery (`GSYS_UICallback`), the ending (`event_game_clear.c`), nor scripts
  (`FieldSubscreenDisable`, used by the Royal Unova, the Battle Subway's wireless multi and the Pokémon Center's
  wireless rooms). The Royal Unova (`castelia_city_11.s`) no longer asks to turn it off. With the C-Gear on, closing
  the lid sleeps (`GSYS_SleepCheckCallback`).
- **The final wireless pass, round 1 (2026-12-08):** `CGearSw_EventMain` (`src/ov079/c_gear_sw.c`) no longer has the
  IR marker's case (`CallIRC`; no marker has the action), and the IR menu, the wireless group menu, the Funfest mission
  display, the link's players on the field, the beacons' sending and searching, the IR and beacon deliveries and the
  title menu's Mystery Gift, Game Sync Settings and Nintendo WFC Settings are gone or stubs; the boot no longer starts
  the Wi-Fi library or makes its 40 KB heap (`src/system/main.c`). What was cut, the keep-list with its evidence and how
  to restore: `design/wireless-shells.md`, "The final pass, round 1".
- **The final wireless pass, round 2 (2026-12-08):** the wireless libraries in ARM9 main (DWC's Wi-Fi setup and
  backup, the NVRAM, WM, the game's network `src/gfl/net*.c` and its icon `wm_icon.c`, `src/system/wih_dwc.c`) are
  stubs that return what the originals do with no network (`GFL_NetIsInitialized` FALSE and so on), kept only for
  what the wireless overlays link to; the hack's hiding of the wireless icon in `WmIcon_WriteOam` is gone with it (the
  icon is never made). The Multi Train no longer asks about a friend (`global_10330.s`), the musical's desk for
  friends runs the solo musical (`global_10450.s`), and their link code (`ov012/bsubway_comm.c`,
  `scrcmd_musical.c`'s `MusicalComm` 10-20) and the beacons' receiving in main are gone. What was cut, the keep-list
  and how to restore: `design/wireless-shells.md`, "The final pass, round 2".
- **The info bar without wireless (2026-12-06):** the bar along the top of the field menu's touch screen (the vanilla X
  menu; X opens it with or without the C-Gear) had the clock, three wireless lamps (IR,
  ONLINE for Wi-Fi, WIRELESS for DS wireless and the C-Gear's beacons) and the battery. It is `InfoWin`
  (`src/system/infowin.c`), which the battle's touch screen, dowsing and the Pokéwood briefing show too: in hack builds
  `InfoWin_Init` draws only the clock and the battery and `InfoWin_Update` reads no network state, so the lamps' places
  keep the bar's blank tiles everywhere it shows. Main 0x2e0 smaller (the arena 0x3a00 to 0x3ce0). py-desmume: the X
  menu with the clock and the battery only (`prep_xmenu_no_indicators.png`).
- **Five markers that open apps:** red the Pokédex, yellow the bag, blue the party, green the Medal Box (the DexNav
  until 2026-12-05, which has its page; the user's `Medals-label.png` its label, updated 2026-12-06 with `cgear_sprites.py label green` in all ten skins) and purple the Town Map
  (`sMarkerActions`, `ACTION_MEDAL_BOX` opens `FIELD_APP_MEDALBOX` as the Y button's shortcut does, usable once the
  Medal Box is in the bag). Each opens one of the field's apps as a Y shortcut does, through
  `PaperWhite2_CGearEvent_Create` (`src/paperwhite2/ov012/paperwhite2_cgear_event.c`), which then does what the app
  chose, as the field menu does (a field move from the party, an item's event from the bag). A marker whose app isn't
  had yet (`PaperWhite2_CGearEvent_CanOpen`: the Pokédex, a Pokémon, the Medal Box, the Town Map; no bag in the Black
  Tower and White Treehollow) plays the refused sound. `MARKER_COUNT` and `LAMP_COUNT` are 5: the green and purple
  markers are palette rows 7 and 8 of `14.pal`/`15.pal` (`sMarkerPalettes`; color 13 is the lamp), with cells 63-68
  and animations 32-37 of `17.ncer`/`18.nanr` (`sMarkerBaseAnims`, `sMarkerEditAnims`, `sMarkerTouchAnims`), and
  their places in two of `CGearSettings`' unused bytes (`extraColors`, the place plus one, so a save without them
  gives them their defaults beside the others, `CGearSw_GetFreeMarkerPos`). Without communication every lamp blinks
  slowly in its own dark color (`sIdleLampPalettes`; `13.pal` rows 11 and 12 are the new dark green and purple).
  `tools/paperwhite2/nitro_cells.py` reads and writes the cell and animation files, adding at their ends.
- **Markers that can't be used look it:** every 30 frames (`CGearSw_UpdateUsable`) a marker whose app can't be opened
  now shows its label's light and middle colors one step darker (10 and 11 take 11 and 12's), and its lamp stays
  unlit; the colors come back once it can. Not while the screen darkens for an event, whose palettes it would light.
- **More places:** `MARKER_POS_COUNT` is 48: after the original 42, the middle (128, 96), the two inner rings at its
  sides, where the log's rectangle was, and the outer ring at the bottom left, where the survey button was.
- **Power saves, help changes the background:** the power button (the user's save icon in `16.png`) saves as the
  field menu's Save does, through the same event (`ACTION_SAVE`, `FIELD_APP_SAVE`), and is hidden
  where the menu has no Save (the Union Room, the Royal Unova, a forced season sync; `saveUsable`, also through the
  panels' reveal at start-up since 2026-12-21). The field menu is what dims the
  field and shows the arrow to the touch screen (`FieldSubscreen_LoadBackdrop`, from `FieldMenu_Update`), so the event
  does it before saving. Saving's No changed the touch screen to the field menu, which it came from in the original and
  which dims the field again, so the event changed it back to the C-Gear; that showed the field menu for 7 frames
  between two fades. Since 2026-12-06 the report goes back to the screen it was opened from (`EventSaveWork`'s
  `openedFrom`, `src/ov012/report_event.c`: the field menu from the field menu, the C-Gear from Home), and the event
  only undoes the dimming as a cancelled menu does (`FieldSubscreen_ResumeField`); before 2026-11, the field stayed dim
  after a No until another menu closed. py-desmume, every distinct frame of No and of Yes through the saved message:
  report, black, the C-Gear, no field menu (its red close button looked for in each; `prep_save_home_no.png`,
  `prep_save_home_yes.png`). Help cycles the
  background pictures (below). The survey and the log are gone, and editing moves the markers and changes the
  colors. The title strip, which cycled the skins (the markers' shapes, `TOUCH_SKIN`, its rect y 10-26, x 102-154),
  was under the status bar; since 2026-12-01 the status bar is its place, only in the edit mode
  (`CGearSw_GetTouchedButton`): there a touch cycles the shapes as the strip did and no longer recolours the ring
  behind the bar; outside the edit mode it does nothing (py-desmume: five touches cycled the five shapes and back, the
  ring behind the bar kept its colour, a ring below it still changed). Since 2026-12-02 only the status icons' part
  (y 0-23, x 79-176) does; the time's and the date's parts toggle the status bar's settings (below, "The status bar's
  settings").
- **Background pictures:** what downloaded C-Gear skins were (a `.cgb` file is one: 255 tiles, a palette and a screen,
  `CGearPictureSave`), shown on the same background layer, blended over the rings. They are indexed PNGs in
  `res/paperwhite2/cgear_pictures/`, in `pictures.json`'s order, which `tools/paperwhite2/cgear_pictures.py` imports
  (a `.cgb`, or any 256 by 192 PNG, reduced to 15 colors and 255 distinct tiles) and packs as members 31 on of the
  C-Gear's archive (`a/2/8/7`, `HACK_ARCHIVE_MEMBERS`). Help shows the next of none and them
  (`CGearSw_ShowPicture`, the count read from the archive), kept in `CGearSettings`' unused bytes (`picture`); the
  save's own downloaded skin isn't shown. The editor's C-Gear Pictures page imports, orders and removes them. The
  original's circles of the buttons and the clock were semi-transparent objects, which the picture's blend made show
  the rings through; their objects in `17.ncer` (cells 22-27 and 48-51) are now opaque, the same without a picture,
  when nothing blends. The markers' bases and lamps stay semi-transparent, as the original's. None turns the blend
  off again. The help button's icon is the user's skins icon. A change while the C-Gear shows is read at the touch and
  lands whole in the next VBlank (`CGearSw_LoadQueuedPicture`, from `CGearSw_VBlankTask`, before the palette fade's
  transfer, which carries its colors): loaded at once, its characters, palette, screen and blend each landed
  mid-frame, so the new characters showed over the old screen for some lines and the picture came in torn for a
  frame. When the C-Gear starts, the picture still loads at once, under the black screen.
- **The date:** the right-hand circle shows the month above the day in the clock's digits (`ACTOR_DATE_DIGIT`,
  four actors, set by `CGearSw_UpdateClock`).
- **No survey button or log:** their actors (`ACTOR_RADAR`, `ACTOR_LOGO` and `ACTOR_NOTICE`) are kept off the screen,
  since the original shows and hides them in many places, and the log's rectangle is gone from the ring screen
  (`res/graphics/c_gear/11.nscr`, rows 10-13, columns 9-22, which now hold the rings' tiles from `10.nscr`, the
  off screen, in the on screen's palette).
- **The battery under the clock:** the battery actor is at the clock's (48, 22), in front of it, and its icon shows in
  the clock circle's empty 16 by 8 slot under the digits (the US clock has no AM/PM there). Its cells (31-37 of
  `res/graphics/c_gear/17.ncer`, used by nothing else) keep only the icon: their second object, the circle, is cut
  (count 1, bounds -8..7 by 5..12). The right-hand circle stays as a new actor, `ACTOR_RIGHT_CIRCLE`, showing the clock's
  colonless frame, which is the bare circle (the DS's wireless icon would show there, `GFL_NetMoveIcon(200, 10)`;
  since the final wireless pass's round 2 it is never made).
  Since the pages (2026-11-30) the clock, the date and the battery actors are off the screen, and since 2026-12-06
  `CGearSw_UpdateClock` does nothing in hack builds (no battery read for them); the battery is the status bar's dots
  (Pages, "The battery").
- **The left buttons' icons (2026-12-02):** the user's `TrainerID.png`, `Follower.png` and `Settings.png` (16 by
  16) on the trainer card (19, 70), follower (15, 96) and options (236, 121) buttons, built as the right ones are: the
  icon's tiles at the end of `res/graphics/c_gear/16.png` (384-387, 388-391, 392-395), a cell of the icon over the
  buttons' circle (`17.ncer` 69, 71, 73, palette row 0) and its pressed cell (70, 72, 74, the same objects in row 1,
  the pressed palette, as the right buttons' 25-27 are), animations 38-43 of `18.nanr` (`ANIM_*_BUTTON` and
  `_PRESSED` in `c_gear_sw.c`). The icons were in row 0's colours (1-3) already, so their indices stayed; no colour was
  approximated. `cgear_sprites.py button NAME --png PNG [--write]` puts any button's icon in (the editor's Graphics &
  Palettes → C-Gear page does it with previews). Overlay 79 0x43c0 (+0x20, one more ternary), the arena 0x3bc0.
  Proof (py-desmume, booted fresh, a copy of the save): Home with the three icons, each button's pressed frame in the
  pressed row, the trainer card and the options opened from them, and Home in the girl's palette
  (`c-gear-templates/screenshots/home_icons.png`, `home_icons_girl.png`, `home_icons_pressed_follower.png`).
- **Sprite art:** `tools/paperwhite2/cgear_sprites.py export DIR` writes each object of the C-Gear's cells as its own
  PNG, as it shows (the sheets store an object's tiles in a row, so small ones are scrambled in `16.png` and the
  skins' `19-28.png`), named by what it is and its first tile, with previews of the whole cells; `import DIR` puts the
  edited ones back. Only palette indices count, and a piece keeps its size.
- **The markers' labels:** each marker is a 32 by 32 shape, one for each skin (five for each gender), under a label
  that is the same in all ten skin sheets. Each sheet of `19-28.png` is 60 tiles: the shape in 0-15, the red label
  48 by 16 in 16-27 (a 32 by 16 and a 16 by 16 object), then the yellow, blue, green and purple labels 32 by 16 at 28,
  36, 44 and 52, with `29.ncer`'s cells 1-5 and `30.nanr`'s animations 0-4 to match. The touch screen's sprites have
  16 KB (`FIELDMAP_VRAM_CONFIG`) and the C-Gear uses about 14 KB, so only the red label is 48 wide. The tool exports
  the labels once (`labels/red.png` and so on) and imports them into every skin; a label's own colors are 10-12
  (1-3 are the base ring's, which follow the ring's color, and the import says so). Since 2026-12-05 `cgear_sprites.py
  label NAME --png PNG [--preview DIR] [--write]` puts one label into every skin, its colours matched to the label's
  row as a button's icon is, and the editor's C-Gear tab imports them (**Home marker labels**: `cgear_import.py`'s
  `label_red` ... `label_purple`; Restore takes only that label from the last commit's `19.png`). The green label is
  the user's `Medals-label.png` (tiles 44-51; every colour the row's 9-11, none approximated).

### Join Avenue

The plan and research: `docs/paperwhite2/design/join-avenue.md`. Its tables are in `res/field/join_avenue/`
(`tools/data/join_avenue_data.py`). The user's owners are the people's table's rows of type 8; each day one who isn't
on the avenue yet joins the visitors first (`PaperWhite2_JoinAvenue_AddOwner`, `src/paperwhite2/ov137/
paperwhite2_join_avenue.c`, from `ResortField_AddInitialEntries`), making room by sending one visitor away when the
list is full; the Nursery's comes after unlock 6. `PaperWhite2_ResortSys_MakeEntryFromRow` (`resort_sys.c`) makes
an entry from a given row. The visitors' menus offer Invite only to owners, while a lot is free, and Recommend only
to the others (`GetValue 100`, `JOIN_AVENUE_VALUE_IS_OWNER`); no one is recruited, so no owner is ever replaced.
The intro no longer warns that the avenue's name and greeting may be sent to other players (`join_avenue.s`).
The tutorial's first person, whom the guide asks the player to invite, is the first owner who can arrive
(`PaperWhite2_JoinAvenue_GetArrivingOwnerRow`, from `ResortSys_AddEntryOrRecord`), with the shop they want, in place of
Janus (the type-0 row, who opened the shop the player's profile wanted); the entry keeps the tutorial's kind, so its
script (`Script_13`, chosen by kind and gender from table 0) still moves the tutorial on. The daily owners then come in
the table's order; Flora (Flower Shop) is first. Daily entries start only once the avenue is open, so no daily owner
can take the tutorial's.
The guide's tip after the first recommendation (turn on the C-Gear, try the Union Room and the GTS) now says people
who dream of opening a shop will come by (`join_avenue.txt`). The office assistant's help (`join_avenue_2.txt`,
`join_avenue_2.s`) describes the avenue as it is: owners to invite, everyone else to recommend to, visitors each day
and owners one a day; "What does recruit mean?" is gone, the manager's advice to recruit is advice on recommending,
and the Nursery's news says its owner will come by.

No one comes by wireless or online: `JoinAvenue_MergeExisting` (`src/system/join_avenue_savedata.c`), through which
`JoinAvenue_Add` and `JoinAvenue_AddStepwise` both go, turns away the people met (Pass By, the Union Room, Infrared,
Random Matchups, GTS Negotiations) and the entries of source kinds 0 and 1 (the GTS and Game Sync); the avenue's own
(kinds 2 to 5) come as before.

**The owners' own lines**: `PaperWhite2_JoinAvenue_GetOwnLine`, from the start of `ResortSys_GetScriptValue`, answers
four of the scripts' questions with the owner's line from the people's table (`line_1` to `line_4`, keyed by trainer
ID), where it isn't the empty message: 120, talked to while waiting (`Script_9`); 5, their dream when invited, which
stays up under the "Make the person a resident" menu and so ends without a pause (`L_034B`); 59, their thanks once
invited; and 80, their welcome in their shop (`Script_3`). `{0100:0}` is their name in each. The eight placeholders
have lines of their own (`Global10685_Text_Owner*Line*`).

### Street chatter

The research and limits: `docs/paperwhite2/design/street-chatter.md`. Castelia's street crowds come from
`res/field/castelia_rush/` (archive a/1/8/3, `tools/data/castelia_rush_data.py`). The three streets (zones 32, 33 and
34) and the unused Tubeline Bridge entry show balloon lines from message 28 (`Wooooo!`) to 255 of
`res/text/script/global_10350.txt` (`msg_base` 28, `msg_count` 228), and the bank has empty messages up to 255 to fill
in. `CasteliaRushBalloons_FindLines` (`src/ov121/castelia_rush.c`, from `CasteliaRushBalloons_Init`) lists the range's
messages that aren't empty when the crowd starts, and `CasteliaRushBalloon_Show` picks one of them at random, so an
empty message is never shown, and a crowd whose range has none shows no balloons. To add a line, write it into an empty
message from 58 on; keep it to the balloon's one line of 64 pixels (the design note has the widths).

### HMs by learners

The HMs' field moves (Cut, Fly, Surf, Strength, Waterfall, Dive: HM01 to HM06, `TM_MOVE_LIST` in
`src/system/pml_item.c`) can be used by any party Pokémon, not an egg, that knows the move, or that can learn it by its
HM (the HMs' bits of its personal data, `canPkmLearnTM_Wrapper`) **while that HM is in the bag**
(`BagSave_GetExistingItemCount`). Fainted Pokémon can, as in the original. The Pokémon used is the first that knows
the move, otherwise the first that can learn it, and the messages and cut-in name and show it ("Keldeo used Surf!").
Everything else is the original's: the prompts, animations and messages.

**The bag gate** (the user's decision, 2026-11-08): White 2 checks no badges for field moves, and its progression
comes from when the player gets each HM and a Pokémon to teach it to. A learner without the HM in the bag would skip
that, so a Pokémon that only can learn the move uses it only while the HM is in the bag; one that knows the move works
as in the original, with no HM needed. The gate is in `PaperWhite2_FieldMoves_CanUseHM`, which everything below goes
through: the field's checks, the scripts, the party list's menu and the Town Map's Fly mode.

**The original's requirements.** White 2 checks no badges for field moves (there is no badge check anywhere in the
field-move code, the party list or the scripts). What it checks besides knowing the move, all kept:

| Move | Where it can be used (`CalcPlayerActionPossibilities`, `hm_event.c`'s checks, the scripts) |
| --- | --- |
| Cut | a Cut tree in front (`OBJ_CODE_108`, whose actor runs script 10004) |
| Fly | a zone that allows flying out (`GetZoneFlagsEnableFlyFrom`), and no partner with the player (`HMEvent_CheckPairFlag`) |
| Surf | water in front at the player's height (`CheckSurfHeightAllow`), not already surfing or cycling, no partner |
| Strength | a boulder in front that hasn't been moved (script 10000), or the Abyssal Ruins' place; once used, `EVENT_FLAG_0x0964` lets boulders move until the map changes |
| Waterfall | a waterfall in front while surfing (`CheckCanInteractWaterfall`), no partner |
| Dive | a dive spot (`GetAbyssalRuinsDiveZoneID`), no partner |

All of them also need a normal zone (`IsZoneNormal`) and no forced season sync.

**The shared answer** is `PaperWhite2_FieldMoves_FindUser` (`src/paperwhite2/main/paperwhite2_field_moves.c`,
`include/paperwhite2/field_moves.h`), in ARM9 main for the field, the scripts and the party list:

- **The field's checks:** `GameData_FindPartyPkmByMove` (`src/ov036/fieldmap_event.c`), which decides whether facing
  water starts the Surf script and swimming into a waterfall climbs it, returns `FindUser`'s slot.
- **The scripts:** the HMs' global scripts (`res/field/scripts/global_10000.s`: the boulder, the water, the tree, the
  waterfall and the dive spot, both the check and the "used" message's slot) use the new command
  `PartyFieldMoveUser result, move` (0x2f6, `Scrcmd_PaperWhite2_PartyFieldMoveUser`,
  `src/paperwhite2/ov012/paperwhite2_field_moves_field.c`) where they used `PokePartyHasMoveAny`. That command keeps
  its meaning, a Pokémon that knows the move, for the other scripts that ask (Driftveil City's request for a Pokémon
  that knows a TM's move, Clay Tunnel's Rock Smash, Humilau City's Surf fan).
- **The party list: FIELD MOVES** (as in X and Y). A Pokémon's menu has FIELD MOVES (`POKELIST_MENU_FIELD_MOVES`, 32,
  `BtlMain11_Text_FieldMoves`, the last message of `res/text/system/btl_main_11.txt`) under POKÉDEX, or under SUMMARY
  where POKÉDEX isn't shown, in place of the original's field moves, and only when the Pokémon has a move for it
  (`PaperWhite2_PokeList_HasFieldMoves`). It opens a second menu, with "Do what with Keldeo?" kept, of the moves it
  knows that the original lists outside battle (Cut to Dive, Flash, Teleport, Dig, Sweet Scent, Chatter, Milk Drink,
  Softboiled: `PokeList_GetHMResult`), then the HMs it can learn and doesn't know
  (`src/paperwhite2/ov165/paperwhite2_pokelist_field_moves.c`), named and colored as known ones, and CANCEL
  (`POKELIST_MENU_FIELD_MOVES_BACK`, 33, `BtlMain11_Text_Cancel`, the return arrow), which B picks and which goes back
  to the Pokémon's menu. The screen stays dimmed between the two menus, as for ITEM's. Picking a move does what
  picking it in the original's menu does (`PokeList_DoMenuItem`, the same checks and messages, Fly's map). The learnable
  HMs' items are 26 to 31, the HM's number from 0 (`POKELIST_MENU_LEARNABLE_HM`), after the original's 0-23 and its
  waiting value 0x19. The menu holds 8 items, the bottom screen's height, so with CANCEL a Pokémon that knows four
  field moves has room for 3 learnable HMs: when they don't fit, the ones usable where the player stands come first,
  then the rest by HM number, and the others are left out (they still work from the field's prompts). The Pokémon's
  own menu has at most 6 items (SUMMARY, POKÉDEX, FIELD MOVES, SWITCH, ITEM or MAIL, QUIT).
- **Fly from the Town Map:** the Town Map opened from the bag, the Y button or the C-Gear's map marker opens in its
  Fly mode ("Fly to where?") when `PaperWhite2_FieldMoves_FindFlyUser` finds a Pokémon for Fly and Fly can be used
  here (`CheckAllowHMEvent`), else as the view it was; a place picked flies there as the party's Fly does, with the
  same record (`FieldAppCall_CreateTownMapParam`, `FieldAppCall_GetTownMapResult`,
  `src/ov012/event_field_proclink.c`). The bag's, the shortcut's and the C-Gear's events already run a field move
  that an app hands back.

Tested in DeSmuME on the user's save (no Pokémon knows an HM), before the bag gate: Pignite, Keldeo and Zekrom list Strength; Cut, Surf,
Strength; Cut, Fly, Strength; Zekrom's Fly from the party flies; the C-Gear's map and the bag's Town Map fly to a
picked town, and show the plain map indoors or with no Pokémon for Fly; facing Undella Town's deep water offers Surf
and "Keldeo used Surf!"; the tree and boulder scripts run on a learner ("Keldeo used Cut!", "Oinkums used
Strength!") and refuse when only an egg could; a Keldeo knowing Flash, Dig and Teleport lists only Cut of its three
learnable HMs. Waterfall and Dive go through the same checks but weren't reached.

Tested again with the bag gate and FIELD MOVES (2026-11-08, the user's save, the bag's HMs changed in RAM): with
HM01 and HM04 in the bag, Keldeo's FIELD MOVES lists Cut and Strength and Zekrom's Cut and Strength (no Surf, no
Fly); with HM02 and HM03 too, Cut, Surf, Strength and Cut, Fly, Strength; Klink, with no field move, has no FIELD
MOVES; B in the field moves' menu goes back to the Pokémon's menu, and B again closes it; Zekrom's Fly from it opens
the map and flies to Castelia City; the C-Gear's map opens as the plain view without HM02 and as "Fly to where?" with
it; facing Undella Town's water offers Surf with HM03 ("Keldeo used Surf!" cut-in) and does nothing without it, as
the original does with no Pokémon for Surf; a Swinub given Sweet Scent and Dig lists Sweet Scent, Dig, Strength, and
Sweet Scent closes the party into its effect while Dig says "You can't use that here." and returns to the party; a
Keldeo knowing Flash, Dig, Teleport and Sweet Scent with all six HMs fills the menu: those four, Cut, Surf (usable
there, on the shore), Strength, CANCEL. The tree, boulder, waterfall and dive scripts weren't run again; they ask the
same `FindUser` as the Surf script, which was.

**Memory.** About 0.6 KB: the helper in main, the command and Town Map check in overlay 12, the menu's in overlay
165, the hooks.

### Storage menu order

The PCs' "Someone's PC" menu (`global_10090.s`) lists Move Pokémon, Move Items, Deposit Pokémon, Withdraw Pokémon,
Battle Box (the user's order). The Battle Box stays: the Battle Subway lets the player battle with it.

### Name entry without the word filter

With wireless gone nothing typed reaches anyone else, so the name entry (`src/ov280/name_input.c`) no longer refuses
profane words or numbers of more than four digits (`ProfWord_Check`, `ProfWord_HasManyDigits`), and its
word lists and their overlay (281) are no longer loaded. This covers every
name: the player's, Pokémon's, the rival's, the Join Avenue's and its greeting.

### Pokédex

The plan: `docs/paperwhite2/design/pokedex.md`. **Step 1, the engines swapped on the Info page** (no visible change):
the detail screen (`src/ov298/pokedex_detail.c`) shows the main engine, the only one with 3D, on the top screen while
the Info page runs (`GX_DISP_SELECT_MAIN_SUB`), and on the bottom on Area, Cry and Forms as the original does. At a
page change between them the touch bar is made again on BG 1 of the engine of the bottom screen
(`PokedexDetailTouchbar_SetBG`), the screens swap in the VBlank, and the hidden head bar moves to the other engine's
BG (`PokedexDetailHeadbar_SetBG`) before the new page shows it. The Info page draws its two entries and its language
buttons on the swapped engines (`pokedex_detail_info.c`, three checks in `src/ov296/pokedex_info.c`). The VRAM for
every page (`pokedex_detail_graphic.c`): main OBJ E (64 KB), sub OBJ D (128 KB, the Info page's bottom needs about
30 KB), textures B, texture palettes F (one slot); main and sub BG A and C as before. About 640 bytes of ov298.

**Step 2, the new Info page** (`src/paperwhite2/ov298/paperwhite2_pokedex_info{,_panels}.c`, `include/paperwhite2/pokedex_info.h`;
`pokedex_detail_info.c` keeps the original page outside `PAPERWHITE2` and points `POKEDEX_DETAIL_INFO_PROC_FUNCS` at the
hack's). **Top** (main engine): overlay 296's entry (`PokedexInfo`, engine 0) with its text on BG 1 beside the head bar,
its panels on BG 2 and its grid on BG 3, and no still sprite (`PokedexInfo_IsDetailTop`); the battle's animated sprite
(MCSS) on BG 0 in 3D, which the page turns on at its start and off at its end. **Facing** (2026-11-11): the front is
mirrored by a negative X scale, as the trade's sprites (`Poketrade3D_AddPokemonMcss`; `MCSS_DrawQuad` mirrors each
quad and its texture for it), so that it faces right, into the page, as the original page's flat sprite does, except a
species whose personal `PERSONAL_NO_FLIP` is set (as the original's sprite actor); the back isn't mirrored, as it
already faces right. Every front the page adds (`PokedexInfoPage_AddSprite`: the first, Form, Shiny, Turn, another
Pokémon) goes through that check, with the shown form's own personal data (`PML_PersonalGetParamSingle(species,
form, ...)`; the forms with personal files of their own have their own flag, `asymmetric` in
`res/pokemon/*/form_N.json`). Vanilla's data sets it for Keldeo's Resolute Form, Shaymin's Sky Forme, Wash Rotom,
Snowy Castform, Black and White Kyurem and Meloetta's Pirouette Forme, so those face left, unmirrored, as the original
page's flat sprite of them does (checked 2026-11-11: Keldeo's Ordinary Form and Shaymin's Land Forme mirrored, their
other forms not). **The sprite's place**: x 50 less the bin file's offsetX (plus it when mirrored), as the forms
page's; vertically, its visible pixels' middle on its first frame at y 72, the
original's still sprite's frame centre and the middle of the panel's track between its dashed rows (y 45-46 and
97-98; the grey stripe around them, y 33-100, is deeper above, and its middle, 67, looked high), from member 161 of `ARCID_POKEDEX_GRA` that `tools/paperwhite2/pokedex_sprites.py`
makes from `res/pokemon` at build time (a u8 for each battle sprite archive member, 15020 bytes, read by range at the
sprite's characters' number, so per form, sex and side: how far above its feet the middle is, measured as MCSS
assembles the first frame from the multi-cell, cell animations and the bin file's quads). Vanilla's own box in the bin
file (height and offsetY, which the egg hatching and the evolution centre by) is a few pixels off for some sprites and
64 for Chandelure, so it isn't used. Sprites taller than the stripe's 68 px (Kyurem 74, Zekrom 91) overlap it, 5 px more below than above.
**A new sprite** (Form, Shiny, Turn,
another Pokémon) is added beside the shown one (`SPRITE_CAPACITY` 2, each MCSS in its own 16 KB of texture VRAM), with
no TCB manager for the add, so that `MCSS_LoadTask` runs as a VBlank task in lines 192-200, before the 3D draws, as the
forms page loads its sprites (`PokedexDetailForm_LoadTurnedSprites`); the shown one stays drawn until the new one is
loaded (`MCSS_IsLoaded`, `src/system/mcss.c` under `PAPERWHITE2`), and is removed in the frame that first draws the
new one (`PokedexInfoPage_SwapSprite`). Before, the old one was removed and the new one added in its slot, its
characters written at once from the page's TCB manager, mid-frame and over the texture that the frame's 3D (the old
sprite's polygons, sent the frame before) was drawing, its palette a frame later and the sprite not drawn between:
Form's work before it (the entry, the panels) moved the write into the drawn frame, so it scrambled; Shiny's
characters are the same, and Turn's write came early in the VBlank. BG 1 fades with the page there, so the
head bar is shown at once and fades in and out with it, and slides out only once the screen is dark. The
top screen's fade (`PokedexDetailBlend`, brightness down) has no second targets (`plane2` none): BG 0's 3D takes no
brightness where it is over a second target, as the hardware blends a 3D pixel over one by its alpha whatever
BLDCNT's effect (as it does a translucent OBJ), so with the original's planes the sprite stayed whole as the screen
faded out, and vanished only as the page ended; the top screen has no translucent OBJ that needs one. The fade-in
waits for the sprite to load (`SEQ_FADE_IN` until `wk->mcss`), so that it shows with the rest, not a few frames late.
**Only the Info page** (2026-11-09): the touch bar's page tabs (Info, Area, Cry, Forms) are hidden, and so can't be
touched (`PokedexDetailTouchbar_CreateGeneral`), and Left and Right push no tab (`_UpdateGeneral`); the arrows, the
check, X and return stay. `PokedexDetail_StartPage` (`pokedex_detail.c`) starts the Info page whatever page the
caller (the list, the habitat list, the shortcuts, `POKEDEX_START_MAP` and the rest) or a page asked for. The old
Area, Cry and Forms pages are still built, unreachable. **Bottom** (sub
engine): the grid on BG 4, the bar of sub-pages and the panels drawn into two windows on BG 7 (palette 3, a table in
the panels' file until there is art), and on Stats the buttons Flavour, Turn, Cry, Form, Shiny and Abilities on BG 6
(`AppTaskMenuWin`, palettes 4 and 5, 9 by 3 tiles from tile row 3 at a 3-row pitch, shown 2 px higher, so a sixth
is y 142-165, off the touch bar; a change of sub-page or Pokémon makes the new buttons, prints them and loads their
characters before it frees the old ones, `PokedexInfoPage_ResetButtons`: freed first, the new characters went over
the old buttons', whose screen showed until the VBlank, so Matchups' Default showed pieces of Abilities for a frame
going to Stats), hidden when they can do nothing (Abilities until the species is caught, Flavour until then or
without another game's entry), the shown
ones stacked from the top in that order with no gaps (`PokedexInfoPage_GetButtonPlace` counts the shown ones before
a button, for its window and its touch). **The buttons' lift**: they are
tile-aligned windows on the art's BG, so a sub-page lifts them by scrolling BG 6 up (`sSubpageLift` beside
`sSubpageArt` in the panels' file: Stats 2 px, Matchups 3, the others 0), set with the art's screen in the same VBlank
(`PokedexInfoPanels_LoadArt`, `GFL_BGSysMoveBGReq`) and back to 0 as the page ends; the touches are checked that much
lower (`PokedexInfoPanels_GetLift`), and the sub-page's art is converted as many pixels lower (the art target's
`offset_y`, `docs/paperwhite2/art.md`) so it shows as drawn. The BG's screen is 256 by 256: its rows past 192, which
the lift shows at the bottom under the touch bar (y 168+, BG 5), are cleared with the art. The bar's and panels' text
(BG 7), the grid (BG 4) and the touch bar don't move. The sub-pages are Stats, Data, Moves, Evo, Area
and Matchups; the art draws the tab bar's six icons (centres x 48 to 208, 32 apart, `BAR_TAB_X`), and touching a
tab's column (y 0-17, x 32-223) switches to it. A sub-page without art shows a dark strip with its own name. The D-pad's
Left and Right step through the six sub-pages, wrapping (Moves keeps the set it showed last); L and R step through one
ring of the sub-pages and Moves' sets, wrapping: Stats, Data, Moves' Level Up, TM/HM, Tutor, Egg, Evo, Area, Matchups
(`PokedexInfoPage_Cycle`; back into Moves enters at Egg, forward at Level Up): the touch bar takes Left and Right no more while the page runs (`PokedexDetailTouchbar_SetDisabledKeys`, `pokedex_detail_touchbar.c`,
under `PAPERWHITE2`), and the page gives the keys back as it ends. The text is `res/text/system/pokedex_data.txt` (`TEXT_BANK_POKEDEX_DATA`). Every place is a constant at
the top of the two files.

**Flavour** (2026-11-11, `paperwhite2_pokedex_info_flavour.c`, `docs/paperwhite2/design/pokedex-flavour.md`): Stats'
first button cycles the entry's description through the other games' entries of the species and back to White 2's
own; Select now does what the Language button did (the Pokédex's other languages, where it has the entry in them),
and resets Flavour to White 2's entry, as does Flavour's own press to the game's language. Another Pokémon starts on
White 2's entry; another form keeps the shown game's. The entries come from the user's own ROMs at build time
(`tools/paperwhite2/dex_flavour.py`, and `dex_flavour_gb.py` for the Game Boy and GBA games:
`orig/dex_{red,blue,yellow}.gb`, `dex_{gold,silver,crystal}.gbc`, `dex_{ruby,sapphire,firered,leafgreen,emerald}.gba`,
`dex_{diamond,pearl,platinum,heartgold,soulsilver,black,white,black2}.nds`, each skipped when it isn't there; the old
games' entries found from Bulbasaur's, in the disassemblies' formats): only those that differ from White 2's
(`res/pokemon/*/data.json`; `same_entry`, case and punctuation aside, 95% alike), one per wording, in the games' order
of release (Red to Black 2), with a bit for each game sharing it; each fits the text window's 3 lines of 222 px in
font 0 (wrapped at its spaces), or else 5 lines of 222 px in font 1, the small font (the entry's flag), drawn 2 px
lower with its lines 9 px apart; one that fits neither is left out (none with all nineteen ROMs). With all of them:
3,541 entries (969 small), every species 1-649 has at least one, at most 13 (864,942 bytes,
`build/w2_us/paperwhite2/dex_flavour.bin`, never committed). They are `ARCID_POKEDEX_GRA`'s member 166
(`FLAVOUR_FILE`, format version 2 in its first word; `pokedex_evo.py` adds it, an empty one without the file), read by
range for the shown species (its two offsets, then its entries, a few KB at most). The page draws the entry into the
text window as its other text (`PokedexInfo_BeginOtherText`, as Abilities and Data's items), a small-font entry line
by line, again as the move panel or Area's map closes and for another form. **The version tab**: while another game's
entry shows (not on Data, an ability, the move panel or the map), the user's art
(`res/paperwhite2/pokedex_art/version_flavour.png`, member 167, `TAB_FILE`) shows at x 0-111, y 123-139 as four main
OBJs of 32 by 32 from x 0, y 120 (the party icons' cells), in main OBJ row 8, which nothing on the page uses, in front
of BGs 1-3; its label is on three OBJs of their own in front of those (both in one character resource, as the page's ClAct
character resources are few), in row 13 (Area's map has it only while open,
when the tab is hidden), with a palette of the shadow and 14 colours for the games (dex_flavour.py's `LABEL_PALETTE`
and `LABEL_COLORS`, `sGameColors` in the C file; a colour shared only by games whose names differ and which no label
puts side by side): the game's name, or the short names of the games sharing the entry 2 px apart ("HG SS",
"D P Pt B W"), in font 1, from x 11 or further left to end by x 89 (before the art's stripes). The label's characters
go to VRAM in the VBlank (`PokedexInfoFlavour_VBlank`) that shows the entry's text, with both rows' colours, the OBJs
shown or hidden in that VBlank's OAM (`PokedexInfoFlavour_ShowTab`, each frame from the page's state). **The form's
name** (2026-11-11): while White 2's own description shows (the species caught, not on Data, an ability, the move
panel or the map), the tab names the shown form in Black's label colour (14, the dark grey), the forms page's names
(`TEXT_BANK_POKEDEX_DETAIL_FORM`, from the species' message through `ARCID_FORM_NAME_TABLE`'s table of next forms, as
`pokedex_detail_form.c` and overlay 296's entry find them): "Land Forme", "Sky Forme", "Blue-Striped Form". Only for a
species of two forms or more whose first two forms' names differ, so not for Unown ("One form" for each), Arceus or
Genesect (the species' name for each), nor male and female looks, which the sex icon shows. The widest,
"Blue-Striped Form", is 78 px in font 1, exactly the label's room from x 11 to 89, so none is shortened. It changes
with Form, another Pokémon and Flavour, landing in the VBlank with the entry's text as the games' label does.
`dex_flavour.py template` (and `pokedex_templates.py`) writes the tab's canvas, a guide with its OBJs' and label's
regions, and references with the widest labels.

**Matchups** (shown once seen): the 18 attacking types in 3 rows of 6 (by slot, Fairy's last: see Fairy type), each
the game's type icon (`a/0/8/2` palette 0x21, chars 0x22+type or Fairy's 182, cells and animations 0x3d and 0x40 for the
1D 128 KB mapping) as a sub OBJ, semi-transparent so the page's fades darken it, with the multiplier against the shown form's
types under it in font 0 (`×0.5`, `×1.25`..., computed in 64ths, coloured by `sMatchupColors`: above
×1 the battle's light blue, below it its yellow, ×0 a light grey (148, 148, 148, slot 12), each with the panels' text's
light shadow, ×1 the panels' near-black). The icons use sub
OBJ palette rows 0-2 (the touch bar has 8-13); their 18 characters, palette and cells are loaded with the panels and
only shown or hidden by sub-page. Below the chart (y 141-164, lifted 3 px to centre them between the chart's panel and the touch bar), one
`AppTaskMenuWin` per distinct ability (the hidden one once
caught, the name in font 1 through a second `AppTaskMenuRes` when font 0's is wider than the button), the chosen one in
the cursor's palette; touching another chooses it and redraws the chart. The abilities' rules (immunities, Thick Fat,
Heatproof, Dry Skin, Filter and Solid Rock, Wonder Guard) are `sMatchupRules` in the panels' file. **The type chart**
is in ARM9 main (`src/paperwhite2/main/paperwhite2_type_chart.c`, `PaperWhite2_TypeChart`, `TYPE_CHART_SIZE` in
`include/paperwhite2/type_chart.h`), which `btl_calc.c` reads under `PAPERWHITE2` in place of its own
`data_ov167_021d7500` (289 bytes of main).

**The bottom screen's windows** (the bar and the content window on BG 7) go to VRAM in the VBlank: their map entries
to the screen buffer, loaded by `GFL_BGSysUpdate`, and their characters by the panels' VBlank task
(`PokedexInfoPanels_Transfer`, `_VBlank`), which runs before it in the same VBlank, with the OBJs' OAM. Loaded at once
(`BmpWin_Transfer`), the characters showed for the rest of the frame in the old map entries' palette row (Evo's balls,
drawn for row 12, in the panels' 3) and before the OBJs moved (Moves' icons, cursor and knob). Row 12 is the content
window's palette on Matchups (`sMatchupColors`) and Evo (the balls'): the panels load the
sub-page's colours into it in the same VBlank as the windows (`pendingPalette`), as it changes.

**Moves** (`paperwhite2_pokedex_info_moves.c` reads the sets, the panels' file draws them): a bar of the four sets
(Level Up, TM/HM, Tutor, Egg; font 1, from y 20) under the tab bar, drawn by the user's art (`ARCID_POKEDEX_GRA`
140-142, the target `pokedex_info_moves`, the tab strip and the sets' bar only, in sub palette row 8), then 5 rows the move relearner's size (22 px at a 24 px
pitch from y 41, centred between the sets' bar and the touch bar, slanted 6 px, still the code's grey placeholders
over the art, as is the scroll bar's track), each the move's type icon (an OBJ showing Matchups' characters through
`ClActor_SetImageProxy`), its name and the set's detail ("Lv. 22", "TM26"/"HM03", the tutor's town, a dash); the
relearner's cyan cursor and the Pokédex list's scroll knob (sub OBJ rows 3 and 4) on a track at x 240, y 45-155. Up and
Down move the cursor, stopping at the ends (the touch bar's Up and Down are the page's there, so the Pokémon changes by
touching the arrows); A or a touch on a row opens the move panel. **Until the species is caught** there is no list,
scroll bar or cursor, and the panel never opens: the sets' bar (its names still touched, L and R still stepping
through it) and "Learnset Unknown" (`PokedexData_Text_LearnsetUnknown`) in font 0, white with a dark shadow, centred
at x 128 and on y 100 (`MOVES_UNKNOWN_*`); Up and Down are the touch bar's then, and change the Pokémon. A touch held on the track (x 234-255) scrolls the
list to its place as the Pokédex list's bar does (`ScrollBar_GetValue`), the cursor keeping its row, and the open
panel shows the cursor's move as it lets go. The relearner's cursor is 1D 64 KB, the Pokédex's sub engine 128 KB, so its
characters and cells are converted by `tools/paperwhite2/obj_remap.py` into `ARCID_POKEDEX_GRA`'s new members 137
(characters), 138 (cells) and 139 (its animations, copied); its palette is `ARCID_MOVE_TUTOR`'s 5. The data: the
learnset, the machines' bits (`PML_ItemGetTMMoveID`), the tutors' bits with **the tutors' lists in ARM9 main**
(`src/paperwhite2/main/paperwhite2_move_tutors.c`, `include/paperwhite2/move_tutors.h`, the type tutor's 7 moves and
the four shard tutors' lists, written from `res/field/shops/move_tutors.json` by `tools/data/shop_data.py header`
into `paperwhite2/shops_config.h`, which `scrcmd_shop.c` reads under `PAPERWHITE2` instead of its own), and
archive 124's egg moves (by species). The tutors' towns, from the scripts that open them: `global_2280.s`'s Script_4
to 7, started by the events of driftveil_city_2, lentimas_town_2, humilau_city_2 and nacrene_city_8 (the shops 246 to
243 of `global_10110.s`); the Pledges and ultimate moves at the PWT (`pwt.json`), Draco Meteor in Opelucid City
(`opelucid_city_2.s`).

**The move panel** (`paperwhite2_pokedex_move_panel.c`): over the top screen's entry, x 9-248, y 33-181 (below the
head bar, rows 0-2, which it no longer touches), on main BG 1 in palette 6: its background is the user's art
(`ARCID_POKEDEX_GRA` 143-145, the target `pokedex_move_panel`), whose palette, tiles and screen are read into the work
as the page starts; as it opens, the art's palette goes to row 6, the tiles that the panel's area shows (45, those up
to the highest it uses: the sheet's PNG holds whole rows of 32) are allocated on BG 1, and the art's map entries of
tile rows 4-22 are put in the screen buffer, moved to those tiles and row 6, then its text's 4 windows over them
(name 18x2, left numbers 13x6, right 13x4, description 28x6 tiles, at tile rows 5, 9, 9 and 16). Before each move's
text is printed, each window's bitmap is filled with the art's tiles at its place (flips applied), so the art shows
behind the text; the text is in the art's colours (143.pal): the name white (6) with a near-black (4) shadow on the
art's dark header, the rest near-black (4) with a light grey (5) shadow. The text is 2 px down in its windows (10 px
lower than before the art), but the name 1 px: font 0's 15 px cells would lose their last row (the shadow of p, q, y)
in its 16 px window. BG 1 has 512 tiles, which the head bar (112) and the entry's windows (337) fill, so the entry's
windows, type icons and footprint are freed while it is open and made again as it closes (`PokedexInfo_FreeText`,
`PokedexInfo_RestoreText` in `src/ov296/pokedex_info.c`, under `PAPERWHITE2`): with the panel's windows (334) and the
art (45), about 20 tiles are left. A new art with more different tiles in the panel's area must stay within those.
BG 0 (the 3D sprite) is turned off while it is open. The type and category icons are main OBJs
(the menus' type icon palette in main OBJ rows 9-11), their characters loaded into a new place before the old are
freed. The rest of the top screen is dimmed (brightness on BG 0, 2, 3 and the backdrop) until it closes, and the head bar,
on the panel's BG, through its palette row (13, read from its map entries): all 16 colours darkened from a buffer in
the work, put back as it closes. B closes it
(the touch bar's B is the page's while it is open, given back a frame later so that the bar doesn't see the same
press) and turns it off, A or a touch on a row turns it on again; it opens with the first move as Moves is entered,
follows the cursor, shows the new set's or Pokémon's first move, hides for a set without moves until one has some, and
closes as another sub-page shows or the page ends. A Pokémon changed while it is open changes the entry, hidden under
it, only as it closes. Power's and Accuracy's values are right-aligned to end with the category icon (`LEFT_VALUE_RIGHT`
119): its characters (`a/0/8/2` 0x38-0x3a) leave 2 clear columns at each side and its cell (0x3d, one 32x16 OBJ at
-16, -8) is centred on `CATEGORY_ICON_X` 105, so it shows x 91-118; PP's and Priority's end at 237
(`RIGHT_VALUE_RIGHT`). The value's last pixel, its shadow, is the column before. **What the panel shows reaches the
screen in one VBlank** (`PokedexMovePanel_VBlank`): as it opens, its tiles' place is allocated and its screen (with the
entry's windows cleared) queued, and the art's tiles and palette, the windows' characters, the dimming, the head bar's
dimmed palette and BG 0 off are loaded in the VBlank, with the screen and the icons' OAM; a new move's windows too. They
were loaded at once before, so the opening frame showed the panel's tiles under the entry's screen and the dimming
from the line it was set at, and the icons a frame later. The icons' characters are loaded before the entry frees its
type icons' (`PokedexMovePanel_Show`): loaded after, they went into the type icons' freed place while those still
showed, so the frame before the panel showed NORMAL as FLYING and FLYING as the category's star (Evo to Moves).
**Closing lands in one VBlank too** (`PENDING_CLOSE`, `PokedexMovePanel_ShowEntry`): the panel's windows and tiles are
freed for the entry's windows, the entry is printed again at once (`PokedexInfo_PrintQueued`) while the panel still
shows, and the next VBlank clears the panel's screen, restores the head bar's colours and ends the dimming with BG 0
shown, as the entry's windows and label go to VRAM in the same VBlank (`PokedexInfo_VBlankTask`, below). Area's map,
if it took the entry's place in that VBlank (Moves to Area), keeps BG 0 and its blending (`PokedexInfo_IsTextFreed`),
and a running fade keeps the blending. Closed at once, as before, the panel's lower half and the dimming went from the
line they were written at, and the entry showed without its text under the panel's icons until the new sub-page was
ready (four frames in the emulator going to Stats, ten to Area). **The entry's text on the info page** goes to VRAM
in the VBlank after it is printed, each window whole, and its caught label too (`vblankFlush`, `labelFlush`, under
`PAPERWHITE2` in `src/ov296/pokedex_info.c`), and the page prints it at once at each change of sub-page or Pokémon
(`PokedexInfoPage_ShowSubpage`), form or language, so it lands with the rest.

**Evo** (`paperwhite2_pokedex_info_evo.c`, drawn into the panels' content window, which shows sub BG palette row 12
there, the balls' palette, the art's colours: rows 6-11 are the arts' (Stats, Data, Moves, Evo, Area, Matchups), 12
the content window's sub-page's, 13 the touch bar's): the shown
species' whole family from its root. **The strip** (y 25-57): each species' party icon (`ARCID_POKEICON`, sub OBJs,
the 128 KB cells and animations, sequence 1 as a healthy party Pokémon's, palettes in sub OBJ rows 5-7, semi-transparent
as the page's other OBJs), in the shown form and sex where the species has them (Burmy's cloak is Wormadam's), or the
Bad Egg's "?" for one not seen, centred on x 128, 32 px apart or `224 / count` (Eevee's 8: 28). All the icons' frames are
written into one character resource (`ClActSys_AllocChars`, 8 icons of 0x400 bytes, each actor showing its part through
`ClActor_SetImageProxy`), which with the icons' palette and cells is loaded as Evo shows and freed as another sub-page
shows: Evo takes 3 of the screen's OBJ resources (a character slot, a palette slot, a cell slot) only while it shows,
so the characters' 32 slots hold the other sub-pages' and Evo's one, 29 at most (the slots, below). **The tree** (the panel x 20-236, y 64-161):
the root, then each species' evolutions under it in the data's order, each a row of the user's ball (16 by 16,
`res/paperwhite2/pokedex_art/evo_ball_{caught,seen,unknown}.png`, copied into the window), centred at x 34, 54 or 74 by
stage and at y 78 + 15 a row, the name 10 px right of it in font 0 (gold for the shown species, white, "????" if not
seen) and how it evolves from its parent in font 1 (its text's top 3 px above the row's centre, against font 0's 8,
so that its glyphs stand level with font 0's), right-aligned at x 226: half a row up, between the row and its
parent, where the row above is its parent and that row's own method (if any) is raised too
(`PokedexInfoEvo_IsMethodRaised`: Pignite under Tepig; not Dustox under Cascoon, whose method stays on its row), else
on its own row (under a sibling or another branch, as in Eevee's and Wurmple's families); where it fits after the
names beside it (4 px gap; a raised one's both rows'), else a shortened wording (`sEvoMethodTexts`, the
messages `PokedexData_Text_Evo*`); more than 5 rows (Eevee) put the names in font 1 too, at y 74 + 11 a row. Gold lines, 2 px, run from each parent's ball down and across to its evolutions',
drawn into the window before the balls. A species that evolves into the same one two ways (Feebas, by Beauty or a
trade) shows both joined with "or" if they fit, else the first. Karrablast's and Shelmet's trades name the other (the
game checks their species, `evolution_check.c`; their parameter is none). **The banner** (the art's band under the tab bar,
y 22-58) moves as the grid does (BG 4, `PokedexDetailBackground_Update`: its x scroll up 1 every 5 frames, so it
moves left 1 px every 5 frames): its inside, the art's tile rows 3-6 (y 24-55, `BANNER_*` in the panels' file), is
copied as the page starts onto the grid's BG, its different tiles (2 in the user's art) into BG 4's last characters
and its map entries in the art's palette row (9). The grid's characters file (member 12) is 0x8000 bytes, the whole
of BG 4's characters, so the BG system can't allocate any there (an earlier build's allocation failed: the band's
top row pointed at a blank character, a black bar, and the rest at the grid's own tile, which only looked like the
band); but the grid's screens draw only its first 41 and the rest are blank, so the banner's tiles are written over
the last ones (`GRID_CHAR_COUNT`), unallocated; while Evo shows, `PokedexInfoPanels_LoadArt` puts them in BG 4's rows 3-6
and clears those rows of the art's BG, and puts the grid's own entries back for the other sub-pages, in the same VBlank
as the art. The edges (y 22-23, 56-58) stay on the art's BG, still: rows of one colour, which look the same scrolled.
The rows must be opaque and repeat across with a period that divides 256 (the user's: 4), so that they wrap without
a seam (`pokedex_templates.py` prints the period). Touching an icon's column of the strip or a row opens
that species' page through the detail screen's list (as the touch bar's arrows do, `common->index`) if it has been seen
and is in the list, else it beeps; Up and Down change the Pokémon as on the other sub-pages. **The family table**:
`tools/paperwhite2/pokedex_evo.py` adds seven members to `ARCID_POKEDEX_GRA` in the hack's build (`HACK_ARCHIVE_MEMBERS`,
rebuilt when `res/pokemon/*/data.json`, the balls, the wild encounters, the town map or the Area icons change), after
the archive's own 159 (the arts' included, the Habitat List bar's 156-158 last): 159, each species' family root as a u16 by species
(SPECIES_NONE to Genesect, 1300 bytes: a child's parent is the first species whose evolutions name it), of which the
page reads the one entry, then the tree from the root down through the game's own evolution data (`ARCID_EVOLUTIONS`,
three stages); 160, the balls' 16 colours and their 4bpp tiles (416 bytes); 161, the sprites' middles (below); 162,
163 and 164, Area's index, icons and box (below); 165, the Habitat List grid's colours of all and dark grass
(Habitat Dex). Forms have no evolutions of their own (the
game reads them by species), so Burmy's and Wormadam's forms evolve as their species. About 3.2 KB of ov298.

**Area** (`paperwhite2_pokedex_info_area.c`; `docs/paperwhite2/design/pokedex-area.md`): where the species is met in the
wild, from the hack's encounter data. **The index** (member 162, `encounters.py`'s `area_index`, about 22 KB; `encounters.py
area-index SPECIES...` prints the areas' terrains, the encounter areas without a town map place with the species met
there, and a species' part): a header ("PARE", version 3), each species' block
offset by its number, the town map's 85 places in its table's order (`res/town_map/order.json`: the zone, the area OBJ's
place and animation on the Pokédex's map, the place's own position for the player's marker), then each species' block:
its places (the town map place of each encounter area's zones' parent, and a season mask) and up to 4 rows, in this
order and only those it has: walking, dark grass, surfing and fishing. Each row joins a normal method and its special
version (`AREA_SOURCES`): walking is grass and the area's rustling spots (shaking grass, dust clouds or bridge shadows),
surfing plain and rippling water, fishing the same; dark grass has none. A row holds the row, the rarity tiers,
seasons, rates as the lowest and highest share in tenths of a percent, times and weather groups with the preferred
ones, of the normal method, or of the special version where only that applies; flags (outbreak, extra condition,
wanderer, special: met by the special version too, special only: met only by it); and a walking row's terrain: that
of every area it is walked in (by grass or rustling spots), or "walking" where they differ. An area's terrain
(`area_terrain`) is a bridge where it has only bridge shadows to walk in (the Driftveil Drawbridge and the Marvelous
Bridge; the Village Bridge has grass too, so its shadows are grass's special version), sand on Route 4 and in the Desert
Resort (`AREA_SAND`), puddles in Icirrus City, the Moor of Icirrus and on Route 8 (`AREA_PUDDLES`), cave floor in the
dust-cloud areas and the buildings (`AREA_FLOORS`: the Castelia Sewers, Celestial Tower, Dragonspiral Tower's inside,
Relic Castle, the Strange House), else grass; the lists were checked against the encounter tiles of the areas' zones'
maps (deep sand; swamp puddles alone, no grass; floors). Only areas with a place on the town map count (the
user's choice, 2026-11-09): an area without one (only the Nature Preserve today) adds nothing to the rows, seasons,
times, weathers or rarities, as the map can't show it, and a species met only there (Kangaskhan, Tauros, Girafarig,
Blissey) gets a block without places or rows, flagged off-map (`AREA_FLAG_OFF_MAP`, 32), which shows "Not found on
the map". The species' levels and the union of every context's
seasons, times and weathers (the special versions' too) head the block. The rates are the runtime's slots
(`method_candidates` and `slot_shares`, which `encounters.py odds` uses too), computed for every area, method, season
(where the area's rate for it isn't 0), period and weather group (clear, rain, thunderstorm, snow, sandstorm, of
`weather_groups.h`, Conditions), with the level gate ignored (a party high enough); shaking grass's own species (Audino) has
no tier ("Special"), and an outbreak counts as its method at the outbreak share, with its flag ("Outbreak" where it
has no tier; there is no outbreak badge). The preferred times and weathers are those where the species' best share,
summed over its rows, is the highest; the index keeps them (and the rates), but the page shows neither. The page reads
its header and the places as it starts, and the shown species' block (at most 512 bytes) by range as it shows. **The
bottom screen** (drawn into the panels' content window in the panels' palette, row 3, over the art `info_area.png`,
members 152-154, palette row 10, or `info_area_empty.png` below; the user's background of 2026-11-09, its boxes moved up 2 px from the first: a top
bar, y 21-38 inside, a methods' box, y 46-120, and a bottom box, y 128-162, its transparent parts showing the grid). The
icons and the text are where the user's mockup puts them (`area-example.png` of 2026-11-09, the icons' top left
corners), 2 px higher with the boxes: the seasons' bar has no label, "All seasons" centred in it (x 128, y 27) when
every place it is at glows white, that is all year everywhere, else the four season icons at x 52, 92, 132 and 172,
y 22, coloured for each season it is met in, even all four, grey for the others; up to four rows 19 px apart (the
mockup's), centred in the methods' box (`METHODS_Y` 46, `METHODS_HEIGHT` 75): 4 rows at y 47, 66, 85, 104, 3 at 56,
75, 94, 2 at 66, 85, 1 at 75; each row's icon at x 29, the row's y, shaking side to side where the special version
applies (as the field's shaking grass: x offsets 0, +2, -2, +2, -2, 0, 2 frames each, then still, 87 frames in all,
every such row in step; `PokedexInfoArea_Update` moves the OBJs each frame from x 29 and the OAM takes them in the
VBlank); the icon by walking's terrain (grass, cave floor, sand, puddle, bridge or walking), grey
where only the special version applies but on a bridge (whose areas have only shadows); the levels in font 0 at x 86,
the row's y, the rarity or range ("Common - Rare") in font 1 at x 157, 4 below (the longest, "Uncommon - Very
rare", 90 px, ends at x 246, inside the box's 249); the labels "Time" (y 134) and "Weather" (y 151) in font 1
at x 15; the times' icons at y 129 and the weathers' at y 146, both at x 66, 102, 138, 174 and 210, or "All times of
day" or "All weathers" at x 64 on the label's line when it is met in all five, grey where it isn't met. A species never
met in the wild shows "Not found in the wild", and one met only off the map "Not found on the map"
(`PokedexInfoArea_IsEmpty`), both on the user's other Area background, `info_area_empty.png` (2026-11-09: the tab bar
and one box, x 48-208, y 64-102), centred in its box (x 128, font 0's line from y 76). It is a second screen of the
`pokedex_info_area` art target, member 155 (`AREA_EMPTY_SCREEN`), sharing the Area art's characters (153, both
screens' tiles) and palette (152, row 10), so only its screen is new; `PokedexInfoPanels_LoadArt` picks it for Area
while the species has only the message. The page draws the sub-page before it loads the art and loads the art again
as the Pokémon changes, so the background and the message change in the same VBlank. **The icons** (member 163,
`tools/paperwhite2/pokedex_area.py` from `res/paperwhite2/pokedex_art/area_icons.png`, 160 by 80, 25 slots of 32 by
16: the seasons and an unused slot (the special marks' until the shake replaced them), the times, the weathers, the terrains grass, dark grass, cave floor, sand and
bridge, then surf, puddle, fishing, walking and "any" (the Habitat List's, Habitat Dex above); their transparent pixels show the art) are sub OBJs of
32 by 16 at their exact places, over the content window (BG priority 1), semi-transparent as the page's other OBJs so
that its fades darken them: the type icons' cells (`ARCID_APP_MENU_COMMON`, the 1D 128 KB mapping's, centred), one
character resource for all the icons (12.5 KB of sub OBJ VRAM: 25 icons, the unused slots packed clear so that they
take no colours, and their grey copies), each OBJ's image proxy at its icon and its palette proxy at
its row. Each icon has at most 7 colours, so each is packed whole into one of four OBJ palette rows of 15 with every
icon's grey copy (each colour's grey by its luminance, 4 levels from 22 to 27 of 31, just below the panels' 29, so that
an unmet one is barely there; white stays white, clear stays
clear): sub OBJ rows 14 and 15, which nothing uses, and 4 and 3, Moves' knob's and cursor's (an exact search packs
them, so a sheet that can fit always does). They are made as Area shows (made anew for
each species, at most 18) and freed as another sub-page shows (`PokedexInfoArea_Hide`), as Evo's icons are; the
palette resource (the type icons' palette's first row, into row 14) is only what the OBJs are made with: Area's VBlank
task loads the icons' colours into the four rows in the VBlank that shows the OBJs first, keeping the rows' own
(the knob's and the cursor's), and puts those back in the VBlank that shows another sub-page. Frame-by-frame captures of Area to and
from Evo and Moves show no in-between frame. The sheet of 2026-11-09 (the user's, still unfinished: the old marks' slot
empty, the old method icons standing in for some terrains) packed into 42 of three rows' 45 places; the user's next (33 colours with the greys) needs the fourth row. The editor's Graphics & Palettes has the sheet on its Sprite sheets page:
import a PNG, see `pokedex_area.py check`'s verdict (it names the icons with too many colours) and a preview, write
it to `area_icons.png`. **The top screen** shows the original AREA page's
town map (`ARCID_TOWNMAP_GRA` 5 and 7, screens 17 and 16, extended palette 0 into slots 2 and 3) in place of the entry:
opening it frees the entry's text, type icons and footprint (`PokedexInfo_FreeText`), loads the extended palettes at
once and reads the characters and screens (about 62 KB, from the heap's tail). The map's characters go over the
entry's panels' (BGs 2 and 3, at 0x10000 and 0x14000): at once where the entry has none, and the rest (the BGs' first,
blank character, the panels' 4 KB each and the caught labels, `PokedexInfo_GetPanelChars` in `src/ov296/pokedex_info.c`,
under `PAPERWHITE2`), with its screens at 0x2000 and 0x3000, in the VBlank task that switches BGs 2 and 3 to 256-colour
affine BGs (`G2_SetBG2Control256x16Pltt`, mode 5, BG 0's 3D hidden), 24 px down under the head bar (the affine
offset), so the map, its OBJs and the cleared text change in one frame. Copying all 62 KB in the VBlank ran into the
next frame in the emulator (its first frame showed the old BG settings over a band of half-copied tiles). Leaving
Area puts the entry's panels' characters back, its caught label's (`PokedexInfo_ReloadLabel`), their screens from the
BG system's buffers, BGs 2 and 3 as 16-colour text BGs, mode 0 and the 3D, in one VBlank, and prints the entry again,
of the Pokémon shown now if it changed on Area, whose label and windows go to VRAM in that VBlank. It was printed a
frame later before, as its label's characters went to BG 2 at once then, over the map: the frames between showed the
entry of the Pokémon before (four in the emulator). The page's end closes it at once, the screen dark.
Each of the species' places is an OBJ (`ARCID_POKEDEX_GRA` characters 15, cells 29, animations 46, at the place's area
position and animation from the index), semi-transparent, glowing as the original's (the alpha pulse of
`PokedexCommon_StepGlow`, 64 frames, over every layer); its palette row (main OBJ, rows the info page leaves free) is
its season's: all year 1 (white), spring 6 (pink), summer 7 (green), autumn 14 (red), winter 15 (blue), each the
places' palette with its three shades (6-8) replaced (`sGlowColors`, placeholders from `area_glow_template.png` until
the user draws `area_glow.png`). The map steps through the seasons of the places it isn't at all year, one a glow at
its dimmest point: each place there in that season takes its colour, the others keep theirs.
The player's marker (the town map's characters 8, cells 12, animations 19, sequence 6, its
palette's row 1 in main OBJ row 0) is at the player's zone's place (`TownMap_GetMapZone`). All places show, visited or
not. **The current Pokémon's box** covers the head bar's right end (the blue the entry's panel left there): x 144-255,
y 0-31, OBJs in front of the head bar (BG priority 0), made with the map and freed with it, so it shows and goes in the
same VBlank. It is the user's art, `res/paperwhite2/pokedex_art/area_top_box.png` (a whole top screen with the box at
x 129-255, y 0-31: a slanted left edge with a gold line, a light grid inside), which the build converts
(`pokedex_area.py`'s `box_member`, `ARCID_POKEDEX_GRA` 164, `AREA_BOX_FILE`: its 16 colours and the 128 by 32's
tiles; it fails on a pixel outside x 128-255, y 0-31 or more than 16 colours). Over it, right of the slant, the party
icon (32 by 32 at x 156, its two frames animated as Evo's) and the species' name at x 190, y 8 in font 0 (font 1,
y 10, for a name that would pass x 252), in the art's dark (11) with its light grey (6) as the shadow. The box is a
128 by 32 bitmap, the art copied in and the name drawn again as the Pokémon changes (its characters and the icon's
colours go to VRAM in Area's VBlank task with the places and the bottom rows: loaded at once, the box showed the new
Pokémon a frame early), cut into four 32 by 32 OBJs from
x 128, made with the party icons' cells (`PokeIcon_GetCellFile_Main`); the four and the icon share one character
resource of 3 KB. Its palettes: main OBJ rows 12 (the icon's: the shown Pokémon's row of the party icons' three,
written as it changes) and 13 (the art's 16 colours), measured unchanged and unused by any OBJ while Area shows. It
takes three OBJ resources (characters, palette, cells) while the map is open, and about 5 KB of the heap (the art's
member, 2 KB, kept to draw each name over). The detail heap grew to 0xb0000: opening the map with the heap at its fullest left 21 KB free (largest block
10 KB) at 0xa0000; at 0xb0000, 152 KB free on Stats, 99 KB at the lowest while the map opens (largest block 90 KB),
165 KB while Area shows (the entry's text freed). Area keeps about 15 KB while the page runs (the icons' member
13.1 KB, the places, the species' block). The page's OBJ unit has 128 actors under `PAPERWHITE2` (the original's 96,
`src/ov298/pokedex_detail_graphic.c`), as Area's icons (up to 18) come on top of the other sub-pages' OBJs and the
map's (up to 40 places, the marker and the box's 5); with it and the icons as OBJs, opening Area with the map from
Hoothoot's entry left 82 KB free at the lowest (largest block 74 KB).

**The entry's text window shows the page's text** (`PokedexInfoPage_ShowTopText`): the description's 3 lines (the
window at tiles 2, 17, 28 by 7 on main BG 1) show, on Stats, the ability that the Abilities button is at (each press:
the description, the first ability, the second if another and not none, the hidden one if another, or until caught if
it has one, then the description), its name in gold on line 1 with which of the species' abilities it is right-aligned on the same line ("Ability 1",
"Ability 2", "Hidden Ability", `sAbilitySlotLabels`) in a mid grey with a near-black shadow
(`POKEDEX_INFO_TEXT_LIGHT_GREY` and `_DARK_SHADOW`, colours 4 and 5 of the font's row: the entry's labels' grey, 1 with
the light shadow 2, looked wrong on the dark panel), and its description
(`TEXT_BANK_ABILITY_DESCRIPTIONS`, two lines) in the entry's white below (the button shows once the species is caught,
so "Hidden ability undiscovered.", centred on line 2 for the hidden one before that, no longer shows); and on Data the wild held items (`PERSONAL_ITEM_1-3`), one a line, the name from x 2 and the rate
right-aligned 2 px from the window's right ("Light Ball ... 5%"; the third item's "Dark grass only: 1%",
`PokedexData_Text_ItemRateDarkGrass`), "Has no hold items." centred on line 2, or "?" until
caught. The rates are the field's (`FieldEncount_SetRandomHeldItem`, `enc_pokeset.c`'s `HELD_ITEM_RATES`): 50%, 5% and
1% in a single battle, the third only in dark grass (`ENCTYPE_GRASS_RARE`, else 0%; Compound Eyes 60/20/5), and an
item in both the first and second slots is always held, so it shows once at 100%. Changing sub-page, Pokémon, form or
language brings the description back; nothing of this shows on Moves (the panel has the windows). Overlay 296 has the
hooks, under `PAPERWHITE2`: `PokedexInfo_BeginOtherText` finishes the window's queued prints, marks it the page's (the
entry's prints and clears then leave it alone), clears its bitmap and returns it; the page draws into it at once
(`GFL_TextRendererDrawToBitmapEx`) and the entry's next update transfers it whole, so the old text is replaced in one
frame. `PokedexInfo_EndOtherText` gives it back for the entry's next print. The page's colours are colours 3 to 5 of the font's
row (main BG palette row 3, the entry's windows' palette, of which the entry uses only 0, 1, 2 and 15): the gold,
(255, 238, 24) as the art's, the slot's grey (148, 148, 148) and its shadow (24, 24, 24), then 6 and 7 the sex
symbol's blue and pink (below; 8 to 14 are still free), `sPageTextColors` in
`pokedex_info.c` (a static: DMA can't read the stack), put there each time `PokedexInfo_InitWindows` loads the row
(also as the move panel closes). The top screen's fades are hardware brightness, so it fades with the
rest; the move panel's dimming touches rows 6 and 13 only. About 1.3 KB of ov298 and ov296.

**Male and female looks** (`PokedexInfoPage_FindLook`, `_CountSeenLooks`, `_NextForm`): Stats' Form button steps
through the looks the Pokédex has seen, each form's male look then its female one, as the original forms page lists
the forms and sexes seen (`PokedexDetailForm_GatherEntries`, which lists every sex seen, and a form once per color),
but a sex only where it looks different: where the species' form has a female sprite of its own
(`PokedexInfo_HasSexDifference` in `src/ov296/pokedex_info.c`: the female's characters are another file than the
male's, as `GetPokemonDataIDBase` gives the male's files to a female whose file is empty; Unfezant, Frillish,
Jellicent, Pikachu, Hippowdon and the other 92 in the game's data, none of them with forms). A female without her own
sprite and a genderless Pokémon have the male look, which keeps the shown sex if it has been seen in it; only sexes
seen count, and the button shows once two looks have been seen, so for Unfezant with both sexes seen even with one
form. Shiny stays its own toggle. **The sex symbol**: for such a species, the shown sex's ♂ or ♀ (the font's own
characters, 0x2642 and 0x2640) follows the name in the entry's name window on the top screen, 3 px after it in the
shown language's name (`PokedexInfo_PrintSexSymbol`, in both `PokedexInfo_PrintEntry` and `_PrintEntryInLanguage`, on
the detail screen's top only), with the name's shadow, in the Data panel's blue (56, 136, 248) and pink (248, 96, 168),
which are colours 6 and 7 of the font's row (`POKEDEX_INFO_TEXT_BLUE` and `_PINK`, after the page's 3 to 5 in
`sPageTextColors`); a species without sex differences, a genderless one and no sex show none.

**The ClAct slots** (2026-11-11, the crash after a form change): the ClAct system has 32 character slots for both
screens' OBJs (`ClAct_FindFreeChar`), and the page uses 26-27 on Stats and 29 at most (Area's map opening, its icons,
box and markers before the entry's type icons go). Overlay 296's entry kept two copies of its type icons and footprint,
one per slot (`typeSlot`, `footprintSlot`): each change of the Pokémon, its form or the entry's language loaded the
new ones into the other slot and only hid the previous ones, freed at the change after next, so after the first change
the page held 3 slots more (30 on Stats). Area then filled all 32, and Evo's `ClActSys_AllocChars` returned
`CLACT_RES_NONE`: its icons drew other OBJs' characters (the garbled strip), and leaving Evo freed slot -1
(`ClActSys_FreeChars(CLACT_RES_NONE)` writes the entry before the slots' array), which wrecked the ClAct system's data
and ended in a jump to a wild address (DeSmuME, Keldeo: Form, Area, Evo, Moves; traced slot by slot). Under
`PAPERWHITE2` (`src/ov296/pokedex_info.c`) the previous ones are still hidden as the new ones load, and freed a frame
later (`PokedexInfo_FreeOtherSlots`): by `PokedexInfo_Update` in the frame after the change's own update, or by
`PokedexInfo_FreeHiddenSlots` at the start of that frame, which the page calls before its input can load a sub-page's
OBJs. Freeing them at once, in the change's frame (the first fix), made the type icons flicker: a change takes about 8
frames to load (the entry, the sprite's files), the OAM is built only at the end of it, and the new footprint's
characters went where the old type icons' had been, which the screen still showed for those frames (traced: the old
icons' OAM tiles 42 and 44 until frame 9, the footprint loaded at 42-43 in frame 1). Freed after the OAM that hides
them has gone out in a VBlank, the screen never shows freed characters; a change before then frees the hidden set to
load into its slot, as the original does, so no more than one hidden set is held, and only for a frame. Checked, frame
by frame (each frame's types and footprint either the old Pokémon's or the new one's, whole): Form on Keldeo and Rotom,
Form tapped every 8 frames, Up and Down, and Down held across many Pokémon; and the crash's steps, then Keldeo,
Shaymin, Deoxys, Rotom, Deerling and Swinub each through Form, Shiny, Turn, Evo's family taps, Down and Up held across
dozens of Pokémon, and every sub-page, about 100 actions each: no failed allocation, no exception, and never more than
31 slots. That is the bound: a sub-page's own (27 at most, 28 with Evo's icons; Area's 29 meets no change, as its map
hides the entry and the entry changes as it closes) and, for the frame before the old set
goes, the new set's 3, as the original's two slots always had: 30 on Stats, 31 for a frame after touching one of Evo's
family. A tab can't be taken within 20 frames of a change
(the button's flash, the touch bar's arrow), so Area and Evo never load beside a hidden set.

**The type icons as Area's map opens** (2026-11-15, the FAIRY label's flicker after the Fairy type): the move panel and
Area's map take the entry's text (`PokedexInfo_FreeText`), which freed the shown type icons at once. Area's opening is
one update that takes about 8 frames to load, and the OAM that hides the icons goes out only after it, but Area's
places' and box's characters (34, 56 and 24 blocks of 128 bytes) went to the first free run of the main OBJ VRAM in that
same update, which took the icons' VRAM when they were the highest in it: for 2-3 frames the labels showed pieces of the
map's place markers (traced: Gardevoir, Moves, Evo, Area: the FAIRY label at block 40 freed in the update's frame 5,
Area's characters at 40+34 in frame 10, the label's OAM unchanged until frame 13). Any type's could: Masquerain's BUG
and FLYING did the same in a random run of the page's tabs, Up and Down. Whether it happens depends on where the icons
were last loaded: coming to Evo from Data or Moves loads them again (`PokedexInfo_SetLanguage`), into a free run that
can be the highest, and the Fairy retypes' second label (Gardevoir's Psychic/Fairy, Azumarill's, Mawile's) shifted those
places, so it showed on going on from Evo to Area. Under `PAPERWHITE2` the icons go to the other slot, hidden, and are
freed a frame later with a change's hidden set (`PokedexInfo_FreeOtherSlots`). The move panel loads its icons before the
free, so it never met this. Area's opening now holds the icons with its own OBJs for that frame: 32 slots with a dual
type (the page's 28, with the 18 Matchups labels and the entry's two, and Area's icons, two places' and box's), the
ClAct system's 32. Evo's family taps and Up and Down on Evo also reach 32 for a frame since the 18th Matchups label (31
before), and nothing reaches 33: no failed allocation in about 760 actions on every sub-page (STATUS.md, 2026-11-15).
The page has no slot to spare for another OBJ resource.

### Pokédex shortcuts from the party and the summary

`include/paperwhite2/pokedex_shortcut.h`. The Pokédex's detail screen opens on the Info page of a party Pokémon from
two places, both reached from the field, and of a box's Pokémon from the PC box's summary (below): **the party
screen's menu** (POKÉDEX under SUMMARY,
`BtlMain11_Text_Pokedex`, the last message of `res/text/system/btl_main_11.txt`) and **the summary screen**, by START or
its **INFO** button, the Pokédex touch bar's own INFO graphic (`ARCID_POKEDEX_GRA` palette 3, characters 13, cells 28 and
animations 45, sequence 0, and 4 for its push) on the bottom bar at x 84-115, y 168-191, between the skills tab and the
shortcut's checkbox. The page shows that Pokémon, not what the Pokédex has seen: its species, form, sex, color and
personality (Spinda's spots), as caught (`PokedexDetailParam`'s and `PokedexDetailCommon`'s `pokemon`, by the list's
index, NULL from the Pokédex; `PokedexInfoPage_LoadPokemon`). The list is the party without its eggs
(`PokedexShortcutList`, built by `PaperWhite2_PokedexShortcutList_Add` in
`src/paperwhite2/main/paperwhite2_pokedex_shortcut.c`, which keeps each one's slot), so Up and Down step through it as
the summary does, every Pokémon of it seen or not (`PokedexDetailCommon_GoNext`/`_GoPrev` under
`PAPERWHITE2`), and a party with a species twice changes the Pokémon by the place in the list
(`PokedexInfoPage_Command`). Area, Cry and Forms stay and work, by species as in the Pokédex. B, X and the bar's return
all go back to the screen it was opened from on the Pokémon last shown: INFO on Keldeo, Down to Klink and back, and
the summary shows Klink on the page it was left on, or the party screen's cursor is on Klink
(`PaperWhite2_PokedexShortcutList_GetSlot`, by the detail screen's index, which it keeps in its param as it steps). The
summary left on its ribbons' page opens on the info page for another Pokémon, which may have no ribbons
(`PaperWhite2_PokedexShortcutList_SetSummaryPokemon`).

**How it opens:** the field app call's new app `FIELD_APP_POKEDEX_INFO` (`src/ov012/event_field_proclink.c`), overlay
298 and `POKEDEX_DETAIL_PROC_FUNCTIONS`, as the summary is opened from the party screen: the party screen ends with
`POKELIST_RESULT_POKEDEX` (30, after the original's 0-21), the summary with `PSTATUS_RESULT_POKEDEX` (3), and
`PaperWhite2_FieldAppCall_CreatePokedexInfoParam` (`src/paperwhite2/ov012/paperwhite2_pokedex_shortcut_event.c`) builds
the list from the closing screen's param, keeps the summary's param to open it again as it was, ducks the field's
music for the cries as the Pokédex does, and loads overlay 302 (the Pokédex's list), whose `PokedexCommon_StartGlow`
the Area page calls; `_GetPokedexInfoResult` unloads it and goes back. Only the field app call's party screen has the
menu item (`PokeListParam`'s `showPokedex`, set by `FieldAppCall_CreatePokeListParam`; the menu's item 24,
`POKELIST_MENU_POKEDEX`), and only in its field mode (0), so the party screens of battles, the day care, the Battle
Subway, trades and the rest don't; it is left out for an egg. The summary offers it where `PaperWhite2_PStatusPokedex_IsAvailable` holds:
`fromFieldMenu`, mode `PSTATUS_MODE_NORMAL` and the party's data, which is the field menu's summary (from the party
screen, or the Y menu's summary pages), or `fromFieldMenu` `PSTATUS_FROM_BOX` (2) and mode `PSTATUS_MODE_NORMAL` or
`_LOCK_MARKINGS`, the PC box's; not in battle, trades or a move to forget.

**The PC box's summary** (`include/paperwhite2/box2_pokedex.h`, `src/paperwhite2/ov255/paperwhite2_box2_pokedex.c`,
hooks in `src/ov255/box2_main.c` and `box2_seq.c`): the box runs the summary from its own proc manager as a sub proc,
having freed its screens and `HEAPID_BOX2_APP`. `Box2Main_PokeStatusCall` takes the summary's param from
`PaperWhite2_Box2Pokedex_CreateSummaryParam`, zeroed, first in a work that also holds the list, with `fromFieldMenu`
`PSTATUS_FROM_BOX`: the original allocated it unzeroed and never set `fromFieldMenu`, so the field menu's X and
shortcut could show, and `PStatus_IsFromFieldMenu` still holds only for `TRUE`, so they don't. When the summary's sub
proc ends, `Box2Seq_SubProcMain` asks `PaperWhite2_Box2Pokedex_Continue` first: a summary that ended with INFO or
START (`PSTATUS_RESULT_POKEDEX`) has the box queue the detail screen (overlay 298) on the box's list, the box's 30
slots (or the party, for the party's summary) without eggs and empty slots, loading overlay 302 and turning the music
down for the cries (`FieldSnd_SetPlayerVolumeFade`, 64; the field's 3D sound isn't running); as the detail screen ends,
whichever way, it unloads 302, turns the music up, and queues the summary again on the Pokémon last shown and its
page; and only a summary left for the box goes back to it, as before, its cursor on the summary's last Pokémon.
Overlays 298 (with 296, 139 and 144, which its pages load) and 302 lie below overlay 255 (from 0x021C3420 in the hack
build) and the summary's 207, which has ended by then.

**The summary's button** (`src/paperwhite2/ov207/paperwhite2_pstatus_pokedex.c`, hooks in `src/ov207/p_sta_sys.c`):
shown with the tabs, for a Pokémon that isn't an egg, beside the ribbons' tab when it has ribbons; START opens the page
too. Hack builds squeeze the summary's bottom bar to make room (`PStatus_CreateActors`' positions and
`PStatus_CheckTouch`'s rectangles, which match them): the three tabs are half as wide, at x 0, 24 and 48 (24 wide
each), their sprites (`res/graphics/p_status/013.png`, each tab a 32x32 and a 16x32 object) cut to an 18-pixel box
(x 3-20 of the tab), the left edge, the icon and the inside to x 17, then the right edge, the 16x32 objects left blank;
the button is at 74-106, then free room, the checkbox at 136-160, and the arrows, X and return 24 apart from 160 to the
right edge. The summary's main OBJ palette has one free row, 15,
and the button's cells use two rows (normal, and pushed for its flash), so the actor draws every object in row 15
(`ClActor_SetPalette(actor, 0, 1)`) and the push puts the pushed row's colours there on its pushed frames
(`PaperWhite2_PStatusPokedex_Update`); the summary waits on the push's 16 frames as on its own buttons'.

**Memory:** the detail screen's heap (0xa0000) comes from `HEAPID_USER` as from the Pokédex. Measured in the emulator
(2026-11-08, the user's save): with the detail screen open from the party screen or the summary, `HEAPID_USER` had
727,160 bytes free (one block), and the detail heap 97-105 KB free on Stats, Moves and Evo. About 0.5 KB of ov012
(which moves the arena: 89 KB of the budget left), 0.2 KB of ov165, 0.6 KB of ov207 and a little of ov298. From the
PC box (2026-11-08, the user's save, a box's summary): `HEAPID_USER` had 792,680 bytes free with the box open, 989,288
with the summary open, 661,608 (one block) with the detail screen open, and the detail heap 103,616; each went back to
the same as the summary and the box reopened. Under 0.2 KB of ARM9 main (the list) and 0.2 KB of ov255.

### The party screen: RESTORE and drag to switch

The C-Gear's Party page's two additions of round 4 on the real party screen (overlay 165, `src/ov165/plist_sys.c`,
`plist_menu.c` and `plist_plate.c` under `PAPERWHITE2`; the user's, 2026-12-07).

- **RESTORE** (items.md, "RESTORE"): in the field app call's screen (`showPokedex`), after POKéDEX in a Pokémon's
  menu (`POKELIST_MENU_RESTORE` 34, in `paperwhite2/party_restore.h`; `BtlMain11_Text_Restore`, the menu's own
  button) when `PaperWhite2_PartyRestore_IsNeeded` holds. It calls `PaperWhite2_PartyRestore_Use` with the param's
  bag and the screen's heap: overlay 12 stays loaded under the screen (overlay 165 is from 0x021a5dc0, past overlay
  12's 0x02189980; proven by the emulator). Then the plate's HP goes up as an item's does (state 10 with
  `SEQ_SE_RECOVERY`; a fainted plate glows red until its HP is back, as a Revive's), and `PokeList_RestoreDone` draws
  the plate again (a cured badge back to the level) and goes back to choosing, as QUIT does. With nothing that helps,
  the refused sound (`SEQ_SE_SYS_100`) and "There is no suitable medicine in the Bag."
  (`BtlMain11_Text_NoSuitableMedicine`) in the screen's own message window. The Pokémon's menu is now at most 7
  items, with its end the 8 the menu holds.
- **Drag to switch**, in the field's mode only (mode 0 while choosing, state 2): a touch on a plate selects and
  flashes it at once, as before, then waits (`PokeList_StartPress`, after `PokeList_HandleTouch`; `PokeListWork`'s
  `drag*` fields). Released before it moves 4 pixels (`PLIST_DRAG_DISTANCE`) it is the original's touch: the menu.
  Moved, the Pokémon is picked up (`PaperWhite2_PokeListPlate_PickUp`: the text window's cells cleared as the slide
  clears them, the HP bar's and status's actors hidden, the icon and item over every BG following the stylus,
  `PaperWhite2_PokeListPlate_MoveIcon`; the plate's hop skips a picked up plate), and the plate under the stylus
  shows the switch target's glowing look (palette 8). Released over another Pokémon the two switch with the screen's
  own slide, sounds and swap (`PokeList_StartSwap`, as SWITCH's second choice); elsewhere the plate goes back with
  the cancel sound. Keys wait while a press is held. Other modes (battles, an item or TM used from the bag, giving,
  the day care and the rest) keep the original's touch.
- **Proof** (py-desmume after a fresh boot, `e27/t27r.py`, `t27d.py`, `t27m.py`; the screen from Home's party
  marker): RESTORE with Potions and Hyper Potions on 10 missing HP (a Potion, 67 to 77 counting up), on poison
  (the Antidote, the badge gone), on a fainted Pokémon (the Revive and 2 Potions, 0 to 77, the plate's colours
  back), refused with only Energy Powder (the message, nothing used), none at full HP
  (`party5_plist_restore_*.png`); drag: the press's first frame selected, Oinkums dragged onto Klink (its plate
  empty, its icon over Klink's glowing plate, the slide and switch), Keldeo dropped on the bottom bar (back as it
  was), a tap (the menu), back in the field Klink following, and a TM's screen (mode 6) teaching on the touch as
  before (`party5_plist_drag_*.png`, `party5_plist_field_after.png`, `party5_plist_tm_touch.png`).
- **Room:** overlay 165 +0xa0 (RESTORE) and +0x380 (the drag), outside the arena's chain.

#### Phase 2 (2026-12-16)

- **The catch bonus:** `CheckBallCapture` (src/ov167/btl_server_flow_sub.c, under `PAPERWHITE2`) multiplies the
  catch rate, after the status's multiplier, by a percent a script sets for the battle it starts
  (`PaperWhite2_Interact_ApplyCatchBonus`, ARM9 main): `SET_CATCH_BONUS percent`, or `CATCH_BONUS_FROM_MOOD actor`
  by `interact.json`'s `catch_bonus` steps (150% from mood 2, 200% from 5, 250% at 8, provisional), which returns
  the percent. It is cleared as every field opens (`PaperWhite2_Interact_OnFieldLoad`, ZoneChange_OnFieldLoad), so it
  lasts the one battle. An exception to vanilla battles, the user's wish (2026-12-10).
- **Shared routines** (global scripts in `global_10850.s`, now full; global-scripts.md): **10857** a gift (item 0x8010,
  or a random berry for 0; "It dropped something..." and script 2805; 0x8012 1 if given); **10858** joining (species
  0x8010, level 0x8011, ball 0x8013 or 0 for a Poké Ball, actor 0x8019: yes/no, the fanfare, the actor recalled
  into the ball, marked gone and deleted, then Interact's `JOIN`, below; 0x8012 1 if it joined); **10859** a battle with the catch bonus of actor 0x8013's mood, then Script_5's wild battle
  (species 0x8010, its cry, four fifths of the lead's level; 0x8012 as Script_5's). The caller marks the actor gone and
  deletes it after a battle; the joining does it itself. Wrap 10858 in `MENU_HIDE`/`MENU_SHOW`: its yes/no would overlap the buttons.
- **The save** (the Pokédex area, design/save-expansion.md section 8): `lastBerry` (0x00e), the berry list's first
  row; `flavoursLearned` (0xbf4, a bit a species), set by a reaction that isn't neutral (`BERRY_REACTION`), for the
  Pokédex's Likes and Dislikes (the Info page's Data panel, 2026-12-20). 164 bytes of the area stay free.
- **More actions:** `MENU_SPECIES species` (the species the menu is for, for the C-Gear's berry page), `MENU_HIDE`,
  `MENU_SHOW`, `SET_CATCH_BONUS`, `CATCH_BONUS_FROM_MOOD`.
- **Into a ball (2026-12-22, the user's):** `RECALL actor, ball` (23) plays the Following Pokémon's recall on any map
  actor, or a friendly wanderer met: its white silhouette shrinks into the ball (the item in arg2, with its own art
  where `ball_assets`' 25 balls have one, else the Poké Ball), then the ball, then nothing, and the script waits for it
  (`WaitRecall`, a native callback; it first waits, up to 60 frames, for an effect that plays, the follower's, or a
  wanderer's sprite still loading). An actor is hidden as the silhouette takes its place
  (`FollowingEffects_RecallActor`, `FOLLOWING_ACTOR_FLAG_HIDDEN`) and the script deletes it; a wanderer is taken away at
  once (`PaperWhite2_WanderersRecall`, `Wanderers_Remove`), the silhouette being the effect's own copy of its quad
  (`FollowingEffects_RecallQuad`, its object code's sheet). The effect is the follower's one (`paperwhite2_following_effects.c`):
  `RecallOther` reads and binds the body's white sheet at once (as a recall in the update that read the follower's
  sheet does), takes the silhouette from the body's quad as the field drew it (`TakeQuad`, split from
  `FollowingEffects_Snapshot`), and shows its ball through `sBallOther`, so the follower's own ball type
  (`sBallWant`) comes back with its next effect; the resting ball's hop and trail don't move it. Only one ball effect
  plays at a time. Global 10858's joining recalls the Pokémon into the ball it joins in, 10257's into a Poké Ball, each before
  `JOIN`.
  **The movement step** `recall_into_ball` (action command 193, `ACMD_PAPERWHITE2_RECALL`,
  `PAPERWHITE2_ACMD_RECALL_TABLE`): `ACTOR_ACTION_COMMAND_TABLES` gets a 194th entry and the rails' table one after
  its NULL (both under `PAPERWHITE2`, `src/ov036/field_actor_movedata.c`); its steps wait for an effect that plays,
  recall into a Poké Ball (hidden even where the effect can't play), and end once it has. The Following Pokémon's
  scene treats it as a step that moves nothing (`CheckAction`), so it doesn't recall the follower for it.
- **Joining as a caught one (2026-12-22, the user's notes after a hardware test):** `JOIN pidLow, pidHigh` (24,
  `src/paperwhite2/ov012/paperwhite2_join.c`, `paperwhite2/join.h`) makes the Pokémon of the gift routine's work
  (0x8010-0x8018, global 10256's) on the game event's heap, as `GameData_MakeBoxPkm` does but with its own PID, and
  runs the Entree Forest capture's return (`EVENT_PDC_RETURN_PROC_FUNCTIONS`, overlay 330) under a field subprocess
  transition (`EventFieldSubprocessTransition_CreateWithCallback`, the field faded out and back): it registers the
  Pokémon as seen and caught, shows the Pokédex's entry page (overlay 297) for a species not caught before (else its
  cry), asks for a nickname (overlay 280) and puts it in the party or a box, with the box's message; the callback frees
  the Pokémon. It counts as a capture in the records (7 and 0x54) and the Join Avenue's activity, as the return does
  for a catch. Waited for; `INTERACT_JOIN_PARTY`/`_BOX`, or `_NONE` at once where both are full (the scripts check
  first, `BoxGetCount` kind 5). The PID: a met wanderer's own, its halves in 0x8029 and 0x802a of the meeting
  (`WANDERER_WORK_PID_LOW`/`_HIGH`, `Wanderers_MeetingScript`), or, with both 0, a new one: `PML_GenPID` with the
  work's sex, ability and shininess (0 never, 1 always, 2 by chance), and by chance it is rolled again as a wild
  Pokémon's (`FieldEncount_RollPID`: 2 more for the Shiny Charm, the Pass Power, and until shiny under the debug
  menu's Always shiny). Before, 10858 passed shininess 0 to `PokePartyAddEx` (never shiny, so Always shiny did
  nothing) and a wanderer joined through the gift routine with a new PID of its shininess only; the nickname was
  offered only for the party (`CallPokeNameInput`). Both joinings recall and delete the actor, then `JOIN`.
- **The menu over a screen that closes the field (2026-12-22):** the menu's memory, text, cell actors and windows are
  the field's, so a script that opens a name entry, the bag, a battle or `JOIN` with the menu up frees it with the field
  (`PaperWhite2_Interact_OnFieldUnload`, called by `FieldRoutine_MapUnload`; overlay 12 is loaded with the field) and
  keeps its actor, mask and species; the next `MENU_CHOOSE` or `MENU_SHOW` opens it again on the new field with the
  same entries, and `MENU_CLOSE` or `MENU_OPEN` forgets it. Before, the menu kept over the field's rebuild was freed at
  `MENU_CLOSE` into the new field's heap and cell actor system, which froze the game or raised an exception on the
  DSi (the old joining's nickname entry with the menu up, then the recall and the close: STATUS.md, 2026-12-22).
  `RECALL` itself is safe after any of these screens.
- **The C-Gear's berry page:** its request is in ARM9 main (`paperwhite2/cgear_berry.h`): the berry list asks for it
  on opening and every scroll, and hides it on closing.
- **Patrat** uses them: Battle through 10859; its favourite's and the pet's gifts through 10857; at mood 8 a pet asks
  it to join (10858).

### The bag's flavour chart (first look 2026-12-14, second pass 2026-12-15)

The Berries pocket's top screen (`design/pokemon-interaction.md`, The bag's flavour chart): the icon box on the left,
the berry's name over it and its count beside it (room for "x999"), and on the right a pentagon of the berry's five
flavour strengths (Spicy at the top, then clockwise Dry, Sweet, Bitter, Sour), each flavour's name and strength beside
its corner in the small font.

- **Scale** (the user's, 2026-12-15): the same for every berry, not straight: a strength of 0 reaches 20% of the
  radius (a small core, so a one-flavour berry isn't a sliver), 10 50%, 20 70%, 30 85% (17 of the 20 pixels, so 30 and
  40 are 3 pixels apart), 40 the whole radius, straight in between (`sScale`; tried before: 25/60/80/90/100 and
  20/50/75/90/100).
- **Look:** the pentagon's inside light with a one-pixel border, the berry's shape dark over it and over the border
  where it reaches it (no light rim), the spokes over both (light on the inside, mid blue on the shape). Anti-aliased:
  pixels within about a pixel of an edge or a spoke take 2×2 samples (in eighths of a pixel, by the sample's 72°
  sector and that sector's three edges), and their blend's nearest colour of the window palette, read from palette
  RAM, so the boy's blue and the girl's pink ramps both work; every other pixel takes its centre's colour.
- **Cost** (py-desmume's frames): the bag's own redraw of an item about 5 frames, the chart 3 more and its name and
  labels 2. Not yet felt on hardware.
- **Data:** `res/paperwhite2/berry_flavours.json` (`berry_flavours.schema.json` beside it), every berry's strengths, the mainline
  values (PokeAPI's `berry_flavors.csv`), and the hack's Roseli Berry's (Sweet 25, Bitter 10, the type-resist berries'
  pattern, as PokeAPI has none; outside Cheri to Rowap's item IDs, so the header lists it apart); `tools/paperwhite2/berry_flavours.py` writes
  `paperwhite2/berry_flavours_config.h` (configure.py's hack rules). The interaction menu will score berries by them.
- **Art:** `res/graphics/itemmenu/40.nscr` (member 40, `PAPERWHITE2_ITEMMENU_BERRY_FRAME`), the original panel
  (`23.nscr`) with the icon box's columns moved from 12-19 to 4-11, from the same tiles (`17.png`). Loaded for the
  Berries pocket where the original loads 23 (`ItemMenuDisp_Init`'s top screen, `ItemMenuDisp_LoadPocketFrame`). The
  user's own art of the panel is to replace it.
- **Renderer:** `src/paperwhite2/main/paperwhite2_radar_chart.c` (`include/paperwhite2/radar_chart.h`), in ARM9 main
  since 2026-12-15 (+1,504 bytes) for every chart: 5 or 6 axes, a style of colours, centre, radius and border; the
  berry chart gives it the lengths. The summary's stats (`design/summary-stats-chart.md`) and the C-Gear's berry page
  will use it.
- **Code:** `src/paperwhite2/ov142/paperwhite2_berry_chart.c`, hooked in `src/ov142/itemmenu_disp.c`: one window on
  the top screen's text layer (columns 1-30, rows 3-11, palette 0, so the colours follow the player's sex) with the
  name, count, chart and labels, and the small font, made and freed with the bag's windows. `ItemMenuDisp_DrawItemInfo`
  takes the window off first and draws it last, so its map covers the bag's own name and count windows for a berry
  (they still print, unseen); the item icon moves 64 pixels left (`ItemMenuDisp_ShowSelIcon`); its text is sent with
  the bag's windows (`ItemMenuDisp_FlushWindows`). Only the Berries pocket: a berry in Free Space shows the original
  layout. The labels' text is the bag's bank (`btl_main.txt`, `BtlMain_Text_BerryFlavor*`, `BtlMain_Text_BerryName`).
- **Colours** (the window palette's indices, `sPartColors`): the panel 8 (to blend into), the border 4, the inside 1,
  the shape 12, the spokes 3 on the inside and 9 on the shape; blends take 1-5 and 8-13; the text the bag's (15, 14).

### Pokémon interaction menu (phase 1, 2026-12-16; three hexagons, 2026-12-18)

`design/pokemon-interaction.md`. A script opens a row of three hexagons over the player and a Pokémon, **Feed** left,
**Battle** in the middle a little higher, **Interact** right; Left, Up and Right pick one, which flashes white and then
pulses between its two selected looks, A chooses (the hexagon flashes again before the choice is made), B is Run. The
timing is the C-Gear's selected party slot's, counted in VBlanks (a flash up in 6 and back in 6, a sine pulse of 64 a
cycle); counted in the field's frames, half as many a second, it ran at half speed. When
the script's messages go at the top the row goes under the pair, Battle lower, and Down picks it (`GetPlace`): by the
script's last message (`ActorMsgWin_GetPosActual`; none yet is the bottom), or with `INTERACT_MENU_LIKE_TALK` by an
AUTO balloon's rule for the actor (`ActorMsgWin_CalcWinPosAuto`: the top when it stands north of the player), or as
`INTERACT_MENU_BELOW`/`_ABOVE` force. Choices the mask
leaves out aren't shown, nor Feed while the bag has no berries, nor Interact while its list is empty; with one left it
is made at once (B in its list is then Run). A on Battle gives Battle; on Feed a berry list on the left (the berry's
icon, its name without " Berry" and "x" and its count in the small font; Up and Down, A feeds, B goes back), on the
berry fed last; on Interact the script's list on the right (LIST_CLEAR, LIST_ADD: a message of the script's own text
and a value, GET_ENTRY after; the entry centred). A list is the hexagon widened, its outer end where its button's was
(Feed's right end, Interact's left), pulsing in its button's selected looks, with the user's arrows over and under it
when there are rows before or after and those rows' names beyond them in dimmer letters (berries in line with the
shown name, entries centred), a soft oval shadow behind it all; the other buttons stay, greyed. B back to the row
selects the list's button again. Shortcuts (the user, 2026-12-18): Feed's or Interact's key while it is selected opens
its list at once, without A's flash (not Battle's, which can't be backed out of), and in a list the key toward the
pair (Right in Feed's, Left in Interact's) is B. A list goes round its ends (the last row over the first). A move that
can't be made shakes what didn't move, with the beep (`SEQ_SE_BEEP`): Battle's key while it is selected shakes it up
and down, the key away from the pair in a list shakes the list (its text too) left and right, an offset each of the
menu's updates (2, -2, 2, -2, 1, -1, 0).
- **Shown while it waits:** the menu is up while `MENU_CHOOSE` waits and hides by itself once a choice is made, until
  the next `MENU_CHOOSE`, so a script's reactions (bubbles, messages, a yes/no) need no lines for it. A button no
  longer offered when `MENU_CHOOSE` comes again (the last berry fed, the entries cleared) loses the cursor to the
  first offered of Feed and Interact (`KeepCursorOffered`; never Battle, so that A pressed on can't start a battle), and
  A acts only on an offered button (2026-12-21, audit). Opened with
  `INTERACT_MENU_STAY` in the mask it stays up after a choice, and `MENU_HIDE`/`MENU_SHOW` set it by hand (a bubble's
  end puts it back only if the script has it up).
- **With a speech bubble (the user, 2026-12-18):** the script decides how a greeting hands over to the menu:
  `ActorMsg` alone returns once its text is printed (A prints it at once), so the menu opens over it; `ActorMsg` then
  `MsgWaitAdvance` waits for A with the bubble still up under the menu; adding `MsgWinCloseAll` takes it down first
  (Route 19's Patrat, the usual). The menu goes away from the bubble (its place is the script's last message's). A
  text's own `{be01}` at its end waits for A too; the Patrat's texts leave it to the script's `MsgWaitAdvance`. The menu stays up until the script closes it; it comes down while a
bubble shows and back after.

- **The art:** the user's sheet, `res/paperwhite2/interact/menu.png` (240×80, 16 colours: the hexagon's five looks in
  48×48 cells, still, flash, selected A and B, greyed, then the Feed, Battle and Interact icons in 32×32 cells, their art
  in the top left 24×24 as the item icons have theirs, and the lists' up and down arrows in a fourth cell, one over the
  other). The icons and arrows change colours by look (`ICON_LOOKS` in the tool: the light colour dark in the flash, so
  the grey edge dots don't show on the white; in the greyed look grey, its dots the darker colour 12). `tools/paperwhite2/interact_menu_art.py`
  checks each look is the
  still hexagon recoloured and the hexagon symmetric, and adds the item graphics archive's last member (a/0/2/5,
  `HACK_ARCHIVE_MEMBERS`; the menu reads member count − 1, so added items don't move it): the looks as palettes, the
  lists' text colours, and 32×32 pieces, the hexagon's quarters, the wide hexagon's left end and middle (its right end
  the left one flipped, 96 wide), the icons and the arrows (each centred in its piece). Read when the menu opens, then freed: the overlay keeps only the code.
- **Sprites:** one unit of the field's sprite system (`ClActUnit`), every piece in the item icons' 32×32 cell (the
  shop's); each button's four quarters and its icon in palette row 5, 6 or 7 (the field's own take 1 to 4), its list
  in the same row, the berry's icon in row 8 with its own colours. The looks are colours: each frame the flashing and
  the selected button's rows are mixed from the looks (a cosine pulse of 64 frames, as the C-Gear's selected party
  slot) and loaded, from a buffer in the menu's heap (the stack is DTCM, which DMA can't read: the first try drew black
  hexagons). Icons could change colour with the looks too: each look's icon colours are its row's 5 and up.
- **The lists' text:** frameless windows on the message BG (BG1, over the sprites' BG priority 1) in BG palette row 7:
  the shown row's over the hexagon, the rows before and after over and under the arrows; white letters with a slate
  shadow, the neighbours' light grey (`TEXT_LETTER`, `TEXT_SHADOW`, `NEIGHBOUR_LETTER` in the tool), 2 pixels lower
  than the first version (the user).
- **The shadow:** `src/paperwhite2/ov036/paperwhite2_screen_shadow.c`, the season switcher's banner shadow
  (paperwhite2_season_preview.c) for the field: a quad in screen space drawn last in the field's 3D
  (`FieldRenderPhase2_Fieldmap`), of an A5I3 texture that is a soft ellipse's quarter (64×64, 4 KB of texture VRAM
  while it shows), repeated flipped, black at 18 of 31 inside and fading along a smoothstep to nothing at its edge;
  radii 64 and 48 about the list's middle. Without the texture VRAM it doesn't show. `Show` makes the texture; the
  field's VBlank task sends it (`PaperWhite2_ScreenShadow_VBlank`, from `FldActSys_AsyncMatLoadTCBFunc`, as the
  follower's effects' uploads, since a load from the field's update blanks a line on hardware), and it is drawn from
  the next frame, its buffer freed by that draw. (The first try, a dithered
  rectangle on the message BG's second BG blended over the map, looked boxy: the user wanted the season switcher's.)
- **Memory:** overlay 12 +0x900 (2.3 KB) with the art, +0x300 more with the lists' rows, arrows and keys; overlay 36
  +0x360 for the shadow; the arena 0x1bb40 → 0x1abe0 (106.9 KB); 7 KB of OBJ VRAM, 4 KB of texture VRAM while a list
  shows, and 6 KB of heap for a moment while the menu is open.

- **The command:** `Interact action, arg1, arg2, result` (0x2fa, 762; the debug menu's `Debug` is 0x2fb, 763), in
  `src/paperwhite2/ov012/paperwhite2_interact_commands.c`; the actions and values in
  `include/paperwhite2/interact_actions.h` (MENU_OPEN, MENU_CHOOSE, which waits, MENU_CLOSE, GET_BERRY,
  BERRY_REACTION, GET_SCORE, GET_MOOD, ADD_MOOD, FEED_MOOD, GET_MARKS, SET_MARK, CLEAR_MARK, EMOTE, which waits,
  ACTOR_IN_FRONT, SET_CATCH_BONUS, CATCH_BONUS_FROM_MOOD, MENU_SPECIES, MENU_HIDE, MENU_SHOW, GET_ENTRY, LIST_CLEAR,
  LIST_ADD, WANDERER_END (a friendly wanderer's meeting, Wanderers above), RECALL, which waits (below);
  INTERACT_MENU_BELOW and INTERACT_MENU_ABOVE in the mask force the row's place). Signed values are `INTERACT_VALUE_ZERO` (100) plus the value.
- **The memory** (`src/paperwhite2/main/paperwhite2_interact_memory.c`, ARM9 main): each actor's mood (-8 to 8) and
  marks (fed, fed a liked berry, petted, talked, angered, gone, two for the script), 32 at once, cleared when the zone
  differs from the last (`ZoneChange_OnMapChange`, `ZoneChange_OnFieldLoad`, the field's seamless change); a battle's
  reload is the same zone, so it keeps them. **Gone** keeps an actor from being made (`SpawnAllZoneNPCs`, field_actor.c)
  until the area changes, without a flag. The berry fed last is in RAM (not the save, yet).
- **Reactions:** a berry's score is its strengths (`res/paperwhite2/berry_flavours.json`, now read from main, the bag's
  chart too) in the species' liked flavours less the disliked one's; the tiers and each tier's mood change are
  `res/paperwhite2/interact/interact.json` (provisional), the species' flavours `species_flavours.json` (only test
  entries: Patrat likes sweet, dislikes sour, favourite Oran; Watchog likes sweet and bitter), both written into
  `paperwhite2/interact_config.h` by `tools/paperwhite2/interact_data.py`. The editor edits both flavour files: a
  berry's item page has a Flavours section (five strengths and the chart as a preview, `berry_flavours.json`), and the
  Pokémon Editor a Berry flavours card per species (liked, disliked, favourite berry, `species_flavours.json`; a
  species with none has no entry).
- **Bubbles** are the follower's (`FollowingTalk_GetBubble`, `FollowingEffects_EmoteBegin`), over any actor, or over
  a friendly wanderer met (`FollowingEffects_EmoteBeginQuad`).
- **Places:** the hexagons' middles over the pair (86, 72), (128, 48), (170, 72) and under it (86, 112), (128, 128),
  (170, 112) (`sButtonPlaces`; closer together than at first, as the user's mockup, so the lists keep 17 pixels off
  the screen's edges), assuming the camera keeps the player near the screen's middle. The lists' wide hexagon is at
  its button's height, its outer end on the button's.
- **A friendly wanderer's meeting** (2026-12-21): global script 10257 in the same file, Wanderers above.
- **The standard behaviours** (2026-12-19): `res/field/scripts/global_10250.s`, global scripts 10251-10255 (its row of
  `GLOBAL_SCRIPT_TABLE` given a text bank of its own, `global_10250.txt`, under PAPERWHITE2), each taking the species
  in 0x8010 and the actor in 0x8013 and setting 0x8012 to 1 when the Pokémon left: Feed (its favourite: a heart and a
  dropped berry; loved: a heart; liked: happy; neutral: ellipsis, eaten; disliked: refused, sad; hated: angry), Pet
  (welcome at mood 2+, a dropped berry the first time after a liked berry, joining at the most; wary below; runs off at
  -3 or less), Battle (the menu closed, the battle with the mood's catch bonus, then gone), B (it runs off away from
  the player, gone) and Talk's usual (its cry and its mood as a bubble). Their texts name the species and the berry.
  Scripts write them with the script language's `interaction` block (`design/script-language.md`, "Pokémon
  interactions"), where a section left out is the standard.
- **The test Pokémon:** Route 19's Patrat (NPC 8, its spawn flag 0x223 removed so it is always there), script 13,
  written with the `interaction` block (2026-12-19; the original script is the `w2-original` tag's): a greeting in a
  speech bubble, then Feed, Battle and B the standard ones; in its Interact list Pet (the standard), Talk (a line in a
  bubble, then the usual Talk) and Play (welcome at mood 2+).
- **Debug:** Player... > Interaction test: the menu on the actor in front (the follower too), with two test entries in
  Interact, each choice shown as numbers with a note.
- **Text:** the lists' in `startmenu.txt` (`Startmenu_Text_Interact*`), Patrat's in `route_19.txt`.

### The C-Gear's berry page (2026-12-16; follow-ups 2026-12-17)

`design/pokemon-interaction.md` 6.5, the user's design: while the interaction menu's berry list (Feed) is open, the
touch screen shows a **berry page**: the C-Gear's loading screen art (`loading.png`) with its grid in the middle and
no centre animation, its plain tab bar (no tab raised), the page's own status bar (time, date, battery, status icons),
and over the grid the user's optional frame (`berry_page.png`), the berry's name (in the field's font), how many the
Berries pocket holds and what the player has learned of the Pokémon's flavours ("Likes: Sweet" and "Dislikes: Sour",
"???" before the player has seen the species react, "―" for none) on the left, the highlighted berry's flavour chart
(the bag's, 1.6 times larger) with its labels on the right, and its description across the bottom, as the bag's item
screen has them. It follows Up and Down and goes when the list closes (A or B), giving back the page that was showing
exactly as it was. Nothing else opens it.

- **The request:** the berry list calls `PaperWhite2_CGearBerry_Show(item, species)` on opening and on every scroll and
  `_Hide()` on closing (`include/paperwhite2/cgear_berry.h`, ARM9 main); the C-Gear polls it each update.
- **A mode of the page shown, not a page of its own** (a page change would free the page, losing its state: the
  DexNav's chosen Pokémon, Pocket's page, Home's edit mode; and two page changes would pause the top screen twice).
  The hosts (`CGearPages_Update` for DexNav, Map, Party and Pocket, `CGearSw_Update` for Home) hand the update to
  `CGearBerryPage_Update` (`src/paperwhite2/ov082/paperwhite2_cgear_berry_page.c`, compiled into overlays 79, 82, 84 and
  85 as the bars are, with the names `CGEAR_BARS_HOME`, `CGEAR_PAGES_POCKET` and `CGEAR_PAGES_PARTY` give it) once the
  page shows, and while it returns TRUE they do nothing: no touches, keys (L, R, START), tabs, darkening, grid drift
  or palette fade (Home's VBlank task and Party's and Pocket's VBlank work wait too). Any page, focused or not (the
  X focus can't be on while a script runs).
- **How it shows, and gives the page back:** in one VBlank, as the loading screen does: the bezel's BG gets the bezel
  and the loading screen's cells, the art's BG the page's art with its clock (and the loading screen in the bezel's
  cells), only BG0 and BG2 shown, the blend off (lit, though an event runs). Before that it keeps everything it will
  write: the two screens' buffers, the whole BG palette, the BGs shown and `BLDCNT`, the change's characters (status
  icons 620-661, loading screen 686-767) and, before each first use, the characters it draws in. When the list closes
  one VBlank puts all of it back, and the bars draw their clock and icons again. py-desmume, sub BG VRAM, palette,
  OAM and display registers compared before the berry page and after it, on Home, DexNav (a Pokémon chosen), Party,
  Pocket, Party with a slot's menu open and Map: byte for byte the same (only animated icons' OAM frames differ, which
  run on), with and without the user's art.
- **The background and the berry:** the canvas (x 16-239, y 32-167) is drawn in two layers. The **background**, once an
  opening: the grid's tile in every cell, the user's art over it, and the chart without a berry's shape (its core
  every berry's covers), each different tile once in the pool's first characters (44 with no art), sent with the page's
  first look. Then **each berry**: the canvas back to the background, the name, count, likes, description, labels and
  shape drawn over it, and only the cells that differ from their background packed, each different tile once, into
  the characters after the background's (up to about 215 in the tests: Aguav, three lines). **The moment the berry
  changes**, the screens' canvas cells go back to the background in the next VBlank (the chart without a shape and the
  art, no text), unless the new berry is whole by then, so the page never shows a berry that isn't the list's; the
  new one shows once whole. py-desmume, frame by frame after Down: the list's redraw and the page's blank land in the
  same frame, the new berry 4 frames later.
- **Its characters:** from the page's own that only BG1 and BG3 show (hidden while it shows): after the art up to the
  change's on the pages, the merged rings' and the sheet's place (40-306) and the picture's (512-619) on Home, then
  BG3's and BG1's screens as 128 more, at most a canvas's 476. design/cgear.md, "The berry page", has the budgets.
- **The grid's dots (fixed 2026-12-17):** every grid cell of the canvas showed 4 coloured pixels at its top left, and
  every one of the canvas's 476 cells took a character. The grid's tile was a `u8[32]` after the `u16` cell entry in
  the page's struct, 2 bytes off a word, and `MI_CpuCopy32` copies whole words: the copy into it and each copy out of
  it started at the word below, so every cell got the entry's 2 bytes (0xe2af, colours 15, 10, 2 and 14) for its first
  4 pixels and differed from the tile it was compared with. Proven in py-desmume: the tile in RAM and in VRAM (all 476
  cells in characters 40-515 on Home, each starting `afe2`), and the screen against the real loading screen: the 48
  pixels that differed in the top left 3 by 4 cells were exactly those. The tile is `u32[8]` now: outside the spinner's
  place the canvas's grid is the loading screen's to the pixel. "The grid doesn't align" was the dots: the grid's
  lines themselves were where the loading screen has them.
- **The user's art (`berry_page.png`, optional, 2026-12-17):** a 256 by 192 piece of the C-Gear's art member
  (`CGEAR_ART_BERRY_PAGE`, the last; `tools/paperwhite2/cgear_pages.py`, version 19), transparent by default. Only x
  16-239, y 32-167, clear over the chart's cells (x 136-215, y 48-119); up to 2 palettes in BG rows 1 and 2 (which
  nothing else shows meanwhile), whose 1 and 2 (the text's) and the grid's indices (3 and 4) are the loading screen's
  colours, 5-12 its own and 13-15 the theme's; at most 96 different cells as drawn over the grid (`BERRY_PAGE_BUDGET`:
  with 44 for the chart and about 240 for a berry, 380 of the 412 the Map page leaves at its default budgets). The
  build checks all of it, the editor's C-Gear page imports it ("Berry page", `cgear_import.py`) and its Sprite sheets
  list it; `res/paperwhite2/cgear/README.md` and `templates/berry_page.png` have the boxes. py-desmume with a test art
  (two framed panels, both palettes): drawn under the text, kept at a blank, given back byte for byte.
- **Drawing, and its pace:** the chart's renderer keeps a **cache** (`RadarChart_CreateCache`, `_FillCache`,
  `_DrawCached` in ARM9 main): once an opening, each pixel's sector and part of the polygon, its border or a spoke and
  whether one of their edges is near it (the right half the left's mirror image), with the samples of those that are
  and their colours all off and all on the shape; a berry's shape then tests only its own edges, and a near pixel
  whose samples are all off or all on it takes its colour. The charts are the old renderer's to the pixel (six berries
  compared in py-desmume). Text is drawn a glyph row at a time (`CGearBerryPage_DrawText`; the renderer copied a pixel
  at a time) with the small font's glyphs kept as drawn; the description is read once a berry; the packing compares
  words and finds a tile's twin by a hash. An update does steps until 4,400 OS ticks (half a frame) have gone
  (`DRAW_TICKS`), 13,000 until the first berry shows (`OPENING_DRAW_TICKS`).
- **Timings (py-desmume, Home):** Feed's A to the first berry 61 frames (1.0 s) before, **20 frames (0.33 s)** now (the
  background shows at 17); Up or Down to the new berry 29 frames (0.5 s) before, **6 to 8 frames (0.1 to 0.13 s)** now,
  of which the berry list's own redraw holds 5. A berry costs about 11,000 ticks (23,000 before the cache and the text
  changes). Dropped field frames: opening 6 (4 before), a scroll 0 or 1 (0 before) besides the list's own redraw.
  Drawing a whole berry in one update was measured too: a scroll 5 frames with one dropped every time, the opening 15
  frames with a 5-frame hold.
- **Layout** (screen pixels, constants at the file's top): the name at (24, 38) in the field's font, the count under it
  at y 56, Likes and Dislikes at y 84 and 96, the chart's centre (176, 82), radius 32, labels as the bag's, the
  description from (24, 132) in lines 10 pixels apart. The text's boxes, with the longest seen and a margin: the name
  x 24-135, y 38-53; the count y 56-67; Likes and Dislikes x 24-135, y 84-109; the description x 24-231, y 132-165;
  the labels Spicy x 150-201, y 38-49, Dry x 210-239 and Sour x 100-142, y 66-77, Sweet x 193-239 and Bitter x 104-159,
  y 110-121.
- **Colours:** palette row 13, the loading screen's colours with the text in its 1 and 2, and the chart in the indices
  its grid doesn't use: background 4 (the grid's), border 9, inside 5, spokes 6, the berry's shape in the theme's
  highlight (13) with the spokes over it in its main tone (14), and 7, 8, 10, 11 and 12 halfway blends for the
  anti-aliasing; so the shape follows the C-Gear's colour by skin and sex as the bezel does. The user's art's cells
  are in rows 1 and 2.
- **Text:** `dexnav.txt`'s `Dexnav_Text_CGearBerry*` and `Dexnav_Text_CGearFlavor*` (the labels as the bag's, the
  flavour names, the pair "Spicy, Sweet", "???", "―"); the count is Pocket's `Dexnav_Text_CGearPocketCount`. The
  species' flavours come from `PaperWhite2_Interact_GetSpeciesFlavours` (ARM9 main, `species_flavours.json`).
- **Renderer:** `RadarChart_Draw` (ARM9 main) is the whole chart, as the bag draws it; the berry page draws from the
  cache.
- **Cost:** the DS arena 0x1cde0 → 0x1bb40 (−4,768 bytes: ARM9 main +0xaa0, the chart's cache with its hot helpers
  inline, which made the fill about a third faster; overlays 79 and 85, the slot's top, 0x59c0 → 0x61c0; 82 0x5cc0, 84
  0x57c0); `HEAPID_FIELDMAP` 98 KB while it shows (63 KB before, measured the same way: the chart's cache 12 KB, the
  small font's glyphs kept 11.6 KB, the field font's glyphs 5.7 KB and its widths, the background's tiles), about
  229 KB left on Route 19, 15 KB more for a moment while the user's art is drawn in; freed when it goes;
  `HEAPID_FIELD_MENU` untouched.

### Redrawn font glyphs (2026-12-16)

The hack's build makes the font archive (`ARCID_FONT`, `a/0/2/3`) from the ROM's with the glyphs of
`res/paperwhite2/fonts/` in place (configure.py's `FONT_ARCHIVE`, `FONT_GLYPHS`; `tools/paperwhite2/font_glyphs.py
patch`): one PNG a glyph, `font<N>_<hex code>.png`, its cell's size (the small font, font 1: 10x10; the normal font,
font 0: 12x15) in 4 colours (white background, black letter, grey shadow, light grey third shade). A glyph's cell
holds its x, width and advance before its 2-bit pixels; a JSON of the same name changes them, and the font's packed
measured widths (gf_font.c's `GFL_FontGetCharWidthDynamic`: a 2-bit class a glyph, three common widths, then a hash
table of the rest) get the glyph's class for the new advance, which must be one of the common three (the small font's
11, 9 and 5). `dump` writes glyphs as a PNG with their widths, `preview` a line of text with the folder's glyphs. With
no glyphs the archive is the ROM's byte for byte. The first use: the small font's é (drawn like a capital, 6 wide), for
the user to redraw (templates in the Windows folder's `interaction-ui/font/`).

### Pokédex list: no opening, no Unova mode, Unova natives

The player has the National Pokédex from Bianca's gift in Aspertia (`PokeDexGiveNational` in `aspertia_city.s`), so:

- **No opening.** The X menu and the C-Gear start the Pokédex with `POKEDEX_START_OPEN`, whose cover (overlay 301,
  `pokedex_open.c`: wait for A, the halves slide up, a zoom and a fade) is skipped: `Pokedex_Init` (`src/ov302/pokedex.c`)
  treats it as `POKEDEX_START_LIST`, as the Y shortcut opens it, so the list (or the habitat list, by the saved mode)
  fades in. Overlay 301 is no longer loaded. Nothing closes with the cover; the list's own touch bars still slide in and
  out with its fades, as on every return to the list.
- **No Unova mode.** `PokeDex_SetMode` stores `DEX_NATIONAL` for `DEX_REGIONAL`, and `PokeDex_GetMode` reads a saved
  `DEX_REGIONAL` as national (`src/system/pokedex_savedata.c`), so every caller (the list's SELECT and buttons, the
  habitat list's, the Pokédex's states, old saves) lands on the National list. The list hides its UNOVA button and its
  name and ignores a touch there (`src/ov299/pokedex_list_{obj,bmp,ui}.c`); the habitat list (`src/ov304/pokedex_area_list.c`)
  takes the layout it has without the National Pokédex, one list button named National. The search is always national
  (`criteria->regional = 0` in `PokedexCommon_InitCriteria` and `src/ov300/pokedex_search_seq.c`).
- **Unova counts are of the species native to Unova**, national 494-649 (Victini to Genesect, 156;
  `PokeDex_PaperWhite2_IsUnovaNative`): `PokeDex_GetSeenNoUnova`, `PokeDex_GetCaughtNoUnova` and their permissive
  forms, which count the mythical ones too since the hack gives them in normal play (the user chose this), so
  `PokeDex_IsSeenAllUnova` and `PokeDex_IsCompleteUnova` need all 156 (`UNOVA_DEX_COMPLETE`, 297 in the original). Their users follow: the professor's
  evaluation (`PokeDexGetEvaluationParams` modes 2 and 3 in `global_10380.s`, and the Xtransceiver's
  `local_tvt_person_doctor.c`), `PokeDexIsComplete` 2 (seen all: Juniper's Permit, flag 0x88) and 3 (caught all: the
  Oval Charm, flag 0x89, and Game Freak's Unova diploma in `castelia_city_19.s`), and the fallbacks of `countSeenDexPokes` and the National
  evaluation without the National Pokédex. The evaluation's tables are rescaled to 156 (`PokeDex_GetEvaluationParams`):
  the "over 100" messages come after 100, and the two that say over 200 (seen 14, caught 29) are left out. Its
  messages in `global_10380.txt` say "native to the Unova region". The National
  checks (`PokeDexGetCount`, `PokeDexIsComplete` 1, the Shiny Charm, the trainer card) are unchanged.

### Pokémon Center attendants

The Centers' upstairs counters become local services (design/pokemon-center.md, which has the details). The first is
the Day Care attendant at the left counter, the Union Room's: `global_2100.s`'s `Script_2` under `PAPERWHITE2`, with
the Day Care's own commands. The second is Training Services at the right counter, the Global Terminal's:
`global_10105.s`'s `Script_1` under `PAPERWHITE2`, nine services for a party Pokémon in a scrolling list (Name Rater,
Move Relearner, Move Deleter, Hyper Training, Effort, Ability, Grooming, Poké Ball and Nature Services), with the
vanilla screens where the game has them and `PokemonCenter`'s actions for the rest. The third is the Wonder Trade at
the middle counter, the Wi-Fi Club's: `global_10100.s`'s `Script_1` under `PAPERWHITE2`, a party or Box Pokémon
traded for a generated one with the in-game trade's scene (`src/paperwhite2/ov012/paperwhite2_wonder_trade.c`). The
attendants share:

| What | Where |
| --- | --- |
| Their fees, rates and lists, which the user edits | `res/paperwhite2/pokemon_center/services.json` (schema beside it), written by `tools/paperwhite2/pokemon_center.py` into the generated `paperwhite2/pokemon_center_config.h` at build time; the Day Care's fee, Training Services' prices and requirements and the Wonder Trade's fee, rates and lists are read |
| Their script command, `PokemonCenter action, arg1, arg2, result` (0x2f7) | `src/paperwhite2/ov012/paperwhite2_pokemon_center_commands.c`; actions and fee IDs in `include/paperwhite2/pokemon_center.h` (the scripts include it): `GET_FEE` for a message, `WORD_SET_FEE` for one past 65535, `PAY_FEE` to pay in 32 bits, `PAY_BP`, and Training Services' changes to the party Pokémon in slot arg1. Word 2 is the money window's (`MoneyWinDisp`, `MoneyWinUpdate`), so a message can't keep a word there across them |
| The walk to the tube behind the counter and back | global script 2111, `RTCallGlobal SCRID_POKEMON_CENTER_ATTENDANT_TUBE`, for the attendant talked to (0x8011) |
| The Wonder Trade's actions | `WONDER_TRADE_CHECK` (the refusals, `WONDER_TRADE_CHECK_*`; `_NEVER_TRADEABLE` for `wonder_trade.never_tradeable`'s forms, the Spiky-eared Pichu, with the attendant's own words), `WONDER_TRADE_PICK_BOX` (the PC Box, which the script waits for), `WONDER_TRADE_ROLL_SPECIAL`, `WONDER_TRADE_START` (the trade, which the script waits for): a source `WONDER_TRADE_SOURCE_PARTY` with a party slot or `_BOX` with a Box position, tray × 30 + position |
| The Wonder Trade's names and nicknames | `services.json`'s `wonder_trade.languages`, packed into the system text bank `wonder_trade_names` (`\\from{wonder_trade.names}`, the hack's last bank, `TEXT_BANK_WONDER_TRADE_NAMES`) |
| The Wonder Trade's save data | flags `EVENT_FLAG_WONDER_TRADE_EXPLAINED` (0x937) and `EVENT_FLAG_WONDER_TRADE_SPECIAL_RECEIVED` (0x938), variable `EVENT_WORK_WONDER_TRADE_COUNT` (0x405a), the trades made |
| The Champion's discount | `services.json`'s `champion_discount_percent` (and `_battle_points`, `_items`), applied inside the fee (`PokemonCenterCommands_GetFee`) after the Hall of Fame (`EVENT_FLAG_0x0960`), so every action that shows a fee shows the one charged; arg2 added to a fee (the Day Care's own fee) isn't discounted. `GET_CHAMPION_DISCOUNT` returns it for each attendant's line |
| The Day Care counter's opening | `daycare.required_badges` (1), `GET_DAYCARE_BADGES` against `TrainerCardGetBadgeCount`; her first visit sets `EVENT_FLAG_0x0069` (the Day-Care Lady's "met" flag, which only picks her first greeting) |
| Battle Points in the money window | `BP_WIN_DISP` with `MoneyWinDisp`'s position: the window is the money window (`Field_SetMoneyWin`), so `MoneyWinDisp` or `MoneyWinClose` replaces it; it uses a word set of its own |
| The Wonder Trade's forms | `wonder_trade.forms` (weights a form, or `season`), packed as `WONDER_TRADE_FORM_SPECIES`/`_WEIGHTS`; the plan takes the season (`GameData_GetSeason`) |
| The special reward | `wonder_trade.special_reward`, packed as `WONDER_TRADE_SPECIAL_*`: the Spiky-eared Pichu, female (`gender`, `WONDER_TRADE_SPECIAL_SEX`, `PML_GenPID`'s sex) and holding a Zap Plate; `never_tradeable` (`WONDER_TRADE_NEVER_TRADEABLE`) keeps it from being sent back |

An ability swap changes the PID: evolution, form changes and breeding read the ability slot from its bit 16 (bit 0 for
Pokémon from before Black and White), so `CHANGE_ABILITY` flips that bit and moves the data's four blocks to the order
the new PID gives (`PML_PkmGetParamBlockCore` orders them by bits 13-17), as anything else that changes a PID must; the
Shiny Candy keeps those bits instead (`paperwhite2_shiny_pid.c`). The flip keeps shininess and, for bit 16, the sex.

A Pokémon of a form is made as the game makes a wild one (`enc_pokeset.c`): `PokeParty_CreatePkm`, then
`PokeParty_ChangeForme` (the form's ability by the PID's slot, sex and stats) and `PokeParty_SetDefaultMoves` (the
form's level-up moves), and its PID with the form (`PML_GenPID`). The US game's foreign species-name banks
(`species_names_ja.txt` and the others) stop at Arceus, so a later species keeps its English name in another language
(reading past a bank's end stopped the game); the hack adds Japanese names for Black and White's species
(`pokedex.languages.ja.name` in `res/pokemon/*/data.json`), so the Japanese bank goes to Genesect.

The Wonder Trade makes its Pokémon's PID with the game's own `PML_GenPID` for the generated trainer ID (shiny with
`PID_RARE_ALWAYS`, else `PID_RARE_NEVER`, so never shiny by accident), a random ability bit (bit 16) and the sex from the
species' ratio; `PokeParty_CreatePkm` then takes the ability, the sex and the level-up moves from it, as the game's own
generator does. A hidden ability sets its field (`PokeParty_SetHiddenAbil`) and keeps the PID. Its Box pick is the PC
Box in the Dream World's mode (`BOX2_MODE_DREAM_WORLD`, which only picks), with `Box2Param`'s new `wonderTrade` set:
the species flags it greys out by are every species but the excluded ones, and the title, the menu's Trade, the
refusal and the question are the trade's (`box2_bmp.txt` and `btl_pokeparam_box_main_save_init.txt`'s appended lines;
`scrcmd_proc_fld.c`'s PC clears the field, which its parameter doesn't).

### Forms

The hack's own forms of existing species, first the Spiky-eared Pichu (Pichu's form 1), from `res/pokemon` alone
(`docs/paperwhite2/design/forms-and-species.md` section 11, `include/paperwhite2/pokemon_forms.h`,
`src/paperwhite2/main/paperwhite2_pokemon_forms.c`):

- **Sprites:** a form's group is `forms.sprite_offset + form - 1`; the hack's are 66 on, without gaps. Their battle
  files follow the Substitute's and Arceus' palettes from member 15,065 (`GetPokemonDataIDBase`, `pokegra.c`), their
  icons the original ones (no index change), their icon palettes a table generated from the icons' PNGs
  (`PokeIcon_GetPalette`, `poke_icon.c`; `tools/paperwhite2/pokemon_forms.py` writes
  `paperwhite2/pokemon_forms_config.h`). `tools/data/pokemon_graphics.py` appends the files.
- **Pokédex:** `a/0/9/7` is packed by `tools/data/pokedex_data.py` from the species' `pokedex.forms` (the next-form
  table, the shapes, the height and weight orders), and the form names are the species' data, so a form keeps every
  later form's text in step. The Pokédex lists the forms of every species with `forms.count` above 1, unless
  `forms.pokedex` is false (Arceus and Genesect): `tools/paperwhite2/pokemon_forms.py` generates its form directory,
  and old saves' bits are remapped on load (Save expansion, below), so no C changes.
- **No evolution:** `forms.no_evolution` in a species' `data.json`; `CheckEvolveSpecies` (`evolution_check.c`) returns
  none for those forms, whatever the way of evolving, and the Info page's Evo shows them alone.
- **Form evolutions:** an evolution of a species' list may have `"form": n`, so that only form n evolves that way (an
  Alolan Vulpix by the Ice Rock, a plain one by the Fire Stone; packed in the method's high byte).
  `PaperWhite2_FilterFormEvolutions` in `CheckEvolveSpecies` clears the other forms' for every way of evolving (an item
  for another form has "no effect"); the evolved Pokémon keeps its form number. Eviolite (`CheckEvolution`) and the
  Xtransceiver Professor ask the form's own evolutions (`PaperWhite2_GetFormEvolution`): no boost for a form that can't
  evolve. The Info page's Evo filters each row by its form and names a one-form method's form; the Wonder Trade's
  pre-evolutions and the Evo family table carry a form where only one leads on. A form's record has no evolutions of its
  own. `docs/paperwhite2/design/form-evolutions.md`.
- **Personal data:** the regional Pokédex table is the personal archive's last file (`PML_PersonalLoadRegionalDexTable`,
  `poke_personal.c`), so form records can be added before it.
- **Followers:** a form's rows are followers with `"form"`; their object codes go after the last follower code in
  `generated/obj_codes.txt`, which `tools/paperwhite2/pokemon_forms.py` generates as `FOLLOWING_LAST_OBJ_CODE`, the
  end of `GetIndexOfObjID`'s followers (`field_actor_savedata.c`), so adding some changes no C. A form without rows
  follows as its form 0.
- **More forms than a species' original groups** (a 7th Rotom): `tools/data/form_groups.py` moves all the species'
  forms after the hack's groups and `species_data.py` gives its personal record the moved `sprite_offset`; its
  original groups stay, from the same folders, so nothing else moves. No code reads it.
- **Add form** (the editor's Pokémon page, `tools/paperwhite2/pokemon_form.py add|remove|record|icon|still`): copies a
  species or one of its forms as a new form (data, Pokédex text, art, optional record, followers), removes the hack's
  last form, toggles a form's record and imports its icon and stills. The design doc's section 11.5 lists every file.
- **Wonder Trade:** the forms the hack adds are received without being listed; `wonder_trade.excluded_forms` leaves one
  out (`tools/paperwhite2/pokemon_center.py`).

### Save expansion: the Pokédex for 1500 species

The hack's Pokédex save (`docs/paperwhite2/design/save-expansion.md`, built in its section 11;
`include/paperwhite2/pokedex_save.h`, `src/paperwhite2/main/paperwhite2_pokedex_save.c`). **No block's size and no
block's place changes**, so the save's layout is the original's and every old save loads:

| Block | Card offset (main, backup) | Size | What it holds in the hack |
| --- | --- | --- | --- |
| 0x1f, the Pal Pad's (`SAVE_BLOCK_PAPERWHITE2_POKEDEX`) | 0x1b200, 0x41200 | 0xd54 | **The Pokédex** (`struct PokeDexSave`): "PW2D" magic, version 1, the header's fields, `caught`, `seen` ×4 and `shown` ×4 for species 1-1504 (0xbc each), 1024 form bits ×4 (seen, seen shiny, shown, shown shiny), the form directory (128 `u16`: species in bits 0-10, count - 1 in 11-15), languages for species 1-649, 352 bytes free |
| 0x36, the original Pokédex (`PokeDexVanillaSave`) | 0x21400, 0x47400 | 0x4dc | The area's **mirror** for species 1-649 (languages 1-493), its form bits in the old order (the original 21, then the Pichu), written before every save, so PKHeX and older builds read the Pokédex |

- **On load** (`SaveControl_Create` and `SaveControl_Reload`, `PaperWhite2_PokedexSave_Sync`): a Pal Pad without the
  magic is an old save's, so the area is built from block 0x36; an area whose directory isn't the ROM's
  (`POKEDEX_FORM_LIST`, generated from `res/pokemon` by `tools/paperwhite2/pokemon_forms.py`) has its form bits remapped.
  All in memory: nothing reaches the card until the player saves.
- **On save** (`SaveControl_StartSave`, `SaveControl_StartExtraSave`, `PaperWhite2_PokedexSave_Mirror`): the area into
  block 0x36.
- **New game:** the table's init of block 0x1f is `initPokedex` (the area: magic, version, directory, `given`), of 0x36
  the original's (`PaperWhite2_PokedexVanillaSave_Init`).
- **The Pal Pad** (`getPalPadFriendListAddress`) is a list in `.bss` (3.4 KB of the budget), for the link trade, the GTS
  and Wi-Fi battles while they remain; it lasts until the power goes off.
- **Every Pokédex access** goes through `getPokedexSaveAddress` and `pokedex_savedata.c`'s functions; Easy Chat's
  (`pmsi_param.c`) took block 0x36 by ID and now goes through it too. Code must never take either block by ID.
- **Bounds:** `PML_PkmIsBadMonsNo` and the national counts stop at `POKEDEX_SPECIES_MAX` (the generated last species,
  649); the completion numbers, the evaluations and the bounds outside the save stay the original's until new species
  exist.
- **A form added in `res/pokemon`** needs nothing else: the directory follows `forms.count` (not for `forms.pokedex:
  false`), and saves remap on load. A species removed from the directory loses its form bits but form 0's.
- **Tool:** `python3 tools/paperwhite2/pokedex_save.py inspect|verify SAV` reads both copies, their CRCs and the
  Pokédex from either block (and says whether 0x36 is the area's mirror); `upgrade SAV OUT` does what the game does on
  load and at the next save, into a new file. Standard library only.

Never change a block's size: a block whose size differs from the card's fails its CRC in both copies, and the game
then loses the whole save (design doc section 2.4).

### New species

Whole new species, appended to `generated/species.txt` from 687 after `SPECIES_PAPERWHITE2_RESERVED_685`/`_686`
(`docs/paperwhite2/design/new-species.md`, sections 14 and 15 for what is built; `include/paperwhite2/species.h`,
`tools/data/species_list.py`):

- **One definition.** `tools/data/species_list.py` for the tools (real species 1-649 and 687 on, the Pokédex's less
  `"pokedex": false`), `editor/shared/species.ts` for the editor, and in C `PaperWhite2_IsAddedSpecies`,
  `PML_IsRealSpecies`, `PaperWhite2_IsPokedexSpecies` from the generated `PAPERWHITE2_SPECIES_*` counts. Loops never
  run "up to the last species" without them: 650-686 are the egg's, the Pokéstar Studios' and the reserved IDs.
- **Data from `res/pokemon/<name>/` alone.** Records, egg moves, cry volumes and text lines at the species' IDs; battle
  sprite and icon groups after the hack's form groups (made in the format of `"art_template"`'s files, Bulbasaur's by
  default); cries from wave archive 691; footprints at `species + 5`; the Pokédex's form slots after the last species.
  Nothing is a hand-kept index, and the C reads the generated bases (`GetPokemonDataIDBase`, `PokeParty_GetIconIndex`,
  `PokeIcon_GetPalette`, `getResIDFunc`).
- **The checks that took Genesect as the last species** take the added ones: the Pokédex's bad species, the Day Care,
  the party scripts, the Leaves' bad-egg trap, the regulation (an added species is never banned), the follower bound,
  the Wonder Trade's tables, the Info page's family table, the debug pickers.
- **Without added species the ROM is the one before** (each check folds to the original; see the design doc for the
  two compiler traps: macros for compound checks, no lines before a `__LINE__` allocation).
- **The Pokédex's numbering** (section 15 of the design doc; `src/paperwhite2/main/paperwhite2_pokedex_numbers.c`):
  - an added species' `pokedex.display_number` (650-9999 but 999, or none for "???"; two species with one number stop
    the build in `species_list.display_numbers()`); `PaperWhite2_PokedexDisplayNumber` gives the shown number
    everywhere one is printed (the list rows, the Info page and its registration screen, the summary, the PC box), 3
    digits under 1000 and 4 from 1000 (`PaperWhite2_PokedexNumberDigits`), "???" for none (999, which the Info page and
    summary already print so; the list row loads the Info page's "???", the box prints its own after "No.");
  - the National list is 1-649 as before, then the added species by display number (unnumbered last), each only once
    seen, with no rows for the numbers between (`PokedexSearchEngine_LoadList`, `PokedexCommon_CreateList`,
    `POKEDEX_LIST_SPECIES_COUNT` = `PAPERWHITE2_POKEDEX_LIST_COUNT`); a 4-digit row's name moves right only as far as
    the number needs;
  - search and sorts: the number order is the list's, A to Z is a/0/9/7 file 5 (now generated, with the PC box's search
    by name taking generated first-letter groups in `box_search.c`), height and weight as before;
  - SEEN and OBTAINED (the list, the trainer card, the scripts' counts, the battle's capture odds) count the added
    species; the National completion (the Shiny Charm, the diploma, the trainer card's star) and its evaluation stay on
    1-649;
  - `"pokedex": false` species: never seen or caught (their bits are ignored), no list row, search or box-search entry,
    no POKéDEX in the party menu, no INFO/START in the summary, left out of the detail screen's party and box lists, no
    registration page after a catch; their number shows "???" in the summary and box.
- **Followers, encounters, the Wonder Trade and the musical** (section 17 of the design doc): Add Pokémon copies the
  template's followers (`pokemon_species.py`, and `follower` to change them later), and remove and reuse delete them
  with their codes; a party member without a follower is passed over as an Egg is (`SelectFollower`, only with added
  species), where before it stopped every follower; wanderers use the follower's sprite. Encounters and the Wonder
  Trade take added species from their data as any other (the Wonder Trade never gives `"pokedex": false`, retired or
  excluded ones). A caught `"pokedex": false` species gets no "data was added" message (`btl_server_flow_sub.c`). The
  musical shows an added species with its art template's musical sprite (`PaperWhite2_GetMusicalSpecies`,
  `musical_mcss.c`).
- The vanilla Area page (never started in the hack) reads Bulbasaur's empty habitat for an added species.
- **The Applin line** (section 18 of the design doc): Applin 687 (No. 840), Flapple 688 (841), Appletun 689 (842),
  Dipplin 690 (1011), Hydrapple 691 (1019), Grass/Dragon, made with Add Pokémon from Budew; Gen 8/9 moves and abilities
  are the real ones now (the hack's added moves and abilities, below). Its evolution items, the **Tart, Sweet and
  Syrupy Apples** (unused items 120-122), are data only, used from the bag as stones (`docs/paperwhite2/items.md`);
  Dipplin evolves into Hydrapple levelling up knowing Dragon Cheer. The debug menu's Give item and Give Pokémon give
  them.

### New moves and abilities

New moves appended to `generated/moves.txt` from 560 and abilities to `generated/abilities.txt` from 165
(`docs/paperwhite2/design/moves-and-abilities.md`, section 12 for what is built; `include/paperwhite2/moves.h`,
`include/paperwhite2/abilities.h`, `tools/data/move_list.py`, `tools/data/ability_list.py`):

- **The battle's events are named** (`include/battle/btl_event.h`): `BATTLE_EVENT_*` (the event of a handler table's
  row and of `BattleEvent_CallHandlers`), `BATTLE_EVENT_VAR_*` (the keys of `BattleEventVar_GetValue` and the
  others), `BATTLE_EVENT_FACTOR_*`. New handlers use them, never the numbers.
- **One definition.** `move_list.py`/`ability_list.py` for the tools, `PaperWhite2_IsAddedMove`/`_IsAddedAbility` and
  the generated `PAPERWHITE2_MOVE_*`/`PAPERWHITE2_ABILITY_*` counts in C (`tools/paperwhite2/moves.py` and
  `abilities.py` write `moves_config.h` and `abilities_config.h`; `info` prints the lists).
- **Data from `res/` alone.** The move data, the names, descriptions and the learnsets take an added one as any other;
  Easy Chat leaves them out, so saved words keep their numbers.
- **The hooks** (each the original code without added moves or abilities: the lookups are macros that give the ID
  itself, and their functions and tables are built only with added ones):
  - `BtlvEffect_StartMove` and its queued path play an added move's `"animation"`, an original move
    (`PaperWhite2_GetMoveAnimation`, `src/paperwhite2/ov168/paperwhite2_move_animations.c`): the effect VM takes a
    move ID from 561 for one of its own effects;
  - `MoveEvent_AddItem` and `AbilityEvent_AddItem` look up the handlers of an added one's `"handlers_like"`, or its
    own (a row the hack adds to the table), registered with its own ID (`src/paperwhite2/ov167/paperwhite2_battle.c`);
    `AbilityEvent_AddItem` runs over the whole table (the original's `0x9e`);
  - Metronome picks from every move, the added ones too (`METRONOME_MOVE_COUNT`, `btl_calc.c`); Assist, Sleep Talk
    and Copycat have no bound;
  - `GetConditionByIndex` runs over the whole condition list (the original's 35), for a condition the hack adds;
  - the Move Effectiveness Preview leaves a move white against an added ability past the last it knows
    (`MOVE_PREVIEW_LAST_ABILITY`, Ripen now).
- **Added** (sections 13 and 15): Apple Acid 560 (data only), Grav Apple 561, Body Press 562, Fickle Beam 563, Dragon
  Cheer 564, Syrup Bomb 565 (data only, with the hack's condition); Bulletproof 165, Sweet Syrup 166, Ripen 167. A move or ability
  whose rule is new has its handlers in `src/paperwhite2/ov167/paperwhite2_battle.c` under `#ifdef` of its constant,
  declared in `include/paperwhite2/battle_handlers.h`, with its row at the end of `sMoveEventAddTable` or
  `sAbilityEventAddTable` under `#if defined(PAPERWHITE2) && defined(<constant>)` (the plain build has the constants
  too). Without the constants every hook is the original code. New handlers spell the handler commands and message
  kinds by name (`BATTLE_HANDLER_*`, `include/battle/btl_handler.h`).
- **Every added move needs** an `"animation"`, an AI `effect`, and its three "used" lines in bank 16, which
  `\from{added_moves.used}` writes from its name. Without those lines the battle shows no "X used Y!" message.
- **Move flags:** `MOVE_FLAG_BALLISTIC` (bit 14) marks the ball and bomb moves for Bulletproof; bits 15-31 are free. A
  flag is data (`flags` in `data.json`); the code reads it with `getMoveFlag(move, bit)`.
- **Engine pieces step 5 added** (section 15.2), each usable by later moves:
  - `MOVE_TARGET_ALL_ALLIES` (14): every ally, none in a single battle (the server's `CollectTargets*`); the view shows
    it as the user's side (`PaperWhite2_GetMoveViewTarget`), since its tables use 14 for a distant pick;
  - `CONDITION_SYRUP` (37) and `CONDITION_FROSTBITE` (38, the Entralink's Frost buffs): `CONDITION_ID_COUNT` 39 in the
    hack, the hack's conditions after the original turn-end list (`sConditionsAdded`, `btl_tables.c`), their messages and turn ends in `condition_effects.c` (a new condition
    is a constant, a row there, its cases, and data);
  - `BATTLE_EVENT_VAR_ATTACK_STAT` (0x54): the stat a move attacks with, which `BATTLE_EVENT_BEFORE_ATTACK_STAT`'s
    handlers may change (Body Press);
  - `BattleMon.critStage` (was `unk142`) is cleared on a switch or faint and passed by Baton Pass (a `// BUG:` fix the
    hack needs for Dragon Cheer);
  - `PaperWhite2_BattleServerStart` (from `BtlServerFlow_Create`) clears once-a-battle state (Sweet Syrup's bits);
  - Ripen's hooks in `item_handlers.c`'s Berry handlers (`PaperWhite2_Ripen`, `_RipenBerry`, `_RipenEnd`,
    `_RipenResistRatio`).
- **New battle messages** are appended to bank 18 (the "set" messages, three per message: the player's, a wild and a
  foe's Pokémon) and named in C by the generated `text/system/0018.h` (`Bank0018_Text_CoveredInSyrup`,
  `Bank0018_Text_GoingAllOut`).
- **An ability Mold Breaker ignores** goes in `sMoldBreakerIgnoredAddedAbilities` (`btl_tables.c`); one the AI should
  respect needs lines in `res/trainers/ai/basic.s` (Bulletproof's beside Soundproof's).

### Fairy type

`TYPE_FAIRY = 18`, after `TYPE_NULL = 17`, with Gen 6's matchups, on every screen that shows a type
(`docs/paperwhite2/design/fairy-type.md` has the research, the decisions and what is built). Every original check that
reads 17 as "no type" (Roost, STAB, Color Change, Conversion 2, the PWT's "any type") keeps its meaning.

- **Constant and text:** `generated/types.txt`, `res/types/fairy.json`; `TYPE_NULL` has a placeholder name ("???",
  `res/types/null.json`) so that the type name banks' message 18 is Fairy's (`text_sources.types()` no longer skips it).
  Easy Chat's type words stay the original 17 (`pms_words.py`'s `WORD_COUNTS["TYPES"]`), so saved sentences keep their
  numbers; `PMS_WORD_TYPE(TYPE_FAIRY)` is no word. The Pokédex search's `PokedexSearchMain_Text_Fairy`.
- **The chart:** `PaperWhite2_TypeChart[TYPE_CHART_SIZE][TYPE_CHART_SIZE]`, 19 x 19 (`include/paperwhite2/type_chart.h`,
  `src/paperwhite2/main/paperwhite2_type_chart.c`): row and column 17 all normal, Fairy's row and column Gen 6's, and
  Ghost and Dark normal against Steel (Gen 6). Read by the battle (`btl_calc.c`, Conversion 2's `GetTypeWeaknesses`
  over the whole chart), the trainer AI through it, the PWT's simulated matches (`wbt_system.c`, which had its own copy),
  the Move Effectiveness Preview, the HUD wedges' bounds and the Pokédex's Matchups.
- **Slots:** a screen's array of type labels has `TYPE_SLOT_COUNT` (18) entries by slot, Normal to Dark in 0-16 and
  Fairy in 17 (`PaperWhite2_TypeSlot`, `PaperWhite2_SlotType` in `type_chart.h`). `ORIGINAL_TYPE_COUNT` (17) is what
  the saves' per-type records and the original tables have.
- **The label:** `a/0/8/2`'s new member 182 (`res/graphics/app_menu_common/182.png`, 32 x 16, 4bpp), drawn in
  `033.pal`'s row 2 with its free colors 8 (fill) and 9 (edge), and the labels' shared 0, 14 (letters' shadow) and 15
  (letters). `AppMenuCommon_GetTypeIconCharFile` and `_GetTypeIconPaletteIndex` (`app_menu_common.c`) serve it for
  `TYPE_FAIRY`, so every screen that loads a label by type has it: the battle's move buttons and party list, the move
  tutor, the trade screen, the PWT book, the battle scenario, the Pokédex move panel. Packed as a new sized 4bpp
  resource; its header differs from the originals' (unsized, 1D 32 KB) and the game draws it the same, as
  `pokedex_gra`'s 137 is.
- **Screens with a label per type**, now by slot: the summary (`PSTA_TYPE_COUNT`, `p_status_local.h`), the bag
  (`typeIconChr`/`typeIcons` in `itemmenu.h`; its actor unit 55 instead of 54, which the original fills: with the 18th
  label the selected item's icon failed `ClActUnit_FindFreeActor`'s assert on changing pockets), the Pokédex entry (`allTypeChars`/`allTypeActors`, `pokedex_info.c`; its
  other languages' sheets have no Fairy label, so it keeps the game's), the Info page's Matchups (18 places, Fairy's the
  last), and the PC box, which has one more actor and character resource for Fairy (`BOX2_ACTOR_FAIRY_TYPE_ICON` 145,
  `BOX2_CHR_FAIRY_TYPE_ICON` 129; `actors[146]`, `chrRes[130]`).
- **Battle:** the move buttons' tile palette for Fairy is `a/0/1/1`'s new member 572 (`res/graphics/btlv/572.pal`, a
  copy of Psychic's 469 with colors 8-13 pink; `btlv_input.c`'s `FAIRY_MOVE_TILE_PALETTE`). The HUD wedges' colors
  (`res/paperwhite2/type_colors.json`, 19 entries read by `paperwhite2_type_icons.c`'s `TYPE_COLORS`/`TYPE_SHADES`, Fairy's last
  are its label's two colors, 17 a copy of Normal's for Roost's `TYPE_NULL`); the preview's bound is the chart's.
- **Guards** for a Fairy Pokémon where the original reads or writes past a table of 17: the game clear's type medals
  (`event_game_clear.c`) and the PWT's party main type (`wbt_tool.c`) count the original types only (no Fairy medal or
  Type Expert record: their saves have one per original type); the Hall of Fame's particles and plate palettes
  (`hall_of_fame_demo_main.c`) use Psychic's for Fairy; Cheren's Xtransceiver advice (`local_tvt_person_chelen.c`)
  reads messages 153-170 for a pair with Fairy. The Pokédex search lists Fairy as its 18th type
  (`POKEDEX_SEARCH_TYPE_COUNT`, `PokedexSearchMain_ListPosToType` by slot).
- **Data:** 22 species retyped as in Gen 6 and Charm, Sweet Kiss and Moonlight made Fairy (`res/pokemon/*/data.json`,
  `res/moves/*/data.json`). Types aren't saved per Pokémon, so caught ones change with their species.
- **Cheren's text:** `tools/paperwhite2/cheren_type_text.py` writes `local_tvt_person_chelen_type.txt` from the chart:
  a message whose weaknesses still match is kept as the game wrote it, the others and the 18 Fairy pairs are written
  in its words. Run it after any chart edit (`--check` says what would change).
- **Hidden Power** stays without Fairy (`hpTypes[16]`); Gen 6's stat changes are later work.
- **Fairy moves** (`fairy-type.md` section 12): Fairy Wind, Disarming Voice, Draining Kiss, Play Rough, Moonblast,
  Dazzling Gleam, Baby-Doll Eyes and Aromatic Mist, moves 566-573, data only (`moves.py add`, borrowed animations and
  AI effects; five names shortened to 12 characters), in 17 species' level-up lists and Teddiursa's egg moves;
  Dazzling Gleam at the Lentimas Town tutor (`move_tutors.json`) for 30 species. Basic AI's Soundproof list has
  Disarming Voice (`basic.s`, under `PAPERWHITE2`).
- **Fairy items** (`items.md`): the Roseli Berry (123) and the Fairy Gem (124), rows at the end of
  `sItemEventAddTable` under `PAPERWHITE2` with the resist Berries' and the Gems' common handlers and `TYPE_FAIRY`;
  `ItemEvent_AddItemCore` runs to `NELEMS(sItemEventAddTable)`; `PML_ItemIsBerry` counts the Roseli Berry.
- **Flower Shield, Fairy Lock, Crafty Shield** (574-576, `fairy-type.md` section 12.4): handlers in
  `paperwhite2_battle.c`; Fairy Lock's field condition (`FIELD_CONDITION_FAIRY_LOCK`, `btl_field.c`, `field_handlers.c`,
  checked by `btl_client.c`'s `IsMonTrapped` and Teleport), Crafty Shield's side condition
  (`SIDE_CONDITION_CRAFTY_SHIELD`, `side_handlers.c`, its message in `btl_string.c`'s `sSideMessages`); messages in banks
  18 and 19.
- **The Pixie Plate and Arceus's Fairy form** (item 125, form 17; `items.md`): `poke_tool.c`'s plate type and
  `PaperWhite2_GetArceusPlateForm` (`plist_item.c`, `box2_main.c`), `HandlerJudgement`, `IsArceusPlate`, the plate's
  handler row; the form's palettes after the hack's sprite groups (`PAPERWHITE2_PALETTE_FORM_FILES`, `pokegra.c`).

### Entralink roguelike (prototype)

`docs/paperwhite2/design/entralink-roguelike-prototype.md`: a run of Entree Forest rooms from
`res/paperwhite2/entralink/rooms/` (battles, item, rest and buff NPCs, dialogue, weather), from a cleared hub.
`src/paperwhite2/ov012/paperwhite2_entralink_run.c` (`include/paperwhite2/entralink_run.h`), the script command
`EntralinkRun` (0x2f8, `entralink_run_actions.h`) and global script 10498, hooks in `entree_forest_first_warp.c`,
`scrcmd_entree_forest.c`, `event_battle.c`, `btl_main.c`, `btl_server_flow_sub.c` and `btlv_scu.c`; data in
`res/paperwhite2/entralink/` (`tools/paperwhite2/entralink_run.py`, which also feeds the script text bank
`entralink_dialogue`). Step 3 (2026-11-15): the run's state and its own bag in ARM9 main
(`paperwhite2_entralink_run_state.c`, `GameData`'s bag pointer swapped as the party's is; hooks in
`myitem_savedata.c`, `itemmenu.c`, `b_bag_item.c`, `zone_weather.c`), the progress that persists in the Symbol save
block (`paperwhite2_entralink_progress.c`; hooks in `save_table.c`, `symbol_save.c`), the Nightmare Ball (`items.md`;
hooks in `btl_server_flow_sub.c`, `event_battle_return.c`, `pml_item.c`) and the back door's question. No event flags
or variables. Step 5 (2026-11-17): the doors' rooms drawn on entering a room, markers on the ground in front of them and over
NPCs (`src/paperwhite2/ov036/paperwhite2_entralink_markers.c`, a billboard system of its own; hooks in `fieldmap.c`;
art from `res/paperwhite2/entralink/markers/` and `npc_markers/` in the model table from member 24) and each round's
fog.

The battle side (the buffs, the bosses' protections, enemy scaling, the damage clamp, records and damage numbers) is in
`docs/paperwhite2/design/entralink-buffs.md`, phases 3-6: `src/paperwhite2/ov167/paperwhite2_entralink_battle.c`,
`src/paperwhite2/ov168/paperwhite2_damage_numbers.c` and `paperwhite2_health_bars.c`, with hooks in
`btl_server_flow*.c`, `btl_calc.c` (the inverse type chart), `btl_client.c` (`SC_DAMAGE_NUMBER`), `btlv_gauge.c` and
`btlv_effect.c`.

- **Run start (2026-12-21, audit):** `EntralinkRun_Start` forgets the room ambients' fades and flights
  (`PaperWhite2_EntralinkAmbientsReset`), since a run's room 1 has the last run's number, and raises the party's copies'
  max HP after `EntralinkRun_KeepParty` (`EntralinkRun_RefreshMaxHP`): the hub shop's max-HP cards, held by
  `EntralinkHubShop_HoldBought` before there were copies, apply from the first room.
- **Warping in from a script (2026-12-21):** `ENTRALINK_RUN_ACTION_WARP_IN` (49) chains the C-Gear's warp into the
  Entralink (`func_ov033_021773e4` → `EventEntralinkWarpIn_Create`, as the debug menu's
  `DEBUG_ACTION_WARP_ENTRALINK`) after the script's event, so the return spot, the Entralink's field
  (`GameData_SetForceSeasonSync`), the C-Gear's link shut down and the warp's checks all happen; `scripting.md` has
  how a script uses it.
- **The Entree's screens' art (2026-12-21):** each Entree screen shows its own backdrop and panels, the user's art
  (`docs/paperwhite2/design/entree-art.md`, targets `entree_*` of `res/paperwhite2/art/targets.json`), members 20-45 of
  the monolith's archive (`res/graphics/monolith/`, new files, no `#ifdef`: the Entree code is the hack's own).
  `Entree_ShowArt` (`paperwhite2_entree_menu.c`) loads a screen's sheet over the monolith's from character 0 (BGs 2/3
  and 6/7 share their characters), its backdrop on main BG 3 / sub BG 7 (the touch bar drawn on it again,
  `AppMenuCommon_LoadBarScreen`), its panels on BG 2 / 6 and its palette rows 0-11 / 0-10 into VRAM and the fade's
  buffer; `Entree_HideArt` loads the monolith's sheet (on the touch screen only as far as the art went, the touch
  bar's characters sit at 0x380 on), backdrop and rows back as the screen ends. The Status's rank bar keeps the
  original's tiles, copied to characters 1015-1023 and palette row 12. The Status and Records pages put their page
  number on the title bar between page arrows (`entree_page_arrows`, members 43-45: characters loaded on the text's
  BG, 2 by 3 map entries each, palette row 11), shown only where there is a page that way and touchable; the rows are
  16 px in from both edges. Tested in py-desmume with the user's save (menu, Status, Records pages 1 and 2 by keys and
  by touch, Buffs, back to the menu) and with a test art converted in and taken out again.
- **Clean screen changes, the lists' Pokémon, every list from the data (2026-12-21):** a changing Entree screen fades
  to black and back by its master brightness (`Entree_Cover`, `Entree_Uncover`, `Entree_EndTop`; stepped at VBlank
  by `Entree_FadeVBlank`), so its art loads while covered; `monolith_main.c` (`#ifdef PAPERWHITE2`) calls the step
  in `Monolith_VBlank`, starts both screens covered (`Entree_CoverAll`) and skips its fade-in wipe, and the screens'
  exits don't put the original art back when the Entree closes. The cause, proven frame by frame, is in
  `entree-art.md`, "Changing screens". The list description shows the entry's Pokémon on Nightmares, Bosses, Special
  and Catchable (`EntreeInfo_ShowSprite`, `paperwhite2_entree_lists.c`: `PokeGra_LoadClAct*` OBJs, main OBJ palette
  rows 14-15 in turn). The codex (Nightmares, Special) is made from the rooms' enemies by `entralink_records.py`
  (`records.json`'s `special_forms` removed); the first milestone names the final room's Pokémon
  (`Entree_GetFinalSpecies`); `entralink_run.py` refuses more than 16 boss and final rooms (the save's table). Since
  2026-12-21 the PokéStar Studios' species a room uses (`SPECIES_POKESTAR_*`, 652-684) are Nightmares too, and the
  save's limits live in `include/constants/entralink.h` (rooms 128, bosses 16, codex 64, cards 128, `ENTREE_LIST_MAX`
  160), which `entralink_progress.h` and the lists include and the packers and the editor read; every one is refused
  by a packer (`entralink_run.py` `check_limits`, `entralink_records.py`, `entralink_buffs.py`). The
  prototype doc's "The Entree's menu" has where every list comes from. `targets.json`'s new `guides` outline in the
  editor where the game draws over each screen's art.

### Palette variation

`docs/paperwhite2/design/palette-variation.md`: every Pokémon's colours turn a little by its PID's second byte (hue,
brightness, saturation; greys never). `src/paperwhite2/main/paperwhite2_palette_variation.c`
(`include/paperwhite2/palette_variation.h`), settings from `res/paperwhite2/palette_variation.json`
(`tools/paperwhite2/palette_variation.py`, also the reference transform); hooks in `mcss.c` (`MCSSSys_SetPaletteVariation`,
a pending individual for the next load), `mcss_tool.c`, `btlv_mcss.c`, `hall_of_fame_demo_main.c`, `pokegra.c`
(`PokeGra_LoadClActPaletteByBoxData`); the follower and the wanderers draw palettes of their own
(`src/paperwhite2/ov036/paperwhite2_actor_palettes.c`, hooks in `field_actor_billboard.c`, `billboard.c`,
`paperwhite2_following_field.c` and `paperwhite2_wanderers.c`). Editor: the Pokémon Editor's Palette variation card.

### Shiny variants (alternate shiny palettes, 2026-12-21)

`docs/paperwhite2/design/shiny-palettes.md`, "As built": a battle group may have up to three alternate shiny palettes
(`res/pokemon/<group>/shiny_2.pal` to `shiny_4.pal`) with weights (`shiny_variants.json`, schema
`res/pokemon/shiny_variants.schema.json`); a shiny shows one for life, picked from its PID's second byte (mixed, then
by the weights). `src/paperwhite2/main/paperwhite2_shiny_variants.c` (`include/paperwhite2/shiny_variants.h`) with
the table `paperwhite2/shiny_variants_config.h` from `tools/paperwhite2/shiny_variants.py`. The colours: the icon
archive's `ICON_BATTLE_VARIANTS_MEMBER` (battle alternates and each icon's, `poke_icons.py`) and the followers'
palettes member, version 2 (`overworld_palettes.py`). Hooks: `mcss.c` (`MCSSSys_VaryPalette`: every MCSS sprite with a
pending individual: battle, summary, evolution, trade, hatching, Hall of Fame), `PaperWhite2_VaryClActPalette` (the PC's
preview and the other `PokeGra_LoadClActPaletteByBoxData` screens), `paperwhite2_icon_palettes.c` (every icon screen
through `IconPkm_Read`; the `shiny` argument of the icon functions is a variant, `TRUE` meaning `shiny.pal`), the
battle command screen's icons (`btlv_scd.c`), and the follower's and wanderers' slots (`paperwhite2_actor_palettes.c`).
Not: the Pokédex and the field's "show Pokémon" picture (no PID: `shiny.pal`), the musical. Debug menu: Party, Make
shiny on a shiny of a group with alternates moves it to its next one (`DEBUG_SHINY_VARIANT`, "now shows shiny palette
n of N"). Editor: the Pokémon Editor's Shiny variants section (`editor/README.md`).

## Adding global scripts

A global script file's IDs are limited by its row in `GLOBAL_SCRIPT_TABLE` (`src/ov012/script_sys.c`), e.g.
`{ 2800, 2819, SCRIPTS_GLOBAL_2800, … }`. A script entry past the row's end assembles fine but fails
`FieldScript_ResolveSCRID`'s assert at run time, which shows "An error has occurred. Please turn off the power."
(found 2026-10-29: the Shiny Candy drop's script 2820). Before adding a script past a file's last ID, raise that row's
end under PAPERWHITE2, or put the script in a file with room.

[global-scripts.md](global-scripts.md) lists every row with its file, what it holds, the IDs used, the first free one
and how many are free, and the scripts the hack added, found by comparing each file's entries with the
`w2-original` tag. `python3 tools/paperwhite2/global_scripts.py` writes it again; run it after adding a global script
(and describe the script in its `HACK_SCRIPTS`), and `--check` says whether it is current.

**The user's art** (step 3): each sub-page can have a screen of art, a target of `screen_art.py`
(`res/paperwhite2/art/targets.json`, `pokedex_info_*`; `docs/paperwhite2/art.md`) whose source PNG is in
`res/paperwhite2/pokedex_art/`. Stats has it: `ARCID_POKEDEX_GRA`'s new members 131 (palette), 132 (tiles) and 133
(screen), and Data 134 to 136. Every sub-page's art is loaded with the page (`PokedexInfoPanels_CreateArt`) on sub BG 6, the buttons' BG, its
tiles allocated (so the buttons' windows never overlap them) and its palette in row 6 + the sub-page;
`PokedexInfoPanels_LoadArt` then only sets the screen, in the buffer for the next VBlank, before the page makes its
buttons. Loading the art at each change flickered: the screen went to VRAM a frame before its palette row was set,
and the old screen showed the new tiles. BG 6
is at priority 2, under the text's BG 7 (1) and over the grid (3); a sub-page with art draws no fills of its own. To
change the art: `screen_art.py convert pokedex_info_stats touch=res/paperwhite2/pokedex_art/info_stats.png --write`
(or the editor's Graphics & Palettes, Screens). The line above BST is the art's now.
