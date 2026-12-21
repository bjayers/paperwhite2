# Flags and variables

Which flags and variables the game, the hack and your own events use, what clears them, and which are free for new
events. The script language's syntax for them (`flag(n)`, `set_flag(n)`, `var(0x4060)`, `0x4060 += 1;`) is in
[`../scripting.md`](../scripting.md); the commands are in [`script-commands.md`](script-commands.md).

**Before taking one by hand, look it up** in the editor's **Flag and Var Reference** (every flag and variable, every
use with a link to it, what resets it, and your notes) or let a script card's **+ New flag** / **+ New variable** pick
one. Both read the same usage index of the scripts, the zones' events and the hack's code. A note you write in the
Reference (saved in `res/paperwhite2/scripts/notes.json`) counts as a claim: New flag skips noted ones.

## The spaces

### Flags

A flag is 0 or 1. Scripts name a flag by its number in decimal (`flag(2361)`) or hex (`flag(0x939)`); `.s` files and
the Reference use names like `EVENT_FLAG_0x0939` or a real name where one is known (`generated/flags.txt`).

| Flags | What they are | Cleared |
| --- | --- | --- |
| 1-0x63 (1-99) | **map-local**: for "this visit only" | at every map change |
| 0x64-0xbf7 (100-3063) | **saved** with the game | never, but the ranges below |
| 0x3a1-0x3ac | the Funfest missions' | when a mission starts |
| 0x5f0 + trainer ID (0x5f1-0x91d) | "trainer beaten", one per trainer; adding trainers extends it | 12 re-battle trainers' at every map change |
| 0xaa0-0xb03 (2720-2819) | **daily** flags (`EVENT_FLAG_DAILY_*`) | each midnight |
| 0xb04-0xbd8 | the hidden items' "found" flags (0xb04 + hidden item index) | never |
| 0x4000 and up | temporary, never saved | — |

Scripts can't name a temporary flag: any number from 0x4000 is read as a variable.

### Variables

A variable holds 0-65535. Write it as hex: `0x4060`, or `var(0x4060)` where a value is expected.

| Variables | What they are | Cleared |
| --- | --- | --- |
| 0x4000-0x401e | **map-local** saved variables | at every map change (`0x401f` is not) |
| 0x401f-0x41ae | **saved** with the game | never |
| 0x4020-0x402f | the object codes of NPCs whose model is `OBJ_CODE_WORK_00`-`_0F` (0x402f, `_0F`, no NPC uses) | — |
| 0x4031-0x403a | the map replacements' events (0x4031 is Opelucid's Kyurem freeze); the game sets them by event number, so no script names them | — |
| 0x8000-0x8061 | **the script's own** (scratch): each script starts with them at 0; a called global script shares them | when the script ends |

## Free for your events

These are what **+ New flag** and **+ New variable** pick from (`editor/src/modules/scripts/refs.ts`), in this order,
taking the first one nothing uses, the script on screen doesn't use and no note claims. Each range was checked unused
by `tools/paperwhite2/flag_usage.py` and `var_usage.py` on 2026-12-20 and again for this page; none is cleared by a map
change or a new day.

| Saved flags | Count |
| --- | --- |
| 0x939-0x95f (2361-2399) | 39 |
| 0x41c-0x44b (1052-1099) | 48 |
| 0xbdf-0xbf7 (3039-3063) | 25 |
| 0xa01-0xa4f (2561-2639) | 79 |
| 0xa80-0xa9f (2688-2719) | 32 |

| Saved variables | Count |
| --- | --- |
| 0x405b-0x406f | 21 |
| 0x4156-0x415f | 10 |
| 0x4197-0x419e | 8 |
| 0x41a0-0x41ae | 15 |

That is 223 flags and 54 variables. 0x939-0x95f is the end of the hack's own block (0x92f-0x95f): the hack's next
features take theirs from it too, so the Reference shows who has which. 0xbdf-0xbf7 sits after the debug menu's
toggles (0xbd9-0xbde) and is yours (2026-12-21): new debug toggles, if any, take a flag from the hack's own block.

**For a daily event** (resets at midnight), use an unused daily flag: 0xaa1-0xaa9, 0xaad-0xaae, 0xab0-0xab1,
0xab6-0xab7, 0xada, 0xaea-0xaee, 0xaf1-0xb02 (0xaef and 0xaf0 are yours already, below). New flag never picks these.

**For "this visit only"** (cleared when the player leaves the map): map-local flags 0x2-0xe and 0x11-0x63, and
map-local variables 0x4013-0x401e, which nothing uses. Map-local ones that other maps use are fine too, as long as the
same map doesn't.

**Don't take**, even where a search finds no use: 0x91e-0x92e (the trainers' range grows into it when trainers are
added), anything 0x5f0-0x91d or 0xb04-0xbd8 (reached as base plus index), 0x4020-0x403a (above; 0x402f, which no
NPC's model uses, is safe and yours already), and the script's own 0x8000s for anything that must last past the
script.

## The hack's own

Flags and variables the hack's features use, named in `generated/flags.txt` and `generated/vars.txt`. Don't set
these in your scripts unless the row says scripts may.

| Flag | Name | What, and who sets it |
| --- | --- | --- |
| 0x92f | `EVENT_FLAG_EXP_SHARE_OFF` | the party-wide Exp. Share is off; the Y shortcut's toggle (global 2818) and its C code |
| 0x930 | `EVENT_FLAG_SPAWN_HIDDEN` | always set: the spawn flag the NPC spawns give NPCs whose conditions fail (`paperwhite2_spawns.c`). Never clear it |
| 0x931 | `EVENT_FLAG_BLACK2_ROUTE_4` | Route 4 plays as Black 2's while set |
| 0x932 | `EVENT_FLAG_BLACK2_REVERSAL_MOUNTAIN` | Reversal Mountain as Black 2's |
| 0x933 | `EVENT_FLAG_BLACK2_MISTRALTON_CITY` | Mistralton City as Black 2's |
| 0x934 | `EVENT_FLAG_BLACK2_OPELUCID_CITY` | Opelucid City as Black 2's |
| 0x935 | `EVENT_FLAG_BLACK2_BLACK_CITY` | Black City (else White Forest) |
| 0x936 | `EVENT_FLAG_DAYCARE_COUNTER_EXPLAINED` | the Centers' Day Care attendant has explained her counter (`global_2100.s`) |
| 0x937 | `EVENT_FLAG_WONDER_TRADE_EXPLAINED` | the Wonder Trade attendant has explained (`global_10100.s`) |
| 0x938 | `EVENT_FLAG_WONDER_TRADE_SPECIAL_RECEIVED` | the Wonder Trade's one-time special reward was received (C) |
| 0xbd9-0xbde | `EVENT_FLAG_DEBUG_ALWAYS_SHINY`, `_NO_WILD_ENCOUNTERS`, `_WALK_THROUGH_WALLS`, `_FEWER_WILD_ENCOUNTERS`, `_NO_WANDERERS`, `_FORCE_TRIPLE` | the debug menu's toggles (`global_10200.s`) |

Scripts may set the `EVENT_FLAG_BLACK2_*` flags to switch a place, then call `zone_reload();` (global 2823) so the map
follows; `plugins.md`, Version places, has each place.

| Variable | Name | What, and who sets it |
| --- | --- | --- |
| 0x4050 | `EVENT_WORK_SEASON_SETTING` | the season's mode and hemisphere (the Season app, C) |
| 0x4051 | `EVENT_WORK_ZONE_LOAD_COUNTER` | zone loads, for the conditions' load seed (C, every zone load) |
| 0x4052-0x4057 | `EVENT_WORK_FOLLOWER_TALK_DAY_0`-`_5` | the Following Pokémon's daily friendship from a talk (C) |
| 0x4058 | `EVENT_WORK_SPAWN_PICK` | the day and time the zone's NPC spawns were picked for (C) |
| 0x4059 | `EVENT_WORK_REGI_CHAMBER` | the Underground Ruins' chamber: 0 as White 2, 1 the Iron Chamber's key, 2 the Iceberg Chamber's. Scripts may set it, then `zone_reload();` |
| 0x405a | `EVENT_WORK_WONDER_TRADE_COUNT` | Wonder Trades made, for the special reward's pity count (C) |

The original game's flags the hack's code reads: 0x960 (set on first entering the Hall of Fame: the Champion's
discount and the outbreaks), 0x961 (the player has Pokémon: the field menu's Pokémon entry, and the C-Gear's Party
page opening summaries) and 0x962 (the player has the Pokédex: the DexNav page opening Pokédex pages); Aspertia City's
opening sets both.

## Yours, from before the decomp

Your events made with Frost's editor and since, found by comparing the scripts and events with the original game
(`git diff w2-original`):

| Flag or variable | What | Where |
| --- | --- | --- |
| flags 0x1f4-0x257 (500-599) | the seasonal NPC spawns: global 10852 hides these NPCs and shows a random few of the season's | many zones' events, `aspertia_gate.s`, `global_10850.s` |
| flag 0x41b (1051) | Keldeo (set when it's beaten in Pledge Grove) | `pledge_grove.s` |
| flag 0xaef (2799), daily | the Route 20 Wurmple was fed today | `route_20.s` |
| flag 0xaf0 (2800), daily | the Pokémon Center lottery's daily gift (global 10851) | the Centers' events, `global_10850.s` |
| variables 0x4010-0x4012, map-local | per-visit state in Floccesy Ranch, Aspertia City and Route 20 | those scripts |
| variable 0x401f | set to 1 before calling the seasonal spawns (10852), which clears it; your note: "remove old night var script" | `aspertia_city.s`, `route_20.s`, `virbank_city.s`, `global_10850.s` |
| variable 0x402f | raising the Route 20 Wurmple | `route_20.s` |
| variable 0x4031 | the Route 20 Wurmple's affection. **Conflict:** the game also uses 0x4031 (Opelucid's Kyurem freeze, a map replacement event), which will change it during the story; your note already says to move it. Move it to one of the free variables above | `route_20.s` |

## The script variables (0x8000s) and who uses which

Each script starts with all of them at 0. A global script called with `call_global_script` (or a named global)
**shares** them: that is how inputs and results pass, and also how a global can overwrite yours. Keep a value you
need after a call in a variable the global doesn't touch.

| Variables | Used by |
| --- | --- |
| 0x8000-0x8003 | the inputs when the game itself starts a script (the C-Gear's messages, a Repel); `item_gift` (global 2805's item and count, kept on the stack around it); `zone_reload()`'s result (0x8000); the interaction block's menu choice (0x8000); the Entralink run's scripts (0x8000-0x8007) |
| 0x8008, 0x8009 | the `wild(...)` block: the result, the level, then the party's count |
| 0x800c | the editor's default for a result (Ask, the bag check before `on no_room`, Ifs in words, `interact` calls) |
| 0x8010 | the `trainer(...)` block's result; the first input of the named globals |
| 0x8010-0x8018 | the hack's named globals (`random_item`, `wild_battle`, `interact_*`, `pokemon_gift`): 0x8010 species (or count, item), 0x8011 level (or first item), **0x8012 the result**, 0x8013 the NPC (or the ball), 0x8014 form, 0x8015 shiny, 0x8016 held item, 0x8017 ability, 0x8018 gender |
| 0x8011 | also set by the game to the talked-to NPC's ID when a script starts from a talk |
| 0x8020-0x8028 | the Wonder Trade's script (`global_10100.s`) and the debug menu (`global_10200.s`) |

The interaction block sets 0x8017 and 0x8018 at each choice, so a section's own code shouldn't keep anything there.

## Checking by hand

```sh
.venv/bin/python tools/paperwhite2/flag_usage.py --csv flags.csv   # every flag: used, unused, its region
.venv/bin/python tools/paperwhite2/var_usage.py --check 0x405b     # fails if the variable is used
```

Both also list what they couldn't resolve (a flag set from a variable), which is why a free range is better than a
flag found unused by a search alone.
