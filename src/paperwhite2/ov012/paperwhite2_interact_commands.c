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
#include "field/scrcmd_msg.h"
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
// paperwhite2/interact_actions.h; docs/paperwhite2/design/pokemon-interaction.md). Three choices in a row over the
// player and the Pokémon (under them when the messages go at the top): Feed on the left, Battle in the middle, Interact
// on the right. A plain version, framed windows of the field's message BG, to be redrawn with the user's hexagons: a
// choice the script doesn't offer isn't shown, and with one alone it is chosen at once. Feed and Interact open a list
// in their place (the berries, or the entries the script added), the other choices taken down meanwhile

// The choices, left to right
enum {
    BUTTON_FEED,
    BUTTON_BATTLE,
    BUTTON_INTERACT,
    BUTTON_COUNT,
};

#define CURSOR_NONE 0xff

// The buttons' and the lists' insides, in tiles (their frames are a tile around them)
#define BUTTON_WIDTH 4
#define BUTTON_HEIGHT 2
#define PANEL_WIDTH 13
#define PANEL_HEIGHT 6
#define PANEL_ROW_HEIGHT 16
#define FEED_PANEL_X 1
#define INTERACT_PANEL_X 18

// The Interact list's most entries
#define ENTRY_MAX 12

// The text's colours on the menu palette: a choice, and the one under the cursor
#define COLOR_NORMAL PRINT_COLOR(1, 2, 15)
#define COLOR_SELECTED PRINT_COLOR(3, 4, 15)

// The frames the last bubble frame stays before the bubble goes
#define EMOTE_END_FRAMES 16

// Where the menu goes: over the pair, or under it when the script's messages go at the top (GetPlace)
enum {
    PLACE_ABOVE,
    PLACE_BELOW,
};

// Each button's inside, by the menu's place: its column and row in tiles (the camera keeps the player at the screen's
// middle)
typedef struct {
    u8 x;
    u8 y;
} ButtonPlace;

static const ButtonPlace sButtonPlaces[2][BUTTON_COUNT] = {
    { { 8, 8 }, { 14, 5 }, { 20, 8 } },
    { { 8, 13 }, { 14, 15 }, { 20, 13 } },
};

static const u16 sButtonTexts[BUTTON_COUNT] = {
    Startmenu_Text_InteractFeed,
    Startmenu_Text_InteractBattle,
    Startmenu_Text_InteractInteract,
};

// The keys that move the cursor to each button, by the menu's place: Battle is the one toward the pair's other side
static const u16 sButtonKeys[2][BUTTON_COUNT] = {
    { PAD_KEY_LEFT, PAD_KEY_UP, PAD_KEY_RIGHT },
    { PAD_KEY_LEFT, PAD_KEY_DOWN, PAD_KEY_RIGHT },
};

// The lists in the buttons' places
enum {
    PANEL_NONE,
    PANEL_BERRIES,
    PANEL_ENTRIES,
};

typedef struct {
    u16 message;
    u16 value;
} InteractEntry;

typedef struct {
    FieldMsgBG *msgBG;
    MsgData *msgData;
    WordSet *wordSet;
    StrBuf *strbuf;
    StrBuf *expandBuf;
    BagSave *bag;
    GameData *gameData;
    FieldScriptEnv *env;
    MoneyWin *buttons[BUTTON_COUNT];
    MoneyWin *panel;
    u16 *result;
    // The species the menu is for (MENU_SPECIES), for the C-Gear's berry page
    u16 species;
    u8 place;
    u8 mask;
    u8 cursor;
    u8 panelKind;
    // The row shown: an index of the Berries pocket, or of the entries
    u16 row;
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
static u16 sEntryChosen;
static s32 sScore;
// The Interact list's entries, each a message of the script's text and the value it gives, which the script adds
// (LIST_ADD) before choosing
static InteractEntry sEntries[ENTRY_MAX];
static u8 sEntryCount;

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

// Whether a choice is offered: the script's mask, Feed only with berries and Interact only with entries
static BOOL IsOffered(InteractMenu *menu, u32 button) {
    static const u8 masks[BUTTON_COUNT] = { INTERACT_MASK_FEED, INTERACT_MASK_BATTLE, INTERACT_MASK_INTERACT };

    if (!(menu->mask & masks[button])) {
        return FALSE;
    }
    if (button == BUTTON_FEED) {
        return CountBerries(menu->bag) != 0;
    }
    if (button == BUTTON_INTERACT) {
        return sEntryCount != 0;
    }
    return TRUE;
}

// The only choice offered, or CURSOR_NONE for none or several
static u32 GetOnlyChoice(InteractMenu *menu) {
    u32 only = CURSOR_NONE;
    u32 i;

    for (i = 0; i < BUTTON_COUNT; i++) {
        if (IsOffered(menu, i)) {
            if (only != CURSOR_NONE) {
                return CURSOR_NONE;
            }
            only = i;
        }
    }
    return only;
}

static void DrawButton(InteractMenu *menu, u32 button) {
    MoneyWin *window = menu->buttons[button];

    if (window == NULL) {
        return;
    }
    MsgBGPrinter_ClearMsgWin(window);
    GFL_MsgDataLoadStrbuf(menu->msgData, sButtonTexts[button], menu->strbuf);
    MsgBGPrinter_MsgWinPrintStrColorFont(window, 0, 0, menu->strbuf,
                                         button == menu->cursor ? COLOR_SELECTED : COLOR_NORMAL,
                                         MsgBGPrinter_GetFont(menu->msgBG));
}

static void CreateButton(InteractMenu *menu, u32 button) {
    const ButtonPlace *place = &sButtonPlaces[menu->place][button];

    if (menu->buttons[button] != NULL || !IsOffered(menu, button)) {
        return;
    }
    menu->buttons[button] =
        FieldMsgBG_CreateMoneyWin(menu->msgBG, menu->msgData, place->x, place->y, BUTTON_WIDTH, BUTTON_HEIGHT);
    DrawButton(menu, button);
}

// The buttons taken down while a bubble or a list shows, and put back after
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

    if (sMenu == NULL || sMenu->panel != NULL) {
        return;
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        CreateButton(sMenu, i);
    }
}

// Out of the way of the script's messages, whose place each message command names (scrcmd_msg.c): the top or the
// bottom, or AUTO, which follows the last message, and a balloon's AUTO, at the top when its actor stands north of the
// player (ActorMsgWin_CalcWinPosAuto). So the menu follows the script's last message (none yet is the bottom, as
// SystemMsgWin_Open takes it), or with INTERACT_MENU_LIKE_TALK the balloon's rule for the actor; INTERACT_MENU_BELOW
// and INTERACT_MENU_ABOVE force a place
static u32 GetPlace(FieldScriptEnv *env, u32 actorId, u32 mask) {
    MMSys *mmSys;
    FieldActor *actor;
    VecFx32 pos;
    u32 msgPos;

    if (mask & INTERACT_MENU_BELOW) {
        return PLACE_BELOW;
    }
    if (mask & INTERACT_MENU_ABOVE) {
        return PLACE_ABOVE;
    }
    if (mask & INTERACT_MENU_LIKE_TALK) {
        mmSys = GetScrEnvActorSys(env);
        actor = FindFieldActor(mmSys, actorId);
        if (actor == NULL) {
            return PLACE_ABOVE;
        }
        CopyActorWPos(actor, &pos);
        msgPos = ActorMsgWin_CalcWinPosAuto(FindFieldActor(mmSys, ACTOR_UID_PLAYER), &pos);
    } else {
        msgPos = ActorMsgWin_GetPosActual(env);
    }
    switch (msgPos) {
    case MSG_WIN_POS_TOP:
    case MSG_WIN_POS_TOP_LEFT:
    case MSG_WIN_POS_TOP_RIGHT:
        return PLACE_BELOW;
    default:
        return PLACE_ABOVE;
    }
}

static void OpenMenu(FieldScriptEnv *env, u32 actorId, u32 mask) {
    Field *field = GetField(env);
    HeapID heapId = Field_GetHeapID(field);
    InteractMenu *menu;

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
    menu->env = env;
    menu->place = GetPlace(env, actorId, mask);
    menu->mask = mask;
    menu->cursor = CURSOR_NONE;
    sMenu = menu;
    ShowButtons();
}

static void ClosePanel(InteractMenu *menu) {
    if (menu->panel != NULL) {
        if (menu->panelKind == PANEL_BERRIES) {
            PaperWhite2_CGearBerry_Hide();
        }
        MsgBGPrinter_DeleteMsgWin(menu->panel);
        menu->panel = NULL;
        menu->panelKind = PANEL_NONE;
        ShowButtons();
    }
}

static void CloseMenu(void) {
    InteractMenu *menu = sMenu;

    if (menu == NULL) {
        return;
    }
    if (menu->panel != NULL) {
        if (menu->panelKind == PANEL_BERRIES) {
            PaperWhite2_CGearBerry_Hide();
        }
        MsgBGPrinter_DeleteMsgWin(menu->panel);
        menu->panel = NULL;
    }
    HideButtons();
    GFL_StrBufFree(menu->expandBuf);
    GFL_StrBufFree(menu->strbuf);
    GFL_WordSetSystemFree(menu->wordSet);
    MsgBGPrinter_DeleteMsgData(menu->msgData);
    GFL_HeapFree(menu);
    sMenu = NULL;
    sEntryCount = 0;
}

static void PrintRow(InteractMenu *menu, StrBuf *text, u32 row, u16 color) {
    MsgBGPrinter_MsgWinPrintStrColorFont(menu->panel, 0, row * PANEL_ROW_HEIGHT, text, color,
                                         MsgBGPrinter_GetFont(menu->msgBG));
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
    PrintRow(menu, menu->expandBuf, row, color);
}

// One row of the Interact list: an entry's message of the script's text, with the script's words, after its arrow on
// the rows above and below
static void PrintEntryRow(InteractMenu *menu, u32 index, u32 arrow, u32 row, u16 color) {
    ScriptWork *work = FieldScriptEnv_GetScriptWork(menu->env);
    StrBuf *entry;

    if (index >= sEntryCount) {
        return;
    }
    GFL_MsgDataLoadStrbuf(GetFieldScriptMsgData(menu->env), sEntries[index].message, menu->strbuf);
    entry = GFL_StrBufCreate(64, Field_GetHeapID(GetField(menu->env)));
    GFL_WordSetFormatStrbuf(ScriptWork_GetWordSet(work), entry, menu->strbuf);
    GFL_WordSetLoadStr(menu->wordSet, 0, GFL_StrBufGetStringPtr(entry));
    GFL_StrBufFree(entry);
    GFL_MsgDataLoadStrbuf(menu->msgData, arrow, menu->strbuf);
    GFL_WordSetFormatStrbuf(menu->wordSet, menu->expandBuf, menu->strbuf);
    PrintRow(menu, menu->expandBuf, row, color);
}

static void DrawPanel(InteractMenu *menu) {
    MsgBGPrinter_ClearMsgWin(menu->panel);
    if (menu->panelKind == PANEL_BERRIES) {
        PaperWhite2_CGearBerry_Show(GetBerry(menu->bag, menu->row, NULL), menu->species);
        if (menu->row > 0) {
            PrintBerryRow(menu, menu->row - 1, Startmenu_Text_InteractBerryAbove, 0, COLOR_NORMAL);
        }
        PrintBerryRow(menu, menu->row, Startmenu_Text_InteractBerry, 1, COLOR_SELECTED);
        PrintBerryRow(menu, menu->row + 1, Startmenu_Text_InteractBerryBelow, 2, COLOR_NORMAL);
    } else {
        if (menu->row > 0) {
            PrintEntryRow(menu, menu->row - 1, Startmenu_Text_InteractEntryAbove, 0, COLOR_NORMAL);
        }
        PrintEntryRow(menu, menu->row, Startmenu_Text_InteractEntry, 1, COLOR_SELECTED);
        PrintEntryRow(menu, menu->row + 1, Startmenu_Text_InteractEntryBelow, 2, COLOR_NORMAL);
    }
}

// A list in the place of its button: the berries, on the berry fed last if the bag still has it, or the entries
static void OpenPanel(InteractMenu *menu, u32 kind) {
    u32 button = kind == PANEL_BERRIES ? BUTTON_FEED : BUTTON_INTERACT;
    const ButtonPlace *place = &sButtonPlaces[menu->place][button];
    u32 last, i, item, y;

    menu->row = 0;
    if (kind == PANEL_BERRIES) {
        last = PaperWhite2_Interact_GetLastBerry(menu->gameData);
        for (i = 0; (item = GetBerry(menu->bag, i, NULL)) != ITEM_NONE; i++) {
            if (item == last) {
                menu->row = i;
                break;
            }
        }
    }
    HideButtons();
    y = place->y > 2 ? place->y - 2 : 1;
    menu->panelKind = kind;
    menu->panel =
        FieldMsgBG_CreateMoneyWin(menu->msgBG, menu->msgData, kind == PANEL_BERRIES ? FEED_PANEL_X : INTERACT_PANEL_X,
                                  y, PANEL_WIDTH, PANEL_HEIGHT);
    DrawPanel(menu);
}

static u32 CountRows(InteractMenu *menu) {
    return menu->panelKind == PANEL_BERRIES ? CountBerries(menu->bag) : sEntryCount;
}

// The list's input: TRUE once a row is chosen (the berry in sBerryFed, the entry's value in sEntryChosen), or with B
// when the list is the menu's only choice (the result then Run)
static BOOL UpdatePanel(InteractMenu *menu, u32 typed, u32 pressed) {
    if (pressed & PAD_BUTTON_A) {
        if (menu->panelKind == PANEL_BERRIES) {
            sBerryFed = GetBerry(menu->bag, menu->row, NULL);
            PaperWhite2_Interact_SetLastBerry(menu->gameData, sBerryFed);
            *menu->result = INTERACT_CHOICE_FEED;
        } else {
            sEntryChosen = sEntries[menu->row].value;
            *menu->result = INTERACT_CHOICE_INTERACT;
        }
        GFL_SndSEPlay(SEQ_SE_DECIDE1);
        ClosePanel(menu);
        return TRUE;
    }
    if (pressed & PAD_BUTTON_B) {
        GFL_SndSEPlay(SEQ_SE_CANCEL1);
        ClosePanel(menu);
        if (GetOnlyChoice(menu) != CURSOR_NONE) {
            *menu->result = INTERACT_CHOICE_RUN;
            return TRUE;
        }
        return FALSE;
    }
    if ((typed & PAD_KEY_UP) && menu->row > 0) {
        menu->row--;
        GFL_SndSEPlay(SEQ_SE_SELECT1);
        DrawPanel(menu);
    } else if ((typed & PAD_KEY_DOWN) && menu->row + 1 < CountRows(menu)) {
        menu->row++;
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

// A choice made: Feed and Interact open their lists; Battle is the result. TRUE once the result is set
static BOOL Choose(InteractMenu *menu, u32 button) {
    if (button == BUTTON_FEED) {
        OpenPanel(menu, PANEL_BERRIES);
        return FALSE;
    }
    if (button == BUTTON_INTERACT) {
        OpenPanel(menu, PANEL_ENTRIES);
        return FALSE;
    }
    *menu->result = INTERACT_CHOICE_BATTLE;
    return TRUE;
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
        return UpdatePanel(menu, typed, pressed);
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        if ((pressed & sButtonKeys[menu->place][i]) && IsOffered(menu, i)) {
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
        GFL_SndSEPlay(SEQ_SE_DECIDE1);
        return Choose(menu, menu->cursor);
    }
    return FALSE;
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
        sMenu->env = env;
        // With one choice alone it is made at once: Battle's result, or its list open
        if (GetOnlyChoice(sMenu) != CURSOR_NONE && sMenu->panel == NULL && Choose(sMenu, GetOnlyChoice(sMenu))) {
            return FALSE;
        }
        VM_SetNativeCallback(vm, WaitChoice);
        return TRUE;
    case INTERACT_ACTION_MENU_CLOSE:
        CloseMenu();
        *result = TRUE;
        return FALSE;
    case INTERACT_ACTION_GET_BERRY:
        *result = sBerryFed;
        return FALSE;
    case INTERACT_ACTION_GET_ENTRY:
        *result = sEntryChosen;
        return FALSE;
    case INTERACT_ACTION_LIST_CLEAR:
        sEntryCount = 0;
        *result = 0;
        return FALSE;
    case INTERACT_ACTION_LIST_ADD:
        if (sEntryCount < ENTRY_MAX) {
            sEntries[sEntryCount].message = arg1;
            sEntries[sEntryCount].value = arg2;
            sEntryCount++;
        }
        // (Interact shows once it has an entry)
        ShowButtons();
        *result = sEntryCount;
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
