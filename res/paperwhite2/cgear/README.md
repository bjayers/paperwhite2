# The C-Gear's pages: art

The C-Gear's touch screen is a watch of pages (Home, DexNav, Party, Pocket, Map; `docs/paperwhite2/plugins.md`, C-Gear). Each
page's look is **one picture of the whole screen** that you draw, with its own tab lit; the game draws the moving
parts (text, icons, the cursor, HP bars) over it, and the C-Gear's bezel always on top. The pages' art and Party's
slot are yours (2026-12-01: `C-Gear-Home.png`, `-DexNav`, `-Party`, `-Pocket` and `-Map`, Party's hexagon cut out into
`party_slot.png`); `loading.png` is your `C-Gear-Loading.png`, the marks your `dexnav_marks.png` and `pocket_marks.png` (the latter cut to 120×32); the Map's land and roamer icons yours (2026-12-02: `C-Gear-Map-bkg.png`, `roamers.png`; the map and the land moved 4 pixels left 2026-12-03), the Map's marks with your visited fills (2026-12-03) and minor places' marker (2026-12-04, `map_marks.png`), and the Map with its route lines in index 12 and its own vignette (2026-12-03 18:49, `C-Gear-Map.png`, `C-Gear-Map-vignette.png`), the Map's Fly icon (2026-12-04, `Fly.png`); the grid and the Map's background (`map_bg.png`) are still placeholders. Replace the PNGs, keeping their
sizes, and build. The editor's **Graphics & Palettes →
Sprite sheets** lists every file ("C-Gear: ..."), checks a replacement against the rules below and writes it here;
`tools/paperwhite2/cgear_pages.py tiles` prints every file's tiles and palettes against its limits, and the build stops
with a message naming the problem (and where) when one breaks them.

## The files

| File | Size | What it is | Tiles | Palettes |
| --- | --- | --- | --- | --- |
| `home_art.png` | 256×192 | Home: the bars (or whatever frame you like), Home's tab lit; transparent where the background picture and the C-Gear's rings show | 181 | 4 |
| `dexnav_art.png` | 256×192 | DexNav, its tab lit: the bars, the info bar, the method bar; transparent where the grid shows | 272 | 4 |
| `party_art.png` | 256×192 | Party, its tab lit: the solid parts (the bars); transparent where the slots' frames and the grid show | 85 | 4 |
| `party_slot.png` | 104×160 | One slot's frame (104×40, the top), put at each slot that has a Pokémon, **blended over the grid**; below it its three **selected looks** (the bright flash, the two pulse states: the same shape recoloured, below) | 65 | 1 |
| `party_menu.png` | 64×32 | Party's menu: the button (64×16) and the button pressed (below it, in the first palette or the second); no panel (below) | 32 | 2 |
| `loading.png` | 256×192 | Shown while the pages change, over the next page's art; keep it clear over the status bar (below) | 82 | 2 |
| `berry_page.png` | 256×192 | Optional: the berry page's frame, under its text, over the loading screen's grid; only x 16-239, y 32-167, clear over the chart (below, "The berry page's art") | 96 cells over the grid | 2 |
| `grid.png` | 256×256 | the scrolling background of DexNav, Party and Pocket (below) | 64 | 1 |
| `dexnav_marks.png` | 64×32 | DexNav's cursor, arrows and star (below) | 32 | 1 |
| `pocket_art.png` | 256×192 | Pocket (the bag's Free Space), its tab lit: the bars and the bag's pockets' buttons; transparent where the hexagons and the grid show. At most 2 palettes: the X focus's highlights take the two rows after them; the pockets' icons each in their own cells (Pocket, below) | 206 | 2 |
| `pocket_marks.png` | 120×96 | Pocket's pieces: the two hexagons (**blended over the grid**) and the arrows, then the hexagons' **hover look** and **tap look** under them (the same shapes recoloured, below); the build adds the hexagons' copies 4 pixels right, which count here | 88 | 1 |
| `map_art.png` | 256×192 | Map, its tab lit: the bars, the routes (their lines **in index 12**, which light up once visited) and the places' circles; transparent where the vignette over the land shows | 296* | 3 |
| `map_vignette.png` | 256×192 | Map's vignette (yours: the dark sides and corners), under `map_art.png`, **blended at 8/8 over the bottom layer** (cells the art covers are left out) | 140* | 4 |
| `map_land.png` | 256×192 | Map's land and sea, **mixed by the build over `map_bg.png`** (14/16 + 4/16) into the page's still bottom layer (below) | 144* (the bottom layer) | 4, mixed into 1 of 12 colours |
| `map_bg.png` | 256×192 | Map's background, the scanlines, under the land in the bottom layer (below) | (the bottom layer's) | 1 |
| `map_marks.png` | 128×48 | Map's sprites: the player marker, the visited fills, the minor places' marker; the old Fly button's places and rows 24-47 unused (below) | sprites | 1 |
| `map_buttons.png` | 16×16 | the Map's round Fly button's icon, in Home's buttons' palette (below) | sprites | the buttons' row |
| `map_roamers.png` | 24×8 | Map's roamer icons: an 8×8 cell for each trio (birds, beasts, forces of nature), the roamers' colours in the palette (below); 48×16, a cell a roamer (144×16, 72×8...) and the 64×32 `roamers.png` still taken | sprites | 8 entries |
| `map_anchors.json` | | where each town map place is on your map (below; the editor's **Map anchors** moves them) | | |
| `map_routes.json` | | cells added to or taken from a route's by hand, when the build's split of the lines isn't right, and connectors by hand (below) | | |
| `game_colours.png` | 8×8 | Only its palette: the game's own colours (below) | 0 | 1 |

The method and condition icons are the Pokédex Area sheet's (`res/paperwhite2/pokedex_art/area_icons.png`), the
Pokémon icons and balls the game's: they are not drawn here.

**Why some things stay separate:** the bezel is the C-Gear's own layer, above everything, in the skin's colours, so you
don't draw it (use `templates/bezel.png` as a guide layer and hide it when exporting). The grid scrolls on its own layer
under the art. The cursor, arrows and star change state and move. The icons, the HP bars and a prestige level need
colours your art palette shouldn't have to give up (next section).

**Party's two layers:** `party_art.png` is drawn solid; `party_slot.png`, one slot's frame (104×40), is put under it
at every slot that has a Pokémon (an empty slot shows none) and blended over the scrolling grid the way the summary
screen's panels are: 13/16 of the frame plus all of the grid, so the grid's lines show through the frames and
brighten them (dark frames look lit, light ones go to white). The text, the Pokémon icons, the HP bars and a prestige
level over the frames stay solid, and so does whatever `party_art.png` has (where both are opaque, the art covers the
frame). They share Party's **150** tiles: 85 for the art (135 until the loading screen took 50), 65 for the slot (all of its 13×5 cells, so it can never be
over), `cgear_pages.py tiles` gives each and the two together. The blend's weights are `PANEL_EVA` and `PANEL_EVB` in
`src/paperwhite2/ov082/paperwhite2_cgear_pages.c` (13 and 16, the summary's; 10 and 6 is a true mix):
`c-gear-templates/screenshots/party_blend_13_16.png`, `party_blend_10_6.png` and `party_blend_off.png` show them.

**A selected slot (2026-12-06, your four hexagons):** touching a Pokémon selects it and opens its menu (below,
`party_menu.png`); its frame **flashes to the bright look, then pulses between the two pulse states** for as long as it
is selected, as the party screen's selected plate does (`plist_sys.c`'s glow: a flash of 12 frames, 6 up to the bright
look and 6 back, over a pulse of 64 frames a cycle, a sine from the first state to the second and back; the steps in
between are in-between colours). `party_slot.png` is four frames down, 104×40 each, in **one palette**: the slot
(y 0-39), the bright flash (40-79), the first pulse state (80-119), the second (120-159). Each look must be the slot's
**shape recoloured**: the same pixels drawn, and each of the slot's colours one colour in each look (where the slot
uses 4, the flash may use 7 and a pulse 15: everywhere). Theme colours (13-15) in a look follow the bezel as anywhere
else. The build checks both and says where a look differs. You draw them in your working file `C-Gear-Party.png`:
the slot at x 24-127, y 32-71 as before, **the bright flash below it** in the left column and **the two pulse states
right of those** (top the first, bottom the second), anywhere between the bars; the import cuts all four out (each
lined up as the slot is in its 104×40) and clears them from the art. A file with the slot alone still imports: the
looks are the slot as it is. While a second Pokémon is chosen (SWITCH, or Milk Drink and Soft-Boiled) the selected
slot flashes between its looks and the slot.

**The other slots fade (2026-12-05, later):** while a Pokémon's menu is open, every other slot is shown faded: its
frame, text, HP bar, badge, icon and held item's mark in copies of their colours at half their red, green and blue
(`FADE_SIXTEENTHS`, 8, in `paperwhite2_cgear_party.c`). Nothing to draw for it: the game makes the copies from your
colours. The selected one stays as it is, its frame in its looks (above).

## Palettes

The plan: **one palette of 16 colours per page** works for everything; more are allowed when a page needs them.

- **Index 0 is transparent** (its colour is ignored): the layer below shows (the grid on DexNav, Party and Pocket, on Map the vignette and the land over `map_bg.png`, the
  background picture and the rings on Home, the next page's art under `loading.png`).
- **13, 14, 15 are the theme's colours**, filled by the game from the bezel's colours as the player's skin and gender
  show it (Home's customize changes them at once): **13 the bezel's highlight** (its colour 1; the male default blue
  is (32, 115, 180)), **14 its main tone** (colour 2, (16, 98, 164)), **15 its shade** (colour 8, (8, 74, 148)).
  Draw with them for anything that should follow the C-Gear's colour; the values you put there are only for your
  preview. Every palette of the page arts, `party_slot.png`, `loading.png`, `grid.png`, `dexnav_marks.png`,
  `pocket_marks.png`, `map_vignette.png` and `map_marks.png` has them; the Map's land and background can't use them
  (the build mixes them into one picture).
- **1 and 2 are the text's letters and shadow** in the page arts: the game prints the text into your art with
  colours 1 and 2 of the palette under it (text where the art is transparent takes palette 1's). Choose any colours;
  they are your own art colours too. On Party the slots' text is over `party_slot.png`, where `party_art.png` is
  normally transparent, so it is printed in **`party_art.png`'s palette 1's colours 1 and 2** (the art's BG holds the
  text, over the frames); `party_slot.png`'s 1 and 2 are plain colours of its own. **One exception, the DexNav's
  info bar** (the second bar: the area, the chosen Pokémon's line, the chain) prints in **5 (letters) and 9
  (shadow)** of `dexnav_art.png`'s palette under it, your colours for that bar; every other text (the status bar's,
  "No Pokémon Found", Party's, Pocket's) is in 1 and 2.
- **3 to 12 are yours** (and 1 and 2, used as you like elsewhere): ten more colours.
- **Several palettes** (up to the table's number): the PNG's palette laid out in **blocks of 16** (indices 0-15
  palette 1, 16-31 palette 2, ...), each with the same slots (16, 32 and 48 transparent; 29-31, 45-47, 61-63 the
  theme's; 17-18, 33-34, 49-50 the text's). **Every 8×8 tile must use one block** (and transparent); the check names
  each tile that mixes two.
- **The game's own colours** never take your slots: the HP bars and a prestige level's gold letters and black
  shadow are drawn **over** the art in a palette of their own (`game_colours.png`: the party screen's HP bar in its own
  file's indices, its label's white 1, black 4, outline 13 and grey 14 and the fills 7-12, green, yellow and red, each
  a row and its darker row; 5 and 6 the prestige level's, the party list's (238, 172, 0) and (0, 0, 0); 2 and 3 a
  Repel's steps' yellow and red on Pocket, with 6 as their shadow), as are the icons, the ball, the arrows and the star. Their places are on the templates in orange: leave them plain or draw what may show around
  them.

## Tiles

The art is cut into 8×8 tiles. Identical tiles are stored once, and so are a tile's horizontal, vertical and both-way
flips and the same pattern in another palette; a fully transparent tile costs nothing. The **budget** is the number of
different tiles after that, so flat areas, repeats and mirrored halves are cheap. The budgets are what the touch
screen's 768 BG tiles leave each page after the bezel, the loading screen and the page's own text and icons (Home's
are smallest: the rings and the background picture keep their own). Over a budget, the check gives the count and where
the tiles past it first appear.

**The Map page's budget is shared** (the * above): `map_art.png`, `map_vignette.png` and the bottom layer (the land
mixed over the background) together have **580** tiles (the 620 before the page change's tiles, less the bezel's 40),
and the game gives each the tiles it actually has. 296, 140 and 144 are only default shares: any split passes while
the total fits. The check prints the bottom layer's tiles and colours and each piece and the total (2026-12-03, the
route lines in 12 and your vignette: `Map together: 263 (map_art.png) + 59 (map_vignette.png) + 110 (map_land.png over
map_bg.png) = 432 of 580 tiles; 148 left`; the bottom layer 4 colours), says when a piece is past its default share, and refuses only a
total over 580. The editor's C-Gear page shows the same lines for the Map's targets.

## The pages

The templates (`templates/`, below) show every place at 1:1; the numbers here are theirs. Text is the game's small
font, lines 10 pixels apart; each text place is its canvas (the cells the game redraws) with where the letters go.

**Every page**

1. The status bar's place, y 0-23 (the art's own; draw any shape).
2. The time, a canvas x 32-79, y 8-23: letters y 9-18, **centred** in the slot that "23:20" fills (letters x 40-61):
   "23:20" there, "9:05" at 42-58, "1:32" at 43-58 (the hour unpadded in 24 hours too; 12 hours 1 to 12 with no AM
   or PM; Home's edit mode switches, 20 below).
3. The date ("Nov 30"), a canvas x 184-231, y 8-23: letters from x 190, y 9-18. The time's and the date's letters
   are your colour 1 (white), or the theme's highlight, **13**, when the player chooses it (Home's edit mode, 21
   below); the shadow stays 2 either way, so keep 13 readable on the bar under the text too.
   Under the date the game draws the **battery** (2026-12-06), y 20-21, its group 11 pixels wide **centred under the
   date's letters** (x 196-206 under "Dec 6"): on a DSi three dots of 3×2 pixels, 1 apart; on a DS two bars of 5×2
   (the DS only tells full or low). They are lit from the left in **the letters' colour** (your 1, or 13 when the
   player chooses the highlighted date), the others in **2**; at its lowest the first dot or bar is **red, colour 10**
   and the rest are empty. Colour 10 (and 11) is otherwise unused in every page's art, so the arts in this folder
   (home, dexnav, party, pocket, map and loading) have **index 10 set to red (232, 56, 56)**: **set index 10 to your
   red in your Aseprite palette** too, or the next import of your art takes the warning's colour back to what your
   palette has there. Keep y 20-21 there plain enough for them.
4. The tab bar's place, y 168-191: draw this page's tab lit and the others not.
5-9. The tabs' touch areas, y 168-191, from the left: Map x 24-58, DexNav x 59-90, Home x 91-164 (from y 167, the
   raised tab), Party x 165-196 and Pocket x 197-231. They follow your tab bar's separators (x 59, 90, 165 and
   196); the outer two start where your outer tabs' slanted edges are at the bar's middle. If you move the
   separators, say so and the touch areas move.

The bezel covers the corners (x 0-32 at y 0 narrowing to x 0-13 at y 23, the same mirrored on the right and upside
down at the bottom) and the screen's edge at y 40-55 and 136-151 (`templates/bezel.png`); your art under its opaque
pixels never shows.

**Home** (`home_art.png`)

10-12. The season, time of day and weather icons, sprites 32×16 at (79, 4), (112, 4) and (145, 4) (the same on
    every page).
13-14. Up the right side, the edit and help (pictures) buttons, round (19 across), centred at (236, 70) and
    (240, 96): each on the rings' outer circle where it passes under it (the circle's middle (127.5, 95.5), radius
    112). Touch areas: radius 10 round each.
15. The **save** button, at the left side's bottom, (19, 121) (on the right until 2026-12-02; its own icon moved
    with it).
16. In the edit mode only, the status icons' part of the status bar (x 79-176, y 0-23) changes the markers' shapes,
    as the C-Gear's title strip did.
17-18. Up the left side, mirroring the right ones on the same circle: the **trainer card** at (19, 70) and the
    **Xtransceiver** button at (15, 96) (opens the Xtransceiver as its registered use in the Y menu does, dimmed while
    the player hasn't it or can't use it here; the follower's switch until 2026-12-07, which the Party page's FOLLOW
    and RECALL replace).
19. The **options** button, at the right side's bottom, (236, 121) (on the left until 2026-12-02).
    Every button is a **16×16 icon** centred on the buttons' circle (its top left at the button's x - 8, y - 8: the
    trainer card (11, 62), the Xtransceiver (7, 88), the options (228, 113)), in the buttons' sprite colours (row 0 of
    `res/graphics/c_gear/14.pal`, the girl's `15.pal`: draw with 1-15, 0 clear); pressed, the game shows the same icon
    in the pressed row (darker), so there is nothing more to draw. Yours are in (`TrainerID.png`, `Xtransceiver.png`
    (2026-12-07; `Follower.png` before), `Settings.png`); the editor's **Graphics & Palettes → C-Gear** imports any of the six (below).
20. In the edit mode only, the time's part of the status bar (x 24-78, y 0-23) switches the time between 24 and 12
    hours, on every page; saved.
21. In the edit mode only, the date's part (x 177-231, y 0-23) switches the time's and the date's letters between
    white (your colour 1) and the theme's highlight (13), on every page; saved. Outside the edit mode the status bar
    does nothing.

Home's art goes over the background picture, which goes over the C-Gear's rings: wherever your art is transparent,
the picture shows (blended over the rings, as always) and where there is no picture the rings; any shape works, to
the pixel. Your art shows in its own colours whatever the picture (the picture never blends over it). The
markers can't be dragged under the bars' rows.

**DexNav** (`dexnav_art.png`)

10. The status icons, drawn over the art (orange, x 72-183, y 0-23; the icons at x 79, 112 and 145, y 4).
13. The info bar's place, y 24-47.
14. Its text, a canvas x 16-239, y 32-47, letters y 33-42, in your colours **5 and 9** (above): the area's name from
    x 19; on the right, ending at x 236,
    the chosen Pokémon's name, share ("27.7%") and levels ("Lv. 11 - 17"), or with none chosen the chain ("Chain:
    Caterpie ×12"). The area's name is left out while it would meet the right-hand text.
15. The chosen Pokémon's ball, 16×16 at y 29 (centred on the bar, y 26-46), in whole cells left of its name (its x
    follows the name).
16. The 6×3 icons, 32×32 each, 36 apart across and 32 down from (20, 48), sprites; the cursor (`dexnav_marks.png`)
    behind the chosen one, **blended over the grid** as Party's frames are (13/16 of the cursor plus all of the grid),
    the icons solid.
17-18. The arrows, 8×16 at (0, 80) and (248, 80), when the method has more than 18 Pokémon.
19. The method bar's place, y 144-167.
20. The area's method icons, 32×16 at y 148, 40 apart, the icons and the star centred across the screen to the
    8-pixel grid (each icon on whole cells): x 40, 80, 120, 160 with all four, 56, 96, 136 with three, 80, 120 with
    two, 96 with one (three and one are 4 pixels left of the exact middle, which would split cells). The methods not
    shown are their grey copies, 8 steps (of 31) darker than the Pokédex's so they read on a light bar.
21. The star, 16×16 at y 148 after the last method (x 200, 176, 160 or 136). The touch areas are the icons (32 wide,
    y 144-167) and the star (24 wide from 4 left of it); touching the chosen Pokémon's name opens its Pokédex page.
22. With no Pokémon here by any method (most towns): "No Pokémon Found" centred in the grid's area (a canvas x
    80-175, y 88-103, letters y 93-102, colours 1 and 2), and no method icons and no star.

**Party** (`party_art.png`, the frame in `party_slot.png`)

10-12. The status icons, sprites, as on Home.
13. A slot, 104×40, the left column's at x 24, y 33, 73 and 113 and the right column's **8 lower** at x 128, y 41,
    81 and 121, as the party screen staggers its plates (2026-12-06; only as many as the party has; the whole block
    centred down between your bars, the status bar's art to y 25 and the tab bar's from y 169: the hexagons y 34-159,
    8 rows clear above and 9 below; the stagger is a whole cell, so one scroll of the frames' layer, 1 pixel, serves
    both columns, and the text and bars are placed to the pixel): its frame is `party_slot.png`'s first (blended over
    the grid; anything solid in `party_art.png`), the same piece at every slot, put only where the party has a
    Pokémon; the whole slot is its touch area (it selects the Pokémon).
14. The Pokémon's icon, a sprite 32×32, its art centred at the slot's (19, 13) (since round 5 of 2026-12-07; 20
    and 22 before).
15. The nickname, letters from the slot's (41, 7) (its canvas the cells under them: x 64-127, y 40-55, 80-95 and
    120-135 on the left; x 168-231, y 48-63, 88-103 and 128-143 on the right).
16. The line: "Lv.22" from the slot's (14, 27) in the party screen's bold level font and the game's white (since
    2026-12-07, on the bezel's BG; its canvas from the slot's x 8, 48 wide), the HP ("53/77") right-aligned to its x 92,
    2 short of the HP bar's end (both 2 pixels left since round 6, centred in the slot) (canvas x 40-119, y 56-71,
    96-111 and 136-151 on the left; x 144-223, y 64-79, 104-119 and 144-159 on the right).
17. The HP bar, the party screen's (2026-12-07): the "HP" label from the slot's (29, 16), then a 50×4 outline round
    a 48×2 fill from (45, 19), 65×7 in all, in the game's colours. Its right end is at x 93, 4 pixels inside the
    hexagon's inner edge: leave the slot's inside clear there.
18. A prestige level ("Lv.107"), in the game's gold over the line's left (the slot's x 14-49); the line leaves that
    place empty then.
18b. A status condition (poison, burn, paralysis, sleep, freeze, or fainted at 0 HP) shows the party list's badge,
    32×8 at the slot's (14, 28), in place of the level (prestige or not), as the party screen does; the HP stays.
18c. The held item's mark (the party list's: a capsule for an item, an envelope for mail), a sprite 10 right of and
    6 below the icon's sprite (2 right and 2 up of where the party list puts it, since 2026-12-07, off the "Lv"), in
    front of the icon.
19. **The menu** (2026-12-05), when a Pokémon is touched: `party_menu.png`'s buttons edge to edge in **one column
    over the other column's slots** (a Pokémon on the left has its buttons at x 136-199, one on the right at x
    56-119: a cell nearer the selected Pokémon than the other column's slots' centres, since 2026-12-06), centred down
    on the slots (16 rows a button from y 96 less 8 a button; 8 buttons, the most, y 32-159), with no panel: their
    clear pixels show the faded slots under them. In the party screen's order: SUMMARY, POKéDEX (when the species is
    in the Pokédex), RESTORE (when it needs it), FIELD MOVES (when it has a field move), SWITCH, RECALL on the follower
    or FOLLOW on another that can follow (2026-12-07), ITEM (MAIL for mail); an egg's SUMMARY and SWITCH.
    FIELD MOVES swaps the column for the field moves by name and CANCEL (back), ITEM for GIVE, TAKE and CANCEL (mail's
    READ and CANCEL). The selected Pokémon's icon is 2 right and 3 down and jumps 6 up every 10 frames, as on the party
    screen (not with a status condition). Touching another Pokémon beside the buttons selects it (the column moves to
    the other side when it is in the other column); touching the selected one again, anything that isn't a button or a
    Pokémon, or B (in a submenu: back to the Pokémon's menu) ends the selection; the tabs wait while it is open.

**Pocket** (`pocket_art.png`, the pieces in `pocket_marks.png`) The Free Space is also the player's way to keep an item from Party's RESTORE (2026-12-07), which never uses an item there.

The bag's Free Space, every item in the bag's order (by name, as its "All" shows them). Each item is its icon on a
hexagon from `pocket_marks.png`: the **wide** one (64×32) with its count ("x999", a plain x as the bag's) for an item the bag stacks, the
**short** one (40×32) for a key item, a TM or an HM. The page puts them in up to **three rows**, as many in a row as
fit in the 240 pixels between the arrows, **edge to edge** (no gap across or down: draw the spacing you want inside
the hexagons, as clear pixels round them), each row centred across the screen and the block of rows centred down
between your status bar (opaque to y 25) and the pockets' buttons (from y 144), **to the pixel**. With more than fit,
the arrows page through them.

How the centring works: the hexagons are 8×8 tiles on a layer of their own. Down, the block's top is 37, 53 or 69 for
three, two or one rows, always 5 pixels under the 8×8 grid, so the layer is moved 5 pixels down. Across, a row's width
is a sum of 64s and 40s, so its left edge is on the grid or 4 pixels right of it (with an odd number of short
hexagons); for those rows the build makes copies of your hexagons 4 pixels right, and where two of them meet it makes
the tile that holds both halves, from your pixels. So whatever you draw inside the pieces (the spacing, the edges)
shows the same in every row, and the copies cost a few of the marks' tiles (yours, with the copies and the meeting cells' lit versions, 11 of 88).

**The X focus's highlights on Pocket.** A highlighted item's hexagon shows `pocket_marks.png`'s **hover look** at
once and fades to its normal look and back, 64 frames a cycle; a pressed item's (and one chosen with A) shows its **tap look**
(2026-12-07, below, "`pocket_marks.png`"). A highlighted
pocket's icon in the bar (and a touched one, for a moment before its bag opens) shows its cells in a copy of the bar's
palette with only the icon's colours changed (2026-12-07, your choice): the icon's dark grey **5** and **6** (the
Free Space icon's top and bottom bands) in the art's white, **1**; the medium grey **9** round it (and in the Free
Space icon's lines) in the art's light grey, **7**. The bar's grey **8** and its lines **2** and **7** keep their
colours, so only the icon lights up. So draw the bar's icons in 5, 6 and 9 over the grey 8 (9 for the lines and edges),
each within its own cells of the
bar's three tile rows (y 144-167): columns **5-7, 9-10, 13-14, 17-18, 21-22 and 24-25** (pixels x 40-63, 72-87,
104-119, 136-151, 168-183, 192-207); the build checks it (an icon's colour outside its cells wouldn't change with
it). Anything else in those cells must not be in 5, 6 or 9, or it lights up with the icon: the Pocket tab's corner,
which reaches one pixel up into the Free Space icon's cells at (196, 167), was 5 and turned white with that icon's
highlight, so you redrew it in the dark grey 3 (2026-12-07); colours other than 5, 6 and 9 keep theirs there. The Items icon has one edge pixel at x 47 and Medicine one at x 79, in the
cell before; those cells are part of their icons' (three and two cells), which no longer shows since the grey stays.

10. The status icons, drawn over the art (orange, x 72-183, y 0-23), as on DexNav.
11. The items' area, y 26-143: three rows at y 37, 69 and 101 (two at 53 and 85, one at 69); a row of 232 pixels
    (three wide, one short) from x 12, of 240 (six short) from x 8.
12. A wide hexagon, 64×32 (the template shows the mockup's twelve items as the page lays them out).
13. The item's icon, a sprite: its art (the icon's upper-left 24×24) at the hexagon's (8, 4), so in the middle of the
    short one and at the left of the wide one.
14. The count, "x999" from the wide hexagon's x 34, letters y 13-22 (its canvas the 4×2 tiles from the one under
    the text's first pixel, wherever the hexagon is; the art's colours
    1 and 2, from `pocket_art.png`'s palette 1 where the art is transparent). A Repel's count is its **steps left**
    while one lasts: in the art's colours above 50, in the game's yellow at 50 or fewer and red at 20 or fewer
    (`game_colours.png`'s 2 and 3, with 6 as their shadow).
15. A short hexagon, 40×32.
17-18. The arrows (`pocket_marks.png`'s), 8×16 at (0, 80) and (248, 80), with more than one page; touch x 0-7 and
    248-255, y 64-111.
19-24. The bag's pockets' buttons, your art's bar at y 144-167 (no separators: their edges are halfway between your
    icons, the outer ones at the bar's slanted ends): Items x 24-66, Medicine 67-95, TMs & HMs 96-126, Berries
    127-157, Key Items 158-187 and Free Space 188-231; each opens the bag on its pocket. If you move the icons, say
    so and the edges move (`sPocketButtonEdges` in `src/paperwhite2/ov084/paperwhite2_cgear_pocket.c`).

25. With the Free Space empty: "No items in Free Space." and "Move items there in the Bag for quick use." centred
    in the items' area, letters y 76-92 (lines 10 apart; a canvas x 8-247, y 72-95, colours 1 and 2), gone as soon as
    there is an item.

Touching an item uses it: a key item the Y button can register does what Y does with it (the Bicycle, the Dowsing
MCHN, the rods, the Exp. Share, the DexNav, the Town Map, the Xtransceiver, the Medal Box...); a Repel, an Escape
Rope or Honey is used as the bag uses it; medicine, berries, TMs, HMs, evolution stones and the like open the party
screen to choose a Pokémon; anything else opens the bag with the cursor on it.

**Map** (`map_art.png` over `map_vignette.png`, blended over the bottom layer: `map_land.png` mixed over `map_bg.png`;
the sprites in `map_marks.png`, `map_buttons.png` and `map_roamers.png`)

Unova as your map: your art (`map_art.png`: the bars, the route lines and every place's circle in its **unvisited**
look) over Home's **vignette** (`map_vignette.png`: the rings and the dark corners), blended over the page's **still
bottom layer** (Map has no scrolling grid): your land and sea (`map_land.png`) over the scanlines (`map_bg.png`), mixed
into one picture when it builds; and over them the game's sprites, each at its place's **anchor** (`map_anchors.json`,
below). Where the art is opaque over a whole cell, the vignette's and the bottom layer's cells are left out when they
pack, so the bars cost them no tiles.

**The bottom layer**: the build mixes the land over the background as the DS blended them until 2026-12-03, 14/16 of
the land plus 4/16 of the background, each channel in 5 bits rounded down (`MAP_LAND_MIX` in
`tools/paperwhite2/cgear_pages.py`): the land shows exactly as drawn between the scanlines and a step lighter on them
(`c-gear-templates/screenshots/map_current.png`; the build's bottom layer matches it to the pixel). A transparent land
pixel shows the background unmixed. Because the mix is made when it builds, the land and the background **can't use the
theme's colours 13-15** (the check refuses them), and the bottom layer has **one palette of at most 12 colours** (1-12;
the page fills 13-15 with the theme): past 12, the least used colours are shown as their nearest, and the check says
which. Your land (2 colours) over the scanlines (2) makes 4. Keep drawing `C-Gear-Map-bkg.png` as the land alone; you
may replace the scanlines too (`map_bg.png`, below).

**The vignette** is yours since 2026-12-03 18:49 (`C-Gear-Map-vignette.png`: the bars' rows dark and the sides shaded,
left and right in two different shades on purpose, as drawn), 59 tiles (the cells under the art's opaque bars are left
out when it packs). Before it, version B of the 2026-12-03 experiment, the user's pick: Home's own (`res/graphics/c_gear/12.nscr`
over `08.png`, `04.pal`'s row 3; its clear 0 and its colour 14, both (16, 16, 16), moved to 4, since the page fills
13-15 with the theme), on the layer the land was on, **blended over the bottom layer at 8/16 + 8/16**
(`MAP_VIGNETTE_EVA` and `MAP_VIGNETTE_EVB` in `src/paperwhite2/ov082/paperwhite2_cgear_pages.c`; the editor's preview
uses the same, `MAP_VIGNETTE_BLEND` in `tools/paperwhite2/cgear_import.py`): the rings show through the land and the
corners darken (`c-gear-templates/screenshots/map_b88.png`). `cgear_templates.py map-vignette` writes Home's again (not
over a changed one without `--force`); draw your own as `C-Gear-Map-vignette.png` if you like, every pixel drawn (index
0 shows the bottom layer unblended), 13-15 the theme's. To try another mix, change the two numbers and build.

**The routes' lines light up once you've been there.** Draw every route's line in **index 12** of the art's first
palette, and nothing else in 12 (give 12 the circles' colour, 6, so the map looks the same; your 2026-12-03 map does,
(82, 90, 106)). Dotted cave lines and anything else that shouldn't light stay in other indices. Once the player has been
on a route (any zone whose town map place is that route, entered by walking, surfing, flying or a warp), its line's
pixels show in the theme's **highlight** (13, the visited fills' middle) on the Map: the page shows that route's cells
in a second palette, a copy of the art's with 12 in the highlight, so the circles (6) and shadows in the same cells
don't change. The colour follows the bezel's as the fills do. The save records the routes visited (town map type 1:
Routes 1-23, the five bridges, the Desert Resort, Undella Bay and the Marine Tube, 30; existing saves start with none)
and the places with no arrival flag (for the connectors, below); the towns' and landmarks' arrival flags are the
game's own.

**Which pixels are whose** (`tools/paperwhite2/cgear_routes.py`, run by the build): each route's anchor
(`map_anchors.json`, a point on its line) is moved to the nearest index 12 pixel within 8, and the lines are filled from
all of them at once, 8-connected, each pixel to the route nearest along the line: a line between two circles belongs to
its one route (12 stops at the circles), and where two routes' lines join with no circle between them they split
halfway. A route's **cells** are the 8×8 cells its pixels touch; a cell two routes share lights when either is visited.
**`templates/map_routes_check.png`** (and `c-gear-templates/map_routes_check.png`) shows the result 3 times as large:
each route's pixels in a colour of its own with its name at its anchor (R1-R23; SKYAB, DRIFD, TUBEB, VILLB, MARVB the
bridges; DESER, UNDEB, MARIT), its cells outlined in a lighter shade, pixels no route takes in **red**, and every
anchor as a white pixel. `cgear_routes.py check` lists the same: each route's pixels and cells, the anchors with no
line within 8, the connectors (below) and the groups of unclaimed pixels. **`map_routes.json`** changes a route's cells
by hand: `{"routes": {"ZONE_ROUTE_4": {"add": [[15, 13]], "remove": [[15, 15]]}}}` (cells as x 0-31, y 0-23: a pixel's
x and y divided by 8; its schema says the same); the build applies it, and the check image shows the result.

**Connectors** (2026-12-04): a piece of index 12 line that no route's fill reaches (it runs between two circles with no
route's anchor on it) lights once the places at **both** its ends are visited. The build finds the ends: the circles
the piece comes within 2 pixels of (the circles' indices 5 and 6, each circle the place whose anchor is nearest its
middle), or a route line it touches, the two nearest. A town or landmark is visited by its town map arrival flag (as
its visited fill), a route by the save's visited routes, and a place with no arrival flag (the caves, Reversal
Mountain, Clay Tunnel, Anville Town...) by the save's visited places, which records every such place entered (30, in the
World Trade block after the routes; existing saves start with none). On your 2026-12-03 map: the **Pokémon League and
Victory Road** (8 pixels), **Lentimas Town and Reversal Mountain** (18), **Reversal Mountain and Undella Town** (14),
and **Nimbasa City and Join Avenue** (4, above Join Avenue); nothing is left unclaimed (your map of 2026-12-05 18:48
dropped the stray pixel at (76, 94) under Clay Tunnel, and with it the Driftveil City and Clay Tunnel connector; Clay
Tunnel's visit is still recorded, for its marker). A connector lights its cells as a route does, so a cell it shares
with a route lights with either (Join Avenue's holds the end of the Desert Resort's line).
The check image shows each connector in a pale colour of its own, its cells outlined in it and both ends' names under
it (POKEL+VICTR...); unclaimed pixels (red) are only a piece with fewer than two ends found. `map_routes.json`'s
**`connectors`** give one by hand, its cells and its two ends by zone, replacing a found one that has any of those
cells: `{"connectors": [{"cells": [[20, 4], [20, 5]], "ends": ["ZONE_POKEMON_LEAGUE", "ZONE_VICTORY_ROAD"]}]}`.

10-12. The status icons, sprites, as on Party.
13. The map's area, y 24-167.
14. The **Fly button**, a round side button like Home's (Home's circle with `map_buttons.png`'s 16×16 icon, in Home's
    buttons' colours, the boy's or the girl's), its middle at Home's Trainer Card's place **(19, 70)**, its touch area
    the circle (radius 10): shown only where Fly can be used (not indoors, in caves, the Entralink or where the story
    stops it: the game's own check) and only when the Fly HM is in the bag and a party Pokémon can learn Fly (it
    needn't know it). Touching it starts the **fly mode**: the button shows **pressed** (Home's pressed colours, as a
    Home button while it is held), the roamers' icons hide and the visited places' fills **pulse** (towards the
    theme's highlight, 13, and back, about once a second); touching a pulsing place flies there with the game's Fly
    (the town map's landing place), and the C-Gear is back on Map after it lands. Touching the button again ends the
    fly mode. The minor places' markers (18) stay as they are in the fly mode, still, and touching one does nothing:
    they aren't places to fly to.
15. A **visited fill** over each place you can fly to once you've been there (the towns and cities in big circles,
    the PWT, Pokéstar Studios, Join Avenue, Victory Road and the Unity Tower in small ones): 16×16 centred on a big
    circle (its pixel (7, 7) on the anchor), 8×8 on a small one ((3, 3)). Every circle of the art is in its unvisited
    look; the fill is what visiting adds. A visited **route's line** lights in the same highlight (above).
16. The **player marker** (the town map's own "you are here", in the theme's colours 13-15 so it follows the bezel's
    colour), 16×24, its point (7, 23) on the anchor of the player's place: the route or town, and indoors, in caves and
    gates the place the town map shows (the building's town). It bobs as the town map's does.
17. A **roamer's icon**, its cell of `map_roamers.png` (16×16 or 8×8), the cell's middle ((7, 7) or (3, 3)) on its
    route's anchor: only roaming roamers (released; not caught, not knocked out); two never share a route.
18. A **minor place's marker** (2026-12-04) on each other place you've been in: the dots that are neither towns, fly
    places nor routes (the caves, forests, towers, Anville Town, the Entralink, the P2 Laboratory..., and N's Castle,
    the Plasma Frigate and the Abyssal Ruins once the town map shows them: 30), 8×8, its pixel (3, 3) on the anchor.
    None of them has an arrival flag, so the save's visited places say whether you've been there (the same record the
    connectors read; existing saves start with none, so a place shows its marker once you next enter it). It's drawn
    in the marks' own colours: it doesn't pulse in the fly mode and stays shown there (the roamers hide).

The page is read again every half second: the marker follows a zone change, the icons a roamer's move. (A Local mode,
the area round the player, was planned and dropped on 2026-12-04: not useful enough, and it would make small areas
trivial.)

**`map_marks.png`** (128×48, one palette, **13-15 the theme's**: the bezel's colours, as in the art; 0 clear), each
sprite at its place in the sheet (`templates/map_marks_layout.png`):

| Sprite | In the sheet | Size | On the screen |
| --- | --- | --- | --- |
| *Unused:* the old Fly button | (0, 0) | 32×24 | (the button is round now: `map_buttons.png`) |
| *Unused:* its fly mode look | (32, 0) | 32×24 | |
| Player marker | (64, 0) | 16×24 | its pixel (7, 23) on the anchor |
| Visited fill, big circle | (80, 0) | 16×16 | its pixel (7, 7) on the anchor (the big circles are 11 across) |
| Visited fill, small circle | (96, 0) | 8×8 | its pixel (3, 3) on the anchor (the small circles are 5 across) |
| Minor place's marker | (96, 8) | 8×8 | its pixel (3, 3) on the anchor (the minor places' dots are 5 across) |
| *Unused:* rows 24-47 | (0, 24) | 128×24 | (your drawings of the dropped Local/Regional toggle are still there; not read) |

x 104-127 of the first rows and all of rows 24-47 are unused, as are the old Fly button's two places (the layout's boxes
1, 2 and 7): draw there freely, the game doesn't read them. A sheet 128×24 (the first layout) is still taken; the
editor's import makes it 48 high. The fills are yours (2026-12-03: a white ring round the theme's highlight); the
marker is the town map's, recoloured: its body 13, its shading 14 and 15, its outline 2, its shine 1. A fill pulses in
the fly mode by its colours mixing towards 13 and back, so the parts of a fill drawn in 13 itself (the middle of yours)
don't seem to pulse: its ring does. The minor places' marker is yours (2026-12-04, a lighter take on the small fill:
index 8's outline round index 6), drawn in the marks' palette as it is, never pulsing. Save the sheet as an
**indexed** PNG for the editor (yours of 2026-12-03 and 2026-12-04 came as RGBA, `map_marks_guide.png`, and were
converted to the marks' palette, every colour matching).

**`map_buttons.png`** (16×16, in Home's buttons' palette row 0, `res/graphics/c_gear/14.pal`; 0 clear;
`templates/map_buttons_layout.png`): the Map's round **Fly button's icon**. (Until 2026-12-04 it was 48×16 with a
Local/Regional toggle's Local and Regional icons beside it; the toggle was dropped, and those icons with it: your own
`Local.png` and `Region.png` are untouched.) The build puts it on Home's button circle (the icon at the circle's (8, 8)) in the buttons' colours,
normal and pressed, for the boy (14.pal rows 0 and 1) and the girl (15.pal), as Home's side buttons are; an icon colour
in 13-15 is moved to a free entry, since the page fills 13-15 of every sprite palette with the theme. Import an icon in
the editor (**Side buttons → Map's Fly button**, files named `Fly.png` or `C-Gear-Map-fly.png`...): its colours are
matched to the buttons' row as Home's icons are. Your `Fly.png` of 2026-12-04 is installed (its colours were the row's
own, none approximated); to change it, import the new file the same way.

**`map_roamers.png`** (2026-12-04): **one cell for each trio**, left to right the **birds'** (Articuno, Zapdos,
Moltres), the **beasts'** (Raikou, Entei, Suicune) and the **forces of nature's** (Tornadus, Thundurus, Landorus), each
shape drawn in **index 1** and centred in its cell. The game's sheet is **24×8: three 8×8 cells**. The sheet's height
sets the cells' size, so **48×16 (16×16 cells)** works too, and a sheet with a cell for each roamer (**Articuno, Zapdos,
Moltres, Raikou, Entei, Suicune, Tornadus, Thundurus, Landorus** at 144×16 or 72×8, Landorus optional) is taken if
each roamer's `icon` in `res/paperwhite2/roamers/roamers.json` points it at its cell. The game puts each icon's cell middle on its route's anchor (an 8×8 cell
is centred where a 16×16 one is). The palette's entries 2-7 are the roamers' colours: **2** Zapdos and Raikou, **3**
Moltres and Entei, **4** Articuno and Suicune, **5** Tornadus, **6** Thundurus, **7** Landorus. Each roamer shows its
trio's cell with index 1 in its colour (the build makes a palette for each roamer from yours with its colour in 1).
**Every other index is shared**: an outline or shading in 8-15 looks the same on every roamer. Which roamer
takes which colour and which cell (its **shape**) is its `icon` in `roamers.json`, which the editor's **Roamers** page
edits with a preview. The check
warns of pixels in 2-7, which would show that one colour on every roamer. **Your `roamers.png` (64×32)** is taken as it
is: when its second row has the three 8×8 shapes (y 16-23, the bird at x 0-7, the beast at 8-15, the force of nature at
16-23, as of 2026-12-04), they are the icons and the old 16×16 silhouettes in the top row are ignored; with that row
empty, the old silhouettes are the icons, as before. The editor's import (**Map roamers**, `roamers.png`) cuts your file
to the 24×8 sheet in `res/`; the packer reads your 64×32 file too (`cgear_pages.py check --piece map_roamers`). The 8×8
shapes are installed (2026-12-04). Templates: `map_roamers_layout.png` (16×16 cells) and
`map_roamers_layout_8.png` (8×8).

**`map_anchors.json`**: each town map place's pixel on your map, by its zone (`"ZONE_ACCUMULA_TOWN": [ 215, 136 ]`):
the big circles' and small dots' middles, a route's point on its line. The first ones were the town map's places
scaled to your map and moved to the nearest circle, dot or line of `map_art.png` (all 85 found one). Move them in the
editor (**Graphics & Palettes → C-Gear → Map anchors**: drag a dot, or choose a place and type or nudge its x and y;
Save, Undo, Restore from the last commit) or by hand, then build. A place with no anchor shows nothing.

**Loading** (`loading.png`)

When a tab is touched, the page left hides its moving parts and shows `loading.png` **over the next page's art** in
one frame; the next page loads behind it (the top screen pauses a few frames while it loads, as before) and replaces
it, whole, in one frame. The bezel never leaves the screen. Draw "Loading..." (or anything) in the middle.

**Keep `loading.png` transparent over the status bar** (y 0-23): the next page's bar shows there, and the game
draws its contents on it as the page will: the time and the date into the art (2 and 3 on the page templates; an
opaque `loading.png` there covers them) and the season, time of day and weather icons over everything (x 72-183,
y 0-23: `loading.png`'s pixels in those cells don't show). So the status bar stays the same through the change, with
no blank frame (`templates/loading.png`, 4-6). The tab bar (y 168-191) is yours to choose: clear, the next page's
shows with its tab lit; drawn, yours shows (yours is a plain bar with no tab raised).

**What you control** (`templates/loading.png`): every pixel the bezel doesn't cover. Dark grey is the bezel's (yours
never shows there); white and pink are yours. In the pink pixels, the clear pixels of the cells the bezel shares
with the screen, your art is drawn **under** the bezel and shows through it. Where `loading.png` is transparent:

- in a white cell, the next page's art shows (its bars, with its tab lit), and where that is clear too the backdrop
  (dark grey, (16, 16, 16));
- in a pink cell where `loading.png` has any opaque pixel, its transparent pixels show the backdrop, not the art
  (the cell holds your tile in place of the art's); where the whole cell is transparent, the art shows as elsewhere.

So to hide the next page's middle completely, make `loading.png` opaque there (a flat colour costs one tile). Two
palettes, the theme's slots as above, no text slots, 82 tiles (its characters, with the status bar's time, date and
icons, are the ones no page touches while it loads: the last 148 of the 768).

88 tiles came from Party's art (135 to 85), and 6 of them went to the status icons when they moved a pixel apart
(2026-12-01: 82): yours, `C-Gear-Loading.png`, is 81 (56 of them the tab bar), 1 to spare. Draw for the budget: a grid with a period of **8 or 16** (one with a period of 6 doesn't line up with the tiles
and makes most of them different), shading only at the edges, and a spinner that is small (16×16 or 24×24) or
symmetric (mirrored quarters are stored once). (The first `C-Gear-Load.png` was 205 tiles; what more would take:
`docs/paperwhite2/design/cgear.md`, "The loading screen's budget".)

## The other pieces

### `berry_page.png`: the berry page's art (2026-12-17)

The berry page is the touch screen while the interaction menu's berry list (Feed) is open
(`docs/paperwhite2/plugins.md`, "The C-Gear's berry page"): the loading screen with its grid in the middle, the page's
own status bar, and over the grid the berry's name, count, Likes/Dislikes, chart and description. `berry_page.png` is
an optional frame for that text, drawn over the grid and under the text; it is transparent as it comes, so the page
looks as before. `templates/berry_page.png` has the boxes, numbered:

| # | Place (x, y) | What |
| --- | --- | --- |
| 1, 2 | y 0-23, y 168-191 | the status bar (the page's own) and the tab bar (`loading.png`'s): keep clear |
| 3 | 16-239, 32-167 | where the art may draw; everything else clear |
| 4 | 136-215, 48-119 | the chart's cells: keep clear (the chart has its own colours; its centre (176, 82), radius 32) |
| 5 | 24-135, 38-53 | the berry's name, the field's font |
| 6 | 24-63, 56-67 | its count (x1 to x999) |
| 7 | 24-135, 84-109 | Likes and Dislikes |
| 8 | 24-231, 132-165 | the description, up to three lines |
| 9-13 | Spicy 150-201, 38-49; Dry 210-239, 66-77; Sweet 193-239, 110-121; Bitter 104-159, 110-121; Sour 100-142, 66-77 | the chart's labels |

The text's boxes hold the longest text seen, with a margin. The rules, which the build checks:

- **Palettes:** 1 or 2 (the berry page shows them in BG rows 1 and 2). In each, 0 is clear (the grid shows), **1 and 2
  are the text's** letters and shadow and **3 and 4 the grid's** line and background: the game puts the loading
  screen's colours there whatever the file has (drawing in 3 and 4 draws in the grid's own colours), so the art's own
  colours are **5-12**, and 13-15 are the theme's.
- **Tiles: 96 different cells at most, as the game draws them over the grid** (`BERRY_PAGE_BUDGET` in
  `tools/paperwhite2/cgear_pages.py`): the same cell twice counts once, so straight edges and flat fills are cheap,
  but a cell and its mirror image count apart (the grid under them isn't mirrored). They share the characters the page
  shown lends with the chart (44) and the berry's text and shape (about 240 at most): the Map page at its default
  budgets leaves 412.
- **What draws over what:** the grid, your art, then the chart (in its box) and the text in white with a dark shadow
  (keep the art behind the text dark enough to read it); the bezel over everything at the edges.

### `map_bg.png`

The Map page's background, 256×192, under the land in the bottom layer: the build mixes the land over it (14/16 of the
land, 4/16 of it), so it shows faintly through the land. It doesn't move. One palette (index 0 is the backdrop's
colour, so draw every pixel; **no theme colours**, 13-15, since the mix is made when it builds). Draw it as you like
within the Map's shared budget and the bottom layer's 12 colours (above); import it in the editor as
`C-Gear-Map-bg.png` or `map_bg.png` (`C-Gear-Map-bkg.png` is the land, `C-Gear-Map-vignette.png` the vignette).

The placeholder is the grid's background colour (index 8, (16, 24, 32)) with a **horizontal scanline every 2 pixels**
in the grid's brighter, major lines' colour (index 5, (49, 57, 65); `MAP_BG_SCANLINE_COLOUR`, the user's pick: the
fainter minor lines' index 7 vanishes under the land), on each period's last row, no vertical lines: 1 tile, since the
pattern repeats in every cell. `tools/paperwhite2/cgear_templates.py map-bg --period 4` writes it with a scanline every 4 pixels
(`MAP_BG_SCANLINE_PERIOD` is the default; a period that divides 8 keeps it to 1 tile); it won't replace a drawn
`map_bg.png` without `--force`.

### `grid.png`

The lowest layer of DexNav, Party and Pocket, seen wherever their art is transparent. It **scrolls** 1 pixel right and down
every 4 frames and wraps, so it must **tile seamlessly** with a period that divides 256 (8, 16, 32, 64, 128 or 256)
across and down. Keep it low in contrast under the icons.

### `dexnav_marks.png`

- **cursor** 32×32 at (0, 0): behind the chosen Pokémon's icon on the grid's cell; the icon is drawn over its middle,
  so keep the middle calm.
- **arrows** 8×16: left at (32, 0), right at (40, 0).
- **star** 16×16: **off** at (48, 0) (the area has the special method, not shown), **on** at (48, 16) (shown),
  **disabled** at (32, 16) (no special method here, or Dark Grass).
- x 40-47 of the bottom half is unused: leave it transparent.

### `party_menu.png`

The Party page's menu (two palettes: the first the button's, the second, if you use it, the pressed button's; 13-15
of each the theme's). **1 and 3 of each palette are the label's letters and shadow**, and the game fills them with the
page text's own colours (your art's 1 and 2: white letters, near-black shadow), so keep 1 and 3 (17 and 19) out of the
button's pixels; the build refuses a sheet that uses them. (Until 2026-12-06 the label printed in 1 and 2, which your
sheet, drawn from the party screen's button palette, had as a dark grey and the button's grey edge: the labels showed
grey.) It is drawn on the bezel's layer, solid, over the other column's slots.

- **button** 64×16 at (0, 0): every button is this piece with its label (the party screen's words, or a move's name)
  centred on it in the small font, the letters' box 3 pixels from its top (and 2 lower, the small font's drop).
  Buttons are put **edge to edge** down one column: the space between two is what you leave clear inside it.
- **button pressed** 64×16 at (0, 16): shown for a moment when it is touched. Drawn in the second palette (indices
  16-31), it shows in those colours; its label is white either way.
- There is **no panel** round the buttons (since 2026-12-05): the sheet is 64×32; an 88-wide sheet (the old one, with
  the panel's place at x 64-87) is cut to its left 64 by the import.

The widest labels in the small font: Sweet Scent 52 pixels, Soft-Boiled 51, FIELD MOVES 50 (the menu's own words:
POKéDEX 36, SUMMARY 35). Your button's fill is 54 pixels wide at its narrowest rows (x 5-58 of rows 3-4 and 11-12),
so every label fits, Sweet Scent with a pixel to spare each side.

The party screen has **no smaller button** of its own: its menu's buttons are the 104×24 hexagon of the menus' common
frame (`res/graphics/app_menu_common/032.png`, 3×3 tiles stretched across). `templates/party_menu_button_large.png` is
that button at its size, normal (indices 0-15, the party screen's colours) above chosen (16-31), to draw the small one
from. Its budget is 32 tiles (yours are 4; the labels take their own: a canvas of the cells each label's letters
cover).

### `pocket_marks.png`

One palette (the theme's slots as above; 1 and 2 are plain colours of its own here). The hexagons are on a layer of
their own **blended over the grid** as Party's frames are (13/16 of the hexagon plus all of the grid); the icons, the
counts and the arrows stay solid.

- **wide hexagon** 64×32 at (0, 0): an item with a count; the icon's art at its (8, 4), the count from its x 34.
- **short hexagon** 40×32 at (64, 0): a key item, TM or HM; the icon's art at its (8, 4).
- The hexagons are placed **edge to edge**, across and down, and centred to the pixel (above, "How the centring
  works"; the build adds their copies 4 pixels right): the space between two is whatever you leave clear inside
  them (yours keep 1 pixel clear at their sides and none at the top and bottom, so rows touch; the old
  placeholders kept 2 and 1).
- **arrows** 8×16: left at (104, 0), right at (112, 0).
- x 104-119 of y 16-31 is unused: leave it transparent.
- **The looks** (2026-12-07), the two hexagons again at the same x, each **the same shape recoloured** (as
  `party_slot.png`'s looks: every pixel drawn where the first row's is, and each index of the first row one index
  here; only the palette changes in the game, so the looks cost no tiles):
  - **hover** (y 32-63): the X focus's highlighted item; its hexagon shows this look from the first frame, then fades
    to the normal look and back, 64 frames a cycle, near this look most of it (as Home's highlighted side buttons; it
    began at the normal look until 2026-12-07);
  - **tap** (y 64-95): an item pressed by a touch, from the first frame until it is released (then it is used), and
    an item chosen with A, for 6 updates before it is used.
  - x 104-119 of these rows is unused: leave it transparent (the arrows have no looks). The theme's 13-15 follow the
    bezel in every look.
  - If an index takes two colours in a look (a pixel that should differ from the rest of its colour), the build gives
    that pixel an index of its own; it needs one unused index (of 1-12) for each, and one for each colour in the
    hexagons' first and last 4 columns (where two hexagons meet in a cell, the game keeps the unlit one's half as it
    is). Yours (2026-12-07 18:32, the stray pixel (55, 1) fixed and the bag icon cropped off, 128 wide): no pixel needs
    its own index; 2, 13 and 15 take 7-9.

## Templates

`templates/` (from `tools/paperwhite2/cgear_templates.py templates`, which also copies them with this README into
`c-gear-templates` in the folder the hack's build copies `paperwhite2.nds` to):

- `berry_page.png`: the berry page, its art's area, the chart's box and the text's boxes numbered as above
  ("`berry_page.png`: the berry page's art").
- `map_marks_layout.png`, `map_roamers_layout.png` (16×16 cells), `map_roamers_layout_8.png` (8×8 cells),
  `map_buttons_layout.png`: the Map's sprite sheets at 1:1, each sprite's box numbered as in the tables above (the
  roamers' cells 1-9, Articuno to Landorus).
- `map_routes_check.png`: the Map's routes and connectors as the build finds them on `map_art.png` (above, "The
  routes' lines").
- `party_menu_layout.png`: `party_menu.png` at 1:1, its button and the button pressed numbered;
- `pocket_marks_layout.png`: `pocket_marks.png` at 1:1, its hexagons, arrows and the hexagons' hover and tap looks
  numbered;
  `party_menu_button_large.png`: the party screen's own menu button (104×24), normal above chosen, to draw from.
- `home.png`, `dexnav.png`, `party.png`, `pocket.png`, `map.png`: each page at 1:1 on the 8×8 grid, the bezel's opaque area in dark grey, and
  every place boxed with its number: **red** the bars and frames the art is expected to have, **blue** the text the game
  prints into the art (its canvas), **orange** what the game draws over the art in its own colours, **green** sprites,
  **yellow** touch areas; on `party.png` the slots' red frames are `party_slot.png`'s.
- `loading.png`: the bars every page's art has (they show where the loading screen is clear), its middle, the
  bezel's opaque pixels in dark grey and in pink the bezel's cells' clear pixels, which the loading screen covers from
  under the bezel; everything but the dark grey is yours.
- `bezel.png`: the bezel itself, indexed in its own palette (the default blue skin's row; it uses indices 1-10 and
  12-14, 0 where it is clear). Put it on a layer of its own above your art as a guide.
- `bezel_cells.png`: the bezel over the bars' rows, the cells your art shares with it outlined in red.

`cgear_templates.py placeholders` writes the placeholders again: the grid and the game's colours, and a marks sheet,
`map_bg.png`, `map_vignette.png`, `map_buttons.png` or `party_menu.png` only when it is missing (the pages' art, the slot, the loading
screen and the marks are yours and stay).

`cgear_templates.py shift-anchors DX DY` moves every anchor of `map_anchors.json` by DX, DY (one line a place, held on
the screen): when you move the map's art, run it with the same move (2026-12-03: `shift-anchors -4 0`, the map 4 pixels
left), or move them in the editor's Map anchors.

## Exporting from Aseprite

1. **Sprite → Color Mode → Indexed**, with the palette laid out as above (one block of 16, or several).
2. Keep palette entry 0 as the transparent colour (Sprite → Properties: transparent colour index 0).
3. Hide the bezel guide layer (and any template layer), then **File → Export As...** a PNG of the exact size
   (256×192 for the pages and the loading screen). Aseprite writes an indexed PNG with its palette, which is what the
   check reads; only the indices matter, and each colour is rounded to the DS's 5 bits a channel.
4. Import it on the editor's **Graphics & Palettes → C-Gear** page (drop it there; the file's name chooses what it
   is, below), or check it with `cgear_pages.py check FILE --piece home_art`, then build.

## Importing in the editor

**Graphics & Palettes → C-Gear** takes your working files as they are and writes the files here: drop a PNG on the
page (or **Import PNG…**), and its name chooses the target (`C-Gear-Home.png`, `-DexNav`, `-Party`, `-Pocket`, `-Map`,
`-Map-bkg` (the land), `-Map-bg` (the background, or `map_bg.png`), `-Map-vignette` (or `map_vignette.png`), `-Loading`,
`dexnav_marks.png`, `pocket_marks.png`, `map_marks.png`, `roamers.png`, `grid.png`; the buttons `TrainerID.png`, `Xtransceiver.png`,
`Settings.png`, and names with edit, wallpaper or help, save or power; the Map's `C-Gear-Map-fly.png` or `fly.png`;
Home's markers' labels `Medals-label.png`, `map-label.png`, `pokedex-label.png`, `bag-label.png`, `party-label.png`
or `red-label.png` and the like; `party_menu.png` or `party_menu_layout.png`), which you can change. It does the steps by hand
before: **Party**'s working file has the slot's hexagon at x 24-127, y 32-71 and its three selected looks (the bright
flash below it, the pulse states right of the two), which become `party_slot.png`'s four frames and are cleared from
`party_art.png`; a **`pocket_marks.png` 128 or 160 wide** (96 high: the pieces and the two looks) is cut to its left 120
(it says what it left out); a
**button's icon** has its colours matched to the buttons' row. Then it runs the build's checks (above: the palettes'
blocks, the tiles' budgets; and warns of opaque pixels where the README asks for clear ones) and shows the page as the
touch screen will (over the grid or the rings, Party's slots blended, the Map's vignette blended over its land mixed
over its background, the Fly button, the bezel on top; for the Map's art, vignette, land and background the bottom
layer's tiles and colours and the shared budget's line; a button normal and pressed in the boy's and the girl's colours
and on Home or the Map). **Apply** writes the files, **Undo** writes back what they were, and
**Restore from the last commit** puts back the committed ones (a button: only its icon; a marker's label: only that
label, in every skin).

**Home marker labels** (2026-12-05): the label under each of Home's five markers (red the Pokédex, yellow the bag, blue
the party, green the Medal Box, purple the Town Map) is 48×16 (red) or 32×16, the same in all ten skins
(`res/graphics/c_gear/19-28.png`, `tools/paperwhite2/cgear_sprites.py label`). Its colours are matched to the label's
palette row (its own colours 9-15; 1-3 follow the ring the marker is on), the nearest named where one isn't there;
the preview shows the first skin's marker for each gender. `tools/paperwhite2/
cgear_import.py check TARGET --png PNG` does the same on the command line.

## How it is layered (every page the same)

The bezel's BG (top) holds the bezel, and on DexNav, Party and Pocket the icons and the game's colours; it also shows the
loading screen while the pages change (in the bezel's own cells the loading screen is on the art's BG, under the
bezel). The art's BG holds your page art with the text drawn into it. Under them: Home's background picture and
the rings with their vignette (one layer), the DexNav's cursor and
the grid, Party's `party_slot.png` frames (blended) and the grid, Pocket's hexagons (blended) and the grid, or the Map's vignette (blended) and its still bottom layer (the land mixed over the background); the Map's marks, round buttons and roamer icons are sprites. A BG cell (8×8) has one palette, so the game keeps its own colours in cells of their own: the method icons
are 40 apart so that each has whole cells, and the chosen Pokémon's ball has cells of its own.
