# The C-Gear: what can change, and the limits (research, 2026-10-31)

Research for the user's C-Gear redesign. What is done is in plugins.md, "C-Gear".
The C-Gear is complete, matching C, so every change
below is an `#ifdef PAPERWHITE2` edit of named code, not a binary patch. Not tested in game: everything here is read
from the source.

## How it is built

| Part | Where |
| --- | --- |
| The C-Gear's touch screen | `src/ov079/c_gear_sw.c` (overlay 79), loaded as the field's touch screen mode 0 (`src/ov036/field_subscreen.c`, `sFieldSubscreenDefs`) |
| Its art | `res/graphics/c_gear/` (`ARCID_C_GEAR`): BG tiles `08.png` with the screens `09`-`12.nscr` (`12` the concentric rings), palettes `04`/`05` (by gender), `06` and `07` the six color schemes of the rings and the background, `13`-`15` the lamps' and sprites' palettes; sprites: tiles `16.png` with cells and animations `17.ncer`/`18.nanr` (buttons, markers, clock) and `29`/`30`, and `19`-`28.png` the five built-in skins for each gender |
| The on/off question | `src/ov088/c_gear_power_onoff.c` (touch screen mode 9), from the power button |
| The question when a save loads | `src/ov162/startmenu.c`, `StartMenu_Continue` |
| Its saved settings | `include/save/c_gear_savedata.h`, `CGearSettings` (0x34 bytes): the ring colors, on/was on, the three markers' places (named `colors[3]`), the skin, a downloaded skin's CRC, and **0x25 unused bytes** |
| "On" | `GameData_IsCGearOn` (`GSYS_IsCGearOn`), set by the start menu's Yes or the power-on event (`src/ov012/event_cgear_poweron.c`) |

On screen, everything is a table in `c_gear_sw.c`:

- **The three native buttons are "markers"** (sprites), one each for infrared, wireless (the Xtransceiver) and online
  (Game Sync). In edit mode they drag between **42 fixed places on the rings** (`sMarkerPositions`: x, y and the
  ring, 0 the center to 4 the outermost), which the save keeps. What each starts is `sMarkerActions`.
- **The fixed buttons** are sprites with touch circles (`sActorData`, `sCGearSwButtonRects`): power (200, 180), help
  (215, 163) and edit (228, 144) at the bottom right, the survey (Research Radar, 35, 160) at the bottom left, the
  center (the C-Gear log, a box at the middle), a strip at the top over the title, which **already cycles the
  skins**, and **two circles at the top, the clock's (48, 22) and the battery's (208, 22), which can be touched but do
  nothing** (`TOUCH_CLOCK_LEFT` and `TOUCH_CLOCK_RIGHT` have no case).
- What a touch starts is `CGearSw_CheckEvent` and `CGearSw_EventMain`: one `case` per action, each making a game
  event.
- The rings' colors (six schemes each, and the background) are palettes the edit mode cycles; the skins are sprite
  tiles over them.

## The questions

**1. Can the native buttons (IR, Wireless, Online) start new actions?** Yes, and it's the easy part. Each marker's
action is one entry of `sMarkerActions`, and each action one `case` in `CGearSw_CheckEvent` and `CGearSw_EventMain`:
a new action is a new `case` that makes our event (open a hack app the way the DexNav opens, run a script, and so
on). The markers keep their dragging, their places on the rings and their saved positions. Their icons and the
lamps are sprite tiles in `16.png` (cells in `17.ncer`), so new icons are an edit of those tiles. The lamps blink by
the communication's state; without communication they'd be given steady patterns of our own (the five patterns are
code, `CGearSw_UpdatePatterns`).

**2. New buttons like the originals, in other colors, snapping to the same places?** Yes, with more work than 1.
`MARKER_COUNT` (3) sizes the actors, touch circles, lamps and the save's positions; raising it means:
- the actor and lamp arrays;
- each new marker's color, which is a lamp palette (`lampPalettes`, palette 13-15 members), so new colors are new
  palette rows;
- its icon in the sprite tiles;
- its saved place, which fits in the 0x25 unused bytes of `CGearSettings`.

They snap to the same 42 places (`CGearSw_FindMarkerPos` takes any marker). Limits:
- Sprite memory and the 42 places (the code keeps two markers from sharing one).
- The sprite cells, which need a Nitro editor (NitroPaint) or a small tool of ours, since the art converter does
  backgrounds only.
- Sprite palettes: there are 16, and the C-Gear uses some.

**3. Remove the Survey button and add buttons at the bottom left like the bottom right's?** Yes:
- **Removing it:** hide the radar sprite and drop its touch circle.
- **Adding buttons:** mirror the bottom right's, at about (56, 180), (41, 163) and (28, 144), as new sprites with
  their own animations (the bottom right's are animations 6-11, normal and pressed), touch circles and actions. Their
  art goes in `16.png` with new cells.
- **The corner's art:** the buttons are sprites over the background's corners, so the bottom left needs no background
  change unless its art should look different.

**4. Move the battery icon into the clock's circle?** Yes, as code: the battery is one sprite whose place is
`sActorData` (208, 22). Moving it is one coordinate. Whether it fits is the art's question: the clock's circle (radius
16) holds the four digits, so the battery would go beside or under them, maybe with smaller digits or a reshaped
circle in the background art (`09.nscr`).

**5. Make the right-hand circle a skin button?** Yes, and it's the easiest change: its touch circle already exists
(`TOUCH_CLOCK_RIGHT`, 208, 22, radius 16) and does nothing, so it needs one `case` that does what the title strip does
(`TOUCH_SKIN`: the next of the five skins, saved). The DS's own wireless icon there is drawn by the network library
(`GFL_NetSetIconScreen`), and it goes once the network does (7). The circle would then need an icon of its own
(sprite art).

**6. Can the screens those buttons open be repurposed?** Partly. Each is a whole app in its own overlay built around
networking, so the useful parts are their screens and menus rather than their logic:

| Button | Opens | Reuse |
| --- | --- | --- |
| Infrared | `CallIRC` → the IR battle menu (`src/ov036/ircbattlemenu.c`): a touch menu of choices | A hub menu: its list and buttons could launch our features |
| Wireless | The Xtransceiver (`src/ov198/comm_tvt_field.c`, then the video chat, overlay 257) | Little: it's built around the call and the camera |
| Online | Game Sync's menu (`src/ov199/gsync_menu.c`): three large touch buttons | A three-button menu for our apps, like the IR menu |
| Survey | The Research Radar (`src/ov310/`): a list, then a survey's bar and pie charts | A statistics screen, such as a Pokédex or encounter summary, its charts fed from game data |
| Center | The C-Gear log (`src/ov084/beacon_view*.c`, touch screen mode 4): a scrolling feed of passers-by's messages with icons | A news feed or journal: the feed's view, fed our own lines |
| Help | `src/ov200/cg_help.c`: pages of a title and text from a text bank | The easiest: an in-game manual is a new text bank (and a page list) |

For anything new, building our own app (as the DexNav is) and pointing a button at it is usually simpler than
bending these apps. The reuse that pays is the help pages and the menu screens.

**7. Skip the load-save question, always say Yes, stop checking the wireless, and work as if connected?** Yes, as four
changes, plus a sweep for features that assume a connection:
1. **The question:** `StartMenu_Continue` asks only while the save has the C-Gear on. The hack would set `cgearOff =
   FALSE` at once, with no question and no `isWirelessEnabled` check (the DSi's wireless setting).
2. **No networking:** "on" also starts the beacon search and Entralink (`GSYS_TryBootGameComm`, gated by
   `GSYS_CanBootGameComm`). The hack would make `GSYS_CanBootGameComm` return FALSE, so the C-Gear is on and nothing
   ever goes on air.
3. **No dimming:** the C-Gear dims itself while it is on and the network isn't running (`CGearSw_SetActive` →
   `CGearSw_SetCommDark`). The hack would skip that, so the screen is always lit. The lamps would get steady patterns
   instead of the wireless states.
4. **The buttons work:** touches are allowed only while "on" (`work->beacons`), which stays TRUE, so the buttons
   (ours) work; the power button would be ours too, or hidden.
5. **The sweep:** everything that reads `GSYS_IsCGearOn` and expects a connection:
   - Funfest missions (`fieldmap_event.c`'s `CheckFunfestMissionEvent`, which with the C-Gear off ends a mission);
   - the Entralink;
   - the info window's beacon messages (`infowin.c`), which simply stay empty;
   - the original IR, Xtransceiver and Game Sync apps, which go once the buttons are ours;
   - script commands that read the C-Gear's state (`scrcmd_network.c`).
   Each is kept from starting or redirected.

Before the C-Gear is obtained in the story, the touch screen stays blank as now (`CGearSettings_IsOn` is the
obtained-and-on setting); the story's own power-on event is unchanged.

## What's easy, what's art, what's hard

- **Code only:**
  - new actions on the native buttons (1);
  - the right circle as a skin button (5);
  - moving the battery (4, its coordinate);
  - removing the survey button (3);
  - skipping the question and the networking (7).
- **Needs sprite art:**
  - new icons on the native buttons;
  - the bottom-left buttons;
  - the right circle's skin icon;
  - the battery's new spot.

  Background art (the rings, the corners, the clock's circle) can go through the art converter once the C-Gear's
  screens are added as a target (`res/paperwhite2/art/targets.json`). Sprite cells and animations need a Nitro editor
  or a tool of ours.
- **More work:**
  - more markers than three (2: arrays, palettes, save bytes, cells);
  - repurposing the networked apps (6).

## The pages (built 2026-11-30)

The user's design (mockup of 2026-11-30, three screens): the C-Gear as a watch of pages with a status bar and a tab
bar. As built, see plugins.md, C-Gear ("Pages"); the art's places and limits are `res/paperwhite2/cgear/README.md`.

| | Home | DexNav | Party | Pocket |
| --- | --- | --- | --- | --- |
| Overlay | 79 (the C-Gear), 0x4320, now the slot's top | 82, 0x3a40 with Party then (with the Map page since 2026-12-05) | 82 then; 85 (the Funfest mission view's) since 2026-12-05, with its own host and bars | 84 (the beacon view's), 0x3080 with its own host and bars |
| BG layers | BG0 bezel; BG2 art (text in it), above BG1 picture; BG3 rings and vignette merged | BG0 bezel, icons; BG2 art (text in it); BG1 cursor; BG3 grid | the same, BG1 the slot frames (blended over BG3); BG0 the HP bars and a prestige level | BG0 bezel, arrows, bag button, icons past the OBJ rows, a Repel's steps; BG2 art (counts in it); BG1 the hexagons (blended over BG3); BG3 grid |
| BG characters (768) | bezel 0-39, merged rings 40-192 (153; off 161), art 307-487 (181), clock 488-511, picture 512-766 | bezel 40, art 272 at most from 40, grid 64, marks 32, info 56, ball 6, methods 84, "No Pokémon Found" 24, BG icons 40: ends at 617; the clock and status icons in the change's 620-685 | bezel 40, art 85 and slot frames 65 at most, grid 64, the six slots' canvases 342 (57 each): ends at 595; the clock in the change's 662-685; the open menu's piece and labels past 620 (the labels skip the clock's 662-685) | bezel 40, art 206 at most, grid 64, marks 88 (the user's 9 and the tool's 5), counts 72 (9 canvases), the empty text 90, steps 24, BG icons 32: ends at 616 at the budgets; the clock and status icons in the change's 620-685 |
| BG palette rows | bezel 0 (1-3 loaded, unused), art 4-7, rings 8-12 (one a panel), picture 13 | 0 bezel, 1 grid, 2 marks, 3 balls, 4-7 art, 8-11 icons, 12-13 Pokémon past the OBJs | 0, 1, 4-7, 8-11 slot frames, 12 the game's colours | 0, 1 grid, 2 marks (hexagons, arrows, button), 3 the game's colours, 4-7 art, 8-11 status icons, 12-13 items past the OBJs |
| While changing to it | the change's characters 676-767 (status icons, clock, loading screen) and rows 8-11, 14-15, the next art's characters and rows 4-7 | the same | the same | the same |
| OBJ VRAM (16 KB) | 15.1 KB | 9.7 KB | 6.8 KB (the status icons now sprites) | 9.0 KB (18 icons of 0x200) |
| OBJ palette rows | the C-Gear's 0-8, status icons 10-13 | 16 icon rows | 6 icon rows, status icons 8-11 | 16 icon rows (shared by palette file) |
| `HEAPID_FIELD_MENU` free (placeholders; at the budgets) | 18.8 KB; 13.3 KB | 24.4 KB; 14.8 KB | 25.9 KB (2026-12-01, with the frames' layer); 19.3 KB | 32.9 KB with 18 items, the least while changing from Home 13.9 KB; about 21 KB at the budgets (the art and marks kept: +11.8 KB) |

- **Why overlay 82:** a new overlay isn't possible in this build, and the field's touch screen modes share one slot
  after overlay 36 whose top is the beacon view's end (overlay 84, wireless only too). The Union Room's touch screen
  (overlay 82) starts at the slot's start, so a page can be 0x4420 bytes (17 KB) before the arena moves; it is
  0x3060. The beacon view (84) is the other wireless-only mode, kept as is.
- **The bars on Home:** Home's four BGs are all used, so the bars shared the rings' BG at first (now the rings and the
  vignette are one layer and the art has BG2 to itself, below), under the bezel's, and the time and date are drawn on
  the status bar's art itself (its colors 15 and 14); the status icons, which need their own rows, are sprites above
  it. On the pages they are BG tiles on the text BG.
- **The bezel over the bars (2026-11-30, polish):** at first the bars were on the bezel's own BG, so their cells
  replaced the bezel's corner cells and cut its curve. Sharing those cells would have needed the bezel's colours in
  the bars' palettes: its edge cells use 12 of a row's 15 colours, and they change with the customized colour and the
  gender, so a cell could have kept 3 of the bar's. Putting the bezel on a BG above the bars instead keeps the curve
  whole in its own colours with no rule for the art (Home: the bars on the rings' BG, the picture's cells cleared
  under them; the pages: the bezel on the text BG). The pages load the bezel's colours as Home does.
- **The pages' font (2026-11-30, polish):** the game's small font (font 1) as the mockup has it. A font of the pages'
  own with its maps was 21 KB, more than Home's 17 KB free; fonts 0 to 2 have the same character maps (18 KB), so
  `GFL_FontCreateWithMaps` (gf_font.c) reads font 1 a glyph at a time on the field font's maps: 1.5 KB. Its code in
  ARM9 main moved the DS arena 0xa0 (0x3d60 to 0x3cc0 left).
- **Icons:** each Pokémon icon's art (its opaque pixels over both frames) is centred in its 32 by 32 square by moving
  the pixels as it loads (`CGearPage_CentreIcon`), for sprites and BG icons alike; the icons' cells put the OBJ 11
  pixels left of the actor, not 16, which `CGEAR_ICON_OBJ_LEFT` corrects (and Home's status icons with it).
- **The chosen icon's second frame:** one set of characters serves whichever icon is chosen. Writing a new one's
  frame there at the touch left the last chosen icon pointing at it, so for up to 16 frames it showed the new
  Pokémon's frame in its own colours (proved in py-desmume, frame by frame: 55 frames of fast taps with a "?" frame in
  Sandile's colours). Now a choice points every icon at its own first frame and the next update writes the frame,
  so nothing writes characters an OBJ on screen shows (design/icon-screens.md 4.2). Party loads a changed slot's icon
  the update after hiding it.
- **Changing pages (2026-12-01):** the user wanted the bezel and the page's frame never to disappear (before, a tab
  faded the whole touch screen to black and back). The field's touch screen ends one mode and starts the next in one
  frame, and while it does nothing reaches the screen but what the code writes there itself (the VBlank's tasks and
  screen transfers run in the main loop, which is busy): so the page left puts up the loading screen and the next
  page's art in one VBlank (`CGearSwap`), the change runs with no wipe and touches none of what shows, and the next page
  shows whole in its first VBlank once ready. The constraint is VRAM: Home leaves 205 of the 768 BG characters free
  (the C-Gear's 307 and the picture's 255), so Home's art, its clock and the loading screen can't all stay resident
  beside another page's; instead the page left writes the loading screen's and the next art's characters in the VBlank
  that shows them (up to 344 tiles, 11 KB, with two screens and six palette rows: well inside a VBlank), over its own,
  which that VBlank stops showing. Every page keeps its art at its own fixed place (Home 307, the pages 40) and the
  loading screen at 512-559, which Home's picture (loaded with Home's show, in its VBlank) and the pages' own
  characters (`CGearPage_AllocChars` skips them) leave alone while they load. The budgets (Home 181, DexNav 296, Party
  200) are what that leaves each page; py-desmume ran every page at its budget (random tiles, the grid and marks full):
  every page's characters end at or below 746 of 768, nothing overlaps. (Since the status bar's fix, below, the
  loading screen is at 736-767 with the change's other characters before it, and the pages' end before 676.)
- **The top screen's pause** (main loop beats per VBlank in py-desmume while standing, a tab touched; the most frames
  in a row with no beat): before (the black wipe) Home 9, DexNav 8-9, Party 14-15; now Home 7-9, DexNav 8-10, Party
  9-10. Party printed its six slots in the change's frame (the small font reads each letter from the file, 1.4 frames a
  slot); now it prints one a frame behind the loading screen, holding its screens (`CGearScreens_Hold`), so the
  loading screen shows about 40 frames while the top screen keeps running. The art pieces are read through one open
  archive handle (`CGearArt_Read`), which took a frame off every change.
- **Grid:** 6 by 3 (the user changed it from 7 by 3), the six columns 36 apart from x 20, so no two icons share a
  tile column and a BG icon's row never colors its neighbour.
- **Method bar:** only the methods the area has, from the left with no gaps (x 16, 40 apart), the star after the last.
  First 35 apart, which put two icons in one BG cell (column 10 of the text BG's rows 18-20, the second and third icons;
  with four, column 19, the fourth and the star): a cell has one palette row, the later icon's, so the earlier one's
  last 3 columns showed in its colours (proved in py-desmume from the screen's palette numbers, 2026-11-30). 40 is the
  nearest step that gives each icon whole cells.
- **Choosing (2026-11-30, second polish):** the DexNav page opens with no Pokémon chosen and comes back so; the info
  bar's right side is the chain then ("Chain: Caterpie ×12") and the chosen Pokémon's line once one is chosen, and the
  area's name gives way to either when they would meet (measured with the font). Unchoosing writes no characters,
  only points the icons at their first frames, so design/icon-screens.md 4.2 holds (flick.py: 0 wrong frames).
- **The small font's place:** its letters sit 2 pixels high next to the large font's, so every small-font y is 2
  lower than its box (`CGEAR_FONT_DROP`).
- **Prestige levels on Party:** the level the party list shows, in its gold and black (text colors 8 and 9).
- **Whole-page art (2026-12-01):** the user draws each page as one picture (README), the theme's colours in 13-15
  (the bezel's 1, 2 and 8: their highlight, main and shade tones in every skin), the text's in 1 and 2, the game's own
  colours (HP bars, prestige gold) in a palette of the game's over the art. Home's art shared the rings' BG at first
  (Home has no fifth BG; until the merge below): in a cell the art touched, the rings' cell moved under it to the
  vignette's BG and the picture's cell was cleared, so the art could have any shape and the rings still showed through
  its clear pixels.
- **Home's bars and the picture (2026-12-01, fix):** the bars changed colour with the background picture (the user's
  screenshots with the Reshiram and Litwick pictures). Proved in py-desmume from VRAM and the registers: the picture's
  cleared cells were screen entry 0, the picture BG's character 0 (512), which is the picture's first distinct tile;
  the Litwick picture's is opaque (64 of 64 pixels), so in every art cell it showed in palette row 0 over the art, and
  the blend (BG1 first target, BG2 among the second, 16 + 10 sixteenths) mixed the two: the status bar's (40, 40, 56)
  showed as (40, 88, 168). Pictures 1-5 have a clear first tile and left the bars as they are. Now the cleared cells
  point at character 767, after the picture's 255, which the picture's load clears (`HOME_PICTURE_BLANK_TILE`): with
  every picture the bars are the art's own colours, pixel for pixel, and outside the art's cells the picture is
  unchanged.
- **The loading screen in the bezel's cells (2026-12-01, fix):** the loading screen was on the bezel's BG only where
  the bezel has no tile, so in the bezel's 72 cells (the corners, and the screen's edge at y 24-55 and 136-167) the
  next page's art (row 4, its bars) and in four cells the backdrop showed through the bezel's clear pixels (the
  user's screenshot: grey and black blocks at the edges). Now in those cells the loading screen's tile goes on the
  art's BG, under the bezel, in place of the art's (`CGearSwap_Create`): the user's `loading.png` controls every pixel
  the bezel doesn't cover (`templates/loading.png`); where it has a cell there, its clear pixels show the backdrop.
  The next page's BGs are rebuilt when it shows, so nothing of it stays (swap.py, every direction).
- **See-through bars (prototype, 2026-12-01, off):** `SEE_THROUGH_ART` in `paperwhite2_cgear_pages.c` (0; 1 turns
  it on, `SEE_THROUGH_EVA`/`EVB` the look) blends the DexNav's art (BG2, the first target) over the cursor and the grid
  (BG1, BG3), and keeps its text solid with the two windows: WIN0 over the status bar's time-to-date strip (x 32-231,
  y 8-23), WIN1 over the info bar's text (x 16-239, y 32-47), blending off inside, every layer shown in and out.
  Screenshots (1:1, `c-gear-templates/screenshots/`): `blend_off.png`, `blend_12_4.png`, `blend_10_6.png`. What it
  showed and the limits:
  - it works on the hardware's terms: the bezel, the icons and arrows on BG0 and every OBJ (Pokémon icons, status
    icons) aren't first targets, so they stay solid without any rule; where the art is clear nothing changes;
  - the windows are rectangles, and the solid text box shows as one: the grid stops at its edges (visible in both
    screenshots), so the art should give the text a plate of its own there or the box looks pasted on;
  - two rectangles only: the time and the date share one strip (the status icons between them solid too), and the
    info bar has the other; a page with more text boxes (Party: 12, a name and a line per slot) can't keep them all
    solid. The OBJ window could take arbitrary shapes, but only from OBJs drawn as masks (OBJ VRAM and rows the pages
    are short of); the alternative for Party is its text on its own layer, which costs the BG the cursor or grid has;
  - the blend register is the screen's one: the event darkening (`CGearPages_SetDark`, a brightness blend) replaces
    it while it runs and restores it; the loading screen turns it off;
  - a softer look needs art drawn for it: on the dark placeholders, 12/4 shows the grid faintly and 10/6
    clearly; light, flat bar colours show it most.
  - **Home:** the picture already uses the one alpha blend (BG1 first target), and the art shares the rings' BG (BG2):
    blending the art would make BG2 a first target too, so the rings themselves would turn see-through over the
    vignette's BG (the rings moved under the art are there), and the picture can't be a first and a second target with
    different weights. Feasible only as the same EVA/EVB as the picture, with the rings blended too; not worth it.
- **Party's slot frames blended (2026-12-01):** the user asked for the summary screen's look: its panels' BG is the
  sub screen's blend's first target over the grid (`p_sta_sys.c`, 13 + 16 sixteenths, so the grid adds to them).
  On Party BG1 was free, so the frames moved out of the art into `party_panels.png` on BG1 under the art, BG1 the
  first target and BG3 the second: the bars and text (BG2), the HP bars and prestige (BG0) and the icons stay solid
  with no window. Screenshots (1:1, `c-gear-templates/screenshots/`): `party_blend_13_16.png` (the default),
  `party_blend_10_6.png` (a true mix, BLDALPHA written in py-desmume), `party_blend_off.png`. The registers (swap.py):
  Party's BLDCNT 0x842 and BG1 come on in the same frame as the page, and the loading screen's frame has BLDCNT 0
  and BG1 off, both ways; the summary and back give 0x842 again.
- **The status bar through a change (2026-12-01):** the user saw the status bar blink empty between pages: the
  loading screen showed the next page's bars but not the time, the date or the icons, which the next page drew only
  when it showed. Now the page left draws them for the next page in the loading screen's VBlank (plugins.md, "Changing
  pages"). Where: the characters had to be ones no page writes while it loads, and Party at its budgets used 746 of
  768 with the loading screen's 48 in the middle (512-559). Party has no room for 63 more (36 for icons as BG tiles,
  24 for the clock), so the change's characters moved to the end (676-767) and are the pages' own clock's and the
  DexNav's icons' too (the same pictures, drawn again as the page loads), with the loading screen's budget 32 (it
  used 19; 48 left Party 3 short): Party at its budgets ends at 669, DexNav at 617, Home at 511 (its picture loads with
  its show). The icons as BG tiles need rows that no page writes until it shows: 8-11, the DexNav's own icons' (the
  same colours), Home's palettes all go with its fade when it shows, and Party's slot frames now go when it shows.
  OBJs that stayed through the change were the other way, but the DexNav has no OBJ rows left (its 16 icons). Proof
  (swap.py with the status bar compared, x 32-223, y 0-23): Home→DexNav→Party→Home→Party→DexNav→Home, 0 pixels
  differ on any frame of any change; at 113 and 146 two pixels did (the shared cell, also on the DexNav page itself
  before), hence the move to 112 and 144. `HEAPID_FIELD_MENU` at its least during a change from Home 14.0 KB (16.6
  before: the swap's canvases).
- **Home's art above the picture (2026-12-01):** the user's art (a raised Home tab, a taller status bar) showed dark
  boxes round its edges (their screenshot, about 3x): in every cell the art touched, the picture's cell was cleared and
  the rings' cell moved under the art, so where the art was clear inside those cells the picture was missing. The
  art had to be above the picture, which needs a BG of its own: so the rings (BG2) and the vignette (BG3) became one
  layer. The numbers that made it fit:
  - **palette rows:** every cell of the rings' screens uses one panel's colours (11.nscr: 360 cells, 10.nscr the same
    panels), and a cell uses at most 10 colours (the vignette's 10 distinct ones and a panel's 3 never exceed 15), so
    one row a panel, the vignette's colours with the panel's 3 in 1-3: 5 rows (8-12), each ring keeps its own colour.
    Home's rows: 0 the bezel, 1-3 the C-Gear's old rows (loaded, unused now: free), 4-7 the art, 8-12 the rings, 13
    the picture, 14-15 free (the loading screen's during a change). The page change's status icons use rows 8-11
    while Home isn't shown (Home's VBlank sends nothing while a change runs, and sends rows 0-13 whole when it shows).
    One row for all rings (the user's second choice) wasn't needed;
  - **characters:** merged and deduplicated with flips, 153 (on) and 161 (off) of the 267 after the bezel in the
    C-Gear's sheet's place (40-306), which held 307 before;
  - **made by the build, not at load:** merging at load worked (py-desmume showed the same picture) but cost 0x29c
    bytes of code, overlay 79 0x4480 past its slot's 0x4420 (the arena 0x80 smaller), and 8.5 KB more heap while
    loading; `cgear_pages_rings.py` makes the two pieces from the C-Gear's own graphics instead (the C-Gear's code
    loads them as any art piece: 0x4200, the arena unchanged, the load's peak smaller than the sheet's);
  - **layers:** bezel 0, art 1, picture 2 (the blend's first target, as before, over BG3 and OBJs), rings 3; OBJ
    priorities: the markers and buttons 1 (above the picture and the art, as before), the touch effects 3 (under the
    picture, as before at 2).
  Proof (py-desmume, `c-gear-templates/screenshots/home_layers_*.png`: none, pictures 1-6, a recoloured edit mode,
  dark): against the build before, 0 pixels differ outside the art's cells with each picture, in each step of
  recolouring the five rings and the bezel, and dark; the art's opaque pixels are the same under every picture; the
  six changes (Home, DexNav, Party both ways) keep the bezel whole on every frame, the top screen holding 8-10 frames
  (as before).
- **Pocket (2026-12-01):** the user's mockup: the bag's Free Space, an icon on a hexagon each (wide with a count,
  short for key items and TMs), three rows centred, the hexagons blended over the grid like Party's frames. Decided
  and why:
  - **The overlay:** overlay 82 had 0xa40 bytes under the slot's top (0x4420) and the page is 0x2520 of its own
    (0x3120 with the host's and the bars' copies): the beacon view (84), the slot's other wireless-only mode and its
    top, can't be reached in the hack (the log is gone), so it is a shell and Pocket's overlay. Overlay 79 (0x4220)
    is now the slot's top, 0x200 under the beacon view's, so the arena gained.
  - **Hexagons as BG cells, icons as OBJs:** the hexagons tile to the 8 pixel grid (rows and the block centred to
    within 4 pixels; to the pixel since 2026-12-02, below), so their cells are the piece's own and the page's
    characters stay bounded (marks 96, now 88); the icons
    are OBJs placed to the pixel, the item icons' art (the upper-left 24 by 24 of 32 by 32) at the hexagon's (8, 4).
    Edge to edge: the user tunes the spacing inside the pieces (their placeholders keep 2 pixels clear at the sides,
    1 at the top and bottom).
  - **Palettes:** up to 18 items a page (three rows of six short hexagons), 16 OBJ rows and 2 BG rows past them as the
    DexNav does; items with one palette file (the TMs of a type, a few others) share a row, so 18 distinct palettes
    are the worst case (proved with 18 key items: 2 icons on the BG, their cells and colours never mismatched).
  - **The order:** the bag's Free Space with every item shown, sorted by name (`BagItemList_SortByName`); the table
    moved to a header both include, the same bytes in the bag.
  - **A touch by kind**, reusing the game's paths: the Y button's direct shortcut event for registrable key items; the
    bag's own steps for Repels, the Escape Rope and Honey (their messages from two global scripts); the party screen
    in the bag's modes (5, 6, 16) for items with a field use, back to the field after; else the bag on the item (a new
    param, `BagProcessData`'s `openItem`). No kind fell back to opening the bag.
  - **Repel steps:** read every update, redrawn only when they change; yellow and red are `game_colours.png`'s HP
    yellow and red on the bezel's BG (row 3), above 50 the art's own text colours.
- **The user's art (2026-12-01):** Home, DexNav, Party, Pocket and Map (`C-Gear-*.png`), one palette each (0
  clear, 1 and 2 the text's, 13-15 the theme's, as the README asks). Tiles: Home 59 of 181, DexNav 84 of 296, Party
  71 + 7 (the slot) of 200, Pocket 119 of 296, Map 74 (kept as `map_art.png`, checked, not packed). What changed for
  it:
  - **Party's frame a piece a slot:** the user drew one hexagon at slot 0 (x 25-126, y 33-70, inside the slot's
    104 by 40 at 24, 32), so it is `party_slot.png` (that rect), put by the page at every slot with a Pokémon; the
    budgets 135 + 65 (the slot's 13 by 5 cells). Empty slots show the grid only.
  - **Pocket's pockets' bar:** six buttons drawn in the art's bar (y 144-167), measured from the icons (no
    separators); the rows are centred between the status bar and that bar, the spare row above (the art's status bar
    ends at y 25), so three rows end at y 136 (to the pixel since 2026-12-02: y 37-132). The bag button and its piece
    are gone.
  - **Bezel pixels:** the first Pocket art the user sent had the bezel guide in it (clearing what the bezel hides
    took it from 126 tiles to 116); the version installed (21:12) has only the corner pixels every page has (clearing
    them would take it from 119 to 116): harmless.
- **The loading screen's budget (2026-12-01, the user's first `C-Gear-Load.png`; they redrew it the same evening
  with an 8 pixel grid and a smaller spinner, 24 tiles, installed):** the first was 205 different tiles (201
  with the bezel-hidden pixels cleared) against 32: its grid has a 6 pixel period (8 and 6 make 9 phases of tile, and
  the vignette's shading makes most of them distinct: 116 tiles in the middle without the spinner), the spinner 32
  (eight spokes over the 6 pixel grid, so no mirror dedupes) and its own bars 61. The numbers:
  - **what the loading screen's characters must be:** ones no page writes while it loads behind it, and not the
    change's clock and icons (676-735). Today the pages end, at their budgets, at Party 669 (40 bezel, 200 art and
    slot, 64 grid, 366 for the six slots' canvases), DexNav 617, Pocket 616 and Home 511 (its picture loads when it
    shows): so 670-675 are free too, **38 at most** without other changes;
  - **lowering the pages' budgets:** each tile taken from the page that ends last gives one. Party is the floor: its
    canvases and grid are 430 of its 669, so even with its art and slot at the user's 78 (a budget of 80) it ends at
    549 and the loading screen could have **158** (768 - 60 - 550); DexNav's and Pocket's art would have to come
    down to 228 and 229 (the user's 84 and 119 fit);
  - **the hidden BGs' screens:** while the loading screen shows only BG0 and BG2 are on; BG1's and BG3's screens
    (0x7800 and 0x6000, 64 characters' worth each, character numbers 960-1023 and 768-831, which a text BG's 10-bit
    tile number reaches) are written by nobody until the next page shows (`GFL_BGSysCreateBG` clears only the RAM
    buffer, the pages queue their screens until they show, Home queues its own in `CGearSw_Show`), and that VBlank
    sends both screens with the rest: **128 more**, to be proved frame by frame in py-desmume before relying on it;
  - so **205 is reachable only with both** (158 + 128 = 286), and only by taking Party's art budget to about 80;
  - **BG3 can't give more characters** (every BG shares the one 768-character block; 32 KB of VRAM bank H, four
    screens included), but it could show the pages' grid under a loading screen that is clear in the middle, if the
    grid's 4 tiles had characters of their own in the change's area (a small code change): the user's grid would
    then cost nothing;
  - **an opaque status bar in `loading.png` (the user's redrawn one is opaque everywhere):** the time and date are drawn into the next page's art (BG2), so
    the loading screen's tiles on BG0 hide them; the status icons' cells (x 80-175, y 0-23) are written over the
    loading screen's on BG0, so there the next page's bar shows through with the icons: a hole in the loading
    screen's bar, no time or date. The status bar only stays the same through a change where `loading.png` is clear.
    Seen with the user's loading screen (`c-gear-templates/screenshots/art_loading.png`): the grid over the whole
    screen, the three status icons on a dark plate of the next page's bar (x 80-175, y 0-23), no time or date, no tab
    bar; the bezel unchanged on every frame, the status bar's pixels differ through the change (swap.py: about 1620
    of x 32-223, y 0-23) and come back with the page.
  - **What fits 32:** the status bar (y 0-23) and the tab bar (y 168-191) clear, so the next page's bars, the time,
    the date, the icons and the lit tab show; a grid with a period of 8 or 16 (1 to 4 tiles) and the vignette only at
    the edges the bezel mostly covers; a spinner small (16 by 16 or 24 by 24) or symmetric (mirrored quarters store
    once). Or a clear middle with a small spinner: the backdrop (dark grey) shows round it.
- **The loading screen's budget raised (2026-12-01, the user's `C-Gear-Loading.png`):** 81 tiles (56 of them its
  own tab bar, plain with no tab raised; the status bar clear, the grid at an 8 pixel period and the spinner in the
  middle), installed as `loading.png`. The user agreed to cut Party's art: its budget went from 135 to 85 (their
  art is 71), which frees exactly the 50 that, with the 6 free before (670-675), give the loading screen 88 (32 + 56,
  7 to spare). The change's characters moved down: the icons 620-655, the clock 656-679, the loading screen 680-767
  (`CGEAR_LOADING_TILES_MAX` 88; the clock's and icons' starts follow from it). The pages' ends at their budgets:
  Party 619 (40 bezel, 85 art and 65 slot, 64 grid, 6 × 61 for the slots' canvases), DexNav 617 (40, 296 art, 64
  grid, 32 marks, the info 56, the ball 6, the methods 84, two icon rows 40), Pocket 616, Home 511 (its picture,
  from 512, loads when it shows; while a change runs BG1 is off): all below 620, so nothing a page writes while it
  loads reaches the change's characters (`CGearPage_AllocChars` hands them out in order from the art's end; the
  page's clock and the DexNav's and Pocket's icons are in the change's own characters, the same pictures). Proof
  (swap.py, py-desmume, the twelve directions among Home, DexNav, Party and Pocket frame by frame): 0 of the bezel's
  2868 pixels and 0 of the status bar's (x 32-223, y 0-23) differ on any frame; the loading frame shows the user's
  tab bar and spinner (`c-gear-templates/screenshots/art_loading.png`).
- **The user's marks (2026-12-01):** `dexnav_marks.png` (18 tiles of 32: the cursor 32×32 with rounded corners, the
  arrows, the star in a new yellow when on) and `pocket_marks.png`, drawn at 160×32 with the old bag button's
  placeholder at x 128-159, cut to the game's 120×32 (the pieces where the game takes them: the wide hexagon x 1-62,
  the short x 65-102, both y 0-31, so rows touch; the arrows at 107-110 and 113-116). Both one palette, no tile
  mixing palettes. Screenshots `art_dexnav_marks*.png` (the star disabled on Route 4, and on and off with the grass
  list copied into the shaking grass's in RAM; 30 entries forced for the arrows) and `art_pocket_marks*.png`.
- **Map, only its art (2026-12-01):** the user wanted to see `map_art.png` in game before a map of its own is
  designed. Overlay 82 rather than 84: 82 already takes every page but Home and Pocket and has a page host that can
  carry a page with no part of its own; adding it there costs three comparisons in the host, which fit in 82's
  padding (0x3a40 unchanged). The one cost was in `CGearArt_GetPagePiece`, inlined in every copy of the bars
  (overlays 79, 82, 84): a second comparison for Map grew overlay 79, the slot's top, by 0x20 and the arena with it;
  the art's later pages' pictures are in the pages' order instead (Pocket's, Map's, then Pocket's marks), so one
  comparison serves both. Budget 296, the DexNav's: Map ends at 399 at it, far below the change's 620; a map of its
  own will need its characters from there.
- **The Map page (2026-12-02, the user's design; as built, plugins.md, C-Gear, "Map"):**
  - **What it shows:** the user's map, `map_art.png` (bars, route lines, every circle in its unvisited look) over
    `map_land.png` (land and sea, on BG1 blended over the grid as Party's frames are); the player marker at the anchor of
    the town map's place for the player's zone (`TownMap_GetMapZone`, so indoors, caves and gates are their place's); the
    roaming roamers' icons on their routes' anchors; a visited fill over each place the player can fly to and has
    arrived at (the town map's arrival flag, shown flag and fly bit). Everything is a sprite, so the art keeps all 296
    tiles and nothing is placed to a cell.
  - **The player marker** is the town map's own (`townmap_gra`, cell 8 of `12.ncer`, sequence 6 of `19.nanr`), its
    colours moved to the art's (body 13, shading 14 and 15: the theme's, so it follows the bezel's colour as the art
    does), bobbing as the town map's does (0 to 3 pixels up, a step every 8 frames). Practical: `cgear_templates.py`
    extracts it into `map_marks.png` where the user can redraw it.
  - **Roamers:** the user's three silhouettes (bird, beast, force of nature) in index 1, each roamer's colour an entry
    of the palette (2 Zapdos and Raikou, 3 Moltres and Entei, 4 Articuno and Suicune, 5 Tornadus, 6 Thundurus, 7
    Landorus for later; since 2026-12-21 each roamer's `icon` in `roamers.json`, the editor's Roamers page): the build makes a palette row a roamer (the PNG's with its colour in 1), so the silhouettes'
    tiles are shared and any other index (an outline later) is the same on all. Eight OBJ rows (0-7): the Map has no
    Pokémon icons, so they were free. Roamers never share a route, so icons never stack.
  - **Fly:** the button shows only where the party's Fly could be used (`CalcPlayerActionPossibilities` and
    `CheckAllowHMEvent`: not indoors, caves, the Entralink, during the season sync or with a partner) and only with the
    Fly HM in the bag and a party Pokémon that can learn it (`PaperWhite2_FieldMoves_FindFlyUser`, the hack's HM rule:
    no badge). Its fly mode: the button's second look, the roamers hidden, the fills pulsing (their own OBJ row, a copy
    of the marks' blended towards the theme's highlight and back over 32 frames, `BlendColors`). A touch within 8
    pixels of a big circle's anchor (6 of a small one's) that is visited flies there: the same hidden-move event the
    party's Fly makes (`CreateHMEvent(HM_EVENT_FLY)`, the zone's own landing place; Join Avenue's flight lands on
    Route 4 as the town map's does), with the town map's flight record. No B: the C-Gear has no use of B, so the button
    toggles. The mode ends on any event and when Fly stops being possible.
  - **Anchors:** `map_anchors.json` (by zone, `[x, y]`, a schema; the editor's Map anchors tool). The first ones: the
    town map's positions fitted to the user's circles (x 0.837 x + 20.1, y 0.800 y + 26.2, least squares over the 19
    towns) and moved to the nearest feature of the place's kind: towns to the big circles (19 of 19), the other fly
    places to the small dots (5 of 5), landmarks to the black dots (30 of 30), routes to the nearest line pixel within
    6 (31 of 31): **85 of 85 within 8 pixels of the fit**, so all confident; Black City and White Forest share a circle.
    Packed with the places' zone, fly zone, arrival and shown flags and kind (`places_blob`), so the page needs neither
    the town map's overlay nor its table.
  - **Where it lives:** overlay 82 had 0x640 bytes under the slot's top and the page is 0x840, so Map is in overlay 84
    with Pocket (its host's copy dispatches both; the pages from `CGEAR_PAGE_POCKET` on load it, four `==` made `>=` in
    `field_subscreen.c`, no size change). Overlay 84 0x3c60 (end 0x02225ea0, 0x160 under the slot's top), the arena
    unchanged (0x3bc0).
  - **Characters:** bezel 40, art 296 (the user's 230), land 200 (the user's 123, 108 with the 15 cells the art's bars
    cover left out), grid 64: **ends at 600**, under the change's 620. OBJ VRAM: 8 frames of 32 by 32 (4 KB) and the
    status icons; 40 actors (the unit had 32).
  - **The see-through prototype** (`SEE_THROUGH_ART`) is gone: Map now has the one blend (its land), the last page it
    reached.
  - **Left for later:** the user's visited fills (done 2026-12-03). A Local mode (the area round the player) was kept
    for later until 2026-12-04, when the user dropped it (below).
- **The Map's still background (2026-12-03, the user's decision):**
  - **No grid on Map.** BG3 shows `map_bg.png` (256 by 192, one palette, the art's rules) in the grid's place, not
    scrolled: the pages' host (compiled into overlay 84) reads `CGEAR_ART_MAP_BG` instead of `CGEAR_ART_GRID` on Map
    (`CGearPages_GetBackPiece`), puts the piece's own size (the grid's 32 by 32 cells, the background's 32 by 24) and
    skips the drift (`CGearPages_ScrollGrid`). The other pages keep the grid. While the pages change only BG0 and BG2
    show (the loading screen), so the swap is unchanged; a BG made again starts at scroll 0, so Map's background is
    never off by the grid's last drift. The piece is packed after the places (member version 10), so the other pieces'
    numbers stay.
  - **Its own land blend.** Party's 13/16 + 16/16 adds the grid to the hexagons, which are small; on Map the land is
    the whole screen, so the page came out much lighter than the others and the grid's lines at full strength. Map's
    land has its own mix, `MAP_LAND_EVA` 14 + `MAP_LAND_EVB` 4 since 2026-12-03 (first 12 + 4; `CGearPages_SetBlend` takes the page: it is the one
    place the blend is set, when the page shows and after an event's darkening; the loading screen turns it off).
    Measured on the screen (py-desmume), the land's main colour, drawn (32, 40, 48), over the placeholder (off a line
    (16, 24, 32), on one (24, 32, 40)): 12/4, 14/2 and 10/6 all show (24, 32, 40) on and off the lines, so the
    scanlines don't show through the land and the land is one 5-bit step darker than drawn (the DS rounds a mix down:
    (4*12 + 2*4) / 16 = 3.5 is 3); 13/16 shows (40, 56, 64) and (48, 64, 72), lighter by 2-3 steps, the lines clear.
    With the scanlines in the grid's major lines' colour (49, 57, 65) the land shows (32, 40, 48), exactly as drawn,
    between the lines and (40, 48, 56) on them at 14/4, and (24, 32, 40) / (32, 40, 48) at 12/4: a faint line shows
    through. From the screenshots (`map_blend_12_4.png`, `_14_2`, `_10_6`, `_13_16`, `_14_4_major_lines`,
    `_12_4_major_lines`) the user chose **14/4 with the major lines' colour** (2026-12-03; measured in the game since:
    (32, 40, 48) between the lines, (40, 48, 56) on them, `map_current.png`); a mix is two numbers in
    `paperwhite2_cgear_pages.c` (and `MAP_LAND_BLEND` in `cgear_import.py` for the editor's preview). At 18 sixteenths
    the land comes out as drawn; the user can darken its palette a little if they want it under that.
  - **The placeholder:** the grid's background (index 8) with a scanline every 2 pixels in its major lines' colour
    (index 5, `MAP_BG_SCANLINE_COLOUR`; the minor lines' 7 was first, and vanished under the land), no vertical lines,
    1 tile. A placeholder in either colour counts as one (`is_map_bg_placeholder`), so `map-bg` rewrites the old one. `cgear_templates.py map-bg --period
    4` writes the 4 pixel one (`MAP_BG_SCANLINE_PERIOD`), and keeps a drawn `map_bg.png` unless `--force`. Like the
    land, cells the art covers with opaque pixels are left out when it packs.
  - **A shared budget.** The art, the land and the background share the characters from the bezel's end to the change's
    first, `CGEAR_MAP_TILES_MAX` 580 (620 - 40); 296, 200 and 64 stay as default shares, and the checker
    (`cgear_pages.py`'s `map_total`, run by the build, the `check` command and the editor's import) passes any split
    whose total fits, reporting each piece and the total. The page already takes its characters by the pieces' sizes
    (`CGearPage_AllocChars`). Now, with the user's 2026-12-03 art (thicker, darker lines and shadows): 263 + 108 + 1 =
    **372 of 580**, the page ending at 412 (first 230 + 108 + 1 = 339).
  - **Size:** overlay 84 0x3ca0 (+0x40: the background's choice, the still drift and the Map's blend), ending at
    0x02225ee0, 0x120 under the slot's top; overlay 82 unchanged (0x3d60); the arena unchanged (0x3bc0).
- **The Map's vignette, round buttons and the 4 pixel shift (2026-12-03, the user's decisions; as built, plugins.md,
  C-Gear, "Map"):**
  - **Vignette B at 8/8, built properly.** From the experiment (STATUS.md, 2026-12-03): Home's vignette blended over
    the land as the page showed it. The land stays the user's file (`map_land.png`, `C-Gear-Map-bkg.png`) and the
    scanlines theirs to replace (`map_bg.png`); the **build** mixes them into the bottom layer (`cgear_pages.py`'s
    `map_bottom`, `MAP_LAND_MIX` 14/4: each channel in 5 bits, `min(31, (land * 14 + bg * 4) >> 4)`, as the DS's
    blend; a transparent land pixel shows the background, the background's 0 the backdrop (16, 16, 16)). It goes in
    the old background's piece (`CGEAR_ART_MAP_BG`, BG3), so the C is unchanged there; it matches `map_current.png`
    pixel for pixel outside the sprites. Its one palette (BG row 1) has 1-12 free, since the page fills 13-15 with the
    theme: over 12 colours the least used merge into their nearest, with a note (the user's land makes 4), and theme
    colours in the land or background are refused (a mix fixed at build time can't follow the skin). Simplest
    alternative had the mix not fitted: the user drawing the land with its scanlines baked; not needed.
    The vignette is a file (`map_vignette.png`, `cgear_templates.py map-vignette` from 12.nscr over 08.png in 04.pal's
    row 3, its 0 and 14 in 4) in the land's old piece, renamed `CGEAR_ART_MAP_VIGNETTE` (BG1, `LoadPanels`), so the
    user may redraw it; the blend `MAP_VIGNETTE_EVA`/`EVB` 8/8 (renamed from `MAP_LAND_EVA`/`EVB`), the editor's
    preview `MAP_VIGNETTE_BLEND`. Budget: 263 + 128 + 110 = **501 of 580** (default shares 296, 140, 144); member
    version 11.
  - **The 4 pixel shift.** The user moved `C-Gear-Map.png` and `C-Gear-Map-bkg.png` 4 pixels left (17:05 and 17:09):
    the art is the last at dx -4 but 21 pixels on rows 24 and 167 (the bars' edges), the bars unchanged; the land
    exactly, sea in its new right columns. `cgear_templates.py shift-anchors DX DY` moves every anchor by a line-wise
    edit (the file's layout kept, clamped to the screen); all 85 by -4.
  - **`map_marks.png` 128 by 48** (the user extended it 24, not 32): 128 by 24 still taken; 56 dropped (no sheet had
    it). The user's sheet came as RGBA over the guide (`map_marks_guide.png`): every colour is the marks' palette's, so
    it converted exactly; their fills (a white ring round 13, 14 at its edge), a 7 pixel marker tweak and a toggle
    drawing in rows 24-47, now unused.
  - **Round side buttons.** The Fly button is Home's: the 32 by 32 circle of 16.png (cell 69's second object) with a
    16 by 16 icon at (8, 8), built by the packer as the marks' first frame (the second the Local/Regional toggle's,
    packed but not shown until the Local mode was dropped on 2026-12-04), so OBJ VRAM is unchanged (5 marks frames, 3 roamers'). Its colours are
    Home's: four palettes after the marks' (14.pal rows 0 and 1, 15.pal rows 0 and 1; icon colours in 13-15 moved to a
    free entry, since `CGearArt_GetColours` fills 13-15 with the theme), loaded by the player's gender
    (`getTrainerGender`) to OBJ rows 14 (normal) and 15 (pressed): free on Map (roamers 0-7, status icons 8-11, marks
    12, fills 13). Pressed in the fly mode is the actor's palette offset (`ClActor_SetPalette(button, flyMode, TRUE)`),
    which replaced the frame switch, so overlay 84 stayed 0x3ca0. Middle at (19, 70) (Home's Trainer Card's), the touch
    a circle of radius 10 as Home's; the toggle's place (15, 96). The icons are `map_buttons.png` (48 by 16 in the
    buttons' row 0: Fly, Local, Regional), imported in the editor as Home's are; the placeholder Fly icon is the wing of the user's old
    button.
- **Visited routes light up (2026-12-03, decided with the user; as built, plugins.md, C-Gear, "Map"):**
  - **The record:** the town map's 30 routes (its places of type 1: Routes 1-23, the five bridges, the Desert Resort,
    Undella Bay and the Marine Tube), a bit each, in the roamers' save: the World Trade block (0xf8 bytes,
    `WorldTradeData`, only the GTS's shelled overlay 214 reads it), whose 0xd0-0xd3 were reserved (zero in every save,
    the roamers' `Roamers_InitSave` clears the whole block), now `visitedRoutes` (a u32; 0xd4 of 0xf8 used, 0x24
    still free). Existing saves start with none and need no version bump. `PaperWhite2_Roamers_OnZoneChange` (every
    zone change, seamless or warp, and every field that opens) marks the route whose zone is the zone's
    `TownMap_GetMapZone` (`Roamers_MarkRoute`, a search of `ROAMERS_VISITED_ROUTE_ZONES`, generated by
    `roamers.py` from `res/town_map/order.json`'s type 1 places), before the roamers' freeze and Entralink checks.
    **Since 2026-12-07 (the user's report: Castelia's gate lit Skyarrow Bridge before it can be crossed):** only a
    place's own zones count. The zone's parent (`GetZoneParentZone`, what `TownMap_GetMapZone` gave) is marked only
    when the zone has its parent's place name (`ZoneData_GetPlaceNameID`): a gate has its own name and belongs to the
    route beyond it, so it marks nothing; a route's houses, a cave's floors and the like have the place's name. The
    same for `visitedPlaces`. Map types can't tell them apart (the Desert Resort's gate is type 0, the bridges and the
    Marine Tube aren't). The places reached only through another (Rumination Field, the Shopping Mall, the Guidance
    Chamber, the Underground Ruins and their chambers, the Entree Forest) mark nothing, their way in already has.
    Bits a gate set in an older save stay: nothing tells them from visits (plugins.md, C-Gear, "Visited only in a
    place's own zones", has every case and the proof).
    The towns are left out: they have the town map's arrival flags already, and their 55 entries would have cost
    overlay 12 another 0x70. `Roamers_IsRouteVisited` (paperwhite2/roamers.h, inline) is the C-Gear's getter.
  - **Which cells:** the user draws the route lines in index 12 (same colour as the circles' 6, so the art looks the
    same) and nothing else there. `tools/paperwhite2/cgear_routes.py` (run by the build, `cgear_pages.py`'s member,
    and by `cgear_templates.py templates` for the check image) moves each route's anchor to the nearest index 12 pixel
    within 8, fills the lines from all of them at once (8-connected, multi-source, so a pixel goes to the route nearest
    along the line, and two routes' lines that meet without a circle split halfway), and takes each route's cells (8 by
    8) its pixels touch; `map_routes.json` (with a schema) adds or removes cells by hand. Packed as
    `CGEAR_ART_MAP_ROUTES` (member version 12): a count, then each route's index, cell count and cells (x, y bytes).
  - **Drawing:** a second BG palette, in the row after the art's (`CGEAR_ROW_ART` + the art's palette count: row 5),
    a copy of the art's first with the theme in 13-15 and index 12 the theme's highlight (13), loaded when the page is
    made (`CGearMap_LoadRouteColours`), as the art's theme slots are; so it follows the bezel's colour as everything
    else does. Each visited route's cells are put again from the art's map in that row (`CGearArt_Put` of one cell,
    `CGearMap_ShowRoutes`), only when `visitedRoutes` changed (checked with the rest every 30 updates, so a zone
    change on the page shows), and the art's screen queued. A cell two routes share lights if either is visited. The
    art is limited to 3 palettes (`map_art.png`'s entry) so the copy has its row; the user's is 1.
  - **Costs:** overlay 12 +0x80 (0x2caa0 to 0x2cb20: the 30 zones 0x3c, `Roamers_MarkRoute` 0x30, the call), which
    moves every later overlay and the arena (0x3bc0 to 0x3b40); overlay 84 +0x120 (0x3ca0 to 0x3dc0:
    `CGearMap_LoadRouteColours` 0x4a, `CGearMap_ShowRoutes` 0x9c, the piece's read and free), ending exactly at the
    slot's top (overlay 79's end): **no room left in overlay 84** (a single pass over the visited routes, not a clear
    pass first, saved 0x10; the save only adds routes). The art member +280 bytes; the art's characters unchanged.
  - **The user's art of 18:49:** `C-Gear-Map.png` (the lines in 12; 263 tiles as before) and `C-Gear-Map-vignette.png`
    (their own vignette in place of Home's: the bars' rows dark, the sides in two shades of the map background, as
    drawn) installed; the vignette packs 59 tiles (the cells under the art's opaque bars left out, as for the land):
    263 + 59 + 110 = **432 of 580**. The circle the user called the Nature Preserve's is Anville Town's anchor (no
    Nature Preserve place exists in the town map): in the new art it is 9 pixels right of the old (its circle x 28-32,
    was 19-23; the user wrote 7 left), so the anchor moved (21, 44) to (30, 44), on the circle's middle.
- **The Map's own overlay, connectors and roamer icons (2026-12-04, the user's; as built, plugins.md, C-Gear,
  "Map"):**
  - **Overlay 85 for Map:** overlay 84 (Pocket and Map) was full to the slot's top. Of the slot's siblings (79 Home, 80
    NoGear, 81 the PWT's touch screen, 82 the pages, 83 the beacon view's common code, 84 Pocket, 85 the Funfest
    mission view, 86 dowsing, 87 the save report, 88 the power on and off), the hack can never load 85: the Funfest
    mission's touch screen shows only while a mission runs, and none can start (plugins.md has the proof). 81 (the
    PWT), 86 and 87 are used; 83 is the base of 84 and 85, which are placed after it. 85 starts where 84 does, so Map
    has 84's room (0x3dc0 of it was used), less Pocket. Each overlay's copy of the host and bars has its own names
    (`CGEAR_PAGES_MAP`), the linker trap of the copies. Since 2026-12-05 overlay 85 is Party's (`CGEAR_PAGES_PARTY`)
    and Map is in 82 with the DexNav ("Party's menu", below).
  - **Connectors:** the five pieces of line the routes' fill left unclaimed are lit when both their ends are visited;
    the ends come from the circles each touches. A place with no arrival flag (Reversal Mountain, Clay Tunnel) needed
    a record: the roamers' save's `visitedPlaces`, every flagless place, so the bits don't depend on the art. Cells
    stay the unit (a cell shared with a route lights with either); per-pixel lighting would need tiles of their own.
    The 1-pixel piece under Clay Tunnel is a connector to Driftveil, not Route 6's: it touches the two circles and not
    Route 6's line (3 pixels away).
  - **Roamer icons:** one cell a roamer, 16×16 or 8×8 by the sheet's height, positioned by the cell's middle (the build
    centres an 8×8 cell in the 32×32 frame where a 16×16 one's middle is, so the page's code is the same); a shape
    column (`ROAMER_ICONS`, since 2026-12-21 each roamer's `icon` in `roamers.json`) lets roamers share a cell; the user's first sheet still works. The user's 8×8 shapes (2026-12-04) are one cell a trio (birds, beasts,
    forces of nature) in a 24×8 sheet.
- **Minor places' markers; the Local mode dropped (2026-12-04, the user's; as built, plugins.md, C-Gear, "Map"):**
  - **Markers:** every place with an anchor that is neither a town, a fly place nor a route (the caves, forests,
    towers, Anville Town, the Entralink...: the town map's dots, 30) shows the user's marker (`map_marks.png` (96, 8),
    8 by 8, a lighter take on the small fill: an index 8 ring round index 6, centred on (3, 3)) once the player has
    been there. These are exactly the places with no arrival flag that aren't routes, so the roamers' save's
    `visitedPlaces` (the connectors' record) already covers every one, and nothing was added to the save: the places
    blob gives each its bit (`CGEAR_MAP_KIND_MINOR`, the entry's spare byte `visitedPlace`). A place a flag shows (N's
    Castle, the Plasma Frigate, the Abyssal Ruins) shows its marker only while the town map shows it, as the fills.
  - **In the fly mode:** chosen with the user's brief: the markers stay shown and still (the marks' OBJ row, not the
    fills' pulsing copy), and a touch on one does nothing (the touch is checked against the fills only): they aren't
    fly targets. Only the roamers hide.
  - **Sprites:** one more frame (the marker), one less (the dropped toggle), so OBJ VRAM is unchanged (5 marks
    frames, 8 roamers'); 30 more actors (`MINORS_MAX` 32), so the Map's host makes its unit 73 actors (3 status icons,
    the button, the marker, 8 roamers, 28 fills, 32 markers; 68 used); the other pages keep 40. A ClActor is 0xe4
    bytes: +7.5 KB of `HEAPID_FIELD_MENU` on Map, 22.4 KB still free there and 17.7 KB at the least while it loads.
    Sub OAM: the field's ClAct system has 124 (from 4), the Map at most 73.
  - **The Local mode is dropped** (the user's decision): not useful enough, and it would make small areas trivial. Its
    reservations are gone: the toggle's frame and place (15, 96), the page's mode enum, `map_buttons.png`'s Local and
    Regional icons (the sheet is the Fly icon alone, 16 by 16; the user keeps `Local.png` and `Region.png`), the
    editor's two targets, the templates' boxes. `map_marks.png`'s rows 24-47 (the user's first toggle drawings) stay
    in the sheet, unread.
- **The review of 2026-12-01 (the user's list; as built, plugins.md, C-Gear, "The review of 2026-12-01"):** decided
  and why:
  - **Status icons at 79, 112, 145:** the user's spacing. As BG tiles (DexNav, Pocket, the loading screen) the first's
    left column and the third's right one each get a cell of their own, so the canvas grew to 14 cells; the 6
    characters came from the loading screen's budget (88 to 82: the user's is 81), which left every page's end and the
    change's first character (620) where they were.
  - **The method bar centred to the 8 pixel grid,** not to the pixel: an icon must have whole BG cells (one palette
    row a cell), so with 40 apart the bar can only start on a multiple of 8. Four and two methods centre exactly; three
    and one are 4 pixels left of the middle (rounded down, so the star side isn't cramped against the bar's slant).
  - **The darker greys only on the C-Gear:** the grey copies (greys 22-27) are the Pokédex Area tab's disabled
    icons too, meant to be barely there on its white panels; on the user's lighter method bar (22 of 31) they
    vanished. The C-Gear darkens those entries (no coloured icon uses them) by 8 in its own copy of the rows.
  - **The texts for nothing here** (the DexNav's "No Pokémon Found", Pocket's empty Free Space) have canvases of their
    own, their characters from those pages' art budgets (272 and 206: the user's art is 84 and 119), not shared with
    the counts' or icons' characters, so nothing writes a character another part shows.
  - **Party at any pixel:** the frames are BG cells, so their layer scrolls by the slots' 5 pixels (1 since the stagger of 2026-12-06); the text is drawn
    in RAM on canvases whose cells are wherever the text falls, the HP bar and a prestige level the same on the bezel's
    BG, the icons are OBJs: everything moves by exactly 5, nothing rounded. The canvases cover only the rows the text
    reaches, so the slots take 53 characters each, not 61.
  - **Home's six buttons:** the circle measured from the screen (rows 40-150 of both sides: the outer ring's middle
    at x 15.5 / 239.5 at y 96, symmetric about x 127.5 and y 95.5, radius 112), the buttons' circles (19 across, centred
    on the actor) put where it passes: right x 236 at y 70 and 121, 240 at y 96; left 19 and 15, mirrored. The left
    ones were placeholders (the right ones' plain circle, cells added at the ends of 17.ncer and 18.nanr) until the
    user's 16 by 16 icons (2026-12-02): each button is built as the right ones are, a cell of its icon over the shared
    circle and a pressed cell of the same objects in palette row 1, with its own two animations (below, "The user's
    button icons").
  - **L and R stopped at the ends** (Map and Pocket) at first: a shoulder press past the end changing page seemed
    surprising and the tabs are a row, not a ring. **They wrap round since 2026-12-02** (the user's: R on Pocket goes
    to Map, L on Map to Pocket), the rest as it was. **No button mode to respect:** BW2's options have none (the key
    remap table's L = A list is never selected), so L and R are both tab keys.
- **The round of 2026-12-02 (the user's; as built, plugins.md, C-Gear, "The round of 2026-12-02"):**
  - **Three touch areas on the status bar, only in the edit mode:** the time (24 or 12 hours), the status icons (the
    markers' shapes, as the whole bar did) and the date (the letters white or the theme's highlight). They reuse the
    clock's two places in `sCGearSwButtonRects` (`TOUCH_CLOCK_LEFT`, `TOUCH_CLOCK_RIGHT`, skipped since the clock went),
    so no touch area or enum value was added. The areas split the bar at the icons' edges (x 79 and 176), the outer
    ones reaching the bezel's inner edge at x 24 and 231 as the tab bar's outer tabs do.
  - **12 hours without AM or PM** (the user's): the time of day icon says which. **Left-aligned** as the 24 hours: the
    small font is proportional, so right-aligning would move the colon with every hour anyway, and the 24 hours keep
    exactly their pixels. (Centred since the last polish round, below.)
  - **The theme's highlight (13) for the letters, not a new colour:** every palette of the art already has it, filled
    from the bezel as the skin and gender show it, so the colour follows the player's skin on every page and in the
    change's copy with nothing sent; the shadow stays the art's 2.
  - **The settings in the save, read by the bars:** one byte of `CGearSettings`' unused ones (0x14, two bits), 0 in
    every older save meaning the old look. The bars read it every update rather than being told, so every page, Home's
    copy and the change's clock (printed with the page left's bars) agree without new calls between overlays.
  - **Save and options swapped:** the user's; the save keeps its own icon, the options its placeholder circle.
  - **The user's button icons (2026-12-02):** the trainer card's, the follower's and the options' icons
    (`TrainerID.png`, `Follower.png`, `Settings.png`, 16 by 16) are new tiles at the end of `16.png` (384-395, 0x180
    bytes of OBJ VRAM: Home's 15.1 KB becomes 15.5 of 16), so nothing the other cells show is reused; the right
    buttons' icons are tiles of their own too. The pressed look is the original's: no pressed copy of the art, the same
    tiles in palette row 1, whose 1-15 are the normal row's darker (the boy's blue to teal, the girl's pink to mauve),
    so a new icon needs no second drawing. The user drew in row 0's colours exactly (1-3), so nothing was
    approximated; an import maps any colour to row 0 (its own index where the colour is there, else the first entry
    with it, else the nearest, named). Code: three pairs of animations in place of the shared placeholder pair (38-43),
    one more ternary in `CGearSw_CreateEvent` (+8 bytes, so overlay 79 0x43a0 to 0x43c0 and the arena 0x3be0 to
    0x3bc0 by the 0x20 alignment).
  - **Pocket centred to the pixel, like Party** (as built, plugins.md, C-Gear, "Pocket centred to the pixel"): down, one
    scroll of the hexagons' layer serves every row count (the block's top moves 16 a row, so it is always 5 under the
    grid); across, rows are on the grid or 4 pixels off it, so the 4-off rows take **copies of the hexagons 4 pixels
    right made at build time** with the columns where two meet. Chosen over making them in RAM when the page loads (the
    same characters, plus code in overlay 84 and the pixels' work at each load) and over a per-scanline scroll (an
    HBlank handler or HDMA on the sub engine, beside the field's own HBlank users, for what 5 tiles do). The user's
    spacing still lives inside the pieces; the copies follow whatever they draw. The BG icons' canvases grew a column
    (an icon's art covers 4 in a row 4 off), so the marks' budget gave 8 (96 to 88) and Pocket still ends at 616.
- **The last polish round (2026-12-02, the user's; as built, plugins.md, C-Gear, "The last polish round"):**
  - **The DexNav's cursor blended like Party's frames:** the same weights and the same layer (BG1 over BG3), so the
    one `CGearPages_SetBlend` covers DexNav, Party and Pocket and every path that sets or restores the blend (the
    page's show, the event darkening, the loading screen) needed no change.
  - **The remembered method is the user's choice, the shown one follows the area:** a choice is a touch; entering an
    area never writes the save. The star's state is **part of the choice** (one byte, as before), not remembered per
    method: Rustling chosen stays Rustling where an area has it and falls back to its own plain Grass first where it
    hasn't, which keeps one rule ("show the choice, else the closest thing to it, else the first") and no new save
    bytes. Touching the method shown in place of the choice makes it the choice (the only way to choose it there).
  - **The time centred, and the hour unpadded in both modes:** centred on the slot "23:20" fills, so the usual 24-hour
    look keeps its pixels; "09:05" would have filled the slot anyway, and the user's "9:05" asked for the unpadded
    hour. One print function serves every page, Home and the change, so they can't disagree. Overlay 79 stayed at
    0x43a0 by spelling the arithmetic unsigned (the first spelling cost the arena 0x20).
  - **Party's status badges as BG tiles in a shared palette row,** not OBJs: as an OBJ (tried first) or with a row of
    its own, the badge changed 4 frames after the level (OAM, or the cells' palette row, only follow the queued
    screen, while canvas characters land at once), so the place showed both or neither; on the prestige canvas, in
    a row that holds both the badges' colours and the prestige level's two, a change is only characters, and the
    badge and the level change in the same frame.
- **Left for later:** the customizable shortcuts; the left buttons' icons (the user's);
  DexNav
  paging was seen only with entries forced in RAM (no area with more than 18 by one method was found in the save's
  season).

### The page changes' heap (2026-12-04)

`HEAPID_FIELD_MENU` (0xf000, a child of `HEAPID_USER` beside the field's own heap) holds the touch screen. During a
page change the page left is still whole while `CGearSwap_Create` reads what the loading frame needs, so the change's
lowest point is the page left plus the swap. Measured in py-desmume (booted fresh, a copy of the save, the user's art,
the eight roamers out, 48 items in the Free Space) with exec hooks on `NNS_FndAllocFromExpHeapEx`,
`NNS_FndFreeToExpHeap` and `NNS_FndResizeForMBlockExpHeap`: the heap's free bytes and largest free block before every
allocation and free on it, with the caller from `GFL_HeapAllocate`'s file and line, in all 20 directions, with no
background picture and with one (`e16/measure.py`, `table.py`; samples at a frame's end are left out, since a frame
can end inside the heap's code with its lists half changed: an earlier "2,768 bytes" was one).

- **The cause, proved from the log:** from Home to Map the swap held the loading screen's whole piece (4,228 bytes)
  and Map's whole art (10,052: 264 tiles and a 1,536-byte map) while Home was up, and Home holds a 19,196-byte actor
  unit (`ClActUnit_Create(84, ...)`, the original's: 84 actors of 228 bytes, of which Home makes 39 at most). The log:
  Home frees its art (3,524) at 17,080 free; the swap 440; the loading screen 4,228; Map's art 10,052 (15,904 → 5,836
  free); the bezel's screen read at the tail, 2,112 bytes into a largest block of 3,068 (956 to spare); then the
  clock's and icons' canvases: 3,168 free, the largest block 2,596. The same shape from DexNav to Map (6,232) and
  from Home to Pocket (7,776). Changing to Home with a picture, the low point (7,308) is Home's creation with the
  picture's 9,756-byte buffer until its VBlank, and Home's unit again.
- **The fix:** the swap reads each piece whole at the heap's tail, one at a time, uses its colours and map (the art's
  put on the art's BG and the clock printed over it, the loading screen's cells), frees it, and at the end reads only
  the two pieces' tiles back (`CGearArt_ReadEnd`, a piece's last bytes); the loading frame is the same (it sent only
  the tiles). Home's unit is 39 actors (`ACTOR_COUNT` + `TOUCH_EFFECT_COUNT` + `CGEAR_STATUS_ICON_COUNT`: its own
  32, at most 4 touch effects, which reuse their slot, and the 3 status icons; py-desmume: 35 in use after taps, page
  changes and back), 10.0 KB less on Home always. The swap reads the two pieces' tiles a second time (up to 11 KB
  more from the card in the touch's frame). Overlays 79 0x43c0 → 0x4400, 82 0x3d60 → 0x3da0, 84 0x3380 → 0x33c0,
  85 0x2500 → 0x2540; overlay 79 is the slot's top, so the DS arena 0x3ac0 → 0x3a80.
- **The least free bytes and largest free block in each change** (the same with and without a picture but where
  marked):

| Change | Before: free; largest | After: free; largest |
| --- | --- | --- |
| Home → DexNav | 8,896; 6,260 | 9,572; 9,464 (DexNav's own load) |
| Home → Party | 9,312; 6,676 | 20,512; 20,512 |
| Home → Pocket | 7,776; 5,140 | 14,668; 14,668 |
| Home → Map | **3,168; 2,596** | 16,628; 16,072 |
| DexNav → Home | 12,768; 12,748 (picture: 7,308; 7,200) | 15,960; 14,604 |
| DexNav → Party | 12,376; 8,940 | 15,576; 14,220 |
| DexNav → Pocket | 10,840; 7,404 | 14,040; 12,684 |
| DexNav → Map | 6,232; 3,868 | 9,432; 8,076 |
| Party → Home | 15,184; 12,272 (picture: 7,308; 7,200) | 18,384; 17,552 (picture: 17,568; 17,460) |
| Party → DexNav | 9,572; 9,464 | 9,572; 9,464 |
| Party → Pocket | 13,264; 10,352 | 14,668; 14,668 |
| Party → Map | 8,656; 5,744 | 11,856; 11,024 |
| Pocket → Home | 17,572; 17,464 (picture: 7,308; 7,200) | 21,408; 19,204 (picture: 17,568; 17,460) |
| Pocket → DexNav | 9,572; 9,464 | 9,572; 9,464 |
| Pocket → Party | 17,824; 17,396 | 20,512; 19,204 |
| Pocket → Map | 11,680; 11,252 | 14,880; 12,288 |
| Map → Home | 17,016; 16,908 (picture: 7,308; 7,200) | 22,368; 18,016 (picture: 17,568; 17,460) |
| Map → DexNav | 9,572; 9,464 | 9,572; 9,464 |
| Map → Party | 20,512; 20,132 | 20,512; 18,016 |
| Map → Pocket | 14,668; 14,668 | 14,668; 14,668 |

- Before, the least room an allocation left in its largest free block was 956 bytes (the bezel's screen, Home to Map)
  and under 8,000 in 18 of the 40 runs; after, at least 8,092 in every run. The changes to DexNav keep their 9.6 KB
  (DexNav's own load, after the swap is freed). On the pages at rest: Home 27,340 bytes free (17,080 before), DexNav
  19,344, Party 22,184, Pocket 23,672, Map 22,368. No debug menu allocation is in this heap (its used blocks listed
  by file on Home, DexNav and Map).
- **The loading frame unchanged** (`e16/loadframes.py`, both builds, the 40 runs frame by frame, the frames with only
  BG0 and BG2 on): the loading screen's picture is pixel for pixel the same before and after in all 40 (the clock's
  digits masked, the runs' clocks differ), 0 of the bezel's pixels change on any frame, the status bar only in the
  clock's digits. It shows from a frame earlier to two later than before and for as many frames to two more (the
  two builds' savestates start a frame apart in places): the tiles' second reads take 133 to 190 scanlines (half a
  frame to 0.7, Map's the longest) of `CGearSwap_Create`'s 609 to 731 from Home (`e16/swaptime.py`), in the touch's
  frame, while the page left still shows.
- **Not taken:** a bigger `HEAPID_FIELD_MENU`: its 0xf000 comes out of the zone's field heap
  (`GetFieldmapZoneHeapSize` less 0xf000 is `HEAPID_FIELDMAP`), so 8 KB more there is 8 KB less for the field on
  every map (here 241,768 bytes of `HEAPID_FIELDMAP` free and 110,696 of `HEAPID_USER`, but the tightest maps weren't
  measured); the arena isn't involved.

### Party's menu (2026-12-05)

The user's design: the Party page replaces the party screen. A touched Pokémon is selected (its frame flashing to the
bright look and pulsing between two, `party_slot.png`'s looks since 2026-12-06, its icon bouncing as the party screen's
selected plate's), every other slot fades,
and a column of small hexagon buttons opens over the other column's slots with the party screen's field menu in its
order (SUMMARY, POKéDEX, FIELD MOVES, SWITCH, ITEM), FIELD MOVES and ITEM each a second column with CANCEL back
(plugins.md, C-Gear, "Party's menu", has the behaviour and the proof). The first version (the same day) had a panel
in the middle with every field move in it and CANCEL; the user reworked it the same night.

- **What it reuses rather than redoes:** GIVE goes through the bag's Give mode and the party screen's own giving (its
  messages, its "switch the items?" question, mail and the form changes) by starting the app chain at the bag with the
  slot, and the party screen ends after its message (`cgearGive`); READ is the mail app; Fly is the Town Map's fly mode
  with the Pokémon's slot; every other field move is `CheckAllowHMEvent` and `CreateHMEvent`, as the party screen's
  result is turned into an event by the field. What is done on the page: SWITCH (`PokeParty_SwapPkms`), TAKE and
  sharing HP (Milk Drink, Soft-Boiled), each with the party screen's rules, their messages in the field's window
  (global scripts 10148 and 10149, the party screen's words).
- **Drawing:** the buttons are on the bezel's BG, so they cover the other column's slots solid where they are
  opaque: `party_menu.png`'s own tiles (32 at most, the user's 4, loaded when the menu opens), and each label a canvas
  only of the cells its letters cover (about 10 characters a label), from the page's free characters to the change's
  clock and then the loading screen's (82, which nothing uses while the page shows). At the art's budgets Party ends at
  571, so 173 characters are free: the piece and 8 labels and a pressed one's fit. Their colours are BG rows 10 and 11
  (the pressed button in the piece's second palette), after the frame's two. Clearing the column puts the slots' HP
  bars and levels (also on the bezel's BG) back.
- **The labels' colours (2026-12-06):** they printed in 1 (letters) and 2 (shadow) of the button's palette, the page
  arts' text slots. The user's sheet was drawn from the party screen's button (`031.pal` row 1, the large template's
  palette), where 1 is a dark grey (41, 41, 41) the button doesn't use and 2 the button's grey edge (156, 156, 172), so
  the labels came out dark letters with a grey shadow, grey as a whole (the party screen itself prints its labels in 14
  and 15, white and grey, which are the theme's here). Now the labels print in 1 and 3 (`MENU_LABEL_LETTER`, `_SHADOW`),
  two slots the art leaves out (the build refuses a sheet that draws with them), which the page fills in both palettes
  with the art's own text colours (row 4's 1 and 2, white and near-black) when the menu loads: the labels look like the
  page's other text whatever the sheet's palette, normal and pressed. `party_menu.png`'s 1 and 3 hold the same colours
  for the previews.
- **The column:** one column of 8 by 2 cells a button, over the other column's slots so that the selected one shows
  whole: the slots' columns are 104 wide from x 24 and 128 and the cells 8, so it can't be centred on them; since
  2026-12-06 (the user's choice) x 136-199 and 56-119, a cell nearer the selected Pokémon's side (x 144-207 and 48-111
  before, 4 pixels nearer the middle). Down, it is centred on the slots' block (y 33-160 with the stagger, its middle
  97, as before) on the cells' grid: from row 12 less a cell a button. The most buttons is 8 (the party screen's FIELD MOVES menu holds 7
  moves and CANCEL), y 32-159, inside the bars (y 26-168); the Pokémon's own menu has 5 at most.
- **The fade, and the palette rows it takes:** the other slots' cells go to faded copies of their rows and their icons'
  colours are written over faded (the colour-effect registers would dim the frames' blend too: they do one effect at a
  time). Party's BG rows: 0 the bezel, 1 the grid, 2 the faded frames (the DexNav marks'), 3 the badges and a prestige
  level, 4-7 the art (Party's uses 1), 8 the frame, 9 the selected frame (its looks, written every VBlank: below), 10-11
  the menu, 12 the game's colours, 13 the
  faded text (the art's first row), 14-15 the faded HP bars and badges (the loading screen's: the next change's VBlank
  sends its colours again before it shows anything, and `swapcheck.py` found every frame of the changes the same).
  The copies are made from palette RAM once the page has shown. OBJ rows: 0-5 the icons (written over, faded, in the
  VBlank that sends the cells), 6 the item marks, 7 their faded copy, 8-11 the status icons. So it fits with no row to
  spare beyond the art's 5-7 (which a page art of more palettes would use).
- **The selected frame's looks (2026-12-06):** the party screen's selected plate (`plist_sys.c`'s
  `PokeList_UpdateGlow`, every frame at 60 a second) is in its own palette row, flashed toward white on each
  selection (`flashTimer` 12: its level 1 up to 6 and back to 0, each step 2 of 31 added to every channel but 2-4) and,
  for as long, its colours 2-4 pulsing between a glow and a base colour by a sine (`glowAngle` 0x400 a frame, 64 frames
  a cycle, held at 0xc000, the glow, when paused). The user drew the looks instead: a bright flash and two pulse
  states (`C-Gear-Party.png` 2026-12-06 14:15), the slot's shape recoloured (every index of the slot is one index in
  each look; checked by the build, `party_slot_looks()`). So the slot's tiles are shared and a look is 16 indices
  (`CGearPartySlotLooks`, the member's last piece, 48 bytes): the look's colour for each of the slot's indices, taken
  from the slot's themed row in palette RAM, so the theme's slots follow the bezel in every look. Row 9 is written in
  every VBlank while a Pokémon is selected (`CGearParty_ShowSelectedLook`, from `CGearParty_VBlank`): the pulse, a sine
  from the first state (angle 0xc000, the plate's held glow) at 0x400 a VBlank, mixed channel by channel between the
  two, then the flash mixed over it by the plate's levels (1-6 and back over 12 VBlanks after the selection). Only one
  slot is selected at a time, so one row serves (four rows of looks would have needed three more than Party has; four
  sets of tiles, 54 more than the slot's 18, past the slot's budget of 65, and no in-between steps). Cheaper than either and exact: the
  user's four hexagons have the same shape and one colour each for each of the slot's indices. py-desmume (e22/t1.py):
  row 9 a frame from the selection, the flash peaks 6 VBlanks after it and ends at 12, the pulse's cycle 64; the
  cells change to row 9 in the frame row 9 is first written (`sel0_sheet.png`, the screenshots' `flash_pulse_frames`).
- **The stagger (2026-12-06):** the party screen's plates are a tile lower in the right column (`plist_plate.c`'s
  `sPlatePos`: rows 1, 7, 13 and 2, 8, 14), the whole plate. Party does the same with the whole slot (frame, icon,
  text, bars, marks, touch area): the right column `SLOT_STAGGER` (8) lower, the block moved up 4 (`SLOT_TOP` 37 to
  33) so that it stays centred between the bars (the hexagons y 34-159, 8 rows clear above, 9 below, as 12 and 13
  were). A stagger of a whole cell keeps both columns the same pixel under the 8 pixel grid (1), so the frames' one BG
  scroll serves both, and no shifted copies of the slot's tiles are needed (a column offset that isn't a multiple of 8,
  such as 3 each way, would need a copy of the slot's tiles shifted by it, as Pocket's 4-pixel copies, about 20 more
  tiles, or a per-scanline scroll). The user's art needs no change.
- **The button art:** the party screen has no small button. Its menu buttons (`AppTaskMenu`, `app_taskmenu.c`) are 9
  frame tiles of `app_menu_common`'s `032.png` stretched to 13 by 3 tiles (104 by 24); every app's task menu is the
  same, and `plist`'s own graphics have only the plates and bars. The large one is exported for the user
  (`templates/party_menu_button_large.png`).
- **The overlay:** Party with the menu is 6.8 KB. Overlay 82 had 1.6 KB free beside the DexNav, 85 6.3 KB beside Map
  (it came out 0x320 over the slot's top, which would have cost the arena as much). Map (2.6 KB) fits in 82 beside the
  DexNav, so Map moved to 82 and Party took 85 alone; the host builds Map's branches into 82's copy and Party's into
  85's. The DexNav keeps a 40-actor unit (Map's 73 only when Map shows), so its heap is unchanged. The rework (one column, the fade, the bounce) took it to 0x39c0, still under
  overlay 79's top; the looks, the labels' colours and the stagger to 0x3b40 (2026-12-06), still under it (0x4400), the
  arena unchanged (0x3a00).
- **The heap** (`HEAPID_FIELD_MENU`, the e16 method; e20/menuheap.py and measure.py, after the rework e21/): Party at
  rest 21,336 bytes free (22,184 before), the 10-button menu open 15,288 at its least; after the rework 21,388 at rest
  and 16,124 at the least with a menu open (the field moves' 8 buttons, or CANCEL back from them); with the looks
  (2026-12-06, e22/menuheap.py) 21,340 at rest and 16,076 at the least (48 bytes, the looks). The page changes,
  with Party (the rework's the same within 50 bytes: Party → Map 11,060 and 10,228):

| Change | Free; largest (2026-12-04) | Free; largest (with the menu) |
| --- | --- | --- |
| Home → Party | 20,512; 20,512 | 19,664; 19,664 |
| DexNav → Party | 15,576; 14,220 | 15,576; 14,220 |
| Pocket → Party | 20,512; 19,204 | 19,664; 19,204 |
| Map → Party | 20,512; 18,016 | 19,664; 18,024 |
| Party → Home | 18,384; 17,552 (picture: 17,568; 17,460) | 17,536; 16,704 (picture the same) |
| Party → DexNav | 9,572; 9,464 | 9,572; 9,464 |
| Party → Pocket | 14,668; 14,668 | 14,668; 14,668 |
| Party → Map | 11,856; 11,024 | 11,008; 10,176 |

  The other changes are as before (Map's moving to 82 changed none: DexNav → Map 9,432 and 8,076, Home → Map 16,628).
  Each change frame by frame (both configurations): the bezel 0 pixels, the status bar only the clock's minute digit.
- **Not done (yet):** mail's TAKE (the party screen asks whether to send it to the PC) and the item's MOVE; the
  Giratina demo when TAKE takes its Griseous Orb (the form changes without it); the follower's recall and send-out
  when SWITCH changes the lead (it comes out on the next step).

### Preparing the X focus (2026-12-06)

- **The battery on the status bar.** The original C-Gear showed the battery as a sprite in its right-hand circle:
  in DSi mode its own animation (4) with four frames by `sBatteryFrames[level]` (levels 0-1 frame 0, 2-3 frame 1, 4
  frame 2, 5 frame 3), in DS mode the default animation's two frames, OK (level 5) or low. The level is the system's
  (`GCTX_HIDGetBatteryLevel`, `src/gfl/ui.c`): every 600 VBlanks, `PM_GetBatteryLevel` (0-5) in DSi mode,
  `PM_GetBattery` (high or low, stored as 5 or 1) in DS mode; 5 until the first read. The pages hid the circles, so
  the battery is now **three dots under the date**, drawn into the date's canvas: no characters, palette rows or OBJs
  of their own, and the page changes' copy of the date carries them (the change prints the date with the page left's
  bars). Options weighed: an OBJ (Home's unit has no spare actor and the pages' OAM rows are taken), BG tiles of their
  own (characters from a page's budget and a cell row that would clash with the date's descenders, y 16-18), and
  pixels in the date's canvas (chosen: the cells exist, a redraw is the date's 12 characters). The colours are the
  art's text slots and a theme slot, which every page's palette has: lit 1, empty 2, the warning 13. A red warning
  would need a colour the arts don't share (their 3-12 are the user's, 12 the Map's route lines), so it is the theme's
  highlight; the user can choose others (the three `BATTERY_*` colours in `paperwhite2_cgear_bars.c`). A blinking
  warning was left out: the change's still copy would make the dot jump when the next page starts.
- **Save from Home.** The report's No changed the touch screen to the field menu (its origin in the original) and the
  C-Gear's event changed it back, so the field menu showed for 7 frames between two black fades (py-desmume). The
  report now goes back to the screen it came from (`openedFrom`), so from Home it is the report, black, Home.
- **Home's clock actors.** Home kept updating its off-screen clock, date and battery actors every frame
  (`CGearSw_UpdateClock`, the hack's date digits included); in hack builds the function is empty, which paid for the
  dots: overlay 79 0x4400 to 0x4300.

### The X focus (2026-12-06, first pass: the framework and Home)

The user's design, all decided: X on the C-Gear's pages focuses the touch screen instead of opening the field menu;
anywhere else (NoGear before the C-Gear or with it off, the Entralink, any other touch screen) X opens the field menu
as before, and X is refused wherever the field menu's is (events, the dowsing screen).

- **How it works.** The field's X (`src/ov036/fieldmap_event.c`, both the grid's and the rails' checks, where
  `EventFieldMenu_Create` would start) makes `PaperWhite2_EventCGearFocus_Create` when the touch screen is the C-Gear's
  (`FLD_SUBSCREEN_ID_DEFAULT`). The event (`src/paperwhite2/ov012/paperwhite2_cgear_focus.c`, overlay 12, loaded
  while the field and its apps run) has three steps:
  - *start*, once the touch screen is ready: the actors stop, the top screen darkens and shows the menu's arrow bar
    (`FieldSubscreen_LoadBackdrop`, the field menu's own), and the field's touch screen is focused
    (`FieldSubscreen_SetCGearFocus`, `CGEAR_FOCUS_ON`), with the menu's opening sound;
  - *run*: X, a page's B at its top level (the page sets `CGEAR_FOCUS_ENDING`) or a screen other than the C-Gear's
    ends it: the top screen as the cancelled field menu leaves it (`FieldSubscreen_ResumeField`), the actors move,
    the menu's closing sound. The field checks for events before the events run in a frame, so the X that ends the
    focus doesn't start it again. Each frame the event also asks the page for an event (`FieldSubscreen_CheckGameEvents`,
    what a touch or A started), and if there is one it ends the focus as a touch leaves the field (`CGEAR_FOCUS_NONE`)
    and runs it as its child;
  - *app*: back from that event, the C-Gear is focused again if it was an app that closed the way the field menu's
    apps return to the menu (the app call's `eventType` 0: B out of the bag, the trainer card, the Pokédex, No at the
    save); after anything else (a save made, a field move, an item used, a message) the focus has ended.
- **The page stays lit.** An event darkens the C-Gear's pages; while focused the field's touch screen hands the page
  `active` TRUE (`FieldSubscreen_CGear_Update`). `CGEAR_FOCUS_ENDING` keeps it lit until the field has no event, so
  that the frame in which the event ends doesn't darken it.
- **Keys on every page.** L and R change tabs as before; START is Home on the other pages
  (`CGearBars_GetKeyedPage(page, focused)`); a page change keeps the focus (the field's touch screen holds it, and the
  next page reads it). On DexNav, Pocket, Party and Map nothing takes a highlight yet: B ends the focus. Party's menu
  (open, or a second Pokémon being chosen) holds B, START, L and R for pass 2, as it holds the tabs.
- **Home.** The controls are the five markers and the six side buttons (`sFocusControls`, by their touch areas):
  - **D-pad** (with the keys' repeat): from a marker to the nearest control that way, the markers where they are now
    (`PaperWhite2_CGearFocus_FindNearest`: of the controls within 45 degrees of the direction the nearest by the
    distance along plus across; else the nearest further off; a weight on alignment alone left the middle marker
    unreachable from the corners); from a side button up and down its column (left: trainer card, follower, save;
    right: edit, pictures, options; nothing past the ends), and toward the rings the nearest marker that way. Every
    control is reached (py-desmume: right, right, right, down, down, down, left ×4, down, down, right, up visits all 11).
  - **A** presses the highlight as a touch (the same switch, `CGearSw_GetKeyedButton`); a touch moves the highlight
    to what it pressed. **B** leaves the edit mode or ends the focus. **START** saves where the save button shows.
  - **The look:** a highlighted marker shows the rings it has in the edit mode (`MARKER_EDIT`); a highlighted side
    button pulses between its normal and pressed palettes (`ClActor_SetPalette` row 0 or 1, 12 updates each, about
    0.4 s at the field's 30 updates a second). No new art.
  - **The default:** where the last focus left it (each page's last highlight, kept in overlay 12 through the apps),
    the first marker (the Pokédex) before any; the edit button while editing; never the hidden save button.
  - **The edit mode** works as before by touch; while focused the highlight stays on the edit button (A or B leaves
    the mode, the D-pad does nothing), and the focus's end leaves the mode too. After a marker is moved the D-pad
    finds it at its new place.
- **The restrictions are the field menu's.** `FieldMenu_HasItem` (`src/ov036/field_menu.c`) asks the menu's own
  `FieldMenu_GetMenuType` and item table whether the menu has an item here and now; `PaperWhite2_CGearEvent_CanOpen`
  uses it for the Pokédex, the party, the bag, the trainer card, the options and saving (before, the C-Gear's own copies
  of those checks). Where the menu has no Save (the Union Room, Royal Unova, while the season syncs) Home hides the save
  button (its actor, its touch, its highlight and START); the markers that can't open stay dimmed as before and can be
  highlighted (A gives the refused sound, as a touch).
- **The return after an app** (decided here): focused again after an app closed as the field menu's apps return to the
  menu, with the highlight where it was (the bag's marker after the bag); unfocused after anything that acts. As the
  touch path did, the C-Gear is dark while the app's return fades in and lights again when focused.
- **Cost:** overlay 12 +0x240, 36 +0xa0, 79 +0x3c0 (the slot's top): the DS arena 0x3de0 → 0x3740 for the focus
  (0x3700 with the battery's rework). `HEAPID_FIELD_MENU` unchanged (Home 27,336 free focused and not; the focused change
  to DexNav's least 9,572, as unfocused).
- **Pass 2:** each other page's controls in `CGearFocusPoint`s with `PaperWhite2_CGearFocus_FindNearest` and its
  default and last highlight (`PaperWhite2_CGearFocus_Get/SetHighlight`, by page); Party's menu levels for B (the
  submenu, the menu, the selection) and L/R through the party while its menu is open (the hook is the host's
  `CGearParty_IsBusy` early return in `CGearPages_Update`); X closing a page's open menu as it ends the focus.

### The X focus, pass 2 (2026-12-06: DexNav, Party, Pocket and Map; Home's fade and follower)

The user's design, all decided: X closes any open page menu as it ends the focus; B goes back one level and at the top
ends the focus; touches keep working; the highlights follow the flicker rule (a cell's screen and its colours change
in the same VBlank, no frame shows another control's look).

- **The host.** `CGearPages_Update` sets `CGearPageContext`'s `focused` (focused, taking touches, no request pending)
  before the page's update and clears `keysTaken`; a page that used B, L, R or START sets it, and the host then does
  nothing with the keys (B ending the focus, START to Home, L and R to the tabs). Party's busy menu still holds the
  tabs' touches. Each page keeps whether it was focused in its last update and acts on the edges: the start puts its
  highlight, the end (X, B at the top, an event) takes it off and closes a menu.
- **Home's side buttons, the fade (the user's).** The first pass toggled the button between its rows 0 and 1 every 12
  updates, so a newly highlighted button could show its normal colours for 0.4 s. Now the button takes OBJ row 14 (mode
  1, absolute: `ClActor_SetPalette(actor, 14, TRUE)`; Home's palette fade buffers rows 0-13 only, and 14 and 15 were
  zeros on Home), and `CGearSw_VBlankTask` fills it after the fade's transfer: each colour BlendColors' sixteenths from
  the pressed row's towards the normal row's, by (t/32)² of a 64-VBlank triangle, from the VBlank the highlight came
  (`focusStart`). So the first frame is fully pressed, the colours stay near pressed most of the cycle and touch the
  normal ones once a second. Moving between buttons: the old one's OAM goes back to row 0 and the new one's to 14 in the
  VBlank that also writes row 14 at its start (py-desmume, frame by frame: both in one frame). The press's animation
  can't change the look (mode 1 ignores the cell's palette); each update sets the row again.
- **Home's follower switch while focused** (reworked the same day, pass 2b below). The follower can't switch while an
  event holds the field (its update gives up with an event running, and the scene pauses it), and the focus is an
  event, so a switch asked for while focused was dropped. The first version ended the focus, asked for the switch once
  no event ran, held the grid's controller meanwhile and focused again after (about 2.3 s with the top screen lit, A, Y
  and START free to start field events, and on rails the player could walk). Since pass 2b the follower lets this one
  request through under the focus's event, and the focus stays.
- **Map.** The Fly button's highlight is its pressed row (row 15) faded as Home's (32 updates a cycle, the field's 30
  a second), in `CGearMap_UpdateHighlight`, which also writes the row's own pressed colours when there is no highlight
  (the fly mode's look). A opens the Town Map's fly mode (`FIELD_APP_TOWNMAP` with `PAPERWHITE2_TOWNMAP_FLY_PARAM` plus
  the first Pokémon that can fly, as Party's Fly; through the host's `CGEAR_REQUEST_FLY` with `CGEAR_MAP_FLY_TOWN_MAP`,
  so the C-Gear event's Town Map check (the item) doesn't apply); B in the map comes back focused (eventType 0).
- **DexNav.** The chosen Pokémon is the highlight: focused, the page chooses the first of the page shown whenever none
  is (focusing, a method's or a page's change, a touch off the icons), without the touch's sound. The D-pad: up and
  down within the column (since pass 2b, down to a shorter last row goes to its nearest cell), left and right within
  the row and past its ends to the page before or after where there are several (the same row's far end there, the
  last Pokémon if that row is shorter; nothing with one page). SELECT: the next shown method after the current one,
  wrapping, its special method where only that has Pokémon. Y: the star, as its touch (refused without a special
  method). A: the touch of a chosen cell does nothing, so A does what the name's touch does, the seen Pokémon's
  Pokédex page; refused for one not seen.
- **Party.** The hover is the selected look without the menu: the slot's frame in the selected row (the VBlank writes
  its flash and pulse while a slot is hovered too) and its icon bouncing, from the hover's own start. The D-pad uses
  `PaperWhite2_CGearFocus_FindNearest` on the slots' middles, which follows the stagger (right from the left column's
  first slot is the right column's first; down is the next in the column). The menu's highlight is the pressed look:
  a button's whole width on one of two canvases used in turn (`labelCanvases[MENU_BUTTON_MAX]` and `+1`, their
  characters kept from the first draw and their rows moved), so the button the highlight leaves (back to its own label)
  never shows the next one's label in the frame between. B from a submenu (`menuReturn`) highlights the button that
  opened it. L and R reselect the next or last Pokémon (`CGearParty_Select`, its menu at the other column when its side
  changes), focused or not, since the tabs wait while a menu is open. **A glitch found and fixed:** a menu shown in
  place of another (FIELD MOVES, ITEM, CANCEL, B, L, R) reset the labels' characters to the start of their range and
  wrote the new labels at once, while the screen kept the old menu's cells until the next VBlank: two frames of mixed
  labels (py-desmume, frame by frame; also by touch since 2026-12-05). The labels' characters now go round their
  range (after the clock's, the loading screen's, then from the start), so a new menu's labels take the characters
  after the old one's (only two menus together larger than the range could meet again; the frame-by-frame checks of
  FIELD MOVES, B, L and R showed none).
- **Pocket.** The highlight is a slot of the page shown or a pocket of the bar. Its rows follow the art's palettes
  (`highlightRow`: the bar's highlight, then the hexagons'), so `pocket_art.png` is limited to 2 palettes. The
  hexagon's: the marks' palette blended towards the theme's highlight, 8 to 14 sixteenths over 32 updates, written each
  update; its cells are the slot's without the columns it shares with its neighbours (in a row 4 pixels off the grid
  the meeting cells hold both hexagons' edges). Since 2026-12-07 the hexagon's looks are the user's ("Pocket's looks",
  below), with its meeting cells lit too. The bar's: the bar's palette with the icon's colours changed (pass 2b:
  5 → 15, 9 → 13, 6 → 14, the bar's 8 kept; before, 6 and 9 → 14 and 8 → 13), the cells `sPocketIconCells`
  (checked by the build, `pocket_bar_check`). **The cells check:** the icons' cells hold only the icon's 5, 6, 9 and
  the bar's 2 (its edge line), 7 (its top line) and 8 (its grey); no cell mixes two icons or the bar's slanted ends
  (which use 6 and 9 too, outside the checked columns). The Items icon's edge pixel at x 47 and Medicine's at x 79 sit
  in the cell before, so their boxes are 3 and 2 cells wide (the others 2); a separate icon sheet isn't needed. The
  D-pad: across, only the row's own items, and past its ends the page before or after (the same row's far end);
  up and down, the nearest item or (down from the last row) pocket; on the bar left and right, up to the items. The
  remembered item: `CGearSettings`' `pocketItem` (two spare bytes, low and high), written whenever an item takes the
  highlight; focusing finds it in the Free Space, shows its page and highlights it, else the first item.
- **Cost:** overlay 79 +0x140 (the arena 0x3700 → 0x35c0); 82 0x3f80 → 0x4320, 84 0x3560 → 0x3b80, 85 0x3c60 → 0x3fe0,
  all under 79's end (0x02226600; 85's end 0x022263a0); no BSS outside the pages; the save's two bytes. Heap
  (`HEAPID_FIELD_MENU`, py-desmume through the focused pages and their changes): least free 9,432, least largest block
  8,076 (the page changes, as before); Party with a menu focused 15,816, DexNav 18,228, Pocket 23,080, Home 27,328.

### The X focus, pass 2b (2026-12-06: Pocket's icon colours, DexNav's Down, the follower under the focus)

Three fixes the user asked for after pass 2.

- **Pocket's bar icons.** The highlight recoloured the bar's light grey (8) too, so the icon's whole cell box turned
  the theme's colour. Now only the icon's colours change, read from `pocket_art.png`: 5 (57, 65, 82), the icons' dark
  grey, → the theme's darkest (15); 9 (127, 131, 148), the medium grey round each icon (its anti-aliased edge) and the
  Free Space icon's inner lines, → the theme's brightest (13), so those lines stay readable as light lines on the dark
  icon; 6 (82, 90, 106), the Free Space icon's top and bottom bands (one shade above 5), → the theme's middle (14), to
  keep that shading; the bar's 8 and its lines 2 and 7 keep their colours. The tap's flash is the same row. py-desmume:
  each icon highlighted in turn (`focus2b_pocket_icons.png`, the last row unfocused) and the Free Space pocket's tap
  frame by frame (`focus2b_pocket_tap.png`).
- **DexNav's Down.** From a cell with none below, Down went nowhere; now it goes to the next row where it has any cell,
  to its nearest: the rows fill from the left, so that is the row's last (a text cursor going to a shorter line). Only
  a page's last row can be shorter, so Up is unchanged, as are Left, Right and the page flips. py-desmume with the list
  made 13, 16 and 25 long in RAM: 8 → 12, 11 → 15, and on the second page 23 → 24 (`focus2b_dexnav_*.png`).
- **The follower under the focus.** The follower's update (`UpdateBefore`, `paperwhite2_following_field.c`) skipped
  the switch while an event paused it (`!paused`); the focus's event pauses it like any event. Now that one check lets
  the switch through while the C-Gear's focus is on (`IsCGearFocused`: the field subscreen's `CGEAR_FOCUS_ON`, which
  only the focus event sets, and which it clears before any event it starts, so it is the only event running then).
  Three things follow from the pause, each only for this switch: `CycleFollower` reads the follower's state as the
  one the event's end gives back (`FollowingScene_GetResumeState`: the pause shows `EVENT_PAUSED`); the scene isn't told
  the old actor's delete as the event's (`FollowingScene_SetSwitching` around it; the scene otherwise recalls the
  follower when an event deletes it, which ended the switch at once in the first try, `REASON_SCENE`); and the new
  follower is built during the pause (`sCycleFocused`, while the focus is still on) and paused at once as the scene
  pauses one (`FollowingScene_PauseAs` with its state), so the event's end hands it back following. Every other lock
  is as before (the reasons, talk, fades, rails, surfing, the large follower's ball, other events). Home's follower
  button just asks for the switch, focused or not; the `FOLLOWER_SWITCH_*` path (the focus's end and new focus, the
  grid's hold, 15 updates' wait) is gone. py-desmume, frame by frame with left held from the 20th frame and Y at the
  60th: Pignite recalled from frame 2, Klink built at 34 and sent out with the flash, the top screen dark with the arrow
  bar throughout, the player's position unchanged, Y doing nothing, the follower button's highlight on throughout
  (`focus2b_follower_switch.png`, `focus2b_follower_button.png`); X then ends the focus and Klink follows the player
  down (`focus2b_follower_after_walk.png`). X pressed during the recall ends the focus and the switch finishes on the
  free field as a normal one; an unfocused touch switches as before.
- **Cost:** overlay 36 +0xa0, 79 −0xe0 (the arena 0x35c0 → 0x3600); 82 and 84 unchanged; 82, 84 and 85 still end
  under 79's (85 by 0x180).

### The battery's dots, reworked (2026-12-06, the user's)

The group is 11 pixels wide, centred under the date's letters (the printed date's width from `GFL_FontGetBlockWidth`:
x 196-206 under "Dec 6", whose letters are x 191-210; before x 195-204), y 20-21: in DSi mode three dots of 3 by 2, in
DS mode two bars of 5 by 2 (the DS only tells full or low), each 1 apart. Lit dots are the letters' colour (the art's
1, or the theme's 13 with the highlighted date); empty ones the art's 2; at the lowest level the first dot or bar is
red, the art's colour 10, unused in every page's art and set to (232, 56, 56) in each (the user sets it in their
palette too, README item 3). Still in the date's canvas, so the page changes' copy keeps it (seven changes, 0 status
bar frames changed).

### Party, round 4 (2026-12-07: Pocket's corner, the party screen's HP bar, drag to switch, RESTORE)

- **Pocket's corner:** the user's `C-Gear-Pocket.png` redraws the Pocket tab's corner pixel at (196, 167), which reaches
  one pixel up into the Free Space icon's cells, from the icon's 5 (lit white with the icon) to the dark grey 3. The
  bar's check now refuses only an icon colour (5, 6, 9) outside the icons' cells; other colours may share them, since
  the highlight's row changes only 5, 6 and 9.
- **The HP bar** is the party screen's, measured on it (py-desmume, the real screen beside the page): label 15 by 7,
  outline 50 by 4 starting under the label's last column, fill 48 by 2 (2 rows, the second darker; the user remembered
  3: the outline makes it look so). The label's characters come from the archive, and the colours sit in
  `game_colours.png` in the file's own indices, so nothing is remapped. 9 cells a slot on the bezel's BG (row 2), 2
  more than before, so the page's characters grow by 12.
- **Drag:** a tap now opens the menu on release (a press can't be told from a drag before it moves). The target's pulse
  uses the menu's first BG row, free while no menu shows, so the drag needs no palette row of its own. Moving the icon
  costs nothing (an OBJ), so it follows the stylus.
- **RESTORE:** one function in overlay 12 for any screen (the logic and its choice in items.md). It reads each candidate's
  item data once (an archive handle, about 1 KB of the page's heap for the list while it runs), then chooses from the
  list in RAM, item by item, so 8 Potions cost no more reads than 1.
- **Room:** overlay 85 could not stay under overlay 79's end: 0x200 past it, plus overlay 12's 0x3c0, 1,472 bytes of
  arena (0x3600 → 0x3040). Moving Party's field-side code to overlay 12 would not help: overlay 12 is in the arena's
  chain too.

### Party, round 5 (2026-12-07: the press's look, the empty dragged slot, the follower on a new lead, the item mark, the HP bar's fit, the bold level; the party screen's RESTORE and drag)

- **The press:** the slot shows the flash's peak from the press's first frame, so a touch answers at once though the
  page can't tell a tap from a drag until it moves; the tap's selection continues from that peak.
- **Picked up:** a dragged Pokémon's slot keeps only its white hexagon: the four canvases' cells point at the clear
  character 0 (no characters change), and `CGearCanvas_Flush` puts them back.
- **The follower:** the lead's change is asked of the follower's own switch (its recall and send-out) rather than
  left to its 30-frame check; the X focus's allowance is the follower button's, not a new one.
- **The HP bar** fits inside the hexagon with 4 pixels to spare (2 left, 1 down); the label's 7 rows stay in one
  cell row, so the move costs nothing.
- **The level** is drawn with the party screen's own font (font 3), on the bezel's BG in the game's colours, so the
  user's art palette never holds it; gold takes the same two indices in the badges' row. Its font costs about 1.2 KB
  of the page's heap.
- **The party screen** reuses RESTORE from overlay 12 and the screen's own switch, slide and glow rows; only the
  pick-up (hiding the plate's text window and actors, the icon over everything) is new.

### Party, round 6 (2026-12-07: rapid lead swaps, the level and HP 2 pixels left)

- **The follower:** a lead's change during the follower's switch waits for its end and is then at most one more
  switch (following-pokemon.md, "Rapid lead swaps"); the page itself is unchanged and never holds a swap back.
- **The level and HP** are 2 pixels left, which centres them in the slot by the user's measure; the level's canvas
  starts a cell earlier for it and is a cell wider for a prestige level, 12 characters and 384 bytes of heap in all.

### Pocket's looks (2026-12-07: hover and tap, the user's `pocket_marks.png`)

- **Like Party's slot:** the looks are the hexagons recoloured, so only an index map a look is packed and the lit
  hexagon's palette row is written each VBlank from the marks' row (the bezel's theme in every look). The fade is
  Party's pulse (a sine, 64 VBlanks a cycle) between the normal look and the hover look; the tap look is shown
  whole, with no fade, from the first frame of a touch (as Party's press shows the flash's peak), and the item is used
  on release rather than on the press.
- **The meeting cells:** a cell holds two hexagons' halves and one palette row, so the lit hexagon's meeting cells
  switch to a copy whose other half is in spare indices that the lit row gives the normal colours (three versions of
  each meeting cell; tiles are cheap: 13 of 88). The other ways cost more: two lit rows (no free BG row with a
  2-palette art) or copies of the looks' tiles.
- **Split indices:** a look that colours one pixel of an index differently from the rest (the user's wide hexagon's
  top-right corner) costs that pixel its own index instead of a refusal; the build says when the 12 free indices run
  out.
- **A on an item** shows the tap look for 6 updates before using it, as a pocket's button flashes.

### Final touches (2026-12-07: the user's test on a real 3DS)

- **Pocket's sheet and hover:** the user fixed the stray corner pixel, so the split index isn't needed (the mechanism
  stays). The focused hover starts at the hover look and stays near it, the same shape as Home's side buttons' fade
  (the square of a triangle), so a highlight reads at once instead of fading in from nothing.
- **Party's touches under the focus:** a touch behaves as without the focus (press, drag or tap on release), since the
  focus is a keys mode, not a touch mode; only the cursor follows the touch (taken away while pressed, given back on
  the dragged Pokémon or kept by the menu). The drag threshold is 6 pixels for fingers, on the page and the party
  screen alike.
- **Saving from the focus:** the save dims the top screen as the focus does, so the focus hands the dimming over
  instead of undoing it (and No hands it back): one dark top screen from X to the focus's end, no flash. The hand-over
  is only for the save; every other event the focus starts gets the field undimmed as before.
- **The follower's controls moved to Party:** Home's follower button cycled through the party; the Party page's
  FOLLOW names the Pokémon directly and RECALL turns following off as SELECT does, so the button's place is Home's
  Xtransceiver shortcut (the user's icon), dimmed like a marker whose app can't open. FOLLOW is the old cycle's pick in
  every rule (it outlives lead changes), reusing the cycle's switch path and its coalescing.
- **The pick until an area change (the user's decision):** a FOLLOW pick outlives menus, battles and the save and ends
  at an area change, read as any warp: the same line the summon token draws between a return (the same zone and tile)
  and a map change, so a field that comes back where it closed is the same place, and a door, a gate or Fly is
  another. Walking across a zone line on one map isn't a reload, so it keeps the pick (no seamless line was reachable
  by the debug warp in py-desmume; the runtime has no hook there). The pick rides in a resident token of its own, not
  the save: a reset starts with the lead.
- **SWITCH's look:** choosing the second Pokémon reads as a drag: the first held in white, the target pulsing. Each has
  its own palette row, since a shared row let the cursor's flash show on the first (the white-flash bug).

### The pages at the slot's start (2026-12-08)

- **Party (85) and Pocket (84) start where Home (79) does:** the build kept them after overlay 83 (the beacon view's
  common code, 0x600 bytes), as in the original, where 84 and 85 were loaded with it. The hack loads each page's
  overlay alone and never shows the beacon view or the Funfest mission view, the only modes that load 83 with them
  (plugins.md, Memory, "The original's layout is kept": `PLACED_AS` in `tools/build/plugin_lcf.py`), so they now
  overlap 80, 81 and 83 as Home does, and the arena gained 0x600. The slot's pages now all start at 0x02218460: 79
  and 85 are 0x4820 (both the slot's top, so either one's growth moves the arena), 82 0x4340, 84 0x3e40 (0x9e0 under
  the top).

### The berry page (2026-12-16; follow-ups 2026-12-17)

The interaction menu's berry page (plugins.md, "The C-Gear's berry page"; design/pokemon-interaction.md 6.5): the
loading screen's art with the user's optional frame (`berry_page.png`), the berry's name, count and the species'
flavours on the left, its chart and labels on the right and its description across the bottom, while the berry list
is open. Built as a mode of the page shown, not a page of the slot: a page change frees the page (its state with it)
and pauses the top screen twice, and the mode needs no overlay of its own.

- **What it lends, and keeps:** everything it writes is kept first and put back in one VBlank:

| | Written | Kept |
| --- | --- | --- |
| Bezel's BG (BG0) screen | the bezel, the loading screen's cells (its middle's grid tile in every canvas cell, so no spinner), the status icons, the canvas's cells | the GFL buffer, 2 KB |
| Art's BG (BG2) screen | the page's art and clock (its status bar shows where the loading screen is clear), the loading screen in the bezel's cells, the canvas's cells under the bezel | the GFL buffer, 2 KB |
| BG1, BG3 | hidden (their screens' 128 characters' worth lent as a last range) | the BGs shown (`DISPCNT`) |
| Characters | status icons 620-661 (42), loading screen 686-767 (82), the canvas's background's and berry's from the pool | VRAM, 124 + as many as used |
| BG palette rows | 13 (the berry page's), 14 (the loading screen's), 1-2 (the user's art), 8-11 (status icons), Home's 4-7 (its art lit) | all 16 rows, 512 bytes |
| Blend | `BLDCNT` 0 (lit) | `BLDCNT` |

  The page's clock characters (pages 662-685, Home 488-511) and its art's (pages from 40, Home from 307) aren't
  touched, so the status bar stays the page's and the bars keep it current.
- **The pool** (characters only BG1 and BG3 show, hidden while it shows), at the budgets; the berry page uses a
  canvas's 476 at most:

| Page | Lent | Pool with BG3's and BG1's screens (128) |
| --- | --- | --- |
| Home | 40-306 (the merged rings and the sheet's place) and 512-619 (the picture) | 375 + 128 = 503 |
| DexNav | after its art (272 at most: from 312) to 619 | 308 + 128 = 436 |
| Party | after its art (85: from 125) to 619 | 495 + 128 = 623 |
| Pocket | after its art (206: from 246) to 619 | 374 + 128 = 502 |
| Map | after its art (296 by default: from 336) to 619 | 284 + 128 = 412 |

  What it takes: the **background** first (the chart without a shape, 44 different tiles, and the user's art, at most
  96: `BERRY_PAGE_BUDGET` in `cgear_pages.py`), then a **berry's** different tiles (215 at most in py-desmume: Aguav,
  three lines of description; 236 with a test art under the text). 44 + 96 + about 240 is about 380, under the 412 of
  the Map page at its default budgets. The Map's three pieces share 580 tiles in any split, so a Map art past 328 tiles
  would leave the berry page less than that: cells past the pool show their background (the berry's text and shape
  there are missing). With today's Map art (263) the pool is 445.
- **The user's art (`berry_page.png`):** x 16-239, y 32-167 (the canvas), clear over the chart's cells (x 136-215,
  y 48-119), 2 palettes at most (rows 1 and 2), each palette's 1-2 (text) and 3-4 (the grid) the loading screen's, 96
  different cells as drawn over the grid (flips count apart). The text's boxes are in plugins.md and
  `res/paperwhite2/cgear/README.md`; `templates/berry_page.png` shows them.
- **Heap:** `HEAPID_FIELDMAP` (the field's, `Field_GetHeapID`), not the touch screen's: 98 KB while it shows (the
  struct with the screens and palette kept 12 KB, the kept characters 19 KB, the canvas 15 KB, the chart's cache 12 KB,
  the small font's glyphs kept 11.6 KB, the two fonts' preloaded glyphs 8.2 KB and widths, the loading screen's and the
  art's pieces, the background's tiles, the banks), 15 KB more for a moment while the user's art is drawn in; 63 KB
  before the 2026-12-17 changes, so about 229 KB left with it on Route 19 (264 before). `HEAPID_FIELD_MENU` (the pages'
  own, 9.4 KB at its least in a page change) is untouched.
- **Overlays:** the code is in each page overlay: 79 and 85, the slot's top, 0x4820 → 0x59c0 (2026-12-16) → 0x61c0;
  82 0x5cc0, 84 0x57c0; ARM9 main +0x40 (the request) and +0xaa0 (the chart's cache, 2026-12-17). The arena 0x1dfc0 →
  0x1cde0 → 0x1bb40.

## To decide

- **The buttons:** what each one starts (our apps, scripts, menus), and how many markers there should be.
- **The look:**
  - the bottom-left buttons' look;
  - whether the clock's circle is redrawn to hold the battery (the battery is the status bar's dots since
    2026-12-06);
  - whether the right circle gets a skin icon.
- **The skins:** the original five, our own, or both. The downloaded skin's save slot (the extra save block 4, 0x2800
  bytes) could hold one of ours.
- **The power button:** keep it as our own action, or hide it.
