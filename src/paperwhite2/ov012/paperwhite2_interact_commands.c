#include "types.h"
#include "constants/bag.h"
#include "constants/items.h"
#include "constants/sound.h"
#include "constants/text_banks.h"
#include "field/field.h"
#include "field/field_actor.h"
#include "field/field_msgbg.h"
#include "field/field_player.h"
#include "field/field_script.h"
#include "gfl/heap.h"
#include "gfl/key.h"
#include "gfl/msg.h"
#include "gfl/sound.h"
#include "gfl/str.h"
#include "paperwhite2/cgear_berry.h"
#include "paperwhite2/following_effects.h"
#include "paperwhite2/following_interaction.h"
#include "paperwhite2/interact.h"
#include "paperwhite2/interact_actions.h"
#include "save/bag.h"
#include "system/game_data.h"
#include "system/game_system.h"
#include "system/printsys.h"
#include "system/vm.h"
#include "system/wordset.h"
#include "text/system/startmenu.h"

// Paper White 2: the Pokémon interaction menu's script command (include/paperwhite2/interact.h, the actions in
// paperwhite2/interact_actions.h; docs/paperwhite2/design/pokemon-interaction.md). A first, plain version: the four
// choices are framed windows of the field's message BG around the player and the Pokémon, and the berry list one
// more in the place of Feed's, to be redrawn later with the user's art

// The choices, the plus's up, left, right and down
enum {
    BUTTON_BATTLE,
    BUTTON_FEED,
    BUTTON_PET,
    BUTTON_TALK,
    BUTTON_COUNT,
};

#define CURSOR_NONE 0xff

// The buttons' and the berry list's insides, in tiles (their frames are a tile around them)
#define BUTTON_WIDTH 4
#define BUTTON_HEIGHT 2
#define PANEL_X 1
#define PANEL_WIDTH 13
#define PANEL_HEIGHT 6
#define PANEL_ROW_HEIGHT 16

// The text's colours on the menu palette: a choice, the one under the cursor, and one greyed
#define COLOR_NORMAL PRINT_COLOR(1, 2, 15)
#define COLOR_SELECTED PRINT_COLOR(3, 4, 15)
#define COLOR_GREYED PRINT_COLOR(2, 15, 15)

// The frames the last bubble frame stays before the bubble goes
#define EMOTE_END_FRAMES 16

// Each button's inside, by where the Pokémon stands from the player (the layouts), on the assumption that the
// camera keeps the player at the screen's middle: its column and row in tiles
typedef struct {
    u8 x;
    u8 y;
} ButtonPlace;

enum {
    SIDE_RIGHT,
    SIDE_LEFT,
    SIDE_UP,
    SIDE_DOWN,
    SIDE_COUNT,
};

static const ButtonPlace sButtonPlaces[SIDE_COUNT][BUTTON_COUNT] = {
    { { 15, 6 }, { 10, 10 }, { 20, 10 }, { 15, 14 } },
    { { 13, 6 }, { 7, 10 }, { 18, 10 }, { 13, 14 } },
    { { 14, 2 }, { 9, 9 }, { 19, 9 }, { 14, 14 } },
    { { 14, 6 }, { 9, 11 }, { 19, 11 }, { 14, 16 } },
};

static const u16 sButtonTexts[BUTTON_COUNT] = {
    Startmenu_Text_InteractBattle,
    Startmenu_Text_InteractFeed,
    Startmenu_Text_InteractPet,
    Startmenu_Text_InteractTalk,
};

// The keys that move the cursor to each button
static const u16 sButtonKeys[BUTTON_COUNT] = { PAD_KEY_UP, PAD_KEY_LEFT, PAD_KEY_RIGHT, PAD_KEY_DOWN };

typedef struct {
    FieldMsgBG *msgBG;
    MsgData *msgData;
    WordSet *wordSet;
    StrBuf *strbuf;
    StrBuf *expandBuf;
    BagSave *bag;
    GameData *gameData;
    MoneyWin *buttons[BUTTON_COUNT];
    MoneyWin *panel;
    u16 *result;
    // The species the menu is for (MENU_SPECIES), for the C-Gear's berry page
    u16 species;
    u8 side;
    u8 mask;
    u8 cursor;
    // The berry shown, an index of the Berries pocket
    u16 berry;
} InteractMenu;

typedef struct {
    FieldActor *actor;
    FollowingBubble bubble;
    u32 index;
    u32 age;
} InteractEmote;

static InteractMenu *sMenu;
static InteractEmote sEmote;
static u16 sBerryFed;
static s32 sScore;

static Field *GetField(FieldScriptEnv *env) {
    return GSYS_GetField(FieldScriptEnv_GetGameSystem(env));
}

// The Berries pocket's item at an index, ITEM_NONE past its end
static u32 GetBerry(BagSave *bag, u32 index, u32 *count) {
    BagItem *slot = BagSave_GetItemIndexHandle(bag, BAG_POCKET_BERRIES, index);

    if (slot == NULL || slot->item == ITEM_NONE || slot->count == 0) {
        return ITEM_NONE;
    }
    if (count != NULL) {
        *count = slot->count;
    }
    return slot->item;
}

static u32 CountBerries(BagSave *bag) {
    u32 count = 0;

    while (GetBerry(bag, count, NULL) != ITEM_NONE) {
        count++;
    }
    return count;
}

static BOOL IsOffered(InteractMenu *menu, u32 button) {
    if (!(menu->mask & (1 << button))) {
        return FALSE;
    }
    return button != BUTTON_FEED || CountBerries(menu->bag) != 0;
}

static void DrawButton(InteractMenu *menu, u32 button) {
    MoneyWin *window = menu->buttons[button];
    u16 color;

    if (window == NULL) {
        return;
    }
    if (!IsOffered(menu, button)) {
        color = COLOR_GREYED;
    } else if (button == menu->cursor) {
        color = COLOR_SELECTED;
    } else {
        color = COLOR_NORMAL;
    }
    MsgBGPrinter_ClearMsgWin(window);
    GFL_MsgDataLoadStrbuf(menu->msgData, sButtonTexts[button], menu->strbuf);
    MsgBGPrinter_MsgWinPrintStrColorFont(window, 0, 0, menu->strbuf, color, MsgBGPrinter_GetFont(menu->msgBG));
}

static void CreateButton(InteractMenu *menu, u32 button) {
    const ButtonPlace *place = &sButtonPlaces[menu->side][button];

    menu->buttons[button] =
        FieldMsgBG_CreateMoneyWin(menu->msgBG, menu->msgData, place->x, place->y, BUTTON_WIDTH, BUTTON_HEIGHT);
    DrawButton(menu, button);
}

// Which side of the player the actor stands on
static u32 GetSide(Field *field, FieldActor *actor) {
    FieldActor *player = FieldPlayer_GetActor(Field_GetPlayer(field));
    s32 dx, dz;

    if (actor == NULL || player == NULL) {
        return SIDE_UP;
    }
    dx = GetGPosX(actor) - GetGPosX(player);
    dz = GetGPosZ(actor) - GetGPosZ(player);
    if (dx > 0) {
        return SIDE_RIGHT;
    }
    if (dx < 0) {
        return SIDE_LEFT;
    }
    return dz > 0 ? SIDE_DOWN : SIDE_UP;
}

static void OpenMenu(FieldScriptEnv *env, u32 actorId, u32 mask) {
    Field *field = GetField(env);
    HeapID heapId = Field_GetHeapID(field);
    InteractMenu *menu;
    u32 i;

    if (sMenu != NULL) {
        return;
    }
    menu = GFL_HeapAllocate(heapId, sizeof(InteractMenu), TRUE, "paperwhite2_interact_commands.c", __LINE__);
    menu->msgBG = Field_GetMsgBGSys(field);
    menu->msgData = MsgBGPrinter_CreateMsgData(menu->msgBG, TEXT_BANK_STARTMENU);
    menu->wordSet = GFL_WordSetSystemCreateDefault(heapId);
    menu->strbuf = GFL_StrBufCreate(64, heapId);
    menu->expandBuf = GFL_StrBufCreate(64, heapId);
    menu->gameData = FieldScriptEnv_GetGameData(env);
    menu->bag = GameData_GetBag(menu->gameData);
    menu->side = GetSide(field, FindFieldActor(GetScrEnvActorSys(env), actorId));
    menu->mask = mask;
    menu->cursor = CURSOR_NONE;
    for (i = 0; i < BUTTON_COUNT; i++) {
        CreateButton(menu, i);
    }
    sMenu = menu;
}

static void ClosePanel(InteractMenu *menu) {
    if (menu->panel != NULL) {
        PaperWhite2_CGearBerry_Hide();
        MsgBGPrinter_DeleteMsgWin(menu->panel);
        menu->panel = NULL;
        CreateButton(menu, BUTTON_FEED);
    }
}

static void CloseMenu(void) {
    InteractMenu *menu = sMenu;
    u32 i;

    if (menu == NULL) {
        return;
    }
    if (menu->panel != NULL) {
        PaperWhite2_CGearBerry_Hide();
        MsgBGPrinter_DeleteMsgWin(menu->panel);
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        if (menu->buttons[i] != NULL) {
            MsgBGPrinter_DeleteMsgWin(menu->buttons[i]);
        }
    }
    GFL_StrBufFree(menu->expandBuf);
    GFL_StrBufFree(menu->strbuf);
    GFL_WordSetSystemFree(menu->wordSet);
    MsgBGPrinter_DeleteMsgData(menu->msgData);
    GFL_HeapFree(menu);
    sMenu = NULL;
}

// One row of the berry list: a berry's name, with its count on the middle row
static void PrintBerryRow(InteractMenu *menu, u32 index, u32 text, u32 row, u16 color) {
    u32 count;
    u32 item = GetBerry(menu->bag, index, &count);

    if (item == ITEM_NONE) {
        return;
    }
    loadItemNameToStrbuf(menu->wordSet, 0, item);
    WordSetNumber(menu->wordSet, 1, count, 3, 0, TRUE);
    GFL_MsgDataLoadStrbuf(menu->msgData, text, menu->strbuf);
    GFL_WordSetFormatStrbuf(menu->wordSet, menu->expandBuf, menu->strbuf);
    MsgBGPrinter_MsgWinPrintStrColorFont(menu->panel, 0, row * PANEL_ROW_HEIGHT, menu->expandBuf, color,
                                         MsgBGPrinter_GetFont(menu->msgBG));
}

static void DrawPanel(InteractMenu *menu) {
    PaperWhite2_CGearBerry_Show(GetBerry(menu->bag, menu->berry, NULL), menu->species);
    MsgBGPrinter_ClearMsgWin(menu->panel);
    if (menu->berry > 0) {
        PrintBerryRow(menu, menu->berry - 1, Startmenu_Text_InteractBerryAbove, 0, COLOR_NORMAL);
    }
    PrintBerryRow(menu, menu->berry, Startmenu_Text_InteractBerry, 1, COLOR_SELECTED);
    PrintBerryRow(menu, menu->berry + 1, Startmenu_Text_InteractBerryBelow, 2, COLOR_NORMAL);
}

// The berry list in Feed's place, on the berry fed last if the bag still has it
static void OpenPanel(InteractMenu *menu) {
    const ButtonPlace *place = &sButtonPlaces[menu->side][BUTTON_FEED];
    u32 last = PaperWhite2_Interact_GetLastBerry(menu->gameData);
    u32 i, item, y;

    menu->berry = 0;
    for (i = 0; (item = GetBerry(menu->bag, i, NULL)) != ITEM_NONE; i++) {
        if (item == last) {
            menu->berry = i;
            break;
        }
    }
    MsgBGPrinter_DeleteMsgWin(menu->buttons[BUTTON_FEED]);
    menu->buttons[BUTTON_FEED] = NULL;
    y = place->y > 2 ? place->y - 2 : 1;
    menu->panel = FieldMsgBG_CreateMoneyWin(menu->msgBG, menu->msgData, PANEL_X, y, PANEL_WIDTH, PANEL_HEIGHT);
    DrawPanel(menu);
}

// The berry list's input: TRUE once a berry is fed (its item in sBerryFed)
static BOOL UpdatePanel(InteractMenu *menu, u32 typed, u32 pressed) {
    if (pressed & PAD_BUTTON_A) {
        sBerryFed = GetBerry(menu->bag, menu->berry, NULL);
        PaperWhite2_Interact_SetLastBerry(menu->gameData, sBerryFed);
        GFL_SndSEPlay(SEQ_SE_DECIDE1);
        ClosePanel(menu);
        return TRUE;
    }
    if (pressed & PAD_BUTTON_B) {
        GFL_SndSEPlay(SEQ_SE_CANCEL1);
        ClosePanel(menu);
        return FALSE;
    }
    if ((typed & PAD_KEY_UP) && menu->berry > 0) {
        menu->berry--;
        GFL_SndSEPlay(SEQ_SE_SELECT1);
        DrawPanel(menu);
    } else if ((typed & PAD_KEY_DOWN) && GetBerry(menu->bag, menu->berry + 1, NULL) != ITEM_NONE) {
        menu->berry++;
        GFL_SndSEPlay(SEQ_SE_SELECT1);
        DrawPanel(menu);
    }
    return FALSE;
}

static void MoveCursor(InteractMenu *menu, u32 button) {
    u32 old = menu->cursor;

    if (old == button) {
        return;
    }
    menu->cursor = button;
    GFL_SndSEPlay(SEQ_SE_SELECT1);
    if (old != CURSOR_NONE) {
        DrawButton(menu, old);
    }
    DrawButton(menu, button);
}

static BOOL WaitChoice(VM *vm, void *data) {
    InteractMenu *menu = sMenu;
    u32 pressed = GCTX_HIDGetPressedKeys();
    u32 typed = GCTX_HIDGetTypedKeys();
    u32 i;

    if (menu == NULL) {
        return TRUE;
    }
    if (menu->panel != NULL) {
        if (UpdatePanel(menu, typed, pressed)) {
            *menu->result = INTERACT_CHOICE_FEED;
            return TRUE;
        }
        return FALSE;
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        if (pressed & sButtonKeys[i]) {
            MoveCursor(menu, i);
            return FALSE;
        }
    }
    if (pressed & PAD_BUTTON_B) {
        GFL_SndSEPlay(SEQ_SE_CANCEL1);
        *menu->result = INTERACT_CHOICE_RUN;
        return TRUE;
    }
    if ((pressed & PAD_BUTTON_A) && menu->cursor != CURSOR_NONE) {
        if (!IsOffered(menu, menu->cursor)) {
            GFL_SndSEPlay(SEQ_SE_BEEP);
            return FALSE;
        }
        if (menu->cursor == BUTTON_FEED) {
            GFL_SndSEPlay(SEQ_SE_DECIDE1);
            OpenPanel(menu);
            return FALSE;
        }
        GFL_SndSEPlay(SEQ_SE_DECIDE1);
        *menu->result = menu->cursor;
        return TRUE;
    }
    return FALSE;
}

// The buttons taken down while a bubble shows, since Battle's stands where the bubble does, and put back after
static void HideButtons(void) {
    u32 i;

    if (sMenu == NULL) {
        return;
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        if (sMenu->buttons[i] != NULL) {
            MsgBGPrinter_DeleteMsgWin(sMenu->buttons[i]);
            sMenu->buttons[i] = NULL;
        }
    }
}

static void ShowButtons(void) {
    u32 i;

    if (sMenu == NULL) {
        return;
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        if (sMenu->buttons[i] == NULL) {
            CreateButton(sMenu, i);
        }
    }
}

static BOOL WaitEmote(VM *vm, void *data) {
    if (sEmote.index < FOLLOWING_BUBBLE_STEPS) {
        FollowingEffects_EmoteFrame(sEmote.actor, sEmote.bubble.frames[sEmote.index]);
        if (++sEmote.age >= sEmote.bubble.durations[sEmote.index]) {
            sEmote.age = 0;
            sEmote.index++;
        }
        return FALSE;
    }
    if (++sEmote.age < EMOTE_END_FRAMES) {
        return FALSE;
    }
    FollowingEffects_EmoteEnd();
    ShowButtons();
    return TRUE;
}

static BOOL StartEmote(FieldScriptEnv *env, u32 actorId, u32 bubble) {
    MMSys *system = GetScrEnvActorSys(env);
    FieldActor *actor = FindFieldActor(system, actorId);

    if (actor == NULL || !FollowingTalk_GetBubble(system, bubble, &sEmote.bubble) ||
        !FollowingEffects_EmoteBegin(actor, sEmote.bubble.emote)) {
        return FALSE;
    }
    sEmote.actor = actor;
    sEmote.index = 0;
    sEmote.age = 0;
    HideButtons();
    return TRUE;
}

// The ID of the actor in front of the player, or 0xffff
static u32 GetActorInFront(FieldScriptEnv *env) {
    FieldActor *actor = FieldPlayer_GetActorInFront(Field_GetPlayer(GetField(env)));

    return actor != NULL ? GetActorUID(actor) : 0xffff;
}

static u16 ToValue(s32 value) {
    return INTERACT_VALUE_ZERO + value;
}

BOOL Scrcmd_PaperWhite2_Interact(VM *vm, FieldScriptEnv *env) {
    u16 action = ScriptReadAny(vm, env);
    u16 arg1 = ScriptReadAny(vm, env);
    u16 arg2 = ScriptReadAny(vm, env);
    u16 *result = ScriptReadVar(vm, env);
    u32 tier;

    switch (action) {
    case INTERACT_ACTION_MENU_OPEN:
        OpenMenu(env, arg1, arg2);
        *result = TRUE;
        return FALSE;
    case INTERACT_ACTION_MENU_CHOOSE:
        if (sMenu == NULL) {
            *result = INTERACT_CHOICE_RUN;
            return FALSE;
        }
        sMenu->result = result;
        VM_SetNativeCallback(vm, WaitChoice);
        return TRUE;
    case INTERACT_ACTION_MENU_CLOSE:
        CloseMenu();
        *result = TRUE;
        return FALSE;
    case INTERACT_ACTION_GET_BERRY:
        *result = sBerryFed;
        return FALSE;
    case INTERACT_ACTION_BERRY_REACTION:
        *result = PaperWhite2_Interact_BerryReaction(arg1, arg2, &sScore);
        // A berry it likes or dislikes tells the player its flavours, for the Pokédex (paperwhite2/interact.h)
        if (*result != INTERACT_REACTION_NEUTRAL) {
            PaperWhite2_Interact_LearnFlavours(FieldScriptEnv_GetGameData(env), arg1);
        }
        return FALSE;
    case INTERACT_ACTION_GET_SCORE:
        *result = ToValue(sScore);
        return FALSE;
    case INTERACT_ACTION_GET_MOOD:
        *result = ToValue(PaperWhite2_Interact_GetMood(arg1));
        return FALSE;
    case INTERACT_ACTION_ADD_MOOD:
        *result = ToValue(PaperWhite2_Interact_AddMood(arg1, (s16)arg2));
        return FALSE;
    case INTERACT_ACTION_FEED_MOOD:
        tier = arg2;
        *result = ToValue(PaperWhite2_Interact_AddMood(arg1, PaperWhite2_Interact_TierMood(tier)));
        return FALSE;
    case INTERACT_ACTION_GET_MARKS:
        *result = PaperWhite2_Interact_GetMarks(arg1);
        return FALSE;
    case INTERACT_ACTION_SET_MARK:
        PaperWhite2_Interact_SetMarks(arg1, PaperWhite2_Interact_GetMarks(arg1) | arg2);
        *result = PaperWhite2_Interact_GetMarks(arg1);
        return FALSE;
    case INTERACT_ACTION_CLEAR_MARK:
        PaperWhite2_Interact_SetMarks(arg1, PaperWhite2_Interact_GetMarks(arg1) & ~arg2);
        *result = PaperWhite2_Interact_GetMarks(arg1);
        return FALSE;
    case INTERACT_ACTION_EMOTE:
        if (!StartEmote(env, arg1, arg2)) {
            *result = FALSE;
            return FALSE;
        }
        *result = TRUE;
        VM_SetNativeCallback(vm, WaitEmote);
        return TRUE;
    case INTERACT_ACTION_ACTOR_IN_FRONT:
        *result = GetActorInFront(env);
        return FALSE;
    case INTERACT_ACTION_MENU_SPECIES:
        if (sMenu != NULL) {
            sMenu->species = arg1;
        }
        *result = arg1;
        return FALSE;
    case INTERACT_ACTION_MENU_HIDE:
        HideButtons();
        *result = TRUE;
        return FALSE;
    case INTERACT_ACTION_MENU_SHOW:
        ShowButtons();
        *result = TRUE;
        return FALSE;
    case INTERACT_ACTION_SET_CATCH_BONUS:
        PaperWhite2_Interact_SetCatchBonus(arg1);
        *result = arg1;
        return FALSE;
    case INTERACT_ACTION_CATCH_BONUS_FROM_MOOD:
        *result = PaperWhite2_Interact_CatchBonusFromMood(arg1);
        return FALSE;
    }
    *result = 0;
    return FALSE;
}
