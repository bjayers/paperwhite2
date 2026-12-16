#ifndef PAPERWHITE2_INTERACT_ACTIONS_H
#define PAPERWHITE2_INTERACT_ACTIONS_H

// Paper White 2: the actions of the Pokémon interaction menu's script command, Interact action, arg1, arg2, result
// (0x2fa, src/paperwhite2/ov012/paperwhite2_interact_commands.c; docs/paperwhite2/design/pokemon-interaction.md),
// and the values they take and give. Only defines, so that scripts include it. Signed values (moods, scores) are
// given and taken as INTERACT_VALUE_ZERO plus the value

// The menu around the player and actor arg1 (its ID on the map), the choices of INTERACT_MASK_* in arg2 offered and
// the others greyed; Feed is greyed too while the bag has no berries. Returns TRUE
#define INTERACT_ACTION_MENU_OPEN 0
// Waits for a choice (INTERACT_CHOICE_*). A on Feed opens the berry list first: A there feeds the berry shown, whose
// item GET_BERRY then gives, and B goes back to the plus. B on the plus is INTERACT_CHOICE_RUN. The menu stays up
#define INTERACT_ACTION_MENU_CHOOSE 1
#define INTERACT_ACTION_MENU_CLOSE 2
// The berry fed by the last Feed
#define INTERACT_ACTION_GET_BERRY 3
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
// Bubble arg2 (INTERACT_EMOTE_*) over actor arg1, waited for. Returns FALSE when it can't show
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
// The menu's buttons taken down and put back, around another menu or window where they would overlap it (a yes/no,
// a list); the menu stays open
#define INTERACT_ACTION_MENU_HIDE 17
#define INTERACT_ACTION_MENU_SHOW 18

// The choices of MENU_OPEN's mask
#define INTERACT_MASK_BATTLE 0x1
#define INTERACT_MASK_FEED 0x2
#define INTERACT_MASK_PET 0x4
#define INTERACT_MASK_TALK 0x8
#define INTERACT_MASK_ALL 0xf

// MENU_CHOOSE's results: the plus's up, left, right and down, and B
#define INTERACT_CHOICE_BATTLE 0
#define INTERACT_CHOICE_FEED 1
#define INTERACT_CHOICE_PET 2
#define INTERACT_CHOICE_TALK 3
#define INTERACT_CHOICE_RUN 4

// BERRY_REACTION's tiers, best first
#define INTERACT_REACTION_FAVOURITE 0
#define INTERACT_REACTION_LOVES 1
#define INTERACT_REACTION_LIKES 2
#define INTERACT_REACTION_NEUTRAL 3
#define INTERACT_REACTION_DISLIKES 4
#define INTERACT_REACTION_HATES 5

// The marks; GONE keeps the actor from appearing again until the area changes (it is caught, beaten or has fled),
// and the last two are the script's own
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
