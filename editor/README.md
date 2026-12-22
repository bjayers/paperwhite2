# Paper White 2 Editor

*A user's guide to the pages, and every reference doc for building the game:
[docs/paperwhite2/reference/README.md](../docs/paperwhite2/reference/README.md).*

An editor for the hack's data in `res/`, in place, and a button that builds the ROM. It runs in WSL and opens in
Edge.

## Starting it

In WSL, from the repository:

```sh
editor/start.sh
```

The first run installs what it needs (Node.js 22 or later must be installed). Then open **http://localhost:7420** in
Edge. To give it a window and a taskbar icon of its own: Edge's menu, **Apps**, **Install this site as an app**. Stop
it with Ctrl+C in the terminal.

If Edge can't reach it, WSL isn't forwarding the port: check that `localhostForwarding` isn't turned off in
`%UserProfile%\.wslconfig`.

## What it does

- **Specialty editors** at the top of the sidebar, under **Editors**: everything about one subject in one place. The
  first are the **Encounter Editor**, **Graphics & Palettes**, the **Follower Editor**, the **Text Editor**, the **Script Editor**, the **Pokémon Editor**, the **Move Editor**, the **Ability Editor**, the **Rig Editor**, the **Trainer Editor**, the **Pokémon Center**, **Roamers**, **Conditions** and the **Weather Editor** (below). The per-file editors are under **Data files**, which folds away. A page
  of a tool can be linked to: `http://localhost:7420/#tool/encounters`.
- **Every kind of data in `res/`, found by itself.** Each data file names its schema in `"$schema"`; the editor groups
  the files by schema, so a new kind of data, a new field or a new file shows up without changing the editor.
- **A form for any of it**, built from the schema: each field with its description, dropdowns of constants for
  fields that name one, lists you can add to and reorder, and the problems the build would refuse, where they are.
  The **Text** view shows the file itself; valid JSON typed there updates the form.
- **Saving is safe.** The build's own validator (`tools/data/datajson.py`) checks the new text before it replaces the
  file, and the file is written in the exact layout the data tools write, so an unchanged file stays unchanged in git.
  A crash never leaves half a file.
- **Tabs for the editors and the files.** Each editor opened from the sidebar or a link gets a tab and stays open
  behind it, keeping its place (its zone, file, filter, selection). A link from one editor to another (a script's
  trainer, a flag's uses) opens the target's tab, and **← Back to …** at the strip's end returns to where it was
  followed from. Middle-click or × closes a tab. A hidden editor's keys are off and its 3D view stops drawing.
- **Files changed elsewhere** (by you, or a Claude session) reload in their tabs; one with unsaved changes asks first.
- **Build** (Ctrl+B) runs `python3 configure.py w2_us --hack && ninja` and shows the log; the hack build copies the
  ROM to your playtest folder. **Changes** lists what changed since the last commit, with each file's diff.
  **Push to GitHub** (under Changes) publishes edits for the cloud session, which sees only GitHub: it lists the checked
  files (or every one shown), commits them by name with a message you can change ("Editor: encounters, text"), merges
  `origin/main` in and pushes to `main`, trying again when the network fails. A conflict aborts the merge and lists its
  files; it never forces or rebases. ROMs, `orig/`, `extract/`, `build/`, the Script Editor's `notes.json` and files git
  ignores are never staged. It doesn't build.

Keys: Ctrl+S save, Ctrl+Shift+S save all, Ctrl+Z / Ctrl+Y undo and redo, Ctrl+P open a file by name, Ctrl+B build.

## Settings

`editor/settings.local.json` (made on the first run, never committed):

| Setting | Default | |
| --- | --- | --- |
| `buildCommand` | `python3 configure.py w2_us --hack && ninja` | Run in the repository by the Build button |
| `commitEnabled` | `false` | Commit, Discard and Push to GitHub stay disabled until this is `true` |
| `port` | `7420` | |

Restart the editor after changing them. `PAPERWHITE_PORT` overrides the port for one run, so a second copy (a Claude
session's checks) can run beside yours.

## The Encounter Editor

The wild encounters' editor (`src/modules/encounters/`): everything about the wild Pokémon in one place, read from
and saved to `res/paperwhite2/encounters/` (`docs/paperwhite2/encounters.md`), with `res/paperwhite2/level_scaling.json`'s
percent and spread and the Hidden Grottoes' files. **Save** writes the files that changed, each checked by the build's
validator; **Revert** reads them again. With no data there yet, it starts from an import of the original tables, which
Save writes; `scripts/export-encounters.ts` does the same from the command line. Settings' import replaces every
habitat with a new import of the original tables (until saved). Its pages:

- **Pokémon**: the species list, sorted by number, family, generation or name, and filtered to those in the wild
  (a habitat, an outbreak or a Hidden Grotto entry), not in the wild, whose family isn't, or whose family can't be had
  at all (not wild nor traded, given or a static encounter); legendaries and mythicals are hidden unless asked for. A
  species' page has its levels, battle styles, hidden ability, its Overworld card (as a wanderer: where it's met, how
  it wanders, whether it stands in its grass (and so sits in the water, cut at the waterline, or hovers over it with
  its shadow), its **Sprites** (Walking, its follower sprite by default, and Flying,
  shown as it swoops in and flies away, each chosen with the Overworld Editor's sprite picker; **New sheet in the
  Sprite Editor…** opens that editor on the species, `#tool/sprite-editor?species=<folder>`, with its New walking sheet
  panel where it has none), its **Water** cut (the pixels of its sprite the water cuts off on water: the default, 40%
  of each facing's drawn rows, one number for all or one a facing, each facing's frame previewed with its waterline),
  how it **Goes** (runs off, flies away, teleports, burrows),
  **Runs** (its flee speed: normal, a little faster than the bicycle; fast; or slow, a lumber of a tile or two; slow by
  default from 200 kg, its weight shown) and **Comes** (rises, lands, appears), chips where several are one picked at
  random, the default for its type, grass and weight shown until changed), habitats (a list or a map), outbreaks and Hidden Grotto entries. A habitat names areas or groups, and has a slot per season (methods, rarity, periods, weather): one for
  every season or each its own, the season buttons then coloured as the rows. **Whole family** shows every member on
  one page: their levels, and their own habitats or habitats they share (linked copies; each member keeps its own
  rarity and levels; each member's file still has its own).
- **Areas**: the groups of areas (one per parent zone from the import, and your own), which you can add, rename,
  change and remove; then every area by parent zone with its number of Pokémon, its rates, its kind of rustling spots
  (shaking grass, dust clouds, bridge shadows) and its Pokémon by method under the preview.
- **Map**: the town map as the Pokédex's area page draws it (`GET /api/town-map`, `server/python/town_map.py`: both BGs of
  `res/graphics/townmap_gra/` with the route lines, circles and dots, and each place's glow shape from the area OBJs of
  `res/graphics/pokedex_gra/`, coloured by the page; a place without one is a pill or circle), the places
  shaded by species, diversity, one Pokémon's share, or methods with nothing to meet (with methods to leave out), in
  three colour schemes. Clicking a place lists its Pokémon beside the map, with a button to open its area.
- **Settings**: the rarity tiers, level scaling and its gate, the hidden ability's chance, default battles, the
  rustling spots' rule (shaking grass: Audino 30%; dust clouds and bridge shadows: the game's items 30%; the rest from
  the area's Rare, Very rare and Exotic Pokémon, or all of it when there are none), the outbreaks' share (40%), and
  the import's tier thresholds and evolution margin.

The bar at the top sets the preview: season, period, weather, the party's level, and whether outbreaks are on.
`model.ts` has the planned files; `convert.ts` the import; `resolve.ts` the rules the game will follow; `load.ts`
what it reads, including the scripts' gifts and static battles and the swarm table through `GET /api/scan`;
`lookup.ts` the families, legendaries and ways to get each species.

## Graphics & Palettes

The game's 2D art (`src/modules/palettes/`), in seven pages. The art itself is drawn in an image editor such as
Aseprite; these turn it into the game's files and set its colors.

### Screens

The screens art can replace (`res/paperwhite2/art/targets.json`, `docs/paperwhite2/art.md`): the boot logos, the
copyright notice, the hack's own boot screen after it, the title screen's logo and its other screen, the Pokédex's
pages, and the Entree's screens (its top screens, its touch-screen pages and the page arrows; each a backdrop and a
panels layer, `docs/paperwhite2/design/entree-art.md`). Each shows as the game draws it now. **Download as PNG** gives a screen as an indexed PNG in its palette to draw over; **Choose art**
takes a PNG of the screen's size (256×192 for a whole DS screen) and shows it as the DS will, with the tiles and palette
rows it takes and each 8×8 tile that can't be drawn, marked on the preview. **Apply to the game's files** writes the
tiles, screens and colors (`tools/paperwhite2/screen_art.py`, through `POST /api/art/convert`), and the next build packs
them. **Edit its palette** opens the target's palette on the other page.

### Sprite sheets

Sheets of OBJ art that a build tool packs whole from one PNG (`SPRITE_SHEETS` in `server/main.ts`): so far the
Pokédex Area page's icons (`res/paperwhite2/pokedex_art/area_icons.png`, 160×80, packed by
`tools/paperwhite2/pokedex_area.py`). Each shows as the game will (on the page's grey, over its very light grey
copies) with its tool's check. **Download PNG** gives the sheet to draw over; **Import PNG** takes a PNG of the
sheet's size and runs the tool's `check` on it (`POST /api/sprite-sheets/check`): it says how the colors fit the
palette rows, or names the icons with too many colors; **Apply to the game's files** writes it over the sheet's PNG,
and the next build packs it.

The Entralink run's markers are listed here too, from `tools/paperwhite2/entralink_marker_art.py list` (the ten room
markers, 32×32, and each PNG of `npc_markers/`, 16×16, so a new one appears without an edit). They are one picture of up
to 16 colors with index 0 clear: **Import PNG** takes an indexed PNG or an RGB(A) one with at most 15 colors besides
transparency (more, a color index past 15 or another size is refused; a picture with no clear pixel is warned about),
the palette's 16 colors are edited on the page (the picture is checked again with each change), and **Apply** writes
the PNG. A ground marker's top is toward the north, as the player sees it.

**Wanderers' ring on the water** is listed by `tools/paperwhite2/wanderer_ripple.py list`:
`res/paperwhite2/wanderer_ripple/ripple.png`, 32×16, the wanderers' own copy of the rippling water phenomenon's two
textures (the shadow with its rim on the left, up to 15 colors; the ring's blob on the right, up to 3), so that the
ring round a wanderer in the water can look apart from the real rippling spots. Import, check and Apply as any sheet.

### C-Gear

The C-Gear's art as the user draws it (`src/modules/palettes/CGearArtPage.tsx`, `tools/paperwhite2/cgear_import.py`,
`res/paperwhite2/cgear/README.md`), one target at a time, listed in three groups: **Pages** (Home, DexNav, Party, Pocket,
Map, Loading), **Pieces** (the DexNav's and Pocket's marks, the pages' grid) and **Side buttons** (Home's Edit, Toggle
wallpaper, Options, Trainer Card, Follower and Save, and the Map's round Fly button). Drop a PNG anywhere on the page, or **Import PNG…**: its file name
chooses the target (`C-Gear-Party.png`, `pocket_marks.png`, `TrainerID.png`, `Settings.png`...; `shared/cgearArt.ts`
from the tool's hints, else its size where only one target has it), and the **Target** chooser changes it. Then, in
boxed sections:

- **Import**: the file, the target, the **Steps** the tool did (Party's working file: the slot's hexagon at x 24-127,
  y 32-71 cut out into `party_slot.png` and cleared from `party_art.png`; a 160-wide `pocket_marks.png` cut to the
  game's 120, saying how many opaque pixels it left out; a button's icon: each colour matched to the buttons' palette
  row, 14.pal/15.pal row 0, its own index where the colour is there, else the first entry with it, else the nearest,
  named) and the **Check**: the build's own (`cgear_pages.py`: a size, palettes in blocks of 16, each tile in one block,
  each piece's tile budget, Party's art and slot together), warnings where the README asks for clear pixels (the
  loading screen over the status bar, the marks' unused corners), or "the same as the game's files". **Apply to the
  game's files** writes them; the next build packs them.
- **Preview**: in the game's files now and with the import, as the touch screen shows it: a page over the grid (Home
  over the rings, with its six buttons; the loading screen over DexNav's art), Party's slots blended over the grid at
  their six places, the bezel on top; a piece on a checkerboard; a button normal and pressed in the boy's and the girl's
  colours (the pressed look is the same icon in the pressed row) and on Home.
- **History**: **Undo** writes back the files as they were before this session's last Apply or Restore (the server
  returns their bytes with each write and takes back only the target's files); **Restore from the last commit** puts
  back the committed files (a button: only its icon, from the last commit's `16.png` or `map_buttons.png`, so the
  other buttons stay).

The server's `GET /api/cgear-art/targets`, `POST /api/cgear-art/check` and `POST /api/cgear-art/restore` run the
tool with its `--out` folder in a scratch directory and write through the project, never the tool itself.
`tests/cgear-art.test.ts` checks the file names, the cut-out, the crop, the checks and an icon's colours on fixtures.

The Map page's targets: **Map land (bottom layer)** (`C-Gear-Map-bkg.png` → `map_land.png`), **Map background
(scanlines, under the land)** (`C-Gear-Map-bg.png` or `map_bg.png` → `map_bg.png`), **Map vignette (blended over the
land)** (`C-Gear-Map-vignette.png` or `map_vignette.png` → `map_vignette.png`, Home's by default), **Map marks**
(128×48, or the first 128×24: the player marker, the visited fills and the minor places' marker) and **Map roamers** (`roamers.png` → `map_roamers.png`, checked for the roamers' colour
entries); the round Fly button's icon is a side button: **Map's Fly button** (`C-Gear-Map-fly.png`, `fly.png`), 16×16
matched to the buttons' palette as Home's are and written into `map_buttons.png` (16×16; the Local/Regional toggle was
dropped on 2026-12-04, and its targets with it), previewed normal and pressed for the boy and the girl and on the Map. A Map target previews the page
as the game builds it: the land mixed over the background (14/16 + 4/16, the build's bottom layer), the vignette
blended over it (8/16 + 8/16), the art, the Fly button. The art, the vignette and the bottom layer share the page's 580
tiles in any split: their checks give the bottom layer's tiles and colours (at most 12) and end with the total
(`Map together: … of 580 tiles`), and only a total over it is refused.

**Map anchors** (the list's last group; `src/modules/palettes/CGearMapAnchors.tsx`, `shared/mapAnchors.ts`): where each
town map place is on the user's map (`res/paperwhite2/cgear/map_anchors.json`). The map as the touch screen shows it
(the tool's Map preview) at 2-4×, every anchor a dot (towns yellow, routes blue, landmarks purple) labelled with its
place (Labels off shows only the chosen one's); beside it a **Filter** (name, zone or kind), the chosen **Place** and its
**x, y**, and the list. Drag a dot, click one or a name to choose it (highlighted in both), type its x and y, or nudge it
with the arrow keys (Shift: 8). **Save anchors** writes the file through `PUT /api/file` (the build's validator, the
data tools' layout: one line a place, so a move changes one line), **Discard changes** reads it again; **History**'s
**Undo** writes back what the last Save or Restore replaced, **Restore the anchors from the last commit** takes HEAD's.
`tests/map-anchors.test.ts` checks the round trip byte for byte, one move one line, clamping to the screen, the names
and that `cgear_pages.py`'s packer reads what the editor writes.

### Item icons

Every item's bag icon, the hack's items first ("Paper White 2's items": every constant in `docs/paperwhite2/items.md`'s table, plus any item
`generated/items.txt` gives where the original game had an unused one or past its end, or marks with a `# Paper White 2`
comment, so a new item shows there without a list to update; `server/python/item_icons.py`'s `hack_items`), then all by
number, with a filter. An item shows the icon and palette that `src/system/pml_item.c`'s table gives it in the hack's
build, files of `res/items/` (`server/python/item_icons.py`, with the packer's `tools/data/item_icon_data.py`).
**Download PNG** gives the icon to draw over; **Import PNG** takes a 32×32 PNG, indexed with indices 0-15 (0
transparent) or RGB(A) with at most 15 colors besides transparent pixels, and shows it as the game will
(`POST /api/item-icons/check`); **Apply to the game's files** writes its icon and palette over the item's files, and
the next build packs them. Files that other items show too are named, since Apply changes those items' icon as well.

### Type icons

Every type's label (the 32×16 picture on the summary, bag, PC box, Pokédex, battle party list and move menu), the row of
the label palette it is drawn in, the battle move button's colors and the battle HUD wedge's colors, a type at a time
(`src/modules/palettes/TypeIconsPage.tsx`, `server/python/type_icons.py`; the labels, their rows and the buttons'
palettes are read from `src/system/app_menu_common.c` and `src/ov168/btlv_input.c`, so a label or row that code
moves follows). The list is by palette row. Per type:

- **Label art**: **Export PNG** gives the label as an indexed PNG whose palette is its row's (draw with those indices;
  recolor by changing the PNG's palette); **Export all labels (sheet)** gives all 19 on one 128×80 sheet whose colors
  0-15, 16-31 and 32-47 are rows 0, 1 and 2 (a label's pixels use its own row's colors). **Import PNG** and **Import
  sheet** check the size and that no pixel uses a color outside the label's own row (`POST /api/type-icons/check`),
  then list the pictures and the palette entries whose color would change, naming the other labels and menu icons that
  draw with each ("also used by ...: they change too"). **Apply** writes the labels that have other pixels
  (`res/graphics/app_menu_common/NNN.png`) and, only if a color changed, `033.pal` (the other rows' lines stay as they
  are). An unchanged export imports as "nothing to write".
- **Palette row**: the row's 16 entries, each with how many labels and menu icons use it (0 transparent, 14 and 15 the
  letters' shadow and letters, which every label of the row shares; `free` for entries 1-13 that nothing uses). Click
  an entry to edit it live (every label of the row, the previews and the list redraw); **Save row** writes only that row.
- **Where it shows**: the label on stand-in backgrounds of the summary and bag, the Pokédex and the box.
- **Battle move button**: the type's palette in `res/graphics/btlv/` (entries 8-13, the button's gradient, light to
  dark) with a schematic of the button, not the game's art. **Save** writes that palette.
- **Battle HUD wedge**: the type's fill and edge in `res/paperwhite2/type_colors.json` (rounded to the DS's 5 bits an
  axis; `tools/paperwhite2/type_colors.py` packs them into `paperwhite2/type_colors_config.h`, which the HUD's C reads),
  with buttons that take a color from the label's own entries, and a schematic wedge alone or beside a second type.

How many colors a label can use is set by its row: three rows of 13 shared entries serve 9, 6 and 4 labels, so a
flashier label recolors the entries it shares unless it uses the free ones (the page lists them per row, and says what
changing a shared entry does to the others). A new row (more colors per label) would be a code change on every screen
that loads the type palette (each loads exactly three rows), and moving a label to a less crowded row is a table in
`app_menu_common.c`; the page does neither. ??? (type 17) is listed because its member (51) is a contest picture in
row 0.

### Palettes

Every JASC palette (`.pal`) under `res/`, by folder: a Pokémon's `normal` and `shiny`, a trainer's, an item's, a
graphics archive's members, the hack's own.

- **The colors** are the DS's: 5 bits an axis, 0 to 31, written as the data tools write them (`pal.ts`), so an
  untouched color never changes and the build reads what is shown. A palette of more than 16 colors shows in rows of
  16; each row's first color is transparent in a sprite.
- **Editing:** click a color (Shift for a range, Ctrl to add one) and set it by its axes, a hex code or the picker. The
  selection can be shifted in hue, saturation and lightness, made a ramp from its first color to its last, copied and
  pasted, or taken from the palette beside it. Ctrl+S saves, Ctrl+Z and Ctrl+Y undo and redo.
- **The preview** shows an indexed PNG of the folder in the palette (zoom, which row of the palette a 16-color image
  uses, color 0 transparent, only the selected colors), and the same image in another palette of the folder beside
  it: a sprite's shiny palette opens beside its normal one. Clicking a pixel chooses its color. **Open a PNG** shows
  one from your computer, such as work in progress in Aseprite.
- **Files:** **Download .pal** for Aseprite (its **Load Palette** reads JASC), **Import colors** from a .pal or an
  indexed PNG's palette, **Save as** and **New 16-color palette** for new files under `res/`.

### Shinies

Every Pokémon's and form's front sprite (`front_single.png`) in its `normal.pal`, then its `shiny.pal`, as the DS
shows them, by number, 48 a page, filtered by name or number, or to the shinies the same as their normal colors (5
today) or different, or to those with alternate shinies. The musical's sprites are left out. **Edit shiny** opens the shiny palette on the Palettes page, with the normal one beside it.
A group's alternate shinies (`shiny_2.pal` on) follow its shiny, with each variant's share; **Variants** (or **Add
variant**) opens its Pokémon Editor page, whose Shiny variants card edits them. The Palettes page opens an alternate
beside `normal.pal`, and `#tool/graphics?page=palettes&path=…` opens any palette there.

## The Follower Editor

The Following Pokémon (`src/modules/followers/`, `docs/paperwhite2/following-pokemon.md`), in five pages. Every file
is edited through the shell's documents without a tab of its own (`documents.hold`), so the page's **Save** (Ctrl+S)
checks each with the build's validator, **Revert** throws the changes away, Ctrl+Z and Ctrl+Y undo and redo, and a
file changed on disk reloads.

- **Pokémon**: the species that have followers, by number (filtered by name, or to those with their own dialogue). A
  species' page has each of its followers (form, sex, shininess) with its sprite in its palette, or the sprite it
  shares, and its settings: the "follower" object of its field actor (`res/field/actors/followers/<name>/data.json`),
  its animation profile, art offset, side gap and walking gaps (a walking sprite a row names is drawn too).
  `#tool/followers?species=SPECIES_X` opens on a species, `&form=N` with that form's first row open (the Pokémon
  Editor's Follower cards link there). Then its own dialogue
  (`res/paperwhite2/following/dialogue/species/<name>.json`), or a button that starts one, and the shared rules that
  name it.
- **Shared dialogue**: `dialogue/shared.json`, the rules every follower has (talk, ambient, pickup), the talk's
  friendship and the library's messages. A rule's **when** is a condition of the conditions engine, as its schema
  gives it.
- **Item pools** and **Interactions**: `pools.json` and `interactions.json`.
- **Emotes & balls**: the bubbles' and the balls' art, whose colors Graphics & Palettes edits.

Under each dialogue file, **How its messages look** shows every message as the game breaks it: pages at `[C]`, lines
at `[N]` and line breaks, a ▼ where `[L]` waits for A, the words filled with examples, and a line in red that is
probably too long for the window.

## The Text Editor

Every text bank (`src/modules/text/`, `docs/data.md`, Text): the story's, `res/text/script/` (each zone's and global
script file's messages), and the rest, `res/text/system/`. A bank lists its messages by their file's line number,
filtered by text or ID; **Search** finds a text in every bank. A message is edited with its line breaks as real ones,
and shown in the talk window as the game draws it: the bottom balloon of `talkmsgwin.c` (30 by 4 tiles, the frame of
`res/graphics/winframe/05.png` in `00.pal`), the game's own font 0 and its palette, printed a letter a frame. A click
is the A button: it finishes the text up to the next wait, or goes on after one. The two page breaks show as `\l`
(`{be00}`: waits for A, then the next line scrolls in; `STRCMD_STREAM_PAGE_SCROLL`) and `\c` (`{be01}`: waits for A,
then a new box; `PAGE_CLEAR`) in every message box of the editor (this page's, and the Script Editor's and the cards'
through `MessageEditor`), typed so too, and the files keep the codes (`message.ts`, `toCodeEditable`; a compressed
message, stored with `\c` first, keeps its codes). `{ff00:n}` colors (1 red, 2 blue, 0 back), and a script's words
(`{0100:n}` and the like) show as `Word0`; a line that runs past the window is reported. Save (Ctrl+S) writes every
changed bank; Ctrl+Z and Ctrl+Y undo and redo outside the text box. A message shows its line and, where no `\from`
line stands for several, its number in the bank, which code and data use.

**Add line** appends an empty message after the bank's last one, with a new ID in the bank's style
(`<Bank>_Text_Empty_N`, as unpacking names empty messages), and **Remove last line** removes the last message if no
script, data file or code (`res/**/*.s`, `res/**/*.json`, `src/`, `include/`) names its ID. Messages are never
inserted in the middle: what names a message by its ID follows it, since the build rebuilds the IDs' header, but code
and data that give a message by its number (a range such as the Castelia crowds' `msg_base`, a C table, a bank read by
species) don't, and no search finds those for certain. `tests/text-banks.test.ts` checks that adding and removing a
message gives every bank back byte for byte.

The font isn't in `res/`: `GET /api/font` reads it from the user's extracted ROM (`extract/w2_us/files/a/0/2/3`, or the
build's copy), and it is only shown. Without it, the preview says so.

Other editors reuse it: `<TextBox text={...} />` is the window alone, `<MessageEditor path={...} line={...} />` (or
`id={...}`) one message's editor with it, and `<TextEditor bank={...} line={...} />` the whole page.

## The Script Editor

The field scripts (`src/modules/scripts/`, `res/field/scripts/<file>.s`), a file whole or one of its scripts, by its
number in the file's `ScriptEntry` table (the number the zones' events call it by): from its label to the next
script's, with its own labels and movements. In the list of the file's scripts, each shows the overworld sprite of the
map's NPC that runs it (a blank where none does). The text is highlighted: commands (in red when `field_script.inc` has no
such macro), labels and the labels they jump to, constants, numbers, comments, and message IDs. Clicking a line shows
its command's parameters, a **Go to** for a label it names, and a message ID's message from the text bank the file
includes, editable, in the talk window. Save (Ctrl+S) writes the scripts and messages changed; the build assembles
them, so a mistake shows in the build's log.

What can be written in its language view, with the Pokémon interaction block and the named globals:
`docs/paperwhite2/scripting.md`.

**Blocks** (beside **Script** and **.s**; `CardView.tsx`, `cards.ts`, `cardLabels.ts`; the design in
`docs/paperwhite2/design/script-blocks.md`) shows the script as cards, one a command, over the same draft as the
language view, so the two stay in step and Apply and Save go through the same checks:

- **Cards** are one line: a grip, a fold for a block, the category's icon and colour, a sentence with typed slots, a
  delete. **Short labels** ("Flag on", "Message", "Walk ↑ × 1") or **Sentences** (remembered). The common commands
  have their own sentences (messages and what follows them, flags and variables, movement and its wait, talking's start
  and end, sounds and cries, items, battles, global calls, the interaction's standards); any other command is its
  language name and a slot for each argument, typed by the command reference. **Message box** is one card for every
  message: a style (the NPC talked to's bubble, another NPC's, the event box, the info box, a sign, a shout, a
  checkered box, a box at a place), only that style's own slots (an NPC, x and y, a window), the text, and what follows
  (wait and close, wait and keep, no wait, or close at once where the text waits itself; a sign waits by itself, so
  close or keep); its ⋯ sets the window's position and frame, which show on the card only where they aren't the usual.
  It is the language's shortcut (`say`, `say_npc`, `say_event`, `say_bubble`, `say_sign`) or the style's command with
  the wait (`wait_message()` or `wait_for_button()`) and close after it, as written, and a new or changed one is the
  shortcut where there is one. `lock_all()` with `face_player()` is **Lock** (and `unlock_all()` **Unlock**); a call
  of another script of the file (`Script_8();`) or a jump to one is **Run script** with a picker of the file's scripts
  (number and first message) and **then come back** (a call) or not (a jump); `get_pokemon_param`'s parameter and
  `get_party_count`'s mode are named dropdowns; each of the `interact()` command's actions is its own card ("Get mood
  of NPC 8 → 0x8003", "Show emote Happy over NPC 8", the action a dropdown, only its own slots; the emotes, marks and
  tiers by name, read from `include/paperwhite2/interact_actions.h`). Anything without a card (asm, aliases, and what
  doesn't parse yet) is a **Script text** card, kept as written. The file's closing `.balign 4, 0` (its end padded to
  4 bytes, as the dumper writes it) doesn't show at the end of its last script: Apply writes it back at the file's end.
- **Blocks:** If with its else-ifs and otherwise (a flag set or clear, a variable compared with a number or another
  variable, or an expression), Switch with its cases, a choice list with its options, a **Move** with its steps as step
  cards (Walk, Run, Jump and the rest by kind, way and speed, × a count; Pause by frames; the step's name opens every
  action of `movements.json`, grouped: walk, run, face, step and turn, jump and hop, in place, emotes, pauses, show and
  hide, facing and animation, special, unnamed), a named movement, the **interaction** with its Interact list's
  entries and Feed, Battle and B, each **Standard** until **Customize** puts the standard call in to edit (**Use
  standard** takes it back out), and the **Wild battle** (`wild(...)`): its species and level (a number or a
  variable, or four fifths of the lead's), its sections **Won**, **Caught** and **Ran away**, a loss's blackout
  handled by itself, its flags in its ⋯. Every block folds; **Fold all** and **Unfold all**.
- **Blocks that condense the game's patterns** (round 3; each is exactly the statements the game's scripts write, and
  those statements read back as it, checked by giving them back): **Ask** (a question's message box left up, the
  yes/no window into a variable, a close after the answer where there is one, then **Yes** and **No or B**: the
  `yes_no_box` and the `if` on its answer, either way round, 344 of the game's); **Choice list** (a menu and the
  switch on its choice: each option its text, value and cards, an option with no case "as otherwise", and **B, or
  else**: 56 of the game's; a menu laid out otherwise stays a menu and a switch); **Trainer battle** (`trainer(...)`:
  **Won**, and a loss's blackout, or **Lost** where the flags let the player lose, "loss: go on"; the second trainer and
  the flags in its ⋯); **Give item** (`item_gift(...)`: item × count with the game's fanfare and message, or its "the
  bag is full", and **+ if the bag is full** for what follows then: 181 of the game's) and **Give Pokémon**
  (`pokemon_gift(...)`: species, level and shiny on the card, form, item, ball, ability and gender in its ⋯ and on the
  card where they aren't the usual; **+ if there's no room**). An If's condition can also be **the bag** has (or
  lacks) an item × a count, **the party** has (or lacks) a species, **the season** is (or isn't) spring, summer, autumn
  or winter: the command that reads it (`check_item_bag_number`, `poke_party_get_count_by_species`, `store0x_d2`) goes
  with the If, into 0x800c for new ones (43 of the game's read so). The time of day has no command, so no such If.
- **On the map** (round 4; `MapPreviews.tsx`, `mapPreview.ts`, `cameraUnits.ts`, `zoneScene.ts`), on the zone the
  script was opened from (else the first whose script file it is): a **Move**'s header has a small top-down map of its
  walk (the zone's tiles by kind: blocked, water, grass, ground; the other actors as dots, the player yellow; the walk
  from its ring to the walker's triangle, its way); chosen, the sidebar shows it on the Overworld Editor's map, straight
  down, with the actors' sprites where they stand at that point of the script (the map's NPCs start on their tiles,
  the player in front of the NPC whose script it is, else on the middle of a trigger that runs it; every Move and
  Place NPC before it, in the cards' order, both branches of an If as written). Buttons add steps: **Walk**, **Face**
  and **Jump** each way (a walk the same way as the last adds to its count, at the Move's own speed), **Pause**, **!**
  and **Undo step**; a click on a tile adds the walk there (across, then up or down), **Shift**+click puts the player.
  A step moves as its movement's description says ("Walks a tile up", "Jumps 2 tiles left", "Steps a tile up facing
  left"); a count that's a variable counts once. Collisions aren't checked.
- **The camera:** **Camera to** (`move_camera`, EvCameraMoveTo) shows its values in words: the target's **tile** x
  and z (the tile whose centre it is: tile × 16 + 8 units), its **height** in tiles, **pitch** and **yaw** in degrees,
  the **distance** in units (the normal camera's is 237) and the time in frames; each writes the game's units back
  (angles in 65536ths of a turn, the rest fx32), and a value the shown number doesn't give back exactly (the game's
  heights such as 0x1000f, the ground's own) shows with ≈ and stays as written until changed. Chosen, the sidebar
  shows the zone through the game's camera as the command leaves it (the default camera's target offset and field of
  view kept, as the game keeps them), the NPCs where they stand then; a click on the map sets the target to that tile
  at its height. It warns where the camera is still bound to the player (no **Unbind camera** before it: the game then
  keeps the player as the target). Camera start, end, Unbind, Bind, Wait, **Camera to normal** (`reset_camera`) and
  **Camera back** (`ev_camera_return`) have cards too, the normal ones showing the zone's normal camera over the
  player.
- **Warps** (`map_change_warp`, `teleport_warp`, `teleport_warp2`, `quicksand_warp`): the zone by name, the tile and
  the facing as a dropdown; chosen, the sidebar shows the zone it goes to with the player on its tile, and a click
  sets the tile (a warp with a height takes the tile's).
- **Icons:** species (their menu icon) and items (their bag icon) in their slots and pickers; a **Cry** card has a
  **▶** that plays the species' `cry.wav`. The music and sound effects are sequences the editor can't play, so they
  have none.
- **Slots:** a text by its line, with its preview, and the file's lines to choose from with the chosen one editable in
  place (the Text Editor's editor) and **+ New line**; a flag by its number and a variable by its hex, each with its name
  beside it (the constant's or your note from the Flags & vars reference), which opens a search of the named ones;
  species, items, sounds and other constants from a search; choices as dropdowns, which close when their button is
  clicked again. Numbers have small up and down arrows and change with a drag left or right (Shift: by 10). A slot left
  empty or wrong (a variable outside 0x4000-0x41AE and 0x8000-0x8061, the game's) is red, and the **N slots to fill**
  pill blocks Save; clicking it shows the first.
- **Adding:** `/`, a **+** between two cards (on hover) or an empty block opens the command search: grouped, the most
  used first, every command while searching (in a Move, the steps).
- **Dragging** is by the grip only, into and out of blocks, steps only among Moves. While a card is held nothing above
  it folds, and below it only the interactions and wild battles do (never an If, an Ask or a trainer battle); the
  blocks it's in stay open, a folded block opens when held over for half a second, and the card stays where it was let
  go.
- **Choosing cards:** a click on a card's empty part (its words) chooses it, with a clear highlight, and so does a
  click in one of its slots or fields, which goes on working (it chooses that card alone, Ctrl adding it, and never
  lets it go); a click on its empty part again, a click outside the cards or **Esc** lets it go (Esc with nothing chosen goes on to close the
  window); **Ctrl**/**Cmd**+click adds or takes a card, **Shift**+click chooses a run of its list; **↑** and **↓**
  move the choice. A block chosen takes its cards with it (shown lighter); **Ctrl**/**Cmd**+click on one of them
  lets it go: the block leaves the choice and its other cards stay chosen. The cards' words don't select as text (a
  Shift or Ctrl click chooses cards); their text boxes do.
- **Undo** (round 5; `undo.ts`): **Ctrl+Z**, **Ctrl+Y** or **Ctrl+Shift+Z**, and **↶ ↷** in the toolbar. Every edit
  is a step (a slot, an add, a delete, a drag, a template), with the cards chosen then; a typing in one field while it
  keeps the caret, or one drag of a number (one press of the pointer), is one step. In a text box or number field with
  the caret, Ctrl+Z is the field's own (the browser's); once it's left, Ctrl+Z undoes its typing whole. A script keeps
  its history while it's open (and when you come back to it), until its text changes elsewhere (the Text view, Revert,
  an Apply that tidies it).
- **The sidebar** (`CardSide.tsx`) on the right, resizable by its edge (remembered) and folding to a thin strip
  (**›**, and **‹** back). With a card chosen, its **preview**: a text as the game's window shows it in its style
  (talk, event, info, shout), with the text to edit (the Text Editor's editor); its NPCs, each with its sprite, number
  and model ("this NPC" for the one whose script it is); its flags and variables, each with its name and its uses in
  this script (counted from the cards, unsaved) and everywhere else (file, script and line, a script a link that opens
  it); a Move's steps as a list, with every movement to add (a step chosen shows its Move's map and list, its part of
  the walk and its row marked); the command reference's description and arguments (or
  what a block does); **Save as template…**. Several cards chosen: their list and Save as template. With nothing
  chosen, the **bank**: **Commands** (searched, grouped as the command search, the most used first; with **Short
  labels** by their names in the script language, `say`, `set_flag`, `apply_movement`), **Movements**
  (grouped as the step picker; a click adds a Move of this NPC, a drag puts the step into a Move's steps) and
  **Templates**; a new interaction takes this NPC and its species (as a template's `$species`); a click adds to the
  script's end before its closing cards (Unlock, End, Wait a moment, Return), a
  drag drops at a place; the card flashes where it lands. In the Script Editor's page, the script's zones, trainer and
  what runs it are under **This script** at the bank's top.
- **Templates** (`templates.ts`) are in `res/paperwhite2/scripts/templates.json` (with its schema), saved with the
  scripts: a name, a description and the script language's statements with placeholders filled where it's dropped:
  `$npc` the NPC whose script it is, `$species` its species (from its model, `OBJ_CODE_POKEMON_<SPECIES>`, else the
  script's interaction or cry), `$new_flag` (`$new_flag2`...) the next free flags, `$new_var` (`$new_var2`...) the
  next free saved variables, `$text` a text to pick; one that can't be filled stays an empty red slot. **Save as
  template** asks a name and which values fill in (this NPC, its species, the texts, each saved flag and variable as a
  new one). A template dropped after the script's Lock leaves its own Lock out, and before its closing cards its own.
  Starters: Talking NPC, Item gift once (its flag set only once the item was given: a full bag ends the script), Pokémon
  NPC, Notices the player (!).
- **Uses:** a flag's or saved variable's slot has a tag, **only here** (no other script, zone event or the hack's code
  uses it) or **N uses**; the server's index (`server/refs.ts`, `GET /api/refs/summary`, `GET /api/refs`) reads every
  `res/field/scripts/*.s`, the zones' events (an NPC's flag, a trigger's variable) and the `EVENT_FLAG_`/`EVENT_WORK_`
  names in `src/paperwhite2` and `include/paperwhite2` at start (about 0.3 s), then rereads only the files whose time
  changed; the script on screen is counted from its cards. The **Flags & vars** reference stays the thorough answer
  (the game's C code, trainers, ranges). **+ New flag** / **+ New variable** at the top of the named ones' search (and
  `$new_flag` in templates) takes the first free one in the ranges kept for the hack (`refs.ts`: flags 0x939-0x95f,
  then 0x41c-0x44b, 0xbdf-0xbf7, 0xa01-0xa4f, 0xa80-0xa9f, all saved and never cleared, unused by the original game;
  variables 0x405b-0x406f, 0x4156-0x415f, 0x4197-0x419e, 0x41a0-0x41ae), skipping any used, noted or in the cards.
- **NPC slots** show the NPC's sprite beside its number (the player's, 255, the hero's) (the map's NPCs from the zone the window was opened from, or
  the zones that use the file; the sprite opens them to pick); a new card that takes an NPC (a Move, a message in an
  NPC's bubble, an Interact action) starts with the NPC whose script it is: the one the Overworld Editor showed the
  script of, else the map's NPC that runs it.
- **Text view:** the language's words are highlighted as known: the blocks' (`interaction`, `entry`, `on` and its
  sections, `leave`, `wild`, `four_fifths_lead`), the interaction's standard calls (`pet()`, `feed()`, `battle()`,
  `run_off()`, `talk()`) and its options; only a call of nothing the language knows is red.

Other editors reuse it: `<ScriptEditor file={...} script={...} embedded />` is one file (and script) without the file
list, `<ScriptWindow file={...} script={...} onClose={...} />` the script window (below), and
`<CodeEditor value={...} onChange={...} commands={...} />` the highlighted text box alone.

## The Overworld Editor

A zone's events on its 3D map (`src/modules/overworld/`, `res/field/events/<zone>.json`; the design is
`docs/paperwhite2/design/overworld-editor.md`). The map is the zone's chunks from its matrix (each chunk's
`model.glb`, which **Models** hides) with its collision tiles drawn at their heights (by type, by flag or hidden),
layer 1 or 2 where a chunk has two. Modules: NPCs (their sprites facing their direction, facing arrows, leashes and a
trainer's line of sight), Proxies (background events), Triggers, Warps and Level scripts.

- **Mouse:** the left button selects, drags an entity to another tile (its height follows the tile) and paints; the
  middle button orbits, the right pans and the wheel zooms toward the cursor. Shift+click a tile adds one of the
  shown kind.
- **Heights and layers:** every height is in tiles (an NPC's y stores 65536 a tile, the others 16). The game stands an
  entity on the layer whose tile is nearest its height, and so does the map; on the other layer it is drawn faded.
- **The side panel:** the entity's fields, with groups (grid, area) open in place; the model with its sprite and
  **Browse…**, a grid of every model's sprite filtered by name and by bank (the code's high digit: 0 people and
  objects, 1 walking Pokémon, 2 3D models, 3 followers); **Show script** beside the script; the others on its tile;
  **←** back to the list. Remove leaves the other NPCs' IDs as they are.
- **Ambients' Reaction section:** what an ambient does when the player comes near (flies, runs or hides, its radius,
  heading, spread, speed, sprite, emote, cry and return). **Chain** (`react.chain`): it also flies or runs off when another
  ambient within its range does, 2 to 8 frames later, so a flock lifts off in a ripple.
- **Rectangles** (triggers, warps, camera rects): the chosen one has handles; drag it to move it, its edges and
  corners to resize it, or **Draw** and drag on the map. Each is one undo step.
- **Chunk sizes** follow the zone's map type (`MAP_CONFIGS` in `src/ov036/fieldmap.c`): 512 units and 32 tiles for most,
  1024 and 64 for the Pokémon League, 2048 for Skyarrow Bridge.
- **Overhead** looks straight down without perspective, north up; the camera only pans (right or middle button) and
  zooms. The tiles are drawn a few units nearer the camera along its lines of sight (the same on screen), over what
  lies just above the ground (autumn's fallen leaves) but behind walls and trees.
- **Rails** (Castelia City's streets, Skyarrow Bridge and the other zones without a grid; `rails.ts`): the zone's rails
  (`ZONE_RAIL_ASSIGNMENTS` → `res/field/rails/maps.json` → `res/field/rails/<rails>/`) drawn over the map as their
  tiles, straight or curved as the game places them, colored by their attributes; the NPCs, warps, triggers and
  proxies stand on them by line, front and side. Drag them along the rails, Shift+click a rail tile to add one,
  paint rail tiles' types (in `attributes/line_NN.csv`). **Rails** shows one height at a time (Castelia's rails are
  at several), and **Show** grid tiles, rail tiles or both in a zone with both. The panel notes an entity past its
  rail's edge. ▶ Movement moves the NPCs on rails too (RAIL_WALK_RANDOM, RAIL_TURN_RANDOM_*, RAIL_PATROL, as
  `field_actor_rail.c` does).
- **The Rails tab** (rail zones only) edits the rail file itself (`rails.json`, through its schema's form): points
  are balls, lines tubes along their middles. Drag a point to move it at its height (its lines follow); Shift+click
  adds a point; **New line from here**, then a click on another point (on the map, or in the list after ←), adds a
  line between them with its direction, a free slot at each end, a straight curve, the length it measures and new
  attributes (`attributes/line_NN.csv`). A line's panel sets its curve (straight, a flat arc or a 3D arc, and the
  arc's center in tiles) and fits its length to its shape, resizing its attributes. Only the last point or line can
  be removed, since the events and the attribute files name them by number. The rail cameras are edited by number for
  now.
- Painting keeps the flags it doesn't set (a tile's 0x80, which every rail tile has and no code names yet).
- **The Cameras tab** edits the zone's camera areas (`res/field/cameras/`, `cameras.ts`), the parts of the map where
  the camera changes as the player walks in: a rect of tiles whose camera blends across it (the arrow) or a rail map's
  ring. The panel shows angles in degrees, distances in units and the field of view as the whole vertical angle;
  **Preview the game's camera** puts the view where the game's camera would be (in the DS's 4:3 frame, without the
  editor's marks), with a slider from the area's first row to its last; the list can preview the zone's own default
  camera at a clicked tile. Every camera value's label drags to change it (Figma-style; Shift finer, Alt coarser),
  one undo step a drag, while the preview follows. A rect shows its first row green and its last orange; **Blends**
  turns it front to back or left to right (the game's width of 1), **Swap first and last** reverses it. The yaw turns the short way round between its two values (0° to 300° turns
  60° back), as Paper White 2's game does. Shift+click adds a rect, making the zone's file if it has none (the hack's build reads a
  file's "zones", so any zone can have camera areas). The preview draws only the zone's own chunks, so what the game
  shows of the zones around it is missing.
- **NPC spawns** (`res/paperwhite2/overworld/<zone>.json`, `spawns.ts`): an NPC's panel adds a **condition** (the
  season, time and weather chips, a chance a day, and every field of the conditions' format) and **instances**,
  copies of it that the game picks one of at zone entry (by weight, among those whose conditions hold), which makes it
  their host (drawn faded). Instances show with a purple box, move like NPCs and open in the panel with their own
  condition and weight. **▶ Conditions** previews what the game would show for the Season choice, a time, a weather
  and set flags; Reload rolls another day.
- **Buildings:** the chunks' props, as CTRMap edits them: each a model of the area's prop bundle
  (`res/field/props/`) placed in its chunk's GLB (`bw2_prop_<n>_id_<prop ID>` nodes, which the build packs). Click
  to choose (it turns half seen through), drag to move by whole tiles, Shift+click to add the last model chosen; a
  green outline marks the tiles under each model; the panel sets the model, the
  place in tiles and the turn. A prop has no collision: paint the tiles under it. Saving rewrites the chunk's
  `model.glb` (the server's `PUT /api/glb-props`).
- **▶ Movement** plays the NPCs' move codes as the game runs them (`movement.ts`: random walks and turns, back and
  forth, loops and routes, spins; 30 frames a second, 8 a step; blocked by the leash, the tiles, a height step of 20
  units and the other NPCs, not the player), from their tiles, which stay marked.
- **Scripts:** **Show script** opens the script in the **script window** over the map (`ScriptWindow.tsx`): the
  file's scripts in a narrow list, the script as cards (**Blocks**) or as the language's text (**Text**), Short labels
  or Sentences, the slots-to-fill pill, **Revert** and **Save** (Ctrl+S) in its header. **–** minimizes it to a bar at
  the bottom, to see the map, and **Restore** brings it back as it was; **×** or Esc closes it; **Script Editor** opens
  the script in the Script Editor's page. A zone's own scripts or a global one (GLOBAL_SCRIPT_TABLE in
  `src/ov012/script_sys.c` gives the ranges).
- **Seasons:** a zone whose area has seasons gets a **Season** choice, which shows the chunks the season puts in place
  (`res/field/map_replacements/`, as the game patches the matrix) with the season area's textures. Painting edits
  the chunks shown, so a season's own chunk has its own permissions.
- **Zone header** (the first section of the side panel when nothing is chosen, collapsible and remembered;
  `ZoneHeaderPanel.tsx`, `zoneHeader.ts`): every field of the zone's header (`res/field/zones/<zone>.json`) in headed
  groups, with a label column and the schema's description as each hint. Map and files (area, map matrix, scripts, init
  scripts, text bank, NPC cache), Place (parent zone, place, name shown, name icon), Sound (music, one song or by
  season; bike and Surf music), Weather and look (default weather by name, projection, camera, entry effect), Battle
  (battle background, encounter table, save slot, Easy Mode level), Movement and travel (map type, cycling, Escape Rope,
  Fly from here, Fly landing, Entralink warp, camera bound). Controls come from the schema (constants as searchable
  pickers, ranges, optional fields with Set it and ×), and a property the schema gains that no group names appears under
  Other. It edits through the document store (undo, Save with the build's check; the default camera and NPC cache the
  map uses follow). The weather and the encounter table link to the Weather and Encounter Editors, and **Open
  <zone>.json in Data files** is the fallback.
- **Follower camera fix** (right after Weather and look, where the camera setup is chosen; `FollowerCameraFix.tsx`,
  `cameraFixes.ts`): the follower shadow's fix for the zone's camera setup in `res/paperwhite2/follower_camera_fixes.json`
  (`docs/paperwhite2/following-pokemon.md`, "Where each camera setup stands"), or **none** with **Add a fix**. Every
  field of the fixes' schema (where, Z-buffer it, near plane, scale the offset, offset factor, pull in W, pull built in,
  low oval, note) with its hint, and **Remove the fix** to give the setup its vanilla camera back. A fix is the
  setup's, not the zone's: the section says how many zones use the setup and lists them. The packer's own rules
  (`following_camera_fixes.py`: a pull only on a setup that stays W-buffered, the offset factor only with scale the
  offset, the near plane before the far one) show under the fields as they break. It saves with the zone (Ctrl+S).
- **Warps:** a warp's panel links to the zone it leads to, with the warp it arrives at chosen. Each zone keeps its
  unsaved changes and its undo while another is shown; Save writes them all.
- **Paint** (the map gets a light blue border) sets tiles' type (walkable, blocked, water, grass and the rest) or a
  flat height in tiles (the wheel over the box steps it by half a tile), in the chunk's `terrain_<layer>.csv`, colored
  as the stroke passes. A height is the nearest the game's height table has (half tiles from -10 to 10 tiles, but -8).
- The header's load bar is the events' packed size against the game's 2,436-byte buffer (green, yellow from 80%, red
  past it, with a warning; the build refuses such a zone). Save (Ctrl+S) writes the events and
  the painted terrain; Ctrl+Z and Ctrl+Y undo and redo moves, adds, removals, field edits and paint strokes (one step
  a stroke) in order. The server gives the models and their textures at `/res/...`.
- A save made on a map keeps its NPCs as they were, so after a build leave the map and come back to see the changes.

## The Map Editor

A zone's map chunks in 3D, in a season (`docs/paperwhite2/design/map-editor.md`). Click a cell of the matrix, or the
map, to choose a chunk; the middle button orbits, the right pans and the wheel zooms.

- **Overworld map** (under the zone filter) opens the overworld's grid over the map: each area's cells in its own
  color, the current zone's outlined, filler cells (the trees and sea around the areas) grey. Click an area's cell to
  open its zone at that chunk, or a filler or empty cell to start a new route there (New map, as a route, with that
  cell picked).
- **New map…** (the header) takes one of the game's unused zones (about 60 empty leftovers: no events, no warp leads
  there, the code doesn't name them, not on the town map) and makes it a map, from the chunk chosen on the map as a
  template (`tools/paperwhite2/new_map.py`). The zone, its scripts and text bank are renamed after the map, and its
  chunks are new map models after the game's, each a copy of the template (props too, if asked), packed whole. Either:
  - **a map of its own**, which warps lead into: a matrix of width by height chunks, the area and parent chosen (or
    the template's zone's area, and itself);
  - **a route on the overworld**, beside the others and walked onto without a loading screen: pick the overworld's
    cells (empty, or filler with no zone) on the grid; the zone is written into them, the chunks go in both overworld
    matrices, and the empty cells around get a filler (trees or sea), as the game rings its areas. Use the neighbours'
    area: the field keeps the area it warped in with as the player walks across. The neighbour's edge chunk may need a
    path cut through it.

  Then give the map warps (Overworld Editor), and its look in the Faces, Collision and Paint tabs.
- **Chunks:** the zone's cells of its matrix, and the chosen chunk's inspector: its model and texture set, whether it
  packs as edits of the original model or as a whole model (`"written"` in its `data.json`), its triangles, vertices
  and materials against the busiest vanilla chunk's, its season variants (the chunks a season replacement swaps in,
  each a model of its own), and its textures against each season's set: a texture a season's set lacks draws wrong in
  that season.
- **Faces:** click a face to select it, Shift+click to add one, Ctrl+click to take one away. **Select connected** adds
  the faces sharing corners with the selection; **Select the stack** adds what stands with it, seen from above (a
  tree's trunk, its crossed cards and its layers of leaves, without the ground under it); **Select same material**
  takes every face of the selection's draw calls. **Delete** removes them; **Retexture** draws them with another
  texture of the area's set (those missing from another season's set are marked). Edits are written to the chunk's
  `model.glb` at once, with Ctrl+Z and Ctrl+Y. A retexture gives the chunk a new material and draw call, so its
  `data.json` gains `"written": true` (and the area's texture set where it had none), which packs the whole model with
  `tools/data/nitro_model_writer.py`. **Move** moves the selection a tile at a time (the arrows, or Alt+arrow keys) or a
  unit up and down (Alt+Page Up and Down; with Shift, half a tile), keeping it selected. **Copy the faces** copies the selection, to paste in any chunk of any zone with
  **Paste where I click**: the faces' north-west corner goes on the tile clicked, as high above its ground as they stood
  above their own (a tree's shadow stays just over the grass, as vanilla's do), and
  the chunk is then packed as a whole model. Where the pasted faces use textures that the area's season sets lack,
  **Import the textures** adds them to every season's set (`imports.json`), copied from the faces' own set. Clearing a tree: click its leaves, Select the stack, Delete, then paint its tiles
  walkable in the Collision tab.
- **Collision:** the chunks' collision tiles of a layer drawn over the map, colored by type (blocked red, water blue,
  encounters green, the chosen class yellow). Click or drag to paint with the brush: a tile type (a class of the
  game's `TILE_CLASS_` enum, read from `include/field/field_map.h`, and its flags), a flat height, or a whole tile
  copied with Alt+click (Alt+click also gives the brush the tile's type and height). Two-layer chunks (Virbank Complex,
  bridges) choose their layer. Where a season replacement swaps a chunk (Route 20 in autumn), **Paint the season
  variants too** paints the same tile of the variants where it was the same. Ctrl+Z undoes a stroke; **Save** writes the
  collision files (and layouts), **Revert** drops what isn't saved.
- **Paint:** the chosen chunk as a painted map (`res/paperwhite2/map_projects/<model>.json`): **Start painting** from
  the chunk as it is (every tile kept, to paint only what changes: a pond in a field) or with every tile a terrain of
  a style (`res/paperwhite2/map_styles/`, Route 20's to start; a new map), at the chunk's collision heights or one
  height. A copy of the chunk is kept beside the painting (`<model>.base/`): kept tiles draw from it (its faces with
  the painted rectangles cut out, its collision), and **Stop painting and put the chunk back** restores it. The
  **Keep the chunk** brush is the eraser. Ctrl+Z undoes a generate too. Then paint each tile's terrain (grass, path, tall grass, water, blocked grass) and height (or raise
  and lower them half a tile) with a pencil or a rectangle; place objects of the library on a tile, and select and
  drag them to others (Delete removes one). **Generate the chunk** writes its model and collision
  (`tools/paperwhite2/map_maker.py`): the ground merged into large rectangles textured from above, so textures run on
  across tiles, walls (cliffs, riverbanks) where heights differ, tall grass's blades, the objects on their ground, and
  each tile's collision from its terrain and height (objects' footprints over it). The painting stays, to change and
  generate again. **Map shows** switches between the painting and the generated model.
- **Objects:** the library of whole objects (`res/paperwhite2/map_objects/<object>/`). In the Faces tab, **Save the
  faces as an object…** keeps a selection (Select the stack takes a whole tree) with its footprint, the collision
  under it, its textures and how high it stands over the ground. Here, **Place it where I click** puts one on an
  existing chunk (its faces join the model, its collision is painted, textures the area lacks can be imported); on
  painted maps it's placed in the Paint tab, where it stays an object to drag.
- **Wireframe** (the toolbar) draws the models' triangles' edges, to see what a click picks.

## The Pokémon Editor

Every species (`src/modules/pokemon/`, `res/pokemon/<species>/data.json`), by number with their icons, and under each
its alternate forms, every one its `forms.count` gives, by its Pokédex name (`pokedex.forms`), whether or not it has a
record (`form_<n>.json`); the hack's are tagged "added". A species' page has its front sprite (normal or shiny), its name and types, its base stats as bars
with their total and its EV yields, its abilities, held items, breeding and the rest of its record, its evolutions
(each method's parameter as an item, a move, a species or a number, as the method takes; for a species with forms, an
**Only form** picker, Any or one of its forms by name, so that any method can be one form's, an Alolan Vulpix's Ice
Rock beside a plain one's Fire Stone: the entry's `"form"`, docs/paperwhite2/design/form-evolutions.md) with the
family's tree (a one-form evolution says "(Alolan only)"), whose members open with a click, its learnset (by level, sorted; TMs and HMs; tutors; egg moves) and its Pokédex data. Save
(Ctrl+S) checks each file with the build's validator. `<SpeciesIcon species={...} />` is a species' party icon in the
colors poke_icon.c gives it, for any editor.

Forms (`FormPage.tsx`, docs/paperwhite2/design/forms-and-species.md section 11.6):
- A species' **Forms** card lists its forms and the sprite groups they take, and **Add form** makes a new one from the
  species or one of its forms: a name, and "Own stats, types, abilities and moves" (a record of its own; always, where
  the species' forms have records). A dry run says what it will write first. Its Wonder Trade row puts the species in
  or out of the random pool (`excluded_species`).
- A **form's page** has its sprite and icon, a Form section (Data: its own record on or off; Evolution: Can't evolve,
  `forms.no_evolution`, and under it the species' evolutions this form takes, read only, with what each makes of it,
  "Ninetales: Alolan", or "(no Alolan form yet: it becomes the normal form)", a link to edit them on the species' page,
  and a clear "It can't evolve" where none is for it, which Eviolite follows too; Wonder Trade: in the random pool or
  not, `excluded_forms`; **Remove form** for the hack's last form), its Pokédex entry, its Battle sprite (below), its
  Art (whether its battle sprite is a copy of its species' or its own; the icon and the 96x96 stills imported as PNGs,
  checked and previewed, the icon's palette bank picked from its colours) and, with a record, the same data sections
  as a species but evolutions (a form's record has none: the game reads its species').
- **Battle sprite** (`BattleSpriteArt.tsx`, on every species' page and every form with art of its own;
  docs/paperwhite2/design/battle-sprites.md section 14): the sprite as the battle draws it, its "stay" animation played
  from the sheets on its rig, front and back, female. The switch under it picks the colours: **Normal**, **Shiny**
  (`shiny.pal`) and, for a group with alternate shinies, **Shiny 2** to **Shiny 4** (`shiny_<k>.pal`), only those it
  has. An import's preview shows its shiny in the one chosen there. **Edit rig…** opens the Rig Editor on it (below).
  **Export art (.zip)** gives the sheets, stills,
  palettes, a shiny-coloured copy of each picture, a guide per sheet (each piece's rectangle numbered, with the parts it
  belongs to) and a README of the rules, and also the party/box icon (`icon.png` as it is, a 2x preview and
  `icon_palette.pal`, its bank of the shared icon palettes) and the follower's walking sprite sheets
  (`follower/<code>.png` and `.pal`, each sheet its follower rows show, with a 3x preview; they import back too, below).
  **Import art…** takes any of them back (PNGs, .pal files or the zip; the icon
  checked as the form icon import checks it, an original Pokémon's in the bank the game gives it): the
  errors, warnings (pixels outside the pieces, colours changed in one palette only) and the files it changes, and a
  preview of the new art animated on the rig, normal and shiny, with the stills, the sheets (changed pixels outside the
  pieces in red) and the palettes; **Apply** writes the res/ files. **Make stills from the sheets** draws the 96x96
  stills from the first frame. Each side's rig is
  `front_rig.json` / `back_rig.json` beside its sheet (battle-sprites.md section 17), which the build turns into the
  game's five files; it also shows under Data files as "A battle sprite's rig" (1,506 files, the
  compact JSON layout, written back byte for byte).
  `tools/paperwhite2/battle_sprite.py` (`export`, `check`, `import`) does the work, through `GET /api/battle-sprite/export`
  and `POST /api/battle-sprite/check` (with `write` to import); it writes res/ itself, so the card refuses while the
  group's files have unsaved edits.
- **Shiny variants** card (`ShinyVariantsCard.tsx`, on every species' page and every form with a battle group of its
  own, palette-only Arceus forms too; docs/paperwhite2/design/shiny-palettes.md): the group's `shiny.pal` and its
  alternate shinies (`shiny_2.pal` to `shiny_4.pal`), `normal.pal` first for comparison, each a row with its battle
  sprite, icon (in the game tone when `icon_tone.json` is enabled) and walking sprite in its colours, its weight
  (1–255) and its share of the shinies (of the PID byte's 256 values, as `shared/shinyVariants.ts` mirrors
  `tools/paperwhite2/shiny_variants.py`'s pick). **+ Add alternate** (three at most) starts as a copy of `shiny.pal`;
  **Edit colours** opens the Palettes page's swatches and colour editor in the row (a click on the battle sprite picks
  an index); **Palettes page…** opens the saved file there; **Remove** renumbers the later alternates and their
  weights, and removing the last removes `shiny_variants.json`. Weights that leave a variant none of the 256 values
  are refused. **Save variants** (the card's own, not the editor's) writes the changed palettes as the dump does and
  `shiny_variants.json` as the data tools do, and removes what went (`DELETE /api/file` allows only `shiny_<k>.pal` and
  `shiny_variants.json`); unsaved edits stay while another Pokémon is shown. Changing the weights or the count
  reshuffles which variant existing shinies show, as the card says.
- **Follower** card (`FollowerSprites.tsx`, on every species' page and every form's; inside an added species' Follower
  card): the follower rows of that species or form (normal, female, shiny, female shiny, each a field actor in
  `res/field/actors/followers/`), the walking sprite each shows (its `"sprite"`, an `OBJ_CODE_POKEMON_` walking sprite
  or a follower's own sheet) drawn facing down, left and right with its frame count, a picker of every such sheet
  (picking one also sets the row's animation profile to the sheet's: 8 frames asymmetric, 6 mirrored), and **Open in
  the Follower Editor** on that form's rows (`#tool/followers?species=…&form=N`). A row with a sheet of its own shows
  it, without a picker. The rows save with the page's Save.
  **Import a walking sprite…** (`WalkingSpriteImport.tsx`; design doc section 14.7): a PNG (and a JASC `.pal`) of one
  row of square frames (32×32 with 6 or 8, or 64×64 with 6), checked in its own 16 colours (index 0 transparent; the
  .pal wins; an indexed PNG's changed colours recolour that index; a new colour takes a free one) and previewed walking
  down, up, left and right beside what the first row shows now. **For** is either *Replace* one of the sheets the rows
  show (its size and frame count stay; refused when another species' followers show it too) or *A new walking sprite*
  for the checked rows, for a species whose rows show another's sheet (Flapple and Appletun with Budew's): it adds
  `OBJ_CODE_POKEMON_<SPECIES>` to `generated/obj_codes.txt` after the other walking Pokémon's, writes
  `res/field/actors/pokemon/<species>/{data.json,sprite.png,sprite.pal}` and points the rows at it (their `"sprite"`,
  record fields and animation profile follow the sheet: 6 frames mirrored, 8 asymmetric). Apply writes res/ itself
  (`POST /api/walking-sprite/check`, with `write`), so unsaved edits to those files are refused. The Battle sprite
  card's zip import takes the `follower/` sheets back as the *Replace* form and shows them under Walking.
- **Don't mirror (asymmetric)** under a species' or form's title: the personal data's `asymmetric` flag
  (`PERSONAL_NO_FLIP`), which keeps the Pokédex's pages and list, the trade and the musical from flipping the sprite.
  On a form with a record it is the record's; a form without one shows its species' ("· Pichu's"), and changing it
  gives the form a record first (`/api/pokemon-forms/record`, a copy of the species' data, after a confirm that says
  so and lists the files), then sets and saves the flag.
- Adding, removing and records run `tools/paperwhite2/pokemon_form.py` on the server (`/api/pokemon-forms`, `/add`,
  `/remove`, `/record`, `/art`), which writes `res/` itself (art and follower folders, `obj_codes.txt`, other species'
  offsets): the editor refuses while those files have unsaved edits, and reads the changed files again after.

New species (`AddedSpecies.tsx`, docs/paperwhite2/design/new-species.md sections 4 and 16):
- The list shows the species Paper White 2 added after Genesect in the National Pokédex's order (by display number,
  then those without one, then those out of the Pokédex), tagged "added", and "hidden" when retired; their number
  column is the display number, "???" or "—". The filter takes "added".
- **+ Add Pokémon** on the list's header opens a dialog: the name (up to 10 characters, starting with a letter; its
  constant and folder follow), the template ("Copy of": any species, or Blank, a "?" sprite with plain stats and
  Bulbasaur's cry), "In the Pokédex" (off: `"pokedex": false`, the roguelike's creatures), the display number (blank
  "???"; 999, a number in use or an original's refused), "In the Wonder Trade" (on by default) and "Follower: a copy
  of X's" (on by default: the template's followers copied with their codes; off for Blank, and the dry run says when
  the template has none). Its dry run says what it will write before Add.
- An added species' page has an **Added species** card (its ID and constant, its status, the display number with Set,
  the art formats' species; **Retire** hides it from the Pokédex, the Wonder Trade and the encounter pickers, keeping
  its ID so saved Pokémon stay valid, and **Bring back** undoes it; a retired one's **Reuse ID…** opens the dialog
  to make that ID a new species, warning that saved Pokémon of it become the new one; **Remove** only for the last
  added species, undoing everything Add did, its followers included), **Icon and stills** (PNG imports, as a
  form's), a **Follower** card (its followers; **Copy from** another species' with **Copy**, **Remove**, **Open in
  the Follower Editor** on its page, and each row's walking sprite with its picker, as above), and its Wonder Trade row says "Never" when it is retired or out of the Pokédex.
  Without a follower, the next party member follows while it leads.
- Every species' page has a **Cry** card: the cry played in the page, "Cry: a copy of X's" while an added species'
  cry.wav is its template's, a WAV import (mono or stereo, 8 to 32 bits; mixed down and resampled to 13,379 Hz where
  needed, refused past the game's 0x5c30-byte buffer, about 1.76 s) played as the game will play it before Apply,
  and the volume (`cry_volume`).
- These run `tools/paperwhite2/pokemon_species.py` on the server (`GET /api/pokemon-species`, `POST
  /api/pokemon-species/add`, `/reuse`, `/remove`, `/retire`, `/follower`, `/number`, `/cry`), which writes `res/` and
  `generated/species.txt` itself; after a change of the species list the server rereads the constants at once.
  `/api/asset` also serves `.wav` for the cry player.

## The Rig Editor

**The new editor (2026-11-14, docs/paperwhite2/design/rig-editor-v2.md, "Built: step 2" to "Built: steps 5–6")** is what **Edit rig…** and the
sidebar open (`src/modules/rig/SetupEditor.tsx`, its edits in `setup.ts`). It edits a side's source,
`<side>_rig_v2.json` (`v2.ts`), and bakes it on every change into `<side>_rig.json`, the build's input. A side without a
source opens as its flat rig converted (`convertToV2`, byte for byte), in memory: the first edit makes the file, so an
untouched side writes nothing; Undo of that edit takes the file away again. Save runs the rig-check route on the bake
and writes both files; Ctrl+Z and Ctrl+Y are one history over both (`history.ts`). A side with a first-editor armature
(`_rig_source.json`) shows a notice: **Import into the new editor…** (`importArmature.ts`: its parents and key poses with
their curves where they bake the same, the game's held keys where they don't, a report of which; the side bakes to the
same flat rig, and the armature is deleted through the server), **Start fresh…**, or **Advanced (old editor)**. The
header switches its three modes, **Rig setup**, **Sequences** and **Timeline** (remembered per
viewer):

- **Pieces** (the sheet card): drag on the sheet to cut a piece (Shift: the chosen piece's second rectangle); drag a
  rectangle to move it, its edges or corners to resize it, snapped to tiles (Alt: pixels) and to sizes the DS's OBJs can
  be cut into. The pieces' list: thumbnail, name, sizes, the bones that show it, **+ Bone** (a bone showing it, the
  picture standing on the feet) and delete.
- **The preview** draws the default pose as MCSS does, with the bones from head (round end) to tail (small end),
  Blender's octahedral shape, an offset child's dashed link to its parent. Tools: **Bones** (B: drag a head to move the
  pivot with the pictures staying, a tail to point the bone with the connected children's heads following, a bone's
  body to move it with its pictures, a picture to place it on its bone; drag on empty space to draw a new bone, Ctrl a
  child of the chosen one), **Move** (G), **Rotate** (R), **Scale** (S, with X and Y handles and a ring) on the chosen
  bones' default pose. Click chooses, Shift or Ctrl adds; Delete deletes the chosen bones.
- **The side panel** (as the Ambients panel): **Bones**, the tree (drag a bone onto another to parent it keeping its
  place, onto Root to free it; a chip toggles connected and offset); **Bone** (name, the piece it shows, parent, link,
  head and tail); **Default pose** (move, turn, scale, Reset pose; the setup is the default pose, with no separate
  step); **Layers** front to back (drag to reorder; Hide and Draw); **Piece** (name, rectangles, its place on its bone);
  **Sequences** (a summary; Sequences mode keys them); **Checks**.
- The header: **Rig setup**, **Sequences** and **Timeline**, **Front** and **Back**, the size against ~40 KB, Revert, Save;
  **Copy front to back…** (on the back), **Start fresh…** (one piece round the sheet's first art and one bone), **Advanced
  (old editor)** (the first editor, `&editor=old`, which warns on a side that has a source), **? How rigs work**.

**Sequences mode (step 3)**: the sequences (Idle, Hop, ...) of the same bones, each a loop that starts and ends at the
default pose (`sequences.ts` for the edits, `SequenceTimeline.tsx`, `SequenceGraph.tsx`, `SequencePanel.tsx`):

- **The preview** plays the open sequence looping at the game's 60 frames a second: the side's bake with one strip
  playing it (`sequenceRig`), so it is what the battle shows. Play and pause (Space), step by 6 (the arrows; by 1 with
  the snap off), to the start (Home), scrub; onion skin (the frames 6 before and after), Bones, Feet, Shiny, 2–6×.
  **Move** (G), **Rotate** (R) and **Scale** (S, its X and Y handles) key the chosen parts at the playhead; a press pauses
  the preview first, so nothing is keyed while it plays. The key goes to the start of the playhead's 6-frame step.
- **The dock** (bottom left of the side panel, its top edge dragged for height): **Timeline**, **Graph** or **Both**,
  **Snap 6** (the playhead, keys and the length go by 6; Alt bypasses it while dragging), the timeline's zoom.
  - **Timeline**: the ruler (press or drag: the playhead; the end's grip: the length), the **Root** row (the whole sprite)
    and a row per part (children under parents) with its keys. The hollow keys are the default pose: at 0 where nothing is keyed, and
    the **end key** at the length, drawn past the last baked frame in the shaded stretch (it is the next loop's frame 0).
    Click a key to choose it (Shift or Ctrl adds or removes), drag
    empty space to box-select, drag chosen keys to move them in time (a hollow key dragged becomes a real key there: the
    end key dragged back makes a part settle early), double-click to go to it; Delete deletes the chosen keys in one
    undo step, Ctrl+C and Ctrl+V copy them to the playhead; K keys the chosen parts, Shift+K every part.
  - **Graph**: the chosen parts' channels (move x and y, turn, scale x and y; each in its own range with Normalize) from
    0 to the end key, with the 6-frame steps the game holds faint underneath; keys chosen as on the timeline (and box
    select), dragged in time (the chosen together) and value (Shift keeps to one way), a Bézier key's handles; the curve
    buttons set how the chosen keys go on to the next, every channel or the one clicked: Constant, Linear, Ease in, Ease
    out, Ease in-out, Bézier, and the presets **Snap**, **Back**, **Bounce**, **Elastic**. A click on empty space moves the
    playhead.
- **The side panel**: **Sequences** (open one; + Sequence holding the default pose, Duplicate, Delete, drag to reorder;
  the timeline's blocks follow), **Sequence** (name, length, **Reset sequence…**: no keys, everything else as it was, one
  undo step), **Part** (the chosen part at the playhead: Key, Key all parts, Delete key; its picture (thumbnails, Hidden),
  move, turn and scale, from its key there or its curves, changing one keys it; its curve to the next), **Checks**.
- A key holds only what it changes (an absent channel is the default pose's), so edits of the rig setup still carry
  into every sequence. A sequence on no clip of the timeline shows **not played** in the list, with **+ Add** (it goes
  at the end of the timeline).

**Timeline mode (step 4)**: the loop the battle plays (the game's sequence 0, "stay") as a strip of clips, like a video
editor's, and the battle's pause (`timeline.ts` for the edits, `StripTimeline.tsx`, `StripPreview.tsx`, `StripPanel.tsx`).
A third mode rather than a dock tab, because its preview plays something different (the whole strip with the battle's
pauses, not one sequence) and its side panel edits the sprite as a whole (what plays, what keeps moving).

- **The strip** (the dock): a clip is one sequence played several times in a row (Idle ×4), as wide as it plays, in the
  sequence's colour, its instances divided; a clip always plays its whole sequence (the game's blocks restart it), and
  editing the sequence changes every clip of it. Drag a sequence from the side panel onto the strip to add it there
  (beside a clip of the same sequence it joins it), drag a clip to move it, click to choose it (Delete deletes it,
  Escape lets go), double-click to open its sequence in Sequences mode. The ruler and the playhead run over the whole
  strip (press or drag: by 6), ↻ marks the loop's end; zoom 1–6. The header gives the strip's bytes.
- **The preview** plays the whole strip from the bake itself (its sequence 0 is the strip), looping at 60 frames a second,
  the playing clip lit on the strip and named under the preview (Idle 3 of 4, frame 24). Play and pause (Space), step by
  6 (the arrows), Home, scrub; Feet, Shiny, 2–6×; click a part to choose it. **Preview a battle pause** plays one pause
  now, as the battle starts it at a loop's end (`Clock.pauseNow`: the sprite at the loop's start, stopped, only the
  Keeps moving parts going on, outlined green, for 48, 56 or 64 frames; press again to end it); **Random pauses, as in
  battle** rolls one at each loop's end as `BtlvMcss_OnAnimationEnd` does (1 in 3, then 2, then surely).
- **The side panel**: **Sequences** (drag onto the strip, or **+ Add** at its end; how often each plays, **not played**;
  double-click to open), **Timeline** (clips, blocks and the loop's length; the chosen clip's sequence, **Repeats** ×N
  with −1 and +1, length, start, **Open**, **◀ Earlier**, **Later ▶**, **Delete clip**; the strip keeps one clip),
  **Battle pause** (**Pauses in battle**: on, the vanilla random pause; off, never, the game's 0xff; **Keeps moving** per
  part: the idle parts, baked as their places in the rig's layers), **Checks**. An original's sequence its stop strip
  plays (the battle's pause) says **in the stop strip**.

**Loop clips (step 5)**: a part's short loop of its own (a fire's flicker, a blink, a twitch) playing under a sequence's
keys (`loopClips.ts` for the edits, `LoopClipPanel.tsx`; the format's `loop_clips`, a lane's `clips`):

- **Loop clips** (Sequences mode's side panel): + Loop clip (12 frames, keys every 3, opened for editing), Duplicate,
  Delete (it comes off every part); each row's length, step, keys, the parts it's on and the bytes it adds. Drag a row
  onto a part's row of the sequence timeline to place it there; double-click or **Edit** opens it.
- **A clip open** replaces the sequence's views with the clip's: its preview on a part alone and on the sprite (the bake
  of a sequence playing just the clip), its own timeline (the sequence timeline on the clip as a one-part sequence, its
  keys snapping to its own step: **Keys every** 1, 2, 3 or 6), **Clip key** (picture over the part's, Hidden; moves and
  turns added to the part's, scales multiplied; constant unless given a curve), the graph, and **Loop clip** (name, length
  by its step, the step, **Shown on** the part the preview uses, **Placed on** with Open). Done or Escape goes back.
- **Placed**: a part with clips gets a sub-row of bars under its keys, one per repetition (the first solid): drag them to
  move the clip's start (by its step; Alt by frames), double-click to edit, ✕ to take it off. **Part** lists them with
  their start, Edit and ✕, and **+ Loop clip…**. A clip whose length doesn't go into the sequence's is marked ⚠ (it
  restarts with each play of the sequence; the bake unrolls the part's track to both lengths' least common multiple).
- The bones are drawn with their clips (`posedMaps`, `partValues` with the clips); keying writes the part's own keys only.
  Moving a head copies a clip another bone plays too and corrects its turned keys' moves; parenting keeps the clips.

**The Root and empty sequences (rig-editor-v2.md, "Built: Root and empty sequences")**:
- **Root** (the timeline's first row, or the diamond at the feet on the preview): keyed like a part (Move, Rotate, Scale, K,
  the Part section without pictures, the graph, snapping to 6, at rest at both ends). It moves, turns and scales the whole
  sprite about the feet in that sequence: `sequences[i].root.keys` in the source, composed by the bake into every part
  without a parent (`rootTrack`), so it costs no track of its own. In Rig setup, the Bones list's **Root** (or the feet's
  diamond with a gizmo) moves, turns and scales the whole default pose about the feet (`moveDefaultPose`).
- **Deleting sequences can't leave a side the game refuses**: their blocks leave the timeline and every strip; an emptied
  timeline plays the first sequence, an emptied stop strip is dropped (the pause then holds the loop's start, as for a
  sprite without one), each said in the message (`deleteSequence`'s notes); the bake does the same for a file that has
  them (`playedStrips`, with a warning in Checks). The build's check errors are shown in the editor's words with what to
  do (`checkText.ts`), in Save's message and in Checks (the check's own words in the tooltip).

**The first editor, now the Advanced view.** One side of a battle sprite's rig (`src/modules/rig/`, `res/pokemon/<folder>/<side>_rig.json`; the design is
docs/paperwhite2/design/battle-sprites.md sections 15 to 18), opened from a Battle sprite card's **Edit rig…** or the
sidebar (`#tool/rig?folder=pichu/form_1&side=front`). The art stays a full 256×128 sheet drawn in Aseprite and brought
in with the card's Import art; here the pictures are cut from it and moved. The header switches **Front** and
**Back** (separate rigs; a • marks unsaved changes), the **Male** and **Female** sheet where there is one, and has
**← New editor** (since step 6 of the new editor it makes no new armatures and no fresh starts: a side without an armature
edits its keys as the game stores them, Game keys; the new editor imports armatures), the size of the five
files the build will write against the ~40 KB guidance (section 15.6) with the stay loop's length, **Revert** and
**Save** (Ctrl+S). Save runs the build's checks first (`POST /api/battle-sprite/rig-check`, `server/python/rig_check.py`:
`mcss_rig.check`, refusing errors) and then the validator; Ctrl+Z and Ctrl+Y undo and redo.

- **Edit mode and Pose mode (2026-11-13; Tab switches, the header's Edit | Pose, remembered per viewer):** the editor works as
  Blender does. **Edit mode** is the rest setup, with no time (the preview draws each part as its track begins and the
  dock is gone): the **Sheet** and the pictures, the **layers**, each part's **Pivot**, and **parenting**. Its one tool is
  **Pivot** (P): dragging it (or typing the Part panel's Pivot) moves the pivot and the part's picture **stays where it is
  on screen**: the pivot is where the game places a part and turns it about, so the rectangles' `at` (and, for a key that turns
  or scales, that key's move) move back by the same, in every key of every action (`armature.ts`, `movePivot`; a picture another
  track shows is copied for this one; every part that plays the track moves with it). Parenting: drag a part onto another in
  **Parenting** (the outliner; onto Root to unparent), pick the parent under **Bone**, or **Pick parent on the preview**; the part
  stays where it is. Nothing is keyed in Edit mode, and K, G, R and S say so. **Pose mode** animates: the Move, Rotate and Scale
  gizmos (G, R, S) key the chosen part (or the Root) at the playhead, with the timeline, **Auto-key**, the Graph Editor and the bake.
  Pose mode's dock leads with a legend: **Key poses (yours)** (the diamonds) above **Baked keys (what the game plays, every 6
  frames)** (the blocks, read only). **New key poses** (ease in and out by default, or linear, ease in, ease out, held) is the curve
  a key pose made in Pose mode goes to the next by, so a start and an end key pose fill in the in-betweens.
- **No Convert button:** the first time you parent a part, or key one in Pose mode (a gizmo drag that changes something, K, or choosing
  the Root), a side with no armature gets one (`convertToArmature`: it bakes back to the file byte for byte, so it plays exactly as
  before until something changes), with a line saying so. It is part of the step that made it: Ctrl+Z takes the armature away again
  (`history.ts`), Ctrl+Y brings it back. **Remove armature** (Parenting panel) goes back to flat keys. **Game keys** (under the preview,
  Pose mode, a side with no armature) is the advanced view: the game's own held keys edited as stored, with the Key, Layers and
  sequence-key panels of the flat editor (the Pivot and parenting are Edit mode's in both).
- **Actions and the sequence:** in the panels and hints a pose is an **Action** (the file keeps "pose"): a set of parts with pivots and
  layers, each playing its own track. The **Stay / Stop** row is like Blender's NLA strip: each block plays one action for N frames;
  drag a block's right edge (Shift: steps of 6) to change how long that action plays (with an armature the blocks after it move along and the
  loop grows, `resizeBlock`; a run of pieces showing one action is one block), and each part's track keeps looping inside it at its own
  length (Bone, Loop). Choosing a block chooses its action. The Sequence panel has the sequence's loop length.
- **? How rigs work:** a collapsible guide in the header (the two modes, key poses and baked keys, actions, and the eyes-and-tilt example
  worked through).
- **Undo:** one history for the page across the flat rig and the armature (`history.ts`): a drag, an auto-key split, a pivot (both files),
  a parenting or an automatic conversion is one step; a step with nothing left to undo is skipped, not a dead key press; a checkbox, a
  slider or a list with the focus doesn't stop Ctrl+Z (only a text box does), and a press on the preview lets go of a focused field.
- **Layout:** the side panel runs the page's full height at the right with its own scroll; the docked timeline and graph
  sit under the preview and sheet, to its left (drag the dock's top edge to resize it). Dragging on the timeline never
  selects text; the ruler and empty lane space scrub the playhead while held.
- **Keys at the playhead:** **Key at playhead** (button, or **K**) puts a key beginning at the playhead on the chosen
  part(s)' tracks: the key the playhead is in is split in two there (the same on both sides), a key already beginning
  there is just chosen, an empty track gets one, and a track that plays once is held up to the time. **Key all parts**
  (**Shift+K**) does it for every part of the shown pose: the pose workflow (position the parts, key; move the
  playhead, move the parts, key). The last key of a track can't be deleted (the game plays a key per track): the button
  reads **Reset** and puts it back to resting. **Auto-key** (on by default, remembered): a Move, Rotate or Scale drag at
  a frame where no key begins first splits the key there, as Blender's auto-key makes a keyframe; off, the drag changes
  the whole held key. A line under the preview says which key a drag edits.
- **Pictures:** each key holds a picture. The Key panel's **Picture** picker shows every picture as a thumbnail; picking
  one makes the part show it from the playhead on (splitting the key if the playhead is inside it, so a swap is one
  click at a frame). Timeline key blocks show the picture's number and thumbnail. **Hidden** (first in the picker) is the
  way to turn a part off for a while and another on, as Game Freak's sprites do: a key showing a blank picture (one
  empty rectangle, `size [0, 0]`, which MCSS draws as nothing and `mcss_rig.check` allows; 106 original sides use it);
  the editor adds the blank picture on first use. Armature key poses have the same picker.
- **Several parts:** Shift-click (a range) or Ctrl-click (one more) in the layer list, the timeline's names or the
  preview chooses several parts (dashed outlines; a pink cross is the group's centre). The Move gizmo moves all their
  keys at the playhead, Rotate turns them about the group's centre, Scale scales each about its own pivot, Key at
  playhead keys them together; plain tracks (picture-only keys) are left, and the message says so (Game keys view). An armature
  (made by the first parenting or key pose) gives a Root that moves the whole sprite, and parents.
- **Poses:** the **Poses** section copies a pose's parts, pivots, layer order and tracks to another pose, or makes a
  new pose from it. **Duplicate the tracks** gives the copy tracks of its own (named by pose letter), so its animation
  can differ; **Share the tracks** plays the same ones (an edit shows in both; the only choice with an armature). One
  undo step; copying over an existing pose asks first.
- **Preview:** the sprite as MCSS draws it (`mcss.ts`, a port of `mcss.render` that `tests/rig-render.test.ts` proves
  pixel for pixel), live as the rig is edited, at 60 frames a second: play and pause (Space), a frame back and on
  (← →, Shift for 6), Home, a scrub bar; 2–6×; shiny; onion skin (6 frames before and after); **Battle pauses** (at
  each end of the stay loop the battle's roll, 1 in 3, 2, then 1: sequence 1, only the idle parts moving, 48, 56 or
  64 frames) and **Slowed** (a status's third speed); the feet's lines. Click a part to choose it: its rectangles are
  outlined and its pivot marked, and the tool's gizmo moves it: **Pivot** (P, the pose's pivot), **Move** (G),
  **Rotate** (R, Shift for 5° steps) and **Scale** (S, Shift across only, Ctrl up and down only), the last three
  writing the key the part shows at the playhead (each drag one undo step).
- **Sheet:** every picture's rectangles over the sheet, numbered (a second rectangle dashed, `N+`), the chosen
  picture's yellow with handles and the chosen part's other pictures in its colour. Click to choose, drag to move,
  drag an edge or corner to resize (snapped to 8 pixels, Alt for 1; a moved west or north edge keeps the picture in
  place on the part). The OBJs are made again from the rectangles (`generate_objs`). Art outside every rectangle is
  red, and listed under Checks, with sizes that can't be cut into OBJs and rectangles past the sheet.
- **Timeline:** the sequence (**Stay**, **Stop**) with its keys (the pose each shows, for how long), then the parts of
  the pose shown (following the playhead, or chosen) front to back: drag a name to reorder the layers (the idle parts
  follow), **idle** toggles. Each part's keys are blocks as wide as their frames, where the game plays them (from the
  pose's start for a part that restarts, on the sequence's time for one that continues); a looping track's later
  passes are faded, keys a pose never reaches hatched. Click a key to choose it, drag its right edge to change its
  frames (Shift: steps of 6, Game Freak's rhythm).
- **The side panel** (laid out as the Ambients panel): in a flat rig the **Layers** list first (the shown pose's parts front to
  back, as the outliner lists bones: drag to reorder, an eye that hides a part in the preview only and isn't saved, a
  thumbnail, click to choose); the **Part** (its track and name, pivot, whether its track
  restarts or continues, idle, layer forward and back, add and remove), its **Key** (picture, frames, turn in degrees,
  scale, move; Duplicate, Split at playhead, + Key after, Delete; the track's key type: picture only, move, or turn,
  scale and move, and loop or once), the **Picture** (each rectangle's place on the sheet, size and place from the
  pivot; a second rectangle; new, and remove when no key shows it, the later pictures renumbered) and the **Sequence
  key** (pose, frames). Under the sheet, the **Sprite** (whether the battle's idle pause stops it, the airborne flag,
  the box) and the **Checks**.
- **The docked panel:** the timeline sits at the page's bottom, with the **Graph Editor** (Timeline, Graph Editor or
  Both); drag its top edge to make it taller or shorter. The height and the choice are remembered per viewer
  (`localStorage`, read and written in try/catch).

### The armature (Blender-like bones and curves)

A side can have an armature, `<side>_rig_source.json` beside its rig (`src/modules/rig/armature.ts`,
`res/pokemon/battle_sprite_rig_source.schema.json`; docs/paperwhite2/design/battle-sprites.md section 19). The editor
bakes it into the flat rig on every change, and the preview, the timeline's blocks, the checks and the size meter all
show the bake, as the game will play it; Save writes the baked `<side>_rig.json` (checked first) and then the
armature. The build reads only the flat rig, and `tests/armature.test.ts` fails if a flat rig in res/ isn't what its
armature bakes.

- **The armature is made for you** (see Edit and Pose mode above; there is no Convert button): each part a bone of the root's, at its
  pivot, its keys held key poses; it bakes back to the rig byte for byte (all 1,506 sides). **Remove armature** deletes the file
  (the rig keeps what it baked).
- **Outliner** (Parenting in Edit mode, Parts in Pose mode): the Root (the whole sprite: the sequence's move, turn and scale about the feet, and
  the pose each key shows) and the shown action's bones as a tree. In Edit mode drag a bone onto another to parent it, onto Root to unparent it; or
  choose its parent under **Bone**, or **Pick parent on the preview**. Parenting keeps the part where it is (Blender's
  Keep Transform): its key poses are written again relative to the parent, so only the parent's keys from then on
  move it. A child follows its parent's turn, scale and move; rotation and even scale bake exactly, and a parent's
  uneven scale over a turned child (a shear the game can't draw) is warned of under Checks.
- **Posing:** with a bone (or the Root) chosen, the Move, Rotate and Scale gizmos key it at the playhead (auto-key:
  the key pose there, or a new one with the curves' values there), in its parent's frame. **Key pose** in the side
  panel: frame, picture (the root: pose), move, turn (degrees, not wrapped), scale, and the **curve** to the next key
  pose (Constant, Linear, Ease in, Ease out, Ease in and out, Bézier); + Key at playhead, Delete, Go to. **Bone**:
  parent, loop length, its own bake step, the key type it bakes to.
- **Timeline:** key poses are diamonds (coloured by curve) above the keys they bake to; drag a diamond in time (Shift:
  steps of 6), click to choose it. The baked blocks are read only. **Bake every** in the panel's header sets the shown
  sequence's step (6 frames, Game Freak's rhythm, by default; finer steps show on the size meter).
- **Graph Editor:** the chosen bone's or root's channels (move x and y, turn, scale x and y) as curves over its own
  time, each in its own range (Normalize) or one; the held values the bake writes dashed under them. Click a key to
  choose it and its channel, drag it in time and value (Shift: one direction), drag a Bézier key's handles (the other
  follows; Alt breaks them), set the chosen channel's curve (or every channel's) from the menu; a click elsewhere moves
  the playhead.
- **Preview:** the bones, from each joint toward its picture, with dashed links to the parent (or to the root's ring
  at the feet); the Bones toggle hides them. Ctrl+Z and Ctrl+Y undo across both files in one history.

## The Sprite Editor

Pixel editing of a Pokémon's party/box icon on its battle palettes (`icon_battle.png` and `icon_battle.json`, which
the game doesn't build from yet), or of one of its walking or follower sheets, beside its battle sprite
(`src/modules/spriteeditor/`; docs/paperwhite2/design/shiny-icons.md section 15).

- **Left:** the battle sprite, which you click to pick a colour, with the other palette above it and the palette's
  swatches below.
- **Right:** the sprite, large. Above it are the vanilla art (or the sheet before the battle-palette remap, from git)
  and the sprite in the other palette. Clicking an other-palette view swaps the page between normal and shiny.
- **Alternate shinies** (`shiny_2.pal` on): the battle sprite and the sprite are also shown in each of the group's
  alternates, with its share, as views only (the Pokémon Editor's Shiny variants card edits them).
- **Tools:** pencil (S) with a hover preview, fill (Z), replace (R: every pixel of the clicked index, in the frame or
  all frames, with a hover preview), eyedropper (Q or Alt+click), undo and redo, zoom, a grid, frames, and editing a
  palette colour (with a warning).
- **Icon rules:** an icon has 13 battle slots plus the two outline greys, and only the transparent swatch clears a
  pixel.
- **Revert to vanilla…** (a walking or follower sheet on the battle palette, in the Sheet section's actions): a modal
  that re-maps the sheet as it was before the battle-palette remap (from git, as the "before the remap" reference)
  onto the battle palette by hand, so colours the generated remap merged can be told apart again
  (`RevertToVanilla.tsx`; logic in `model.ts`). **Left:** the vanilla sheet's frames in their own colours (a checkbox
  fades all but the selected colour) and the battle sprite with the palette's swatches (large chip normal, small chip
  shiny); clicking a battle pixel or a swatch sets the selected row's index, then moves on to the next unmapped row.
  The swatch of the battle pixel under the pointer is outlined (and that index's pixels marked), and hovering a swatch
  marks its pixels on the battle sprite. **Normal / Shiny** in the header shows the battle sprite, its swatches and the
  big re-indexed frame in shiny.pal.
  **Middle:** one frame large, vanilla beside re-indexed (Down at first; clicking a frame's thumbnail on either side
  shows it), where hovering a pixel shows every pixel of its original colour in the frame, as the Replace tool does,
  with its index and where it maps, and a click selects its row (hovering a row of the table marks its colour the same
  way); then a row per original colour (swatch, index, pixel count) with an arrow to its battle index; the selected
  row shows what the current remap made of its pixels. Transparent stays 0. **Suggestions:** a row starts with the
  index the current remap gave *all* of that colour's pixels (marked "suggested" until chosen by hand; "Use
  suggestions" refills after Clear all); a colour the remap split starts unmapped. **Right:** a live preview in the
  normal and shiny palettes (unmapped colours magenta). **Safety:** two colours on one index are flagged on both rows
  ("merged: also #N") and Apply needs a ticked "on purpose" box; Apply is disabled until every colour is mapped (and
  while the sizes differ). **Apply** replaces the sheet's pixels as one undoable step (Undo restores them; Save writes
  as usual). Sheets have no fixed slots (that is the icon's 13 + 2 greys), so any of the 15 indices is allowed.
- **Review marks** (`res/paperwhite2/sprite_review.json`, kept apart for icons and for walking/follower sheets):
  hand-edited, set by any save that changes a sprite, and checked, the **Mark checked** toggle (C) for a pass over
  every sprite, with each kind's progress. The species picker shows them, **Show** filters by them (All, Not checked,
  Checked, Hand-edited, Generated only, Not made yet), and ◀ ▶ (A, D) step through the filter, keeping the kind and
  frame.
- **New species and forms** (`NewSprites.tsx`): every species and form with a vanilla icon is listed (`icon.png`,
  `icon_female.png`, each `form_<n>/` with battle palettes), not only those with a battle-palette icon, so a new one
  shows up by itself. One without shows **Icon (not made yet)** and its vanilla icon, and **Make battle-palette icon**
  writes it (`sprite_edit.py generate-icon`: `icon_remap.py generate` in a temporary folder, the candidate its `apply`
  would take, the choice in `icon_remap_choices.json` or IHM, canonical, marked generated, not hand-edited); **Show →
  Not made yet** lists them. An icon that has one gets **Regenerate…** in its actions, which asks first (it replaces
  the icon and any edits by hand, and clears the hand-edited mark).
- **New walking sheet…** (on the Sprite row of a species or form with no sheet of its own, whose followers show
  another's, as Flapple's and Appletun's show Budew's): **Start from** the sheet shown now (in the colours the follower
  shows it in, through its palette `map`) or blank; **Frames** as it is, 6 (mirrored) or 8 (right-facing frames of its
  own, from a 6-frame sheet the left ones mirrored). It shows the sheet it starts as and every file it writes;
  **Create the sheet** runs `tools/paperwhite2/battle_sprite.py walking-new`: a new `OBJ_CODE_POKEMON_<NAME>` after the
  walking Pokémon's in `generated/obj_codes.txt`, `res/field/actors/pokemon/<name>/` (`data.json` with the layout's
  record fields and `"palette": {"pokemon": <group>}`, `sprite.png` on the battle palette) and the follower rows pointed
  at it (`sprite`, the record fields, `animation_profile`; a palette `map` dropped). The sheet then opens to draw.
- **Saving:** through `tools/paperwhite2/sprite_edit.py`, which checks and writes the files.

## The Move Editor and the Ability Editor

Every move (`src/modules/moves/`, `res/moves/<move>/data.json`) and every ability (`src/modules/abilities/`,
`res/abilities/<ability>.json`), the original game's and those Paper White 2 adds after Fusion Bolt and Teravolt
(docs/paperwhite2/design/moves-and-abilities.md), tagged "added" (and "hidden" when retired, "C" when the hack's battle
code has rules of its own for it). The list filters by name, number, type (moves) and "Added"; `#tool/moves?move=MOVE_X`
and `#tool/abilities?ability=ABILITY_X` open on one. Save (Ctrl+S) checks each file with the build's validator.

- **A move's page**, in headed sections: **Basics** (type, category, power, accuracy, PP, priority, target, each with
  what it means); **Effect** (the quality, with its comment from `include/constants/battle.h`, and the fields it reads:
  stat changes and the condition, those it doesn't read folded away; hits, critical hits, flinch, drain, heal; the
  flags as checkboxes with their comments, Ballistic among them); **Battle** (where its rules beyond the data are: "This
  one has battle code in src/paperwhite2/ov167/paperwhite2_battle.c" for Grav Apple, an original move's EventAdd
  function, or "no handlers"; an added move's **Animation**, the original move whose animation and sounds it plays,
  and **Works like**, the original move whose handlers it takes; the **AI effect**); **Text** (the name against its 12
  characters, the description with its line breaks); **Who learns it**, read only: the species and forms by level,
  TM or HM (from `TM_MOVE_LIST`), tutor and egg, or evolving by it, each a link to the Pokémon Editor, the trainers
  (links to the Trainer Editor), the facility sets, other files and the code that name it.
- **An ability's page:** **Battle** ("handlers: C" with the same note for Bulletproof, an original ability's EventAdd
  function, or a warning that an added ability without handlers does nothing in battle yet; an added ability's
  **Works like** and its **Mold Breaker** checkbox, `"mold_breaker_ignores"`, which generates the list
  `src/ov169/btl_tables.c` checks; an original ability's place in `sMoldBreakerIgnoredAbilities`, read only);
  **Text**; **Who has it**: the species and forms by slot (first, second, hidden), with links.
- **+ Add move** / **+ Add ability** on the list's header: a name (12 characters, starting with a letter; the constant
  and file follow from it), a template (any move or ability, or Blank) and, for a move, its animation, "works like"
  and AI effect, each "As the template" unless chosen; for an ability, "works like" and Mold Breaker. A dry run says
  what it will write and warns of what a copy doesn't get: rules the battle code checks by the template's ID (Levitate's
  in `btl_client.c`), an added template's own C, handlers that tell their moves apart by ID (the pledges, refused).
- An added one's **Added move** / **Added ability** card: its ID and constant, **Retire** / **Bring back** (`"retired":
  true`: it keeps its ID and data for saved Pokémon, but every picker of the editor, the learnsets', trainers' and
  species' abilities, leaves it out) and **Remove**, for the last added only and refused while anything in `res/` or
  the code names it.
- Adding, removing and retiring are `tools/paperwhite2/moves.py` and `abilities.py` (`json`, `uses`, `add`, `remove`,
  `retire`, `unretire`) through `/api/moves` and `/api/abilities` (`/uses`, `/add`, `/remove`, `/retire`); they write
  `res/` and `generated/` themselves, so the editor refuses while those files have unsaved edits. After a change of a
  list the server rereads the constants and runs the build command's configure step again (build.ninja names each
  move's folder). `/api/constant-notes?prefix=` gives a prefix's comments from `include/constants/`.

## The Trainer Editor

Every trainer (`src/modules/trainers/`, `res/trainers/data/`), filtered by name or class, with the class's sprite. The
trainer's settings (name, class, battle style, money, reward, healing, items, AI flags) are the schema's fields; the
party is cards: species with its icon, level, form, difficulty, ability and gender slots, and, as the whole party has
them or not, held items and its own moves (else the moves of their levels). Each of the trainer's lines is edited with
its talk window preview. Save (Ctrl+S) checks each file with the build's validator.

## C-Gear Pictures

The pictures shown over the C-Gear's rings, which its help button cycles in the page's order, after none
(`res/paperwhite2/cgear_pictures/`: an indexed PNG for each and `pictures.json` for the order). Import a PNG of
256 by 192, transparent where the C-Gear should show through, or a `.cgb` skin file: the build's own tool
(`tools/paperwhite2/cgear_pictures.py`) converts it, keeping 15 colors and 255 distinct tiles (a tile and its flips
count once), so a busy PNG can lose detail, and the saved PNG is what the game shows. An existing name replaces its
picture. The arrows reorder, and Remove deletes the picture.

## The Pokémon Center

The three upstairs attendants' fees, rates and lists (`src/modules/pokemoncenter/`), read from and saved to
`res/paperwhite2/pokemon_center/services.json` through the document store (undo, Save with the build's validator,
changes on disk), its schema giving each field's range and hint (`docs/paperwhite2/design/pokemon-center.md`). A
**Champion discount** section on top (percent, and whether it also covers Battle Points and the Move Relearner's items),
then a switch for the attendants: **Day Care** (transfer fee, badges), **Training Services** (each service's price, the
Move Relearner's item, Hyper Training, EV resets, abilities, the three grooming courses) and **Wonder Trade**: the fee
and level spread, the received Pokémon's odds (shiny 1 in N, hidden ability, perfect IVs, Pokérus, nickname; each shown
as "1 in N trades"), the held items (the percent, the tiers' shares as bars, each tier's list of items with a picker and
an optional weight, and for each item its share of the tier and "about 1 in N trades"), the balls with their shares,
the languages with their weights and names, the forms' weights, the excluded species and forms, the never-tradeable
forms and the special reward (enabled, chance, guaranteed trade, species, form, level, moves, nature, IVs, ability,
gender, ball, held item). `tests/pokemon-center.test.ts` checks that edits round-trip and validate.

## Roamers

The roaming legendaries (`src/modules/roamers/`, `res/paperwhite2/roamers/`: `roamers.json` and `routes.json`, packed by
`tools/paperwhite2/roamers.py`; `docs/paperwhite2/design/roaming-legendaries.md`), read from and saved to the files
through the document store, each field's range, choices and hint from the schemas. Two tabs:

- **Roamers:** **Movement** (minutes on a route, the most moves at once, how far a roamer scatters after a battle),
  **Gate boards** (the chance, in percent, that a gate's electronic board shows a roamer's hint when the player enters),
  **Groups** (the groups a script releases together, ROAMER_GROUP_<NAME>; renaming one renames it for its roamers,
  removing one needs it empty), and the roamers in their ROAMER_* order with their party and Map icons, **◀ Move**,
  **Move ▶**, **+ Add roamer** (8 at most, the save's slots) and **Remove**. The chosen roamer's sections: **Roamer**
  (name, species, form, level, group), **Encounters** (odds, how it is met: walk, surf, fish; the weather of its route
  while it is there), **Routes** (every route, or chosen ones as toggles), **Gate board hints** and **Map icon**. **Gate
  board hints** are what the gates' boards say about the roamer while it roams (`hints` in `roamers.json`, at most 8, one
  line of at most 100 characters each, the text bank `roamer_hints`'s messages): each is edited in place, **+ Route**
  inserts `{route}` at the cursor (the roamer's route's name on the board), and under it the board's line shows the
  hint with the route as a chip (one of the roamer's routes as the example); a brace that is neither `{route}` nor a
  control code is refused as `roamers.py` refuses it. **+ Add hint** and **×** add and remove them; a roamer with none
  is never hinted at. **Map icon** is its icon on the C-Gear's Map
  page, a cell of `res/paperwhite2/cgear/map_roamers.png` in a palette of its own (the sheet's, with the roamer's colour
  in index 1), as a pixel preview, the sheet's cells to pick from, the colours 2-7 of the sheet's palette as swatches
  (with the roamers that share each) and every roamer's icon side by side. Each roamer's `icon` (cell and colour) is in
  `roamers.json`, which `tools/paperwhite2/cgear_pages.py` reads. **Import icon art…** opens Graphics & Palettes → C-Gear
  → Map roamers for new shapes.
- **Routes:** the routes on the town map (each a route place at its outdoor zone's town map position) with their links
  drawn; click a route to choose it, Shift+click another to link or unlink them. The chosen route's place, links (both
  sides shown; a link is listed on one side), note, **+ Add route** and **Remove** (which drops its links and takes it out
  of the roamers that list it). The page checks what `roamers.py` checks of the graph itself (a place twice, a link to a
  place that isn't a route, routes the first can't reach) and names any route the town map doesn't have; whether each
  route has a step rate for a roamer's methods is the build's check.

Save (Ctrl+S) writes both files with the build's validator. `tests/roamers-conditions.test.ts` checks the files
round-trip, that the icons read the sheet as the packer does, that the graph's checks match `roamers.py`'s, and that
a hint's checks and its route chips are `roamers.py`'s (`hint_line`).

## Conditions

The shared condition table's own files (`src/modules/conditions/`, `res/paperwhite2/conditions/`, compiled by
`tools/paperwhite2/conditions.py`; `docs/paperwhite2/design/conditions.md`), four tabs:

- **Script conditions** (`script_conditions.json`): the conditions scripts test with `CheckCondition`, each with its ID
  (its place), its name and SCRIPT_CONDITION_ constant, a summary, and when opened the Overworld Editor's condition
  editor (season, time, weather and chance chips, then every other field of the format). **+ Add condition** adds one at
  the end; removing one asks first when it renumbers the ones after it.
- **Zone groups** (`zone_groups.json`): each named group's parent zones and single zones as pickers, the zones it holds
  (every zone whose header's parent is one of its parents, as the build counts them) and the rules on this page that
  name it. Renaming a group (when the box is left) renames it in those rules; **+ Add group**, × to remove.
- **Terrain groups** (`terrain_groups.json`): in their bits' order (TERRAIN_GROUP_<NAME>, ▲ ▼ to move), each with its
  tile classes and flags (from `include/field/field_map.h`, as the build reads them) and whether the area being
  outdoors or indoors counts; renaming one renames it in the rules on this page.
- **Debug samples** (`debug_samples.json`): the debug menu's sample rules: the share, and each rule's name, priority,
  weight and condition, in order.

The Overworld Editor's condition editor links here (under **More conditions**). Save (Ctrl+S) writes the changed files
with the build's validator; the build checks the rest (a group with no zone, an unknown tile class).

## Join Avenue

The avenue's people (`src/modules/joinavenue/`, `res/field/join_avenue/09_people.json`): the owners, who arrive one a
day and alone can be invited to open a shop, and the random visitors, who can only be recommended to. Each has a name
(7 characters), a gender, a look from the sprite browser, a trainer ID, and a greeting and two messages (8 characters
each); an owner also has the shop they want, by kind and variant, with its sign and the goods the variant sells at its
top level. The texts are messages of `res/text/script/global_10685.txt`: a text other people share gets a new message
of its own when it is changed. The owners arrive in the list's order: the first (but the Nursery's, which waits for rank 15) in the
tutorial, marked *tutorial*, the others one a day; ↑ Earlier and ↓ Later reorder them. Venus, the tutorial's visitor,
is listed apart. **+ Add** makes an owner with the next free ID and a shop kind no owner wants yet, and Remove owner
drops one (their texts stay in the bank). An owner's ID must be theirs alone, since the avenue knows
owners by ID; the original's visitors share some. An owner's **own lines** say what they say while waiting, when telling their dream, when invited and in their shop,
each with its talk window preview; **Use the usual line** gives a moment back to the avenue's generic line. A look
past the first 256 object codes is flagged: the avenue keeps looks in a byte. Save (Ctrl+S) writes the bank, then the table.

## The Shop Editor

What every shop sells (`src/modules/shops/`, `res/field/shops/`, packed by `tools/data/shop_data.py`; docs/data.md's
Shops). The list groups the shops as the game does, each named after where it is: the **Poké Mart** (every Pokémon
Center's first clerk), the **Pokémon Centers' second clerks**, **Shopping Mall Nine** (White 2's department store),
the **markets**, the **BP exchange** and the **move tutors**; the unused special marts (no script opens them, and
they're empty) show with their checkbox. The filter matches a shop's name or anything it sells ("max repel" finds every
shop with Max Repels).

- **The Poké Mart** is a section per badge tier (0 badges, 1–2, 3–4, 5–6, 7, 8), as the game's `BADGE_SHOP_DAT_IDS`
  picks them: which counts a tier covers is C, so only its goods are edited. Items a tier adds over the one before are
  marked *new*, and **Copy previous** starts a tier from the one before.
- **A shop's goods** are rows: drag ⠿ to reorder, ✕ to remove, **+ Add** at the section's top; each with its icon (the
  game's, from `/api/item-icons`) and a searchable picker. A mart's price is the item's own (its data's price × 10, as
  `GetItemParam` gives it), shown but edited in the item; a BP or tutor price is the entry's. A list holds 45; an item twice or with no price is flagged.
- **A move tutor's** moves show their type, price in shards, bit (#: its place in the tutor's list, which species'
  tutor moves name) and how many species learn it there, with links to them in the Pokémon Editor. Dragging changes
  the menu's order only. **+ Add move** puts a move last; no species learns it until the Pokémon Editor adds it to the
  species' Tutor moves. Removing or replacing a move that species learn asks first, then changes their files too (drops
  it, or names the new move in its place), which Save writes with the shops; Ctrl+Z undoes the shop's change only.

Save (Ctrl+S) checks each file with the build's validator; the hack's build then packs the marts and regenerates the
BP and tutor tables. How shops work (which shop a script opens, the tiers' badge counts, the currencies) stays the
game's code.

## The Weather Editor

Each location's weather (`src/modules/weather/`, `docs/paperwhite2/design/weather-editor.md`). The list has the zones
with a calendar (`res/field/weather_calendar/<zone>.json`), boxed together where zones share all their dates (Virbank
City and both Virbank Complex zones), then the other outdoor zones, then the indoor ones (folded; no weather). A zone
is outdoors when its zone header's area (`res/field/areas/<area>.json`) has `"exterior": true`; the others are offered
no weather, since the game would draw it inside.

- **Default weather:** the zone header's `weather` (`res/field/zones/<zone>.json`), the weather of a zone without a
  calendar, and of a calendar zone while the game's season isn't the current one.
- **Calendar:** each season as a strip of its 90–92 dates, its three months in order (spring is January, May and
  September). Choose a weather in the brush row (each with what it does in battle) and click or drag dates; Clear is
  the eraser. A painted month is written as the packer writes it (runs of a weather as `"first-last"`); an untouched
  month stays as it was. **Paint all** paints every zone that shares the dates, so they keep sharing. Under each
  season, each weather's share ("Rain 24 / 92 days (26%)").
- **Quick fill:** "N days of W" in a season puts W on exactly N dates spread evenly (the same each time, and nested: 10
  rainy dates are among the 20-day choice's), replacing what those dates had; **Make sunny** clears a season; **Copy
  every date** takes another zone's year, which puts the zone in its group.
- **Add a calendar** (sunny, or a copy of another zone's dates) and **Remove calendar** change the zone's file and
  `order.json`; the header shows the count against the table's limit, `CALENDAR_ZONE_MAX` in
  `tools/data/weather_calendar_data.py` (read when the server starts; 24, the original table, where it isn't there).
  Adding past it is refused. Special zones (the Entralink's forest, Route 7's event, Routes 14 and 15 on the birthday)
  say which rule of the game wins over their calendar.
- **Custom tints** (first in the list; `TintsPage.tsx`, logic in `tints.ts`): Paper White 2's tints
  (`res/paperwhite2/field_tints/tints.json`, packed by `tools/paperwhite2/field_tints.py`), which weathers
  `WEATHER_CUSTOM_TINT_1` to `_12` are, in the list's order, and which calendars and the Entralink's rooms and runs pick.
  The list shows each with a chip of grass under it, its style, strength and uses; **Add a tint** (to the 12 slots).
  The chosen tint's section: **Move up / Move down / Remove** at its top; **Name**, **Colour** (picker, hex, R G B to
  drag, and the colour as the DS rounds it), **Strength**, **Style** (flat or fog, with the schema's note on each) and,
  for a fog, **Fog slope** and **Fog start** (or the defaults); a **Preview** of a field's colours near to far under
  it; **Used by**, every data file and line of code that names it (**Find uses again** reads them again). Since a
  tint's weather is its slot, a move or a removal renumbers the references in `res/`'s data files (strings, and a zone
  header's `weather` number) so each keeps its tint, in the same undo step; a line of code that names a slot (the
  Entralink hub's fogs name 7 to 9) can't follow, so a change that would shift one is refused with the line, and a tint
  in use can't be removed. Ranges, comments and the list of every slot in code don't count.

Save (Ctrl+S) checks every calendar against the packer's rules first (days in their month, no day twice, weathers of
the enum, the table's zones and limit), then writes the files with the build's validator; a removed calendar's file
goes on Save, as do the tints and the files a tint's move renumbered. Ctrl+Z and Ctrl+Y undo and redo a stroke or fill
(every zone it painted) and a tint's edit or move.

## The Entree Editor

`src/modules/entree/`: the Entralink roguelike's rooms and templates (`EntreeEditor.tsx`, `model.ts`), the item table
(`ItemsPage.tsx`) and the buff catalogue (`BuffsPage.tsx`, `buffs.ts`).

- **The save's limits** (`model.ts`, `saveSizes`, `saveLimits`): under the rooms, each count against its limit, from
  `include/constants/entralink.h` through the constants, the same header the game and the packers read: rooms (128),
  boss and final rooms (16), Nightmares and special forms (the codex, 64: counted from the rooms' and templates'
  enemies as `tools/paperwhite2/entralink_records.py` counts them, from each enemy's species' `data.json` and the
  original game's form counts, PokéStar Studios' species among the Nightmares) and the Catchable list (160). Amber at
  a limit, red past it with the build's refusal; New and Duplicate stop at the rooms' limit. The Buffs tab counts the
  cards against the compendium's 128 (and a list's 160) the same way, and Add and Duplicate stop there.
  `tests/entree-limits.test.ts` checks them.

## Dragging values

Number fields that measure something have a ⇔ grip (in the forms) or a label (in the Overworld Editor's panels) that
drags left and right to change the value, Shift finer and Alt coarser, clamped to the schema's minimum and maximum; a
drag is one undo step. Numbers that name something (IDs, flags, scripts, an index into a list, values shown in hex)
don't drag.

## How it is built

| Folder | |
| --- | --- |
| `server/` | Node server: the index of `res/` (`project.ts`), saving, the build and git, and the build's Python for constants and validation (`python/`) |
| `shared/` | Used by both: JSON read and written without loss (`json.ts`), the schemas' validator (`schema.ts`), the API (`api.ts`) |
| `src/` | The page (React): the frame in `App.tsx` and `shell/`, open files in `documents.ts` |
| `src/modules/` | Editor modules, one folder each, found by themselves |
| `tests/` | `npm test`: every data file and palette round-trips byte for byte, the editor's validator agrees with the build's, and the Encounter Editor's import and pages work on the real `res/` |

### Adding a module

A module is a folder in `src/modules/` with a `module.tsx` whose default export is an `EditorModule`
(`src/modules/types.ts`). Nothing else needs changing.

- A **data view** opens files of the kinds of data it handles: `handles(type)` scores each kind, and the highest
  score wins. The generic form answers 1 for everything, so it is always there as the fallback and the Form view.
- A **tool** has a page in the sidebar, for work spanning many files. `requires` lists the schemas it needs; it hides
  itself while one is missing.

Modules change data only through the props they are given (`edit`, `replace`); saving, undo, validation and changes
on disk are the shell's. Build them around the schemas, so the editor and the build agree about every format.

**Picture swaps (rig-editor-v2.md, "Built: picture swaps")**: choosing a picture on a key puts a piece no bone shows yet
where the bone's default picture is (same top left, or centred when the sizes differ; copied for the bone where another
bone shows it), with a notice. Rig setup's **Bone** panel lists the bone's **Pictures** (the default and every picture its
keys swap in) with **Align with default**, **Place…** (drag only that picture on the preview; Done or Escape) and
**+ Add picture…**; Sequences' Part panel marks unplaced pictures with a warning icon and an **Align** button. A piece's
second rectangle is for one picture drawn in two rectangles, not for a swap: make a separate piece and pick it on a key.

**Inherit scale (rig-editor-v2.md, "Built: Inherit scale")**: Rig setup's **Bone** panel sets how a bone takes its
parent's scale, as Blender's Inherit Scale: **Aligned** (the default for a bone with a parent: it stretches along its own
direction, as tails and necks do, and the game draws it exactly), **Full** (the parent's whole stretch along the parent's
axes: over a turned bone an uneven one is a shear the game can't draw, baked as the nearest turn and scale and warned
of; a root bone's default, under the Root) or **None** (its place and turn follow, its size doesn't). Checks offers
**Switch to Aligned** for the bones a shear warning names. Keep Transform (parenting) and moving a head or tail keep the
pictures under each mode.
