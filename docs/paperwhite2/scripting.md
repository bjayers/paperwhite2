# Writing scripts: a reference

*All the reference docs (commands, flags and variables, IDs, the editor's pages): [reference/README.md](reference/README.md).*

The script language the editor's Script Editor shows (its Text view): what you can write, in one place. The editor
translates it to and from the `.s` files; the design and its reasons are in `design/script-language.md`, the hack's
global scripts in `global-scripts.md`, and every command's arguments in the Script Editor's sidebar (click a line).

The reference pages beside it:

- [`reference/script-commands.md`](reference/script-commands.md): every command the hack adds (`interact`,
  `entralink_run`, `pokemon_center`, `roamers`, `check_condition`, `get_party_level`, `reload_map_here`,
  `party_field_move_user`, `debug`) with all their actions and constants, the original commands the hack changed, and
  the original ones worth knowing.
- [`reference/flags-and-variables.md`](reference/flags-and-variables.md): what each range of flags and variables is,
  the hack's and your own, the script variables the globals use, and the ranges free for your events.

## A script

```c
script 3 {
    lock_all();
    face_player();
    if (flag(1210)) {
        say(14);
    } else if (0x4060 >= 2) {
        say(12);
        wild_battle(74);
        if (0x8012 == 1) {
            set_flag(1210);
            step_aside();
        }
    } else {
        say(10);
        0x4060 += 1;
    }
    unlock_all();
    end();
}

sub step_aside {
    apply_movement(2, [walk_left(1), face_right]);
    wait_movement();
    return();
}
```

- **Commands** are lowercase with underscores (`lock_all()`), with all their arguments.
- **Flags and variables:** `flag(510)` (`if (flag(510))`, `!flag(510)`), `set_flag(510)`, `clear_flag(510)`; a
  variable is its hex number, `0x4060` or `var(0x4060)` (0x4000-0x41AE are saved, but 0x4000-0x401E and flags 1-99
  are cleared at every map change; 0x8000-0x8061 are the script's own; which are free:
  [reference/flags-and-variables.md](reference/flags-and-variables.md)).
  `0x4060 = 2;`, `+=`, `-=`, `*=`, `/=`, `%=`, and a variable from another: `0x8008 = var(0x4060);`. Comparisons:
  `==`, `!=`, `<`, `<=`, `>`, `>=`, joined with `&&` and `||`.
- **Names for the file:** `alias hiker_talks = 0x4060;`, then `hiker_talks += 1;`.
- **Control:** `if`, `else if`, `else`; `switch (var(0x8010)) { case 0 { ... } case 1 { ... } else { ... } }`;
  labels and `goto` still work. `sub NAME { ... }` after the script is a routine (`NAME();`, `return();`).
- **Texts by line:** a message is its line in the map's text file, counted from 0 (`say(52)`); the sidebar shows it.
- **Species and items by number:** `wild_battle(74)`; saving writes the constant's name.
- **Movements:** `apply_movement(actor, [walk_up(2), face_left]);` (the steps by their names, a count in brackets),
  then `wait_movement();`. A movement several commands share is named: `movement M = [walk_up(2)];`.
- **Menus:** `menu(31, 1, 0, 1, var(0x8010)) { option(39, 0); option(40, 41, 1); }`, then a `switch` on its variable.
- **asm { }** keeps `.s` lines as they are, for anything else.

## Messages

Each shows its window, waits for a key and closes it:

| Shortcut | Window |
| --- | --- |
| `say(line)` | the bubble of the NPC talked to (`say(line, 0, box_type)` for another frame) |
| `say_npc(npc, line)` | the bubble of another NPC |
| `say_event(line)` | the grey event box (`say_event(line, position)`: 1 the top, 2 the bottom, the default) |
| `say_bubble(line)` | the info box (a position too) |
| `say_sign(line)` | a sign (a position too) |

For a message that stays up, write its command alone: `message(MSGFILE_SCRIPT, line, npc, 0, 0);` returns once the
text is printed; then `wait_message();` waits for A, and `close_all_message_boxes();` closes it. A text's own page
break at its end also waits for A.

The other windows have commands of their own: `message2(MSGFILE_SCRIPT, line, position, frame)` (the NPC talked to),
`event_grey_message(line, position)`, `bubble_message(line, position)` (the info box), `bordered_message(line,
position)` (a sign: it waits for A itself), `angry_message(line, position)` (a shout), `checker_message(line, x, y,
frame)` and `show_message_at(line, x, y, window)` (closed by `close_show_message_at(window)`). A position is 0 auto, 1
the top, 2 the bottom, 3 to 6 the corners (top left, bottom left, top right, bottom right).

In the Blocks view all of these are one **Message box** card: the style, its own slots, the text and what follows
(wait and close, wait and keep, no wait, or close at once where the text waits itself).

**In a text** (the Text Editor, and a message edited from a script), the two page breaks show as `\l` and `\c`, and
are typed so; the file keeps the game's codes:

| In the editor | In the file | What it does |
| --- | --- | --- |
| a line break | `\n` | the next line |
| `\l` | `{be00}` | waits for A, then the next line scrolls in (after a box's second line, mid-sentence) |
| `\c` | `{be01}` | waits for A, then a new box (a new sentence or thought) |

## Other scripts of the file

`Script_8();` runs the file's script 8 and comes back after it (`VMCall`); `goto Script_8;` goes on there and doesn't
come back (`VMJump`). The Blocks view shows both as a **Run script** card, with the file's scripts to pick from.

## Wild battles

A battle with a wild Pokémon and what follows each way it can end, the hack's global wild battle's sequence
(global_10850.s, Script_5) written in place:

```c
wild(504, four_fifths_lead) {      // Patrat, at four fifths of the lead's level
    on won {                        // it fainted
        set_flag(513);
    }
    on caught {
        set_flag(514);
    }
    on ran {                        // the player ran, or it fled
        say(12);
    }
}
```

- **`wild(species, level, flags)`:** the level a number (`wild(504, 12)`), a variable (`var(0x8023)`), or
  `four_fifths_lead`; the flags after it where they aren't 1 (the game's own battles' and the global's).
- **`on won`, `on caught`, `on ran`:** what follows; one left out does nothing more. Each ends the battle's scene
  first (`wild_battle_end()`).
- **A loss** blacks out by itself (`wild_battle_lose()`, then the script ends), as the global does.
- It uses 0x8008 (the result) and 0x8009 (the level, then the party's count), as the global does. The standalone
  commands (`start_wild_battle`, `battle_store_result`, ...) and `wild_battle(species)` still work.

## Trainer battles

A battle with a trainer, as the game's scripts write one (the battle, its result in 0x8010, the scene's end), and what
follows:

```c
trainer(TRAINER_LEADER_CHEREN) {       // a loss blacks out: the script ends there
    on won {
        set_flag(513);
    }
}
trainer(TRAINER_RIVAL, 0, 1) {         // flags 1: the player may lose and go on
    on won {
        say(12);
    }
    on lost {
        heal_pokemon();                 // as the game does after the rival's first battle
        say(13);
    }
}
```

- **`trainer(trainer, second, flags)`:** the second trainer (a double battle's other; 0 for none, the usual) and the
  flags (0 the usual) where they aren't the usual. Flags 1 lets the player lose and go on (the rival's first battle),
  4 raises the foe's levels as at the Funfest.
- **`on won`:** after the battle's scene ends on a win. **`on lost`** only with flags that let the player lose;
  otherwise a loss blacks out (`trainer_battle_lose()`, which ends the script).
- 39 of the game's battles read so; the others (a battle chosen among versions or rivals, then its result) stay their
  commands (`start_trainer_battle`, `get_trainer_battle_result`, `trainer_battle_end`, `trainer_battle_lose`).

## Gifts

```c
item_gift(ITEM_POTION, 2);             // its fanfare and message, or "no more room" where the bag is full
item_gift(ITEM_RARE_CANDY, 1) {
    on no_room {                        // after the game's own message
        unlock_all();
        end();
    }
}
pokemon_gift(133, 10);                 // Eevee at level 10
pokemon_gift(133, 10, 0, 2, 0, 4, 3) { // form 0, shiny by chance, no item, a Poké Ball, its hidden ability
    on no_room {
        say(14);
    }
}
```

- **`item_gift(item, count)`** is the game's own item gift (181 of its scripts): global 2805 gives the item with the
  fanfare and the message of the pocket it goes in, or says the bag has no room; 0x8000 and 0x8001 are kept on the
  stack around it. With **`on no_room`**, the bag is checked first (into 0x800c) and the section runs after the
  game's message where it had no room.
- **`pokemon_gift(species, level, form, shiny, item, ball, ability, gender)`** gives a Pokémon (global 10256,
  `global_10250.s`): to the party with the fanfare, "received", and a nickname if the player wants one; to the PC where
  the party is full ("was sent to the PC"); where both are full, "There's no room", then `on no_room`. After the
  level, the arguments where they aren't the usual: form 0; shiny 0 never (as the game's gifts), 1 always, 2 by
  chance; item 0 none; ball 4 a Poké Ball; ability 0 the first, 1 the second, 2 either (the usual), 3 the hidden one;
  gender 0 male, 1 female, 2 by the species' ratio (the usual). Its result is in 0x8012 (1 given, 0 no room).

## In the Blocks view: Ask, choice lists and conditions in words

These are cards over statements the language already has; the Text view shows the statements.

- **Ask** is a question and its answer: the question's message box left up (its command alone), `yes_no_box(var(V))`,
  sometimes a close, and the `if` on the answer; **Yes** and **No or B**. The window puts 0 for Yes and 1 for No; B
  answers No. A new one asks in the talk window, into 0x800c, and closes the question once answered:

  ```c
  message2(MSGFILE_SCRIPT, 3, 0, 0);
  yes_no_box(var(0x800c));
  close_message_box();
  if (var(0x800c) == 0) {
      say(4);                           // Yes
  } else {
      say(5);                           // No, or B
  }
  ```

- **Choice list** is a `menu` and the `switch` on its variable: each option its text, its value and its cards; an
  option with no case of its own shows "as otherwise" and does what **B, or else** does (B gives 65534 where the menu
  lets B cancel). With one option the switch is an if. A menu laid out otherwise stays a menu and its switch.
- **An If in words:** the condition's form **the bag** (has or lacks an item × a count), **the party** (has or lacks a
  species) or **the season** (is or isn't spring, summer, autumn, winter), each read by its command just before the
  if, the If card holding both:

  ```c
  check_item_bag_number(ITEM_POTION, 2, var(0x800c));   // the bag has 2 Potions
  if (var(0x800c) == 1) { ... }
  poke_party_get_count_by_species(25, var(0x800c));     // the party has a Pikachu
  if (var(0x800c) != 0) { ... }
  store0x_d2(var(0x800c));                               // the season: 0 spring, 1 summer, 2 autumn, 3 winter
  if (var(0x800c) == 3) { ... }
  ```

  The time of day has no command (only the hour, `store0x_d1`, and the periods move with the season), so it has no If.

## In the Blocks view: the camera, warps and moves on the map

The cards show these in words and on the zone's map; the script keeps the game's units.

- **`move_camera(pitch, yaw, distance, x, y, z, frames)`** (EvCameraMoveTo, `src/ov036/scrcmd_camera.c`): pitch and
  yaw are 65536ths of a turn (9688 is 53.2°, the normal camera's pitch), the distance and the target fx32 (4096 a
  unit, 16 units a tile), the frames the time the move takes, each angle turning the short way. A tile's centre is
  tile × 16 + 8 units, so the target for tile (16, 10) at ground 0 is `0x108000, 0, 0xa8000`. The camera ends at the
  target plus the distance along the pitch and yaw (south of the target at yaw 0), looking at the target plus the
  camera's offset (the zone's normal camera's, 4 units up); the field of view stays. The card shows the tile, the
  height in tiles, degrees, units and frames, and a click on its preview sets the target.
- The target holds only once the camera is unbound from the player: `start_camera_event()`, `lock_camera()`, then
  `move_camera(...)` and `wait_camera()`; `reset_camera(frames)` back to the normal camera over the player,
  `release_camera()` and `stop_camera_event()` after. Bound, the game keeps the player as the target every frame.
- **Warps:** `map_change_warp(zone, x, z, direction)` (and `teleport_warp`, `teleport_warp2` with a height in tiles
  before z, `quicksand_warp` without a direction); the direction 0 up, 1 down, 2 left, 3 right.
- **Moves on the map:** each Move's walk is worked out from the movements' descriptions, after the Moves and Place NPCs
  before it, the NPCs starting where the zone's events put them and the player in front of the NPC talked to (or on
  the trigger that runs the script). Only a preview: collisions and scripted moves of other kinds aren't followed.

## Pokémon interactions

A Pokémon NPC's whole interaction menu (Feed, Battle and Interact over or under it; `design/pokemon-interaction.md`)
is one block:

```c
script 13 {
    lock_all();
    face_player();
    cry(504, 0);
    message(MSGFILE_SCRIPT, 51, 8, 0, 0);   // a greeting: the lines before the block
    wait_message();
    close_all_message_boxes();
    interaction(8, 504) {                   // NPC 8, species 504 (Patrat)
        entry(46) {                         // the Interact list's entries: a text line each
            pet();
        }
        entry(47) {
            message(MSGFILE_SCRIPT, 52, 8, 0, 0);
            wait_message();
            close_all_message_boxes();
            talk();
        }
        on feed {                           // leave a section out for the standard one
            feed();
            set_flag(513);
        }
    }
    wait_moment();
    unlock_all();
    end();
}
```

- **`interaction(npc, species, options...)`:** the menu over NPC `npc` (its number on the map) for `species`.
  Options, after the species, any of:

  | Option | Meaning |
  | --- | --- |
  | `stay` | the menu stays up after a choice (normally it hides until the next choice) |
  | `below`, `above` | the menu under or over the pair, whatever the messages do |
  | `like_talk` | the menu where a talk bubble over the NPC would not be (under it when the NPC is north of you) |
  | `no_battle`, `no_feed` | Battle or Feed not offered |
  | `repeat_feed` | Feed can be used again and again (otherwise once a meeting: a Munchlax you can keep feeding) |
  | `first_ability`, `second_ability`, `hidden_ability` | the ability it joins with when `pet()` asks it along (otherwise either of its first two, at random) |
  | `male`, `female` | the gender it joins with (otherwise by the species' ratio) |
  | `no_dex` | its species isn't marked seen in the Pokédex (otherwise it is, silently, when the interaction opens) |

  Without `below`, `above` or `like_talk`, the menu goes over the pair unless the script's last message was at the top.
  The joining's ability and gender are set at each choice (0x8017 and 0x8018, `WorkSetConst`), which the standard
  `pet()` hands to the joining (global 10858); the Pokédex mark is `pokedex_mark_seen(0, species)` before the menu. An
  interaction written before 2026-12-20 has neither: it reads with `no_dex`, and saved again it gets the usual joining
  (it joined with its hidden ability, as a male, before). The card shows them in its Pokémon row: "Joins with ability
  either / first / second / hidden, gender by ratio / male / female" and a "Mark seen in the Pokédex" checkbox, on
  for a new card. A new interaction filled from a gendered sprite (`res/field/actors/pokemon/*_female`, `*_male`:
  Venusaur, Combee, Gible and the rest) takes that gender.
- **`entry(line) { ... }`:** an entry of the Interact list, named by a text line, and what choosing it does. The list
  shows in the order written; the Interact choice isn't offered without entries. `entry(line, repeat) { ... }` can be
  chosen again and again (the card's "again and again" box).
- **Once a meeting (since 2026-12-21):** Feed and each entry can be used once, then their button or row is greyed and
  refuses with a shake and a beep, as a move that can't be made; Interact greys once every entry is used. Feed counts
  as used once a berry is picked, whether it's eaten or refused. Battle ends the meeting anyway. The game remembers it
  in the Pokémon's memory with its mood, which lasts until you leave the area (a zone change; a battle's return to the
  same zone keeps it; it isn't saved, so continuing a save starts afresh): come back later and it's a new meeting.
  `repeat_feed` and `entry(line, repeat)` lift it. An interaction written before then has neither word and reads as
  once, the new usual.
- **`on feed`, `on battle`, `on run { ... }`:** what Feed, Battle and B do. Left out, the standard runs.
- **Inside the block**, these run the standard behaviours for its NPC and species:

  | Call | What it does |
  | --- | --- |
  | `feed()` | the berry just chosen, by how much the species likes it: eaten with an emote and a message (its favourite drops a berry), or refused; the mood changes |
  | `pet()` | welcome once it likes you (a heart, the mood up; at the most mood it asks to join, and once it has joined it goes into its ball as a recalled follower does; the first pet after a liked berry drops one), wary below, runs off when upset |
  | `battle()` | the menu closes, a wild battle with its mood's catch bonus, then it's gone until you leave the area |
  | `run_off()` | it runs off away from you and is gone until you leave the area |
  | `talk()` | its cry and its mood as an emote |

  `leave;` ends the interaction. After a section or entry, the menu comes back for the next choice, unless the Pokémon
  left (it ran off, joined or was battled).
- **The include:** the block writes `INTERACT_*` names, so its file needs `paperwhite2/interact_actions.h` at its
  top (as `route_19.s` has it). Apply adds it when it's missing (2026-12-21), and a build without it fails, naming
  the unknown names. See
  [reference/script-commands.md](reference/script-commands.md#three-rules-that-apply-to-every-command).
- **Everything else** about the Pokémon is the `interact(...)` command's actions (`paperwhite2/interact_actions.h`,
  each listed in [reference/script-commands.md](reference/script-commands.md#interact)):
  its mood (`INTERACT_ACTION_GET_MOOD`, `ADD_MOOD`), marks (`GET_MARKS`, `SET_MARK`), emotes (`EMOTE`), and more.
  Moods to compare with: `INTERACT_MOOD_UPSET`, `_FRIENDLY`, `_HAPPY`, `_FOND`, `_BEST`. The Blocks view shows each
  action as its own card, in words ("Get mood of NPC 8 → 0x8003", "Show emote Happy over NPC 8", "Add mood to NPC 8
  1"), with only its own slots and the action as a dropdown.
- **Into a ball, as a follower is recalled (2026-12-22):** any NPC of the map, a Pokémon or not, can go into a ball
  with the Following Pokémon's recall: its white silhouette shrinks into the ball, with the ball's sound, and the ball
  goes. Two ways:
  - `interact(INTERACT_ACTION_RECALL, npc, ball, var(0x800c));` (the card "Recall NPC 8 into the Ultra Ball"): `ball`
    is an item (`ITEM_ULTRA_BALL`; 0, or a ball with no art of its own, is the Poké Ball). The script waits for it,
    then the NPC stays hidden: remove it with `remove_npc(npc);` (`ActorDelete`) after. The result is 1 when it
    played, 0 when it couldn't (the NPC is then left as it was).
  - The movement step `recall_into_ball` (`apply_movement(npc, [recall_into_ball]);` then `wait_movement();`), always
    into a Poké Ball, for a recall among other steps; the NPC stays hidden after it, for the script to delete.

  Only one ball effect plays at a time: either waits for the follower's own effect to end first. The standard pet's
  joining uses the action (into the ball it joined in), and so does a friendly wanderer's.
- **The Pokédex:** `pokedex_mark_seen(0, species)` (`PokeDexRegist`, field command 222; the card "Mark seen in the
  Pokédex") marks a species seen, without a message; kind 1 does nothing. Its old names, `species_display_de` and
  `poke_dex_regist`, still read.
- **A party Pokémon's details:** `get_pokemon_param(var(0x8009), slot, 158)` puts party slot `slot`'s level (158,
  `PKM_PARAM_LEVEL`) in 0x8009; the card names the parameter (species, item, ability, level, the stats and the rest the
  command reads).

## Warping into the Entralink

An NPC can send the player into the Entralink as the C-Gear's Entralink button does, with
`entralink_run(ENTRALINK_RUN_ACTION_WARP_IN, 0, 0, var)` (the `EntralinkRun` command, action 49; its other actions
are in [reference/script-commands.md](reference/script-commands.md#entralink_run)):

```c
script 4 {
    lock_all();
    face_player();
    say(12);                                 // "Off you go!"
    entralink_run(ENTRALINK_RUN_ACTION_WARP_IN, 0, 0, var(0x8000));
    unlock_all();
    end();
}
```

- **Last thing in the script:** the warp starts once the script has ended, so only `unlock_all()` and `end()` come
  after it. Messages or moves after it would run first and then be cut off by the warp.
- **Where:** the NPC's zone must have `entralink_warp: true` (the zone's JSON in `res/field/zones/`, or the Zone
  editor), as Route 1 has. Pokémon Centers, most indoor zones and the Entralink itself don't; there the game shows its
  own "can't warp here" message instead. The warp also refuses while surfing or diving, with a partner following, or
  with the player standing on a trigger or an NPC's tile (talking to an NPC is fine).
- **What it does:** the hub's exit (and its NPC) bring the player back to where they stood, the field is the
  Entralink's, and the C-Gear's link is shut down, as with the C-Gear. In the Union Room it does nothing and the
  variable is 0; otherwise the variable is 1.
- **The name:** `ENTRALINK_RUN_ACTION_WARP_IN` needs the file to include `paperwhite2/entralink_run_actions.h`
  Apply adds it when it's missing, and a build without it fails, naming the name; or write the number,
  `entralink_run(49, 0, 0, var(0x8000))`.

  ```c
  #ifdef PAPERWHITE2
  #include "paperwhite2/entralink_run_actions.h"
  #endif
  ```

## Templates

The Blocks view's templates (`res/paperwhite2/scripts/templates.json`, dropped from its sidebar) are statements of
this language with placeholders, filled where one is dropped: `$npc` the NPC whose script it is, `$species` its species,
`$gender` its gender where its sprite is a gendered one (`male` or `female`, an interaction's option; left out with its
comma where it isn't, and an interaction for `$species` takes it without being written), `$new_flag` and
`$new_flag2`... the next free flags, `$new_var` and `$new_var2`... the next free saved variables (the ranges in
[reference/flags-and-variables.md](reference/flags-and-variables.md#free-for-your-events)), `$text` a text to pick.
For example:

```c
lock_all();
face_player();
if (flag($new_flag) == 0) {
    say($text);
    item_gift(ITEM_POTION, 1) {
        on no_room {            // the bag was full: the flag stays clear, for next time
            unlock_all();
            end();
        }
    }
    set_flag($new_flag);
}
say($text);
unlock_all();
end();
```

## Named globals

Global scripts called by name (`res/paperwhite2/scripts/globals.json`; their scripts in `global-scripts.md`). Each
sets its inputs' variables and calls the script; the result is in the variable given.

| Call | Script | Result |
| --- | --- | --- |
| `random_item(count, first)` | 10853 | 0x8012: 1 when given |
| `wild_battle(species)` | 10854 | 0x8012: 1 caught, 2 won (it fainted), 3 ran (or it fled); a loss blacks out |
| `zone_reload()` | 2823 | 0x8000: 1 when it reloaded |
| `interact_feed(species, npc)`, `interact_pet`, `interact_battle`, `interact_run`, `interact_talk` | 10251-10255 | 0x8012: 1 when the Pokémon left (the standards, outside a block) |
| `interact_gift(item)` | 10857 | 0x8012: 1 when given (0 for a random berry) |
| `interact_join(species, level, ball, ability, gender, actor)` | 10858 | 0x8012: 1 when it joined (ability 0 first, 1 second, 2 either, 3 hidden; gender 0 male, 1 female, 2 by ratio); the actor goes into the ball and is deleted, then it joins as a caught one (the Pokédex's page, a nickname, the party or a box) |
| `interact_wild_battle(species, npc)` | 10859 | 0x8012 as `wild_battle` |
| `pokemon_gift(species, level, ...)` | 10256 | 0x8012: 1 when given; the language's block (Gifts), with its usual arguments left out |
