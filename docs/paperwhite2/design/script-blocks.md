# Script blocks: a card editor for the field scripts (design, not built)

Agreed with the user 2026-12-18 to 19. Mockup: https://claude.ai/artifact/UiQ91BatGyMMmvow8Ntnuv (private to the
user; version 2). The aim is less friction while writing NPC scripts, not a simpler language: everything compiles to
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
  when held over.
- **Movement cards** show a small map of where the walker ends up after the moves before it (the other actors where
  they stand); clicking it opens a bigger grid with arrow and face buttons.
- **The interaction block** (`design/pokemon-interaction.md`): one card for a Pokémon NPC with sections Greeting,
  Interact list, Feed, Battle and B, each Standard (the shared behaviour) or Custom; Customize drops the standard's
  steps in to edit. Options as words (`greet` closes, keeps or doesn't wait; the menu hides or stays).
- **The card list** comes from the commands the user's own scripts use most (the hack's added lines in Route 19,
  Aspertia, Route 20, Floccesy, Virbank, Castelia and the global scripts, counted 2026-12-19): messages of each kind
  and what follows them, movement and its wait, flags and variables, if/else, choice lists and yes/no, global calls,
  start and end talking (pause and face, unpause), sounds and cries, items, battles, and the interaction's own.
- **Labels:** full sentences for now; the mockup has a terser "Short" style to compare once the user works with it.

## Build order

1. The language side: the interact block and the standard behaviours as shared routines; the Patrat converted.
2. The card view over the script language's structure: cards, drag and drop, the command search, validation, folding,
   minimize, basic pickers.
3. Richer pickers: species and items with icons, actors from the map, the movement grid.
