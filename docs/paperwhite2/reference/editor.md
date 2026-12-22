# The editor: a user's guide

What each page of the Paper White 2 editor edits, the files it writes, and how to do the common jobs. The full detail
of every page (each button and how it works inside) is in [editor/README.md](../../../editor/README.md); this guide
links its sections. Checked against `editor/src/modules/` on 2026-12-21.

## Starting, building, sharing

- **Start it** in WSL from the repository: `editor/start.sh`, then open **http://localhost:7420** in Edge.
- **Build** (Ctrl+B) runs `python3 configure.py w2_us --hack && ninja` and copies the ROM to your playtest folder.
  Choose a debug or release build first in **ROM Options** (below).
- **Changes** lists what changed since the last commit; **Push to GitHub** commits the checked files and pushes them
  (enable it with `"commitEnabled": true` in `editor/settings.local.json`).
- Everything is saved straight into `res/` (and a few `generated/` lists). Each Save is checked by the build's own
  validator first, so a file the build would refuse is never written. Keys: Ctrl+S save, Ctrl+Shift+S save all,
  Ctrl+Z / Ctrl+Y undo and redo, Ctrl+P open any file by name.

## The pages

The sidebar has **Editors** (pages for one subject), **Tools** and **Data files** (every JSON file in `res/`, grouped by
kind, as a form). A page can be linked to as `http://localhost:7420/#tool/<id>`.

| Page (`#tool/<id>`) | What it edits | Files it writes | Details |
| --- | --- | --- | --- |
| **Encounter Editor** (`encounters`) | Wild Pokémon: each species' habitats by season, time, weather and method; areas and groups; outbreaks; Hidden Grottoes; wanderer settings; rarity tiers and level scaling | `res/paperwhite2/encounters/`, `res/paperwhite2/level_scaling.json`, `res/field/grottoes/` | [README](../../../editor/README.md#the-encounter-editor), [../encounters.md](../encounters.md) |
| **Graphics & Palettes** (`graphics`) | Seven pages: Screens (boot, copyright, title, Pokédex pages, the Entree's screens), Sprite sheets, C-Gear art, Item icons, Type icons, Palettes (every `.pal`), Shinies | the art's PNGs and `.pal` files under `res/`, `res/paperwhite2/cgear/`, `res/paperwhite2/type_colors.json` | [README](../../../editor/README.md#graphics--palettes) |
| **Overworld Editor** (`overworld`) | A zone on its 3D map: NPCs, background events, triggers, warps, level scripts, the zone header (with the follower's camera fix of its camera setup), NPC spawn conditions and instances, ambients, buildings (props), camera areas, rails, collision paint | `res/field/events/<zone>.json`, `res/field/zones/<zone>.json`, `res/paperwhite2/overworld/<zone>.json`, `res/field/cameras/`, `res/field/rails/`, chunks' `terrain_*.csv` and `model.glb`, `res/paperwhite2/follower_camera_fixes.json` | [README](../../../editor/README.md#the-overworld-editor), `../design/overworld-editor.md` |
| **Map Editor** (`maps`) | Map chunks in 3D: faces, textures, collision, painting new terrain, an object library; **New map…** turns an unused zone into a map or route | `res/field/maps/models/<chunk>/`, `res/paperwhite2/map_projects/`, `map_objects/`, `map_styles/` | [README](../../../editor/README.md#the-map-editor), `../design/map-editor.md` |
| **Follower Editor** (`followers`) | Following Pokémon: each follower row's settings, species dialogue, shared dialogue, item pools, interactions, emotes and balls | `res/field/actors/followers/`, `res/paperwhite2/following/` | [README](../../../editor/README.md#the-follower-editor), `../following-pokemon.md` |
| **Text Editor** (`text`) | Every message bank, with the talk window preview | `res/text/script/`, `res/text/system/` | [README](../../../editor/README.md#the-text-editor) |
| **Script Editor** (`scripts`) | Field scripts, as cards (**Blocks**), the script language (**Script**) or assembly (**.s**); script templates | `res/field/scripts/<file>.s`, its text bank, `res/paperwhite2/scripts/templates.json` | [README](../../../editor/README.md#the-script-editor), [../scripting.md](../scripting.md) |
| **Pokémon Editor** (`pokemon`) | Species and forms: stats, types, abilities, evolutions, learnsets, Pokédex data, forms (Add form), new species (+ Add Pokémon), battle sprites, follower sprites, cries, palette variation, alternate shiny palettes, berry likes | `res/pokemon/<species>/`, `res/field/actors/followers/`, `res/field/actors/pokemon/`, `generated/species.txt`, `generated/obj_codes.txt`, `res/paperwhite2/palette_variation.json`, `res/paperwhite2/interact/species_flavours.json` | [README](../../../editor/README.md#the-pokémon-editor) |
| **Move Editor** (`moves`) | Every move; + Add move, Retire, Remove | `res/moves/<move>/data.json`, `generated/moves.txt` | [README](../../../editor/README.md#the-move-editor-and-the-ability-editor) |
| **Ability Editor** (`abilities`) | Every ability; + Add ability, Retire, Remove | `res/abilities/<ability>.json`, `generated/abilities.txt` | as above |
| **Rig Editor** (`rig`) | A battle sprite's animation: pieces, bones, default pose, sequences, timeline | `res/pokemon/<species>/<side>_rig_v2.json` and the baked `<side>_rig.json` | [README](../../../editor/README.md#the-rig-editor), `../design/rig-editor-v2.md` |
| **Sprite Editor** (`sprite-editor`) | Pixel editing of party/box icons on the battle palette, and of walking and follower sheets; review marks; Make battle-palette icon and Regenerate for new species and forms; New walking sheet for a species whose followers show another's | `icon_battle.png`/`.json`, follower and walking sheets, `res/paperwhite2/sprite_review.json`, `generated/obj_codes.txt` (a new sheet's code) | [README](../../../editor/README.md#the-sprite-editor) |
| **Trainer Editor** (`trainers`) | Trainers: class, AI, items, party, lines | `res/trainers/data/` | [README](../../../editor/README.md#the-trainer-editor) |
| **Join Avenue** (`joinavenue`) | The avenue's owners and visitors, their shops and lines | `res/field/join_avenue/09_people.json`, `res/text/script/global_10685.txt` | [README](../../../editor/README.md#join-avenue) |
| **Pokémon Center** (`pokemoncenter`) | The upstairs attendants: Day Care, Training Services, Wonder Trade odds and pools, the Champion discount | `res/paperwhite2/pokemon_center/services.json` | [README](../../../editor/README.md#the-pokémon-center), `../design/pokemon-center.md` |
| **Shop Editor** (`shops`) | Poké Mart tiers by badges, the other clerks, Shopping Mall Nine, markets, BP exchange, move tutors | `res/field/shops/` (and species' tutor moves) | [README](../../../editor/README.md#the-shop-editor) |
| **Roamers** (`roamers`) | The roaming legendaries (species, level, group, odds, methods, weather, routes), their groups and movement, the route graph on the town map, each roamer's C-Gear Map icon (cell and colour), and the gates' electronic boards' hints at each roamer (its route a {route} chip) with their chance | `res/paperwhite2/roamers/roamers.json`, `routes.json` | [README](../../../editor/README.md#roamers), `../design/roaming-legendaries.md` |
| **Conditions** (`conditions`) | The shared condition table: the scripts' conditions, zone groups, terrain groups, the debug samples | `res/paperwhite2/conditions/` | [README](../../../editor/README.md#conditions), `../design/conditions.md` |
| **Entree** (`entree`) | The Entralink roguelike: rooms (battles, NPCs, placed on the forest clearings), room templates, the run's settings (rounds, tiers, chances, hub shop, records), the item table, the buff catalogue | `res/paperwhite2/entralink/` (`rooms/`, `templates/`, `run.json`, `items.json`, `buffs.json`, `records.json`, `progress_ids.json`, `flower_tiles.json`) | below |
| **C-Gear Pictures** (`cgear`) | The pictures the C-Gear's help button cycles over its rings | `res/paperwhite2/cgear_pictures/` | [README](../../../editor/README.md#c-gear-pictures) |
| **Weather Editor** (`weather`) | Each zone's default weather and its calendar of dated weathers; the custom tints (add, recolour, strength and style, reorder, remove) | `res/field/zones/<zone>.json` (`weather`), `res/field/weather_calendar/`, `res/paperwhite2/field_tints/tints.json` | [README](../../../editor/README.md#the-weather-editor), `../design/weather-editor.md` |
| **Flag and Var Reference** (`flags`, Tools) | Every flag and saved variable: its name, its uses, its docs; edits only your notes | `res/paperwhite2/scripts/notes.json` | below |
| **ROM Options** (`romoptions`, Tools) | Whether the next build is a debug build (the START debug menu, crash screen, flag watch) or a release build | `paperwhite2.options.json` (not committed) | below |
| **Data files** | Any JSON in `res/` with a schema, as a form or as text; items open in the **Item** view (a berry gets its **Flavours** section) | the file opened | [README](../../../editor/README.md#what-it-does) |

## Pages the README doesn't cover

- **Entree.** Three tabs: **Rooms**, **Items** and **Buffs**. Rooms: the list on the left (New, Duplicate, Delete,
  filtered by round and role, and the room templates under them), the forest clearings' shared 32 by 32 grid in the
  middle (a room has no map of its own: the game picks the clearing by the door taken; choose which clearing is drawn
  behind the grid to check NPCs' places, and show its flower tiles where hidden items may lie), and on the right the
  room's checks and its **Room**, **Battles** and **NPCs** sections. The run's own settings (`run.json`: field weather,
  rounds and their type weights, difficulty tiers, random enemy rooms, the hub shop) are above the list. Items: the
  item pools a run hands out (`items.json`). Buffs: the buff cards, their effects and limits (`buffs.json`). Save gives
  new rooms, battles and catchable enemies their progress IDs (`progress_ids.json`, their bits in the save). Under the
  rooms, **The save's limits** counts what the save and the Entree's lists hold: rooms (of 128), boss and final rooms
  (of 16), Nightmares and special forms (of 64; PokéStar Studios' species count as Nightmares) and the Catchable list
  (of 160), amber at a limit and red past it (the build refuses it); New and Duplicate stop at 128 rooms, and the Buffs
  tab's Add at 128 cards ("Cards the save keeps"). Renaming a
  battle or room renames what other rooms name of it. The run's NPC dialogue lands in the text bank
  `SCRIPT_TEXT_ENTRALINK_DIALOGUE` when built. Design: `../design/entralink-roguelike-prototype.md`,
  `../design/entralink-buffs.md`.
- **Flag and Var Reference.** Every event flag and saved variable, named or not, with whether the game or the hack uses
  it, its comment in `generated/flags.txt` or `vars.txt`, your note, and where it is used. The Script Editor opens a
  small copy of it from a flag or variable slot (**Put in** sends one to the script). The full list and the free
  ranges: [flags-and-variables.md](flags-and-variables.md).
- **ROM Options.** **Debug build** or **Release build**, saved at once and used by the next Build. A debug build adds
  the debug menu on START in the field, the crash screen and the flag watch; a release build is the game without
  them (START does nothing), for sharing or a final playtest.
- **Item** (a data view, not a sidebar page). Open an item under Data files (`res/items/<item>/data.json`, or Ctrl+P
  and its name): the item's form, and for a berry its five flavour strengths with the bag's chart as a preview
  (`res/paperwhite2/berry_flavours.json`). Item icons are in Graphics & Palettes → Item icons.

## How to

### Add an NPC with a script

1. **Overworld Editor**, choose the zone. Show the **NPCs** module, then **Shift+click** a tile to add one there.
2. In its side panel, pick its **model** (**Browse…**: every sprite, filtered by name and bank; people and objects are
   bank 0, walking Pokémon 1, followers 3, the hack's walking Pokémon 4), its facing, its movement (move code) and,
   for a Trainer, its event type (`ACTOR_EVENT_TYPE_TRAINER` sees the way it faces). Its **flag**, if set, hides it
   while that flag is on.
3. Its **script** is a number: the script's place in the zone's script file (`res/field/scripts/<zone>.s`, its
   `ScriptEntry` list, from 1). For a new one, open the file in the **Script Editor** and click **+ New script** in its
   list (it adds one after the last); put that number in the NPC's script field.
4. **Show script** beside the field opens it in the script window over the map. Write it as cards (**Blocks**) or in
   the script language (**Text**). Drop in a template from the sidebar's bank (**Talking NPC**, **Item gift once**,
   **Pokémon NPC**, **Notices the player (!)**) to start.
5. **Save** in the script window writes the script and its messages; **Save** in the Overworld Editor writes the
   events. Watch the load bar in the header: a zone's events must fit the game's 2,436 bytes.
6. To make the NPC appear only sometimes (a season, a time, the weather, a chance a day, a flag), give it a
   **condition** in its panel; **instances** are copies the game picks one of at zone entry. **▶ Conditions** previews
   them. These go in `res/paperwhite2/overworld/<zone>.json`.

A trainer's battle, gifts, wild battles and the Pokémon interaction menu each have a block: see
[../scripting.md](../scripting.md).

### Write and edit scripts

- **Three views of the same script:** **Blocks** (cards), **Script** (the language, `say(3)`, `if (flag(510))`) and
  **.s** (the assembly). Changes in one show in the others; Apply and Save run the same checks.
- **Cards:** a click chooses one, `/` or the **+** between cards opens the command search, drag by the grip to move. A
  slot left empty or wrong is red, and **N slots to fill** blocks Save until they are filled. Messages edit in place
  with the talk window's preview.
- **The sidebar** shows the chosen card's preview, its NPCs, flags and variables with their uses everywhere, and the
  command's reference. With nothing chosen it is the **bank**: commands, movements and templates to click or drag in.
- **Templates** live in `res/paperwhite2/scripts/templates.json`. **Save as template…** makes one from the chosen
  cards; placeholders fill in where it's dropped (this NPC, its species, new free flags and variables, a text).
- **New flags and variables:** **+ New flag** / **+ New variable** in a slot's search takes the next free one of the
  hack's ranges ([flags-and-variables.md](flags-and-variables.md)).
- **Restore** in the Script Editor puts a script back to the last commit or to the original game's.
- The language, the blocks and every command: [../scripting.md](../scripting.md) and
  [script-commands.md](script-commands.md).

### Text and messages

The **Text Editor** has every bank; **Search** finds a text in all of them. `\l` waits for A and scrolls, `\c` waits
for A and starts a new box. Add lines only at a bank's end (**Add line**); **Remove last line** refuses if anything
names it. NPC dialogue is also edited in place in the Script Editor, follower dialogue in the Follower Editor, Join
Avenue lines in Join Avenue, and trainers' lines in the Trainer Editor.

### Wild encounters

**Encounter Editor → Pokémon**: a species' page lists its habitats (which areas or groups, then for each season the
methods, rarity, times of day and weather), its levels, outbreaks, Hidden Grotto entries and wanderer settings (its
Overworld card; its **Water** row sets how much of it the water cuts off, for every facing or each, with a preview of
each facing and its waterline).
**Whole family** puts the evolution line on one page. **Areas** groups areas and shows each area's Pokémon; **Map**
shades the town map by species or diversity; **Settings** has the rarity tiers, level scaling and outbreak share. The
bar at the top previews a season, time, weather and party level. The Overworld Editor's **Wild** panel shows a zone's
Pokémon (read only). How the game uses it: [../encounters.md](../encounters.md).

### Pokédex data

**Pokémon Editor**, a species' **Pokédex** section: entry, category, height, weight, shape, and the form names and
entries. An added species' display number is in its **Added species** card. The Area page and the Habitat List come
from the encounter data, so the Encounter Editor changes them. The Pokédex's screen art is drawn by hand
(`res/paperwhite2/pokedex_art/`).

### Add a species or a form

- **+ Add Pokémon** (the Pokémon Editor's list header): a name, a template to copy (or Blank), whether it's in the
  Pokédex, its display number, the Wonder Trade, and a follower copied from the template. A dry run says what it will
  write. Then give it art (Battle sprite's **Import art…**, the icon, the cry) and its data.
- **Add form** (a species' **Forms** card): a name and whether it has its own stats, types, abilities and moves. Then
  its art, follower rows and Pokédex entry on its page.
- IDs and what exists today: [ids.md](ids.md).

### Sprites, icons and palettes

- **Battle sprites:** the Pokémon Editor's **Battle sprite** card. **Export art (.zip)** gives every sheet, still,
  palette, the icon and the follower's walking sheets with guides; draw in Aseprite; **Import art…** checks and
  previews them, **Apply** writes them. The animated preview's **Normal / Shiny / Shiny 2…** switch shows each of the
  group's shiny variants. **Edit rig…** opens the Rig Editor.
- **Walking sprites:** the Pokémon Editor's **Follower** card, **Import a walking sprite…** (replace a sheet, or a new
  walking sprite for a species that borrows another's).
- **Icons:** the Sprite Editor for pixel work on the battle palette, and **Make battle-palette icon** for a new species
  or form (or **Regenerate…**); the form and species pages import an icon PNG.
- **A walking sheet to draw:** the Sprite Editor's **New walking sheet…** for a species whose followers show another's
  sheet (a copy of that sheet in its own colours, or blank; 6 or 8 frames), then draw it there.
- **Palettes:** Graphics & Palettes → **Palettes** for any `.pal` (hue shifts, ramps, Aseprite import and export),
  **Shinies** to review every shiny, **Item icons** and **Type icons** for those.
- **Alternate shinies:** the Pokémon Editor's **Shiny variants** card (a species' page, or a form's with its own battle
  group): add up to three alternates to `shiny.pal` (`shiny_2.pal` to `shiny_4.pal`, each starting as a copy of it),
  recolour them, weight them in `shiny_variants.json`, previewed on the battle sprite, icon and walking sprite; **Save
  variants** writes them. Changing the weights or the count reshuffles existing shinies. The Sprite Editor and
  **Shinies** show them too.
- Rules the build relies on (16 colours, index 0 transparent, shared icon banks): [../editor-notes.md](../editor-notes.md).

### C-Gear art

Graphics & Palettes → **C-Gear**: drop a PNG anywhere on the page; its file name picks the target (a page, a piece, a
side button, the Map's layers, marks or roamer icons). The page shows the tool's steps and checks, a preview as the
touch screen shows it, and **Apply**; **History** undoes or restores from the last commit. **Map anchors** places each
town map spot on your map. The pictures over the rings are the separate **C-Gear Pictures** page. The art's rules:
`res/paperwhite2/cgear/README.md`.

### Battle sprite animation (Rig Editor)

Opened from a Battle sprite card's **Edit rig…**. **Rig setup**: cut the sheet into pieces, add bones, set the
default pose and layers. **Sequences**: key each loop (Idle, Hop…) on the bones. **Timeline**: the loop the battle plays (its "stay"),
as a strip of sequence clips. **? How rigs work** explains the model; the size against ~40 KB is in the header.

### Weather

**Weather Editor**: a zone's default weather, and for zones with a calendar each season's dates painted with a weather
(**Quick fill** spreads N days evenly). The hack's own weathers (custom tints, harsh sun, the dry thunderstorm) are in
the brush row; their IDs are in [ids.md](ids.md#weathers). **Custom tints**, first in its list, edits the tints
(name, colour, strength, flat or fog, order) with a preview and each tint's uses; a move keeps the data files' references
on their tint and is refused where code names a slot.

### Entralink rooms

**Entree → Rooms**: **New** makes a room with one battle; place its NPCs on the grid (drag, or add), set its battles
(format, enemies, tier), and give each NPC its dialogue. A room's **role** and **round** decide when the run can draw
it. **Templates** are the rooms every generated room of a type is made from. Keep an eye on **The save's limits**
under the list: a 17th boss room, a 65th Nightmare or special form, or a 161st catch won't build.

### Conditions

Conditions (season, time, weather, a chance a day, flags and more) are one format across the hack
(`../design/conditions.md`). In the editor they appear on NPC spawns and instances and on ambients (Overworld Editor),
on follower dialogue rules (**when**, Follower Editor) and on Entree rooms' spawns. The shared condition table itself
(`res/paperwhite2/conditions/`: the scripts' conditions, zone groups, terrain groups and debug samples) is the
**Conditions** page's, which the condition editor's **More conditions** links to.

## What the editor can't edit yet

Edit these by hand (the JSON, against its `.schema.json`, or the art in an image editor), or ask a Claude session:

- **Roaming legendaries' icon shapes** (`res/paperwhite2/cgear/map_roamers.png`): imported as art (Graphics & Palettes
  → C-Gear → Map roamers), with no pixel editor; the Roamers page picks each roamer's cell and colour.
- The **Season app's and Alter Unova's previews** (`season_preview.json`, `version_preview.json`): by hand.
- **Art drawn outside the editor:** the ROM banner (`res/paperwhite2/banner/`), the font glyphs (`fonts/`), the
  Pokédex's screens (`pokedex_art/`), the DexNav templates (`dexnav/`), the opening demo (`res/demo/`). The damage
  numbers' digits and the Pokédex Area icons are on Graphics & Palettes → **Sprite sheets** (import and colours, not
  pixels).
- **The Habitat List's template** (`res/pokedex/habitats/`): its species come from the encounter data.
- **New items:** no "Add item" yet; an item takes an unused ID by hand ([ids.md](ids.md#items)).
- **The wanderers' ring on the water** (`res/paperwhite2/wanderer_ripple/ripple.png`, the shadow and ring textures
  side by side) is on Graphics & Palettes → **Sprite sheets** ("Wanderers' ring on the water"): only the wanderers'
  ring shows it; the real rippling spots keep the original.
- **Rail cameras** are edited by number only; rails' points and lines in the Overworld Editor's **Rails** tab.
- **The Entree's screens' art** is imported on Graphics & Palettes → Screens (`Entree: …`), drawn in an image editor
  from the spec in `docs/paperwhite2/design/entree-art.md`; their first art is the original's.
- **Battle-palette icons** for Appletun and the Spiky-eared Pichu don't exist yet (`icon_battle.png`).

`../data-files.md` lists every data file with the page that edits it.
