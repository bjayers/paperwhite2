# Summary stats page as a hexagon (design, on hold)

Status: **on hold** (2026-12-15): the user is still thinking on the design. Nothing is built for it but the shared
renderer. This file keeps the brainstorm, the advice on the user's first draft, and the measurements of the screen.

## The idea

The summary's stats page (`src/ov207/p_sta_skill.c`, overlay 207, top screen) shows every number at once, with no L/R
toggle (today L/R switches the six rows between the stats and the EVs and IVs: plugins.md, Hidden stats on the summary
screen): final stats, base stats and their total, EVs and their total, IVs, and the nature, with a hexagon like the
bag's berry chart.

The user's first draft (2026-12-15): a table on the left (stat, EV, IV, "BST") and a hexagon on the right with two blue
shapes, black spokes with grey tips, a gold spoke for Attack and a gold centre.

Advice given (not yet decided):

- **Split the jobs:** the table holds every exact number, the chart is the picture only: its filled shape the **base
  stats** (skewed scale, as the berries'), its **spokes EV gauges** from the centre (gold to EV/252, a plain track,
  grey past what the 510 total still allows: the user's grey tips made exact), the **BST** in a small light centre
  badge. One shape, not two.
- **Axis order** as the games since Sword and Shield, clockwise from the top: HP, Atk, Def, Spe, SpD, SpA (physical
  right, special left, Speed at the bottom). Labels HP, Atk, Def, SpA, SpD, Spe on the chart, names only; full names
  in the table; nature colours on both.
- **Table:** "Base" for the per-stat column (BST is the total); columns Stat, Base, IV, EV (the formula's order, the
  gold EV column beside the gold spokes); deeper gold and darker blue for contrast, a mark on 31 IVs; HP as current/max
  with its bar; the EV total ("EV 323/510") under the EV column or in its header.
- **Title bar:** "STATS" again without L and R once nothing toggles.

## The screen, measured (py-desmume on a copy of the user's save, 2026-12-15)

The summary puts the sub engine on the top screen (`GX_DISP_SELECT_SUB_MAIN`, `p_sta_sys.c`). Frames 4-7 are the top
screen's BG 0-3. Templates for the user: the Windows Paper White folder's `summary-stats/` (the stats and EV/IV views
as they are, and a 3× copy with the 8×8 grid).

| Frame (top BG) | Priority | Holds | Characters | Map in use | Palette rows |
| --- | --- | --- | --- | --- | --- |
| 4 (BG0) | 0 | the text windows (`sSkillWindows`, the hidden stats' bars) | 0x6000 (768 tiles) at 0x0, its map right after at 0x6000: **754 used, full** | columns 6-31, rows 1-23 | 14 (the font), 13, 1 |
| 5 (BG1) | 1 | the title bar and page name | 0x8000 (1024 tiles) at 0x10000: **58 used** | **rows 0-2 only** | 1 |
| 6 (BG2) | 2 | the panels (light rows, the Ability box) | at 0x8000 | all | 0 |
| 7 (BG3) | 3 | the grid backdrop | at 0x8000 | all | 2 |

- **Palette rows used:** 0 (panels), 1 (title bar), 2 (backdrop), 13 and 14 (text). **Rows 3-12 and 15 are empty.**
- **The page's areas** (pixels): title bar y 0-23; the stats rows' windows from x 64 (column 8), HP's row y 32-47 with
  its bar at y 48, the five stats' rows y 56-135 (2 tiles each); the Ability box y 144-191 (window at column 6, row 18).
  The backdrop shows at x 0-63 and 216-255 beside the panel.
- **Where a chart fits:** a window on **frame 5**, rows 3 and below, has the room (about 960 free tiles) and sits over
  the panels and under the text; frame 4 has none to spare. Its colours: one of the empty palette rows, loaded with the
  chart's own ramp (light to dark, a gold for the EV gauges), so it needn't share the panel's. The renderer
  (`paperwhite2_radar_chart.c`) takes 6 axes already; the EV gauges along the spokes are the one thing to add.
- **Cost:** drawn once per Pokémon (the page opening, or L/R through the party), so its few frames don't matter as
  they do when scrolling the bag.

## Next

The user's design, then a template with exact pixel boxes for it, then the build.
