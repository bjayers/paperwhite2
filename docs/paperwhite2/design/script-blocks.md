# Script blocks: a card editor for the field scripts (built: steps 1 to 6)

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
3. **Built 2026-12-20, readability and condensing** (round 1 of 4 the user approved, the list as given):
   - **Message codes:** the editor's message boxes (the Text Editor's, the cards' text picker and the Script Editor's,
     through `MessageEditor`) show `{be00}` as `\l` (waits for A, then scrolls a line: `STRCMD_STREAM_PAGE_SCROLL`) and
     `{be01}` as `\c` (waits, then a new box: `PAGE_CLEAR`), typed so too; the files keep the codes. A compressed
     message (stored with `\c` first) keeps its codes. This found the editor's preview had the two the wrong way round
     (`message.ts` read `{be01}` as the scroll): fixed by the decomp's printsys.c, and the game's texts agree (`{be00}`
     mid-sentence after a box's second line, `{be01}` between sentences); fitting a message now adds `{be00}`, and the
     Entralink dialogue's Wait and New page buttons swapped to match.
   - **One Message box card** for every message (the styles: the NPC talked to's bubble, another NPC's, the event box,
     the info box, a sign, a shout, a checkered box, a box at a place), only the style's own slots shown (an NPC, x and
     y, a window), position and frame in a ⋯ and on the card where they aren't the usual; then what follows. It is
     whatever statements those were, losslessly: the language's shortcut (remembering how many arguments were
     written), or the command, a wait (`wait_message()` or `wait_for_button()`) and a close (the style's own or
     `close_all_message_boxes()`), each as written; a new card, or one whose style or wait changes, is the shortcut
     where it can be. Its own choice: a fourth "what follows", **close at once** (the text waits itself), since 374
     of the game's messages are a message then a close with no wait, and three choices couldn't say them.
   - **Lock** and **Unlock** for Talk start and Talk end.
   - **Run script** for `Script_N();` (VMCall, 471) and `goto Script_N;` (VMJump, 2): the file's scripts to pick by
     number and first message, and "then come back" (a call) or not (a jump).
   - **Wild battle** in the language (`wild(species, level) { on won { } on caught { } on ran { } }`,
     `design/script-language.md`) and as a block card: the hack's global's sequence written in place, a loss's
     blackout by itself, the level a number, a variable or four fifths of the lead's (`four_fifths_lead`), the flags
     in its ⋯. Its own choices: it folds while a card is dragged below it, as the interaction does; no existing
     hand-written battle is read as one (the game's and the hack's differ from the global's layout, and stay their
     commands).
   - **Named dropdowns:** `get_pokemon_param`'s parameter (the 20 the command reads, `stats_list`), `get_party_count`'s
     mode, and each `interact()` action as its own card in words, the action a dropdown and only its own slots; the
     emotes, marks and tiers by name, read from `include/paperwhite2/interact_actions.h` (the build's constants don't
     cover it). The result variable of an action whose result means nothing (0x800c) shows only where it isn't that.
   - **Movements:** a step's name opens every action of `movements.json`, grouped (this way's walk, run, jump and face
     first; then walk, run, face, step and turn, jump and hop, in place, emotes, pauses, show and hide, facing and
     animation, special, unnamed); the + in a Move offers the same groups.
   - **Text view:** `interaction`, `entry`, `on` and its sections, `leave`, `wild`, the standard calls and the options
     are known words, not red.
4. **Built 2026-12-20, selection, the sidebar, previews and the bank** (round 2 of 4, the user's approved design;
   `editor/README.md` has the whole of it):
   - **Choosing:** a click on a card's empty part chooses it (again, or outside the cards, or Esc lets it go; Esc with
     nothing chosen still closes the window); Ctrl or Cmd adds one, Shift a run of its list; ↑ and ↓ move the choice.
   - **The sidebar** (`CardSide.tsx`), resizable and folding to a 26 px strip: a chosen card's preview (its text in
     the game's window for its style, editable; its NPCs' sprites, numbers and models; its flags' and variables' uses,
     each a link to its script; a Move's steps with the movements to add; the command reference's description and
     arguments), and with nothing chosen the bank (Commands, Movements, Templates; a click adds at the script's end
     before its closing cards, a drag at a place).
   - **Templates** in `res/paperwhite2/scripts/templates.json` (a schema beside it), the script language's statements
     with placeholders (`$npc`, `$species`, `$new_flag`, `$new_var` and numbered ones, `$text`); four starters (Talking
     NPC, Item gift once, Pokémon NPC, Notices the player); Save as template from one card or several.
   - **The usage index** (`editor/server/refs.ts`): every script's, zone event's and the hack's code's flag and
     variable use, read at start (0.3 s) and again per file when its time changes; a slot's tag says "only here" or
     "N uses", the script on screen counted from its cards; "New flag" and "New variable" take the next free one.
   - **NPC slots** with the NPC's sprite; new cards take the NPC whose script it is (passed from the Overworld
     Editor's chosen NPC, else the map's NPC that runs the script).
   - **Its own choices:** the ranges for new flags (0x939-0x95f first, continuing the hack's 0x92f-0x938, then
     0x41c-0x44b after Keldeo's, 0xbdf-0xbf7 after the debug toggles, 0xa01-0xa4f, 0xa80-0xa9f) and variables
     (0x405b-0x406f, 0x4156-0x415f, 0x4197-0x419e, 0x41a0-0x41ae): saved, never cleared, unused by the original game
     by flag_usage.py and var_usage.py on 2026-12-20; the tag counts only what the index reads (the scripts, the
     events, the hack's code by name), so a vanilla flag the C code uses may show "only here" (the Flags & vars
     reference has the rest); a card from the bank isn't chosen once added (it flashes), so the bank stays for the
     next; a template dropped after the script's Lock or before its closing cards leaves out its own; a model without
     a species in its name (Route 19's Patrat is OBJ_CODE_128) takes its species from the script's interaction or cry;
     a block chosen takes its cards along (choosing a card inside it too doesn't add it twice).
5. **Built 2026-12-20, blocks that condense the game's patterns** (round 3 of 4, the user's list; `editor/README.md`,
   `scripting.md`, `design/script-language.md`, Trainer battles and gifts). Each is exactly the statements the game's
   scripts write, and those statements read back as it only where they give themselves back (checked by writing the
   block out again), so every script of the game still round trips:
   - **Ask yes/no** (a card over statements): the question's message box left up, `yes_no_box(var)`, a close after the
     answer where there is one, then the if on the answer (on 0 or 1, == or !=, either way round), with **Yes** and **No
     or B** (YesNoWin puts 0 for Yes, 1 for No and B). 344 of the game's read so.
   - **Choice list** (a card): a menu and the switch (or, for one option, the if) on its variable, each option its text,
     value and cards; an option with no case of its own ("as otherwise") does what **B, or else** does. 56 of the game's;
     the rest (a check for B's 65534 first, cases out of the options' order) stay a menu and a switch.
   - **Trainer battle** (`trainer(...)` in the language): **Won**; a loss's blackout, or **Lost** where the flags let
     the player lose.
   - **Give item** (`item_gift(...)`), one card, and **+ if the bag is full** for its section; the starter "Item gift
     once" now sets its flag only when the item was given (a full bag unlocks and ends).
   - **Give Pokémon** (`pokemon_gift(...)`), species, level, shiny, and form, item, ball, ability and gender in its ⋯,
     with **+ if there's no room** (party and PC). Its global is new: 10256 in global_10250.s (the hack's file with room;
     global_10850.s is full), modelled on the joining's (10858), texts in `global_10250.txt`.
   - **Conditions in words:** an If's condition can be the bag (has or lacks an item × a count, ItemCheckAmount), the
     party (has or lacks a species, PokePartyGetCountBySpecies), the season (is or isn't, RTCGetSeason), its command
     kept with the If card. The time of day has no script command (RTCGetTime gives the hour; the periods move with the
     season, GetRealTimeDayPeriod), so it isn't offered.
   - **Loose ends:** Ctrl-clicking a card inside a chosen block lets it go (the block leaves the choice, its other cards
     stay chosen; a chosen block's cards show lighter); the player (255) has the hero's sprite in NPC slots.
   - **Its own choices:** Ask and Choice list are cards over the language's statements, not words of the language (an
     if on a yes/no answer reads well as it is, and its many shapes would each need a form); the trainer battle and
     gifts are words of the language, read once a script's values show, which keeps them out of the translator's flat
     layout code; new Asks, choice lists and conditions put their result in 0x800c (a script variable the gifts also
     use for a moment); trainer battles' and gifts' sections are labelled as Wild's (Won, Lost) or as an If's branches
     (Yes, No or B; If the bag is full); the item icons' constants (ITEM_ICON_) are left out of the items' picker, where
     they took the names of items sharing their numbers (421 showed as an icon coupon, not HM02).
6. **Built 2026-12-20, the previews on the map** (round 4 of 4, the last; `editor/README.md`, `scripting.md`):
   - **Icons:** species and items in their slots and pickers; a Cry card's ▶ plays its `cry.wav`.
   - **The Move's map:** a small top-down map in its header (the zone's tiles by kind, the actors where they stand at
     that point, the walk to where it ends, facing its way); chosen, the bigger one on the Overworld Editor's map in
     the sidebar with Walk, Face and Jump pads, Pause, ! and Undo step (a walk the same way adds to its count), a
     click on a tile adding the walk there and Shift+click putting the player.
   - **The camera:** Camera to (`move_camera`) in tiles, degrees, units and frames, written back in the game's units,
     losslessly (a value whose rounding doesn't give it back stays as written, with ≈); the sidebar's view through the
     game's camera, its click setting the target; the other camera commands as cards with the normal camera's view.
     The math is the game's (`cameraUnits.ts`: FieldCameraCalc_EvCamera, FieldCameraApply_TransRot,
     SetInitTgtBase), checked in `editor/tests/script-maps.test.ts`: the normal camera's values over a tile give the
     zone's normal camera there exactly, and every value of the game's 241 camera moves shown exact converts back to
     itself. Route 19's Bianca scene agrees: its target, tile (53, 698), is the middle of the trigger that runs it, one
     tile north, at 0x1000f, which is that tile's ground height as the editor reads it.
   - **Warps** as cards (the zone by name, the tile, the facing as a dropdown), the sidebar showing the zone they go to
     with the tile to click.
   - **Its own choices:** the distance in units, not tiles (the normal camera's 237 reads at once; a tile is 16); the
     player starts in front of the NPC whose script it is, else on the middle of a trigger that runs the script, else
     where a Shift+click puts it (kept while the script is open); every Move before the one shown counts, in page order,
     both branches of an If as written; the walk to a clicked tile goes across first, then up or down, at the Move's
     own speed; the previews show the zone in spring; the small map draws tiles by kind (a rendered picture of the
     3D map for every Move would cost a WebGL context each).
   - **Left:** music and sound effects have no ▶ (they are SSEQ sequences, which the editor has no synthesizer for;
     cries are WAVs); the walk doesn't check collisions or follow `npc_path_find` and other scripted moves; a camera
     move after a camera area changed the offset or field of view shows the zone's normal camera's; the greeting picked
     out as a section of the interaction card is still to do.
7. **Built 2026-12-20, the interaction's joining and the Pokédex** (`scripting.md`, Pokémon interactions;
   `design/script-language.md`):
   - **The joining Pokémon's ability and gender:** the joining (global 10858) takes them in 0x8017 and 0x8018, global
     10256's encoding (ability 0 first, 1 second, 2 either at random, 3 hidden; gender 0 male, 1 female, 2 by the
     species' ratio); it always gave the hidden ability and a male before. The interaction sets them at each choice
     (options `first_ability`, `second_ability`, `hidden_ability`, `male`, `female`; else either and by ratio), and the
     standard pet hands them on untouched. The interaction card's **Pokémon** row has the dropdowns: "Joins with
     ability either / first / second / hidden, gender by ratio / male / female".
   - **Marked seen in the Pokédex:** an interaction marks its species seen when it opens (`PokeDexRegist 0, species`,
     silently), the card's "Mark seen in the Pokédex" checkbox, on for a new card; `no_dex` leaves it out. The command
     itself is `pokedex_mark_seen(0, species)` now (it was Frost's `species_display_de`, which still reads), with the
     card "Mark seen in the Pokédex …" in Items and Pokémon.
   - **A gendered sprite's gender:** a new interaction filled from the NPC's sprite takes its gender where the sprite is
     a gendered one (`res/field/actors/pokemon/*_female`, `*_male`: Venusaur, Combee, Gible, Gabite, Garchomp,
     Heracross, Hippopotas, Hippowdon, Meganium, Pikachu, Steelix, Wobbuffet), and templates have `$gender`: an
     interaction for `$species` takes it unless it names a gender, and saving a template makes the sprite's gender it.
   - **Its own choices:** the options are words of `interaction(...)` beside the menu's, not arguments, so the usual
     ones are left out; the ability and gender are set at the choice's label, not once at the start, so a part that
     uses 0x8017 or 0x8018 (a Pokémon gift in an entry) can't change the next pet's join; an interaction compiled
     before (no mark, no values) reads with `no_dex` and the usual joining, so Route 19's Patrat was saved again with
     the new defaults and its mark.
