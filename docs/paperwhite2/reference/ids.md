# The IDs Paper White 2 adds or repurposes

Every number the hack adds to the game, or gives a new meaning, with its constant, the file you edit and the editor page
that edits it. The original game's IDs are left out unless the hack changed what they mean. Checked against
`generated/*.txt`, `res/` and `include/` on 2026-12-21, by comparing with the clean data (`git diff w2-original --
generated/ res/`).

**How the numbers work.** Each `generated/<kind>.txt` file is a list of constants, one a line: a constant is the line
before's number plus one, or the number after its `=`. The build makes the C headers from them, and the editor's
pickers read them, so a constant's number is its place in the list. Adding one at the end of a list is safe; inserting
one in the middle renumbers everything after it.

The flags and variables the hack uses, and their free ranges, are in [flags-and-variables.md](flags-and-variables.md).
Script commands and their IDs are in [script-commands.md](script-commands.md). Global script numbers are in
[../global-scripts.md](../global-scripts.md).

## Items

Defined in `generated/items.txt`; each item's data, name and description in `res/items/<item>/data.json`; its icon in
`res/items/<item>/icon.png` and `icon.pal`. Edited in the editor's **Data files** (an item's file opens in the **Item**
view, with a berry's **Flavours** above the form) and **Graphics & Palettes → Item icons**. What each item does, where
it's obtained, and its code: [../items.md](../items.md).

### Added (in the original game's unused slots)

| ID | Hex | Constant | Item | Pocket | Icon constants (`generated/item_icons.txt`) |
| --- | --- | --- | --- | --- | --- |
| 113 | 0x71 | `ITEM_SHINY_CANDY` | Shiny Candy: makes a Pokémon shiny | Medicine | `ITEM_ICON_SHINY_CANDY` 1025, `ITEM_ICON_PALETTE_SHINY_CANDY` 1026 |
| 114 | 0x72 | `ITEM_LINK_CORD` | Link Cord: evolves the trade evolutions | Items | 1027, 1028 |
| 120 | 0x78 | `ITEM_TART_APPLE` | Tart Apple: evolves Applin into Flapple | Items | 1029, 1030 |
| 121 | 0x79 | `ITEM_SWEET_APPLE` | Sweet Apple: evolves Applin into Appletun | Items | 1031, 1032 |
| 122 | 0x7A | `ITEM_SYRUPY_APPLE` | Syrupy Apple: evolves Applin into Dipplin | Items | 1033, 1034 |
| 123 | 0x7B | `ITEM_ROSELI_BERRY` | Roseli Berry: weakens a Fairy-type hit | Berries | 1035, 1036 |
| 124 | 0x7C | `ITEM_FAIRY_GEM` | Fairy Gem | Items | palette 1037 (the gems share the Fire Gem's icon) |
| 125 | 0x7D | `ITEM_PIXIE_PLATE` | Pixie Plate: Fairy plate, Arceus's Fairy form | Items | palette 1038 (the plates share the Flame Plate's icon) |
| 126 | 0x7E | `ITEM_NIGHTMARE_BALL` | Nightmare Ball (the Entralink run's ball) | Items | 1039, 1040 |

The new icons are placeholder copies of other items' (the Rare Candy's, the Destiny Knot's, berries', the Dream
Ball's), for you to redraw in Item icons.

**Free item IDs left** (named `ITEM_UNUSED_<n>`): 115, 127-133, 426, 427 and 622. A new item takes one of these: rename
it with `tools/data/rename_constant.py`, then follow the recipe in `design/form-evolutions.md` section 7. There is no
"Add item" button yet.

### Repurposed (original items with a new meaning)

| ID | Hex | Constant | Now | Before |
| --- | --- | --- | --- | --- |
| 216 | 0xD8 | `ITEM_EXP_SHARE` | Exp. Share as a key item, switched on and off (Gen 6) | A held item |
| 431 | 0x1AF | `ITEM_POKE_RADAR` | **DexNav** (named "DexNav" in its data) | The Poké Radar (unused in Gen 5) |
| 440 | 0x1B8 | `ITEM_GALACTIC_KEY` | **Version Key**, a test item that switches Unova between Black 2 and White 2 places | The Galactic Key (unused in Gen 5) |

The constant names stay the original ones, so search for `ITEM_POKE_RADAR` to find the DexNav and `ITEM_GALACTIC_KEY`
to find the Version Key. Other original items keep their IDs; changes to what they do (the Repel, for example) are in
[../items.md](../items.md).

**Berries:** every berry's five flavour strengths are in `res/paperwhite2/berry_flavours.json`, used by the bag's
flavour chart and the interaction menu's feeding (editor: an item's **Flavours** section). Each species' liked and
disliked flavours and favourite berry are in `res/paperwhite2/interact/species_flavours.json` (editor: **Pokémon
Editor**, a species' **Berry flavours** card).

## Species

Defined in `generated/species.txt`; each species' data in `res/pokemon/<species>/data.json` with its art beside it.
Edited in the **Pokémon Editor** (+ Add Pokémon, Retire, Remove), with art in the **Sprite Editor** and the **Rig
Editor** and followers in the **Follower Editor**. Design: `design/new-species.md`.

| ID | Hex | Constant | Species | Pokédex number shown | Types |
| --- | --- | --- | --- | --- | --- |
| 685 | 0x2AD | `SPECIES_PAPERWHITE2_RESERVED_685` | Reserved, never used: the game treats 685 as the egg in some tables | — | — |
| 686 | 0x2AE | `SPECIES_PAPERWHITE2_RESERVED_686` | Reserved, never used: the Manaphy egg | — | — |
| 687 | 0x2AF | `SPECIES_APPLIN` | Applin | 840 | Grass/Dragon |
| 688 | 0x2B0 | `SPECIES_FLAPPLE` | Flapple | 841 | Grass/Dragon |
| 689 | 0x2B1 | `SPECIES_APPLETUN` | Appletun | 842 | Grass/Dragon |
| 690 | 0x2B2 | `SPECIES_DIPPLIN` | Dipplin | 1011 | Grass/Dragon |
| 691 | 0x2B3 | `SPECIES_HYDRAPPLE` | Hydrapple | 1019 | Grass/Dragon |

- **The species ID is not the Pokédex number.** A new species gets an ID after the original game's last (684, the
  Pokéstar props), and a separate display number (`pokedex.display_number` in its `data.json`; blank shows "???"). The
  National Pokédex lists 1-649 as before, then the added species by display number.
- **The next new species is 692**; the ceiling is 1023 (10-bit species fields), so 332 more can be added. **+ Add
  Pokémon** in the Pokémon Editor picks the ID, writes the constant and every file.
- A retired species (**Retire** in its Added species card) keeps its ID so saved Pokémon stay valid; only the last
  added species can be removed.

### Species whose type changed (Fairy)

22 original species took their Gen 6 types (`"types"` in each `data.json`; `design/fairy-type.md` section 8.1):
Clefairy, Clefable, Cleffa (Fairy); Jigglypuff, Wigglytuff, Igglybuff, Azurill (Normal/Fairy); Mr. Mime, Mime Jr.,
Ralts, Kirlia, Gardevoir (Psychic/Fairy); Togepi (Fairy); Togetic, Togekiss (Fairy/Flying); Marill, Azumarill
(Water/Fairy); Snubbull, Granbull (Fairy); Mawile (Steel/Fairy); Cottonee, Whimsicott (Grass/Fairy).

## Forms

A form has no ID of its own: it is its species plus a form number (0 is the normal form). A form with art of its own
takes a **sprite group** (`forms.sprite_offset` in the species' `data.json`; groups 0-65 are the original game's, the
hack's start at 66 with no gaps). Its data, if it has its own, is `res/pokemon/<species>/form_<n>.json`, its art
`res/pokemon/<species>/form_<n>/`. Edited in the **Pokémon Editor** (a species' **Forms** card: **Add form**, a form's
page: **Remove form**). Design: `design/forms-and-species.md` section 11.

| Species | Form | Name | Sprite group | Notes |
| --- | --- | --- | --- | --- |
| Pichu (172) | 1 | Spiky-eared | 66 | Can't evolve (`forms.no_evolution`); placeholder art copied from Pichu |
| Dialga (483) | 1 | Primal | 67 | Entralink only (a raid boss); counted apart in the run's records |
| Lugia (249) | 1 | Shadow Lugia | 68 | Entralink only (a raid boss); counted apart in the run's records |
| Arceus (493) | 17 | Fairy | none (a palette form) | Held Pixie Plate; form 17, not 18, as in Gen 6; palettes are placeholder copies of the Psychic form's |

**Form evolutions:** an evolution in a species' list can be limited to one form (`"form"` on the entry; the Pokémon
Editor's **Only form** picker; `design/form-evolutions.md`). None of today's data uses it.

## Moves

Defined in `generated/moves.txt`; each move in `res/moves/<move>/data.json`. Edited in the **Move Editor** (+ Add move,
Retire, Remove). Design: `design/moves-and-abilities.md` and, for the Fairy moves, `design/fairy-type.md` section 12.

| ID | Hex | Constant | Name in game | Type | Category | Power | Acc. | PP |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 560 | 0x230 | `MOVE_APPLE_ACID` | Apple Acid | Grass | Special | 80 | 100 | 10 |
| 561 | 0x231 | `MOVE_GRAV_APPLE` | Grav Apple | Grass | Physical | 80 | 100 | 10 |
| 562 | 0x232 | `MOVE_BODY_PRESS` | Body Press | Fighting | Physical | 80 | 100 | 10 |
| 563 | 0x233 | `MOVE_FICKLE_BEAM` | Fickle Beam | Dragon | Special | 80 | 100 | 5 |
| 564 | 0x234 | `MOVE_DRAGON_CHEER` | Dragon Cheer | Dragon | Status | — | — | 15 |
| 565 | 0x235 | `MOVE_SYRUP_BOMB` | Syrup Bomb | Grass | Special | 60 | 85 | 10 |
| 566 | 0x236 | `MOVE_FAIRY_WIND` | Fairy Wind | Fairy | Special | 40 | 100 | 30 |
| 567 | 0x237 | `MOVE_DISARMING_VOICE` | Disarm Voice | Fairy | Special | 40 | — | 15 |
| 568 | 0x238 | `MOVE_DRAINING_KISS` | Drain Kiss | Fairy | Special | 50 | 100 | 10 |
| 569 | 0x239 | `MOVE_PLAY_ROUGH` | Play Rough | Fairy | Physical | 90 | 90 | 10 |
| 570 | 0x23A | `MOVE_MOONBLAST` | Moonblast | Fairy | Special | 95 | 100 | 15 |
| 571 | 0x23B | `MOVE_DAZZLING_GLEAM` | Dazzle Gleam | Fairy | Special | 80 | 100 | 10 |
| 572 | 0x23C | `MOVE_BABY_DOLL_EYES` | BabyDollEyes | Fairy | Status | — | 100 | 30 |
| 573 | 0x23D | `MOVE_AROMATIC_MIST` | Aroma Mist | Fairy | Status | — | — | 20 |
| 574 | 0x23E | `MOVE_FLOWER_SHIELD` | FlowerShield | Fairy | Status | — | — | 10 |
| 575 | 0x23F | `MOVE_FAIRY_LOCK` | Fairy Lock | Fairy | Status | — | — | 10 |
| 576 | 0x240 | `MOVE_CRAFTY_SHIELD` | CraftyShield | Fairy | Status | — | — | 10 |

"—" accuracy is 101 in the data: the move never misses. Names are cut to the game's 12 characters. The next new move is
577.

**Original moves retyped to Fairy:** Sweet Kiss (186), Charm (204) and Moonlight (236).

## Abilities

Defined in `generated/abilities.txt`; each ability in `res/abilities/<ability>.json`. Edited in the **Ability Editor**
(+ Add ability, Retire, Remove).

| ID | Hex | Constant | Ability | Who has it |
| --- | --- | --- | --- | --- |
| 165 | 0xA5 | `ABILITY_BULLETPROOF` | Bulletproof (its own battle code) | Applin (hidden ability) |
| 166 | 0xA6 | `ABILITY_SWEET_SYRUP` | Sweet Syrup | Dipplin, Hydrapple |
| 167 | 0xA7 | `ABILITY_RIPEN` | Ripen | Applin, Flapple, Appletun |

The next new ability is 168.

## Types

Defined in `generated/types.txt`. Type colours and labels are edited in **Graphics & Palettes → Type icons**
(`res/paperwhite2/type_colors.json`, `res/graphics/app_menu_common/`).

| ID | Constant | Type | Notes |
| --- | --- | --- | --- |
| 17 | `TYPE_NULL` | ??? (original) | Kept as "no type", so original checks of 17 still work |
| 18 | `TYPE_FAIRY` | Fairy | Gen 6+ matchups; `design/fairy-type.md` |

## Weathers

Defined in `include/system/zone_weather.h` (an enum, not a `generated/` list). A zone's default weather is in its header
(`res/field/zones/<zone>.json`), its calendar in `res/field/weather_calendar/<zone>.json`. Edited in the **Weather
Editor** and the **Overworld Editor**'s Zone header.

| ID | Constant | What it is |
| --- | --- | --- |
| 15-26 | `WEATHER_CUSTOM_TINT_1` … `_12` | The hack's tints: slot *n* is the *n*th tint of `res/paperwhite2/field_tints/tints.json` (9 are filled: black, dark purple and pink, light and heavy, and three fogs). An empty slot is clear. No battle weather |
| 27 | `WEATHER_HARSH_SUN` | Harsh sun: sun in battle, counts as clear for encounters (`design/harsh-sun.md`) |
| 28 | `WEATHER_DRY_THUNDERSTORM` | A thunderstorm without rain: no battle weather, counts as a thunderstorm for encounters |

## Overworld sprites (object codes)

Defined in `generated/obj_codes.txt`; each code's sprite and settings in `res/field/actors/<code>/` (`sprite.png`,
`sprite.pal`, `data.json`). The code's first hex digit is its bank: 0x0… people and objects, 0x1… walking Pokémon,
0x2… 3D models (all original), **0x3… followers** and **0x4… the hack's walking Pokémon**. Pick one in the
**Overworld Editor** (an NPC's model, **Browse…**).

### Followers: 0x3000-0x32F2 (12288-13042)

755 codes, one per follower row: `OBJ_CODE_FOLLOWER_<SPECIES>[_FORM_<n>][_FEMALE]`, from `OBJ_CODE_FOLLOWER_BULBASAUR`
(0x3000). Their files are in `res/field/actors/followers/<name>/`. The first 746 (to `OBJ_CODE_FOLLOWER_GENESECT_FORM_4`,
0x32E9) were imported from the follower package; `_FEMALE` rows (37) are the species whose female looks different.
Shiny followers have no codes of their own: they are the same sprite in the shiny palette. The **wanderers** (wild
Pokémon in the grass) use the follower sprites too. Edited in the **Follower Editor** and the Pokémon Editor's
**Follower** card.

The hack's own forms and species, after the imported ones:

| ID | Hex | Constant |
| --- | --- | --- |
| 13034 | 0x32EA | `OBJ_CODE_FOLLOWER_PICHU_FORM_1` |
| 13035 | 0x32EB | `OBJ_CODE_FOLLOWER_APPLIN` |
| 13036 | 0x32EC | `OBJ_CODE_FOLLOWER_FLAPPLE` |
| 13037 | 0x32ED | `OBJ_CODE_FOLLOWER_APPLETUN` |
| 13038 | 0x32EE | `OBJ_CODE_FOLLOWER_DIPPLIN` |
| 13039 | 0x32EF | `OBJ_CODE_FOLLOWER_HYDRAPPLE` |
| 13040 | 0x32F0 | `OBJ_CODE_FOLLOWER_ARCEUS_FORM_17` |
| 13041 | 0x32F1 | `OBJ_CODE_FOLLOWER_DIALGA_FORM_1` |
| 13042 | 0x32F2 | `OBJ_CODE_FOLLOWER_LUGIA_FORM_1` |

### Walking Pokémon the original game had no sprite for: 0x4000-0x4017 (16384-16407)

The user's own sprites, as NPC models (`OBJ_CODE_POKEMON_<SPECIES>[_FORM_<n>]`, files in
`res/field/actors/pokemon/<species>/`). A follower row can point at one of these (its `"sprite"`) instead of having
its own sheet. **Import a walking sprite… → A new walking sprite** (Pokémon Editor, Follower card) adds the next one.

| Hex | Constant | Hex | Constant |
| --- | --- | --- | --- |
| 0x4000 | `OBJ_CODE_POKEMON_PURRLOIN` | 0x400C | `OBJ_CODE_POKEMON_FOONGUS` |
| 0x4001 | `OBJ_CODE_POKEMON_SWANNA` | 0x400D | `OBJ_CODE_POKEMON_HYDRAPPLE` |
| 0x4002 | `OBJ_CODE_POKEMON_SANDILE` | 0x400E | `OBJ_CODE_POKEMON_SEWADDLE` |
| 0x4003 | `OBJ_CODE_POKEMON_APPLIN` | 0x400F | `OBJ_CODE_POKEMON_RUFFLET` |
| 0x4004 | `OBJ_CODE_POKEMON_DWEBBLE` | 0x4010 | `OBJ_CODE_POKEMON_VULLABY` |
| 0x4005 | `OBJ_CODE_POKEMON_SNIVY` | 0x4011 | `OBJ_CODE_POKEMON_DEERLING` |
| 0x4006 | `OBJ_CODE_POKEMON_TEPIG` | 0x4012 | `OBJ_CODE_POKEMON_DEERLING_FORM_1` |
| 0x4007 | `OBJ_CODE_POKEMON_OSHAWOTT` | 0x4013 | `OBJ_CODE_POKEMON_DEERLING_FORM_2` |
| 0x4008 | `OBJ_CODE_POKEMON_BLITZLE` | 0x4014 | `OBJ_CODE_POKEMON_DEERLING_FORM_3` |
| 0x4009 | `OBJ_CODE_POKEMON_JOLTIK` | 0x4015 | `OBJ_CODE_POKEMON_DIPPLIN` |
| 0x400A | `OBJ_CODE_POKEMON_VENIPEDE` | 0x4016 | `OBJ_CODE_POKEMON_DIALGA_FORM_1` |
| 0x400B | `OBJ_CODE_POKEMON_TRUBBISH` | 0x4017 | `OBJ_CODE_POKEMON_LUGIA_FORM_1` |

Flapple and Appletun have no walking sprite of their own yet: their followers show Budew's.

Join Avenue stores a person's look in a byte, so only the first 256 codes can be used there.

## Zones and maps

| ID | Constant | What changed |
| --- | --- | --- |
| Zone 276 (0x114) | `ZONE_ENTREE_FOREST_10` | Was the unused `ZONE_NS_CASTLE_GATE_10`. A tenth Entralink forest clearing (north and south exits), the room before a boss. Its scripts are `SCRIPTS_ENTREE_FOREST_10` (552) and `SCRIPTS_INIT_ENTREE_FOREST_10` (553), its text bank `SCRIPT_TEXT_ENTREE_FOREST_10` (455), its matrix `MAP_MATRIX_ENTREE_FOREST_10` (416) and its chunk `MAP_MODEL_ENTREE_FOREST_10_00_00` (1065) |
| Encounter table 135 | `ENCOUNTERS_TWIST_MOUNTAIN_5` | A new table for Twist Mountain's open pit (zone `twist_mountain_2`), the 136th table |

The **Map Editor**'s **New map…** turns another of the game's ~60 unused zones into a map the same way
(`tools/paperwhite2/new_map.py`), renaming the zone, its scripts and its text bank.

## Text banks

Messages are in `res/text/`; edited in the **Text Editor**.

| ID | Constant | File | What it holds |
| --- | --- | --- | --- |
| Script bank 676 | `SCRIPT_TEXT_ENTRALINK_DIALOGUE` | `res/text/script/entralink_dialogue.txt` | The Entralink run's NPCs' dialogue, generated from `res/paperwhite2/entralink/rooms/` (edit it in **Entree**) |
| Script bank 677 | `SCRIPT_TEXT_ENTRALINK_BUFFS` | `res/text/script/entralink_buffs.txt` | The buff cards' titles and descriptions, generated from `res/paperwhite2/entralink/buffs.json` (edit it in **Entree → Buffs**) |
| Script bank 678 | `SCRIPT_TEXT_GLOBAL_10250` | `res/text/script/global_10250.txt` | The Pokémon interaction menu's standard lines (global script file `global_10250.s`) |
| System bank 495 | `TEXT_BANK_SEASON_APP` | `res/text/system/season_app.txt` | The Season app |
| System bank 496 | `TEXT_BANK_DEXNAV` | `res/text/system/dexnav.txt` | The DexNav |
| System bank 497 | `TEXT_BANK_POKEDEX_DATA` | `res/text/system/pokedex_data.txt` | The Pokédex info page's sub-pages |
| System bank 498 | `TEXT_BANK_WONDER_TRADE_NAMES` | `res/text/system/wonder_trade_names.txt` | The Wonder Trade's trainer names and nicknames, from `res/paperwhite2/pokemon_center/services.json` |
| System bank 499 | `TEXT_BANK_ROAMER_HINTS` | `res/text/system/roamer_hints.txt` | The gates' boards' hints at the roaming legendaries, generated from each roamer's `hints` in `res/paperwhite2/roamers/roamers.json` (edit them on **Roamers**) |

A message is named in scripts by its line in the bank, counted from 0. Add lines at a bank's end only (**Add line**):
code and data that name a message by its number don't follow an insertion.

## Lists the hack named (no new IDs)

`generated/actor_event_types.txt` (an NPC's event type: trainer sight, spinning and the like) and
`generated/move_codes.txt` (an NPC's movement) are new lists that name the original game's numbers, so the zone events
and the Overworld Editor can show `ACTOR_EVENT_TYPE_TRAINER` instead of 1. They add nothing.

## Elsewhere

- **Flags and variables**, including the hack's free ranges: [flags-and-variables.md](flags-and-variables.md).
- **Script commands, Interact actions and the Entralink run's actions**: [script-commands.md](script-commands.md).
- **Global script numbers** (the ranges, what's used and what's free): [../global-scripts.md](../global-scripts.md).
- **Data files** and what each controls: [../data-files.md](../data-files.md).
