#include "types.h"
#include "constants/flags.h"
#include "constants/items.h"
#include "field/app_call.h"
#include "field/field.h"
#include "field/field_actor.h"
#include "field/field_menu.h"
#include "field/field_script_event.h"
#include "field/hidden_event.h"
#include "field/itemuse_event.h"
#include "field/player_action.h"
#include "field/player_state.h"
#include "field/subscreen.h"
#include "gfl/heap.h"
#include "gfl/std.h"
#include "paperwhite2/cgear_event.h"
#include "paperwhite2/cgear_focus.h"
#include "save/bag.h"
#include "save/event_work.h"
#include "system/game_data.h"
#include "system/game_event.h"
#include "system/game_system.h"

// Paper White 2: the C-Gear's markers open the field's apps. See include/paperwhite2/cgear_event.h

typedef struct {
    GameSystem *gsys;
    Field *field;
    u16 code;
    FieldAppCallInput input;
} CGearAppEvent;

// The field menu's script for an app's result 5
#define CGEAR_APP_RESULT_SCRIPT 0x2a01
// The Xtransceiver's field action, which PlayerActionPerms blocks where it can't be used (its registered use's,
// ShortcutMenu_GetActionFromKeyItem)
#define CGEAR_XTRANSCEIVER_ACTION 10

BOOL PaperWhite2_CGearEvent_CanOpen(GameSystem *gsys, s32 appId) {
    GameData *gameData = GSYS_GetGameData(gsys);
    EventWork *eventWork = GameData_GetEventWork(gameData);
    BagSave *bag = GameData_GetBag(gameData);
    u16 zoneId = PlayerState_GetZoneID(GSYS_GetPlayerState(gsys));

    switch (appId) {
    // The field menu's apps where the field menu has them here and now (its kind of menu, FieldMenu_GetMenuType):
    // the Pokédex once it is had, the party once there is a Pokémon, the bag but in the Black Tower and White
    // Treehollow, saving but in the Union Room, Royal Unova and while the season syncs, the trainer card and the
    // options always
    case FIELD_APP_POKEDEX:
        return FieldMenu_HasItem(gameData, zoneId, FIELD_MENU_ITEM_POKEDEX);
    case FIELD_APP_POKELIST:
        return FieldMenu_HasItem(gameData, zoneId, FIELD_MENU_ITEM_POKEMON);
    case FIELD_APP_BAG:
        return FieldMenu_HasItem(gameData, zoneId, FIELD_MENU_ITEM_BAG);
    case FIELD_APP_TRAINER_CARD:
        return FieldMenu_HasItem(gameData, zoneId, FIELD_MENU_ITEM_TRAINER_CARD);
    case FIELD_APP_CONFIG:
        return FieldMenu_HasItem(gameData, zoneId, FIELD_MENU_ITEM_OPTIONS);
    case FIELD_APP_SAVE:
        return FieldMenu_HasItem(gameData, zoneId, FIELD_MENU_ITEM_SAVE);
    // A party Pokémon's summary, from the C-Gear's Party page
    case FIELD_APP_POKESTATUS:
        return EventWork_FlagGet(eventWork, EVENT_FLAG_0x0961);
    // A species' Pokédex page, from the C-Gear's DexNav page
    case FIELD_APP_POKEDEX_INFO:
        return EventWork_FlagGet(eventWork, EVENT_FLAG_0x0962);
    // The Medal Box, from Home's green marker (the DexNav's until 2026-12-05: the DexNav is a page of its own)
    case FIELD_APP_MEDALBOX:
        return BagSave_GetItemCountByID(bag, ITEM_MEDAL_BOX, HEAPID_GAMEEVENT) != 0;
    case FIELD_APP_TOWNMAP:
        return BagSave_GetItemCountByID(bag, ITEM_TOWN_MAP, HEAPID_GAMEEVENT) != 0;
    // The Xtransceiver, from Home's side button (2026-12-07), where its registered use in the Y menu opens it: had (the
    // boy's or the girl's), not while the season syncs, and where its field action isn't blocked
    case FIELD_APP_XTRANSCEIVER: {
        PlayerActionPerms perms;

        if ((BagSave_GetItemCountByID(bag, ITEM_XTRANSCEIVER_MALE, HEAPID_GAMEEVENT) == 0 &&
             BagSave_GetItemCountByID(bag, ITEM_XTRANSCEIVER_FEMALE, HEAPID_GAMEEVENT) == 0) ||
            GameData_IsForceSeasonSync(gameData)) {
            return FALSE;
        }
        PlayerActionPerms_Create(&perms, gsys, GSYS_GetField(gsys));
        return !PlayerActionPerms_IsActionBlocked(&perms, CGEAR_XTRANSCEIVER_ACTION);
    }
    }
    return FALSE;
}

static GameEventReturnCode PaperWhite2_CGearEvent_Main(GameEvent *event, u32 *state, void *data) {
    CGearAppEvent *work = data;
    FieldAppCallInput *input = &work->input;
    PlayerActionPossibilities possibilities;
    HiddenEventArgs args;
    GameEvent *next;

    switch (*state) {
    case 0:
        // Saving dims the field and shows the arrow to the touch screen, as the field menu it opens from in the
        // original does (FieldMenu_Update)
        if (input->appId == FIELD_APP_SAVE) {
            FieldSubscreen_LoadBackdrop(Field_GetSubscreen(work->field), work->code);
        }
        GameEvent_ChainNext(event, EventFieldAppCall_Create(input, work->code));
        *state = 1;
        break;
    case 1:
        // The app call opened the field again
        work->field = GSYS_GetField(work->gsys);
        switch (input->eventType) {
        case 2:
            *state = 2;
            break;
        case 3:
            *state = 3;
            break;
        case 5:
            *state = 4;
            break;
        default:
            EnableAllActorsMovement(Field_GetActorSystem(work->field));
            // Closed as the field menu's apps return to the menu: the C-Gear's focus that opened it comes back
            // (paperwhite2/cgear_focus.h)
            if (input->eventType == 0) {
                PaperWhite2_CGearFocus_NoteAppCancelled();
            }
            // Saving's No changes the touch screen back to the C-Gear, the screen the report came from (report_event.c;
            // the field menu in the original, which showed for a moment); the field as a cancelled menu leaves it
            // (FieldMenu_RestoreSubscreenOnCancel), undoing the dimming done above, but for the X focus that comes
            // back, which keeps it (PaperWhite2_CGearFocus_KeepsBackdrop)
            if (input->appId == FIELD_APP_SAVE && input->eventType == 0 && !PaperWhite2_CGearFocus_KeepsBackdrop()) {
                FieldSubscreen_ResumeField(Field_GetSubscreen(work->field), work->code);
            }
            return GAMEEVENT_DONE;
        }
        break;
    case 2:
        // A field move chosen in the party
        EnableAllActorsMovement(Field_GetActorSystem(work->field));
        CalcPlayerActionPossibilities(work->field, &possibilities);
        HiddenEventArgs_Set(&args, input->partySlot, input->eventId, input->eventValue);
        next = CreateHMEvent(input->eventId, &args, &possibilities);
        if (next == NULL) {
            return GAMEEVENT_DONE;
        }
        GameEvent_Replace(event, next);
        break;
    case 3:
        // An item used from the bag
        EnableAllActorsMovement(Field_GetActorSystem(work->field));
        GameEvent_Replace(event, CallFieldCommonEventFunc(input->eventId, work->gsys, work->field));
        break;
    case 4:
        if (FieldSubscreen_IsReady(Field_GetSubscreen(work->field))) {
            EnableAllActorsMovement(Field_GetActorSystem(work->field));
            GameEvent_Replace(
                event, EventScriptCall_Create(work->gsys, CGEAR_APP_RESULT_SCRIPT, NULL, Field_GetHeapID(work->field)));
        }
        break;
    }
    return GAMEEVENT_CONTINUE;
}

GameEvent *PaperWhite2_CGearEvent_Create(GameSystem *gsys, Field *field, s32 appId) {
    return PaperWhite2_CGearEvent_CreateWithParam(gsys, field, appId, -1);
}

GameEvent *PaperWhite2_CGearEvent_CreateWithParam(GameSystem *gsys, Field *field, s32 appId, s32 appParam) {
    GameEvent *event = GameEvent_Create(gsys, NULL, PaperWhite2_CGearEvent_Main, sizeof(CGearAppEvent));
    CGearAppEvent *work = GameEvent_GetData(event);

    MI_CpuFill8(work, 0, sizeof(CGearAppEvent));
    work->gsys = gsys;
    work->field = field;
    work->code = Field_GetHeapID(field);
    work->input.gameSystem = gsys;
    work->input.field = field;
    work->input.parent = event;
    work->input.appId = appId;
    work->input.appParam = appParam;
    DisableAllActorsMovement(Field_GetActorSystem(field));
    return event;
}
