# Script commands: what Paper White 2 adds and changes

Every script command the hack adds, every action of its many-action commands, the original commands whose behaviour
the hack changed, and the original commands that are easy to misread. The language itself (`if`, messages, battles,
gifts, the interaction block, named globals) is in [`../scripting.md`](../scripting.md); flags and variables, and the
ranges free for your own events, are in [`flags-and-variables.md`](flags-and-variables.md).

The game has about 800 other commands. For those, use the Script Editor's bank (the sidebar with no card chosen:
Commands, with a search) or click a line to see its arguments; the full list, with each command's language name,
old names and `.s` macro, is `res/paperwhite2/scripts/commands.json`.

## Reading this page

- **Text view** is how the Script Editor's Text view writes the command: its language name, then its arguments.
  A variable is written `var(0x800c)`; a plain number or constant is written as it is.
- **`.s` macro** is the line in the map's `.s` file (what the editor saves), for when you read a file directly.
- **Card**: the hack's commands sit in the Blocks view's purple **Interaction** group. `interact` has a card of its
  own for each action ("Show emote Happy over NPC 8"); the others are plain command cards with their four slots.
- **The result variable** is always the last argument. Use a script variable (0x8000-0x8061) unless you want to keep
  the result: `0x800c` is the editor's usual choice.

### Three rules that apply to every command

1. **A number from 16384 to 49151 (0x4000-0xBFFF) is read as a variable.** Wherever an argument takes "a value or a
   variable" (all four arguments of the hack's commands, most arguments of the game's), the game reads 0x4000-0x7FFF
   as a saved variable and 0x8000-0xBFFF as a script variable. A larger number has to go in a variable first:
   `0x8000 = 20000;` (`set_var_eq_val` stores its number as it is), then pass `var(0x8000)`. Species, items, moves,
   flags and the hack's constants are all below 0x4000, so this only matters for money, prices and big counts.
2. **Constants need their header.** A name like `INTERACT_ACTION_EMOTE` or `ENTRALINK_RUN_ACTION_WARP_IN` means its
   number only in a file that includes its header. Species, items, moves, flags, variables, sounds, zones and trainers
   need nothing (every script file has them). For the hack's names:
   - **The editor adds it.** Applying a script (cards or Text view) adds `#include "paperwhite2/<header>.h"` after the
     file's other `#include`s for every hack header whose names the file uses and doesn't include yet. It knows the
     headers some script already includes (the ones in the table below).
   - **The build catches the rest.** Since 2026-12-21 a script with a name no included header defines (a missing
     include, or a misspelt name such as `ITEM_POTIONN`) fails the build with "undefined names" and the name. Before,
     the assembler wrote such a name as 0 without a word, and the command quietly did action 0.
   - **By hand** (a `.s` edited outside the editor), put the line at the top of the file, after its other `#include`s:

   ```c
   #include "paperwhite2/interact_actions.h"
   ```

   Or write the number instead of the name: `interact(12, 8, 2, var(0x800c));` builds anywhere.
   Files that include a hack header today: `route_19.s` (`interact_actions.h`), `entralink.s` and the hack's globals
   (`global_2100.s`, `global_10100.s`, `global_10105.s`, `global_10200.s`, `global_10250.s`, `global_10490.s`,
   `global_10850.s`).
3. **Commands that wait.** A few actions start something the script then waits for (a menu choice, a bubble, a battle,
   a warp, a PC Box pick). Each is marked "waits" below; nothing else is needed in the script.

## The commands

| ID | `.s` macro | Text view | What | Header for its constants |
| --- | --- | --- | --- | --- |
| 755 (0x2f3) | `GetPartyLevel` | `get_party_level(kind, var)` | the party's level, or the wild levels around it | `paperwhite2/condition_script.h` |
| 756 (0x2f4) | `CheckCondition` | `check_condition(id, var)` | whether a condition (night, rain, a season...) holds now | `paperwhite2/script_conditions.h` |
| 757 (0x2f5) | `ReloadMapHere` | `reload_map_here(var)` | loads the map again where the player stands | none |
| 758 (0x2f6) | `PartyFieldMoveUser` | `party_field_move_user(var, move)` | which party Pokémon would use a field move | none (moves by name) |
| 759 (0x2f7) | `PokemonCenter` | `pokemon_center(action, arg1, arg2, var)` | the Pokémon Center attendants' services | `paperwhite2/pokemon_center.h` |
| 760 (0x2f8) | `EntralinkRun` | `entralink_run(action, arg1, arg2, var)` | the Entralink roguelike, and the warp into the Entralink | `paperwhite2/entralink_run_actions.h` |
| 761 (0x2f9) | `Roamers` | `roamers(action, arg1, arg2, var)` | releasing and checking the roaming legendaries | `paperwhite2/roamer_actions.h` and `paperwhite2/roamers_config.h` |
| 762 (0x2fa) | `Interact` | `interact(action, arg1, arg2, var)` | the Pokémon interaction menu, moods, marks and emote bubbles | `paperwhite2/interact_actions.h` |
| 763 (0x2fb) | `Debug` | `debug(action, arg1, arg2, var)` | the debug menu's work; **debug builds only** | `paperwhite2/debug_actions.h` |

The many-action commands (`pokemon_center`, `entralink_run`, `roamers`, `interact`, `debug`) always take four
arguments: the action, two arguments (write 0 where an action doesn't use one) and the result variable, which the
action may write even when it has nothing to say: give a scratch variable you don't need afterwards.

---

## get_party_level

`GetPartyLevel kind, var` · `get_party_level(kind, var)`

Puts a level of the party in `var`:

| kind | Constant | What |
| --- | --- | --- |
| 0 | `PARTY_LEVEL_BASE` | the party's level: the strongest Pokémon's, pulled down a little by the others near it (Eggs and far-weaker members don't count) |
| 1 | `PARTY_LEVEL_ADJUSTED` | the level wild Pokémon scale to (`res/paperwhite2/level_scaling.json`) |
| 2 | `PARTY_LEVEL_WILD_MIN` | the lowest wild level around the adjusted level |
| 3 | `PARTY_LEVEL_WILD_MAX` | the highest wild level around it |

Any other kind gives 0.

```c
get_party_level(PARTY_LEVEL_ADJUSTED, var(0x800c));
wild(504, var(0x800c)) { }          // a Patrat at the level wild Pokémon have here
```

## check_condition

`CheckCondition id, var` · `check_condition(id, var)`

Puts 1 in `var` if the condition holds right now, else 0. The conditions are
`res/paperwhite2/conditions/script_conditions.json`'s rules, numbered in order (add new ones at the end; the
constants are generated from it):

| id | Constant | Holds when |
| --- | --- | --- |
| 0 | `SCRIPT_CONDITION_NIGHT` | it is night or late night |
| 1 | `SCRIPT_CONDITION_DAYTIME` | morning, day or evening |
| 2 | `SCRIPT_CONDITION_RAINING` | rain, thunderstorm or gusty rain |
| 3 | `SCRIPT_CONDITION_SNOWING` | snow, blizzard, flurries or diamond dust |
| 4 | `SCRIPT_CONDITION_OUTDOORS` | the zone is outdoors |
| 5 | `SCRIPT_CONDITION_IN_GRASS` | the player stands in grass |
| 6 | `SCRIPT_CONDITION_ON_WATER` | the player is on water |
| 7-10 | `SCRIPT_CONDITION_SPRING`, `_SUMMER`, `_AUTUMN`, `_WINTER` | the season |

An unknown id gives 0. `SCRIPT_CONDITION_*` needs `paperwhite2/script_conditions.h`; writing the number needs no
include.

```c
check_condition(SCRIPT_CONDITION_NIGHT, var(0x800c));
if (var(0x800c) == 1) {
    say(20);                         // "Out so late?"
}
```

For the season alone, the game's own `store0x_d2(var)` works too (0 spring to 3 winter); see the vanilla table below.

## reload_map_here

`ReloadMapHere var` · `reload_map_here(var)`

Loads the map again where the player stands, with a fade, so the map follows flags a script just changed: the places
that play as Black 2 (`EVENT_FLAG_BLACK2_*`) and the Regi chamber (`EVENT_WORK_REGI_CHAMBER`); their level scripts run
again. Puts 1 in `var`, or 0 where it can't (on rails, cycling, surfing, in the Union Room or the Entralink).

- **The script's last thing** before `unlock_all(); end();`: the map's NPCs are new after it.
- The usual way is the named global, which runs this command: `zone_reload();` (global 2823, result in 0x8000).

```c
set_flag(2353);                      // EVENT_FLAG_BLACK2_ROUTE_4: Route 4 as in Black 2
zone_reload();
end();
```

## party_field_move_user

`PartyFieldMoveUser var, move` · `party_field_move_user(var, move)` (note: the result comes first)

Puts the party slot (0-5) of the Pokémon that would use `move` in the field: the first that knows it; else, for an
HM's move, the first that could learn it (not an Egg). 6 when none can. The HMs' own global scripts use it.

```c
party_field_move_user(var(0x800c), MOVE_STRENGTH);
if (var(0x800c) != 6) { ... }
```

## pokemon_center

`PokemonCenter action, arg1, arg2, var` · `pokemon_center(action, arg1, arg2, var)`

The upstairs attendants' services (`design/pokemon-center.md`); their scripts are `global_2100.s` (the Day Care's),
`global_10100.s` (Wonder Trade) and `global_10105.s` (Training Services). The fees are
`res/paperwhite2/pokemon_center/services.json`'s (the Pokémon Center page of the editor). **"The Pokémon" is the party's
Pokémon in slot arg1**; an action on an empty slot does nothing and gives 0. After the Hall of Fame, every fee is
lowered by the Champion's discount.

| # | Action | arg1 | arg2 | Result and effect |
| --- | --- | --- | --- | --- |
| 0 | `POKEMON_CENTER_ACTION_GET_FEE` | a fee | an amount added | the fee plus arg2, at most 65535 (for a message's number) |
| 1 | `_PAY_FEE` | a fee | an amount added | takes the fee plus arg2 from the money: 1, or 0 and nothing taken if the player hasn't that much |
| 2 | `_WORD_SET_FEE` | a fee | a word | puts the fee, in full (even past 65535), in word arg2; 1 |
| 3 | `_HAS_FEE` | a fee | an amount added | 1 if the player has the fee plus arg2 (takes nothing) |
| 4 | `_PAY_BP` | a fee | an amount added | as PAY_FEE, from the Battle Points |
| 5 | `_GET_BP` | | | the player's Battle Points |
| 6 | `_HAS_RELEARNER_FEE` | | | 1 if the player has the Move Relearner's money and items |
| 7 | `_PAY_RELEARNER_FEE` | | | takes them: 1, or 0 and nothing taken |
| 8 | `_WORD_SET_RELEARNER_FEE` | | a word | the item in word arg2, its count in arg2+1, the money in arg2+2 |
| 9 | `_WORD_SET_STAT` | a stat | a word | the stat's name in word arg2 |
| 10 | `_GET_IV` | a slot | a stat | the Pokémon's IV of that stat |
| 11 | `_CHECK_HYPER_TRAINING` | a slot | | a `HYPER_TRAINING_*` (below); the least level in word 1 |
| 12 | `_MAX_IV` | a slot | a stat | that IV to 31, stats recalculated |
| 13 | `_GET_EV` | a slot | a stat, or `TRAINING_STAT_ALL` | the EVs of that stat, or their total |
| 14 | `_RESET_EV` | a slot | a stat, or `TRAINING_STAT_ALL` | those EVs to 0, stats recalculated |
| 15 | `_CHECK_ABILITY` | a slot | `ABILITY_CHANGE_SWAP` (0) or `_HIDDEN` (1) | an `ABILITY_RESULT_*` (below); the ability's name in word 1, the new one's in word 5 |
| 16 | `_CHANGE_ABILITY` | a slot | as CHECK_ABILITY | changes it (check first) |
| 17 | `_GET_FRIENDSHIP` | a slot | | the Pokémon's friendship |
| 18 | `_GET_GROOMING` | a course (0-2) | | the friendship that course gives |
| 19 | `_GROOM` | a slot | a course | raises friendship by the course (to 255 at most); how much it rose |
| 20 | `_NEXT_BALL` | an item (0 for the first) | | the bag's next Poké Ball after it, by item ID; 0 past the last |
| 21 | `_IS_BALL` | a slot | a ball item | 1 if the Pokémon is already in that ball |
| 22 | `_SET_BALL` | a slot | a ball item | takes one from the bag and puts the Pokémon in it; 0 if the bag hasn't one |
| 23 | `_GET_NATURE` | a slot | | its nature (`NATURE_*`) |
| 24 | `_SET_NATURE` | a slot | a nature | sets it, stats recalculated (shininess, sex and ability stay) |
| 25 | `_WORD_SET_NATURE` | a nature | a word | the nature's name in word arg2 |
| 26 | `_WONDER_TRADE_CHECK` | a source | slot or Box position | a `WONDER_TRADE_CHECK_*` (below); the Pokémon's name in word 0 |
| 27 | `_WONDER_TRADE_PICK_BOX` | | | **waits**: opens the PC Box; the Box position picked, or `WONDER_TRADE_NONE` (65535) |
| 28 | `_WONDER_TRADE_ROLL_SPECIAL` | | | `WONDER_TRADE_SPECIAL` (2) when this trade gives the one-time special reward, else 0 |
| 29 | `_WONDER_TRADE_START` | a source (+2 for the special) | slot or Box position | **waits**: the trade and its scene; the species received (after a trade evolution), its name in word 1, its trainer's in word 3. Counts the trade |
| 30 | `_BP_WIN_DISP` | right edge (tile) | top (tile) | shows the Battle Points in the money window's place; `MoneyWinDisp` brings the money back |
| 31 | `_GET_CHAMPION_DISCOUNT` | | a word | the discount in percent after the Hall of Fame (else 0), also put in word arg2 |
| 32 | `_GET_DAYCARE_BADGES` | | | the Gym Badges the Day Care counter needs |

The constants (all in `pokemon_center.h`):

- **Fees** (`POKEMON_CENTER_FEE_*`): 0 `DAYCARE_TRANSFER`, 1 `NAME_RATER`, 2 `MOVE_RELEARNER`, 3 `MOVE_DELETER`,
  4 `HYPER_TRAINING` (Battle Points: pay with PAY_BP), 5 `EFFORT_ONE`, 6 `EFFORT_ALL`, 7 `ABILITY_SWAP`,
  8 `ABILITY_HIDDEN`, 9-11 `GROOMING`, `GROOMING_2`, `GROOMING_3`, 12 `BALL_CHANGE`, 13 `NATURE_CHANGE`,
  14 `WONDER_TRADE`.
- **Stats** (`TRAINING_STAT_*`): 0 `HP`, 1 `ATTACK`, 2 `DEFENSE`, 3 `SP_ATTACK`, 4 `SP_DEFENSE`, 5 `SPEED`, 6 `ALL`.
- **Hyper Training** (`HYPER_TRAINING_*`): 0 `OK`, 1 `NOT_CHAMPION`, 2 `LEVEL_LOW`, 3 `ALL_MAX`.
- **Ability results** (`ABILITY_RESULT_*`): 0 `OK`, 1 `ONLY_ONE`, 2 `HAS_HIDDEN`, 3 `NO_HIDDEN`, 4 `ALREADY_HIDDEN`,
  5 `SEX_WOULD_CHANGE`.
- **Wonder Trade:** sources `WONDER_TRADE_SOURCE_PARTY` 0 and `_BOX` 1 (a Box position is box × 30 + position),
  `WONDER_TRADE_SPECIAL` 2, `WONDER_TRADE_NONE` 65535; checks `WONDER_TRADE_CHECK_*` 0 `OK`, 1 `NONE`, 2 `EGG`,
  3 `EXCLUDED` (a legendary), 4 `ITEM` (holds one), 5 `LAST_BATTLER`, 6 `NEVER_TRADEABLE`.
- **Global script** 2111 (`SCRID_POKEMON_CENTER_ATTENDANT_TUBE`): the attendant in 0x8011 walks to the tube behind
  the counter and back; `call_global_script(2111)`.

```c
pokemon_center(POKEMON_CENTER_ACTION_GET_FEE, POKEMON_CENTER_FEE_NAME_RATER, 0, var(0x8001));
set_word_number(0, var(0x8001), 5);
say(30);                                       // "That will be ${0}."
pokemon_center(POKEMON_CENTER_ACTION_PAY_FEE, POKEMON_CENTER_FEE_NAME_RATER, 0, var(0x800c));
if (var(0x800c) == 0) {
    say(31);                                   // "You don't have enough money."
}
```

Caveat: word 2 is the money window's, so a message can't keep a word there across `MoneyWinDisp` or `MoneyWinUpdate`.

## entralink_run

`EntralinkRun action, arg1, arg2, var` · `entralink_run(action, arg1, arg2, var)`

The Entralink roguelike (`design/entralink-roguelike-prototype.md`, `design/entralink-buffs.md`). Most actions belong
to the run's own scripts (`global_10490.s`, `entree_forest*.s`, `entralink.s`) and only make sense there, about "the
NPC talked to" in a run's room. The ones useful in your own scripts are **WARP_IN** (49), and in the hub
**SHARDS** (39), **RANKS** (44) and **TIER** (48).

### Warping into the Entralink from any NPC (49)

```c
script 4 {
    lock_all();
    face_player();
    say(12);                                          // "Off you go!"
    entralink_run(ENTRALINK_RUN_ACTION_WARP_IN, 0, 0, var(0x8000));
    unlock_all();
    end();
}
```

- **Waits**, and it is the script's **last command** but `unlock_all()` and `end()`: the warp starts once the script
  has ended, so anything after it would run first and then be cut off.
- **Where:** only where the zone has `entralink_warp: true` (the Zone editor; Route 1 has it). Elsewhere the game shows
  its own "can't warp here". It also refuses while surfing or diving, with a partner following, or with the player
  standing on a trigger's tile or inside an NPC's (talking to an NPC is fine).
- **What:** as the C-Gear's Entralink button: the hub's exit brings the player back to where they stood, and the
  C-Gear's link is shut. In the Union Room it does nothing and `var` is 0; otherwise `var` is 1.

### Every action

"The NPC" is the one talked to in a run's room; "the open list" is a `setup_dialogue_selection` list the script has
open (its options are added by the action).

| # | `ENTRALINK_RUN_ACTION_*` | Arguments | Result and effect |
| --- | --- | --- | --- |
| 0 | `CAN_LEAVE` | arg1 an exit (`ENTRALINK_RUN_*_EXIT`) | `ENTRALINK_RUN_EXIT_*`: 1 OPEN outside a run or once the room is done, 2 BACK for the way in (asks to go back), 0 BLOCKED |
| 1 | `GET_SPECIES` | | the battle NPC's enemy species, for its cry (or 0) |
| 2 | `BATTLE` | | **waits**: the room's battle (its format, enemies and weather) |
| 3 | `BATTLE_RESULT` | | after it: `ENTRALINK_RUN_RESULT_*` 1 CLEARED, 2 RUN_WON (the final room), 0 LOST, 3 FORFEIT; a loss or forfeit ends the run and puts the real party and bag back |
| 4 | `WARP_HUB` | | **waits**: ends the run and warps to the hub's entrance |
| 5 | `TALK` | | takes the NPC talked to; its type, `ENTRALINK_RUN_NPC_*` (below) |
| 6 | `DIALOGUE` | arg1 0 before, 1 after | the message's number in the run's dialogue bank, or 65535 |
| 7 | `CLEAR_ROOM` | | after a won battle: the battle NPCs go, the exits open |
| 8 | `GET_ITEM` | | the item of an item NPC or ball |
| 9 | `GIVE_ITEM` | | puts it in the run's bag and removes the NPC; 0 if the bag is full |
| 10 | `GET_ACTOR` | | the NPC's actor ID, for its messages |
| 11 | `GET_ITEM_COUNT` | | how many the item NPC gives |
| 12 | `SHOW_DIALOGUE` | arg1 0 before, 1 after | **waits**: shows the NPC's message in its own window; as DIALOGUE |
| 13 | `NPC_USED` | | a rest or buff NPC counts as used |
| 14 | `HEAL` | | heals every Pokémon that hasn't fainted (HP, status, PP) |
| 15 | `CAN_REVIVE` | | 1 if a party Pokémon has fainted |
| 16 | `REVIVE` | arg1 a party slot | revives it to full: 1, or 0 if it hadn't fainted |
| 17 | `GET_GIFT_ITEM` | arg1 0-2 | the gift NPC's choice (or 0) |
| 18 | `GIVE_GIFT` | arg1 0-2 | puts that item in the run's bag; 0 if full |
| 19 | `MAKE_CHOICE` | | a choice NPC used: the room's other choices go |
| 20 | `GET_HIDDEN_ITEM` | | the room's hidden item (script 10499) |
| 21 | `TAKE_HIDDEN_ITEM` | | puts it in the run's bag; 0 if full |
| 22 | `GET_DUST` | arg1 0 last battle's, 1 the run's, 2 a skip's, 3 the picked card's price, 4 a swap's price | that Dream Dust |
| 23 | `OFFER` | | draws the card offer after a won battle; how many |
| 24 | `ADD_CARDS` | arg1 a list (`ENTRALINK_RUN_CARDS_*`) | adds its cards to the open list; how many |
| 25 | `PICK_CARD` | arg1 a list, arg2 a card | picks it: title in word 1, a shop's price in word 2; `ENTRALINK_RUN_PICK_*` |
| 26 | `TAKE_CARD` | arg1 the gold slot to replace | takes the picked card: 1, or 0 (bag full, not enough Dust) |
| 27 | `SKIP_OFFER` | | skips the offer for its Dust; the run's Dust |
| 28 | `COUNT_CARDS` | arg1 a list | cards left in it (`_HELD`: buffs held) |
| 29 | `FORECAST` | arg1 0 ask, or a weather 1 sun, 2 rain, 3 hail, 4 sandstorm | 1 if a weather card waits for a choice; or sets it |
| 30 | `RESERVE_COUNT` | arg1 0 held, 1 capacity, 2 room left; arg2 a word | the Reserve Box's count, also in word arg2 |
| 31 | `RESERVE_ADD_OPTIONS` | arg1 1 to leave out those that can't join | adds the Reserve Box to the open list; how many |
| 32 | `RESERVE_PICK_BOX` | | **waits**: PC Box pick; its Box position, or `ENTRALINK_RESERVE_NONE` (65535) |
| 33 | `RESERVE_ADD` | arg1 a Box position | reserves it (name in word 0); `ENTRALINK_RESERVE_*` |
| 34 | `RESERVE_NAME` | arg1 a slot, arg2 a word | its name in word arg2: 1, or 0 if empty |
| 35 | `RESERVE_REMOVE` | arg1 a slot | frees the slot |
| 36 | `SWAP_CHECK` | | `ENTRALINK_SWAP_*` |
| 37 | `SWAP_CAN_LEAVE` | arg1 a party slot | 1 if that copy can leave in a swap |
| 38 | `SWAP` | arg1 a Reserve slot, arg2 a party slot | the swap for its Dust: 1, or 0 |
| 39 | `SHARDS` | arg1 0 end the run and give its Shards, 1 Shards saved, 2 picks bought, 3 picks for sale, 4 Shards spent; arg2 a word | that number, also in word arg2 |
| 40 | `SHOP_ADD_CARDS` | | adds the hub shop's cards to the open list; how many |
| 41 | `SHOP_PICK` | arg1 a card | title in word 1, price in word 2; `ENTRALINK_SHOP_*` |
| 42 | `SHOP_BUY` | arg1 a card | buys its next pick: 1, or 0 |
| 43 | `SHOP_RESET` | | gives every Shard spent back, clears the picks |
| 44 | `RANKS` | arg1 0 remove the hub NPCs whose reward isn't unlocked, 1 is reward arg2 unlocked | (1: 1 or 0) |
| 45 | `HUB_FOG` | arg1 0 get, 1 set to arg2 | the hub's fog, `ENTRALINK_HUB_FOG_*`; `set_weather(0xffff, ...)` shows a new one |
| 46 | `FORM` | arg1 0 ask, 1 change; arg2 a party slot | `ENTRALINK_FORM_*` |
| 47 | `SKIP_ROUND` | arg1 0 start (arg2 1 skips round 1), 1 next pick's offer, 2 the head start's Dust, 3 into the forest | see `global_10490.s` Script_12 |
| 48 | `TIER` | arg1 0 names in words 0-4, 1 choose tier arg2, 2 has the chosen tier modifier arg2 | the chosen tier; 1/0 |
| 49 | `WARP_IN` | | **waits**: into the Entralink from anywhere (above); 1, or 0 in the Union Room |

Constants (all in `entralink_run_actions.h`, but the rewards):

- **Results** `ENTRALINK_RUN_RESULT_*`: 0 `LOST`, 1 `CLEARED`, 2 `RUN_WON`, 3 `FORFEIT`.
- **NPC types** `ENTRALINK_RUN_NPC_*`: 0 `BATTLE`, 1 `ITEM`, 2 `REST`, 3 `BUFF`, 4 `HEAL`, 5 `REVIVE`, 6 `GIFT`,
  7 `SHOP`, 8 `ITEM_CHOICE`, 9 `BUFF_CHOICE`, 10 `SWAP`, 11 `AMBIENT`, 100 `GROUND` (the ball on the ground),
  101 `DONE` (a choice already made).
- **Exits** `ENTRALINK_RUN_NORTH_EXIT` 0, `_BACK_EXIT` 1, `_WEST_EXIT` 2, `_EAST_EXIT` 3; `ENTRALINK_RUN_EXIT_*`
  0 `BLOCKED`, 1 `OPEN`, 2 `BACK`; `ENTRALINK_RUN_NO_MESSAGE` 65535.
- **Card lists** `ENTRALINK_RUN_CARDS_*`: 0 `OFFER`, 1 `BUFF_ROOM`, 2 `GIFT`, 3 `SHOP`, 4 `HELD`, 5 `GOLDS`;
  `ENTRALINK_RUN_CARD_OTHER` 100 (a list's Skip/Cancel/Close), `ENTRALINK_RUN_SLOT_NONE` 255.
- **Picks** `ENTRALINK_RUN_PICK_*`: 0 `STACK`, 1 `RANK_UP`, 2 `NEW_GOLD`, 3 `REPLACE`, 4 `ITEM`, 5 `NO_DUST`, 6 `NONE`.
- **Reserve Box** `ENTRALINK_RESERVE_*`: 0 `ADDED`, 1 `ALREADY`, 2 `FULL`, 3 `NOT_ADDED`, 65535 `NONE`.
  **Swap** `ENTRALINK_SWAP_*`: 0 `OK`, 1 `NONE`, 2 `NO_DUST`, 3 `ALL_FAINTED`.
- **Hub shop** `ENTRALINK_SHOP_*`: 0 `OK`, 1 `NO_SHARDS`, 2 `SOLD_OUT`, 3 `CARD_MAX`.
- **Fog** `ENTRALINK_HUB_FOG_*`: 0 `NONE`, 1 `PINK`, 2 `PURPLE`, 3 `BLACK`. **Form** `ENTRALINK_FORM_*`:
  0 `TO_SPECIAL`, 1 `TO_USUAL`, 2 `NONE`, 3 `EGG`. **Tier modifiers** `ENTRALINK_MODIFIER_*`: 0 `HEAVY_FOG`,
  1 `CHAOTIC_CLIMATE`, 2 `INVERSE_TYPES`.
- **Rewards** for RANKS (an enum in `paperwhite2/entralink_ranks.h`, which scripts can't include: write the number):
  0 Reserve Box, 1 hub shop, 2 buff room, 3 Dust bonus, 4 Shard bonus, 5 difficulty, 6 fog, 7 Shard shop,
  8 skip round, 9 form change.
- **Shops** for `call_friendly_shop_buy`: `ENTRALINK_RUN_SHOP_ID` 0xfc (a run's shop, for Dream Dust) and
  `ENTRALINK_SHARD_SHOP_ID` 0xfb (the hub's item shop, for Dream Shards).
- **Global scripts:** 10498 the room's enemy, 10499 the hidden item, 10500 `SCRID_ENTRALINK_RUN_BUFFS` (SELECT's
  list of buffs), 10501 `SCRID_ENTRALINK_RUN_START` (the skip-round start). The game starts these itself.

## roamers

`Roamers action, arg1, arg2, var` · `roamers(action, arg1, arg2, var)`

The roaming legendaries (`design/roaming-legendaries.md`; their data in `res/paperwhite2/roamers/`). arg2 is unused
(write 0). Needs `paperwhite2/roamer_actions.h` for the actions and `paperwhite2/roamers_config.h` (generated from
`roamers.json`) for the roamers' and groups' names.

| # | Action | arg1 | Result |
| --- | --- | --- | --- |
| 0 | `ROAMERS_ACTION_RELEASE` | a target | releases each roamer of the target not released yet, onto a free route; how many |
| 1 | `ROAMERS_ACTION_GET_STATE` | a roamer | its state: `ROAMERS_STATE_UNRELEASED` 0, `_ROAMING` 1, `_KNOCKED_OUT` 2, `_CAUGHT` 3 |
| 2 | `ROAMERS_ACTION_GET_ZONE` | a roamer | its route's first zone while it roams, else 65535 |

A **target** is a roamer, a group (`ROAMERS_TARGET_GROUP` + a group, 256 + n) or all (`ROAMERS_TARGET_ALL`, 512).
Roamers, in `roamers.json`'s order: `ROAMER_ARTICUNO` 0, `ZAPDOS` 1, `MOLTRES` 2, `RAIKOU` 3, `ENTEI` 4, `SUICUNE` 5,
`TORNADUS` 6, `THUNDURUS` 7. Groups: `ROAMER_GROUP_BIRDS` 0, `_BEASTS` 1, `_FORCES` 2. Adding a roamer or group to
`roamers.json` renumbers the ones after it.

```c
roamers(ROAMERS_ACTION_RELEASE, ROAMERS_TARGET_GROUP + ROAMER_GROUP_BEASTS, 0, var(0x800c));
```

## interact

`Interact action, arg1, arg2, var` · `interact(action, arg1, arg2, var)`

The Pokémon interaction menu and the memory of each Pokémon NPC (`design/pokemon-interaction.md`). **Most of the time
use the `interaction(npc, species) { ... }` block** ([scripting.md, Pokémon interactions](../scripting.md#pokémon-interactions)),
which writes the menu's actions for you; use these actions for anything the block doesn't do. "NPC arg1" is the NPC's
number on the map (its actor ID).

**Moods and scores come back offset:** the result is 100 (`INTERACT_VALUE_ZERO`) plus the value, so a mood of -3 reads
97. Compare with the `INTERACT_MOOD_*` constants. ADD_MOOD's change is a plain number: `1` for +1, `65535` for -1.
Moods run from -8 to 8 (`res/paperwhite2/interact/interact.json`). A Pokémon's mood and marks last until the player
leaves the area.

| # | `INTERACT_ACTION_*` | arg1 | arg2 | Result and effect | Card |
| --- | --- | --- | --- | --- | --- |
| 0 | `MENU_OPEN` | NPC | a mask (below) | opens the menu (Feed, Battle, Interact) by the player and the NPC; 1 | Open menu by NPC … with … |
| 1 | `MENU_CHOOSE` | | | **waits** for a choice: `INTERACT_CHOICE_*`. With one choice offered it is made at once | Wait for menu choice → … |
| 2 | `MENU_CLOSE` | | | closes the menu; 1 | Close menu |
| 3 | `GET_BERRY` | | | the berry fed by the last Feed | Get berry fed → … |
| 4 | `BERRY_REACTION` | species | berry item | its tier, `INTERACT_REACTION_*`; a liked or disliked one teaches the player the species' flavours (Pokédex) | Berry reaction of … to … → … |
| 5 | `GET_SCORE` | | | that berry's score (offset) | Get berry score → … |
| 6 | `GET_MOOD` | NPC | | its mood (offset) | Get mood of NPC … → … |
| 7 | `ADD_MOOD` | NPC | change (plain, signed) | changes it; the new mood (offset) | Add mood to NPC … … |
| 8 | `FEED_MOOD` | NPC | a tier | changes it by that tier's amount (`interact.json`); the new mood (offset) | Mood by berry of NPC … … |
| 9 | `GET_MARKS` | NPC | | its marks (bits, below) | Get marks of NPC … → … |
| 10 | `SET_MARK` | NPC | mark(s) | adds them; the marks after | Mark NPC … … |
| 11 | `CLEAR_MARK` | NPC | mark(s) | removes them; the marks after | Unmark NPC … … |
| 12 | `EMOTE` | NPC | an emote | **waits**: the bubble over the NPC; 0 if it can't show | Show emote … over NPC … |
| 13 | `ACTOR_IN_FRONT` | | | the actor ID in front of the player, or 65535 | Get NPC in front → … |
| 14 | `SET_CATCH_BONUS` | percent (150 = ×1.5; 0 or 100 none) | | the next battle's catch bonus; set it just before the battle | Catch bonus … % |
| 15 | `CATCH_BONUS_FROM_MOOD` | NPC | | sets the bonus from its mood (`interact.json`'s `catch_bonus`); the percent (0 below the first step) | Catch bonus by mood of NPC … → … |
| 16 | `MENU_SPECIES` | species | | which species the open menu is for (the C-Gear berry page shows its learned likes) | Menu species … |
| 17 | `MENU_HIDE` | | | hides the buttons (the menu stays open) | Hide menu |
| 18 | `MENU_SHOW` | | | shows them again | Show menu |
| 19 | `GET_ENTRY` | | | the value of the Interact list's entry chosen last | Get entry chosen → … |
| 20 | `LIST_CLEAR` | | | empties the Interact list | Clear the list |
| 21 | `LIST_ADD` | a text line of the map | a value (1-15), with `\| INTERACT_ENTRY_REPEAT` for one chosen again and again | adds an entry (12 at most); the count | Add to list … as … |
| 22 | `WANDERER_END` | an ending, `INTERACT_WANDERER_*`: `STAYS` 0, `RUNS_OFF` 1, `JOINED` 2, `BATTLE` 3, `ATTACKS` 4 | | a friendly wanderer's meeting (global script 10257) ends so: it stays; it sinks away now; it's gone now; its battle once the script ends (with the catch bonus set), or enraged (its Attack and Sp. Atk +1 at the start); 1. The wanderer's actor ID (0xf000 and on) works as an NPC's in the other actions | none (global script 10257 only) |
| 23 | `RECALL` | NPC (any of the map's, or a friendly wanderer met) | a ball item (`ITEM_ULTRA_BALL`; 0, or one with no art of its own, is the Poké Ball) | **waits**: the NPC goes into the ball as a recalled follower does (its white silhouette shrinks into it, the ball's sound, the ball goes). The NPC is then hidden: remove it with `remove_npc` (`ActorDelete`); a wanderer is gone at once. Waits first for an effect that plays (the follower's). 1, or 0 where it couldn't play (the NPC left as it was) | Recall NPC … into the … |
| 24 | `JOIN` | the PID's low half (a var: a met wanderer's 0x8029), or 0 | its high half (0x802a), or 0 | **waits**: the Pokémon of the gift routine's work (0x8010-0x8018, as `pokemon_gift`'s global 10256 takes them) joins as a caught one: the field fades out to the Pokédex's entry page for a species caught the first time (its cry otherwise), the nickname question, then the party, or a box with its message. With both halves 0 a new PID, shiny by chance as a wild one's (the Shiny Charm, the Pass Power, the debug Always shiny) where the shininess (0x8015) is 2. Recall and remove the NPC first: a `RECALL` after it in the same script froze the game (2026-12-22). `INTERACT_JOIN_PARTY` 1, `_BOX` 2, or `_NONE` 0 at once where both are full | Join as a caught one → … |

- **Mask** (MENU_OPEN's arg2, joined with `|`): choices `INTERACT_MASK_BATTLE` 0x1, `_FEED` 0x2, `_INTERACT` 0x4,
  `_ALL` 0x7; placement `INTERACT_MENU_BELOW` 0x100, `_ABOVE` 0x200, `_LIKE_TALK` 0x400 (where a talk bubble over the
  NPC wouldn't be), `INTERACT_MENU_STAY` 0x800 (the menu stays up after a choice; normally it hides until the next
  MENU_CHOOSE), and `INTERACT_MENU_REPEAT_FEED` 0x1000 (Feed again and again). Feed isn't shown while the bag has no
  berries, nor Interact while the list is empty.
- **Once a meeting:** the menu uses Feed and each entry once for the NPC, in its memory (until the area changes):
  picking a berry sets its `FED` mark, which greys Feed unless the mask has `INTERACT_MENU_REPEAT_FEED`; picking an
  entry greys it unless it was added with `INTERACT_ENTRY_REPEAT` (`LIST_ADD`'s value 0x100), and Interact greys
  once all are. A greyed button or row refuses with a shake and a beep. `CLEAR_MARK` of `FED` offers Feed again.
- **Choices** `INTERACT_CHOICE_*`: 0 `BATTLE`, 1 `FEED` (after a berry is picked: GET_BERRY), 2 `INTERACT` (after an
  entry is picked: GET_ENTRY), 4 `RUN` (B).
- **Reactions** `INTERACT_REACTION_*`, best first: 0 `FAVOURITE`, 1 `LOVES`, 2 `LIKES`, 3 `NEUTRAL`, 4 `DISLIKES`,
  5 `HATES`.
- **Marks** `INTERACT_MARK_*` (bits): 0x1 `FED` (set as a berry is picked, which uses Feed up), 0x2 `FED_LIKED`, 0x4 `PETTED`, 0x8 `TALKED`, 0x10 `ANGERED`,
  0x20 `GONE` (it won't appear again until the area changes: caught, beaten or fled), 0x40 `SCRIPT_1` and 0x80
  `SCRIPT_2` (yours: nothing in the game reads them).
- **Emotes** `INTERACT_EMOTE_*`: 1 `HEART`, 2 `HAPPY`, 3 `SAD`, 4 `ANGRY`, 5 `NOTE`, 6 `POISON`, 7 `ELLIPSIS`.
- **Moods** to compare with: `INTERACT_MOOD_UPSET` 97 (-3, upset enough to flee), `_FRIENDLY` 102 (2), `_HAPPY` 105
  (5), `_FOND` 106 (6), `_BEST` 108 (8, the most).

```c
interact(INTERACT_ACTION_GET_MOOD, 8, 0, var(0x8003));
if (var(0x8003) >= INTERACT_MOOD_HAPPY) {
    interact(INTERACT_ACTION_EMOTE, 8, INTERACT_EMOTE_HAPPY, var(0x800c));
} else {
    interact(INTERACT_ACTION_ADD_MOOD, 8, 1, var(0x800c));
}
```

A script mark remembers something about one Pokémon for the visit: `interact(INTERACT_ACTION_SET_MARK, 8,
INTERACT_MARK_SCRIPT_1, var(0x800c));`. Reading it back means testing a bit of `GET_MARKS`'s result, which the language
has no operator for; for a yes/no about the visit a map-local flag is simpler ([flags-and-variables.md](flags-and-variables.md)).

The standard behaviours (`feed()`, `pet()`, `battle()`, `run_off()`, `talk()`) are global scripts 10251-10255, and the
gift and joining 10857-10858: [scripting.md](../scripting.md#named-globals), [global-scripts.md](../global-scripts.md).

`RECALL` works on any NPC, not only an interaction's (2026-12-22): a trainer sending a Pokémon NPC back, a Pokémon
caught in a cutscene. The movement step `recall_into_ball` (action code 193, the hack's after the game's 0-192) does
the same inside a movement, into a Poké Ball: `apply_movement(npc, [recall_into_ball]); wait_movement();
remove_npc(npc);` ([scripting.md](../scripting.md#pokémon-interactions)).

```c
interact(INTERACT_ACTION_RECALL, 8, ITEM_ULTRA_BALL, var(0x800c));
remove_npc(8);
```

## debug

`Debug action, arg1, arg2, var` · `debug(action, arg1, arg2, var)` — **debug builds only.**

The debug menu's work (START in the field, `global_10200.s`). A release build (the editor's ROM Options, "debug build"
off) has no such command, so **never use it in the game's own scripts**: the script would break in the release.
The actions (`include/paperwhite2/debug_actions.h` says what each takes; "the target" is the party Pokémon the debug
menu's Party page changes, "the number" the value of the number entry `NUMBER_BEGIN` starts):

| # | `DEBUG_ACTION_*` | # | `DEBUG_ACTION_*` | # | `DEBUG_ACTION_*` |
| --- | --- | --- | --- | --- | --- |
| 0 | `FLAG_WORD` (ON/OFF in a word) | 26 | `WARP_ZONE` | 51 | `PARTY_ADD_PRESTIGE` |
| 1 | `FLAG_TOGGLE` | 27 | `MONEY_SET` | 54 | `WARP_ENTRALINK` |
| 2 | `PARTY_WORDS` | 28 | `MONEY_ADD_THOUSANDS` | 55 | `FORM_COUNT` |
| 3 | `PARTY_NEXT` | 29 | `INFO` | 56 | `SET_WILD_FORM` |
| 4 | `PARTY_SET_EV` | 30 | `NUMBER_BEGIN` | 57 | `FOLLOWER_SHADOW_WORD` |
| 5 | `PARTY_SET_IV` | 31 | `NUMBER_SHOW` | 58 | `FOLLOWER_SHADOW_NEXT` |
| 6 | `PARTY_SET_LEVEL` | 32 | `NUMBER_ADJUST` | 59 | `SET_BUFF` |
| 7 | `PARTY_SET_NATURE` | 33 | `NUMBER_GET` | 61 | `RECORDS_RESET` |
| 8 | `PARTY_MAKE_SHINY` | 34 | `CONDITIONS_WORLD` | 62 | `ENTREE_RANK_WORDS` |
| 9 | `PARTY_SET_FRIENDSHIP` | 35 | `CONDITIONS_PARTY` | 63 | `ENTREE_RANK_RAISE` |
| 10 | `PARTY_HEAL` | 36 | `CONDITIONS_RULES` | 64 | `ENTREE_RANKS_RESET` |
| 11 | `GIVE_POKEMON` | 37 | `CONDITIONS_PICK` | 65 | `ROAMERS_RELEASE_ALL` |
| 12 | `GIVE_ITEM` | 38 | `FOLLOWER_WORDS` | 66 | `ROAMERS_PAGE` |
| 13 | `GIVE_KEY_ITEMS` | 39 | `FOLLOWER_SET_STEPS` | 67 | `ROAMERS_WORDS` |
| 14 | `WORLD_WORDS` | 40 | `FOLLOWER_PICKUP` | 68 | `ROAMER_BRING` |
| 15 | `SET_DAY_PERIOD` | 41 | `FOLLOWER_CLEAR_ITEM` | 69 | `ROAMER_HEAL` |
| 16 | `SET_SEASON` | 42 | `FOLLOWER_RULES` | 70 | `ROAMERS_RESPAWN` |
| 17 | `SET_WEATHER` | 43 | `MEMORY_WORDS` | 71 | `ROAMERS_FREEZE` |
| 18 | `FLAG_GET` | 44 | `MEMORY_RESET_PEAKS` | 72 | `ROAMERS_RESET` |
| 19 | `FLAG_SET` | 45 | `WANDERER_WORDS` | 73 | `ROAMERS_EXPIRE` |
| 20 | `VAR_GET` | 46 | `SPAWN_GROUPS` | 74 | `CHAIN_ADD` |
| 21 | `VAR_SET` | 47 | `FLAG_WATCH` | 75 | `PLAYER_SWAP_SPRITE` |
| 22 | `ENCOUNTER_WORDS` | 48 | `FLAG_WATCH_ENTRY` | | |
| 23 | `SET_WILD_SPECIES` | 49 | `PARTY_LEVEL_100` | | |
| 24 | `SET_WILD_LEVEL` | 50 | `PARTY_ALL_LEVEL_100` | | |
| 25 | `WARP_LAST_CENTER` | | | | |

52, 53 and 60 are retired. Adding a debug option: `plugins.md`, Debug menu.

---

## Original commands the hack changed

These behave differently in Paper White 2 than in White 2:

| Text view (`.s` macro, ID) | What changed |
| --- | --- |
| `get_version(var)` (`GameGetVersion`, 224) | 22 is White 2, 23 Black 2 (not 0 and 1). In a place set to play as Black 2 (`EVENT_FLAG_BLACK2_*`), scripts see 23 |
| `version_message(...)` (`ActorMsgVersioned`, 73) | in a place set to play as Black 2, people say the Black 2 line |
| `key_info_get_chamber_key(var)` (`KeyInfoGetChamberKey`, 689) | reads `EVENT_WORK_REGI_CHAMBER` (0 as White 2, 1 the Iron Chamber's, 2 the Iceberg Chamber's) instead of Unova Link's key |
| `poke_party_get_count_by_species(species, var)` (276), `poke_party_find_by_species(...)` (280) | also count the hack's added species |
| `field_subscreen_disable()` (`FieldSubscreenDisable`, 587) | does nothing: scripts no longer turn the C-Gear off |
| `call_geonet()` (`CallGeonet`, 338) | the Pokémon Centers' globe opens the Season app |
| `call_friendly_shop_buy(shop, var)` (`CallFriendlyShopBuy`, 329) | shop 0xfc is an Entralink run's shop (Dream Dust), 0xfb the hub's Shard shop; the BP exchange's lists are `res/field/shops/bp_shops.json`'s |

## Original commands worth knowing

The game's commands most scripts use, by the language name the editor shows, with what isn't obvious from the name.
Old names (Frost's, the macro's) still read; the editor writes the first name.

| Text view | `.s` macro (ID) | Notes |
| --- | --- | --- |
| `lock_all()` / `unlock_all()` | `ActorsPauseAll` (46) / `ActorsUnpauseAll` (47) | freeze and free every NPC; the start and end of nearly every script |
| `face_player()` | `ActorSetEyeToEye` (116) | the NPC talked to turns to the player |
| `wait_moment()` | `FinishAllEvents` (48) | waits for the field's pending events (not a timed wait: that is `return_after_delay(frames)`, `VMSleep`, 3) |
| `end()` | `VMHalt` (2) | ends the script |
| `call_global_script(id)` | `RTCallGlobal` (28) | runs a global script and comes back; script variables are shared with it |
| `set_flag(n)` / `clear_flag(n)` / `flag(n)` | `FlagSet` (35) / `FlagReset` (36) | `n` may be a variable holding the flag's number |
| `set_var_flag_status(flag, var)` | `FlagGet` (37) | puts the flag's state (0 or 1) in a variable |
| `x = 5;` | `set_var_eq_val` / `WorkSetConst` (40) | stores the number as it is (any 0-65535) |
| `x += 5;` and the others | `WorkAdd` (38) ... | the number is read as a variable from 0x4000 to 0xBFFF (rule 1) |
| `store_random_number(var, n)` | `Random` (203) | 0 to n-1 |
| `store0x_d1(var(H), var(M))` | `RTCGetTime` (209) | the hour and the minute |
| `store0x_d2(var)` | `RTCGetSeason` (210) | the season: 0 spring, 1 summer, 2 autumn, 3 winter |
| `store0x_d3(var)` | `RTGetZoneID` (211) | the current zone |
| `get_hero_gender(var)` | `TrainerCardGetSex` (225) | 0 male, 1 female |
| `get_version(var)` | `GameGetVersion` (224) | 22 / 23: see above |
| `pokedex_mark_seen(0, species)` | `PokeDexRegist` (222) | marks a species seen, silently. **Kind 1 does nothing**; old names `species_display_de`, `poke_dex_regist` |
| `get_pokemon_param(var, slot, param)` | `PokePartyGetParam` (272) | a party Pokémon's detail; 158 is its level (`PKM_PARAM_LEVEL`); the card names the parameter |
| `get_party_count(var, mode)` | `PokePartyGetCount` (259) | mode 0 the party's size, 1 not Eggs, 2 able to battle, 3 Eggs, 5 empty slots |
| `give_item(item, count, var)` | `ItemAdd` (181) | adds silently, 1 if it fitted; for the fanfare and message use `item_gift(item, count)` |
| `take_item(item, count, var)` | `ItemSub` (182) | |
| `check_item_bag_number(item, count, var)` | `ItemCheckAmount` (184) | 1 if the bag has at least that many |
| `check_item_bag_space(item, count, var)` | `ItemCheckSpace` (183) | 1 if they would fit |
| `check_money(var, amount)` | `MoneyCheck` (251) | 1 if the player has the amount; past 16383, the amount must be in a variable (rule 1) |
| `heal_pokemon()` | `PokePartyRecoverAll` (260) | heals the party |
| `cry(species, 0)` | `PVPlay` (171) | |
| `play_sound(se)` / `play_fanfare(me)` / `wait_fanfare()` | `SEPlay` (166) / `MEPlay` (169) / `MEWait` (170) | |
| `yes_no_box(var)` | `YesNoWin` (71) | 0 Yes, 1 No (B answers No) |
| `setup_dialogue_selection(x, y, first, can_cancel, var)` | `ListMenuAnchorTopRight` (178) | a choice list; then `add_dialogue_option(text, hint, value)`, `show_dialogue_selection()`; B gives 65534 where it may cancel. The language's `menu { option(...) }` writes these |
| `start_trainer_battle(trainer, second, flags)` | `CallTrainerBattle` (133) | flags 1 lets the player lose and go on; `get_trainer_battle_result(var)` is 1 won, 0 lost |
| `start_wild_battle(species, level, flags)` | `CallWildBattle` (372) | `battle_store_result(var)` after; the language's `wild(...)` block does it all |
| `wait_camera()` | `EvCameraWait` (325) | Frost called it `end_camera_event`, which still reads |
| `remove_npc(id)` / `add_npc(id)` | `ActorDelete` (108) / `ActorAdd` (107) | for good, set the NPC's flag too, or it comes back on the next map load |
| `set_word_number(word, value, digits)`, `set_word_pokemon(word, species)`, `set_word_item(word, item)`, `set_word_player_name(word)` | `WordSet*` (92, 87, 77, 76) | fill `{0}`, `{1}`... of the next message |

Commands numbered 1000 and up are a map's **plugin** commands: the same number means different commands in
different files (the Battle Subway's, the Royal Unova's...). Use them only in files that already do.
