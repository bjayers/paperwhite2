#include "types.h"
#include "app/event_pdc_return.h"
#include "constants/flags.h"
#include "constants/items.h"
#include "constants/pokemon.h"
#include "field/field_script.h"
#include "gfl/heap.h"
#include "gfl/overlay.h"
#include "paperwhite2/join.h"
#include "pml/item.h"
#include "pml/poke_party.h"
#include "save/bag.h"
#include "save/box.h"
#include "save/event_work.h"
#include "save/high_link.h"
#include "save/player_info.h"
#include "system/game_data.h"
#include "system/game_event.h"
#include "system/game_system.h"

// Paper White 2: a Pokémon joining from the field as a caught one, through the Entree Forest capture's return. See
// include/paperwhite2/join.h

// The overlay of the capture's return (event_pdc_return.c)
#define OVERLAY_PDC_RETURN OVERLAY_ID(330)
// The Pokémon the boxes hold, as GameData_AddBoxPkm counts them
#define BOX_CAPACITY 720
// The Shiny Charm's extra rolls of a PID, as a wild Pokémon's (FieldEncount_RollPID)
#define SHINY_CHARM_ROLLS 2
#ifdef PAPERWHITE2_DEBUG_MENU
// The debug menu's Always shiny: rolls until the PID is shiny, as the wild Pokémon's ALWAYS_SHINY_ROLLS
#define ALWAYS_SHINY_ROLLS 0x4000
#endif
// The work's ability that is the hidden one and the last that PML_GenPID takes (either of the first two, at random),
// and the last gender it takes (by the species' ratio)
#define ABILITY_HIDDEN 3
#define ABILITY_EITHER 2
#define GENDER_BY_RATIO 2

u32 PaperWhite2_Join_Where(GameData *gameData) {
    PokeParty *party = GameData_GetParty(gameData);

    if (PokeParty_GetPkmCount(party) < PokeParty_GetCapacity(party)) {
        return JOIN_PARTY;
    }
    if (howManyTotalPokesAreInBoxes(GameData_GetBoxSaveAccessor(gameData)) < BOX_CAPACITY) {
        return JOIN_BOX;
    }
    return JOIN_NONE;
}

// A new PID with the sex and ability asked for, its shininess as rare says: by chance, it is rolled as a wild
// Pokémon's is (FieldEncount_RollPID), again for the Shiny Charm and the Pass Power until one is shiny, and until it
// is under the debug menu's Always shiny
static u32 Join_RollPID(GameData *gameData, u32 trainerId, u16 species, u16 form, u32 sex, u32 ability, u32 rare) {
    u32 rolls = 1;
    u32 pid;
    u32 i;

    if (rare != PID_RARE_RANDOM) {
        return PML_GenPID(trainerId, species, form, sex, ability, rare);
    }
    if (BagSave_CheckAmount(GameData_GetBag(gameData), ITEM_SHINY_CHARM, 1, 4)) {
        rolls += SHINY_CHARM_ROLLS;
    }
    rolls = PassPower_ApplyLuckyShiny(rolls);
#ifdef PAPERWHITE2_DEBUG_MENU
    if (EventWork_FlagGet(GameData_GetEventWork(gameData), EVENT_FLAG_DEBUG_ALWAYS_SHINY)) {
        rolls = ALWAYS_SHINY_ROLLS;
    }
#endif
    for (i = 0; i < rolls; i++) {
        pid = PML_GenPID(trainerId, species, form, sex, ability, rare);
        if (PML_UtilPIDIsRare(trainerId, pid)) {
            break;
        }
    }
    return pid;
}

// The Pokémon of the script's work, as GameData_MakeBoxPkm makes a gift (scrcmd_pokemon.c), but with the PID given or
// rolled here; on the game event's heap, which outlasts the field. The capture's return gives it its met data and
// its trainer's name
static PartyPkm *Join_Make(FieldScriptEnv *env, BOOL fixedPid, u32 pid) {
    GameData *gameData = FieldScriptEnv_GetGameData(env);
    ScriptWork *work = FieldScriptEnv_GetScriptWork(env);
    u32 trainerId = getIDAsUInt(GetGameDataPlayerInfo(gameData));
    u16 species = *ScriptWork_GetWkAddr(work, gameData, JOIN_WORK_SPECIES);
    u16 form = *ScriptWork_GetWkAddr(work, gameData, JOIN_WORK_FORM);
    u16 ball = *ScriptWork_GetWkAddr(work, gameData, JOIN_WORK_BALL);
    u16 ability = *ScriptWork_GetWkAddr(work, gameData, JOIN_WORK_ABILITY);
    u16 sex = *ScriptWork_GetWkAddr(work, gameData, JOIN_WORK_GENDER);
    u16 rare = *ScriptWork_GetWkAddr(work, gameData, JOIN_WORK_SHINY);
    PartyPkm *pkm;

    if (!fixedPid) {
        pid = Join_RollPID(gameData, trainerId, species, form, sex > GENDER_BY_RATIO ? GENDER_BY_RATIO : sex,
                           ability > ABILITY_EITHER ? ABILITY_EITHER : ability,
                           rare > PID_RARE_RANDOM ? PID_RARE_RANDOM : rare);
    }
    pkm = PokeParty_NewPkm(species, *ScriptWork_GetWkAddr(work, gameData, JOIN_WORK_LEVEL), trainerId, PKM_IVS_RANDOM,
                           pid, HEAPID_GAMEEVENT);
    PokeParty_ChangeForme(pkm, form);
    PokeParty_SetParam(pkm, PKM_PARAM_ITEM, *ScriptWork_GetWkAddr(work, gameData, JOIN_WORK_ITEM));
    if (ability == ABILITY_HIDDEN) {
        PokeParty_SetHiddenAbil(pkm, species, form);
    }
    if (ball == ITEM_NONE) {
        ball = ITEM_POKE_BALL;
    }
    if (PML_ItemGetMonsBallID(ball) != 0) {
        PokeParty_SetParam(pkm, PKM_PARAM_POKEBALL, PML_ItemGetMonsBallID(ball));
    }
    PokeParty_RecalcStats(pkm);
    return pkm;
}

// The capture's return is over: the Pokémon was copied into the party or a box (its param is freed by the event)
static void Join_FreePkm(void *work) {
    EventPdcReturnParam *param = work;

    GFL_HeapFree(param->pkm);
}

u32 PaperWhite2_Join_Start(FieldScriptEnv *env, BOOL fixedPid, u32 pid) {
    GameSystem *gsys = FieldScriptEnv_GetGameSystem(env);
    GameData *gameData = FieldScriptEnv_GetGameData(env);
    u32 where = PaperWhite2_Join_Where(gameData);
    EventPdcReturnParam *param;

    if (where == JOIN_NONE) {
        return JOIN_NONE;
    }
    param = GFL_HeapAllocate(HEAPID_GAMEEVENT, sizeof(EventPdcReturnParam), TRUE, "paperwhite2_join.c", __LINE__);
    param->gameData = gameData;
    param->result = PDC_RESULT_CAUGHT;
    param->pkm = Join_Make(env, fixedPid, pid);
    ScriptWork_CallEvent(FieldScriptEnv_GetScriptWork(env),
                         EventFieldSubprocessTransition_CreateWithCallback(
                             gsys, GSYS_GetField(gsys), OVERLAY_PDC_RETURN, &EVENT_PDC_RETURN_PROC_FUNCTIONS, param,
                             Join_FreePkm, param));
    return where;
}
