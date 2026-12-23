# Wild encounters

Paper White 2's wild encounters replace the original slot tables with data kept per species. Each species lists its
habitats, and the build packs them by area. The game turns an area's habitats into the encounter's slots, weighted by
rarity tier. The Encounter Editor (`editor/src/modules/encounters/`, the editor's README) edits all of it.

## The data

All files are in `res/paperwhite2/encounters/`, each with its schema beside it.

| File | What it holds |
| --- | --- |
| `settings.json` | The rarity tiers and their shares, and the level gate (`scaled` or `party`). The hidden ability's default chance (10%). Default battle styles. The rustling spots' rule. The outbreaks' share (40%). The editor's import settings. |
| `groups.json` | Groups of areas that a habitat names as `group:<id>`. The import makes one per parent zone with several areas, and the user adds their own. |
| `areas/<area>.json` | An area is an original table, `ENCOUNTERS_<AREA>`, shared by the zones whose header names it. The file has its per-step rates per method (`all_year` or per season, the original tables' values) and its kind of rustling spots (`grass`, `dust`, `shadow`). |
| `species/<species>.json` | A species' levels (min gates it, max caps it), battles, hidden ability chance, habitats and outbreaks, and as a wanderer (`overworld`: where it's met, `appears` both, steps or overworld; how it wanders, `wanders` random, aggressive or passive; `grass`, false for one that floats over it; how it goes, `leaves`, a list of run, fly, teleport and burrow, and how it comes, `arrives`, a list of rise, land and appear, one picked at random each time, by default fly and land for a Flying type or one that floats and run and rise for the rest; plugins.md, Wanderers; "Wanderers: how they come and go"). A habitat names areas or groups. It has one slot for its listed seasons, or `by_season`, giving each season its own methods, rarity, times and weather, plus extra conditions-engine clauses (`when`). A species without a file isn't found in the wild. |

The scaled level's percent and spread are the conditions engine's, in `res/paperwhite2/level_scaling.json`: 60% of the
party's level but at most 10 below it, ±15% of the party's level from 1 to 5 (plugins.md, Level scaling).

The first data came from `editor/scripts/export-encounters.ts`: the editor's import of the original tables, the
game's swarms (`SWARM_DATA`) and the zone headers. Running it again needs `--force` and replaces every edit.

## The rules

They are the same in the editor (`resolve.ts`), the packer's `odds` command and the game
(`paperwhite2_encounters.c`). `editor/tests/encounters-packed.test.ts` checks that the packer and the editor agree.

**Which candidates can appear.** A candidate is one habitat in one area for one season, or for all of its seasons. It
can appear by a method when all of these hold:
- its methods include that method;
- its seasons and periods include the current ones;
- its weathers do too, if it lists any: a weather means its whole group (`include/paperwhite2/weather_groups.h`,
  plugins.md's Conditions), so `WEATHER_RAIN` is gusty rain too and `WEATHER_FLAKE` every snow;
- the level gate reaches its minimum;
- its extra conditions hold.

Where the party is below every minimum among a method's own candidates in the area (Route 4's 14, Desert Resort 2's
17, early on), the gate is that lowest minimum instead, so the lowest-gated Pokémon still appear, at their minimum
level, and the area never goes empty (`LevelForGate`).

**Shares and levels.**
- Each tier present takes its share, split evenly among its Pokémon there. The tiers present are rescaled to 100%.
- The level is the scaled level ± the spread, kept within the species' minimum and maximum.

**Rustling spots** (method `rustling`, `ENCTYPE_GRASS_SHAKING`). The spots draw on their own habitats first, then on
the area's Rare, Very rare and Exotic Pokémon found by grass and dark grass that aren't among those yet. On top of that:
- **Shaking grass** gives Audino at 30%, the rest to those Pokémon.
- **Dust clouds and bridge shadows** give the game's items at 30% (decided when the spot is stepped on), otherwise a
  battle with those Pokémon.
- **No Pokémon there:** Audino every time in shaking grass, an item every time in a dust cloud or shadow.
- The kind of spot is the tile's when stepped on, and the area's in the editor.

**Outbreaks** replace the swarms.
- One is on each day, from the day and the save's daily swarm roll, once `FLAG_SWARMS` (0x960) is set.
- Its species take 40% of its places' encounters by its methods, and the rest is scaled down.
- The gates' bulletin board names its first area's first zone.

**Battles.**
- After the first wild Pokémon is made, its single, double and triple chances may make the encounter a double or a
  triple. The partners are of its family or anything there, by the same weights.
- A double needs two Pokémon that can fight and a triple three (with two, a triple is a double). Neither happens
  while fishing. A partner (NPC) still makes every encounter a double.
- If Intimidate or Keen Eye keeps a partner away, the battle takes the ones that came.

**Repel** (the user's decision, 2026-12-21: wild levels follow the party, so the original's "weaker than the lead"
no longer means anything). While a Repel is on, no random encounter happens, whatever its level: a step's in grass,
dark grass or a cave and a surf's, doubles and triples included, and N's Pokémon. A rod's bite still comes, as in
the original (the user, 2026-12-21: fishing stays available). Only a roaming
legendary comes through it (its own roll, `PaperWhite2_Roamers_Roll`). The encounters the player chooses or a script
starts are as before: a rustling spot's, a dust cloud's, a rippling spot's (also with a rod) and Sweet Scent's were
never kept away by a Repel in the original (they are "forced"; no level test at all) and still aren't; a wanderer
still keeps away from the player under a Repel when it is weaker than the lead, and is fought when touched; static
and scripted battles have no Repel test. The code: `EventWildBattleCall_CreateRandom`
(`src/ov036/field_encount.c`) returns no encounter, and `FieldEncount_CheckLevelRepelled` (`src/ov036/enc_pokeset.c`)
no longer tests the Repel's level (which never applied to a rod).

**Lead abilities and the rest** work as before. They read the slots that the candidates become:
- Magnet Pull and Static;
- Hustle, Pressure and Vital Spirit;
- Intimidate and Keen Eye;
- Synchronize, Cute Charm and Compound Eyes.

**Extra conditions** see the whole context. Before a step's, a rod's or a rustling spot's encounter, the field's
overlay fills the context with the game's part and the field's: the exterior and the player's tile. So a habitat's
`when` can test the terrain or indoors and outdoors (`PaperWhite2_EncountersField_SetContext`).

**No Pokémon, no encounter.** Where no candidate can appear, a step, Sweet Scent, a rod or a rustling spot gives no
encounter: no slot, no battle, "Not even a nibble". An empty slot of an original table (species 0) gives none either.

## The build

`tools/paperwhite2/encounters.py` validates the files and packs them into one member after the 135 original tables
of `a/1/2/7` (`configure.py`'s `HACK_ARCHIVE_MEMBERS`). Its docstring has the byte layout, and
`include/paperwhite2/encounters.h` has its structs.

- `encounters.py check` prints the sizes against the runtime's limits: 4 KB per area block, 64 candidates per method
  and area at one moment (the busiest season, time and weather group, as the runtime filters them before taking its
  slots), 128 outbreak entries, 8 tiers.
- `encounters.py odds AREA METHOD SEASON PERIOD WEATHER SCALED [PARTY]` prints a place's odds from the packed member.

`encounters.py habitats DIR` writes the Pokédex's Habitat List from this data, and the hack's build packs `a/2/9/6`
from what it writes (`configure.py`'s `HACK_GENERATED_DATA`). `res/pokedex/habitats/` stays the template for each
area's other fields and its species' order. The original list has seasons only, and holds 30 species an area (31
areas have more, Pinwheel Forest 78), so an area with more keeps its first 30 there (the build says which, as a note);
it still gives the areas and their kinds of habitat (from all the species, not the 30). Nothing counts on its 30
for completion: the stamps, the area list's marks and the habitat NPCs' `PokeDexCheckHabitatList` count every
species of the area from the Habitat Dex's lists (`PaperWhite2_HabitatDex_GetStates`, below).

**The Habitat Dex.** The same command writes `paperwhite2_habitat_dex.bin`, which `habitat_data.py pack` makes the
member after the areas: every Pokémon of each area, one entry for each method of each habitat, outbreak and shaking
grass's own species, with its seasons, times, weathers and rarity, sorted by method, rarity and number, and each
area's walking terrain (`habitat_terrain`: the `area_terrain` of most of its encounter areas with walking Pokémon)
for its walking icon (`include/paperwhite2/habitat_dex.h`, version 2). The Habitat List's screen shows it
(`src/paperwhite2/ov303/paperwhite2_habitat_dex.c`, hooked in `src/ov303/pokedex_habitat.c`; plugins.md, Habitat
Dex): the area's Pokémon the player has seen by one of its methods (walking, dark grass, surfing, fishing) or all of
them, with their seen and caught marks, in pages of a 6 by 5 grid, filtered by season, time and weather in a bar of
the Area icons. Walking lists its special version too (shaking grass and its own species, dust clouds, bridge
shadows), surfing and fishing theirs (rippling water), and a Pokémon met only by a special method shakes its icon
(since 2026-12-21; before, no special method was listed). A Pokémon is listed once, at its first method that isn't
special, else its first. The filters can't tell a habitat's extra conditions (`when`), so those Pokémon show
whenever their seasons, times and weather allow. Info leaves the list for the Pokédex's page
(`PaperWhite2_HabitatDex_SetInfoList`, taken by `PokedexCommon_LoadHabitatSpecies`), so the page opens on the Pokémon
chosen, on its Area. The map and the areas are the original's.

**Completion.** A kind of habitat (land: walking, dark grass and shaking grass; water: surfing and rippling water;
fishing: both rods) is seen or caught when every Pokémon of the area's Habitat Dex entries by its methods is, the
whole area, never a page or a method's list (`src/paperwhite2/main/paperwhite2_habitat_dex_states.c`, in main). That
gives the Habitat List's stamps and the area list's marks (`PokedexCommon_BuildHabitatList` and `_BuildHabitatSummary`
in `src/ov302/pokedex_common.c`) and the script command `PokeDexCheckHabitatList` (`src/ov036/scrcmd_leaves.c`), which
the original's habitat NPCs use for their rewards: Virbank Complex (land, seen), Pinwheel Forest and Route 3 (all
three kinds, seen) and Reversal Mountain (land, seen). Until 2026-12-21 all of these counted the original list's 30,
so 31 areas could be stamped, and those NPCs pay out, with most of their Pokémon unfound (Pinwheel Forest's Poké Ball
stamp with 48 of its 78 Pokémon unseen, checked in the emulator). The special methods' Pokémon count too, as in the
original, and the Habitat Dex's grid lists them (since 2026-12-21): walking with shaking grass, dust clouds and bridge
shadows, surfing and fishing with their rippling water, each such Pokémon's icon shaking where it is met only that way
(Audino in most areas; 45 areas have one; plugins.md, Habitat Dex). `encounters.py habitats` checks, for every area
and kind of habitat, that the grid's methods list exactly the species that completion counts and that the Habitat
List's uncut list has (`habitat_dex_check`), and fails the build if not. The Pokédex's area map (archive 176) isn't
regenerated yet.

**The Pokédex Info page's Area.** `encounters.py`'s `area_index` (plugins.md, Pokédex, Area) shows a species' rows as
walking, dark grass, surfing and fishing, each with its special version (rustling spots, rippling water) as marks.
A walking row's icon is its areas' terrain, which no area file holds: `area_terrain` makes it a bridge where the area
has only bridge shadows (`spots` `shadow` and no grass rate), sand on Route 4 and in the Desert Resort, puddles in
Icirrus City, the Moor of Icirrus and on Route 8, cave floor in a `dust` area or a building (`AREA_FLOORS`), else
grass. A new area on sand, puddles or a building's floor goes into those lists (`encounters.py area-index` prints each
terrain's areas).

The original tables are still packed. A zone whose area has no file keeps its table and the original slot code, with
the species-0 guard.

## The API

`PaperWhite2_Encounters_Build` (main) answers "what can appear here by this method now". It takes a context, a method,
the spots' kind, the day's outbreak and a random state, reads the loaded data, and writes only its result. That
result is the slots, their weights, each one's candidate, and where it came from: the method, the spots' pool,
Audino, or the outbreak. The encounter's `PrepareSlots` and `SpotGivesItem` call it, and a viewer (the Dexnav) can
too, with its own state, without touching the next encounter. Read-only getters give the header, the current area,
its number, a candidate and the day's outbreak.

## The hooks

| Where | What |
| --- | --- |
| `EventData_LoadEncData` (`src/ov012/eventdata_system.c`) | After the table: `PaperWhite2_Encounters_Load` reads the area's block, and its rates for the season replace the table's. |
| `CreateEncountManager` (`src/ov036/enc_pokeset.c`) | With the new data, dark grass doesn't roll the double battle itself. |
| `FieldEncount_PrepareActiveSlots` | `PaperWhite2_Encounters_PrepareSlots`: the candidates become the slots (up to 66), weighted by `PaperWhite2_Encounters_PickSlot`, slot function 4. |
| `FieldEncount_GenWilds` | Room for 66 slots; no slots means no encounter. |
| `FieldEncount_GenWildsCore` | A species-0 Pokémon isn't counted. The first Pokémon's battle styles may add one or two partners. |
| `EventWildBattleCall_CreateRandom`, `BtlSetup_CreateFishing`, `FieldEncount_SetupNormal` (`src/ov036/field_encount.c`) | Room for three, and the triple's battle style. |
| `BtlvScu_StartEncount` (`src/ov167/btlv_scu.c`), `GetClientAIFlags` (`src/ov167/btl_main.c`) | The wild triple's intro and AI. |
| `FieldEncount_SetupFromData` | The candidate's hidden ability chance. |
| `GetEncountIndexForPreferredType` | Room for 66 slots. |
| `getSwarmLevelRangeFromData` | The day's outbreak's zone. |
| `CreateRandomPhenomenonEvent` (`src/ov036/effect_encount.c`) | The field's context; dust clouds' and shadows' item chance; shaking grass's kind for the slots. |
| `BtlvCore` (`src/ov167/btlv_core.c`), `b_bag_main.c` (ov286) | With three wild Pokémon up, the ball's message says three. |

Main's BSS holds a 4 KB block, the outbreaks and the slots' weights, about 7 KB in all, and the species table (a byte a
species, 1 KB at most), which the member's version 2 adds after the area blocks.

## Wild triples

The battle engine's triple setup (`BtlMain_SetupAloneTriple`) works for a wild party of three. Only its intro needed
a wild version, `BtlvScu_EncountWildTriple` in `src/ov167/btlv_scu.c`: the three wild Pokémon appear as a wild double's
do, with a message that groups the same species: "Oh! Three wild X appeared!", "Oh! Two wild X and a wild Y
appeared!", or "Oh! A wild X, Y, and Z appeared!" (`Bank0019_Text_OhThreeWildAppeared`, `_OhTwoWildAndWildAppeared`,
`_OhWildAppearedThree`, the battle bank's messages 201 to 203). The
player then sends out three as in a trainer's triple battle. The field side is in `src/ov036/field_encount.c`:
- `params[3]`;
- `FieldEncount_SetupNormal` makes `pokeCount` Pokémon, with battle style `pokeCount - 1`;
- `CreateRandom`'s fallback when fewer came than the battle needs (Intimidate or Keen Eye).

A wild triple's foes get a wild double's AI flag (`GetClientAIFlags`, `btl_main.c`). The Poké Ball check already counts
the live foes, so a ball can't be thrown while more than one is up, and with three up its message says three
(`BBagMain_Text_ItsNoGoodItsThree`, `BALL_ERROR_THREE_WILD`). Fishing is always a single battle, which the editor
notes.

## Wanderers: kept, and the route's population

The user's two requests of 2026-12-21, built together (code: `src/paperwhite2/ov036/paperwhite2_wanderers.c`, the
store in `src/paperwhite2/main/paperwhite2_wanderer_store.c`; plugins.md, Wanderers, has the rest of their behaviour).
Before, a menu, the Bag or a battle rebuilt the field and its wanderers started again from none, so opening and
closing a menu rerolled them (for a rare or shiny one); and only the 3 near the screen existed, so running or biking
left them behind where they rose and a route felt empty ahead.

**Kept.** The wanderers live in ARM9 main (`WandererStore`, 16 records of 76 bytes then, 88 since the ways of coming and going, 1.4 KB of BSS; 21 of 120 since the seams, below): a battle unloads
overlay 36, whose BSS goes with it. The field's going (`PaperWhite2_WanderersReset`, from `FieldRoutine_Open` and the
unload, as before) now only forgets their billboards and effects: one walking ends on the tile it was going to, one
rising is up, one sinking is gone. The next field draws those near the screen again, standing where they were, with
the same species, form, level, PID (so shininess and sex), state and time left. They're still while the field is
gone and while an event or a menu runs. So a menu, the Bag, the party, the C-Gear's apps, a save, a trainer's or a
step's battle keep them all. Only a zone change (a warp, a door, or walking into the next zone of the matrix) starts a
new population, besides their own going over time; at a seam those on the screen leave in their ways ("Wanderers:
leaving at a seam").

- **After its own battle** (the record is marked as the touch starts it, `store->battle`, and settled at the next
  field by the last battle's result): beaten (`BTL_RESULT_VICTORY`), caught, fled (Roar, Whirlwind, its own escape) or a
  draw, it's gone; the player ran (`BTL_RESULT_FLEE`): it goes, in view, as soon as the field is back (since the
  same day's later request, "Wanderers: how they come and go"; before, it stayed and kept away for 5 seconds, and
  late-game players who run often kept walking into the same one). A loss whites out, which changes the zone.
- **Not kept:** past a soft reset or a power cycle (main's BSS starts empty; the save doesn't hold them), which is the
  original's reset as ever. Overlay 36's own state (the sweep, the touch, the sparkles) starts again with each field.

**The route's population.** Instead of 3 rising near the screen, a zone's wanderers are spread over the area round
the player, and only those near the screen are drawn.

| | |
| --- | --- |
| Area | the tiles within 24 of the player each way (49 by 49), where the map's chunks are loaded and of the player's zone (`GetZoneIDAtMatrixXZWorld`) |
| Spawn tiles | as before: encounter type `ENCTYPE_GRASS` or `ENCTYPE_GRASS_RARE` (tall and dark grass, and the ground of caves and deserts that step encounters use) |
| Density | one wanderer for each 16 such tiles in the area, at least one where it has any, 16 at most (`WANDERER_TILES_EACH`, `WANDERER_POPULATION`) |
| Spacing | none within 4 tiles of another (5 or more apart by the larger axis, `WANDERER_SPREAD_MIN`; 8 or more twice as likely, 11 or more four times), none within 2 of the player, and never where a screen's tiles round the tile (8 by 6 each way) already hold 3, the on-screen goal (`WANDERERS_MAX`) |
| Drawn | by where the field camera shows its tile's ground (see "In view" below): those whose sprite would be within 32 pixels of the screen, forgotten (their data kept) past 64; at most 5 at once (`WANDERER_ACTORS`, each with its palette slot) |
| A full view | none is drawn as it comes near, or rises in view, while 3 are drawn near the view (within the 32 pixels, `WANDERERS_MAX`) or the screen holds 8 sprites (`WANDERER_CROWD`: every billboard shown there, the player, the follower, NPCs, ambients and wanderers); it waits as data until there's room |

- **The sweep** finds the tiles: a row of the area a frame (49 tiles; 4 rows a frame for the first 3 sweeps after a
  population starts, so a new zone fills within about a second), counting the zone's grass for the density and
  picking a tile by weight in each of 7 bands of rows (ahead of the player, the way it faces, 3 times as likely). At
  its end as many as the area lacks are placed, one a band, each checked again (one a frame since 2026-12-22, and only
  the chunks' spawn tiles have their terrain read: "Wanderers: the frame's cost"). Its cost: the field kept its 30
  frames a second standing in Route 19's grass in py-desmume (300 updates in 600 frames), and running matched the old
  build's rate.
- **Placed off the screen:** data only, standing still (no pathing off the screen, and no teleport), its time out (20
  to 40 seconds) counting; when it's up it goes unseen. It comes into view already standing there, drawn a little
  before (its sprite asked for 32 pixels out). Running into an area shows the ones placed there.
- **Placed in view** (within the drawn range): it rises out of its grass, or appears in its dust cloud, as before, at
  most one every 2 to 4 seconds (the old spawn's pace, and 2 seconds after the field opens); in view it wanders, steps
  and sinks as before. One that leaves the drawn range stops where it is (a step ends on its tile).
- **Records:** 16. One placed when none is free takes the place of the farthest outside the area that isn't drawn;
  ones left outside the area don't count for its density and keep their time.
- **Room:** a wanderer that comes onto the screen when no actor slot is free or its sprite can't load
  (`FldBillboardActor_CanLoadObjCode`, the sprite cache's room) goes, unseen, rather than stand there invisible. One
  whose sprite takes over 5 seconds to load is let go of (gone if it was rising, kept as data otherwise).
- **A full view** (2026-12-21, the user's playtest: patches of grass commonly showed 4, and a spot of Floccesy Ranch's
  wheat had 10 or more sprites on screen): each frame, before the wanderers are placed, `Wanderers_CountView` counts the
  field billboard scene's shown billboards on the screen (the wanderers' own by their tiles, with those still loading)
  and the wanderers drawn within 32 pixels of it. While that's 8 sprites or 3 wanderers, none is drawn as
  it comes near and none rises in view; it stays data, its time counting, and is drawn standing when there's room
  (NPCs are never held back). One not drawn blocks no one (it's no wall the player can't see); if the player or an
  actor stands on its tile when it would be drawn, it goes, unseen.
- **In view** (2026-12-22, the user's report from Virbank City: from the street over the canals, wanderers on the
  water at the top of the screen popped out of existence, and back as the player walked a few tiles toward them).
  Drawing and forgetting went by a box of tiles round the player (drawn within 10 by 8 each way, forgotten past 12 by
  10), but the field camera is tilted, so ground below the player's shows farther up the screen than flat ground
  does: in py-desmume, with the player on the street at (210, 669) and a Wingull on the water 56 units (3.5 tiles)
  lower at (219, 658), it was forgotten as the player stepped to 11 tiles from it, its feet then at y 33 on the screen
  and the bird plainly drawn there the frame before (on flat ground there, 10 tiles north is y -3; water 4 tiles down is
  on the screen up to about 15 tiles north). Now `Wanderers_ViewAt` projects the wanderer's feet (its tile's centre
  at its ground's height) through the field camera's matrices, as `NNS_G3dWorldPosToScrPos` does but without its
  division: the camera is flushed to G3D's global state once a frame (`Wanderers_ReadView`, as the field's render does
  before it draws), and the point is compared with the screen's edges in clip coordinates, each margin a pixel's
  width or height there times its pixels. Its sprite would show within 16 pixels each side of its feet and 32 above
  them (`WANDERER_SPRITE_SIDE`, `WANDERER_SPRITE_HEIGHT`); it's drawn within 32 pixels past that
  (`WANDERER_SHOW_MARGIN`) and forgotten past 64 (`WANDERER_HIDE_MARGIN`), so one at an edge isn't made and forgotten
  again. The same test places one in view (rising there, as before), counts the sprites on the screen for the full
  view (the billboards by their positions, with their heights), and ends a run once the runner is off the screen.
  Only those within 20 tiles of the player are projected (`WANDERER_VIEW_TILES`, a cheap pre-filter), and without a
  camera the old boxes of tiles are the fallback. The spacing's "screen's tiles round a tile" and a run's path goal
  stay in tiles (they're about the ground, not the view). Tested in py-desmume: the same Wingull stays drawn at 11, 12
  and 13 tiles (its feet at y 26, 19, 13), and every draw and forget walking Virbank City's canals and Route 13's two
  levels (with the debug menu's Walk through walls) came off the screen: drawn with its feet at x -48 or 303 or y 254,
  forgotten at x 337, y 289, or 20 tiles away at y -58. Cost: at most about 80 projections a frame while a population
  fills (the sweep's grass tiles, Route 13), a few otherwise.
- **Repel, the encounter chain, the DexNav:** as before. Each wanderer's Pokémon is still picked at its spawn by
  `EventWildBattleCall_PickWanderer` (the chain's shiny and hidden ability rolls, the debug overrides), and the Repel
  test is made at each step it takes. A Repel'd wanderer off the screen stands still anyway.
- **Memory:** ARM9 main +1,216 bytes (the store), overlay 36 +1,536 bytes (code; its own state 104 bytes smaller, the
  2 more palette slots 112 bytes larger), so the DS arena 2,752 bytes smaller (105.4 KB to 102.7 KB left); no heap; up to 5
  wanderer sprites and palettes in VRAM instead of 3, each only for one drawn (design/memory.md).
- **Proven in py-desmume** (2026-12-21, the user's save, Route 19): the Bag and the party closed with the same 5 and 6
  wanderers (species, level, tile); the old build lost them (1 Watchog before the Bag, none after); a battle the
  player ran from kept the touched Pidove and the 5 others; a won battle removed only the beaten Pidove; running east
  showed the 3 placed 16 to 23 tiles ahead standing as they came into view (on screen 1, then 2 and 3).
- **Measured in py-desmume** (2026-12-21, the user's save, debug No wild encounters, 3 random walks of 150 seconds each
  on Routes 19 and 20 from the debug warp, a sample every 10 frames; `NEIGH` is how many wanderers, drawn or not, stand
  within a screen of each one): before (3 apart), with
  wanderers in view (8 by 6 round the player) 1 in 55% of those samples, 2 in 22%, 3 in 21%, 4 in 1.5%, and NEIGH 4 or
  more 11.9% (mean 2.75); 5 apart alone, in view 1 52%, 2 40%, 3 6%, 4 2.1% (wanderers walking together, or the
  player bringing two groups into one view), NEIGH 4 or more 1.1% (mean 2.23); 5 apart with the full view's hold, in
  view 1 49%, 2 39%, 3 12%, never 4 (1,415 samples), NEIGH 4 or more 2.8% (those held back as data are counted).
  The final build (the same rules, with
  a cheaper count of the wanderers' own billboards) gave in view 1 41%, 2 51%, 3 8%, never 4. The hold, proven
  on Route 20 with the view's sprite count raised to 8 after `Wanderers_CountView` (as if 8 sprites stood in view,
  by an exec hook): free, 20 wanderers newly drawn in 150 seconds; held, none drawn in 150 seconds while up to 3 stood
  as data in view; released, 13 drawn in the next 100 seconds. The real count in Floccesy Ranch's wheat by the
  breeders (52,42) was 9 (player, follower, 4 NPCs, 3 ambients), matching the field scene's billboards in view, and
  no wanderer was drawn there; this save's ranch (December, afternoon) never showed the user's 10 or more with
  wanderers, so the crowded spot itself wasn't reproduced.

## Wanderers: a rare friendly one

The user's design of 2026-12-21 (code: `src/paperwhite2/ov036/paperwhite2_wanderers.c`, its script global 10257 in
`res/field/scripts/global_10250.s`, the enraged battle in `src/paperwhite2/ov167/paperwhite2_enraged_battle.c`;
plugins.md, Wanderers, "Friendly ones", has the mechanics). 1 passive wanderer in 100 is friendly
(`WANDERER_FRIENDLY_PERCENT`, rolled at its spawn and kept in its record). It doesn't keep away from the player (it
wanders at random, never into the player), lives 20 seconds longer, and a music note pops over it every 4 seconds
(the field's own note bubble). Touching it, or A in front of it, opens the Pokémon interaction menu
(design/pokemon-interaction.md) instead of a battle: a note and its cry, "The wild [Pokémon] seems friendly!", then
Feed, Battle and Interact (Pet and Talk), each used once a meeting, greyed after. Its first meeting starts its mood at
friendly (2), so Pet is welcome without a berry first; it remembers the meeting (mood, what was used) while it's out,
until the zone changes.

**The bubbles' height** (2026-12-22, after the user's playtest: the note sat well above a Pokémon in the water, and a
little high in grass). Its note, and the "!" or note as it's touched, stand 3 pixels over the top of its sprite as it's
drawn (`WANDERER_NOTE_GAP`), not at an actor's height: the first drawn row of its facing's face (each facing's
animation's first face, read as it's shown, `PaperWhite2_ActorSprite_GetFaceRows`), less what the water cuts off it and
what deep sand sinks it. `FldeffEmotionBubble_SetPos` takes a lift over an actor's height, as the camera sees it
(1 unit a sprite's pixel); the bubble's bottom stands 33 pixels over the sprite's bottom at an actor's height
(`WANDERER_NOTE_BOTTOM`, measured in py-desmume). The interaction's bubbles in a meeting
(`FollowingEffects_EmoteBeginQuad`) take the same rows over its head. **Proven in py-desmume** (Route 20, the user's
save; the scratchpad's `wanderers6/note_height.png`): a note 3 pixels over an Azurill cut at the waterline and over a
Bidoof on the ground; before, the note over the water's Azurill stood 25 pixels over it.

| Choice | Its mood or the berry | Reaction |
| --- | --- | --- |
| Feed | favourite | heart, mood +8, drops a random berry |
| Feed | loves / likes | heart, +7 / happy, +4 |
| Feed | neutral | eaten, ellipsis |
| Feed | dislikes | refused, sad, -1 (now below friendly) |
| Feed | hates | refused, angry, -3, angered: **half the time it attacks** (below), else it runs off |
| Pet | friendly (2) or more | heart, +1; at the most (8) it asks to come along (Yes: it joins as a caught one, the very Pokémon seen: its own species, level, form, PID (so its shininess, shiny variant, palette variation and nature), sex and hidden ability if it had it, in a Poké Ball; the Pokédex's entry page for a new species, a nickname, the party or a box; since 2026-12-22); the first pet after a liked berry, when it doesn't join, a gift: a random berry, or one of Poké Ball, Great Ball, Potion, Super Potion, Honey, Tiny Mushroom, Pearl, Stardust, half each |
| Pet | below friendly | wary, ellipsis |
| Pet | angered, or upset (-3 or less) | half the time it attacks, else it runs off |
| Talk | any | its cry and its mood as a bubble (angry, ellipsis, note, heart) |
| Battle | any | its own wild battle, with the catch bonus of its mood (×1.5 from 2, ×2 from 5, ×2.5 at 8) |
| B | friendly and not angered | a note; it stays, and touching it again reopens the menu with the used choices greyed |
| B | below friendly | it runs off (sinks away, gone) |
| B | angered | half the time it attacks, else it runs off |

- **It attacks:** "[Pokémon] attacked in a rage!" with its cry and an angry bubble, then its battle, without a catch
  bonus and **enraged**: as it comes in its Attack and Sp. Atk rise by 1 (`ENRAGED_STAT_STAGES`), with the battle's
  usual stat-rise animation and "The wild [Pokémon]'s Attack rose!". A battle change, but the user's approved exception
  to vanilla battle mechanics (2026-12-21: "it's using existing mechanics to add more flavour and personality to
  Pokémon interactions, a pillar of this hack"), on the precedent of Gen 7's totem Pokémon, whose aura raises their
  stats as the battle starts. After it, it's an ordinary passive wanderer.
- **After its battle,** as any wanderer's: beaten, caught or fled, gone; the player ran, it goes in its way of going
  ("Wanderers: how they come and go").
- **Gone:** joined (into its Poké Ball with the follower's recall, its silhouette shrinking into the ball, then gone;
  since 2026-12-22) or ran off (in its way of going, as the meeting's message shows). It also goes at its
  time out, as any wanderer.
- **Memory:** the record 8 bytes larger (84; the store +128 bytes of ARM9 main's BSS); the battle overlay's event item
  a few hundred bytes; no heap.
- **Proven in py-desmume** (2026-12-21, the user's save, Route 19, the records made friendly by a memory poke): the
  note over a friendly Spearow; A in front of it and a step into it each opened the meeting (note, cry, greeting, the
  menu); Feed (a Chesto Berry, neutral: the ellipsis bubble over it) then greyed; Pet (a heart, mood 3), then greyed in
  the list; B left it standing with a note, and touching it again showed Feed greyed; Battle set the catch bonus to
  150 and started its battle; angered (poked), B made it attack: "Spearow attacked in a rage!", then "The wild
  Spearow's Attack rose!" and "The wild Spearow's Special Attack rose!" at the battle's start; running from that battle
  left it out, no longer friendly; at mood 7 (poked) Pet asked to join, and Yes sent Spearow to the PC and removed it;
  below friendly (poked), B made it sink away with "Spearow scurried away!".
- **To flesh out (the user plans to revisit the reactions):** species-specific gifts (its wild held item), a hint
  in Talk at its liked flavour, its nature as a temper (design section 9), new bubbles (hungry, scared), a debug
  toggle that makes every passive wanderer friendly, and the 1 in 100
  chance itself.

## Wanderers: A to meet one

The user's design of 2026-12-22 (code: `Wanderers_CheckTalk` and `Wanderers_TalkKind` in
`src/paperwhite2/ov036/paperwhite2_wanderers.c`; the same global script 10257 as a friendly one's). Walking into a
wanderer's tile still always starts its battle (a friendly one's still opens its meeting). **A in front of one**,
standing, is the player's own way to meet almost any of them:

| The wanderer | Interaction menu | Battle | Runs off |
| --- | --- | --- | --- |
| Friendly (the music note), or one met before that stayed | always | | |
| Shiny | | always | never |
| Passive or random (`WANDERER_MEET_SHARE`, `_ATTACK_SHARE`, `_RUN_SHARE`) | 60% | 30% | 10% |
| Aggressive (`WANDERER_MEET_AGGRESSIVE_SHARE`, `_ATTACK_SHARE`, `_RUN_SHARE`) | 20% | 70% | 10% |

- **Interaction menu:** a "?" over it and its cry, "The wild [Pokémon] is looking at you curiously." (a friendly one
  keeps its note and "seems friendly!": 0x8028 tells the script which), then the friendly one's menu and reactions
  (the table above: Feed and each Interact entry once, its mood's reactions, Battle with its mood's catch bonus, Pet
  at the most mood to join with the ball recall, an angered or upset one may attack enraged).
- **Its first mood is lower than a friendly one's (2),** so a berry it likes comes first: Pet is wary, and B lets it
  run off, below 2. From its tier in the area's data (below) and how it wanders (`Wanderers_MetMood`):

  | Tier | Passive or random | Aggressive |
  | --- | --- | --- |
  | Common (or a rustling spot's or an outbreak's, no tier) | 0 (neutral, `WANDERER_MET_MOOD`) | -1 |
  | Uncommon | -1 | -2 |
  | Rare, Very rare, Exotic | -2 | -2 (`WANDERER_MET_MOOD_LEAST`) |

  A step is `WANDERER_MET_MOOD_STEP` (1); -2 is the least, since at -3 (upset) Pet makes it attack or run off. A liked
  berry (+4) makes even a -2 one friendly; a loved one (+7) puts a common one at 7, a pet from joining.
- **Battle:** a "!" over it and its cry, then its wild battle, as a touch.
- **Runs off:** at once, in one of its species' ways of going, as after the player ran from its battle
  ("Wanderers: how they come and go"; `leaveNow`).
- **After a meeting where it stayed** (B at mood 2 or more), it remembers it (`met`, the interaction's memory while it's
  out): A meets it again with no roll, it wanders at random and never into the player (an aggressive one no longer
  chases), and walking into it starts its battle.
- **No clash with the rest of A:** the field's own checks come first (`FieldEventProvider_Grid` in
  `src/ov036/fieldmap_event.c`: an NPC or a sign in front makes its event, and the wanderers' grid event then does
  nothing), and the follower's A after (the tile in front is the wanderer's, not the follower's). Runs off is an event
  too (it ends at once), so its A goes nowhere else.

### Shy common ones

A passive wanderer of its area's **common tier** may run off as the player comes near: 5% (`WANDERER_SHY_PERCENT`)
each time the player comes within 2 tiles of it (`WANDERER_SHY_TILES`, by the larger axis), rolled once an approach
(the record's `playerNear`: on the frame the distance first drops to 2, not again until the player has gone farther
and come back), in its way of going (once a step it's in ends). Never a shiny, friendly or met one, an uncommon or
rarer one, or one already leaving (at a seam or after a battle).

**Common** is the data's: `settings.json`'s first rarity tier (`common`, the largest share, 55%), which each habitat
names as its `rarity` and the packer writes as the candidate's tier number 0 (`tools/paperwhite2/encounters.py`, by
the tiers' order). The wanderer keeps the tier of the candidate it was picked from (`PaperWhite2_Encounters_GetPickedTier`,
`ENCOUNTERS_TIER_COMMON`, `ENCOUNTERS_TIER_UNCOMMON`, `ENCOUNTERS_TIER_NONE`), the record's `tier` (in its padding:
the record stays 120 bytes). The same species can be common in one area and rare in another.

**Proven in py-desmume** (2026-12-22, the user's save, Route 20, test builds with the shares forced, the wanderer moved
in front of the player in memory; the scratchpad's `meet/`): A at a common Swinub (random) gave the "?", "The wild
Swinub is looking at you curiously.", its mood 0 and the menu, and B made it scurry away; a rare Ledyba made
aggressive started at -2; with the attack share, A gave a "!" over it and its battle; with the run share, it ran off
at once; a shiny one battled with the meeting forced; an NPC in front took the A first; with the shy chance at 100%, a
common Seedot ran off on the frame the player came within 2 tiles (3 tiles off it stayed). **In the melonDS DSi
harness:** A at a Nuzleaf opened the curious greeting and the menu, no exception.

## Wanderers: how they come and go

The user's requests of 2026-12-21 (code: `src/paperwhite2/ov036/paperwhite2_wanderers.c`; the data in
`species/<species>.json`'s `overworld`, the Encounter Editor's Overworld card). Late-game players run from battles
often, and one they ran from stayed and was walked into again; and every wanderer rose out of and sank into its grass,
the fliers too. Which species does what is for the next data pass: this is the mechanism, with defaults.

**The data.** `overworld.leaves` lists the ways it may go and `overworld.arrives` the ways it may come; where it lists
several, one is picked at random each time. Absent, each is its default, by its type and grass: one of the Flying type
(`res/pokemon/<species>/data.json`'s types) or one that floats over its grass (`grass` false) flies and lands, any
other runs and rises. Abra and Kadabra (Alakazam has no habitat) teleport and appear, as the example. The packer
(`encounters.py`'s `species_table`, `style_defaults`) writes a byte a species after the settings' bytes (the member's
version 3): the ways of going a bit each from bit 0 (`ENCOUNTERS_LEAVES_*`: run, fly, teleport, burrow), the ways of
coming a bit each from bit 4 (`ENCOUNTERS_ARRIVES_*`: rise, land, appear); `PaperWhite2_Encounters_GetSpeciesStyles`
reads it, and a wanderer keeps its species' bits in its record at its spawn.

| Way | What it looks like | Constants |
| --- | --- | --- |
| `rise` (comes) | out of its grass, or in a dust cloud where its tile has none, as before | `WANDERER_RISE_FRAMES` 12, 20 units deep |
| `land` (comes) | swoops in from the distance (up to 60 degrees either side of north, never from the camera's side), steeply at first, then gliding in flat, with the actors' shadow under it on the ground; its grass shakes with the rustle as it lands (or the landing puff, but for one that floats), and a shiny one sparkles | `WANDERER_LAND_FRAMES` 30, from 8 tiles out and 6 up (`WANDERER_FLY_TILES`, `_HEIGHT`, `WANDERER_LAND_SPREAD` 60), or nearer or straight down where the way is blocked ("Wanderers: flight paths clear of the terrain") |
| `appear` (comes) | blinks in (2 frames shown, 2 hidden) in the Join Avenue's sparkle, then stands in its grass | `WANDERER_TELEPORT_FRAMES` 18, `_BLINK` 2 |
| `run` (goes) | runs along a path to a goal off the screen, straight away from the player, a little faster than the bicycle; gone once it's past the screen and a tile more, or into a tree beside its first tiles ("Wanderers: into the trees"); where it has no path, or the player catches up, it goes where it is, as `burrow` ("Wanderers: fleeing that works", below); a slow species lumbers a tile or two, then goes the same way | `WANDERER_RUN_*`, `WANDERER_SEARCH_*`, `WANDERER_FLEE_*` |
| `fly` (goes) | lifts off (its grass shaking, with the rustle), then pulls away as it climbs, away from the player on the screen: one north of the player (or level with it) heads away from it, turned up to 30 degrees either way and kept to the north's half; one south of it, between it and the camera, flies off to its side and 15 to 45 degrees north of east or west, so its climb carries it up and away across the screen; its shadow on the ground under it; gone at the flight's end or past the drawn range | `WANDERER_FLY_FRAMES` 22 (36 before), 8 tiles out and 6 up, `WANDERER_FLY_SPREAD` 30, `WANDERER_FLY_SIDE` 15; turned, shorter or straight up where the way is blocked (the same section) |
| `teleport` (goes) | blinks out in the sparkle, on the spot | `WANDERER_VANISH_FRAMES` 10 (18 before) |
| `burrow` (goes) | sinks into its grass, or into sand or snow in a puff, on the spot; from other ground (a cave's floor, a path) in a dust cloud played twice as fast | `WANDERER_SINK_FRAMES` 6 (12 before), `WANDERER_CLOUD_SPEED` |

A run respects collision as an actor's step does (`Wanderers_CanRunTo`, from any tile of its path): ground at most 8 units higher or lower, no
tile that blocks (`MapTile_BlocksCollision`) or is water (`TILE_FLAG_WATER`), nothing that keeps an actor from leaving
its tile that way or entering the next (`TileExitBlockCheck_*`, the ledges'), and no actor, other wanderer or the
player on it; it may leave its grass. A flight keeps its path clear of the terrain ("Wanderers: flight paths clear of the terrain") and blocks no one (a flier's tile is free once it
lifts off). One going can't be touched and goes on through an event or a menu, as a sinking one did.

**When.** At its time out (20 to 40 seconds, as before) one drawn goes in one of its ways; one not drawn goes unseen.
After the player runs from its battle (`BTL_RESULT_FLEE`) it's marked to go (`leaveNow`): once the field is back and
its fade is done, it's drawn again where it stood and goes at once; until then it can't be touched. One that couldn't
be drawn by then (a full view, no slot or no room for its sprite) goes unseen. A friendly one that runs off from its meeting goes the same way.

**Kept clear of NPCs.** None spawns within 2 tiles of an NPC (`WANDERER_NPC_CLEAR`, the larger axis; any actor but
the player and the follower, at its tile or the one it walks from, from the field's actor list), and none steps within
2 of one; one already that near (an NPC walked up to it) may only step away. This is on top of the 5 tiles between
wanderers. The spawn's check replaced its actor scan (`Wanderers_IsTaken`), which the clearance covers.

**Proven in py-desmume** (2026-12-21, the user's save, Route 20 from the debug warp, winter night; the harness and
shots in the session's scratchpad `wanderers3/`):

- Ran from a Swinub's battle (its default, run): drawn again at its tile once the field was back, it waited out the
  fade-in and ran 8 tiles through the fenced dark grass (left, then down along the fence, then left), then, cornered,
  sank into its grass (`run_after_battle.png`). `Wanderers_CanRunTo` refused the fence's tiles.
- A Hoothoot at its time out (Flying: fly) lifted off and flew away; a Mamoswine (run) ran off the screen at once.
  With its leaves poked to fly, a Swinub flew up and off to the north-west, away from the player, with its shadow
  billboard made (`fly_away.png`).
- Every species' byte poked to land: a Piloswine swooped down from the north-west onto its grass tile, its shadow on
  the path under it (`land.png`). Poked to appear and teleport: a Piloswine blinked in with the sparkle, then stood in
  its grass (`appear.png`); a Hoothoot blinked out (`montage_tele.png`).
- NPCs: roaming Route 20 for 4,000 frames, 17 wanderers seen, each at least 3 tiles from every NPC when first seen
  (3, 3, 4, 4, 4, 4, 5 and on); the only nearer reading was the follower mid-step, which the clearance leaves out.

**Memory.** ARM9 main +0x4a0 (the styles' table, `sSpeciesStyles`, 1 KB of BSS; the record 76 → 88 bytes, the store
+192); overlay 12 +0x60 (the debug readout's new states); overlay 36 +0xa60 (2.6 KB: the ways, the run's checks, the
shadows); the DS arena 0x18b60 → 0x17c00 (95 KB left); no heap; a shadow billboard of the effects' system for each
one flying or landing, and the sparkle's slot for one blinking.

**Art the user might draw:** none is needed; the ways reuse the actors' shadow, the Join Avenue's sparkle, the grass
and the dust. Possible: a teleport's own flash or ring (the sparkle is the shiny one's, so a shiny one's teleport
reads the same), a burrow's dirt mound for ground types, and a flier's take-off sprite (the follower sprites have no
flying frames, so a flier flaps with its walking animation). Sounds are silent but for the rustle: a teleport's and a
wing-flap's sound are for later.

## Wanderers: fleeing that works

The user's playtest of 2026-12-21: runners lingered and a chasing player caught them up, and a Spearow flew off toward
the player. Built the same day (code: `src/paperwhite2/ov036/paperwhite2_wanderers.c`, `Wanderers_TickRun`,
`Wanderers_Search`, `Wanderers_FlyHeading`).

**Speed.** The player's bicycle takes 2 field frames a tile (`ACMD_WALK_2F` in `field_player_grid.c`, half a tile a
frame; walking takes 8, running 4). A run's speed is in sixtieths of a tile a frame (`WANDERER_RUN_UNIT` 60), so it
isn't held to whole frames, and goes by the player's pace (since 2026-12-22, below): a normal one a fifth faster than
the player, a fast one half as fast again, a slow one 10 whatever the player does (6 frames, a lumber). The ways of going are faster than before: a sink 6 frames (12), a vanish 10 (18), a flight 22
(36), the dust cloud of a burrow from bare ground played at twice its speed (`EncountTask_PlayOnceAt`'s new speed).

**The path.** As a run starts, the wanderer faces away from the player and its path is searched for once: a best-first
search (`Wanderers_Search`) over the tiles it may run to (`Wanderers_CanRunTo`, the same collision as before), toward a
goal a tile past the screen's tiles straight away from the player through the wanderer (twice the way from the player,
plus the player's facing, which breaks a tie), each tile scored by its steps plus twice its distance from the goal; a
step nearer the player costs 6 steps more (`WANDERER_SEARCH_NEARER`), so it's taken only where walls leave no other way,
and none goes beside the player. It's found at the first tile past the screen's tiles round where the player stood,
at most 20 steps (`WANDERER_FLEE_STEPS`). One search at a time, spread over frames: each frame expands as many tiles
as 40 terrain queries allow (`WANDERER_SEARCH_QUERIES`, about one of the sweep's rows, and the sweep waits meanwhile),
112 tiles at most (`WANDERER_SEARCH_MAX`), 160 kept (`WANDERER_SEARCH_NODES`, those it can't enter among them, so that
they aren't queried again from another side). A tile's check is one terrain query (`Wanderers_Layer`, its ground and
tile type at once). The path is kept in the wanderer's actor slot (`sWanderers.paths`).

**The run.** It runs along its path, a part of a tile a frame. At each tile: off the screen (by where the camera shows
it, "In view" above), it's gone, silently; it goes where it is (as `burrow`: sinking into its grass, or its dust cloud) at its path's end still in
view, when its next tile was taken meanwhile, 3 seconds after its longest path (20 tiles) would take at the pace it started at (`WANDERER_FLEE_FRAMES`, the
search's time included: 7.4 seconds from a walk, 5.2 from a run, 4.1 from the bicycle), or
once the player, having moved since the run started, comes within 2 tiles of it after its third tile
(`WANDERER_FLEE_CAUGHT`, `_GRACE`; measured from where the player is on the screen since 2026-12-22, below). With no path within the search's limits, it goes where it is at once. One going is
no wall for the player (`PaperWhite2_WanderersCheckGridCollision`), so the player is never held up, and it can't be
touched, as before.

**Flee speed** (`overworld.flee_speed`: `normal`, `fast` or `slow`; the Encounter Editor's Overworld card, Runs; bits 5
and 6 of the species' overworld byte, `ENCOUNTERS_FLEE_*`, no new memory). By default `slow` for a species of 200 kg
or more (`res/pokemon/<species>/data.json`'s `weight` 2000 or more, `encounters.py`'s `flee_default`: Mamoswine,
Onix, Golurk, Beartic, Crustle and the like) and `normal` otherwise. A slow one doesn't search: it lumbers 1 or 2
tiles to the free tile farthest from the player (`Wanderers_RunStep`, as the old run), then sinks.

**Flee speed by the player's pace** (2026-12-22). The user found the runners, always a little faster than the bicycle,
too fast: from a walking player they darted across the screen 10 pixels a frame and seemed to jump about. A run now
keeps a fifth ahead of how the player moves (`Wanderers_PlayerPace`: the bicycle, by `FieldPlayer_GetExState`, else
the player's step, `FldAct_GetAcmd`: a run, a surf or an uphill run's 4-frame steps, a slide's 2, a walk's 8; a
standing player keeps the pace it had, a walk's at the start), kept in its actor slot (`sWanderers.fleePace`) and
taken again each frame of its run, so that it keeps ahead of a player who starts to run or rides:

| Pace | The player, frames a tile | Normal, frames a tile (speed) | Fast |
| --- | --- | --- | --- |
| Walking | 8 | 6.67 (9) | 5.45 (11) |
| Running, surfing | 4 | 3.33 (18) | 2.73 (22) |
| Bicycle | 2 | 1.67 (36) | 1.33 (45) |

Its motion was already smooth: it moves less than a tile a frame at any of these, and its drawn place is its tile
plus the part of the next it has run (the timer's remainder carried across tiles). At the bicycle's pace it still
moves 10 pixels a field frame, as fast as the player.

At a walk's pace a player walking after it came within 2 tiles of its tile at once: the player's tile is the one it
steps to, a tile ahead of where it is, so `Wanderers_IsCaught` now measures from where the player is
(`sWanderers.viewFrom`) and a runner a fifth ahead is no longer caught by a player who only follows it (traced in
py-desmume: before, a Seedot 3 tiles ahead sank after its third tile; after, it ran its path). The time out grows by
the path's time at its pace, since 3 seconds at a walk's pace is 13 tiles. Checked in py-desmume on Route 20: a
runner from a walking player ran at 0.15 tiles a field frame, from a running one at 0.3 once the player ran; the
bicycle's pace is the old speeds. Sheets in the session scratchpad's `swapspeed/` (`3_flee_walking.png`,
`4_flee_running.png`). The ways of going other than a run are as before (a sink 6 frames, a vanish 10, a flight 22).

**Burrow and teleport** were already on the spot (no run first), after a battle too; they're only faster now.

**Trees:** the map doesn't say where its trees are, so a tool works it out at build time; a runner near one may dash
into it ("Wanderers: into the trees", below).

**Proven in py-desmume** (2026-12-21, the user's save, Route 20 from the debug warp, winter night, walk through walls
to place the player; the wanderers' ways poked in memory; shots in the session's scratchpad `wanderers4/`):

- A Hoothoot poked to run, 4 tiles west of the player: its search took 4 field frames, then it ran 12 tiles west and
  north at about 3 emulator frames a tile (1.5 field frames; the bicycle's is 2) and vanished once past the screen,
  without sinking (`run_offscreen.png`).
- A Swinub cornered by the dark grass's south fence: its search found no way out in 112 tiles and it sank where it was;
  another Swinub 2 tiles from the screen's edge ran 2 tiles and was gone.
- Mamoswine (291 kg, slow by default) after the player ran from its battle: drawn again, it lumbered 2 tiles and sank.
- Fliers: with every record poked to fly, a Mamoswine and a Swinub south of the player flew off west and up, away from
  it (`fly_south.png`); a Hoothoot north of it flew north.
- The field's pace: 60 updates in 120 frames standing there; during a search before the query budget, an update every
  3 to 4 frames (its 12 tiles a frame cost a frame), after it 2 frames each but one.

**Memory.** Overlay 36 +0xd80 (3,456 bytes: the search, the run, the fly heading; its state +1.4 KB of BSS, the
search's 160 tiles of 8 bytes and the 5 paths); no ARM9 main or heap; the DS arena 0x17c00 → 0x16e80 (91.6 KB left).

## Wanderers: into the trees

The user's request of 2026-12-21: a fleeing wanderer dashes into a nearby tree and vanishes, as the user's hand-placed
NPCs that run into trees do (those are scripted moves and an actor's removal, no effect of their own). Built the same
day (code: `src/paperwhite2/ov036/paperwhite2_wanderers.c`, `Wanderers_LoadTrees`, `Wanderers_CanDashInto`; data:
`tools/paperwhite2/tree_tiles.py`).

**Where the trees are.** The game has no tree data: a tree is faces of its chunk's terrain model (not a prop:
`FieldPropSystem`'s props are buildings, doors and a few others), on tiles with the generic blocked collision
(0x810001, as cliffs, fences and rocks), with no tree tile class (`MapTile_Is*` has none). The map atlas
(design/map-reader.md) showed that the trees are drawn with tree textures and stand almost only on blocked tiles. So
`tree_tiles.py` reads each chunk model as the working tree has it (`res/field/maps/models/<model>/model.glb` and
`terrain_0.csv`, so the hack's edited and added chunks count) and marks a tile a tree tile where:
- its first collision layer blocks (bit 16 of its tile type);
- faces with a tree's texture lie over it: `ki0*` with a set's prefix or none (`ki02c`, `54ki02c`, `c8k_ki02bx`,
  `out25_ki03`, `C12_ki02`), `mori*` and Pinwheel Forest's `d2mori*`, Castelia's `c3_tree*`; not the seasons' stamps
  (`kisetu_yuki`, `kisetu_hana`), a tree's shadow (`c3_ki_kage`), the cliffs' `kiwa`, or the caves' and sewers' wood
  (`17wood`, `d29wood*`, `d7wood*`, which are planks);
- the lowest of those faces is within a tile (16 units) of the tile's collision height, so it stands there, rather than
  a tree seen below a cliff's edge or reaching over from lower ground;
- a tile beside it in the chunk that one walks on (not blocked, not water) is within 8 units (a step) of its height, or
  it lies on the chunk's edge (its neighbour is another chunk's): a tree on a cliff's top over the path below isn't one
  (the atlas counted 346 tree tiles on cliffs).

It's keyed by the chunk model, not the zone, so a season's chunk (`res/field/map_replacements/replacements.json`'s
winter and autumn swaps) has its own, and a zone is whatever its matrix holds (Floccesy Ranch's real map is
`floccesy_ranch_2`'s matrix). `tree_tiles.py check ZONE...` draws each of a zone's chunks (`T` a tree tile, `t` tree
faces on a blocked tile that isn't one, the inside of a wood, `#` blocked, `~` water, `.` walked on): checked on Route
20, Route 19, Route 2, Pinwheel Forest's inside, Floccesy Ranch and Aspertia City. Inside a wood only its edge is
marked; the chunk's own edge tiles are marked whatever stands beyond them, which the field's height check settles.

**Not covered:** trees that are props, not terrain: the White Forest's (`wf_tree_*`), the Entralink's (`ptree_*`) and
the towns' potted `plant_01`; and a hedge or bush edge drawn with another texture (some of Pinwheel Forest's woods are
fenced by plain blocked tiles: a runner beside them takes no tree, rightly, as the fence is in front).

**The data.** The hack's build adds a member after the map models' archive's (a/0/0/8, `HACK_ARCHIVE_MEMBERS`): u32
`PWTR`, u16 the models' count, u16 the bitmaps' count, a u16 a model (its bitmap's index, 0xffff for none) padded to
4 bytes, then 128 bytes a bitmap (32 rows of u32 from the chunk's north, bit x a tree tile). 299 of the 1,066 models
have trees: 40,412 bytes of ROM. `tree_tiles.py dump MEMBER` lists it. It takes 3.4 seconds for every chunk.

**The field.** The bitmaps of the 2 by 2 chunks round the player (the player's and those beside it on the sides of its
chunk it's nearer, so at least half a chunk round it each way, more than a search reaches) are kept in overlay 36's
state, by their model as the matrix has it now (`MapMatrix`'s chunks, the seasons' swaps applied), one read a frame
when the player comes to new ones (`GFL_ArcSysReadRange`, the index's entry and the bitmap: no heap). A run's search
(`Wanderers_Search`), as it expands a tile at most 5 steps from the runner (`WANDERER_TREE_STEPS`), looks at the tiles
beside it: a tree tile it may dash into (`Wanderers_CanDashInto`: no nearer the player, where the player stood as it
started, than the runner was; at least 3 tiles from the player now, `WANDERER_TREE_CLEAR`; its ground a step from the
tile's; no ledge's side in the way) ends the search there, its path that tile's and a step into the tree. As the
search expands toward the goal off the screen first, the tree it finds is one beside its way there; with none, the goal
off the screen is the path as before. The runner runs its path at its speed, steps onto the tree's tile (the last step
isn't held to `Wanderers_CanRunTo`, since a tree blocks) and is gone there, with the grass's rustle
(`SEQ_SE_FLD_70`). (That was the first version; the rework below replaced the search's part.)

**Reworked 2026-12-22, after the user's playtest** (they rarely saw it, never into a small copse, and their own NPCs
run a tile or two into the trees before they vanish). **Why small copses were missed, proven in py-desmume** (Route
20, the pond's two-tile copse at (176-177, 661-664), the player at (174, 668), a Marill placed on each tile of the box
x 166-175, z 656-666 in turn and made to run; the scratchpad's `wanderers6/grid1.out`, `gridmap.py`, `why.py`): of the
45 runners with the copse within 5 steps, 19 took it, 15 ran off with a tree they were allowed (the search had only
looked beside the tiles it expanded, a thin line straight toward its goal off the screen, so a copse 2 or 3 tiles to the
side of that line was never seen) and 11 were refused by the rule against running toward the player (a tree nearer the
player than the runner). The tree data itself was right: `tree_tiles.py check route_20` and `route_19` mark the small
copses' edges (`T`) where they face ground one walks on; Route 19's `#` round its copses are cliffs (`map_reader.py read`
showed cliff textures, `gake*`), not unmarked trees. So "every runner with a tree by its way takes it" held only for
trees right beside the straight way, as along a wood's long edge.

**Now** (`Wanderers_PickTree`, `Wanderers_StartSearch`): as its search starts, a runner looks for the nearest tree tile
at most 5 steps from it to the tile beside it (scanning the kept bitmaps, no terrain queries) that it may run into by
the same rules (`Wanderers_IsTreeAway`), and takes it by chance: 85% a step from it (`WANDERER_TREE_CHANCE`, 100% where
it's already beside it), 15 points less for each step more (`WANDERER_TREE_CHANCE_FALL`: 70% at 2, 40% at 4, 25% at 5);
else it runs off the screen with no tree. Taken, its search heads for that tree and ends at a tile beside it from which
it may dash in; where it can't reach it (a ledge, a cliff) it gives it up for the screen's edge after 40 tiles
(`WANDERER_TREE_GIVE_UP`). Its dash goes onto the tree's tile and on into the wood, up to 2 tiles
(`WANDERER_TREE_DEPTH`): a tile behind the edge that blocks, isn't water and is at the tree's height (the inside of a
wood, which the member doesn't mark), then it's gone with the rustle. **Proven in py-desmume** (the same box, the chance
forced to always: `grid2.out`): 28 runners took the copse, the 6 left with an allowed tree were on the terrace above
the cliff north of it (no way down: they gave it up), 11 refused by the rule; with the chance (`grid3.out`, and 12 runs
at each distance with the random rolls moved: `chance.out`): beside it 12 of 12, 1 step 10 of 12, 2 steps 10 of 12,
3 steps 6 of 12. A Marill beside the copse ran onto its edge tile and the one behind it and was gone behind the tree
(`wanderers6/tree_dash_inward.png`). **For the user:** the chance and its fall, the depth and the reach are the
constants above, to tune by the playtest.

**Proven in py-desmume** (2026-12-21, the user's save, winter; the scratchpad's `trees2/`):
- Route 20 (`tree_dash_route20.png`): a Marill placed 2 tiles south-west of the trees by the pond, the player south-west
  of it: its search found its path in a frame (up, up, right, then into the tree at (176, 661)), it ran it and vanished
  into the winter tree's trunk. The bitmaps were read as the player moved (models 290 and 292, a read each).
- Pinwheel Forest's inside (`tree_dash_pinwheel_zoom.png`): a Hoothoot on the path beside a big tree dashed one tile
  into it and was gone; another, 3 tiles north of a pair of trees, ran down to them and into one; one with no tree
  near ran off the screen to the south as before.

**Memory.** Overlay 36 +0x6a0 (1,696 bytes: about 1.1 KB of code, the bitmaps' 512 bytes and their state in BSS); no
ARM9 main, no heap; the DS arena 0x16040 → 0x159a0 (86.4 KB left). ROM +40 KB (the member).

## Wanderers: flight paths clear of the terrain

The user's 3DS test (2026-12-23): in Virbank City fliers flew through the walkways over the canals as they landed and
flew away. **The cause, proven:** a flight's and a landing's path were fixed shapes (8 tiles out and 6 up along their
heading) that never looked at the ground. Virbank's Wingull and Pelipper sit on canal water 3.5 tiles (56 units) under
the city's ground, so a landing, which glides in low (1.5 tiles up at 4 tiles out), went through the walkways and canal
walls, and a flight away often did too. A test build counted every drawn frame of a flight whose feet were under a
layer of the terrain more than 4 units over the flier's own tile and less than 40 over its feet (`FieldG3DMapper_GetTerrainAll`
at its drawn position): in Virbank 78 of 364 flight frames (all 7 landings and 2 of 7 flights, up to 39 units deep);
on Route 20, every species set to fly and land, 27 of 814 (into the cliffs, up to 12 units deep). The shots show a
Wingull's landing vanish under the road and come out in the canal.

**The fix** (`Wanderers_PickFlight`, once as the flight or landing starts): the path is sampled about every 12 units of
its reach (10 samples, under a tile apart so no walkway is stepped over), each sample's height worked out as
`Wanderers_Draw` moves it (`Wanderers_FlyLift`), and every terrain layer there read (`FieldG3DMapper_GetTerrainAll`: a
bridge's or walkway's layer, a cliff's top, the height extensions). A layer more than 4 units over the flier's own
tile's ground is in the way unless it is at least 8 units under its feet or 40 or more over them (over its head, as a
bridge high above); a tree's tile (the kept tree bitmaps, `Wanderers_IsTree`) stands 2 tiles over its ground. The
heading picked as before is tried first, then 30, 60 and 90 degrees round it either way (never toward the camera), at
the full 8 tiles, then the same at 4 tiles (a steeper path), then straight up or down over its tile (`flyTiles` 0);
with none clear a landing becomes an appearance in the sparkle and a flight a vanish. The record keeps the reach
(`Wanderer.flyTiles`, in the record's spare byte; its size is unchanged) and `Wanderers_Draw` moves it out to that.
Building walls and other blocking tiles carry no height in the terrain, so a flight may still pass over a building's
roof line; the map's terrain and trees are what is checked.

**Tested** (py-desmume, the user's save; a test build with the count above, not committed; shots in the session
scratchpad's `fliers/`): Virbank's canals, 3,000 frames of every drawn wanderer made to leave and new ones to land, 0
frames in the terrain of 468 (11 landings and 11 flights; one grazed a wall's edge by 0.4 units for a frame between
samples); fliers by the narrow canal came straight down and went straight up, others turned away from the walkways or
came in at 4 tiles. Route 20, 2,400 frames at two spots: 0 of 1,287. No landing or flight fell back to the sparkle in these
runs. **Cost:** 10 terrain reads for a clear first path, 15-35 where it turns (about 10-46 of py-desmume's scanlines,
once a flight; the worst case, everything blocked, is 106 reads). Overlay 36 +0x360 bytes, so 864 bytes less of the DS
arena.

## Wanderers: walking and flying sprites

The user's request of 2026-12-21 (code: `src/paperwhite2/ov036/paperwhite2_wanderers.c`, `Wanderers_Show`,
`Wanderers_SetFlight`; the data in `species/<species>.json`'s `overworld`). A wanderer shows its follower sprite,
which for a bird is its flapping one, so a Pidove walked in the grass flapping. Now a species may have two:

- **`sprite`**, its walking sprite (an `OBJ_CODE_*`; its follower sprite by default), standing in its grass or
  floating over it by its `grass` setting, as before. A shiny one shows it in its shiny colours (and its alternate
  shiny palette, and the palette variation), as a follower sprite does: since 2026-12-21 a walking Pokémon sheet's
  code has its battle group's palettes too (below). Only where the sheet opts out of them (Castform, Cherrim, Hydrapple
  and the ??? Arceus) does a shiny one keep its follower sprite (`PaperWhite2_ActorPalettes_HasBattleColors`).
- **`fly_sprite`**, its flying sprite (an `OBJ_CODE_*`; none by default, when it flies with its walking one), shown
  while it swoops in to land and as it flies away. It's always in the air then, so it floats with no grass under it;
  its grass setting is its walking sprite's (the take-off's grass shake and the landing's are on the ground, by
  `grass`). So there's no separate grass setting for the flying sprite: it would never be on the ground.

A lander comes in on its flying sprite and switches to its walking sprite as it lands (`Wanderers_Land`); a flier
switches to its flying sprite as it takes off (`Wanderers_StartLeave`). While it's drawn it has both billboards, made
together (`Wanderers_Show`; the flying one only where its sprite can load, else it flies with its walking one), the
other one hidden, so the switch is at once. Each sprite has its own palette slot (the walking one its actor slot's,
the flying one `ACTOR_PALETTE_FLY` plus it; each sprite's own colours, varied by its PID), both made as it's shown and
kept bound while it's drawn, so the switch only hides one billboard and shows the other. Both sprites are kept loaded
while it's drawn (`PaperWhite2_WanderersUseObjCode`) and both count as its own in the view's count
(`Wanderers_CountView`).

**The switch's flicker on a 3DS** (2026-12-22). The user saw strips of pixels flicker across the screen as a Pidove
landed or took off, on 3DS hardware. Until then one palette slot followed the sprite shown: a switch gave the slot the
other sprite, so the next draw freed its copy and made one again (`ActorPalettes_MakeCopy`) in the field's update:
seven reads from the card of the model table's member 24, the PID variation's two personal-record reads, palette VRAM
allocated, a material copied and 32 bytes queued for the VBlank. Traced in py-desmume (every texture and palette load
and VRAM bank switch with its scanline, every card read): the switch's VRAM writes were already all at the VBlank
(lines 192-198), and nothing of it touched VRAM during the frame; its update spent about 240 scanlines in the card
reads. Neither emulator shows the strips (they draw a frame's 3D at once), so the hardware's mechanism isn't proven;
on a flashcart or nds-bootstrap a card read can hold off interrupts, which would delay the VBlank's transfers into the
frame being drawn. With a slot each, a switch now reads, allocates, copies and sends nothing (traced: no card read,
no `MakeCopy`, no load at a take-off or a landing's end); the two copies are made where the sprites are shown, as
every sprite's is. The other strip seen in the traces is the water ring's model (`EncountTask_LoadModelCopy`), sent to
VRAM mid-frame once a field as the first wanderer on rippling water is drawn (sent at the VBlank since 2026-12-23: "Wanderers: VRAM only at the VBlank"). Costs 5 more slots: overlay 36 +0x180
(0x168 of it BSS), 0x180 bytes less of the DS arena (82,176 to 81,792 bytes left), and up to 5 more 16-colour palettes
(160 bytes of palette VRAM) and material slots while fliers are drawn.

**Pidove** is the first: walking `OBJ_CODE_POKEMON_PIDOVE` (the game's standing Pidove, the ambients' perch sprite),
flying `OBJ_CODE_FOLLOWER_PIDOVE` (its flapping follower), as Route 20's Pidove ambients pair them.

**Shiny walking sprites** (2026-12-21). The walking sheets (`res/field/actors/pokemon/<name>/`) are indexed on
their battle group's palette (follower-palette-remap.md section 9), like the follower sheets, but only the follower
codes had their pair of palettes in the model table's member 24, so a walking code showed its sheet's own colours
only. The member (version 3, `overworld_palettes.palette_member`) now also lists each walking sprite code, any code
outside the followers' range whose sheet's `"palette"` names a battle group (640 of them, the bank 1 codes too), with
the index of its group's pair (all 640 share the followers' pairs: +2.5 KB of ROM, no new pairs), in code order;
`ActorPalettes_FindPair` finds a follower code by its row and a walking code by halving that list, and the slot's
colours are the pair's normal or shiny palette, or the alternate its PID picks, then varied as before. Opted-out sheets
aren't listed, so they keep their own colours, and a shiny wanderer whose walking sprite is one keeps its follower
sprite. A row mapped onto another species' sheet is a follower row, so walking codes never need a map. The flying
sprite is always shown in the slot's colours too (a follower code for Pidove).

**The data:** the packer (`encounters.py`'s `sprite_table`, version 4) writes the species that have either, 8 bytes
each (`EncountersSprites`: the species, its walking sprite or 0, its flying sprite or 0), after the species table
rounded up to 4 bytes, the count in the header's last u16; 64 at most (`ENCOUNTERS_SPRITES_MAX`), read once into
main (`PaperWhite2_Encounters_GetSpeciesSprites`). Since version 5 (2026-12-22) a row is 12 bytes, with the species'
water cut by facing after the sprites (below, "Wanderers on water", "Each species' water cut"), and a species with a
water cut and no sprites has a row too; 96 rows at most.

**The editor:** the Encounter Editor's Overworld card has a Sprites row: Walking and Flying, each its sprite, Browse…
(the Overworld Editor's sprite picker, every object code by bank) and × for the default; **New sheet in the Sprite
Editor…** opens the Sprite Editor on the species (`#tool/sprite-editor?species=<folder>`), with its New walking sheet
panel open where it has no sheet of its own; the sheet made there is then in the picker.

**Proven in py-desmume** (2026-12-21, the user's save, Route 19 from the debug warp, the debug override's wild species
set to Pidove in memory; shots in the session's scratchpad `wanderers4/`): a Pidove swooped in on its flapping sprite
and, on landing, stood in its grass on its standing sprite (`pidove_land.png`), then wandered; at its time out it
switched to its flapping sprite and flew north, away from the player (`pidove_takeoff.png`).

**Memory.** ARM9 main +0x2e0 (the sprites' table 512 bytes and its reader; the record 88 → 96 bytes, the store +128),
overlay 36 +0x2a0 (the second billboard, the switch); the DS arena 0x16e80 → 0x16900 (90.25 KB left); a second sprite
in the sprite cache for each drawn wanderer that has one.

**Shiny walking sprites proven in py-desmume** (2026-12-21, the user's save, Route 19 from the debug warp, every
wanderer made a shiny Pidove by a hook on `EventWildBattleCall_PickWanderer`'s result): the shiny Pidove spawned with
its walking code (`OBJ_CODE_POKEMON_PIDOVE`, 0x123c), swooped in blue on its flapping sprite and stood blue on its
standing one, against a normal Pidove's grey on both (the scratchpad's `wanderers5/pidove_shiny.png`: normal and
shiny flying, normal and shiny standing). The built member lists Pidove's walking code with its follower's pair and
leaves out Castform's, Cherrim's and Hydrapple's.

## Wanderers on water

The user's request of 2026-12-21, after an earlier try whose wanderers hovered above the water (code:
`src/paperwhite2/ov036/paperwhite2_wanderers.c`, `Wanderers_IsInWater`, `Wanderers_Water`, `Wanderers_WaterCut`;
`src/paperwhite2/main/paperwhite2_billboard_cuts.c` and its hook in `BillboardActorScene_Draw`; `FldeffRipple_StartAt`
in `fldeff_ripple.c` and `EncountTask_PlayLoopAt` in `fldeff_encount.c`, both `#ifdef PAPERWHITE2`).

**Where.** The sweep takes surf tiles (encounter type `ENCTYPE_SURF`) as well as grass, one in 4 of them counting for
the area's density (`WANDERER_WATER_TILES_EACH`; lakes are wide, and at half Route 20 had 7 of its 13 wanderers in the
water). A wanderer placed there is the Pokémon a surf encounter there would bring (`EventWildBattleCall_PickWanderer`
with `ENCTYPE_SURF`), so the species whose habitats have `surf` there. It wanders over the water's tiles only (a step
keeps its encounter type), as a grass one keeps to its grass.

**Only water the player can reach** (2026-12-22, after Wingull out at sea off Virbank City: the matrix's padding east of
the city is a chunk of open sea with no zone, which `Wanderers_IsInZone` counts as the city's). A surf tile counts for
the sweep, and a wanderer appears on it, only where `tools/paperwhite2/tree_tiles.py` marks it reachable: joined through
surf tiles to a bank, a surf tile within 2 tiles of a tile one walks on whose ground is within 16 units (a tile) of the
water's. A pond or a lake with a shore counts whole, and a canal behind its blocked edge (Virbank's walkways are 8 units
over the water, a tile past the edge); the sea past a coast of blocked tiles or under a quay doesn't (Virbank's dock is
24 units over the padding's sea). The water joins across chunks, so the tool works it out on each matrix whole, once
more for each value of its chunk replacements (the seasons', the versions'), and keys it by the chunk's model: a bitmap
a model in the tree member (format `PWT2`: each model's trees and water; `PWT3` since 2026-12-22 with its spawn
tiles too, "Wanderers: the frame's cost"), kept with the trees' for the 2 by 2 chunks
round the player (`Wanderers_IsReachableWater`; water in a chunk not kept yet doesn't count until it is). A wanderer
stays on reachable water, since it steps only onto surf tiles beside it. The rule chosen over a check at run time of
water near land: that would drop the middle of a lake the player surfs on, and a build-time check sees across chunks.
`tree_tiles.py check ZONE` draws it (`S`). Of the overworld's surf tiles, the padding east of Virbank (2048) and half of
Driftveil's sea are out; every route's and town's water is in but 8 of Route 20's and a few in Lostlorn Forest and the
Nature Preserve. **Proven in melonDS** (DSi mode, the user's save, 2026-12-22): standing on Virbank's east dock for 4000
frames, the old build had wanderers on 61 tiles at sea (x 256 and on), the new none; its canals still had them (x
215-218, z 655-668, and the pool at 204,647).

**How it sits** (reworked the same day, after the user's screenshot of Route 20). Its billboard is drawn cut at the
waterline: the bottom of its frame is cut off and the rest lowered by as much, so the cut edge sits where its feet
were, at its tile on the water, and it looks half out of the water. The cut is 40% of the rows its sprite draws
(`WANDERER_WATER_CUT`) and the empty rows under them, read from its sheet's first face as it's shown
(`PaperWhite2_ActorSprite_GetFaceRows`, a few hundred bytes of the sheet's file; 30% of the frame where they can't be
read), so a small Azurill and a tall Pokémon both lose about the same share of themselves. `BillboardActorScene_Draw`
draws a cut actor's quad with its top brought down and its texture stopped short by whole rows
(`paperwhite2/billboard_cuts.h`: a table of 8 cut actors beside the scene, so its actors' layout stays the original's;
an actor's going or its scene's drops its entry). It rises out of the water and dives in as the cut takes less or all
of it. Not while it lands or flies away (in the air).

**Why the first try failed** (proven in py-desmume, 2026-12-21, `wanderers5/old_step.png`, `depth.png`): the sprite
lowered 8 units showed whole, because the map's water is a translucent surface over a seabed: a translucent polygon
only tints what's behind it, it never hides it. The sprite went from view only once lowered 16 to 24 units more, below
the seabed (`depth.png`, the record's height lowered 8 units at a time), which is the map's depth, not a waterline. The
ring stayed where it started: a phenomenon played once at a place, with the next one started only as each ended (about
a second), so it caught up after each step. And it covered the sprite: the phenomenon's model stands a few units above
its place, so at the waterline its back half was in front of the sprite's bottom (lowered 3 units, behind it; drawn
with the actors' shadows, which the field draws a little farther than the actors and the effects' models, the sprite
covers it: `wanderers5/ring_depth.png`, the ring lowered 3, 6 and 9 units and moved 4 and 8 north).

**What's under it** (`sWaterLook`, a debug toggle: a byte of overlay 36 that a memory poke changes, the default
written there; the overlay loads it again after a battle):

| Look | What | Notes |
| --- | --- | --- |
| `WANDERER_WATER_RIPPLES` (the default, the user's choice) | the rippling water phenomenon's ring (`ENCOUNT_EFFECT_WATER_0`, its shared model at 1.25 times its size, played over and over by one task, `EncountTask_PlayLoopAt`), moved with the wanderer every frame as its shadow is, centred on the cut 3 units lower (`WANDERER_WATER_RING_DROP`), and drawn with the actors' shadows (`PaperWhite2_WanderersDrawRings`, called after the shadows in `FieldRenderPhase2_Fieldmap`), so the sprite covers its back half | on fields that load the phenomenon (those with surf encounters); none elsewhere |
| `WANDERER_WATER_SHADOW` | the actors' oval shadow (`FldeffShadow_GetMaterial`'s billboard, as the fliers'), on the water | every field with shadows |
| `WANDERER_WATER_PUDDLE` | the shallow water's ripple (`FLDEFF_RIPPLE`, a billboard as an actor's in a puddle, twice its size, every 20 frames) | only where the field loads it (shallow water); Route 20 doesn't, so it showed nothing there |
| `WANDERER_WATER_NONE` | nothing: the sprite half-sunk in the water alone | |

It rises out of the water as from grass (no dust, no rustle) and dives into it, inside its ring (a run has no path
over water, so one that runs dives); one that lands on water gets its ring as it touches down. The surf splash
(`FldeffSurfPokemonSplash_StartAtPos`) was looked at but not tried: it belongs to the surfing Pokémon.

**The ring's own art** (2026-12-22, the user's request: to recolour the ring for wanderers only, so that they can be
told from the real rippling spots). The ring is the rippling water phenomenon's model (`ENCOUNT_EFFECT_WATER_0`: the
field effects' archive a/0/7/4, model 72 indoors and 73 outdoors, the same two textures in each, `uo_kage01` 16 by 16
of 16 colours, the shadow with its rim, and `uo_kage02` 16 by 16 of 4 colours, the ring's blob, index 0 clear in both;
its joint animation, 119 and 120, scales and fades them). The wanderers draw their own copy of it:
`tools/paperwhite2/wanderer_ripple.py` packs `res/paperwhite2/wanderer_ripple/ripple.png` (32 by 16, `uo_kage01` on
the left, `uo_kage02` on the right; the original's art, exported from the ROM, by default) into copies of models 72
and 73, their textures' pixels and colours patched in place (a colour the original has keeps its index, so the
default packs byte for byte), added before the encounter data's member of a/1/2/7 (that member stays the last).
`EncountTask_LoadModelCopy` (`fldeff_encount.c`, `#ifdef PAPERWHITE2`) loads the copy for the field's indoors or
outdoors with the phenomenon's own animation, held by a field effect task that frees it with the field's effects;
`EncountTask_PlayLoopAt` takes the copy (the field's own model where it can't load). It's loaded the first time a
field makes a ring, so a field without the phenomenon now has the ring too. The real rippling spots keep the original.
**The editor:** Graphics & Palettes → Sprite sheets → "Wanderers' ring on the water": Download PNG, Import PNG (an
indexed or RGB(A) PNG of 32 by 16, the left half at most 15 colours besides clear, the right at most 3), Apply.
**Proven in py-desmume** (Route 20): a test art tinted red packed, built and drawn as the ring round an Azumarill, the
default art restored after. Tests: `test_wanderer_ripple.py`. Memory: overlay 36 +0x220, and when a ring is first
made about 2 KB of the G3D heap (the model, 1,176 bytes, and its animation, 796) and 0.2 KB of texture VRAM.

**Each species' water cut** (2026-12-22, the user's playtest: Azumarill sank to its face). By default each facing is
cut by 40% of its own face's drawn rows (each facing's animation's first face, read as it's shown: before, the sheet's
first face, facing up, set every facing's). A species' overworld block may set `water_cut`: the pixels of its drawn
rows cut off counted up from its lowest drawn row, one number for every facing (`"water_cut": 3`) or one a facing
(`"water_cut": { "down": 2, "up": 4 }`; a facing left out takes the default), 0 to 63. The packer writes it in the
sprites' rows (`EncountersSprites.waterCut`, up, down, left, right as the field's `DIR_*`, 0xff for the default;
version 5), `PaperWhite2_Encounters_GetSpeciesWaterCut` gives it, and `Wanderers_SetWaterCut` turns it into rows of
the frame for each facing as the wanderer is shown, so the cut follows it as it turns. One that hovers over the water
isn't cut whatever it says. **The editor:** the Overworld card's **Water** row: Default, One for all or Each facing,
each facing's frame drawn with the cut shaded under its waterline and its pixels (the default's shown greyed in an
empty facing). **Proven in py-desmume** (Route 20, every wanderer forced to Azumarill, a test setting of down 2 and up
4 on a scratch copy of its file, not kept): facing down cut 2 pixels (its face and body over the water), up 4, left
and right by default (`wanderers6/azumarill_water_cut.png`). The user's Azumarill is left at the default for the user
to set.

**Over the water** (2026-12-22, the user's playtest: a Pelipper sat in the water). A species that floats over its grass
(`grass: false`, as the fliers) isn't in the water either (`Wanderers_IsHovering`): it hovers 4 units over it
(`WANDERER_WATER_HOVER`, in every state, so a landing ends there and a take-off starts there), uncut, with the actors'
shadow on the water under it whatever `sWaterLook` is, and no ring; it comes and goes in its ways as on land (by default
it swoops in and lands, and flies away, on its flying sprite where it has one). Only the others sit in the water, cut,
with the ring. **Proven in py-desmume** (Route 20, every wanderer made a Pelipper by the species hook; the scratchpad's
`wanderers6/pelipper_water_flyaway.png`): Pelippers hovering over the water with their shadows, one flying away from it,
its shadow under it; a friendly one's note over it.

**Proven in py-desmume** (2026-12-21, the user's save, Route 20, winter night; a water wanderer moved by a memory poke
to the tile 3 east of the shore by the player, the look poked in turn; shots in the session's scratchpad
`wanderers4/`): Azurill, Marill and Bidoof spawned on Route 20's water (surf species there); each sat half-sunk, the
water over its lower half (`water_looks.png`: ripples, shadow, none, and the puddle ripple, absent there); a Marill
dove with a ring where it went (`water_dive.png`). Not tried: a surfing player's battle with one (its touch starts the
battle as any wanderer's, with the surf encounter type).

**Proven in py-desmume, the rework** (2026-12-21, the same save and place, every wanderer made shiny by the hook
above): a shiny Azurill walked a tile on the water cut at the waterline with its ring under it, the ring moving with
it every frame of the step (`wanderers5/water_step.png`, every 4 frames), and dove into its ring at its time out
(`wanderers5/water_dive.png`).

**Memory.** Overlay 36 +0x1c0 (the water's look, the ripples, `FldeffRipple_StartAt`); the record unchanged (its
ripple timer in its padding, 96 bytes); the DS arena 0x16900 → 0x16740 (89.8 KB left). The rework and the shiny walking
sprites: ARM9 main +0x220 (the cut table and its hook, 0x40 of BSS; the record 96 → 104 bytes for its cut and ring,
the store +128), overlay 36 +0x4e0 (the cut, the looping ring, the drawn rows' reader, the walking codes' search); the
arena 0x16740 → 0x16040 (88.1 KB left).

**Art the user might draw:** a ripple ring or an oval of its own for the water wanderers; the rippling water ring is
the phenomenon's, so a real rippling spot and a wanderer look alike.

## Wanderers: leaving at a seam

The user's request of 2026-12-22. Walking from one zone into the next without a gate or a fade (Route 19 into
Floccesy Town, Floccesy into Route 20, Virbank City into the Complex), the old zone's NPCs vanish at once, as in the
original, and so did the wanderers, whose population is the zone's. Now those on the screen leave in their own ways.

**The mechanism.** Every field frame `FieldRoutine_Run` calls `Field_CheckDoRealTimeLoad` (`fieldmap.c`) before the actors'
update: when the player's tile is of another zone in the matrix (`Field_ShouldSwapZone`), `Field_SwapZoneByMatrix`
deletes the old zone's actors (`DeleteAllActors`; not the player), loads the new zone's entities and spawns its
NPCs, and sets the player's zone. The field isn't made again: no `FieldRoutine_Open`, no `PaperWhite2_WanderersReset`,
the same billboard system, effects and loaded map. The wanderers' update, later that frame, saw the zone differ from
its store's and cleared the store (`Wanderers_Clear`). A warp, a door, a gate or a fly makes the field again, which
resets overlay 36's state (`sWanderers.sys` back to none) before the next update.

**Now.** The update tells the two apart: a zone change with the same billboard system as the frame before is a seam.
There `Wanderers_Depart` starts the new zone's population (empty, swept at the filling pace, the first rise in view
after 2 seconds) and, of the old one's:

- those drawn and on the screen (`WANDERER_VIEW_SCREEN`) are marked `leaving` and go in one of their species' ways
  (`Wanderers_StartLeave`: run, with the flee's path search and its trees; fly; teleport; burrow), at once where they
  stand, or once a step, a rise, a landing or an appearing ends (`leaveNow`, which now waits for one standing). A touch
  waiting for the player is let go, and the one touched leaves too; a friendly one leaves like the others;
- the others (off the screen, drawn just past it, or a sprite still loading) go at once, unseen, as before;
- those already leaving go on, so crossing back at once doesn't stop them.

One leaving is no part of the new zone: not counted in its population (`Wanderers_SweepEnd`, `Wanderers_FreeRecord`),
its spacing or the screen's 3 (`Wanderers_NearestOther`), or the view's crowd and drawn count
(`Wanderers_CountView`), so the new zone fills as it would with none; a new one isn't placed on its tile
(`Wanderers_IsLeavingAt`). It keeps its actor slot (its palette) until it's gone, so at most 5 are drawn as ever. The
store has room for it: `WANDERER_RECORDS`, the population's 16 and 5 more (each leaving one is drawn, so one an actor
slot), 21 records of 120 bytes (2.5 KB of main's BSS); a new zone's population takes a spare record only while it
has fewer than 16. It goes as any going one does: at its way's end, past the screen, into its tree. It can't be
battled or met (going, or waiting to with `leaveNow`, which the touch and A skip), and a battle or a menu that makes
the field again forgets it (`PaperWhite2_WanderersReset` frees a leaving one's record), so it isn't seen to leave
after. Its run uses the map as it is, the same loaded map, with the new zone's NPCs in its way. A gate or a fade keeps
the old reset: all go with the old field.

**The flash as one went.** The user saw wanderers that vanished at a zone change show other colours for a moment.
Proven in the melonDS DSi harness (the base build, the instant reset at the seam, filmed a frame at a time, twice: a
Ducklett drawn red and black for one frame before it was gone, the frame after the store had dropped it): the field
draws at 30 frames a second and the screen shows the last frame's geometry until the next one's replaces it, so a
billboard deleted in an update is still on the screen for up to 3 of the screen's frames. Its palette slot's copy
(`paperwhite2_actor_palettes.c`) freed its palette VRAM at once, and the new zone's NPCs' sprites, loaded that frame,
took it; their colours were sent at the next VBlank, while the old geometry still drew the wanderer with that
palette. The fix holds a freed copy's palette VRAM for 3 field frames (`ActorPalettes_Hold`,
`PaperWhite2_ActorPalettes_Tick` from the wanderers' update, all freed with the field's billboards in
`PaperWhite2_ActorPalettes_ReleaseAll`; `PaperWhite2_BillboardActorScene_FreeMaterialOwnPltt` now gives the key back
instead of freeing it). It covers every way a wanderer or the follower lets its palette go: a zone change, going off
the screen, its time up, a battle, a recall into its ball, a sprite switched as it takes off or lands. The same
filmed crossing with the fix showed the right colours until each was gone (py-desmume didn't show the
flash in either build). Palettes were already sent at the VBlank (the billboard system's transfer).

**Checked** (Route 19 into Floccesy Town, a wanderer moved next to the seam in memory): in py-desmume a Sentret ran
off and a Patrat ran and sank, a Ducklett and a Roggenrola flew away; crossing back at once, the Sentret kept running
and Route 19's population filled again. In the melonDS DSi harness a Ducklett flew away and a Sentret ran off, with no
exception. Frames in the session's scratchpad, `seams/shots/`.

## Wanderers: the frame's cost

A profile of 2026-12-22 (the melonDS DSi harness, JIT off, `OS_GetTick` probes round the field's parts) measured the
field's frames on entering an area and walking: the field runs at 30 frames a second, a Run frame and an Alt frame a
loop, and a loop over one VBlank (16.7 ms) is a hitch. The wanderers' share of the hitches, and what changed (the same
behaviour, the work spread or not done twice):

- **The sweep's end spawned up to 3 in one frame**, each 45-70% of a VBlank (144-208% frames). Its spawns now go one a
  frame from the next (`Wanderers_SpawnNext`: the bands taken in turn, each pick checked again as before, the sweep's
  rows waiting till they're done, as the next sweep picks its tiles again). A spawn passes the sprite's config it
  read on to `Wanderers_Show`, which read it again.
- **A spawn's Pokémon** (`EventWildBattleCall_PickWanderer`) read about 14 species' data from the card: the encounter's
  candidates', the lead's, the PID's (`FieldEncount_RollWildPID`'s `PML_PersonalLoad`), by turns, and
  `PML_PersonalLoadBW2` keeps one. `PML_PersonalFetchBW2` (`poke_personal.c`) keeps the last 8 species and forms read
  (8 entries of 84 bytes, 672 bytes of ARM9 main's BSS): a species read again is copied from its entry into the caller's buffer
  (which may still change or free it), not read (four reads: its form's file, then the file's offset and data). The
  personal archive doesn't change while the game runs, so an entry is the same as a read; `PML_PersonalLoadBW2`'s own
  entry, and Black and White's data (`PML_PersonalLoadBW1`, which shares it), are as before.
- **A wanderer shown** read its walking sprite's faces' drawn rows (`PaperWhite2_ActorSprite_GetFaceRows`, for the
  bubbles and the water cut) 128 bytes at a time through `GFL_ArcToolReadRange`, which reads the file's entry in the
  archive's table before each read: about 50 card reads, 75-98% of the frame it came into view. It now reads the
  sheet's data offset once and each part after it in one read (`ActorPalettes_ReadAt`, the palette's reader too), a face
  whole (512 bytes, a 32-pixel face), a face that is the same texture as one before it once, with the config it's
  given: about 14 reads. The last 16 sprites' faces are kept (448 bytes of overlay 36's BSS), so a species seen again
  reads nothing; and one shown by a spawn reads them the frame after, the first of its load (it isn't drawn till its
  sprite has loaded), so they aren't in the spawn's frame. A
  build-time table of each sheet's rows was the other way: the field actors' graphics archive (a/0/4/8) can't take a
  member, since the followers' registry checks its count of files (`Read16(header + 18)`, `paperwhite2_following_registry.c`).
- **The tree and water bitmaps** (57-73% a chunk) were three `GFL_ArcSysReadRange` calls, each opening the map models'
  archive by its path and reading its file table. The member is read through one handle now, made the field's second
  frame (`HEAPID_TAIL` of the field's heap, freed by `PaperWhite2_WanderersReset`); a chunk's trees one frame and its
  water the next (its slot holds none in between); none while any of the field's chunks is loading
  (`Wanderers_AreChunksLoading`, its loader past `FIELD_CHUNK_LOAD_NONE`), nor in the frame a chunk is first wanted, when
  the field's own load of the chunks the player crossed into may start later in the frame. A frame that read the member
  holds the sweep's spawn to the next. The model's entries are read with its bitmap (6 bytes; the table of all of them
  would take 6 KB). Before its header is read, water counts as unreachable (it counted as reachable, as with no member).
- **The sweep's rows** (49 tiles a row, 4 rows a frame for its first 3 sweeps: 25-50% of every Run frame for about 1.3
  seconds after an entry) read every tile's terrain. `tree_tiles.py` now gives each chunk model a third bitmap, its
  spawn tiles: a tile of any collision layer with encounters that isn't water (grass and rare grass), or reachable water.
  Every tile a sweep counts or picks is one, so a row passes the others over (`Wanderers_IsSpawnTile`) and reads the
  terrain of these alone, as before. The bitmaps of the 3 by 3 chunks round the player are kept (the area reaches them;
  9 slots, 1.2 KB of overlay 36's BSS), one loaded a frame with the trees'. A tile of a chunk not kept, a model with no
  collision in its folder (36 of them) or a resort chunk (whose collision the field patches as it loads), and every tile
  while the field's chunks are in layers (`FIELD_G3D_MAPPER_LOCATORS_LAYERS`), is looked at as before. The extra heights
  that gyms and the Plasma Frigate add (`HeightEx`, tile type 0x800000) have no encounters, so they add no grass. Route
  20's chunks have 136 to 236 spawn tiles of 1,024.
- **After a warp** the field is paused by the warp's event as it fades in (about 55 frames), and the fill waited for it
  to end, so it all came after the fade. A new field's population now goes on with its fill sweeps while that entry
  pauses it (`sWanderers.entering`, until the field is first free), placing none in view (`offScreenOnly`: those placed
  are data only, off the screen, as any placed off the screen); in view they come in their ways as before, once the
  2 seconds are up.

**Proven the same:** a check build compared each with the old path on every call in the scenarios below:
the personal data copied from an entry with a fresh read (byte for byte), the face rows with the old reader (each
answer), the bitmaps read through the handle with `GFL_ArcSysReadRange`'s, and each tile the sweep passed over with
the full test (its terrain, its encounter type, the reachable water, the zone): none differed (189 personal entries, 22 face rows, 140 bitmaps; of 374,873 tiles passed
over, none the full test would have counted), over the five scenarios and a 3,000-frame roam of Route 20 (the session
scratchpad's `perf2/`: `instr_chk.py`, `out/chk3_*.log`).

**Measured** (the melonDS DSi harness, the user's save, boot each run, the profile's scenarios; a loop's time against
a VBlank; the first frames of a warp are the field's own loading, out of scope):

| Scenario | Loops over 1 VB | Missed VBlanks | Worst loop | The wanderers' worst | The wanderers' total | The sweep's rows | Card reads |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Floccesy Town into Route 20 (600 frames from the seam) | 7 → 3 | 12 → 6 | 405% → 438% | 258% → 91% | 37.0 → 16.3 VB | 27.7 → 7.7 VB | 368 → 230 |
| Floccesy Town into Route 19 | 7 → 3 | 10 → 5 | 341% → 322% | 183% → 77% | 33.0 → 19.3 VB | 21.9 → 10.1 VB | 361 → 219 |
| A warp (debug 448; 600 Run frames) | 5 → 3 | 28 → 24 | 1064% → 1069% | 138% → 86% | 30.1 → 14.9 VB | 24.9 → 8.4 VB | 210 → 202 |
| A warp to Virbank City | 16 → 14 | 87 → 84 | 2084% → 2096% | 90% → 65% | 20.3 → 16.7 VB | 16.7 → 12.8 VB | 1089 → 1051 |
| A warp to Route 20 | 7 → 2 | 34 → 26 | 1151% → 1153% | 256% → 84% | 34.3 → 20.1 VB | 23.9 → 11.1 VB | 414 → 247 |
| Walking Route 20, 500 frames | 2 → 0 | 2 → 0 | 121% → 84% | 106% → 45% | 24.8 → 12.4 VB | 17.1 → 6.5 VB | 222 → 78 |

The worst loops left are the field's own: the seam's zone swap (its scripts, NPCs and the place name, 3-4 VBlanks)
and the next frame's encounter data, a warp's loads, Virbank's every one. Of the wanderers', six frames in all the runs went over a VBlank,
104-149%, where a spawn, a sprite's load or the member's handle met the field's own work (its chunk load, the
follower's update), the ring's model below among them. Not changed: the water ring's model, read once a field when the first water wanderer is drawn
(`EncountTask_LoadModelCopy`, about 90% of its frame), a cold spawn's pick (the first of each species, 44-59%, its
records read), the ambients' first frame (43-62%, now alone in it), and the field's (out of scope).

## Wanderers: VRAM only at the VBlank

The user's 3DS test (2026-12-23, DSi mode): black horizontal lines, often after a battle with a wanderer ends
(mostly on running from it), with or without the follower, on every C-Gear page, on Route 19; no emulator shows
them. The follower had the same symptom early on, from textures sent while the screen was drawn (following-pokemon.md,
"Performance"). On the DS the 3D engine draws each frame from line 214 of the one before, 48 lines ahead of the
display, so a texture or texture-palette bank taken away from it (to LCDC, which every texture load does:
`GX_BeginLoadTex`, `GX_BeginLoadTexPltt`) anywhere outside lines 192-213 leaves it reading zeros: transparent texels,
lines of the clear colour. Emulators draw a frame's 3D at once, so they never show it.

**The measure** (py-desmume; the session scratchpad's `fliers/ft.py`, `vram:on`, and `vram/vsum.py`): every write to
the VRAM bank registers with its scanline and caller, every texture and palette load (`GX_BeginLoadTex*`, `GX_LoadTex*`,
`NNS_G3dTexLoad`, `NNS_G3dPlttLoad`, `GFL_G3DResUploadTexData*`, `NNS_GfdDoVramTransfer`), every DMA and CPU write to
VRAM, palettes and OAM, the 2D loads of both engines (`GX(S)_Load*`), and the display, brightness and power registers;
`vsum.py` flags a 3D bank in LCDC outside lines 192-213, a 3D load from the field's update rather than the VBlank (the
main loop's `GFLAppUpdate` to `GFL_VBlankUpdate`: such a load lands at whatever line the update reached, the line
emulated only by chance), and a 2D bank to LCDC or a write to 2D VRAM at a visible line, each only while its screen
shows (not behind a fade). Scenarios: Route 19, a wanderer touched, run from (with and without the follower) and
beaten, 900-1,500 frames each after the field is back; 5,000 frames of every drawn wanderer made to leave and new
ones to land, fliers and water ones among them, with the follower.

**Found:** one wanderer path loads VRAM outside the VBlank: the water ring's model copy
(`Wanderers_Water` → `EncountTask_LoadModelCopy` → `EncountCopyTask_Init` → `GFL_G3DResUploadTexData`), which took
texture banks A-C and palette bank G to LCDC from the field's update the first time each field drew a wanderer on
rippling water, so again after every battle (the field is made again) on a route with water wanderers, as Route 19's
Ducklett. In the traces it ran at line 198-200 by chance (its card reads ended there); on hardware it lands wherever
the update is. Everything else the wanderers show goes through the VBlank: sprites and their flying sprites
(`FldBillboardActor_AddActorPosOrReserve`, bound by the field's VBlank task; a field rebuilt after a battle binds its
sprites in the update, but behind the fade), the palette slots (queued for `NNS_GfdDoVramTransfer`), the shadows,
sparkles, dust, bubbles and notes (the effects' shared resources, no load). The VBlank's work ended by line 200 in
every frame drawn (213 at most, in a battle). The C-Gear pages' own writes are the vanilla clock's (`GXS_LoadBG2Char`
once a minute, mid-frame on the sub engine; 2D VRAM writes don't blank a line) and the battle's are its own.

**The fix:** the copy takes its texture VRAM as it's read (`GFL_G3DResSetupTexData`) and waits
(`EncountCopyTask.texturesWait`); `PaperWhite2_WanderersVBlank`, from the field's VBlank task
(`FldActSys_AsyncMatLoadTCBFunc`, beside the follower's and the screen shadow's), sends it
(`EncountTask_SendCopyTextures`), and the rings aren't drawn until it's sent (`EncountTask_AreCopyTexturesSent`), so
the first ring shows a frame later. A copy freed before its VBlank sends its textures first, so its VRAM is let go of
as before (the field goes behind a fade). **After:** the same run-from scenario flags nothing in the field; the ring's
textures go at line 192-193 in the VBlank task, and the ring draws round a Route 20 Azumarill as before. Overlay 36
+0x60. The melonDS DSi harness (copies of the BIOS, firmware, NAND and save) ran Route 20 for 3,000 frames, into a
wanderer's battle, without an exception.

**Not proven:** that the ring was the whole of what the user saw. It sent once a field, so a band for a frame after
each battle on a route with water wanderers; lines that last longer, or that come with no water wanderer about, would
be another cause that no emulator shows (such as the 3D engine running out of time on a line), and the trace found no
other wanderer VRAM write outside the VBlank to blame.

## To test

- **Route 20, grass, spring day, party around Lv. 30:** `encounters.py odds route_20 grass spring day WEATHER_SUNNY 24 30`
  lists what should appear and how often.
- **Shaking grass:** about a third of its battles are Audino. Dust clouds give items about a third of the time.
- **Fishing in an area with no fishing habitats:** no bite at all.
- **Outbreaks**, after `FLAG_SWARMS`: one area each day, and the bulletin board names it.
- **Doubles and triples:** Hoothoot is set to 100% triple (at night, in winter, with three Pokémon that can fight).
  Check the intro, the message, catching after two have fainted, running, and that experience goes to all three.
