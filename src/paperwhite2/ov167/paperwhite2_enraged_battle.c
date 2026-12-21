#include "types.h"
#include "battle/btl_event.h"
#include "battle/btl_handler.h"
#include "battle/btl_main.h"
#include "battle/btl_server_flow.h"
#include "constants/battle.h"
#include "gfl/std.h"
#include "paperwhite2/enraged_battle.h"
#include "paperwhite2/interact.h"

// Paper White 2: an enraged wild Pokémon's battle (include/paperwhite2/enraged_battle.h)

// The battle's Pokémon IDs, 6 for each of 4 clients
#define BATTLE_MONS 24
// The event item's sub ID, beside the Entralink run's (0xff and 0xfe, paperwhite2_entralink_battle.c) and the field
// effects' (FIELD_CONDITION_*); and its priority, the last
#define ENRAGED_ITEM_SUB_ID 0xfd
#define ENRAGED_ITEM_PRIORITY 7

typedef struct {
    u8 stat;
    s8 change;
} EnragedStage;

static const EnragedStage sStages[] = ENRAGED_STAT_STAGES;

// The player's client, and the foes already raised (a bit each), so that one switched out and back in isn't again
static u8 sPlayerClient;
static u32 sRaised;

// A foe comes in for the first time: its stats rise
static void HandlerMemberIn(BattleEventItem *item, BtlServerFlow *flow, u8 monId, s32 *work) {
    u32 mon = BattleEventVar_GetValue(BATTLE_EVENT_VAR_MON);
    BattleHandlerStatChangeParam *param;
    u32 i;

    if (mon >= BATTLE_MONS || IsAllyClientID(GetClientIDFromMonID(mon), sPlayerClient) || (sRaised & (1 << mon))) {
        return;
    }
    sRaised |= 1 << mon;
    for (i = 0; i < NELEMS(sStages); i++) {
        param = BattleHandler_PushWork(flow, BATTLE_HANDLER_STAT_CHANGE, mon);
        param->stat = sStages[i].stat;
        param->change = sStages[i].change;
        param->count = 1;
        param->monIds[0] = mon;
        BattleHandler_PopWork(flow, param);
    }
}

static const BattleEventHandlerEntry sHandlers[] = {
    { BATTLE_EVENT_MEMBER_IN, HandlerMemberIn },
};

void PaperWhite2_EnragedBattle_Start(BtlServerFlow *flow) {
    sRaised = 0;
    if (!PaperWhite2_Interact_IsEnraged()) {
        return;
    }
    sPlayerClient = GetPlayerClientID(flow->mainModule);
    BattleEvent_AddItem(BATTLE_EVENT_FACTOR_FIELD, ENRAGED_ITEM_SUB_ID, ENRAGED_ITEM_PRIORITY, 0, 0, sHandlers,
                        NELEMS(sHandlers));
}
