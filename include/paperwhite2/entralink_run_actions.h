#ifndef PAPERWHITE2_ENTRALINK_RUN_ACTIONS_H
#define PAPERWHITE2_ENTRALINK_RUN_ACTIONS_H

// Paper White 2: the actions of the Entralink roguelike's script command, EntralinkRun action, arg1, arg2, result
// (include/paperwhite2/entralink_run.h), and what they return. Only #defines, since the scripts include it
// (res/field/scripts/global_10490.s). docs/paperwhite2/design/entralink-roguelike-prototype.md has the run

// arg1 the exit (MapChangeEntreeForest's, a DIR_*): returns ENTRALINK_RUN_EXIT_OPEN outside a run,
// ENTRALINK_RUN_EXIT_BACK for the exit the player came in by (which asks whether to go back to the hub), and for the
// others ENTRALINK_RUN_EXIT_OPEN once the room is done and a room is behind the exit's door, else
// ENTRALINK_RUN_EXIT_BLOCKED
#define ENTRALINK_RUN_ACTION_CAN_LEAVE 0
// Returns the species of the talked-to battle NPC's enemy, for its cry, or 0
#define ENTRALINK_RUN_ACTION_GET_SPECIES 1
// Starts the talked-to battle NPC's battle (its format, enemies and the room's weather); the script waits for it
#define ENTRALINK_RUN_ACTION_BATTLE 2
// After the battle: on a win or a capture, records it in the save's progress and opens the room's exits, and returns
// ENTRALINK_RUN_RESULT_CLEARED, or ENTRALINK_RUN_RESULT_RUN_WON after the final room, which ends the run. Any other
// end ends the run, puts the real party and bag back and returns ENTRALINK_RUN_RESULT_FORFEIT if the player ran (the
// battle's Yes/No forfeit), or ENTRALINK_RUN_RESULT_LOST (a loss, or any other end)
#define ENTRALINK_RUN_ACTION_BATTLE_RESULT 3
// Ends the run and warps to the hub's entrance; the script waits for the warp
#define ENTRALINK_RUN_ACTION_WARP_HUB 4
// Takes the talked-to NPC as the one the next actions are about, and returns its type (ENTRALINK_NPC_*,
// paperwhite2/entralink_run.h, ENTRALINK_RUN_NPC_* here), ENTRALINK_RUN_NPC_GROUND for the room's ball on the ground,
// or ENTRALINK_RUN_NPC_DONE for a choice NPC whose choice was made (but a shop that was the choice, which opens again)
#define ENTRALINK_RUN_ACTION_TALK 5
// arg1 0 for its before message, 1 for its after one: returns the message's number in the text bank
// SCRIPT_TEXT_ENTRALINK_DIALOGUE, or ENTRALINK_RUN_NO_MESSAGE
#define ENTRALINK_RUN_ACTION_DIALOGUE 6
// After a won battle's after message: the room's battle NPCs go away, and the room is done: its exits open and the
// markers in front of them show
#define ENTRALINK_RUN_ACTION_CLEAR_ROOM 7
// An item NPC, an item room's ball or the ball on the ground: returns its item
#define ENTRALINK_RUN_ACTION_GET_ITEM 8
// An item NPC, an item room's ball or the ball on the ground: puts its item in the run's bag and takes the NPC away;
// returns 0 if the bag had no room, which leaves it
#define ENTRALINK_RUN_ACTION_GIVE_ITEM 9
// Returns the actor of the NPC talked to, for its messages
#define ENTRALINK_RUN_ACTION_GET_ACTOR 10
// An item NPC: returns how many of its item it gives
#define ENTRALINK_RUN_ACTION_GET_ITEM_COUNT 11
// arg1 0 for its before message, 1 for its after one: shows the talked-to NPC's message in its window (its style:
// talk, bubble, yell or event), with the player's name in word 0 as the script set it, and the script waits for it to
// print; returns the message as ENTRALINK_RUN_ACTION_DIALOGUE does. MsgWinCloseAll closes any of the windows
#define ENTRALINK_RUN_ACTION_SHOW_DIALOGUE 12
// A rest or buff NPC after it has been talked to: it counts as used, and a room with no battle is done once every NPC
// that came up in it is used
#define ENTRALINK_RUN_ACTION_NPC_USED 13
// A heal NPC: heals every Pokémon of the party that hasn't fainted (HP, status and PP)
#define ENTRALINK_RUN_ACTION_HEAL 14
// A revive NPC: returns whether a Pokémon of the party has fainted
#define ENTRALINK_RUN_ACTION_CAN_REVIVE 15
// A revive NPC, arg1 a party slot: revives the Pokémon there to full HP, its status cleared, and returns 1, or 0 if it
// hasn't fainted (or is an egg)
#define ENTRALINK_RUN_ACTION_REVIVE 16
// A gift NPC, arg1 0 to 2: returns the item of its choice of 3 (drawn as the room was entered), or 0
#define ENTRALINK_RUN_ACTION_GET_GIFT_ITEM 17
// A gift NPC, arg1 0 to 2: puts that item in the run's bag, and returns 0 if the bag had no room
#define ENTRALINK_RUN_ACTION_GIVE_GIFT 18
// A choice NPC used (healed, revived, gave, taken, a shop talked to): the room's choice is made, its other choice NPCs
// go and it is done
#define ENTRALINK_RUN_ACTION_MAKE_CHOICE 19
// The room's hidden item (script 10499, found with A): returns it
#define ENTRALINK_RUN_ACTION_GET_HIDDEN_ITEM 20
// Puts the hidden item in the run's bag, which takes it from the room; returns 0 if the bag had no room, which leaves
// it
#define ENTRALINK_RUN_ACTION_TAKE_HIDDEN_ITEM 21
// Step 7: arg1 0: returns the Dream Dust the last battle won gave (0 for none), 1: the run's Dream Dust; 2: what
// skipping a buff offer gives (buffs.json's skip_dust), 3: the price of the card picked, 4: a swap's price (run.json's
// swap_dust, phase 7)
#define ENTRALINK_RUN_ACTION_GET_DUST 22

// The buffs (paperwhite2/entralink_buffs.h, phase 2). After a battle won (or a capture) in a room other than the
// final one: draws its offer of cards (buffs.json's offers) by the room (a boss's, a challenge room's, else an enemy
// room's odds), and returns how many it drew
#define ENTRALINK_RUN_ACTION_OFFER 23
// Adds the cards of list arg1 (ENTRALINK_RUN_CARDS_*) to the open list menu, each valued by its place in the list
// (a gold by its slot in ENTRALINK_RUN_CARDS_GOLDS), with its description in the system window as the cursor is on
// it; returns how many it added
#define ENTRALINK_RUN_ACTION_ADD_CARDS 24
// Picks card arg2 of list arg1, which ENTRALINK_RUN_ACTION_TAKE_CARD takes, and puts its title (at the rank it would
// have) in word 1 and, from a shop, its price in word 2. Returns what taking it does, ENTRALINK_RUN_PICK_*
#define ENTRALINK_RUN_ACTION_PICK_CARD 25
// Takes the card picked, in place of the gold in slot arg1 for ENTRALINK_RUN_PICK_REPLACE (the replaced gold's title
// in word 2): an item into the run's bag, a shop's buff for its price; the card leaves its list (an offer, the buff
// room's, a shop's goods). Puts its title at the rank now held in word 1, and returns 0 if the bag had no room or the
// Dream Dust wasn't enough, else 1
#define ENTRALINK_RUN_ACTION_TAKE_CARD 26
// Skips the offer for buffs.json's skip_dust in Dream Dust; returns the run's Dream Dust
#define ENTRALINK_RUN_ACTION_SKIP_OFFER 27
// Returns how many cards list arg1 has left (ENTRALINK_RUN_CARDS_HELD: how many buffs are held)
#define ENTRALINK_RUN_ACTION_COUNT_CARDS 28
// Forecast's weather (phase 4): arg1 0 returns 1 if a card that chooses the weather is held with none chosen yet;
// arg1 a BTL_WEATHER_* (1 sun, 2 rain, 3 hail, 4 sandstorm) chooses it
#define ENTRALINK_RUN_ACTION_FORECAST 29

// Phase 7: the Reserve Box (paperwhite2/entralink_reserve.h), in the hub (entralink.s) and at a rest stop's swap NPC.
// arg1 0: returns how many Pokémon the Reserve Box holds that are in the boxes (a slot whose Pokémon isn't, released or
// moved into the party, is freed); 1: how many it can hold (run.json's reserve_slots); 2: how many more it can take.
// Puts the number in word arg2
#define ENTRALINK_RUN_ACTION_RESERVE_COUNT 30
// Adds the Reserve Box's Pokémon to the open list menu, each valued by its slot: its name and level, with its species
// and box as the cursor is on it. arg1 1 leaves out those that can't join the run (one that joined it already, an egg).
// Returns how many it added
#define ENTRALINK_RUN_ACTION_RESERVE_ADD_OPTIONS 31
// Opens the PC Box to pick a Pokémon to reserve, which the script waits for, and puts its Box position
// (box * 30 + position) in the result, or ENTRALINK_RESERVE_NONE when none was picked
#define ENTRALINK_RUN_ACTION_RESERVE_PICK_BOX 32
// arg1 a Box position: reserves its Pokémon, with its name in word 0, and returns ENTRALINK_RESERVE_*
#define ENTRALINK_RUN_ACTION_RESERVE_ADD 33
// arg1 a slot: puts its Pokémon's name in word arg2 and returns 1, or 0 if the slot holds none in the boxes
#define ENTRALINK_RUN_ACTION_RESERVE_NAME 34
// arg1 a slot: frees it (the box Pokémon is untouched)
#define ENTRALINK_RUN_ACTION_RESERVE_REMOVE 35
// A swap NPC: returns whether it can swap now, ENTRALINK_SWAP_*
#define ENTRALINK_RUN_ACTION_SWAP_CHECK 36
// arg1 a party slot: returns 1 if its copy can leave the run in a swap (there, not an egg, not fainted), else 0
#define ENTRALINK_RUN_ACTION_SWAP_CAN_LEAVE 37
// arg1 a Reserve Box slot, arg2 a party slot: takes the swap's Dream Dust and puts a level 100 copy of the slot's
// Pokémon in the party slot, whose copy leaves the run; returns 1, or 0 if the swap can't be made
#define ENTRALINK_RUN_ACTION_SWAP 38

// The hub shop and Dream Shards (paperwhite2/entralink_hub_shop.h, entralink-buffs.md section 19). arg1 0: ends the
// run if one is on, which gives its Dream Shards, and returns what the run's end gave (0 when no run ended); 1: the
// Dream Shards saved; 2: the picks bought in all; 3: the picks the shop sells in all (run.json's total_cap); 4: the
// Dream Shards spent, which a reset gives back. Puts the number in word arg2
#define ENTRALINK_RUN_ACTION_SHARDS 39
// Adds the shop's cards to the open list menu, the blues then the purples (not the type cards), each valued by its
// card: its title, the picks bought and the next one's price, with its description as the cursor is on it. Returns
// how many it added
#define ENTRALINK_RUN_ACTION_SHOP_ADD_CARDS 40
// arg1 a card: puts its title in word 1 and the next pick's price in word 2, and returns whether it can be bought,
// ENTRALINK_SHOP_*
#define ENTRALINK_RUN_ACTION_SHOP_PICK 41
// arg1 a card: buys its next pick for its price; returns 1, or 0 if it can't be bought
#define ENTRALINK_RUN_ACTION_SHOP_BUY 42
// Gives back every Dream Shard spent and clears the picks bought
#define ENTRALINK_RUN_ACTION_SHOP_RESET 43

// The Entree's ranks' rewards (paperwhite2/entralink_ranks.h). arg1 0: takes away the hub's NPCs whose reward isn't
// unlocked (the hub's init script); 1: whether reward arg2 (ENTRALINK_REWARD_*) is unlocked
#define ENTRALINK_RUN_ACTION_RANKS 44
// The hub's fog: arg1 0 returns it (ENTRALINK_HUB_FOG_*); 1 sets it to arg2, which FieldSetWeather 0xffff then shows
#define ENTRALINK_RUN_ACTION_HUB_FOG 45
// The form NPC: arg1 0 returns what changing party slot arg2's form would do (ENTRALINK_FORM_*); 1 changes it
#define ENTRALINK_RUN_ACTION_FORM 46
// Starting a run with the skip_round reward (global_10490.s's Script_12). arg1 0: starts the run, skipping round 1 if
// arg2 is 1, and returns the head start's picks (0 without the skip); 1: draws the next pick's offer, round 1's, and
// returns its cards (0 once the picks are done); 2: gives the head start's Dream Dust and returns it; 3: warps into
// the forest
#define ENTRALINK_RUN_ACTION_SKIP_ROUND 47
// The difficulty tiers (the hub's tier NPC, entralink.s's Script_17). arg1 0: sets words 0-3 to the tiers' names (a
// locked one's marked locked) and word 4 to the chosen tier's, and returns the chosen tier; 1: chooses tier arg2 if it
// is open and returns 1, else returns 0 with word 4 the tier before it; 2: whether the chosen tier has modifier arg2
// (ENTRALINK_MODIFIER_*)
#define ENTRALINK_RUN_ACTION_TIER 48
// Warps into the Entralink from an NPC's script, outside a run, as the C-Gear's Entralink button and the debug menu's
// warp do (func_ov033_021773e4, then EventEntralinkWarpIn_Create): the hub's exit and its NPC bring the player back
// to where they stood, the field is the Entralink's (GameData_SetForceSeasonSync) and the C-Gear's link is shut. The
// warp's own checks refuse it, with their message, where the zone's entralink_warp flag is clear (Pokémon Centers,
// most indoor zones and the Entralink itself), surfing or diving, with a partner, or on a trigger's or inside an NPC's
// tile. Returns 1 and the script waits; it is the script's last command but its unlock and end, which run before the
// warp starts. Returns 0, with no warp, in the Union Room's zones (overlay 34's field, without overlay 33's warp)
#define ENTRALINK_RUN_ACTION_WARP_IN 49
// The tiers' modifiers (run.json's tiers' modifiers, a bit each in the header's ENTRALINK_RUN_TIER_MODIFIERS):
// every door shows the unknown marker; every run battle starts in a weather of run.json's climate_weathers; the
// run's battles use the inverse type chart
#define ENTRALINK_MODIFIER_HEAVY_FOG 0
#define ENTRALINK_MODIFIER_CHAOTIC_CLIMATE 1
#define ENTRALINK_MODIFIER_INVERSE_TYPES 2

// The hub's fogs (ENTRALINK_RUN_ACTION_HUB_FOG), the forest's rounds' tints: none, pink, purple, black
#define ENTRALINK_HUB_FOG_NONE 0
#define ENTRALINK_HUB_FOG_PINK 1
#define ENTRALINK_HUB_FOG_PURPLE 2
#define ENTRALINK_HUB_FOG_BLACK 3
#define ENTRALINK_HUB_FOG_COUNT 4

// What ENTRALINK_RUN_ACTION_FORM returns: the Pokémon would take its special form (records.json's special_forms), go
// back to form 0, has no special form, or is an egg
#define ENTRALINK_FORM_TO_SPECIAL 0
#define ENTRALINK_FORM_TO_USUAL 1
#define ENTRALINK_FORM_NONE 2
#define ENTRALINK_FORM_EGG 3

// The script that asks whether to skip round 1 as a run starts (global_10490.s's Script_12)
#define SCRID_ENTRALINK_RUN_START 10501

// What ENTRALINK_RUN_ACTION_SHOP_PICK returns: it can be bought; too few Dream Shards; the shop's picks are all
// bought; the card is at its highest level (its picks reach its cap)
#define ENTRALINK_SHOP_OK 0
#define ENTRALINK_SHOP_NO_SHARDS 1
#define ENTRALINK_SHOP_SOLD_OUT 2
#define ENTRALINK_SHOP_CARD_MAX 3

// What ENTRALINK_RUN_ACTION_RESERVE_ADD returns: reserved; already in the Reserve Box; the box full; no Pokémon there
// (or an egg)
#define ENTRALINK_RESERVE_ADDED 0
#define ENTRALINK_RESERVE_ALREADY 1
#define ENTRALINK_RESERVE_FULL 2
#define ENTRALINK_RESERVE_NOT_ADDED 3
// No Pokémon picked from the PC Box
#define ENTRALINK_RESERVE_NONE 0xffff
// What ENTRALINK_RUN_ACTION_SWAP_CHECK returns: a swap can be made; no Pokémon of the Reserve Box can join (none
// reserved, none in the boxes, all joined already); not enough Dream Dust; no copy can leave (all fainted)
#define ENTRALINK_SWAP_OK 0
#define ENTRALINK_SWAP_NONE 1
#define ENTRALINK_SWAP_NO_DUST 2
#define ENTRALINK_SWAP_ALL_FAINTED 3

// The lists of cards: the offer after a battle, the buff room's, the gift NPC's (items and buffs), the shop's buffs,
// the buffs held (the viewer), and the golds held (the choice of the one a new gold replaces)
#define ENTRALINK_RUN_CARDS_OFFER 0
#define ENTRALINK_RUN_CARDS_BUFF_ROOM 1
#define ENTRALINK_RUN_CARDS_GIFT 2
#define ENTRALINK_RUN_CARDS_SHOP 3
#define ENTRALINK_RUN_CARDS_HELD 4
#define ENTRALINK_RUN_CARDS_GOLDS 5
// A list's own last option (Skip, Cancel, Close), which no card's value is
#define ENTRALINK_RUN_CARD_OTHER 100
// No gold slot to replace
#define ENTRALINK_RUN_SLOT_NONE 255

// What taking a picked card does (ENTRALINK_TAKE_*, paperwhite2/entralink_buffs.h): a stack more, a gold ranked up, a
// new gold in a free slot, a new gold that replaces one (every slot full), an item; or a shop's card the Dream Dust
// isn't enough for, or no card
#define ENTRALINK_RUN_PICK_STACK 0
#define ENTRALINK_RUN_PICK_RANK_UP 1
#define ENTRALINK_RUN_PICK_NEW_GOLD 2
#define ENTRALINK_RUN_PICK_REPLACE 3
#define ENTRALINK_RUN_PICK_ITEM 4
#define ENTRALINK_RUN_PICK_NO_DUST 5
#define ENTRALINK_RUN_PICK_NONE 6

// The script that SELECT runs in a run, the buffs held (global_10490.s's Script_11)
#define SCRID_ENTRALINK_RUN_BUFFS 10500

#define ENTRALINK_RUN_RESULT_LOST 0
#define ENTRALINK_RUN_RESULT_CLEARED 1
#define ENTRALINK_RUN_RESULT_RUN_WON 2
#define ENTRALINK_RUN_RESULT_FORFEIT 3

// ENTRALINK_NPC_* of paperwhite2/entralink_run.h, for the scripts
#define ENTRALINK_RUN_NPC_BATTLE 0
#define ENTRALINK_RUN_NPC_ITEM 1
#define ENTRALINK_RUN_NPC_REST 2
#define ENTRALINK_RUN_NPC_BUFF 3
#define ENTRALINK_RUN_NPC_HEAL 4
#define ENTRALINK_RUN_NPC_REVIVE 5
#define ENTRALINK_RUN_NPC_GIFT 6
#define ENTRALINK_RUN_NPC_SHOP 7
#define ENTRALINK_RUN_NPC_ITEM_CHOICE 8
#define ENTRALINK_RUN_NPC_BUFF_CHOICE 9
#define ENTRALINK_RUN_NPC_SWAP 10
#define ENTRALINK_RUN_NPC_AMBIENT 11
// The room's ball on the ground (run.json's ground_item_chance), and a choice NPC whose choice was made: no NPC type's
#define ENTRALINK_RUN_NPC_GROUND 100
#define ENTRALINK_RUN_NPC_DONE 101

#define ENTRALINK_RUN_EXIT_BLOCKED 0
#define ENTRALINK_RUN_EXIT_OPEN 1
#define ENTRALINK_RUN_EXIT_BACK 2

// A room's exits, MapChangeEntreeForest's (the DIR_* of each): the north, east and west ones are forward doors, the
// bottom one is the exit every room is entered by, which leads back to the hub
#define ENTRALINK_RUN_NORTH_EXIT 0
#define ENTRALINK_RUN_BACK_EXIT 1
#define ENTRALINK_RUN_WEST_EXIT 2
#define ENTRALINK_RUN_EAST_EXIT 3

#define ENTRALINK_RUN_NO_MESSAGE 0xffff

// The shop ID of a run's shop for CallFriendlyShopBuy (src/ov036/scrcmd_shop.c): the Poké Mart's screen with the room's
// goods (EntralinkRunState's shopItems), sold for Dream Dust into the run's bag
#define ENTRALINK_RUN_SHOP_ID 0xfc
// The hub's item shop (the shard_shop reward, paperwhite2/entralink_ranks.h): the same screen with records.json's
// shard_shop goods, sold for Dream Shards into the real bag
#define ENTRALINK_SHARD_SHOP_ID 0xfb

#endif // PAPERWHITE2_ENTRALINK_RUN_ACTIONS_H
