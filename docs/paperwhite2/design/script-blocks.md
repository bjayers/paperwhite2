# Script blocks: a card editor for the field scripts (steps 1 and 2 built)

Agreed with the user 2026-12-18 to 19. Mockup: https://claude.ai/artifact/UiQ91BatGyMMmvow8Ntnuv (private to the
user; version 3). The aim is less friction while writing NPC scripts, not a simpler language: everything compiles to
the same `.s` commands through the script language (`design/script-language.md`), whose Text view stays one click away.

## Decided

- **Shortcuts-style cards.** One command a card, a sentence with typed slots (texts with a preview and editing in
  place, NPCs from the map with their numbers, species and items with icons, flags and variables by name with "new
  flag", choices as lists). An empty slot is red and blocks the save. Drag by a grip to move, into and out of blocks.
  `/` or a + between cards opens a search of the commands, grouped, the most used first. A Script text card keeps
  anything typed by hand; anything without a card reads back as one, so nothing is lost.
- **A window over the Overworld Editor** (not its bottom panel): the map's scripts in a narrow list, the cards in the
  rest; a minimize button shrinks it to a bar at the bottom to see the map.
- **Compact cards**, one line (about 26 px); every block folds (an accordion: all open by default), Fold all and
  Unfold all, and blocks fold while a card is dragged, the held card kept under the pointer, a folded block opening
  when held over; the blocks the held card is in stay open, so it can move among its neighbours (a bug of version 2).
  Cards drag by their grip only, so the typed fields take clicks. **For the build (the user, 2026-12-19, after version
  3):** nothing above the held card folds (the list shortened and the card jumped); below it, only large blocks fold
  (an interaction), never an If, so a card can move between two Ifs.
- **Numbers** have small up and down arrows, and a drag left or right on them changes the value (as Figma's fields).
- **A dropdown closes when its button is clicked again** (the user's habit), as well as by a click elsewhere.
- **Move is a block** (the user, 2026-12-19) holding its steps as cards (Walk a way × count, Face, Jump, Pause), moved
  and reordered like any card, which are the movement's own lines (`Move code, count`). Its header shows a small map
  of where the walker ends up after the moves before it (the other actors where they stand), only a preview; clicking
  it opens a bigger one with quick-add buttons that add step cards (a walk the same way adds to its count).
- **Flags and variables are typed** (the user, 2026-12-19): a flag by its number, a variable by its hex (`0x4060`),
  each with its name beside it, which opens a search of the named ones (and "new flag"). Operations are the game's:
  `=`, `+`, `-`, `×`, `÷` and remainder, each with a number or another variable (`0x8008 = 0x4060` is `WorkSet`); an
  If compares a flag (set or clear) or a variable with a number or a variable (`WorkCmpConst`, `WorkCmpWork`). Fields
  check what is typed (a variable must be 0x4000-0x41AE or 0x8000-0x8061, the game's ranges) and a bad one blocks the save.
- **The interaction block** (`design/pokemon-interaction.md`): one card for a Pokémon NPC with sections Greeting,
  Interact list, Feed, Battle and B, each Standard (the shared behaviour) or Custom; Customize drops the standard's
  steps in to edit. Options as words (`greet` closes, keeps or doesn't wait; the menu hides or stays).
- **The card list** comes from the commands the user's own scripts use most (the hack's added lines in Route 19,
  Aspertia, Route 20, Floccesy, Virbank, Castelia and the global scripts, counted 2026-12-19): messages of each kind
  and what follows them, movement and its wait, flags and variables, if/else, choice lists and yes/no, global calls,
  start and end talking (pause and face, unpause), sounds and cries, items, battles, and the interaction's own.
- **Labels:** the terser "Short" style (the user, 2026-12-19: "Message", "Flag on", "Var", "Walk ↑ × 3"); full
  sentences stay a setting.

## Build order

1. **Built 2026-12-19:** the language side (`design/script-language.md`, "Pokémon interactions"): the `interaction`
   block, the standard behaviours in global_10250.s (10251-10255, with a text bank of their own), named in
   globals.json; Route 19's Patrat written with it (its Feed, Battle and B the standard ones; Pet the standard in its
   list). The card editor's interaction card sits on this block; its Greeting is the cards before it.
2. **Built 2026-12-20:** the card view over the script language's structure (`editor/src/modules/scripts/cards.ts`,
   `cardLabels.ts`, `CardView.tsx`, `ScriptWindow.tsx`; `editor/README.md`, The Script Editor): a script's statements as
   cards and back, losslessly (every script of the game, `editor/tests/script-cards.test.ts`), saved through the
   language's own translation; the common commands' sentences in both label styles and a generic card for the rest;
   the If, Switch, choice list, Move (steps as cards), named movement and interaction blocks; drag and drop by the
   grip with the fold rules above; the command search; typed slots (texts with preview and editing in place, flags and
   variables with their names, constants by search, dropdowns, numbers with arrows and drag); the slots to fill
   blocking the save; Fold all and Unfold all; the script window over the Overworld Editor with its minimize; Blocks in
   the Script Editor's page too. Its own choices: a variable's range is the game's, 0x4000-0x41AE (EVENT_WORK_COUNT)
   and 0x8000-0x8061 (the script's 0x62 `localWork`), not 0x40FF and 0x8015, since the game's scripts use the whole
   range; a message's line may be a variable, as the game's scripts have it.
3. Richer pickers: species and items with icons, actors from the map (an NPC's slot is its number for now), the Move
   block's map preview and the bigger quick-add grid, "new flag" (the next free one, named), the interaction's
   `interact(INTERACT_ACTION_...)` calls as cards of their own (they show as generic cards), and the greeting picked
   out as a section of the interaction card.
