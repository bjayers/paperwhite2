# Writing scripts: a reference

The script language the editor's Script Editor shows (its Text view): what you can write, in one place. The editor
translates it to and from the `.s` files; the design and its reasons are in `design/script-language.md`, the hack's
global scripts in `global-scripts.md`, and every command's arguments in the Script Editor's sidebar (click a line).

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
  variable is its hex number, `0x4060` or `var(0x4060)` (0x4000-0x40FF are saved, 0x8000-0x8015 are the script's own).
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
text is printed; then `wait_message();` waits for A, and `close_all_message_boxes();` closes it. A text's own `{be01}`
at its end also waits for A.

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

  Without `below`, `above` or `like_talk`, the menu goes over the pair unless the script's last message was at the top.
- **`entry(line) { ... }`:** an entry of the Interact list, named by a text line, and what choosing it does. The list
  shows in the order written; the Interact choice isn't offered without entries.
- **`on feed`, `on battle`, `on run { ... }`:** what Feed, Battle and B do. Left out, the standard runs.
- **Inside the block**, these run the standard behaviours for its NPC and species:

  | Call | What it does |
  | --- | --- |
  | `feed()` | the berry just chosen, by how much the species likes it: eaten with an emote and a message (its favourite drops a berry), or refused; the mood changes |
  | `pet()` | welcome once it likes you (a heart, the mood up; at the most mood it asks to join; the first pet after a liked berry drops one), wary below, runs off when upset |
  | `battle()` | the menu closes, a wild battle with its mood's catch bonus, then it's gone until you leave the area |
  | `run_off()` | it runs off away from you and is gone until you leave the area |
  | `talk()` | its cry and its mood as an emote |

  `leave;` ends the interaction. After a section or entry, the menu comes back for the next choice, unless the Pokémon
  left (it ran off, joined or was battled).
- **Everything else** about the Pokémon is the `interact(...)` command's actions (`paperwhite2/interact_actions.h`):
  its mood (`INTERACT_ACTION_GET_MOOD`, `ADD_MOOD`), marks (`GET_MARKS`, `SET_MARK`), emotes (`EMOTE`), and more.
  Moods to compare with: `INTERACT_MOOD_UPSET`, `_FRIENDLY`, `_HAPPY`, `_FOND`, `_BEST`.

## Named globals

Global scripts called by name (`res/paperwhite2/scripts/globals.json`; their scripts in `global-scripts.md`). Each
sets its inputs' variables and calls the script; the result is in the variable given.

| Call | Script | Result |
| --- | --- | --- |
| `random_item(count, first)` | 10853 | 0x8012: 1 when given |
| `wild_battle(species)` | 10854 | 0x8012: 1, 2 or 3 by the result |
| `zone_reload()` | 2823 | 0x8000: 1 when it reloaded |
| `interact_feed(species, npc)`, `interact_pet`, `interact_battle`, `interact_run`, `interact_talk` | 10251-10255 | 0x8012: 1 when the Pokémon left (the standards, outside a block) |
| `interact_gift(item)` | 10857 | 0x8012: 1 when given (0 for a random berry) |
| `interact_join(species, level, ball)` | 10858 | 0x8012: 1 when it joined |
| `interact_wild_battle(species, npc)` | 10859 | 0x8012 as `wild_battle` |
