#ifndef PAPERWHITE2_INTERACT_ACTIONS_H
#define PAPERWHITE2_INTERACT_ACTIONS_H

// Paper White 2: the actions of the Pokémon interaction menu's script command, Interact action, arg1, arg2, result
// (0x2fa, src/paperwhite2/ov012/paperwhite2_interact_commands.c; docs/paperwhite2/design/pokemon-interaction.md),
// and the values they take and give. Only defines, so that scripts include it. Signed results (moods, scores) come
// back as INTERACT_VALUE_ZERO plus the value; ADD_MOOD's change in arg2 is a plain signed number (65535 for -1)

// The menu by the player and actor arg1 (its ID on the map): Feed, Battle and Interact in a row over them, out of the
// way of the script's messages at the bottom, or under them when the script's last message went at the top; or with
// INTERACT_MENU_LIKE_TALK in arg2 where an AUTO balloon over the actor would go (the top when it stands north of the
// player), or as INTERACT_MENU_BELOW or INTERACT_MENU_ABOVE force. The menu shows while MENU_CHOOSE waits and hides
// once a choice is made, until the next MENU_CHOOSE (or MENU_SHOW), so that the script's reactions show without it;
// INTERACT_MENU_STAY keeps it up after a choice. arg2's INTERACT_MASK_* are the choices offered; the others aren't
// shown, nor Feed while the bag has no berries, nor Interact while the list has no entries (LIST_ADD). Each choice is
// made once for the actor (its memory, until the area changes): Feed once a berry was chosen (INTERACT_MARK_FED, set as
// it is chosen, eaten or refused), unless arg2 has INTERACT_MENU_REPEAT_FEED; an Interact entry once chosen, unless it
// was added with INTERACT_ENTRY_REPEAT; Interact once all its entries are. A used choice stays, greyed, and its key or
// A on it is refused with a shake and the beep, as a move that can't be made. Returns TRUE
#define INTERACT_ACTION_MENU_OPEN 0
// Waits for a choice (INTERACT_CHOICE_*). Left, Up (Down under the pair) and Right pick Feed, Battle and Interact, A
// chooses: Battle is the result at once; Feed and Interact open their lists, where A gives the berry fed (GET_BERRY)
// or the entry's value (GET_ENTRY), and B goes back. B is INTERACT_CHOICE_RUN. With one choice offered it is made at
// once (its list open, or Battle), and B in that list is Run. The menu stays up
#define INTERACT_ACTION_MENU_CHOOSE 1
#define INTERACT_ACTION_MENU_CLOSE 2
// The berry fed by the last Feed
#define INTERACT_ACTION_GET_BERRY 3
// The value of the Interact list's entry chosen last; the list emptied; an entry added, message arg1 of the script's
// own text (its words as the script set them) giving value arg2 (1 to 15; 12 entries at most), with
// INTERACT_ENTRY_REPEAT in arg2 for one that can be chosen again (MENU_OPEN). The list stays until the menu closes
#define INTERACT_ACTION_GET_ENTRY 19
#define INTERACT_ACTION_LIST_CLEAR 20
#define INTERACT_ACTION_LIST_ADD 21
// The tier (INTERACT_REACTION_*) of berry arg2 for species arg1, by the berry's flavour strengths and the species'
// liked and disliked flavours; GET_SCORE then gives its score
#define INTERACT_ACTION_BERRY_REACTION 4
#define INTERACT_ACTION_GET_SCORE 5
// Actor arg1's mood, which it keeps until the area changes; changed by arg2 (signed), or by a tier's change
// (interact.json) for FEED_MOOD with a tier in arg2. Each returns the mood after
#define INTERACT_ACTION_GET_MOOD 6
#define INTERACT_ACTION_ADD_MOOD 7
#define INTERACT_ACTION_FEED_MOOD 8
// Actor arg1's marks (INTERACT_MARK_*), kept until the area changes; one set or cleared (arg2)
#define INTERACT_ACTION_GET_MARKS 9
#define INTERACT_ACTION_SET_MARK 10
#define INTERACT_ACTION_CLEAR_MARK 11
// Bubble arg2 (INTERACT_EMOTE_*) over actor arg1 (or a friendly wanderer met, paperwhite2/wanderers.h), waited for.
// Returns FALSE when it can't show
#define INTERACT_ACTION_EMOTE 12
// The ID of the actor in front of the player, or 0xffff (the debug menu's test)
#define INTERACT_ACTION_ACTOR_IN_FRONT 13
// The catch bonus of the next battle the script starts: arg1 percent of the catch rate (150 is 1.5 times; 0 or 100
// for none), or by actor arg1's mood (res/paperwhite2/interact/interact.json's catch_bonus), which returns the
// percent (0 below its first step). It lasts until the field opens again, so set it just before the battle
#define INTERACT_ACTION_SET_CATCH_BONUS 14
#define INTERACT_ACTION_CATCH_BONUS_FROM_MOOD 15
// The species the open menu is for (arg1), which the C-Gear's berry page shows the learned likes of
#define INTERACT_ACTION_MENU_SPECIES 16
// The menu's buttons taken down and put back by the script (it hides by itself after a choice, MENU_OPEN); the menu
// stays open
#define INTERACT_ACTION_MENU_HIDE 17
#define INTERACT_ACTION_MENU_SHOW 18
// A friendly wanderer's meeting ends as arg1 (INTERACT_WANDERER_*) says (paperwhite2/wanderers.h): it stays, it runs
// off (sinks away now), it joined (gone now), or its battle once the script ends, with the catch bonus the script set
// or enraged (its stats raised at the battle's start, paperwhite2/enraged_battle.h). Without the action it stays.
// Returns TRUE
#define INTERACT_ACTION_WANDERER_END 22
// Actor arg1 (any NPC of the map, or a friendly wanderer met) goes into ball arg2 (an item ID; 0 or one with no art of
// its own is the Poké Ball) as a recalled follower does: its white silhouette shrinks into the ball, with the ball's
// sound, waited for (an effect that plays first, the follower's, is waited for too). The NPC is hidden then, and the
// script deletes it (ActorDelete); a wanderer is gone at once. Returns FALSE where the effect couldn't play (the NPC is
// then left as it was)
#define INTERACT_ACTION_RECALL 23
// The Pokémon of the gift routine's work (0x8010-0x8018: species, level, ball, form, shininess, held item, ability and
// gender, as global 10256 takes them) joins as a caught one (paperwhite2/join.h): the field fades out to the Pokédex's
// entry page for a species caught the first time (the cry alone otherwise), the nickname question, and the party, or a
// box with its message where the party is full. Its PID is arg1 (the low half) and arg2 (the high half), a met
// wanderer's own (0x8029 and 0x802a of its meeting, paperwhite2/wanderers.h), or a new one where both are 0, rolled as
// a wild Pokémon's (shiny by chance with the Shiny Charm and the Pass Power, and the debug menu's Always shiny) where
// the shininess is 2. Waited for; returns INTERACT_JOIN_PARTY or INTERACT_JOIN_BOX, or INTERACT_JOIN_NONE at once where
// the party and the boxes are full
#define INTERACT_ACTION_JOIN 24

// The choices of MENU_OPEN's mask, and where the menu goes when the script decides
#define INTERACT_MASK_BATTLE 0x1
#define INTERACT_MASK_FEED 0x2
#define INTERACT_MASK_INTERACT 0x4
#define INTERACT_MASK_ALL 0x7
#define INTERACT_MENU_BELOW 0x100
#define INTERACT_MENU_ABOVE 0x200
#define INTERACT_MENU_LIKE_TALK 0x400
#define INTERACT_MENU_STAY 0x800
// Feed offered again after a berry (MENU_OPEN)
#define INTERACT_MENU_REPEAT_FEED 0x1000

// WANDERER_END's endings
#define INTERACT_WANDERER_STAYS 0
#define INTERACT_WANDERER_RUNS_OFF 1
#define INTERACT_WANDERER_JOINED 2
#define INTERACT_WANDERER_BATTLE 3
#define INTERACT_WANDERER_ATTACKS 4

// JOIN's results: where the Pokémon went (paperwhite2/join.h's JOIN_*)
#define INTERACT_JOIN_NONE 0
#define INTERACT_JOIN_PARTY 1
#define INTERACT_JOIN_BOX 2

// LIST_ADD's value's flag for an entry that can be chosen again
#define INTERACT_ENTRY_REPEAT 0x100

// MENU_CHOOSE's results, and B
#define INTERACT_CHOICE_BATTLE 0
#define INTERACT_CHOICE_FEED 1
#define INTERACT_CHOICE_INTERACT 2
#define INTERACT_CHOICE_RUN 4

// BERRY_REACTION's tiers, best first
#define INTERACT_REACTION_FAVOURITE 0
#define INTERACT_REACTION_LOVES 1
#define INTERACT_REACTION_LIKES 2
#define INTERACT_REACTION_NEUTRAL 3
#define INTERACT_REACTION_DISLIKES 4
#define INTERACT_REACTION_HATES 5

// The marks; FED is set as a berry is chosen in Feed's list (which uses Feed up, MENU_OPEN), GONE keeps the actor
// from appearing again until the area changes (it is caught, beaten or has fled), and the last two are the script's
// own
#define INTERACT_MARK_FED 0x1
#define INTERACT_MARK_FED_LIKED 0x2
#define INTERACT_MARK_PETTED 0x4
#define INTERACT_MARK_TALKED 0x8
#define INTERACT_MARK_ANGERED 0x10
#define INTERACT_MARK_GONE 0x20
#define INTERACT_MARK_SCRIPT_1 0x40
#define INTERACT_MARK_SCRIPT_2 0x80

// The bubbles, the follower's (res/paperwhite2/following/interactions.json's order)
#define INTERACT_EMOTE_HEART 1
#define INTERACT_EMOTE_HAPPY 2
#define INTERACT_EMOTE_SAD 3
#define INTERACT_EMOTE_ANGRY 4
#define INTERACT_EMOTE_NOTE 5
#define INTERACT_EMOTE_POISON 6
#define INTERACT_EMOTE_ELLIPSIS 7

// A signed value's zero: a mood or score of -3 is INTERACT_VALUE_ZERO - 3
#define INTERACT_VALUE_ZERO 100
// Moods the scripts compare with, as values (the editor's script language keeps a constant, not a sum): -3 (upset
// enough to flee), 2 (friendly), 5, 6 and 8 (the most)
#define INTERACT_MOOD_UPSET 97
#define INTERACT_MOOD_FRIENDLY 102
#define INTERACT_MOOD_HAPPY 105
#define INTERACT_MOOD_FOND 106
#define INTERACT_MOOD_BEST 108

#endif // PAPERWHITE2_INTERACT_ACTIONS_H
