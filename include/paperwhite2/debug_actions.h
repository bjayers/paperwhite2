#ifndef PAPERWHITE2_DEBUG_ACTIONS_H
#define PAPERWHITE2_DEBUG_ACTIONS_H

// Paper White 2: the actions of the debug menu's script command, Debug action, arg1, arg2, result
// (include/paperwhite2/debug_commands.h), and their arguments' values. Only #defines, since the scripts include it
// (res/field/scripts/global_10200.s). "The number" is the value of the number entry that DEBUG_ACTION_NUMBER_BEGIN
// starts; "the target" is the party's Pokémon that the Party menu changes, the first until Target changes it

// Puts ON or OFF in word arg1 by flag arg2, and returns the flag
#define DEBUG_ACTION_FLAG_WORD 0
// Flips flag arg1, and returns its new state
#define DEBUG_ACTION_FLAG_TOGGLE 1

// Puts the target's species in word arg1 and its slot (from 1) in word arg1 + 1. Returns FALSE without a target
#define DEBUG_ACTION_PARTY_WORDS 2
// Makes the next Pokémon of the party the target, after the last the first
#define DEBUG_ACTION_PARTY_NEXT 3
// Sets the target's EV of stat arg1 (a DEBUG_STAT_*) to arg2 and recalculates its stats; the 510 total isn't checked.
// Puts the value in word 2 and the stat's name in word 3
#define DEBUG_ACTION_PARTY_SET_EV 4
// Sets the target's IV of stat arg1 (a DEBUG_STAT_*, or DEBUG_STAT_ALL for the six) to arg2 and recalculates its
// stats. Puts the value in word 2 and the stat's name in word 3
#define DEBUG_ACTION_PARTY_SET_IV 5
// Sets the target's level to the number: its experience to that level's first, then its stats; the moves stay
#define DEBUG_ACTION_PARTY_SET_LEVEL 6
// Sets the target's nature to the number and recalculates its stats
#define DEBUG_ACTION_PARTY_SET_NATURE 7
// Makes the target shiny with the Shiny Candy's PID. Returns a DEBUG_SHINY_* result
#define DEBUG_ACTION_PARTY_MAKE_SHINY 8
// Sets the target's friendship to arg1
#define DEBUG_ACTION_PARTY_SET_FRIENDSHIP 9
// Heals the whole party (PokeParty_RecoverAll), as a Pokémon Center does
#define DEBUG_ACTION_PARTY_HEAL 10
// Gives a Pokémon of species arg1 in form arg2 at the number's level, as a script's gift does, to the party or else the
// boxes. Puts its species in word 0 and returns a DEBUG_GIVE_* result
#define DEBUG_ACTION_GIVE_POKEMON 11

// Gives item arg1, as many as the number. Puts its name in word 0 and returns whether the bag had room
#define DEBUG_ACTION_GIVE_ITEM 12
// Gives the key items that are safe to have early (sDebugKeyItems) and that the bag doesn't hold. Returns how many
#define DEBUG_ACTION_GIVE_KEY_ITEMS 13

// Puts the time of day override's name in word 0, the forced season's in word 1 and the forced weather's in word 2
#define DEBUG_ACTION_WORLD_WORDS 14
// Sets the time of day override to arg1: 0 off, else a DAY_PERIOD_* + 1
#define DEBUG_ACTION_SET_DAY_PERIOD 15
// Locks the season to arg1 - 1 (SEASON_SPRING to SEASON_WINTER) through the season mode, saving the mode it replaces,
// or with 0 sets that mode again. The season changes at the next map change into an exterior
#define DEBUG_ACTION_SET_SEASON 16
// Sets the weather override to arg1: 0 off, else a WEATHER_* + 1, and changes the field's weather now
#define DEBUG_ACTION_SET_WEATHER 17
// Puts the number's flag in words 0 (decimal) and 1 (hex), and ON or OFF in word 2. Returns the flag
#define DEBUG_ACTION_FLAG_GET 18
// Sets (arg1 TRUE) or clears the number's flag
#define DEBUG_ACTION_FLAG_SET 19
// Puts variable arg1 in words 0 (decimal) and 1 (hex) and its value in word 2. Returns its value
#define DEBUG_ACTION_VAR_GET 20
// Sets variable arg1 to the number
#define DEBUG_ACTION_VAR_SET 21

// Puts the species override's name in word 0 and the wild level override in word 1, or Off
#define DEBUG_ACTION_ENCOUNTER_WORDS 22
// Sets the species override to the number, 0 for off
#define DEBUG_ACTION_SET_WILD_SPECIES 23
// Sets the wild level override to the number, 0 for off
#define DEBUG_ACTION_SET_WILD_LEVEL 24

// Warps to the town of the last Pokémon Center the player used, at its fly spot, as Teleport does. The script ends
// after it
#define DEBUG_ACTION_WARP_LAST_CENTER 25
// With arg1 0, returns whether the number's zone has a fly spot; with 1, warps there as the script command
// MapChangeFlyWarp does (a door's fades out and in), and the script goes on after it in the new field, so its message
// window must be closed first
#define DEBUG_ACTION_WARP_ZONE 26
// Sets the money to the number, and puts it in word 0
#define DEBUG_ACTION_MONEY_SET 27
// Adds arg1 thousand to the money, up to the most it holds, and puts it in word 0
#define DEBUG_ACTION_MONEY_ADD_THOUSANDS 28

// Puts the Info message's words (the zone, the position, the season, the time, the weather and the follower) and
// returns whether the player is on rails, whose message shows the rail position
#define DEBUG_ACTION_INFO 29

// Starts a number entry of kind arg1 (a DEBUG_NUMBER_*), at the kind's start: the target's value, the game's, arg2
// for DEBUG_NUMBER_VALUE, or else the last one entered of the kind. A form's range is the forms of species arg2 for
// DEBUG_NUMBER_FORM, of the forced wild species for DEBUG_NUMBER_WILD_FORM
#define DEBUG_ACTION_NUMBER_BEGIN 30
// Puts the number in word 0, its name (a species, an item, a nature, a place, a flag's state, or the hex of a flag or
// variable ID) in word 1 and the step in word 2, and returns the kind's message
#define DEBUG_ACTION_NUMBER_SHOW 31
// Changes the number by arg1, a DEBUG_NUMBER_STEP_*
#define DEBUG_ACTION_NUMBER_ADJUST 32
// Returns the number, and keeps it as the kind's last
#define DEBUG_ACTION_NUMBER_GET 33

// The conditions' readout (docs/paperwhite2/plugins.md, Conditions). Puts the world's words: the season (0), the
// time (1), the weather (2), the zone and its place (3, 4), its parent zone and place (5, 6), indoors or outdoors (7),
// the terrain groups under the player (8) and the follower (9), and the follower (10)
#define DEBUG_ACTION_CONDITIONS_WORLD 34
// Puts the lead's and the party's words: the lead's species (0), level (1), HP percent (2), status (3) and nature (4),
// the party's level (5), the adjusted level (6) and the wild levels' range (7, 8), the zone loads (9), the
// load seed (10), the save clock's day number (11) and the day seed (12). Returns FALSE without a lead
#define DEBUG_ACTION_CONDITIONS_PARTY 35
// Puts the names of the debug samples' rules from arg1 (0, 2, 4) and whether each matches (1, 3, 5), three at most.
// Returns how many, 0 past the last or without the samples' table
#define DEBUG_ACTION_CONDITIONS_RULES 36
// Puts the samples' pick (Conditions_Select): with a check seed (0, and its seed in 1), with the load seed (2) and with
// it again (3), which is the same pick, and a keyed seed, the load seed with key 1 (4)
#define DEBUG_ACTION_CONDITIONS_PICK 37

// The Following Pokémon's record and rules (docs/paperwhite2/following-pokemon.md, "Dialogue rules, gifts and steps"),
// each FALSE without a follower. Puts its species (0), its steps since its last gift (1), its total steps (2) and its
// waiting item (3)
#define DEBUG_ACTION_FOLLOWER_WORDS 38
// Sets its steps since its last gift to the number
#define DEBUG_ACTION_FOLLOWER_SET_STEPS 39
// Finds an item now (FollowingDebug_ForcePickup): its species in word 0 and the item in word 3; FALSE when none was
// found
#define DEBUG_ACTION_FOLLOWER_PICKUP 40
// Forgets its waiting item
#define DEBUG_ACTION_FOLLOWER_CLEAR_ITEM 41
// Puts the talk rule that would be chosen now (0), its priority (1) and how many talk rules match (2), and the ambient
// (3) and pickup rules (4) that would be
#define DEBUG_ACTION_FOLLOWER_RULES 42

// The Memory page (include/paperwhite2/vram_stats.h, field_actor.h's FldBillboardCacheStats): puts the sprite cache's
// entries in use (0), its size (1), those loaded on demand (2), its peak (3), the sprites that found no entry (4), the
// texture VRAM in use (5), its peak (6), the largest free block (7) and the failed allocations (8), in KB but 8, and
// the total (9); the palette VRAM's the same in bytes (10 to 14); the billboards in use (15) of (16) and the materials
// (17) of (18)
#define DEBUG_ACTION_MEMORY_WORDS 43
// Starts the peaks and the failure counts over from now
#define DEBUG_ACTION_MEMORY_RESET_PEAKS 44

// The wanderers (include/paperwhite2/wanderers.h): puts how many are drawn, up to 3 (0), and the first 3's species
// (1, 3, 5) and their level, shininess and state (2, 4, 6), or none
#define DEBUG_ACTION_WANDERER_WORDS 45

// The zone's spawn groups (include/paperwhite2/spawns.h) from the one arg1 counts, a line each in words 0 to 2: its
// index in groups.json, how many of its members can appear now and the one it picked; how many (at most 3)
#define DEBUG_ACTION_SPAWN_GROUPS 46

// The flag watch (include/paperwhite2/flag_watch.h): starts watching the number's flag, with an empty log, and puts
// the flag in word 0
#define DEBUG_ACTION_FLAG_WATCH 47
// The flag watch's change arg1 (from 0) in words 0 to 14 (DebugCommands_FlagWatchEntry); 0 where the log has no
// such change (word 0 the watched flag, word 1 how many it has), else 1, or 2 for one of a script's commands
#define DEBUG_ACTION_FLAG_WATCH_ENTRY 48
// Sets the target to level 100: its experience to level 100's, then its stats; the moves stay
#define DEBUG_ACTION_PARTY_LEVEL_100 49
// Sets every Pokémon of the party but Eggs to level 100, as DEBUG_ACTION_PARTY_LEVEL_100 does
#define DEBUG_ACTION_PARTY_ALL_LEVEL_100 50
// Raises the target's prestige level by one (paperwhite2/prestige.h) and puts its shown level in word 2. Returns
// FALSE below level 100 or at the greatest
#define DEBUG_ACTION_PARTY_ADD_PRESTIGE 51

// 52 and 53 were the Pokédex's Fill and National, removed

// Warps into the Entralink as the Pass Power app's Entralink button did (func_ov033_021773e4, then
// EventEntralinkWarpIn_Create), which refuses with its own message where the zone's entralink_warp flag is clear,
// standing on a trigger's tile or inside an NPC's (talking to one is fine), surfing or with a partner. The hub's NPC
// warps back to where the player was. Returns FALSE, with no warp, in the Union Room's zones, whose field has overlay
// 34 in place of overlay 33's warp code
#define DEBUG_ACTION_WARP_ENTRALINK 54

// Returns how many forms species arg1 has (its personal record's form count, 1 for none and for 0)
#define DEBUG_ACTION_FORM_COUNT 55
// Sets the wild form override to the number: the form a forced species' encounters take where it has that form
#define DEBUG_ACTION_SET_WILD_FORM 56

// The follower's shadow variant (FOLLOWING_SHADOW_*, paperwhite2/following_render.h, a candidate fix of its oval over
// its feet): puts its name in word arg1
#define DEBUG_ACTION_FOLLOWER_SHADOW_WORD 57
// Changes to the next variant, after the last the first, at once, and returns it
#define DEBUG_ACTION_FOLLOWER_SHADOW_NEXT 58

// The Entralink run's buffs (paperwhite2/entralink_buffs.h): sets buff arg1 to level arg2 (a blue's or purple's
// count, a type card's for the target's first type; a gold's rank, in a free slot or else the first; 0 takes it away)
#define DEBUG_ACTION_SET_BUFF 59
// The Entralink records (paperwhite2/entralink_records.h) cleared (60 was their readout's page, removed)
#define DEBUG_ACTION_RECORDS_RESET 61
// The Entree's ranks (paperwhite2/entralink_ranks.h): the White Tree's rank and highest in words 0 and 1, the Black
// Tree's in words 2 and 3; tree arg1's rank one higher (ENTRALINK_TREE_*, EntralinkRanks_DebugRaise); and both back to
// 0 (EntralinkRanks_DebugReset)
#define DEBUG_ACTION_ENTREE_RANK_WORDS 62
#define DEBUG_ACTION_ENTREE_RANK_RAISE 63
#define DEBUG_ACTION_ENTREE_RANKS_RESET 64
// The roaming legendaries (paperwhite2/roamers.h): every roamer released, as the script command's release does, how
// many in word 0; page arg1 of the roamers' list (4 a page: each one's species, route and state in three words), TRUE
// while there is one; the roamers' species in words 0 to 7 and Freeze movement's state in word 8; roamer arg1 to the
// player's route (FALSE off its routes, or caught); roamer arg1 healed; every knocked out roamer back now, how many;
// Freeze movement turned over; every roamer unreleased; and every clock run out, so that the next zone change moves
// each roamer that isn't on the player's route
#define DEBUG_ACTION_ROAMERS_RELEASE_ALL 65
#define DEBUG_ACTION_ROAMERS_PAGE 66
#define DEBUG_ACTION_ROAMERS_WORDS 67
#define DEBUG_ACTION_ROAMER_BRING 68
#define DEBUG_ACTION_ROAMER_HEAL 69
#define DEBUG_ACTION_ROAMERS_RESPAWN 70
#define DEBUG_ACTION_ROAMERS_FREEZE 71
#define DEBUG_ACTION_ROAMERS_RESET 72
#define DEBUG_ACTION_ROAMERS_EXPIRE 73

// The encounter chain (paperwhite2/encounter_chain.h): adds arg1 to its count, or with 0 ends it. Without a chain, it
// starts one of the forced species, else of the first party Pokémon's. DEBUG_ACTION_ENCOUNTER_WORDS puts its species
// (or none) in word 8 and its count in word 9
#define DEBUG_ACTION_CHAIN_ADD 74

// The player's field sprites changed to the other sex's at once, until a reset (DEBUG_OVERRIDE_PLAYER_SEX): the save's
// sex stays. Returns the sprites' sex (GENDER_MALE or GENDER_FEMALE)
#define DEBUG_ACTION_PLAYER_SWAP_SPRITE 75

// The kinds of number entry: their ranges and messages are sDebugNumberKinds (paperwhite2_debug_commands.c)
#define DEBUG_NUMBER_LEVEL 0
#define DEBUG_NUMBER_NATURE 1
#define DEBUG_NUMBER_SPECIES 2
#define DEBUG_NUMBER_ITEM 3
#define DEBUG_NUMBER_COUNT 4
#define DEBUG_NUMBER_FLAG 5
#define DEBUG_NUMBER_VAR 6
#define DEBUG_NUMBER_VALUE 7
#define DEBUG_NUMBER_MONEY 8
#define DEBUG_NUMBER_ZONE 9
#define DEBUG_NUMBER_WILD_SPECIES 10
#define DEBUG_NUMBER_WILD_LEVEL 11
#define DEBUG_NUMBER_FORM 12
#define DEBUG_NUMBER_WILD_FORM 13
// An Entralink buff, by its ID, and its level
#define DEBUG_NUMBER_BUFF 14
#define DEBUG_NUMBER_BUFF_LEVEL 15
#define DEBUG_NUMBER_KIND_COUNT 16

// DEBUG_ACTION_NUMBER_ADJUST's changes, which are the number entry's list entries: plus or minus the step, which
// clamps at the range's end and wraps from it, and the step times or over ten
#define DEBUG_NUMBER_STEP_PLUS 0
#define DEBUG_NUMBER_STEP_MINUS 1
#define DEBUG_NUMBER_STEP_UP 2
#define DEBUG_NUMBER_STEP_DOWN 3
#define DEBUG_NUMBER_DONE 4
#define DEBUG_NUMBER_CANCEL 5

// The stats of DEBUG_ACTION_PARTY_SET_EV and DEBUG_ACTION_PARTY_SET_IV, in the summary's order, and the six IVs at once
#define DEBUG_STAT_HP 0
#define DEBUG_STAT_ATTACK 1
#define DEBUG_STAT_DEFENSE 2
#define DEBUG_STAT_SP_ATTACK 3
#define DEBUG_STAT_SP_DEFENSE 4
#define DEBUG_STAT_SPEED 5
#define DEBUG_STAT_ALL 6

// DEBUG_ACTION_PARTY_MAKE_SHINY's results
#define DEBUG_SHINY_DONE 0
#define DEBUG_SHINY_ALREADY 1
#define DEBUG_SHINY_EGG 2
// Already shiny, of a group with alternate shiny palettes: moved on to its next one (paperwhite2/shiny_variants.h)
#define DEBUG_SHINY_VARIANT 3

// DEBUG_ACTION_GIVE_POKEMON's results
#define DEBUG_GIVE_PARTY 0
#define DEBUG_GIVE_BOX 1
#define DEBUG_GIVE_FULL 2

#endif // PAPERWHITE2_DEBUG_ACTIONS_H
