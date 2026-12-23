# Paper White 2 roadmap

First agreed with the user on 2026-10-29; audited against what is built on 2026-11-15 and again on 2026-11-25. Each big item has a design doc
for approval before code. Where something is built, the line says where (STATUS.md's dated entry, plugins.md's
section, a design doc's "Built" part, or the code). **Done** means built and the user has seen it; "untested" means
built and waiting for the user's playtest. Nothing here has had the full fresh-save playtest yet: it waits on more
features, and decisions that depend on it (trainer scaling's bosses, the badge soft cap, catching help, the Join
Avenue's further lines) wait with it (STATUS.md, 2026-11-06 "where things stand").

## Status at a glance

| Area | State |
| --- | --- |
| Small things (shiny rate, Shiny Candy, the party-wide Exp. Share, summary EVs/IVs, START debug menu (trimmed, and a release build without it, 2026-12-08), wild triples) | Done |
| Conditions module | Done |
| Encounter overhaul (seasons, times of day, weathers), habitat Dex, level scaling | Done |
| NPC spawn system | Mostly done (loose ends below) |
| Ambients and wanderers (overworld wild Pokémon) | Done, small gaps |
| Following Pokémon and their dialogue and gifts | Done as systems (loose ends below); the content is the user's to write; the lag of a switch, recall and send-out fixed (2026-12-07) |
| The editor | Done for everything built so far; later pages follow their features |
| Script cards (a Shortcuts-style editor for the field scripts, with the interaction block) | Designed 2026-12-19 (`design/script-blocks.md`, a mockup); step 1 built the same day (the language's `interaction` block, the standard behaviours, the Patrat converted); step 2 built 2026-12-20 (the card view and the script window over the Overworld Editor, saved through the language); step 3 built 2026-12-20 (readability: `\l` and `\c` for the page breaks, one Message box card, Lock and Unlock, Run script, the `wild` battle block, named parameters and Interact actions, every movement grouped); round 2 built 2026-12-20 (choosing cards, the sidebar with previews and the bank of commands, movements and templates, the flag and variable usage index with New flag, NPC sprites in the slots); round 3 built 2026-12-20 (Ask yes/no, Choice list, the `trainer` battle, `item_gift` and `pokemon_gift` with their no-room sections and a new gift global 10256, Ifs on the bag, the party and the season, the game's own read as them); round 4 built 2026-12-20, the last (species and item icons, a cry's ▶, the Move's map in its header and bigger in the sidebar with quick steps and click-to-walk, Camera to in tiles, degrees and units with the view through the game's camera, warps with their zone's map); 2026-12-20 also the interaction's joining ability and gender (random and by ratio unless the script names them, a gendered sprite's gender filled in) and its species marked seen in the Pokédex; left: the greeting as a section of the interaction card |
| New screens: DexNav, Pokédex pages, C-Gear | Done; the DexNav lives on the C-Gear's DexNav page (the item screen's planned new UI is dropped, the user 2026-12-09), with chains; the C-Gear's pages (Home, DexNav, Party, Pocket, Map) built and polished, whole-page art with a loading screen between pages and the bezel always shown, the user's art in (Home, DexNav, Party, Pocket, the loading screen, the marks), see-through bars prototyped (off, the user to decide), Party's slot frames blended over the grid, the status bar kept through page changes, Pocket (the bag's Free Space, each item used by its kind, the bag openable on an item), the review round (L and R change tabs, Home's left buttons: trainer card, follower switch, options; centred Party and method bar; the empty texts); the status bar's settings (12 hours, highlighted letters) and save and options swapped; Pocket centred to the pixel; the last polish round (the DexNav's cursor blended, its method the user's choice, the ball centred, the time centred) and Party's status badges; the user's left button icons, and the editor's C-Gear import (every page, piece and side button's icon); the Map page (the user's map, the player marker, the roamers' icons, visited fills, Fly from the map) and the editor's anchor tool; the Map's still background (no grid; its own land mix, 14/4 over major-colour scanlines; a shared tile budget; the user's thicker map art); Home's vignette at 8/8 over the land mixed into the bottom layer, the map 4 pixels left, the user's visited fills, and a round Fly button like Home's side buttons; visited routes' lines lit in the theme's highlight (a record of the routes in the roamers' save) and the user's own Map vignette; the Map in its own overlay (85, the Funfest mission view's, a shell), connectors (the pieces between two places, lit when both are visited) and one icon a roamer (16×16 or 8×8 cells); the minor places' visited markers (the Local mode dropped); Party's menu, a full replacement for the party screen (reworked: one column over the other side, the rest faded, the selected icon bouncing, the user's buttons; white labels, the selected slot's flash and pulse in the user's looks, the columns staggered as the party screen's); the X focus's preparation (2026-12-06): the battery's three dots under the date on every page, Save from Home's No straight back to Home, the field menu's info bar without the IR, ONLINE and WIRELESS icons, the user's updated Medals label; the X focus's first pass (2026-12-06): X focuses the C-Gear's pages as the field menu (the field paused, the top darkened with the arrow bar), Home driven by the D-pad, A, B and START, the save button hidden where the menu has no Save, and the battery's dots reworked (centred, bars in DS mode, red at the lowest); the X focus's second pass (2026-12-06): Map (the Fly button, A to the Town Map's fly), DexNav (the grid by the D-pad, pages, SELECT methods, Y the star, A the Pokédex), Party (the party screen by buttons: hover, menu, submenus, L/R through the party, SWITCH), Pocket (items, pages and the pockets' bar, the item kept in the save, the bar icons' highlight and a tap's flash), Home's side buttons fading from pressed and the follower switched while focused; pass 2b (2026-12-06): Pocket's bar icons recoloured without the grey box, DexNav's Down to a shorter last row, and the follower switched under the focus (the top screen dark, the focus kept); Party round 4 (2026-12-07): the party screen's HP bar, drag to switch, RESTORE (the bag's medicine used for a Pokémon at once), Pocket's tab corner; Party round 5 (2026-12-07): the press's look, the empty dragged slot, the follower's recall and send-out on a new lead, the bold level, the HP bar's fit, and RESTORE and drag to switch on the real party screen; round 6 (2026-12-07): rapid lead swaps keep the right follower, the level and HP 2 pixels left; Pocket's hover and tap looks (2026-12-07, the user's sheet: the focus fades, a touch shows white while held and uses the item on release); the final touches from the user's 3DS test (2026-12-07): Pocket's sheet and hover from the hover look, Party's touches the same focused, a 6-pixel drag threshold, saving from the focus without a flash, Home's Xtransceiver button, Party's FOLLOW and RECALL; FOLLOW's pick kept until an area change and SWITCH's steady white look (its white-flash bug fixed); Party's menu opening and a drag's reorder made light (2026-12-08: the font's glyphs, the menu's piece and labels kept, a swap's icons swapped in VRAM; the same looks, without a swap's torn frames)
in the field (2026-12-05: select a Pokémon, the party screen's actions and field moves, Give/Take/Read, Switch, held
item marks; Party in overlay 85, Map in 82) and Home's green marker the Medal Box |
| Join Avenue offline | Believed done |
| Pokémon Center attendants | Done (Day Care, Training Services, Wonder Trade) |
| Forms (the Spiky-eared Pichu and others), new species, new moves and abilities | Done as systems; content grows with the user's art |
| Rig Editor v2 (battle sprites) | Done |
| Save expansion (Pokédex for 1500 species) | Done |
| Shiny palettes: palette variation, followers and icons on the battle palettes | Done (loose ends below) |
| Sprite Editor (icons and walking sheets) | Done |
| Fairy type | Done |
| Entralink roguelike (the Entree) | Built and playtested; the screens' art is importable (the user's drawing left), C-Gear run display and reaching it in play left |
| Roaming legendaries | Phase 1 built (roaming, encounters, weather, debug menu), with harsh sun and the dry thunderstorm; the editor's Roamers page (roamers, routes, Map icons) built 2026-12-21; the gates' boards' hints (placeholder texts, edited on the Roamers page) built 2026-12-21; the story's releases left |
| Harsh sun and the dry thunderstorm (new field weathers) | Built 2026-11-27, night embers made motes of light 2026-11-28; the user's look check and the 3DS shimmer check left |
| Final wireless removal | Done 2026-12-08: 9 wireless-only screens are shells; the final pass's round 1 (the field overlays' wireless code, the boot's Wi-Fi start and heap, the title's Mystery Gift, Game Sync and WFC Settings) and round 2 (the wireless libraries in ARM9 main, the Subway's and the musical's wireless choices, the beacons' receiving); the arena 0x4460 → 0x1e6c0 |
| Pokémon interaction menu (Feed with the berry picker, Battle, Interact's list: Pet, Talk, Play...) | Phase 1 built (2026-12-16: the menu in plain windows, the berry list, the `Interact` command, the area's memory, reactions, bubbles, Route 19's Patrat as the test); the bag's berry flavour chart (2026-12-14-15); phase 2 in part (2026-12-16: the catch bonus, the shared routines, the last berry and learned flavours in the save, the C-Gear berry page; 2026-12-17 its grid fixed, the bag's layout, an optional art piece and 3 to 4 times as quick); the three-hexagon layout (2026-12-18: a row over the pair, or under it when the script's messages go at the top, the script's Interact list, hidden choices, a lone one made at once) with the user's hexagon art as sprites the same day; the Pokédex's Likes and Dislikes rows (2026-12-20); each action once a meeting, greyed after, with `repeat_feed` and repeating entries, and the moods tuned for one strong berry (2026-12-21); rare friendly wanderers with their own global script, gifts, joining and an enraged attack (+1 Attack and Sp. Atk, the user's approved exception to vanilla battles, 2026-12-21); a joining Pokémon goes into its ball with the follower's recall, which any script can play on an NPC (Interact's `RECALL`, the movement step `recall_into_ball`, 2026-12-22); a joining Pokémon joins as a caught one (the Pokédex's entry page for a new species, a nickname for the party or a box, shiny by chance and with the debug Always shiny, a wanderer with its own PID; Interact's `JOIN`, 2026-12-22); the rest of phase 3 and berry trees left (`design/pokemon-interaction.md`) |
| Move and ability effect designer | Later |

## Order, with what became of each step

1. **Small things first: done.** The shiny rate and the Shiny Candy, the Exp. Share as a key item (STATUS.md,
   2026-10-29; `docs/paperwhite2/items.md`), EVs/IVs on the summary (plugins.md, Hidden stats on the summary screen), the
   START debug menu (plugins.md, Debug menu; a release build leaves it out, plugins.md, Release builds), the title and boot screens' art (the editor's Graphics & Palettes,
   STATUS.md 2026-10-31) and wild triple battles (STATUS.md, 2026-10-30; `encounters.md`, Wild triples). The grid behind
   the Season globe's preview: the Season app has its grid on both screens (STATUS.md 2026-10-28), not checked further.
2. **Phase 1, foundations that change data formats:**
   1. **Conditions module: done** (plugins.md, Conditions; `design/conditions.md`; compiler
      `tools/paperwhite2/conditions.py`; the debug menu's Conditions pages).
   2. **Encounter overhaul: done** (below).
   3. **NPC spawn system: mostly done** (below).
   4. **Fairy type: done** (`design/fairy-type.md`; STATUS.md 2026-11-15: the type, its moves, the Roseli Berry, the
      Fairy Gem, Flower Shield, Fairy Lock, Crafty Shield, the Pixie Plate and Arceus-Fairy, step 2's cases tested).
      **Shiny variants: built** 2026-12-21 (up to four shiny palettes a species or form, by weight from the PID's
      fixed byte; `design/shiny-palettes.md`, "As built"); no species has alternates yet.
   5. **Follower dialogue and gifts: done as a system** (below).
3. **The editor: done for what exists, and growing.** Specialty editors: Encounter, Graphics & Palettes, Follower,
   Overworld, Map, Text, Script, Pokémon (with Add form and Add Pokémon), Move and Ability (with Add move and Add
   ability), Rig, Trainer, Join Avenue, Pokémon Center, Weather, C-Gear Pictures, and the Flag and Var Reference
   (`editor/README.md`). Pages follow features as they settle.
4. **Phase 3, new screens:**
   - **DexNav: done**, a key item, Y-registrable (plugins.md, DexNav; `design/dexnav.md`), and since the C-Gear's pages
     the C-Gear's DexNav page, which replaced the planned new UI of the item's screen (the user, 2026-12-09). **Chains** of normal
     encounters with rising shiny, IV and hidden ability odds (**built** 2026-11-30, plugins.md), shown in the DexNav (`design/dexnav.md`, "Chains"). No
     search: the user dropped it.
   - **Pokédex's new pages: done**: Stats, Data, Moves with the move panel, Evo, Area, Matchups and Flavour, the
     party's and summary's shortcuts, Unova natives, no opening (plugins.md, Pokédex; STATUS.md 2026-11-06 to
     2026-11-11; `design/pokedex*.md`). An HGSS-style grid was an idea only (not started).
   - **C-Gear overhaul: done** (plugins.md, C-Gear; STATUS.md 2026-11-05/06; the editor's C-Gear Pictures page): no
     wireless, the markers as app shortcuts, skins, power saves, the date. **Pages: built** 2026-11-30 (plugins.md,
     C-Gear, Pages; design/cgear.md): Home, DexNav and Party under a status bar and tab bar, placeholder art in
     `res/paperwhite2/cgear/`; polished the same day (the small font, the bezel over the bars, the customized bezel
     colour on every page, centred icons, the condensed method bar, no icon in another's colours), and again (the small
     font 2 px lower, the method bar's colour bleed, no Pokémon chosen by default with the chain in its place,
     prestige levels in gold on Party, the art's per-piece specs); on 2026-12-01 whole-page art (one picture a page,
     its tab lit, theme colours from the bezel, text drawn into it) and a loading screen between pages with the bezel
     always on the screen (no black wipe); the same day five tabs (Map, DexNav, Home, Party, a fifth) after the user's
     tab bar and Home's art above the background picture (the rings and vignette merged into one layer); and the fifth
     tab's page, **Pocket** (the bag's Free Space on hexagons, a touch uses the item as Y or the bag would, the bag
     button; overlay 84, the beacon view's, now a shell; the bag can open on a pocket and item). The user's art went
     in the same day (Home, DexNav, Party with its slot frame a piece put at each slot with a Pokémon, Pocket with a
     bar of the bag's six pockets' buttons, the loading screen redrawn to fit; Map's stored for its page), then the user's
     loading screen at 88 tiles (Party's art budget cut to 85) and their DexNav and Pocket marks, and a Map page
     with only its art; on 2026-12-02 the status bar's settings in Home's edit mode (the time 24 or 12 hours, the
     letters white or the theme's highlight, saved, on every page) and the save and options buttons swapped, and
     Pocket's hexagons centred to the pixel; on 2026-12-02 the **Map page** (the user's map over its land, the player marker, the released roamers' icons, visited fills, and a Fly button that flies from the map with the game's Fly; anchors in `map_anchors.json` with the editor's Map anchors tool; overlay 84 with Pocket, overlay 85 since 2026-12-04). On 2026-12-03 its still background, Home's vignette over the land (built into one bottom layer), the user's visited fills and a round Fly button; on 2026-12-03 the visited routes' lines; on 2026-12-04 the Map in its own overlay (85), connectors lit when both their ends are visited, and one icon a roamer (16×16 or 8×8 cells). The user's Fly icon and the roamers' 8×8 shapes (a cell a trio) are in (2026-12-04); then the minor places' visited markers (the caves, forests and landmarks, by the save's visited places; still and not fly targets in the fly mode). **The Local mode is dropped** (the user, 2026-12-04: not useful enough, and it would make small areas trivial; its reserved toggle, icons and mode are gone). On 2026-12-05 **Party's menu**, Party as a full replacement for the party screen in the field (a touched Pokémon selected; SUMMARY, SWITCH, ITEM with GIVE, TAKE and READ, its field moves by name, POKéDEX; the party list's held item marks; Party in overlay 85, Map moved to 82; the user's small buttons; reworked the same night to one column over the other side with the other slots faded and the selected icon bouncing; the selected slot's colours still the user's to choose), Home's green marker the **Medal Box** with the user's label, and the map without the Clay Tunnel pixel. On 2026-12-06, preparing the X focus: the **battery** on the status bar (three dots under the date, the level as the original C-Gear read it), Save from Home's No back to Home with no field menu between, the field menu's info bar with only the clock and the battery, and the user's updated Medals label; then the **X focus's first pass**: X on the C-Gear's pages focuses the touch screen instead of opening the field menu (the field paused and darkened as for the menu), Home's markers and side buttons driven by the D-pad, A, B and START, the restrictions the field menu's own, and the battery's dots centred (dots on a DSi, bars on a DS, a red warning); and the **X focus's second pass**: the Map's Fly button (A opens the Town Map to fly), DexNav's grid, pages, methods (SELECT) and star (Y), Party driven as the party screen (hover, menu, submenus, L/R through the party, SWITCH by the D-pad), Pocket's items, pages and pockets' bar (the item kept in the save; the bar's icons highlighted in the theme's colours, and a touched one flashing), Home's side buttons fading from their pressed colours, the follower switched while focused (the focus back after); then pass 2b: the bar's icons recoloured without the grey box, DexNav's Down to a shorter last row, and the follower switched under the focus itself (the top screen stays dark, the focus stays). On 2026-12-07 Party's round 4: the party screen's own HP bar, drag to switch, and **RESTORE** (items.md: the bag's medicine for a Pokémon at once, never herbs or Free Space items; its logic in overlay 12, ready for the party screen). The same day round 5: a press's instant look, the dragged slot emptied, the follower recalled and the new lead sent out on a lead swap, the party screen's bold level font and the HP bar's fit, and the real party screen's RESTORE and drag to switch; round 6: the follower stays right on rapid lead swaps (one switch at a time, coalesced), the level and HP 2 pixels left (centred). Then the final touches from the user's 3DS test: Pocket's fixed sheet and a hover that starts lit, Party's touches the same under the focus and a 6-pixel drag (the party screen too), saving from the focus without the top screen flashing, Home's follower button replaced by an Xtransceiver shortcut, and the follower chosen from Party's menu (FOLLOW, RECALL). The same day the Map's visited routes and places were made to count only their own zones (a gate no longer lights the route beyond it). Left: customizable shortcuts; mail's TAKE and the item's MOVE on Party.
   - **Season globe: the Season app is done** (plugins.md, Season app; STATUS.md 2026-10-28). The map per Pokémon
     Center and the art for the dynamic options were not checked in this audit.
   - **The Pokémon interaction menu, with the berry picker inside it: phases 1 and 2 built** (2026-12-16;
     `design/pokemon-interaction.md`, the user's mockups 2026-12-10; the C-Gear berry page built; the three-hexagon
     layout of 2026-12-17 built 2026-12-18 with the user's art). Berry trees are the
     round after it.
   - **Join Avenue offline: believed done** (below).
   - **Pokémon Centers' upstairs attendants: done** (below).
   - **Roaming legendaries: phase 1 built, untested by the user** (design/roaming-legendaries.md, sections 9-10;
     plugins.md, Roaming legendaries; STATUS.md 2026-11-25): the eight roam Routes 1-23 once released (the debug
     menu's Release all for now), move on a 15-minute clock, scatter after a battle, keep their HP and status, come back
     the day after a knock-out, and bring their weather (Entei and Moltres harsh sun, Raikou and Zapdos the dry
     thunderstorm since 2026-11-27). The C-Gear's Map page shows the roaming ones on their routes (2026-12-02, section 11: the Roamers page became that; no heatmap, no HP). The editor's Roamers page (2026-12-21) edits the roamers,
     their groups and movement, the route graph on the town map, and each roamer's Map icon (its cell of
     map_roamers.png and its colour, now in roamers.json). The gates' electronic boards (2026-12-21,
     roaming-legendaries.md section 12) show a hint at a roaming roamer among their news, the roamers nearer the gate
     more likely, from each roamer's `hints` (placeholder texts for now, the user's to write on the Roamers page, with
     `{route}` its route). Left: the story's releases and the hints' real texts.

## Beyond the original order: built since

- **Pokémon Center attendants** (plugins.md, Pokémon Center attendants; `design/pokemon-center.md`, the "Built" parts;
  STATUS.md 2026-11-12; the editor's Pokémon Center page): the Day Care attendant (remote Day Care, transfer fee,
  badges), Training Services (Name Rater, Move Relearner, Move Deleter, Hyper Training, EV resets, ability changes,
  grooming, ball and nature changes) and the Wonder Trade (fee, languages and trainers, odds, held-item tiers, balls,
  forms, exclusions, the special reward), all with a champion discount, from `res/paperwhite2/pokemon_center/services.json`.
  Untested by the user: the Wonder Trade's tuning (item tiers, rates).
- **Forms** (plugins.md, Forms; `design/forms-and-species.md`, `design/form-evolutions.md`; STATUS.md 2026-11-12): Add
  form in the editor, form evolutions, the Spiky-eared Pichu (female, a Zap Plate, never sent back through the Wonder
  Trade; STATUS.md 2026-11-13).
- **New species** (plugins.md, New species; `design/new-species.md`; STATUS.md 2026-11-13): Add Pokémon in the editor,
  the Pokédex numbering, followers, encounters and the Wonder Trade for them, and the Applin line (Applin, Flapple,
  Appletun, Dipplin, Hydrapple) with the Link Cord and the three apples (`items.md`). Their art (battle sprites, walking
  sprites, icons) comes from the user and the Rig Editor; the apples' and Link Cord's icons are copies for now.
- **New moves and abilities** (plugins.md, New moves and abilities; `design/moves-and-abilities.md`; STATUS.md
  2026-11-13): the foundation, Add move and Add ability in the Move and Ability Editors, Apple Acid, Grav Apple, Body
  Press, Fickle Beam, Dragon Cheer, Syrup Bomb, Bulletproof, Sweet Syrup and Ripen.
- **Rig Editor v2** (`design/rig-editor-v2.md`, `design/battle-sprites.md`; STATUS.md 2026-11-12 to 2026-11-14;
  `editor/src/modules/rig/`): sequences and a timeline, armatures with curves, inherit scale per bone, battle-sprite art
  export and import.
- **Save expansion** (plugins.md, Save expansion; `design/save-expansion.md`; STATUS.md 2026-11-12): the Pokédex in the
  Pal Pad's block for 1500 species, old saves upgraded on load, the original block mirrored for species 1-649.
- **Since 2026-11-15:** the Shop Editor and every shop's goods as data (STATUS.md 2026-11-15); the follower's shadow
  fixed across the game's cameras (`res/paperwhite2/follower_camera_fixes.json`; STATUS.md 2026-11-18 to 11-19); palette
  variation in the field and for wanderers (2026-11-18); damage numbers and HP bars in battle (2026-11-20, from the
  Entralink buffs); the Sprite Editor (2026-11-22, below).
- **Also built:** trainer level scaling, the difficulty setting and Prestige levels (plugins.md; STATUS.md
  2026-11-05; their numbers wait for the playtest), the Version Key (kept as a debug tool), the weather calendar and
  the Weather Editor (with a tint editor since 2026-12-21) and the hack's weathers (custom tints; harsh sun and the dry thunderstorm, plugins.md "Harsh sun
  and the dry thunderstorm"), street chatter in Castelia (`design/street-chatter.md`), HMs by learners, name entry without the
  word filter, the Map Editor and map maker (`design/map-editor.md`, `design/map-reader.md`; STATUS.md 2026-11-01 to
  2026-11-05), and the Overworld Editor with its rails, cameras and ambients.

## Encounter overhaul: done

Built per species in `res/paperwhite2/encounters/` (`encounters.md`; the Encounter Editor): zones, methods, seasons,
times, weathers, weights, level ranges and pack flags; compiled per zone, filtered at each encounter by the current
conditions; priority; level scaling from the party's level (`res/paperwhite2/level_scaling.json`); the habitat Pokédex
without its 30-species cap, whose stamps and habitat NPCs count every species since 2026-12-21, and whose grid lists
the special methods' Pokémon (shaking ones) as completion counts them (encounters.md, Completion); the ecological encounters are in `res/` (STATUS.md 2026-11-12).
Not checked in this audit: whether the encounter-biasing abilities (Static, Magnet Pull) as weight modifiers, fishing,
Sweet Scent and rippling-water drops were reworked beyond what plugins.md's Wild encounters lists. Outbreaks and Hidden
Grotto entries are in the Encounter Editor. Roaming legendaries: phase 1 built (above).

## Shiny palettes: done

The goal (`design/shiny-palettes.md`) was one place for a species' colours that the battle sprite, the follower and the
party and box icons all follow. Built:
- **Palette variation** in battle and the field, wanderers included (STATUS.md 2026-11-18).
- **Followers and walking sprites on the battle palettes** (`design/follower-palette-remap.md`, method F; STATUS.md
  2026-11-22): sheets re-indexed onto `normal.pal`, shinies through `shiny.pal` at run time, the separate shiny sheets
  gone; female rows only where the art differs. Opted out: Castform, Cherrim, Hydrapple and the ??? Arceus sheet.
- **Party and box icons on the battle palettes, everywhere** (`design/shiny-icons.md`, `design/icon-screens.md`;
  STATUS.md 2026-11-22 to 11-24): one icon per species re-indexed onto its battle palette and hand-revised by the user,
  each with its own palette on every icon screen (extended palettes on the busy ones), shiny-aware, toned toward the
  vanilla banks at build time (`res/paperwhite2/icon_tone.json`).
- **Alternate shiny palettes** (2026-12-21, `design/shiny-palettes.md`, "As built"): up to three more shinies a
  group (`shiny_2.pal` to `shiny_4.pal`, weights in `shiny_variants.json`), picked for life from the PID's second
  byte, in battle, icons, followers, wanderers, summary and the rest; edited in the Pokémon Editor. Left: the user
  choosing species and drawing their alternates.
- **The Sprite Editor** (Editors): icons and walking sheets edited in battle-palette indices, normal and shiny side by
  side, with review marks (`res/paperwhite2/sprite_review.json`); since 2026-12-21 a new species' or form's icon is
  made with one button (Make battle-palette icon, Regenerate), and a species whose followers show another's sheet gets
  one of its own to draw (New walking sheet).

Left: the user's 3DS pass over the icon screens (`design/icon-screens.md`, section 6), then removing the old three
shared icon banks kept as a fallback; Hydrapple's and Flapple's art and icons (the user is redrawing them); the
user's review of the follower sheets (about 50 flagged in `follower-palette-remap.md` section 9).

## Entralink roguelike (the Entree): built

`design/entralink-roguelike-prototype.md`, `design/entralink-buffs.md`; STATUS.md 2026-11-15 to 2026-11-22. Runs with
a level-100 copy of the party and a forfeit, rooms and room types as data (the Entree Editor), the run's bag, the
Nightmare Ball, Dream Dust, shops, the hub shop and Dream Shards, markers and fogs, random enemy rooms, the buff
catalogue (phases 1-7), enemy scaling, records, the Entree's menu, ranks and their rewards, and the difficulty tiers
(Daydream, Reverie, Delusion, Nightmare) with their modifiers. Playtested three times and rebalanced.

The Entree's screens' backgrounds are importable art (2026-12-21, `design/entree-art.md`: the top screens, the
touch-screen pages, the menu and the page arrows, on Graphics & Palettes → Screens), with the Records' page number on
the title bar between arrows and even margins. Screen changes fade cleanly, the lists show their entry's Pokémon, and every list and record (Nightmares and Special too) follows the rooms and species as edited (2026-12-21). PokéStar Studios' species a room uses are Nightmares, and the Entree Editor shows the save's limits (rooms, bosses, codex, cards, lists) as the build refuses them (2026-12-21). Left: the user's drawings for them, the proper buff screens, the C-Gear's
run display, the records page's other layout tweaks the user listed, and how the player reaches the Entralink in normal play (the prototype
doc says it is reached by the debug menu; check before building anything on it).

## NPC spawn system: mostly done

Built (plugins.md, NPC spawns, Ambients, Wanderers; `design/npc-research.md`, `design/overworld-editor.md`; STATUS.md
2026-10-31 to 2026-11-04; the Overworld Editor): conditions and weighted instances per NPC, picked at zone entry and
again as the hour changes while out of the camera's view; mutually exclusive groups; the real limit behind frozen maps
researched; ambient wildlife on perch points (up to 32 a zone, 8 shown) with paths (perch, hover, curved flight);
wanderers, kept through menus and battles and placed over the whole area round the player, 5 tiles apart, never more
than 3 near the view and none drawn into a view of 8 sprites (2026-12-21, `encounters.md`, "Wanderers: kept, and the
route's population"); rare friendly wanderers met with the interaction menu, an upset one attacking enraged
(2026-12-21, `encounters.md`, "Wanderers: a rare friendly one"); wanderers coming and going in their species' ways
(rising, landing, appearing; running off, flying away, teleporting, burrowing), going at once after the player runs
from their battle, and kept 3 tiles from NPCs (2026-12-21, `encounters.md`, "Wanderers: how they come and go"; which
species does what is the next data pass); runners on a path off the screen, faster than the bicycle, slow heavy ones,
fliers always away from the player and quicker ways of going (2026-12-21, "Wanderers: fleeing that works"); runners
dashing into a tree, the chunks' trees derived from their tree textures and collision at build time
(2026-12-21, "Wanderers: into the trees"; prop trees such as the White Forest's not covered), since 2026-12-22 the
nearest tree within 5 steps by a chance that falls with its distance, small copses too, a tile or two into the wood; a species' own walking and flying sprites, Pidove first (2026-12-21,
"Wanderers: walking and flying sprites"), shiny on walking sprites too (2026-12-21); wanderers on water, cut at the
waterline with the rippling water's ring under them, moving with them (2026-12-21, "Wanderers on water"), each
species' cut set by facing in the Encounter Editor, fliers hovering over the water with their shadow, and the ring's
own art importable (2026-12-22); bubbles over a wanderer's drawn head (2026-12-22); drawn and forgotten by where
the field camera shows them, lower ground farther up the screen included (2026-12-22, "Wanderers: kept, and the
route's population", In view); those on the screen at a zone seam leaving in their own ways, and no wrong-colour
frame as one goes (2026-12-22, "Wanderers: leaving at a seam"); A to meet almost any wanderer (the menu, its battle or
it runs off, by shares; a lower first mood for rarer and aggressive ones) and shy common ones running off as the player
comes near (2026-12-22, "Wanderers: A to meet one"); the wanderers' frame cost on entering an area trimmed (spawns one
a frame, the species' data and sprites' faces kept, the chunks' spawn tiles at build time; 2026-12-22, "Wanderers: the
frame's cost"); fliers' landings and flights kept clear of walkways, cliffs and trees (2026-12-23, "Wanderers: flight
paths clear of the terrain"), and the water ring's textures sent at the VBlank (the 3DS's black lines; 2026-12-23,
"Wanderers: VRAM only at the VBlank"); the user's
hand placements up to Castelia ported.

Left:
- a script's `SpawnRefresh`, and NPCs walking off when their time is over (plugins.md, NPC spawns, "Not yet");
- ambients: the zone's switch, a "!" for an aggressive one noticing the player, a sparkle sound (plugins.md, Ambients,
  "Not yet"); wanderers: flying off when the player comes near (beyond the shy common ones), picking again in the zone, sprites from the
  encounters, and keeping them past a soft reset (plugins.md, Wanderers, "Not yet");
- the maps with many NPCs that freeze: the research found the limits (actors, event data, the 64 billboard materials
  and 128 handles per map) but each map is still checked as the user places things.

## Following Pokémon, dialogue and gifts: done as a system

Built (STATUS.md 2026-10-30; `following-pokemon.md`, Dialogue rules, gifts and steps; the Follower Editor): dialogue as
condition rules, gifts as actions (items or pools), pickups and ambient emotes on steps, a daily friendship from a talk.
The Following Pokémon runtime itself is ported (plugins.md; stages rebuilt 2026-11-05, `design/following-rewrite.md`).
Loose ends found:
- movement routines on tiles (running a circle, running off and back): only the sprite-offset motions exist
  (`following-pokemon.md`, What remains);
- no sample `script` step, so that action's hand-off is untried;
- on a rail the talk's facing is the rail's line, so `facing` clauses read that, and tile bounds don't follow rails;
- a few content gaps: the dialogue library is the user's to write, and the follower is not shown sinking into deep sand
  (tried and reverted, 2026-11-15).

## Join Avenue offline: believed done

Built (STATUS.md 2026-11-06 steps 1 to 4, "no wireless visitors", the owners' own lines, the guide's tip; plugins.md,
Join Avenue; `design/join-avenue.md`; the Join Avenue Editor): the avenue works with no wireless, owners arrive one a
day and open the shops they want, random visitors come and go, the tutorial's owner, no word filter. The user's own
owners and visitors, and the further lines, wait on the playtest.

## Map Editor (a big project): built, still growing

The map views and the Map Editor exist (STATUS.md 2026-11-01 to 2026-11-05, `design/map-editor.md`): collision and
tile painting, new maps and routes, the object library, vanilla-style paths and riverbanks read from the atlas. Still
to build or settle: adding whole new chunks and models as new archive members, whatever Nitro features a custom
Blender model needs beyond the converter (new material slots, draw calls), and polygons (STATUS.md 2026-11-05, "the
open problem"). The Map Editor and the Overworld Editor stay separate editors on one shared map view.

## Still to come, in the user's words

- **The Entralink's screens and run display:** above.
- **Final wireless removal:** one pass at the very end for whatever wireless is left. Until then wireless goes feature
  by feature as each is reworked to be local; no full audit before. Started 2026-11-23: the GTS, Wi-Fi Club, Game
  Sync, IR ranking, linked trades, link multi battles, the recorder's online rankings, the Battle Competition and the
  Dream Radar are shells (`design/wireless-shells.md`). The final pass's round 1 (2026-12-08, `design/wireless-shells.md`,
  "The final pass, round 1"): the IR menu, the wireless group menu, the Funfest mission display, the Union Room's chat
  and players, the beacons' sending and search, the IR and beacon deliveries, the Colosseum's battle event and the
  field's Wi-Fi script commands cut from overlays 12 and 36 (+31.5 KB of arena); the boot's Wi-Fi start and its 40 KB
  heap gone (`HEAPID_USER` +40.6 KB); the title menu without Mystery Gift, Game Sync Settings and Nintendo WFC Settings
  (their processes shells). Round 2 (2026-12-08, "The final pass, round 2"): DWC's Wi-Fi setup and backup, the
  NVRAM, WM, the game's network and its icon and the Wi-Fi beacon scan in ARM9 main are stubs for the wireless
  overlays, the Multi Train no longer offers a friend, the musical's desk for friends runs the solo musical, and the
  Subway's and the musical's link code and the beacons' receiving are gone (+75.2 KB of arena: debug 0xc120 →
  0x1e6c0, release 0xfe80 → 0x22400). Done: what is left is local or shared with local code (the keep-lists in
  `design/wireless-shells.md`), or in overlays that don't set the arena (the Union Room's, the Wi-Fi Train's).
- **The Pokémon interaction menu** (Feed with the berry picker inside it, Battle, Interact's script-built list such as
  Pet, Talk and Play, B to run; three hexagons over or under the pair, built with the user's art 2026-12-18) for the user's
  overworld Pokémon and rare docile wanderers: phase 1 built (plugins.md, Pokémon interaction menu); phase 2's catch
  bonus, joining and gifts, the editor columns and the C-Gear berry page built (plugins.md, "The C-Gear's berry
  page") and its Pokédex Likes and Dislikes built (2026-12-20); phase 3's friendly wanderers built (2026-12-21,
  `encounters.md`, "Wanderers: a rare friendly one"; their reactions to revisit); a joining Pokémon recalled into its
  ball, as the follower is, and the recall for any NPC (`RECALL`, `recall_into_ball`, 2026-12-22); the rest of phase 3 (the pose, the
  art, the numbers) left (`design/pokemon-interaction.md`, section 13); then berry trees.
- **Icons and followers:** the loose ends under Shiny palettes, above.
- **The summary's stats page as a hexagon** (final stats, base stats, EVs and IVs on one page, no L/R toggle): on
  hold for the user's design; measurements and advice in `design/summary-stats-chart.md`.
- **The move and ability effect designer:** later. The pieces for it are in `paperwhite2_battle.c` (small rules kept
  apart on purpose; `design/moves-and-abilities.md` section 9, step 6), with custom animations.
- **Rail maps' precision (Castelia's waterfront and other rail maps):** parked 2026-11-19. Vanilla rails place actors
  loosely: NPCs seem to float as the camera moves, the player can step onto tiles that look unwalkable, and the follower
  draws over a curb or railing in two spots of `castelia_city` (the player doesn't). Fixing it means tracing the rail
  system's fixed-point maths from rail line to world position and the rails' own collision grid
  (`following-pokemon.md` has the camera side); a large investigation, not a quick fix.
- **Later ideas:** a PokéNav-style C-Gear (`design/dexnav.md`, its memory checked), an HGSS-style Pokédex grid, a new species' real art
  as the user draws it. (Roaming legendaries are being built: phase 1, above.) (Day/night encounters by season, wanderers, the party-wide Exp. Share
  and the Shiny Candy, once listed here, are built: see the table above.)
- **The full fresh-save playtest:** after more features land. Test findings and the decisions that wait for it are in
  STATUS.md.
