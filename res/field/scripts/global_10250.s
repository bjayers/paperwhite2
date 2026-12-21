#include "asm/field_script.inc"
#ifdef PAPERWHITE2
#include "constants/directions.h"
#include "text/script/global_10250.h"
#include "paperwhite2/interact_actions.h"
#endif

    ScriptEntry Script_1
#ifdef PAPERWHITE2
    ScriptEntry Script_2
    ScriptEntry Script_3
    ScriptEntry Script_4
    ScriptEntry Script_5
    ScriptEntry Script_6
    ScriptEntry Script_7
#endif
    ScriptEntriesEnd

Script_1:
    ActorsPauseAll
    FinishAllEvents
    ActorsUnpauseAll
    VMHalt

#ifdef PAPERWHITE2
// Paper White 2: the Pokémon interaction menu's standard behaviours (docs/paperwhite2/design/pokemon-interaction.md),
// which a script's interact block runs where it doesn't write its own. Each takes the species in 0x8010 and the actor
// (the NPC's number) in 0x8013, and sets 0x8012 to 1 when the Pokémon has left (it ran off, joined, or was battled),
// so that the interaction ends, else 0. Their texts name the species and the berry, so any Pokémon can use them

// 10251, Feed: the berry chosen, by how much the species likes it (BERRY_REACTION's tier): its favourite or a berry it
// loves, a heart and a dropped berry for the favourite; one it likes, happy; neutral, eaten with an ellipsis; one it
// dislikes, refused, sad; one it hates, refused, angry. The mood changes by the tier (interact.json)
Script_2:
    WorkSetConst 0x8012, 0
    Interact INTERACT_ACTION_GET_BERRY, 0, 0, 0x8001
    Interact INTERACT_ACTION_BERRY_REACTION, 0x8010, 0x8001, 0x8002
    Interact INTERACT_ACTION_FEED_MOOD, 0x8013, 0x8002, 0x800c
    Interact INTERACT_ACTION_SET_MARK, 0x8013, INTERACT_MARK_FED, 0x800c
    WordSetPokeSpecies 0, 0x8010
    WordSetItemName 1, 0x8001
    WorkCmpConst 0x8002, INTERACT_REACTION_NEUTRAL
    VMJumpIf CMP_GT, L_FeedRefuse
    ItemSub 0x8001, 1, 0x800c
    WorkCmpConst 0x8002, INTERACT_REACTION_NEUTRAL
    VMJumpIf CMP_EQ, L_FeedNeutral
    Interact INTERACT_ACTION_SET_MARK, 0x8013, INTERACT_MARK_FED_LIKED, 0x800c
    WorkCmpConst 0x8002, INTERACT_REACTION_LIKES
    VMJumpIf CMP_EQ, L_FeedLiked
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_HEART, 0x800c
    SystemMsg Global10250_Text_LovedBerry, 2
    LastKeyWait
    SystemMsgClose
    WorkCmpConst 0x8002, INTERACT_REACTION_FAVOURITE
    VMJumpIf CMP_NE, L_FeedEnd
    // Its favourite: a random berry dropped (global 10857, which takes 0x8010 for the item)
    WorkSetConst 0x8010, 0
    RTCallGlobal 10857
    WorkSetConst 0x8012, 0
    RTEndGlobal

L_FeedLiked:
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_HAPPY, 0x800c
    SystemMsg Global10250_Text_AteBerry, 2
    LastKeyWait
    SystemMsgClose
    RTEndGlobal

L_FeedNeutral:
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_ELLIPSIS, 0x800c
    SystemMsg Global10250_Text_AteBerry, 2
    LastKeyWait
    SystemMsgClose
    RTEndGlobal

L_FeedRefuse:
    WorkCmpConst 0x8002, INTERACT_REACTION_HATES
    VMJumpIf CMP_EQ, L_FeedOffended
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_SAD, 0x800c
    SystemMsg Global10250_Text_RefusedBerry, 2
    LastKeyWait
    SystemMsgClose
    RTEndGlobal

L_FeedOffended:
    Interact INTERACT_ACTION_SET_MARK, 0x8013, INTERACT_MARK_ANGERED, 0x800c
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_ANGRY, 0x800c
    SystemMsg Global10250_Text_AngryBerry, 2
    LastKeyWait
    SystemMsgClose

L_FeedEnd:
    RTEndGlobal

// 10252, Pet: welcome once it is friendly (a heart, the mood up), wary below, and it runs off when upset. At the most
// mood it asks to come along (global 10858, at four fifths of the lead's level, with the ability 0x8017 and the gender
// 0x8018 that the interaction set, which nothing here changes); otherwise, or when the player says no, the first pet
// after a liked berry gets a dropped berry (global 10857). The menu offers Pet once for each meeting (MENU_OPEN)
Script_3:
    WorkSetConst 0x8012, 0
    WordSetPokeSpecies 0, 0x8010
    Interact INTERACT_ACTION_GET_MOOD, 0x8013, 0, 0x8003
    WorkCmpConst 0x8003, INTERACT_MOOD_UPSET
    VMJumpIf CMP_LE, Script_5
    WorkCmpConst 0x8003, INTERACT_MOOD_FRIENDLY
    VMJumpIf CMP_LT, L_PetWary
    Interact INTERACT_ACTION_ADD_MOOD, 0x8013, 1, 0x800c
    Interact INTERACT_ACTION_GET_MARKS, 0x8013, 0, 0x8004
    Interact INTERACT_ACTION_SET_MARK, 0x8013, INTERACT_MARK_PETTED, 0x800c
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_HEART, 0x800c
    SystemMsg Global10250_Text_PetHappy, 2
    LastKeyWait
    SystemMsgClose
    Interact INTERACT_ACTION_GET_MOOD, 0x8013, 0, 0x8003
    WorkCmpConst 0x8003, INTERACT_MOOD_BEST
    VMJumpIf CMP_GE, L_PetJoin

L_PetGift:
    WorkAnd 0x8004, INTERACT_MARK_FED_LIKED | INTERACT_MARK_PETTED
    WorkCmpConst 0x8004, INTERACT_MARK_FED_LIKED
    VMJumpIf CMP_NE, L_PetEnd
    WorkSetConst 0x8010, 0
    RTCallGlobal 10857
    WorkSetConst 0x8012, 0
    RTEndGlobal

L_PetJoin:
    // (the actor kept in 0x8014: the joining takes 0x8013 for its ball)
    WorkSet 0x8014, 0x8013
    PokePartyGetParam 0x8011, 0, 158
    WorkDiv 0x8011, 5
    WorkMul 0x8011, 4
    WorkSetConst 0x8013, 0
    RTCallGlobal 10858
    WorkSet 0x8013, 0x8014
    // (declined, or no room: the berry it would have dropped)
    WorkCmpConst 0x8012, 1
    VMJumpIf CMP_NE, L_PetGift
    Interact INTERACT_ACTION_MENU_CLOSE, 0, 0, 0x800c
    Interact INTERACT_ACTION_SET_MARK, 0x8014, INTERACT_MARK_GONE, 0x800c
    ActorDelete 0x8014
    RTEndGlobal

L_PetWary:
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_ELLIPSIS, 0x800c
    SystemMsg Global10250_Text_PetWary, 2
    LastKeyWait
    SystemMsgClose

L_PetEnd:
    WorkSetConst 0x8012, 0
    RTEndGlobal

// 10253, Battle: the menu closed, a wild battle with its mood's catch bonus (global 10859), then it's gone until the
// area changes, whatever the result
Script_4:
    Interact INTERACT_ACTION_MENU_CLOSE, 0, 0, 0x800c
    Interact INTERACT_ACTION_SET_MARK, 0x8013, INTERACT_MARK_GONE, 0x800c
    WorkSet 0x8014, 0x8013
    RTCallGlobal 10859
    ActorDelete 0x8014
    WorkSetConst 0x8012, 1
    RTEndGlobal

// 10254, B: it runs off, the way the player faces (away from them), and is gone until the area changes
Script_5:
    Interact INTERACT_ACTION_MENU_CLOSE, 0, 0, 0x800c
    Interact INTERACT_ACTION_SET_MARK, 0x8013, INTERACT_MARK_GONE, 0x800c
    WordSetPokeSpecies 0, 0x8010
    PlayerGetDir 0x8003
    WorkCmpConst 0x8003, DIR_DOWN
    VMJumpIf CMP_EQ, L_RunDown
    WorkCmpConst 0x8003, DIR_LEFT
    VMJumpIf CMP_EQ, L_RunLeft
    WorkCmpConst 0x8003, DIR_RIGHT
    VMJumpIf CMP_EQ, L_RunRight
    ActorCmdExec 0x8013, Movement_RunUp
    VMJump L_RunGone

L_RunDown:
    ActorCmdExec 0x8013, Movement_RunDown
    VMJump L_RunGone

L_RunLeft:
    ActorCmdExec 0x8013, Movement_RunLeft
    VMJump L_RunGone

L_RunRight:
    ActorCmdExec 0x8013, Movement_RunRight

L_RunGone:
    ActorCmdWait
    SystemMsg Global10250_Text_RanOff, 2
    LastKeyWait
    SystemMsgClose
    ActorDelete 0x8013
    WorkSetConst 0x8012, 1
    RTEndGlobal

// 10255, Talk's usual: its cry, and its mood as a bubble (angry when upset, an ellipsis while shy, a note while
// content, a heart once fond)
Script_6:
    WorkSetConst 0x8012, 0
    PVPlay 0x8010, 0
    Interact INTERACT_ACTION_GET_MOOD, 0x8013, 0, 0x8003
    WorkCmpConst 0x8003, INTERACT_MOOD_UPSET
    VMJumpIf CMP_LE, L_TalkAngry
    WorkCmpConst 0x8003, INTERACT_MOOD_FRIENDLY
    VMJumpIf CMP_LT, L_TalkShy
    WorkCmpConst 0x8003, INTERACT_MOOD_FOND
    VMJumpIf CMP_LT, L_TalkContent
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_HEART, 0x800c
    RTEndGlobal

L_TalkContent:
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_NOTE, 0x800c
    RTEndGlobal

L_TalkShy:
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_ELLIPSIS, 0x800c
    RTEndGlobal

L_TalkAngry:
    Interact INTERACT_ACTION_EMOTE, 0x8013, INTERACT_EMOTE_ANGRY, 0x800c
    RTEndGlobal

// 10256, a Pokémon gift (the script language's pokemon_gift, design/script-blocks.md): species 0x8010 at level
// 0x8011, form 0x8014, shiny 0x8015 (0 never, 1 always, 2 by chance), holding item 0x8016, in ball 0x8013, ability
// 0x8017 (0 the first, 1 the second, 2 either, 3 the hidden one), gender 0x8018 (0 male, 1 female, 2 by the species'
// ratio). To the party with the fanfare and a nickname, or to the PC where the party is full; 0x8012 is 1 when given,
// 0 where neither had room
Script_7:
    PokePartyGetCount 0x800c, 0
    WorkCmpConst 0x800c, 6
    VMJumpIf CMP_EQ, L_GiftBox
    PokePartyAddEx 0x800c, 0x8010, 0x8014, 0x8011, 0x8017, 0x8018, 0x8015, 0x8016, 0x8013
    WordSetPlayerName 0
    WordSetPokeSpecies 1, 0x8010
    MEPlay SEQ_ME_POKEGET
    SystemMsg Global10250_Text_GiftReceived, 0
    MEWait
    MsgWaitAdvance
    SystemMsgClose
    WordSetPokeSpecies 0, 0x8010
    SystemMsg Global10250_Text_GiftNickname, 0
    YesNoWin 0x800c
    SystemMsgClose
    WorkCmpConst 0x800c, 0
    VMJumpIf CMP_NE, L_GiftDone
    PokePartyGetCount 0x800c, 0
    WorkSub 0x800c, 1
    CallPokeNameInput 0x8012, 0x800c, 1

L_GiftDone:
    WorkSetConst 0x8012, 1
    RTEndGlobal

L_GiftBox:
    BoxAddEx 0x800c, 0x8010, 0x8014, 0x8011, 0x8017, 0x8018, 0x8015, 0x8016, 0x8013
    WorkCmpConst 0x800c, 0
    VMJumpIf CMP_EQ, L_GiftNoRoom
    WordSetPlayerName 0
    WordSetPokeSpecies 1, 0x8010
    MEPlay SEQ_ME_POKEGET
    SystemMsg Global10250_Text_GiftReceived, 0
    MEWait
    MsgWaitAdvance
    SystemMsg Global10250_Text_GiftToBox, 0
    LastKeyWait
    SystemMsgClose
    WorkSetConst 0x8012, 1
    RTEndGlobal

L_GiftNoRoom:
    WordSetPokeSpecies 0, 0x8010
    SystemMsg Global10250_Text_GiftNoRoom, 0
    LastKeyWait
    SystemMsgClose
    WorkSetConst 0x8012, 0
    RTEndGlobal

    .balign 4, 0
Movement_RunUp:
    Move 75, 1
    Move 16, 2
    MoveEnd

Movement_RunDown:
    Move 75, 1
    Move 17, 2
    MoveEnd

Movement_RunLeft:
    Move 75, 1
    Move 18, 2
    MoveEnd

Movement_RunRight:
    Move 75, 1
    Move 19, 2
    MoveEnd
#endif
    .balign 4, 0
