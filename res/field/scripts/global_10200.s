#include "asm/field_script.inc"
#include "text/script/global_10200.h"
#ifdef PAPERWHITE2_DEBUG_MENU
#include "paperwhite2/debug_actions.h"
#include "paperwhite2/entralink_run_actions.h"
#include "paperwhite2/interact_actions.h"
#include "paperwhite2/roamer_actions.h"
#include "paperwhite2/roamers_config.h"
#endif

    ScriptEntry Script_1
#ifdef PAPERWHITE2_DEBUG_MENU
    ScriptEntry Script_2
#endif
    ScriptEntriesEnd

Script_1:
    VMHalt

#ifdef PAPERWHITE2_DEBUG_MENU
// Paper White 2: the debug menu that START opens in the field (SCRID_PAPERWHITE2_DEBUG_MENU, src/ov036/fieldmap_event.c),
// script 10201, with its submenus as labeled blocks of this one script, which take no script IDs. A block shows its
// list, compares the result (0x8020) with its entries and jumps to each one's block; B, Back and anything else go back
// to the menu above it. The work is done by one command, Debug action, arg1, arg2, result
// (include/paperwhite2/debug_actions.h), whose result goes in 0x8025. A list entry's label is formatted with the
// script's words, so a block's Debug ..._WORDS action before its list puts each entry's state (ON/OFF, a name) in them.
// The work variables: 0x8020 a list's pick, 0x8023 the stat list's cursor, whether the Conditions readout shows all
// its pages or the form of Give Pokémon, 0x8024 whether a number entry was Done, 0x8025 the command's result, 0x8026 a first number kept for a
// second (an item and its count, a species and its level, a variable and its value) or the Conditions readout's first
// rule, 0x8027 the number entry's cursor. See docs/paperwhite2/plugins.md, Debug menu
// A list's Back: a value no list's other entries take, under 0x4000, which ListMenuAdd would read as a variable
#define DEBUG_LIST_BACK 100

Script_2:
    ActorsPauseAll

L_DebugMenu:
    SystemMsg Global10200_Text_DebugTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugParty, 65535, 0
    ListMenuAdd Global10200_Text_DebugItems, 65535, 1
    ListMenuAdd Global10200_Text_DebugWorld, 65535, 2
    ListMenuAdd Global10200_Text_DebugEncounters, 65535, 3
    ListMenuAdd Global10200_Text_DebugPlayer, 65535, 4
    ListMenuAdd Global10200_Text_DebugInfo, 65535, 5
    ListMenuAdd Global10200_Text_DebugConditions, 65535, 6
    ListMenuAdd Global10200_Text_DebugFollower, 65535, 7
    ListMenuAdd Global10200_Text_DebugMemory, 65535, 8
    ListMenuAdd Global10200_Text_DebugClose, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugParty
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugItems
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugWorld
    WorkCmpConst 0x8020, 3
    VMJumpIf CMP_EQ, L_DebugEncounters
    WorkCmpConst 0x8020, 4
    VMJumpIf CMP_EQ, L_DebugPlayer
    WorkCmpConst 0x8020, 5
    VMJumpIf CMP_EQ, L_DebugInfo
    WorkCmpConst 0x8020, 6
    VMJumpIf CMP_EQ, L_DebugConditions
    WorkCmpConst 0x8020, 7
    VMJumpIf CMP_EQ, L_DebugFollower
    WorkCmpConst 0x8020, 8
    VMJumpIf CMP_EQ, L_DebugMemory

L_DebugClose:
    SystemMsgClose
    ActorsUnpauseAll
    VMHalt

// The number entry, called after Debug DEBUG_ACTION_NUMBER_BEGIN: the kind's message with the number and its name,
// and a list that adds or takes the step, or makes it ten times larger or smaller, with the cursor kept where it
// was picked. Returns with 0x8024 set to 1 and the number in 0x8025 for Done, or 0 for Cancel or B
L_DebugNumber:
    WorkSetConst 0x8027, DEBUG_NUMBER_STEP_PLUS

L_DebugNumberLoop:
    Debug DEBUG_ACTION_NUMBER_SHOW, 0, 0, 0x8025
    SystemMsg 0x8025, 2
    ListMenuAnchorTopRight 31, 1, 0x8027, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugNumberPlus, 65535, DEBUG_NUMBER_STEP_PLUS
    ListMenuAdd Global10200_Text_DebugNumberMinus, 65535, DEBUG_NUMBER_STEP_MINUS
    ListMenuAdd Global10200_Text_DebugNumberStepUp, 65535, DEBUG_NUMBER_STEP_UP
    ListMenuAdd Global10200_Text_DebugNumberStepDown, 65535, DEBUG_NUMBER_STEP_DOWN
    ListMenuAdd Global10200_Text_DebugNumberDone, 65535, DEBUG_NUMBER_DONE
    ListMenuAdd Global10200_Text_DebugNumberCancel, 65535, DEBUG_NUMBER_CANCEL
    ListMenuShow
    WorkCmpConst 0x8020, DEBUG_NUMBER_DONE
    VMJumpIf CMP_EQ, L_DebugNumberDone
    WorkCmpConst 0x8020, DEBUG_NUMBER_STEP_DOWN
    VMJumpIf CMP_GT, L_DebugNumberCancel
    WorkSet 0x8027, 0x8020
    Debug DEBUG_ACTION_NUMBER_ADJUST, 0x8020, 0, 0x8025
    VMJump L_DebugNumberLoop

L_DebugNumberDone:
    Debug DEBUG_ACTION_NUMBER_GET, 0, 0, 0x8025
    WorkSetConst 0x8024, 1
    VMReturn

L_DebugNumberCancel:
    WorkSetConst 0x8024, 0
    VMReturn

// Party...: what changes the target, the party's first Pokémon until Next target picks another, and the gifts
L_DebugParty:
    Debug DEBUG_ACTION_PARTY_WORDS, 0, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugPartyEmpty
L_DebugPartyList:
    SystemMsg Global10200_Text_DebugPartyTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugNextTarget, 65535, 0
    ListMenuAdd Global10200_Text_DebugSetEVs, 65535, 1
    ListMenuAdd Global10200_Text_DebugSetIVs, 65535, 2
    ListMenuAdd Global10200_Text_DebugSetLevel, 65535, 3
    ListMenuAdd Global10200_Text_DebugNature, 65535, 4
    ListMenuAdd Global10200_Text_DebugMakeShiny, 65535, 5
    ListMenuAdd Global10200_Text_DebugFriendship, 65535, 6
    ListMenuAdd Global10200_Text_DebugHealParty, 65535, 7
    ListMenuAdd Global10200_Text_DebugGivePokemon, 65535, 8
    ListMenuAdd Global10200_Text_DebugLevel100, 65535, 9
    ListMenuAdd Global10200_Text_DebugPartyLevel100, 65535, 10
    ListMenuAdd Global10200_Text_DebugAddPrestige, 65535, 11
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 9
    VMJumpIf CMP_EQ, L_DebugLevel100
    WorkCmpConst 0x8020, 10
    VMJumpIf CMP_EQ, L_DebugPartyLevel100
    WorkCmpConst 0x8020, 11
    VMJumpIf CMP_EQ, L_DebugAddPrestige
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugNextTarget
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugSetEVs
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugSetIVs
    WorkCmpConst 0x8020, 3
    VMJumpIf CMP_EQ, L_DebugSetLevel
    WorkCmpConst 0x8020, 4
    VMJumpIf CMP_EQ, L_DebugNature
    WorkCmpConst 0x8020, 5
    VMJumpIf CMP_EQ, L_DebugMakeShiny
    WorkCmpConst 0x8020, 6
    VMJumpIf CMP_EQ, L_DebugFriendship
    WorkCmpConst 0x8020, 7
    VMJumpIf CMP_EQ, L_DebugHealParty
    WorkCmpConst 0x8020, 8
    VMJumpIf CMP_EQ, L_DebugGivePokemon
    VMJump L_DebugMenu

// Before the first Pokémon, only the gift
L_DebugPartyEmpty:
    SystemMsg Global10200_Text_DebugPartyEmpty, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugGivePokemon, 65535, 8
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 8
    VMJumpIf CMP_EQ, L_DebugGivePokemon
    VMJump L_DebugMenu

L_DebugNextTarget:
    Debug DEBUG_ACTION_PARTY_NEXT, 0, 0, 0x8025
    VMJump L_DebugParty

// Set EVs...: the stats in the summary's order, with the cursor on the last one set, then the values; the 510
// total isn't enforced, so a Pokémon can be put over it to test that
L_DebugSetEVs:
    WorkSetConst 0x8023, DEBUG_STAT_HP

L_DebugSetEVsList:
    Debug DEBUG_ACTION_PARTY_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugSetEVsTitle, 2
    ListMenuAnchorTopRight 31, 1, 0x8023, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugStatHp, 65535, DEBUG_STAT_HP
    ListMenuAdd Global10200_Text_DebugStatAttack, 65535, DEBUG_STAT_ATTACK
    ListMenuAdd Global10200_Text_DebugStatDefense, 65535, DEBUG_STAT_DEFENSE
    ListMenuAdd Global10200_Text_DebugStatSpAttack, 65535, DEBUG_STAT_SP_ATTACK
    ListMenuAdd Global10200_Text_DebugStatSpDefense, 65535, DEBUG_STAT_SP_DEFENSE
    ListMenuAdd Global10200_Text_DebugStatSpeed, 65535, DEBUG_STAT_SPEED
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, DEBUG_STAT_SPEED
    VMJumpIf CMP_GT, L_DebugParty
    WorkSet 0x8023, 0x8020
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugValue0, 65535, 0
    ListMenuAdd Global10200_Text_DebugValue128, 65535, 128
    ListMenuAdd Global10200_Text_DebugValue252, 65535, 252
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 252
    VMJumpIf CMP_GT, L_DebugSetEVsList
    Debug DEBUG_ACTION_PARTY_SET_EV, 0x8023, 0x8020, 0x8025
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugSetEVsDone, 2
    LastKeyWait
    VMJump L_DebugSetEVsList

// Set IVs...: the same, with All for the six at once
L_DebugSetIVs:
    WorkSetConst 0x8023, DEBUG_STAT_HP

L_DebugSetIVsList:
    Debug DEBUG_ACTION_PARTY_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugSetIVsTitle, 2
    ListMenuAnchorTopRight 31, 1, 0x8023, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugStatHp, 65535, DEBUG_STAT_HP
    ListMenuAdd Global10200_Text_DebugStatAttack, 65535, DEBUG_STAT_ATTACK
    ListMenuAdd Global10200_Text_DebugStatDefense, 65535, DEBUG_STAT_DEFENSE
    ListMenuAdd Global10200_Text_DebugStatSpAttack, 65535, DEBUG_STAT_SP_ATTACK
    ListMenuAdd Global10200_Text_DebugStatSpDefense, 65535, DEBUG_STAT_SP_DEFENSE
    ListMenuAdd Global10200_Text_DebugStatSpeed, 65535, DEBUG_STAT_SPEED
    ListMenuAdd Global10200_Text_DebugStatAll, 65535, DEBUG_STAT_ALL
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, DEBUG_STAT_ALL
    VMJumpIf CMP_GT, L_DebugParty
    WorkSet 0x8023, 0x8020
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugValue0, 65535, 0
    ListMenuAdd Global10200_Text_DebugValue15, 65535, 15
    ListMenuAdd Global10200_Text_DebugValue31, 65535, 31
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 31
    VMJumpIf CMP_GT, L_DebugSetIVsList
    Debug DEBUG_ACTION_PARTY_SET_IV, 0x8023, 0x8020, 0x8025
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugSetIVsDone, 2
    LastKeyWait
    VMJump L_DebugSetIVsList

// Set level...: the experience of the level's start and the stats; the moves stay
L_DebugSetLevel:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_LEVEL, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugParty
    Debug DEBUG_ACTION_PARTY_SET_LEVEL, 0, 0, 0x8025
    Debug DEBUG_ACTION_PARTY_WORDS, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugSetLevelDone, 2
    LastKeyWait
    VMJump L_DebugParty

// Nature...: by its number, with its name
L_DebugNature:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_NATURE, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugParty
    Debug DEBUG_ACTION_PARTY_SET_NATURE, 0, 0, 0x8025
    Debug DEBUG_ACTION_PARTY_WORDS, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugNatureDone, 2
    LastKeyWait
    VMJump L_DebugParty

L_DebugMakeShiny:
    Debug DEBUG_ACTION_PARTY_MAKE_SHINY, 0, 0, 0x8025
    WorkCmpConst 0x8025, DEBUG_SHINY_ALREADY
    VMJumpIf CMP_EQ, L_DebugShinyAlready
    WorkCmpConst 0x8025, DEBUG_SHINY_EGG
    VMJumpIf CMP_EQ, L_DebugShinyEgg
    WorkCmpConst 0x8025, DEBUG_SHINY_VARIANT
    VMJumpIf CMP_EQ, L_DebugShinyVariant
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugShinyDone, 2
    LastKeyWait
    VMJump L_DebugParty

// An already shiny Pokémon of a species with alternate shiny palettes: its next one
L_DebugShinyVariant:
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugShinyVariant, 2
    LastKeyWait
    VMJump L_DebugParty

L_DebugShinyAlready:
    SystemMsg Global10200_Text_DebugShinyAlready, 2
    LastKeyWait
    VMJump L_DebugParty

L_DebugShinyEgg:
    SystemMsg Global10200_Text_DebugShinyEgg, 2
    LastKeyWait
    VMJump L_DebugParty

L_DebugFriendship:
    WorkSetConst 0x8023, 0
    SystemMsg Global10200_Text_DebugFriendshipTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugValue0, 65535, 0
    ListMenuAdd Global10200_Text_DebugValue70, 65535, 70
    ListMenuAdd Global10200_Text_DebugValue255, 65535, 255
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 255
    VMJumpIf CMP_GT, L_DebugParty
    Debug DEBUG_ACTION_PARTY_SET_FRIENDSHIP, 0x8020, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugFriendshipDone, 2
    LastKeyWait
    VMJump L_DebugParty

// Level 100: the target, or the whole party, to level 100; the moves stay. For trying Prestige levels
L_DebugLevel100:
    Debug DEBUG_ACTION_PARTY_LEVEL_100, 0, 0, 0x8025
    Debug DEBUG_ACTION_PARTY_WORDS, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugLevel100Done, 2
    LastKeyWait
    VMJump L_DebugParty

L_DebugPartyLevel100:
    Debug DEBUG_ACTION_PARTY_ALL_LEVEL_100, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugPartyLevel100Done, 2
    LastKeyWait
    VMJump L_DebugParty

// Add prestige: the target's prestige level up by one, at level 100 (paperwhite2/prestige.h)
L_DebugAddPrestige:
    Debug DEBUG_ACTION_PARTY_ADD_PRESTIGE, 0, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugAddPrestigeNot
    Debug DEBUG_ACTION_PARTY_WORDS, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugAddPrestigeDone, 2
    LastKeyWait
    VMJump L_DebugParty

L_DebugAddPrestigeNot:
    Debug DEBUG_ACTION_PARTY_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugAddPrestigeNot, 2
    LastKeyWait
    VMJump L_DebugParty

L_DebugHealParty:
    Debug DEBUG_ACTION_PARTY_HEAL, 0, 0, 0x8025
    SEPlay SEQ_SE_RECOVERY
    SystemMsg Global10200_Text_DebugHealDone, 2
    LastKeyWait
    VMJump L_DebugParty

// Give Pokémon...: the species, its form if it has more than one, then the level, to the party, or the PC with the
// party full
L_DebugGivePokemon:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_SPECIES, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugParty
    WorkSet 0x8026, 0x8025
    WorkSetConst 0x8023, 0
    Debug DEBUG_ACTION_FORM_COUNT, 0x8026, 0, 0x8025
    WorkCmpConst 0x8025, 1
    VMJumpIf CMP_EQ, L_DebugGiveLevel
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_FORM, 0x8026, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugParty
    WorkSet 0x8023, 0x8025

L_DebugGiveLevel:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_LEVEL, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugParty
    Debug DEBUG_ACTION_GIVE_POKEMON, 0x8026, 0x8023, 0x8025
    WorkCmpConst 0x8025, DEBUG_GIVE_BOX
    VMJumpIf CMP_EQ, L_DebugGiveBox
    WorkCmpConst 0x8025, DEBUG_GIVE_FULL
    VMJumpIf CMP_EQ, L_DebugGiveFull
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugGiveParty, 2
    LastKeyWait
    VMJump L_DebugParty

L_DebugGiveBox:
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugGiveBox, 2
    LastKeyWait
    VMJump L_DebugParty

L_DebugGiveFull:
    SystemMsg Global10200_Text_DebugGiveFull, 2
    LastKeyWait
    VMJump L_DebugParty

// Items...
L_DebugItems:
    SystemMsg Global10200_Text_DebugItemsTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugGiveItem, 65535, 0
    ListMenuAdd Global10200_Text_DebugGiveKeyItems, 65535, 1
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugGiveItem
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugGiveKeyItems
    VMJump L_DebugMenu

// Give item...: the item, then how many
L_DebugGiveItem:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_ITEM, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugItems
    WorkSet 0x8026, 0x8025
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_COUNT, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugItems
    Debug DEBUG_ACTION_GIVE_ITEM, 0x8026, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugGiveItemFull
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugGiveItemDone, 2
    LastKeyWait
    VMJump L_DebugItems

L_DebugGiveItemFull:
    SystemMsg Global10200_Text_DebugGiveItemFull, 2
    LastKeyWait
    VMJump L_DebugItems

L_DebugGiveKeyItems:
    Debug DEBUG_ACTION_GIVE_KEY_ITEMS, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugGiveKeyItemsDone, 2
    LastKeyWait
    VMJump L_DebugItems

// World...: the overrides with their states, and the flags and variables
L_DebugWorld:
    Debug DEBUG_ACTION_WORLD_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugWorldTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugTime, 65535, 0
    ListMenuAdd Global10200_Text_DebugSeason, 65535, 1
    ListMenuAdd Global10200_Text_DebugWeather, 65535, 2
    ListMenuAdd Global10200_Text_DebugFlags, 65535, 3
    ListMenuAdd Global10200_Text_DebugVars, 65535, 4
    ListMenuAdd Global10200_Text_DebugWatchLog, 65535, 5
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugTime
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugSeason
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugWeather
    WorkCmpConst 0x8020, 3
    VMJumpIf CMP_EQ, L_DebugFlags
    WorkCmpConst 0x8020, 4
    VMJumpIf CMP_EQ, L_DebugVars
    WorkCmpConst 0x8020, 5
    VMJumpIf CMP_EQ, L_DebugWatchLog
    VMJump L_DebugMenu

// Time: Off, or a DAY_PERIOD_* + 1
L_DebugTime:
    SystemMsg Global10200_Text_DebugTimeTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugOff, 65535, 0
    ListMenuAdd Global10200_Text_DebugPeriodMorning, 65535, 1
    ListMenuAdd Global10200_Text_DebugPeriodDay, 65535, 2
    ListMenuAdd Global10200_Text_DebugPeriodEvening, 65535, 3
    ListMenuAdd Global10200_Text_DebugPeriodNight, 65535, 4
    ListMenuAdd Global10200_Text_DebugPeriodLateNight, 65535, 5
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 5
    VMJumpIf CMP_GT, L_DebugWorld
    Debug DEBUG_ACTION_SET_DAY_PERIOD, 0x8020, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugWorld

// Season: Off, which sets the mode a lock replaced again, or a season + 1
L_DebugSeason:
    SystemMsg Global10200_Text_DebugSeasonTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugOff, 65535, 0
    ListMenuAdd Global10200_Text_DebugModeSpring, 65535, 1
    ListMenuAdd Global10200_Text_DebugModeSummer, 65535, 2
    ListMenuAdd Global10200_Text_DebugModeAutumn, 65535, 3
    ListMenuAdd Global10200_Text_DebugModeWinter, 65535, 4
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 4
    VMJumpIf CMP_GT, L_DebugWorld
    Debug DEBUG_ACTION_SET_SEASON, 0x8020, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugWorld

// Weather: Off, or a WEATHER_* + 1, WEATHER_SUNNY to WEATHER_DRY_THUNDERSTORM, the tints, the second sandstorm, the
// hack's tints (res/paperwhite2/field_tints/tints.json, by slot), harsh sun and the dry thunderstorm included
L_DebugWeather:
    SystemMsg Global10200_Text_DebugWeatherTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugOff, 65535, 0
    ListMenuAdd Global10200_Text_DebugWeatherClear, 65535, 1
    ListMenuAdd Global10200_Text_DebugWeatherSnow, 65535, 2
    ListMenuAdd Global10200_Text_DebugWeatherRain, 65535, 3
    ListMenuAdd Global10200_Text_DebugWeatherSandstorm, 65535, 4
    ListMenuAdd Global10200_Text_DebugWeatherSnowstorm, 65535, 5
    ListMenuAdd Global10200_Text_DebugWeatherFlutter, 65535, 6
    ListMenuAdd Global10200_Text_DebugWeatherThunderstorm, 65535, 7
    ListMenuAdd Global10200_Text_DebugWeatherHeavyRain, 65535, 8
    ListMenuAdd Global10200_Text_DebugWeatherDiamondDust, 65535, 9
    ListMenuAdd Global10200_Text_DebugWeatherTint9, 65535, 10
    ListMenuAdd Global10200_Text_DebugWeatherTint10, 65535, 11
    ListMenuAdd Global10200_Text_DebugWeatherTint11, 65535, 12
    ListMenuAdd Global10200_Text_DebugWeatherSandstorm2, 65535, 13
    ListMenuAdd Global10200_Text_DebugWeatherTint13, 65535, 14
    ListMenuAdd Global10200_Text_DebugWeatherTint14, 65535, 15
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint1, 65535, 16
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint2, 65535, 17
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint3, 65535, 18
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint4, 65535, 19
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint5, 65535, 20
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint6, 65535, 21
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint7, 65535, 22
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint8, 65535, 23
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint9, 65535, 24
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint10, 65535, 25
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint11, 65535, 26
    ListMenuAdd Global10200_Text_DebugWeatherCustomTint12, 65535, 27
    ListMenuAdd Global10200_Text_DebugWeatherHarshSun, 65535, 28
    ListMenuAdd Global10200_Text_DebugWeatherDryThunderstorm, 65535, 29
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 29
    VMJumpIf CMP_GT, L_DebugWorld
    Debug DEBUG_ACTION_SET_WEATHER, 0x8020, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugWorld

// Flag get/set...: the flag's number, then its state with Set, Clear and Watch (the flag watch,
// include/paperwhite2/flag_watch.h)
L_DebugFlags:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_FLAG, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugWorld

L_DebugFlagState:
    Debug DEBUG_ACTION_FLAG_GET, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugFlagState, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugFlagSet, 65535, 1
    ListMenuAdd Global10200_Text_DebugFlagClear, 65535, 0
    ListMenuAdd Global10200_Text_DebugFlagWatch, 65535, 2
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugFlagWatch
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_GT, L_DebugWorld
    Debug DEBUG_ACTION_FLAG_SET, 0x8020, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugFlagState

L_DebugFlagWatch:
    Debug DEBUG_ACTION_FLAG_WATCH, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugFlagWatching, 2
    LastKeyWait
    VMJump L_DebugFlagState

// Flag watch log...: each change logged, Next to the next, until the log ends
L_DebugWatchLog:
    WorkSetConst 0x8026, 0

L_DebugWatchEntry:
    Debug DEBUG_ACTION_FLAG_WATCH_ENTRY, 0x8026, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugWatchEmpty
    WorkCmpConst 0x8025, 2
    VMJumpIf CMP_EQ, L_DebugWatchEntryScript
    SystemMsg Global10200_Text_DebugWatchEntry, 2
    VMJump L_DebugWatchMenu

L_DebugWatchEntryScript:
    SystemMsg Global10200_Text_DebugWatchEntryScript, 2

L_DebugWatchMenu:
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugWatchNext, 65535, 0
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_NE, L_DebugWorld
    WorkAdd 0x8026, 1
    VMJump L_DebugWatchEntry

L_DebugWatchEmpty:
    SystemMsg Global10200_Text_DebugWatchEmpty, 2
    LastKeyWait
    VMJump L_DebugWorld

// Variable get/set...: the variable's number (0x4000 to 0x41ae, the save's), then its value, which Change value
// enters
L_DebugVars:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_VAR, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugWorld
    WorkSet 0x8026, 0x8025

L_DebugVarState:
    Debug DEBUG_ACTION_VAR_GET, 0x8026, 0, 0x8025
    SystemMsg Global10200_Text_DebugVarState, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugVarChange, 65535, 0
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_NE, L_DebugWorld
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_VALUE, 0x8025, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugVarState
    Debug DEBUG_ACTION_VAR_SET, 0x8026, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugVarState

// Encounters...: the toggles, which flip their flags and show the list again, and the overrides, whose 0 is Off
L_DebugEncounters:
    Debug DEBUG_ACTION_FLAG_WORD, 0, EVENT_FLAG_DEBUG_ALWAYS_SHINY, 0x8025
    Debug DEBUG_ACTION_FLAG_WORD, 1, EVENT_FLAG_DEBUG_NO_WILD_ENCOUNTERS, 0x8025
    Debug DEBUG_ACTION_FLAG_WORD, 4, EVENT_FLAG_DEBUG_FEWER_WILD_ENCOUNTERS, 0x8025
    Debug DEBUG_ACTION_FLAG_WORD, 5, EVENT_FLAG_DEBUG_NO_WANDERERS, 0x8025
    Debug DEBUG_ACTION_FLAG_WORD, 7, EVENT_FLAG_DEBUG_FORCE_TRIPLE, 0x8025
    Debug DEBUG_ACTION_ENCOUNTER_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugEncountersTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugAlwaysShiny, 65535, 0
    ListMenuAdd Global10200_Text_DebugNoWildEncounters, 65535, 1
    ListMenuAdd Global10200_Text_DebugFewerWildEncounters, 65535, 4
    ListMenuAdd Global10200_Text_DebugNoWanderers, 65535, 5
    ListMenuAdd Global10200_Text_DebugForceTriple, 65535, 8
    ListMenuAdd Global10200_Text_DebugWanderersNow, 65535, 6
    ListMenuAdd Global10200_Text_DebugForceSpecies, 65535, 2
    ListMenuAdd Global10200_Text_DebugWildForm, 65535, 7
    ListMenuAdd Global10200_Text_DebugWildLevel, 65535, 3
    ListMenuAdd Global10200_Text_DebugRoamers, 65535, 9
    ListMenuAdd Global10200_Text_DebugChainAdd, 65535, 10
    ListMenuAdd Global10200_Text_DebugChainEnd, 65535, 11
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugToggleAlwaysShiny
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugToggleNoWild
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugForceSpecies
    WorkCmpConst 0x8020, 3
    VMJumpIf CMP_EQ, L_DebugWildLevel
    WorkCmpConst 0x8020, 4
    VMJumpIf CMP_EQ, L_DebugToggleFewerWild
    WorkCmpConst 0x8020, 5
    VMJumpIf CMP_EQ, L_DebugToggleNoWanderers
    WorkCmpConst 0x8020, 6
    VMJumpIf CMP_EQ, L_DebugWanderersNow
    WorkCmpConst 0x8020, 7
    VMJumpIf CMP_EQ, L_DebugWildForm
    WorkCmpConst 0x8020, 8
    VMJumpIf CMP_EQ, L_DebugToggleForceTriple
    WorkCmpConst 0x8020, 9
    VMJumpIf CMP_EQ, L_DebugRoamers
    WorkCmpConst 0x8020, 10
    VMJumpIf CMP_EQ, L_DebugChainAdd
    WorkCmpConst 0x8020, 11
    VMJumpIf CMP_EQ, L_DebugChainEnd
    VMJump L_DebugMenu

// The encounter chain (paperwhite2/encounter_chain.h): ten links more (a chain of the forced species, else the first
// party Pokémon's, when there is none), or the chain ended
L_DebugChainAdd:
    Debug DEBUG_ACTION_CHAIN_ADD, 10, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugEncounters

L_DebugChainEnd:
    Debug DEBUG_ACTION_CHAIN_ADD, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugEncounters

L_DebugToggleAlwaysShiny:
    Debug DEBUG_ACTION_FLAG_TOGGLE, EVENT_FLAG_DEBUG_ALWAYS_SHINY, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugEncounters

L_DebugToggleNoWild:
    Debug DEBUG_ACTION_FLAG_TOGGLE, EVENT_FLAG_DEBUG_NO_WILD_ENCOUNTERS, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugEncounters

L_DebugToggleFewerWild:
    Debug DEBUG_ACTION_FLAG_TOGGLE, EVENT_FLAG_DEBUG_FEWER_WILD_ENCOUNTERS, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugEncounters

L_DebugToggleNoWanderers:
    Debug DEBUG_ACTION_FLAG_TOGGLE, EVENT_FLAG_DEBUG_NO_WANDERERS, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugEncounters

L_DebugToggleForceTriple:
    Debug DEBUG_ACTION_FLAG_TOGGLE, EVENT_FLAG_DEBUG_FORCE_TRIPLE, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugEncounters

// Wanderers now: how many are out, and each one's species, level, shininess and state
L_DebugWanderersNow:
    Debug DEBUG_ACTION_WANDERER_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugWanderersReadout, 2
    LastKeyWait
    VMJump L_DebugEncounters

// Force species: the species, then its form if it has more than one
L_DebugForceSpecies:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_WILD_SPECIES, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugEncounters
    WorkSet 0x8026, 0x8025
    Debug DEBUG_ACTION_SET_WILD_SPECIES, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    Debug DEBUG_ACTION_FORM_COUNT, 0x8026, 0, 0x8025
    WorkCmpConst 0x8025, 1
    VMJumpIf CMP_EQ, L_DebugEncounters

// Wild form: the forced species' form, while one is forced that has more than one
L_DebugWildForm:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_WILD_FORM, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugEncounters
    Debug DEBUG_ACTION_SET_WILD_FORM, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugEncounters

L_DebugWildLevel:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_WILD_LEVEL, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugEncounters
    Debug DEBUG_ACTION_SET_WILD_LEVEL, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugEncounters

// Roamers...: the roaming legendaries (paperwhite2/roamers.h). Release all, as the script command Roamers releases
// them; their list a page at a time (0x8026 the page): each one's route and state; one brought to the player's route,
// one healed (0x8026 the roamer picked); every knocked out one back now; Freeze movement; every clock run out, so that
// the next zone change moves them; every roamer unreleased
L_DebugRoamers:
    Debug DEBUG_ACTION_ROAMERS_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugRoamersTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugRoamersRelease, 65535, 0
    ListMenuAdd Global10200_Text_DebugRoamersList, 65535, 1
    ListMenuAdd Global10200_Text_DebugRoamerBring, 65535, 2
    ListMenuAdd Global10200_Text_DebugRoamerHeal, 65535, 3
    ListMenuAdd Global10200_Text_DebugRoamersRespawn, 65535, 4
    ListMenuAdd Global10200_Text_DebugRoamersFreeze, 65535, 5
    ListMenuAdd Global10200_Text_DebugRoamersExpire, 65535, 6
    ListMenuAdd Global10200_Text_DebugRoamersReset, 65535, 7
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugRoamersRelease
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugRoamersListStart
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugRoamerBring
    WorkCmpConst 0x8020, 3
    VMJumpIf CMP_EQ, L_DebugRoamerHeal
    WorkCmpConst 0x8020, 4
    VMJumpIf CMP_EQ, L_DebugRoamersRespawn
    WorkCmpConst 0x8020, 5
    VMJumpIf CMP_EQ, L_DebugRoamersFreeze
    WorkCmpConst 0x8020, 6
    VMJumpIf CMP_EQ, L_DebugRoamersExpire
    WorkCmpConst 0x8020, 7
    VMJumpIf CMP_EQ, L_DebugRoamersReset
    VMJump L_DebugEncounters

L_DebugRoamersRelease:
    Debug DEBUG_ACTION_ROAMERS_RELEASE_ALL, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugRoamersReleased, 2
    LastKeyWait
    VMJump L_DebugRoamers

L_DebugRoamersListStart:
    WorkSetConst 0x8026, 0

L_DebugRoamersList:
    Debug DEBUG_ACTION_ROAMERS_PAGE, 0x8026, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugRoamers
    SystemMsg Global10200_Text_DebugRoamersPage, 2
    LastKeyWait
    WorkAdd 0x8026, 1
    VMJump L_DebugRoamersList

L_DebugRoamerBring:
    VMCall L_DebugRoamerPick
    WorkCmpConst 0x8026, ROAMERS_COUNT
    VMJumpIf CMP_GE, L_DebugRoamers
    Debug DEBUG_ACTION_ROAMER_BRING, 0x8026, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugRoamerNotHere
    SystemMsg Global10200_Text_DebugRoamerBrought, 2
    LastKeyWait
    VMJump L_DebugRoamers

L_DebugRoamerNotHere:
    SystemMsg Global10200_Text_DebugRoamerNotHere, 2
    LastKeyWait
    VMJump L_DebugRoamers

L_DebugRoamerHeal:
    VMCall L_DebugRoamerPick
    WorkCmpConst 0x8026, ROAMERS_COUNT
    VMJumpIf CMP_GE, L_DebugRoamers
    Debug DEBUG_ACTION_ROAMER_HEAL, 0x8026, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugRoamers

L_DebugRoamersRespawn:
    Debug DEBUG_ACTION_ROAMERS_RESPAWN, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugRoamersRespawned, 2
    LastKeyWait
    VMJump L_DebugRoamers

L_DebugRoamersFreeze:
    Debug DEBUG_ACTION_ROAMERS_FREEZE, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugRoamers

L_DebugRoamersExpire:
    Debug DEBUG_ACTION_ROAMERS_EXPIRE, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugRoamersExpired, 2
    LastKeyWait
    VMJump L_DebugRoamers

L_DebugRoamersReset:
    Debug DEBUG_ACTION_ROAMERS_RESET, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugRoamersResetDone, 2
    LastKeyWait
    VMJump L_DebugRoamers

// A roamer picked from their list, in 0x8026: ROAMERS_COUNT or more for none (Back, B)
L_DebugRoamerPick:
    Debug DEBUG_ACTION_ROAMERS_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugRoamerPickTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8026
    ListMenuAdd Global10200_Text_DebugRoamer0, 65535, 0
    ListMenuAdd Global10200_Text_DebugRoamer1, 65535, 1
    ListMenuAdd Global10200_Text_DebugRoamer2, 65535, 2
    ListMenuAdd Global10200_Text_DebugRoamer3, 65535, 3
    ListMenuAdd Global10200_Text_DebugRoamer4, 65535, 4
    ListMenuAdd Global10200_Text_DebugRoamer5, 65535, 5
    ListMenuAdd Global10200_Text_DebugRoamer6, 65535, 6
    ListMenuAdd Global10200_Text_DebugRoamer7, 65535, 7
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    VMReturn

// Player...: the warps end the script, and the map change follows it
L_DebugPlayer:
    Debug DEBUG_ACTION_FLAG_WORD, 0, EVENT_FLAG_DEBUG_WALK_THROUGH_WALLS, 0x8025
    SystemMsg Global10200_Text_DebugPlayerTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugWarpCenter, 65535, 0
    ListMenuAdd Global10200_Text_DebugWarpZone, 65535, 1
    ListMenuAdd Global10200_Text_DebugWarpEntralink, 65535, 4
    ListMenuAdd Global10200_Text_DebugWalkThroughWalls, 65535, 2
    ListMenuAdd Global10200_Text_DebugMoney, 65535, 3
    ListMenuAdd Global10200_Text_DebugBuffs, 65535, 5
    ListMenuAdd Global10200_Text_DebugRecords, 65535, 6
    ListMenuAdd Global10200_Text_DebugPoses, 65535, 7
    ListMenuAdd Global10200_Text_DebugSwapSprite, 65535, 8
    ListMenuAdd Global10200_Text_DebugInteract, 65535, 9
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 9
    VMJumpIf CMP_EQ, L_DebugInteract
    WorkCmpConst 0x8020, 7
    VMJumpIf CMP_EQ, L_DebugPoses
    WorkCmpConst 0x8020, 8
    VMJumpIf CMP_EQ, L_DebugSwapSprite
    WorkCmpConst 0x8020, 5
    VMJumpIf CMP_EQ, L_DebugBuffs
    WorkCmpConst 0x8020, 6
    VMJumpIf CMP_EQ, L_DebugRecords
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugWarpCenter
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugWarpZone
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugToggleWalls
    WorkCmpConst 0x8020, 3
    VMJumpIf CMP_EQ, L_DebugMoney
    WorkCmpConst 0x8020, 4
    VMJumpIf CMP_EQ, L_DebugWarpEntralink
    VMJump L_DebugMenu

L_DebugWarpCenter:
    SystemMsgClose
    Debug DEBUG_ACTION_WARP_LAST_CENTER, 0, 0, 0x8025
    ActorsUnpauseAll
    VMHalt

// Warp to zone...: to the zone's fly spot; a zone without one says so
L_DebugWarpZone:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_ZONE, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugPlayer
    Debug DEBUG_ACTION_WARP_ZONE, 0, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugNoFlySpot
    // (the window closed before the warp, which the script outlives)
    SystemMsgClose
    Debug DEBUG_ACTION_WARP_ZONE, 1, 0, 0x8025
    ActorsUnpauseAll
    VMHalt

L_DebugNoFlySpot:
    SystemMsg Global10200_Text_DebugNoFlySpot, 2
    LastKeyWait
    VMJump L_DebugPlayer

// Entralink: the Pass Power app's warp in (its message, or its refusal where the zone doesn't allow it); the hub's
// NPC warps back
L_DebugWarpEntralink:
    SystemMsgClose
    Debug DEBUG_ACTION_WARP_ENTRALINK, 0, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugNoEntralink
    ActorsUnpauseAll
    VMHalt

L_DebugNoEntralink:
    SystemMsg Global10200_Text_DebugNoEntralink, 2
    LastKeyWait
    VMJump L_DebugPlayer

L_DebugBuffs:
    // Entralink buffs...: set a buff to a level (paperwhite2/entralink_buffs.h), its ID and then its count or rank,
    // and the buffs held, listed as the run's viewer lists them with each one's line in the window
    SystemMsg Global10200_Text_DebugBuffsTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugBuffGrant, 65535, 0
    ListMenuAdd Global10200_Text_DebugBuffShow, 65535, 1
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugBuffGrant
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugBuffShow
    VMJump L_DebugPlayer

L_DebugBuffGrant:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_BUFF, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugBuffs
    WorkSet 0x8026, 0x8025
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_BUFF_LEVEL, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugBuffs
    Debug DEBUG_ACTION_SET_BUFF, 0x8026, 0x8025, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugBuffs

L_DebugBuffShow:
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    EntralinkRun ENTRALINK_RUN_ACTION_ADD_CARDS, ENTRALINK_RUN_CARDS_HELD, 0, 0x8025
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    VMJump L_DebugBuffs

L_DebugRecords:
    // Entralink records...: the save's records' reset (paperwhite2/entralink_records.h), and the Entree's ranks
    // (paperwhite2/entralink_ranks.h) each one higher, or both back to 0, the White rank in words 0 and 1, the Black in
    // 2 and 3. The hub's trees and NPCs follow on its next load
    Debug DEBUG_ACTION_ENTREE_RANK_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugRecordsTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugRecordsReset, 65535, 1
    ListMenuAdd Global10200_Text_DebugEntreeWhite, 65535, 2
    ListMenuAdd Global10200_Text_DebugEntreeBlack, 65535, 3
    ListMenuAdd Global10200_Text_DebugEntreeReset, 65535, 4
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugRecordsReset
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugEntreeWhite
    WorkCmpConst 0x8020, 3
    VMJumpIf CMP_EQ, L_DebugEntreeBlack
    WorkCmpConst 0x8020, 4
    VMJumpIf CMP_EQ, L_DebugEntreeReset
    VMJump L_DebugPlayer

L_DebugEntreeWhite:
    // (1: ENTRALINK_TREE_WHITE; 0 below ENTRALINK_TREE_BLACK)
    Debug DEBUG_ACTION_ENTREE_RANK_RAISE, 1, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugRecords

L_DebugEntreeBlack:
    Debug DEBUG_ACTION_ENTREE_RANK_RAISE, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugRecords

L_DebugEntreeReset:
    Debug DEBUG_ACTION_ENTREE_RANKS_RESET, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugEntreeResetDone, 2
    LastKeyWait
    VMJump L_DebugRecords

L_DebugRecordsReset:
    Debug DEBUG_ACTION_RECORDS_RESET, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugRecordsResetDone, 2
    LastKeyWait
    VMJump L_DebugRecords

// Player poses...: the player's special forms (the sequences of PlayerSetSpecialSequence, each a form's bit:
// field_player_core.c's PLAYER_EXSTATE_CHANGE_VTABLES) with the action command the original's scripts play them with,
// held until a key, then the normal form again (8, the model restored)
L_DebugPoses:
    SystemMsg Global10200_Text_DebugPosesTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugPoseItem, 65535, 0
    ListMenuAdd Global10200_Text_DebugPoseSave, 65535, 1
    ListMenuAdd Global10200_Text_DebugPoseCenter, 65535, 2
    ListMenuAdd Global10200_Text_DebugPoseBall, 65535, 3
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    SystemMsgClose
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugPoseItem
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugPoseSave
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugPoseCenter
    WorkCmpConst 0x8020, 3
    VMJumpIf CMP_EQ, L_DebugPoseBall
    VMJump L_DebugPlayer

// An item received (global_2800.s): form 4
L_DebugPoseItem:
    PlayerSetSpecialSequence 16
    ActorCmdExec 255, Movement_DebugPoseItem
    VMJump L_DebugPoseHold

// Saving (report_event.c, with no action command): form 5
L_DebugPoseSave:
    PlayerSetSpecialSequence 32
    ActorCmdExec 255, Movement_DebugPoseWait
    VMJump L_DebugPoseHold

// The Pokémon Center's counter (the Centers' nurse scripts): form 6, facing up as at the counter (its only direction
// but the first frame's), the hand-over and then the take-back
L_DebugPoseCenter:
    PlayerSetSpecialSequence 64
    ActorCmdExec 255, Movement_DebugPoseCenter
    VMJump L_DebugPoseHold

// A Poké Ball thrown (global_10000.s): form 9
L_DebugPoseBall:
    PlayerSetSpecialSequence 128
    ActorCmdExec 255, Movement_DebugPoseBall
    VMJump L_DebugPoseHold

// (each pose's commands end with a wait, so that the A that picked it is let go before the message's key wait:
// action command 162, the actor stays 8 frames)
L_DebugPoseHold:
    ActorCmdWait
    SystemMsg Global10200_Text_DebugPoseHeld, 2
    LastKeyWait
    SystemMsgClose
    PlayerSetSpecialSequence 8
    VMJump L_DebugPoses

// Interaction test: the Pokémon interaction menu (paperwhite2/interact_actions.h) on the actor in front, every choice
// offered and two Interact entries; each choice made shows a note over it and its number (INTERACT_CHOICE_*), B
// closes it
L_DebugInteract:
    SystemMsgClose
    Interact INTERACT_ACTION_ACTOR_IN_FRONT, 0, 0, 0x8026
    WorkCmpConst 0x8026, 0xffff
    VMJumpIf CMP_EQ, L_DebugInteractNone
    Interact INTERACT_ACTION_LIST_CLEAR, 0, 0, 0x8025
    Interact INTERACT_ACTION_LIST_ADD, Global10200_Text_DebugInteractEntryA, 1, 0x8025
    Interact INTERACT_ACTION_LIST_ADD, Global10200_Text_DebugInteractEntryB, 2, 0x8025
    Interact INTERACT_ACTION_MENU_OPEN, 0x8026, INTERACT_MASK_ALL, 0x8025

L_DebugInteractLoop:
    Interact INTERACT_ACTION_MENU_CHOOSE, 0, 0, 0x8020
    WorkCmpConst 0x8020, INTERACT_CHOICE_RUN
    VMJumpIf CMP_EQ, L_DebugInteractEnd
    Interact INTERACT_ACTION_EMOTE, 0x8026, INTERACT_EMOTE_NOTE, 0x8025
    Interact INTERACT_ACTION_GET_BERRY, 0, 0, 0x8021
    Interact INTERACT_ACTION_GET_ENTRY, 0, 0, 0x8022
    WordSetNumber 0, 0x8020, 1
    WordSetNumber 1, 0x8021, 3
    WordSetNumber 2, 0x8022, 1
    SystemMsg Global10200_Text_DebugInteractChoice, 2
    LastKeyWait
    SystemMsgClose
    VMJump L_DebugInteractLoop

L_DebugInteractEnd:
    Interact INTERACT_ACTION_MENU_CLOSE, 0, 0, 0x8025
    VMJump L_DebugPlayer

L_DebugInteractNone:
    SystemMsg Global10200_Text_DebugInteractNone, 2
    LastKeyWait
    VMJump L_DebugPlayer

// Swap boy/girl sprite: the player's field sprites only, until a reset
L_DebugSwapSprite:
    Debug DEBUG_ACTION_PLAYER_SWAP_SPRITE, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugPlayer

L_DebugToggleWalls:
    Debug DEBUG_ACTION_FLAG_TOGGLE, EVENT_FLAG_DEBUG_WALK_THROUGH_WALLS, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    VMJump L_DebugPlayer

// Money...: set to a number, or 100000 more
L_DebugMoney:
    SystemMsg Global10200_Text_DebugMoneyTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugMoneySet, 65535, 0
    ListMenuAdd Global10200_Text_DebugMoneyAdd, 65535, 1
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugMoneySet
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugMoneyAdd
    VMJump L_DebugPlayer

L_DebugMoneySet:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_MONEY, 0, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugMoney
    Debug DEBUG_ACTION_MONEY_SET, 0, 0, 0x8025
    VMJump L_DebugMoneyDone

L_DebugMoneyAdd:
    Debug DEBUG_ACTION_MONEY_ADD_THOUSANDS, 100, 0, 0x8025

L_DebugMoneyDone:
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugMoneyDone, 2
    LastKeyWait
    VMJump L_DebugMoney

// Memory: the sprite cache, the texture and palette VRAM, and the field's billboards, with their peaks since the field
// was made (a warp, a battle or a menu makes it again) or Reset peaks
L_DebugMemory:
    Debug DEBUG_ACTION_MEMORY_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugMemoryReadout, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugMemoryResetPeaks, 65535, 0
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_NE, L_DebugMenu
    Debug DEBUG_ACTION_MEMORY_RESET_PEAKS, 0, 0, 0x8025
    VMJump L_DebugMemory

// Info: the zone, the position, the season, the time, the weather and the follower, on a grid or on rails
L_DebugInfo:
    Debug DEBUG_ACTION_INFO, 0, 0, 0x8025
    WorkCmpConst 0x8025, 1
    VMJumpIf CMP_EQ, L_DebugInfoRail
    SystemMsg Global10200_Text_DebugInfoGrid, 2
    LastKeyWait
    VMJump L_DebugMenu

L_DebugInfoRail:
    SystemMsg Global10200_Text_DebugInfoRail, 2
    LastKeyWait
    VMJump L_DebugMenu

// Conditions: a list of the readout's pages, or all of them in turn. The pages are the conditions' context (the world
// and the tiles, then the lead and the party with the seeds), each debug sample's match
// (res/paperwhite2/conditions/debug_samples.json), three a message, then the samples' pick. 0x8023 is 1 while All
// pages runs, and each page then goes on to the next instead of back to the list
L_DebugConditions:
    WorkSetConst 0x8023, 0
    SystemMsg Global10200_Text_DebugConditionsTitle, 2
    ListMenuAnchorTopRight 31, 1, 0, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugConditionsAll, 65535, 0
    ListMenuAdd Global10200_Text_DebugConditionsWorldEntry, 65535, 1
    ListMenuAdd Global10200_Text_DebugConditionsPartyEntry, 65535, 2
    ListMenuAdd Global10200_Text_DebugConditionsRulesEntry, 65535, 3
    ListMenuAdd Global10200_Text_DebugConditionsPickEntry, 65535, 4
    ListMenuAdd Global10200_Text_DebugSpawnGroupsEntry, 65535, 5
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugConditionsAll
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugConditionsWorld
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugConditionsParty
    WorkCmpConst 0x8020, 3
    VMJumpIf CMP_EQ, L_DebugConditionsRulesStart
    WorkCmpConst 0x8020, 4
    VMJumpIf CMP_EQ, L_DebugConditionsPick
    WorkCmpConst 0x8020, 5
    VMJumpIf CMP_EQ, L_DebugSpawnGroupsStart
    VMJump L_DebugMenu

L_DebugConditionsAll:
    WorkSetConst 0x8023, 1

L_DebugConditionsWorld:
    Debug DEBUG_ACTION_CONDITIONS_WORLD, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugConditionsWorld, 2
    LastKeyWait
    WorkCmpConst 0x8023, 0
    VMJumpIf CMP_EQ, L_DebugConditions

L_DebugConditionsParty:
    Debug DEBUG_ACTION_CONDITIONS_PARTY, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugConditionsParty, 2
    LastKeyWait
    WorkCmpConst 0x8023, 0
    VMJumpIf CMP_EQ, L_DebugConditions

L_DebugConditionsRulesStart:
    WorkSetConst 0x8026, 0

L_DebugConditionsRules:
    Debug DEBUG_ACTION_CONDITIONS_RULES, 0x8026, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugConditionsRulesEnd
    WorkCmpConst 0x8025, 1
    VMJumpIf CMP_EQ, L_DebugConditionsRules1
    WorkCmpConst 0x8025, 2
    VMJumpIf CMP_EQ, L_DebugConditionsRules2
    SystemMsg Global10200_Text_DebugConditionsRules3, 2
    LastKeyWait
    WorkAdd 0x8026, 3
    VMJump L_DebugConditionsRules

L_DebugConditionsRules1:
    SystemMsg Global10200_Text_DebugConditionsRules1, 2
    LastKeyWait
    VMJump L_DebugConditionsRulesEnd

L_DebugConditionsRules2:
    SystemMsg Global10200_Text_DebugConditionsRules2, 2
    LastKeyWait

L_DebugConditionsRulesEnd:
    WorkCmpConst 0x8023, 0
    VMJumpIf CMP_EQ, L_DebugConditions

L_DebugConditionsPick:
    Debug DEBUG_ACTION_CONDITIONS_PICK, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugConditionsPick, 2
    LastKeyWait
    VMJump L_DebugConditions

// Spawn groups: the zone's, three a page: each one's index in groups.json, its members that can appear and its pick
L_DebugSpawnGroupsStart:
    WorkSetConst 0x8026, 0

L_DebugSpawnGroups:
    Debug DEBUG_ACTION_SPAWN_GROUPS, 0x8026, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugSpawnGroupsEnd
    WorkCmpConst 0x8025, 1
    VMJumpIf CMP_EQ, L_DebugSpawnGroups1
    WorkCmpConst 0x8025, 2
    VMJumpIf CMP_EQ, L_DebugSpawnGroups2
    SystemMsg Global10200_Text_DebugSpawnGroups3, 2
    LastKeyWait
    WorkAdd 0x8026, 3
    VMJump L_DebugSpawnGroups

L_DebugSpawnGroups1:
    SystemMsg Global10200_Text_DebugSpawnGroups1, 2
    LastKeyWait
    VMJump L_DebugConditions

L_DebugSpawnGroups2:
    SystemMsg Global10200_Text_DebugSpawnGroups2, 2
    LastKeyWait
    VMJump L_DebugConditions

L_DebugSpawnGroupsEnd:
    // (none at all, or none past the last page)
    WorkCmpConst 0x8026, 0
    VMJumpIf CMP_NE, L_DebugConditions
    SystemMsg Global10200_Text_DebugSpawnGroupsNone, 2
    LastKeyWait
    VMJump L_DebugConditions

// Follower...: the Following Pokémon's steps and waiting item, a pickup now, and the rules that would be chosen now
L_DebugFollower:
    Debug DEBUG_ACTION_FOLLOWER_WORDS, 0, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugFollowerAbsent
    WorkSetConst 0x8027, 0

L_DebugFollowerList:
    // The list's cursor starts on 0x8027's row: the first, or Follower shadow's after it cycles. Follower shadow's
    // name is word 5, which no other word of this menu takes
    Debug DEBUG_ACTION_FOLLOWER_SHADOW_WORD, 5, 0, 0x8025
    SystemMsg Global10200_Text_DebugFollowerTitle, 2
    ListMenuAnchorTopRight 31, 1, 0x8027, 1, 0x8020
    ListMenuAdd Global10200_Text_DebugFollowerShow, 65535, 0
    ListMenuAdd Global10200_Text_DebugFollowerSetSteps, 65535, 1
    ListMenuAdd Global10200_Text_DebugFollowerPickup, 65535, 2
    ListMenuAdd Global10200_Text_DebugFollowerClearItem, 65535, 3
    ListMenuAdd Global10200_Text_DebugFollowerRules, 65535, 4
    ListMenuAdd Global10200_Text_DebugFollowerShadow, 65535, 5
    ListMenuAdd Global10200_Text_DebugBack, 65535, DEBUG_LIST_BACK
    ListMenuShow
    WorkCmpConst 0x8020, 5
    VMJumpIf CMP_EQ, L_DebugFollowerShadow
    WorkCmpConst 0x8020, 0
    VMJumpIf CMP_EQ, L_DebugFollowerShow
    WorkCmpConst 0x8020, 1
    VMJumpIf CMP_EQ, L_DebugFollowerSetSteps
    WorkCmpConst 0x8020, 2
    VMJumpIf CMP_EQ, L_DebugFollowerPickup
    WorkCmpConst 0x8020, 3
    VMJumpIf CMP_EQ, L_DebugFollowerClearItem
    WorkCmpConst 0x8020, 4
    VMJumpIf CMP_EQ, L_DebugFollowerRules
    VMJump L_DebugMenu

L_DebugFollowerAbsent:
    SystemMsg Global10200_Text_DebugFollowerAbsent, 2
    LastKeyWait
    VMJump L_DebugMenu

L_DebugFollowerShow:
    Debug DEBUG_ACTION_FOLLOWER_WORDS, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugFollowerRecord, 2
    LastKeyWait
    VMJump L_DebugFollower

// Set steps...: a value, which the record keeps up to 4095
L_DebugFollowerSetSteps:
    Debug DEBUG_ACTION_NUMBER_BEGIN, DEBUG_NUMBER_VALUE, 100, 0x8025
    VMCall L_DebugNumber
    WorkCmpConst 0x8024, 0
    VMJumpIf CMP_EQ, L_DebugFollower
    Debug DEBUG_ACTION_FOLLOWER_SET_STEPS, 0, 0, 0x8025
    VMJump L_DebugFollowerDone

L_DebugFollowerPickup:
    Debug DEBUG_ACTION_FOLLOWER_PICKUP, 0, 0, 0x8025
    WorkCmpConst 0x8025, 0
    VMJumpIf CMP_EQ, L_DebugFollowerNothing
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugFollowerFound, 2
    LastKeyWait
    VMJump L_DebugFollower

L_DebugFollowerNothing:
    SystemMsg Global10200_Text_DebugFollowerNothing, 2
    LastKeyWait
    VMJump L_DebugFollower

L_DebugFollowerClearItem:
    Debug DEBUG_ACTION_FOLLOWER_CLEAR_ITEM, 0, 0, 0x8025

L_DebugFollowerDone:
    SEPlay SEQ_SE_SELECT1
    SystemMsg Global10200_Text_DebugFollowerDone, 2
    LastKeyWait
    VMJump L_DebugFollower

L_DebugFollowerRules:
    Debug DEBUG_ACTION_FOLLOWER_RULES, 0, 0, 0x8025
    SystemMsg Global10200_Text_DebugFollowerRule, 2
    LastKeyWait
    VMJump L_DebugFollower

L_DebugFollowerShadow:
    // The next candidate fix of the oval over the follower's feet, at once; the list comes back on this row
    Debug DEBUG_ACTION_FOLLOWER_SHADOW_NEXT, 0, 0, 0x8025
    SEPlay SEQ_SE_SELECT1
    WorkSetConst 0x8027, 5
    VMJump L_DebugFollowerList

    .balign 4, 0
Movement_DebugPoseItem:
    Move 154, 1
    Move 162, 3
    MoveEnd

Movement_DebugPoseCenter:
    Move 0, 1
    Move 102, 1
    Move 104, 1
    Move 162, 3
    MoveEnd

Movement_DebugPoseBall:
    Move 162, 4
    MoveEnd

Movement_DebugPoseWait:
    Move 162, 4
    MoveEnd
#endif
