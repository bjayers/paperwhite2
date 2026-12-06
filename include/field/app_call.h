#ifndef POKEBW2_FIELD_APP_CALL_H
#define POKEBW2_FIELD_APP_CALL_H

#include "types.h"
#include "field/player_action.h"
#include "gfl/heap.h"
#include "gfl/proc.h"
#include "struct_decls.h"
#include "system/game_event.h"

// Called with the app call's input and its arg
typedef BOOL (*FieldAppCallPredicate)(FieldAppCallInput *input, void *arg);

struct FieldAppCallParam {
    FieldAppCallPredicate canRetry;
    FieldAppCallPredicate callback1;
    FieldAppCallPredicate callback2;
    void *arg;
    FieldAppCallInput *input;
};

struct FieldAppCallInput {
    GameSystem *gameSystem;
    Field *field;
    GameEvent *parent;
    // The field menu's subscreen, to go back to
    u32 screenId;
    // The app to open, from the field menu's table, or -1
    s32 appId;
    // A parameter for the app, or -1
    s32 appParam;
    FieldAppCallPredicate canRetry;
    FieldAppCallPredicate callback1;
    FieldAppCallPredicate callback2;
    void *arg;
    // What the app chose, for the caller to act on: the event type from EventFieldAppCall_ConvAppResultToEventType
    // and its parameters
    u32 eventType;
    u32 eventId;
    u32 partySlot;
    u32 eventValue;
    u32 unk38;
    u32 unk3C;
    u32 unk40;
};

// The apps of FIELD_PROC_LINK_LIST, by index
enum {
    FIELD_APP_POKELIST,
    FIELD_APP_POKEDEX,
    FIELD_APP_BAG,
    FIELD_APP_TRAINER_CARD,
    FIELD_APP_SAVE,
    FIELD_APP_CONFIG,
    FIELD_APP_INF_DUNGEON_RETIRE,
    FIELD_APP_POKESTATUS,
    FIELD_APP_TOWNMAP,
    FIELD_APP_WIFI_NOTE,
    FIELD_APP_MAIL,
    FIELD_APP_EVOLUTION_DEMO,
    FIELD_APP_BATTLE_RECORDER,
    FIELD_APP_XTRANSCEIVER,
    FIELD_APP_MEDALBOX,
#ifdef PAPERWHITE2
    // Paper White 2: the DexNav (paperwhite2/dexnav.h)
    FIELD_APP_DEXNAV,
    // Paper White 2: the Pokédex's info page of a party Pokémon (paperwhite2/pokedex_shortcut.h)
    FIELD_APP_POKEDEX_INFO,
#endif
    FIELD_APP_MAX,
};

#ifdef PAPERWHITE2
// Paper White 2: what the C-Gear's Pocket page opens (paperwhite2/cgear_event.h): the party screen to use an item on
// a Pokémon as the bag does (FIELD_APP_POKELIST's appParam this plus the item), back to the field after, and the bag
// on an item (FIELD_APP_BAG's appParam this plus the item): the Free Space with the cursor on it, or its own pocket
#define PAPERWHITE2_POKELIST_USE_ITEM_PARAM 0x10000
#define PAPERWHITE2_BAG_ITEM_PARAM 0x10000
// Paper White 2: what the C-Gear's Party page's menu opens (paperwhite2/cgear_pages.h), each this plus the party slot:
// the bag in the party's Give mode for the Pokémon (FIELD_APP_BAG; the party screen gives the item and the chain goes
// back to the field), its mail to read (FIELD_APP_MAIL) and the Town Map to fly with it (FIELD_APP_TOWNMAP)
#define PAPERWHITE2_BAG_GIVE_PARAM 0x20000
#define PAPERWHITE2_MAIL_READ_PARAM 0x20000
#define PAPERWHITE2_TOWNMAP_FLY_PARAM 0x20000
#endif

// The results of an app: 4 opens nextApp, the others are event types for EventFieldAppCall_ConvAppResultToEventType
#define FIELD_APP_RESULT_NEXT 4

struct FieldAppCallWork {
    u16 code;
    u16 pad02;
    // The app open, the one before it, and the one to open next
    s32 appId;
    s32 prevAppId;
    s32 nextAppId;
    u32 result;
    GameEvent *event;
    FieldAppCallInput *input;
    // What the open app was started with
    void *appParam;
    FieldAppCallParam params;
    PlayerActionPerms perms;
    PlayerActionPossibilities action;
    // The party slot and the item to carry over from one app to the next
    u8 partySlot;
    u8 pad69;
    u16 item;
    u32 unk6C;
    // How the party screen or the mail screen was reached
    u32 subMode;
    BOOL unk74;
    u32 unk78;
#ifdef PAPERWHITE2
    // Paper White 2: the Pokémon that evolves next by the Link Cord, after the one it was used on, as a trade for
    // each other evolves both (Karrablast and Shelmet): its party slot and the species it evolves into, or 0
    u8 linkCordPartnerSlot;
    u16 linkCordPartnerSpecies;
    // Paper White 2: whether the party screen was opened to use an item from the C-Gear's Pocket page, whose apps go
    // back to the field where the bag's would go back to the bag
    u8 pocketItemUse;
#endif
};

// An app that the field app call can open: its proc, and how to start it, read what it left and free its param
typedef struct {
    s32 overlayId;
    const GameProcFunctions *functions;
    void *(*createParam)(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
    u32 (*getResult)(FieldAppCallWork *work, void *param);
    // Called in place of a proc, if functions is NULL
    void (*call)(FieldAppCallWork *work, s32 appParam);
    void (*freeParam)(void *param);
} FieldProcLink;

extern const FieldProcLink FIELD_PROC_LINK_LIST[FIELD_APP_MAX];

void *FieldAppCall_CreatePokeListParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetPokeListResult(FieldAppCallWork *work, void *param);
void *FieldAppCall_CreatePokedexParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetPokedexResult(FieldAppCallWork *work, void *param);
void *FieldAppCall_CreatePStatusParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetPStatusResult(FieldAppCallWork *work, void *param);
u32 FieldAppCall_GetBagMode(GameSystem *gsys);
void *FieldAppCall_CreateBagParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetBagResult(FieldAppCallWork *work, void *param);
void *FieldAppCall_CreateTrainerCardParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetTrainerCardResult(FieldAppCallWork *work, void *param);
void *FieldAppCall_CreateTownMapParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetTownMapResult(FieldAppCallWork *work, void *param);
void *FieldAppCall_CreateConfigParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetConfigResult(FieldAppCallWork *work, void *param);
void FieldAppCall_CallSave(FieldAppCallWork *work, s32 appParam);
void *FieldAppCall_CreateWifiNoteParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetWifiNoteResult(FieldAppCallWork *work, void *param);
void *FieldAppCall_CreateMailParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetMailResult(FieldAppCallWork *work, void *param);
void FieldAppCall_FreeMailParam(void *param);
void *script_evo(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetEvolutionDemoResult(FieldAppCallWork *work, void *param);
void *FieldAppCall_CreateBattleRecorderParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId,
                                             const void *prevParam);
u32 FieldAppCall_GetBattleRecorderResult(FieldAppCallWork *work, void *param);
void *FieldAppCall_CreateXtransceiverParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetXtransceiverResult(FieldAppCallWork *work, void *param);
void *FieldAppCall_CreateMedalBoxParam(FieldAppCallWork *work, s32 appParam, s32 prevAppId, const void *prevParam);
u32 FieldAppCall_GetMedalBoxResult(FieldAppCallWork *work, void *param);

GameEventReturnCode EventFieldAppCall_Callback(GameEvent *event, u32 *state, void *data);
GameEvent *EventFieldAppCall_Create(FieldAppCallInput *input, u16 code);
void EventFieldAppCall_ConvAppResultToEventType(u32 result, u32 *eventType);
void FieldAppCall_ClearBagFreeSpaceFilter(FieldAppCallWork *work);
void FieldAppCallParam_Init(FieldAppCallParam *param, FieldAppCallInput *input, FieldAppCallPredicate canRetry,
                            FieldAppCallPredicate callback1, FieldAppCallPredicate callback2, void *arg);
BOOL FieldAppCallParam_CanRetry(FieldAppCallParam *param);
BOOL FieldAppCallParam_RunCallback1(FieldAppCallParam *param);
BOOL FieldAppCallParam_RunCallback2(FieldAppCallParam *param);

#endif // POKEBW2_FIELD_APP_CALL_H
