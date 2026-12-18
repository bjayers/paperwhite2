#include "types.h"
#include "constants/arc.h"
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
#include "gfl/arc.h"
#include "gfl/arc_util.h"
#include "gfl/bg_sys.h"
#include "gfl/bmpwin.h"
#include "gfl/clact.h"
#include "gfl/heap.h"
#include "gfl/key.h"
#include "gfl/msg.h"
#include "gfl/sound.h"
#include "gfl/str.h"
#include "nitro/fx.h"
#include "nitro/gx.h"
#include "nitro/os.h"
#include "paperwhite2/cgear_berry.h"
#include "paperwhite2/following_effects.h"
#include "paperwhite2/following_interaction.h"
#include "paperwhite2/interact.h"
#include "paperwhite2/interact_actions.h"
#include "pml/item.h"
#include "save/bag.h"
#include "system/game_data.h"
#include "system/game_system.h"
#include "system/gf_font.h"
#include "system/printsys.h"
#include "system/vm.h"
#include "system/wordset.h"
#include "text/system/startmenu.h"

// Paper White 2: the Pokémon interaction menu's script command (include/paperwhite2/interact.h, the actions in
// paperwhite2/interact_actions.h; docs/paperwhite2/design/pokemon-interaction.md). Three hexagons in a row over the
// player and the Pokémon (under them when the messages go at the top): Feed on the left, Battle in the middle, Interact
// on the right, the user's art (res/paperwhite2/interact/menu.png) as sprites, the selected one flashing and then
// pulsing by its colours. A choice the script doesn't offer isn't shown, and with one alone it is chosen at once. Feed
// and Interact open a list beside the pair (the berries, or the entries the script added): the hexagon widened, its
// text on the message BG over it, the hexagons hidden meanwhile

// The choices, left to right
enum {
    BUTTON_FEED,
    BUTTON_BATTLE,
    BUTTON_INTERACT,
    BUTTON_COUNT,
};

#define CURSOR_NONE 0xff

// The art: the item graphics archive's last member (tools/paperwhite2/interact_menu_art.py), the hexagon's looks as
// palettes (its colours in 1 to ART_SLOTS, the icons' after them), the lists' text palette, then 32 by 32 pieces
enum {
    LOOK_STILL,
    LOOK_FLASH,
    LOOK_SELECTED_A,
    LOOK_SELECTED_B,
    LOOK_GREYED,
    LOOK_COUNT,
};

enum {
    PIECE_HEXAGON_TOP_LEFT,
    PIECE_HEXAGON_TOP_RIGHT,
    PIECE_HEXAGON_BOTTOM_LEFT,
    PIECE_HEXAGON_BOTTOM_RIGHT,
    PIECE_WIDE_END_TOP,
    PIECE_WIDE_END_BOTTOM,
    PIECE_WIDE_MIDDLE_TOP,
    PIECE_WIDE_MIDDLE_BOTTOM,
    PIECE_ICON_FEED,
    PIECE_ICON_BATTLE,
    PIECE_ICON_INTERACT,
    PIECE_COUNT,
};

#define PIECE_SIZE (32 * 32 / 2)
// The item icons' cell and animation files (one 32 by 32 sprite about its middle, as the shop's icon)
#define ITEM_ICON_CELLS 1
#define ITEM_ICON_ANIMS 0
// ClActor_SetFlip's axis for a left-right flip (0 is top to bottom)
#define FLIP_HORIZONTAL 1
#define PALETTE_COLORS 16

typedef struct {
    u16 looks[LOOK_COUNT][PALETTE_COLORS];
    u16 text[PALETTE_COLORS];
    u8 pieces[PIECE_COUNT][PIECE_SIZE];
} InteractArt;

// A button: the hexagon's four quarters and its icon. The lists' wide hexagon: its left end, middle and right end (the
// left end flipped), top and bottom each, and the berry shown
enum {
    BUTTON_ACTOR_ICON = 4,
    BUTTON_ACTORS,
};

#define WIDE_ACTORS 6

// The sprites' palette rows (the field's own take 1 to 4): each button's, its list's too, and the berry's
#define BUTTON_PALETTE_ROW 5
#define BERRY_PALETTE_ROW 8
// The lists' text's BG palette row (the field's message BG leaves it free) and the message BG, over the sprites
#define TEXT_PALETTE_ROW 7
#define TEXT_BG 1
#define TEXT_COLOR PRINT_COLOR(1, 2, 0)
#define SMALL_FONT_FILE 1
// The small font's letters sit about 2 pixels high in its cell
#define SMALL_FONT_DROP 2

// The hexagon's 48 by 48 cell and the icons' 24 by 24 art in the top left of their 32 by 32 (as the items' icons are)
#define HEXAGON_HALF 24
#define ICON_OFFSET 4
#define PIECE_HALF 16

// A choice's look over time: a flash (FLASH_FRAMES, half up to LOOK_FLASH and half back), and the selected one's pulse
// between LOOK_SELECTED_A and LOOK_SELECTED_B (PULSE_FRAMES a cycle), as the C-Gear's selected party slot does
#define FLASH_FRAMES 12
#define PULSE_FRAMES 64

// The lists: the wide hexagon's left edge by the list, 96 wide (3 pieces), at its button's height; their text windows,
// in tiles, from the hexagon's top
#define WIDE_PIECES 3
#define FEED_PANEL_X 16
#define INTERACT_PANEL_X 144
#define FEED_TEXT_X 6
#define FEED_TEXT_WIDTH 7
#define INTERACT_TEXT_X 19
#define INTERACT_TEXT_WIDTH 10
#define TEXT_HEIGHT 4
// The berry's icon's middle from the wide hexagon's left edge
#define BERRY_ICON_X 20
#define NAME_Y 2
#define COUNT_Y 16
// The arrows: their right edge's inset from the window's (inside the hexagon's slanted end), and their rows
#define ARROW_INSET 16
#define ARROW_UP_Y 2
#define ARROW_DOWN_Y 16

// The Interact list's most entries
#define ENTRY_MAX 12

// The frames the last bubble frame stays before the bubble goes
#define EMOTE_END_FRAMES 16

// Where the menu goes: over the pair, or under it when the script's messages go at the top (GetPlace)
enum {
    PLACE_ABOVE,
    PLACE_BELOW,
};

typedef struct {
    u8 x;
    u8 y;
} ButtonPlace;

// Each hexagon's middle in pixels, by the menu's place (the camera keeps the player at the screen's middle)
static const ButtonPlace sButtonPlaces[2][BUTTON_COUNT] = {
    { { 80, 72 }, { 128, 48 }, { 176, 72 } },
    { { 80, 112 }, { 128, 128 }, { 176, 112 } },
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

// A button's colours over time: its look, a flash counting down, and the pulse's frame
typedef struct {
    u8 look;
    u8 flash;
    u8 pulse;
} ButtonColors;

typedef struct {
    FieldMsgBG *msgBG;
    MsgData *msgData;
    WordSet *wordSet;
    StrBuf *strbuf;
    StrBuf *expandBuf;
    Font *smallFont;
    BagSave *bag;
    GameData *gameData;
    FieldScriptEnv *env;
    HeapID heapId;
    // The sprites, their resources and the hexagon's looks
    ClActUnit *unit;
    ClActor *buttons[BUTTON_COUNT][BUTTON_ACTORS];
    ClActor *wide[WIDE_ACTORS];
    ClActor *berryIcon;
    u32 cellAnims;
    u32 chars[PIECE_COUNT];
    u32 palettes[BUTTON_COUNT];
    u32 berryChars;
    u32 berryPalette;
    u16 looks[LOOK_COUNT][PALETTE_COLORS];
    // A palette being loaded: in main RAM, as the stack (DTCM) can't be DMA's source
    u16 palette[PALETTE_COLORS];
    ButtonColors colors[BUTTON_COUNT];
    BmpWin *panel;
    u16 *result;
    // The species the menu is for (MENU_SPECIES), for the C-Gear's berry page
    u16 species;
    u8 place;
    u8 mask;
    u8 cursor;
    u8 panelKind;
    // Frames left of A's flash before the choice is made
    u8 choosing;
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

// A colour part of the way (of 0x1000) from one RGB555 colour to another
static u16 MixColor(u16 from, u16 to, u32 weight) {
    u32 color = 0;
    u32 shift;
    s32 a, b;

    for (shift = 0; shift < 15; shift += 5) {
        a = (from >> shift) & 0x1f;
        b = (to >> shift) & 0x1f;
        color |= (u32)(a + ((b - a) * (s32)weight + 0x800) / 0x1000) << shift;
    }
    return color;
}

// A button's palette now, by its look, flash and pulse
static void LoadButtonColors(InteractMenu *menu, u32 button) {
    ButtonColors *colors = &menu->colors[button];
    u16 *palette = menu->palette;
    NNSG2dPaletteData data;
    u32 weight, i;
    const u16 *from;
    const u16 *to;

    if (colors->look == LOOK_SELECTED_A) {
        // The pulse: from A to B and back, along a cosine
        from = menu->looks[LOOK_SELECTED_A];
        to = menu->looks[LOOK_SELECTED_B];
        weight = (FX32_ONE - FX_CosIdx(colors->pulse * 0x10000 / PULSE_FRAMES)) / 2;
    } else {
        from = to = menu->looks[colors->look];
        weight = 0;
    }
    for (i = 0; i < PALETTE_COLORS; i++) {
        palette[i] = MixColor(from[i], to[i], weight);
    }
    if (colors->flash != 0) {
        // Up to the flash in its first half, and back in its second
        weight = colors->flash > FLASH_FRAMES / 2 ? FLASH_FRAMES - colors->flash : colors->flash;
        weight = weight * FX32_ONE / (FLASH_FRAMES / 2);
        for (i = 0; i < PALETTE_COLORS; i++) {
            palette[i] = MixColor(palette[i], menu->looks[LOOK_FLASH][i], weight);
        }
    }
    data.fmt = GX_TEXFMT_PLTT16;
    data.bExtendedPlt = FALSE;
    data.szByte = sizeof(menu->palette);
    data.pRawData = palette;
    ClActSys_ReplacePlttData(menu->palettes[button], &data, 1);
}

static void SetButtonLook(InteractMenu *menu, u32 button, u32 look, BOOL flash) {
    ButtonColors *colors = &menu->colors[button];

    colors->look = look;
    colors->flash = flash ? FLASH_FRAMES : 0;
    colors->pulse = 0;
    LoadButtonColors(menu, button);
}

// A frame of the buttons' flashes and the selected one's pulse
static void AnimateButtons(InteractMenu *menu) {
    ButtonColors *colors;
    u32 i;

    for (i = 0; i < BUTTON_COUNT; i++) {
        colors = &menu->colors[i];
        if (colors->flash == 0 && colors->look != LOOK_SELECTED_A) {
            continue;
        }
        if (colors->flash != 0) {
            colors->flash--;
        }
        if (colors->look == LOOK_SELECTED_A) {
            colors->pulse = (colors->pulse + 1) % PULSE_FRAMES;
        }
        LoadButtonColors(menu, i);
    }
}

static ClActor *CreateSprite(InteractMenu *menu, u32 chars, u32 palette, s32 x, s32 y, u8 priority) {
    ClActorSetup setup;

    setup.x = x;
    setup.y = y;
    setup.sequence = 0;
    setup.priority = priority;
    // Over the map (BG0) and under the message BG's text
    setup.bgPriority = 1;
    return ClActor_Create(menu->unit, chars, palette, menu->cellAnims, &setup, CLACT_SURFACE_MAIN, menu->heapId);
}

static void SetButtonVisible(InteractMenu *menu, u32 button, BOOL visible) {
    u32 i;

    for (i = 0; i < BUTTON_ACTORS; i++) {
        ClActor_SetVisible(menu->buttons[button][i], visible);
    }
}

// The buttons taken down while a bubble or a list shows, and put back after
static void HideButtons(void) {
    u32 i;

    if (sMenu == NULL) {
        return;
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        SetButtonVisible(sMenu, i, FALSE);
    }
}

static void ShowButtons(void) {
    u32 i;

    if (sMenu == NULL || sMenu->panel != NULL) {
        return;
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        SetButtonVisible(sMenu, i, IsOffered(sMenu, i));
    }
}

// The art's pieces into sprite VRAM, its looks kept, and the buttons' sprites, hidden
static void CreateSprites(InteractMenu *menu, ArcTool *itemArc) {
    InteractArt *art = GFL_ArcToolReadHeapNew(itemArc, GFL_ArcToolGetDataMax(itemArc) - 1, HEAPID_TAIL(menu->heapId));
    u32 palette = GetItemGraphicsDatID(ITEM_ORAN_BERRY, ITEM_FILE_ICON_PLTT);
    const ButtonPlace *place;
    u32 i, j;

    menu->unit = ClActUnit_Create(BUTTON_COUNT * BUTTON_ACTORS + WIDE_ACTORS + 1, 1, menu->heapId);
    ClActUnit_SetActive(menu->unit, TRUE);
    menu->cellAnims = ClActSys_LoadCellAnims(itemArc, ITEM_ICON_CELLS, ITEM_ICON_ANIMS, menu->heapId);
    for (i = 0; i < PIECE_COUNT; i++) {
        menu->chars[i] = ClActSys_AllocChars(PIECE_SIZE, CLACT_VRAM_MAIN, menu->heapId);
        ClActSys_WriteCharData(menu->chars[i], art->pieces[i], PIECE_SIZE, 0, CLACT_VRAM_MAIN);
    }
    // Each palette row is taken with an item's colours and then given the button's
    for (i = 0; i < BUTTON_COUNT; i++) {
        menu->palettes[i] = ClActSys_LoadPlttRange(itemArc, palette, CLACT_VRAM_MAIN,
                                                   (BUTTON_PALETTE_ROW + i) * PALETTE_COLORS * 2, 0, 1, menu->heapId);
    }
    menu->berryPalette = ClActSys_LoadPlttRange(itemArc, palette, CLACT_VRAM_MAIN,
                                                BERRY_PALETTE_ROW * PALETTE_COLORS * 2, 0, 1, menu->heapId);
    menu->berryChars = ClActSys_LoadChars(itemArc, GetItemGraphicsDatID(ITEM_ORAN_BERRY, ITEM_FILE_ICON_CHAR), FALSE,
                                          CLACT_VRAM_MAIN, menu->heapId);
    MI_CpuCopy16(art->looks, menu->looks, sizeof(menu->looks));
    DC_FlushRange(art->text, sizeof(art->text));
    GX_LoadBGPltt(art->text, TEXT_PALETTE_ROW * PALETTE_COLORS * 2, sizeof(art->text));
    GFL_HeapFree(art);
    for (i = 0; i < BUTTON_COUNT; i++) {
        place = &sButtonPlaces[menu->place][i];
        for (j = 0; j < BUTTON_ACTOR_ICON; j++) {
            menu->buttons[i][j] = CreateSprite(menu, menu->chars[PIECE_HEXAGON_TOP_LEFT + j], menu->palettes[i],
                                               place->x - HEXAGON_HALF + PIECE_HALF + (j % 2) * PIECE_HALF * 2,
                                               place->y - HEXAGON_HALF + PIECE_HALF + (j / 2) * PIECE_HALF * 2, 1);
        }
        menu->buttons[i][BUTTON_ACTOR_ICON] = CreateSprite(menu, menu->chars[PIECE_ICON_FEED + i], menu->palettes[i],
                                                           place->x + ICON_OFFSET, place->y + ICON_OFFSET, 0);
        SetButtonVisible(menu, i, FALSE);
        SetButtonLook(menu, i, LOOK_STILL, FALSE);
    }
    menu->berryIcon = CreateSprite(menu, menu->berryChars, menu->berryPalette, 0, 0, 0);
    ClActor_SetVisible(menu->berryIcon, FALSE);
}

static void DeleteSprites(InteractMenu *menu) {
    u32 i;

    ClActUnit_Delete(menu->unit);
    for (i = 0; i < PIECE_COUNT; i++) {
        ClActSys_FreeChars(menu->chars[i]);
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        ClActSys_FreePltt(menu->palettes[i]);
    }
    ClActSys_FreeChars(menu->berryChars);
    ClActSys_FreePltt(menu->berryPalette);
    ClActSys_FreeCellAnims(menu->cellAnims);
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
    ArcTool *itemArc;

    if (sMenu != NULL) {
        return;
    }
    menu = GFL_HeapAllocate(heapId, sizeof(InteractMenu), TRUE, "paperwhite2_interact_commands.c", __LINE__);
    menu->heapId = heapId;
    menu->msgBG = Field_GetMsgBGSys(field);
    menu->msgData = MsgBGPrinter_CreateMsgData(menu->msgBG, TEXT_BANK_STARTMENU);
    menu->wordSet = GFL_WordSetSystemCreateDefault(heapId);
    menu->strbuf = GFL_StrBufCreate(64, heapId);
    menu->expandBuf = GFL_StrBufCreate(64, heapId);
    menu->smallFont = GFL_FontCreate(ARCID_FONT, SMALL_FONT_FILE, 0, FALSE, heapId);
    menu->gameData = FieldScriptEnv_GetGameData(env);
    menu->bag = GameData_GetBag(menu->gameData);
    menu->env = env;
    menu->place = GetPlace(env, actorId, mask);
    menu->mask = mask;
    menu->cursor = CURSOR_NONE;
    itemArc = GFL_ArcSysCreateFileHandle(ARCID_ITEMGRA, heapId);
    CreateSprites(menu, itemArc);
    GFL_ArcToolFree(itemArc);
    sMenu = menu;
    ShowButtons();
}

static void DeletePanel(InteractMenu *menu) {
    u32 i;

    if (menu->panel == NULL) {
        return;
    }
    if (menu->panelKind == PANEL_BERRIES) {
        PaperWhite2_CGearBerry_Hide();
    }
    for (i = 0; i < WIDE_ACTORS; i++) {
        ClActor_Delete(menu->wide[i]);
        menu->wide[i] = NULL;
    }
    ClActor_SetVisible(menu->berryIcon, FALSE);
    BmpWin_ClearScreen(menu->panel);
    GFL_BGSysQueueScrLoad(TEXT_BG);
    BmpWin_Free(menu->panel);
    menu->panel = NULL;
    menu->panelKind = PANEL_NONE;
}

static void ClosePanel(InteractMenu *menu) {
    if (menu->panel != NULL) {
        DeletePanel(menu);
        ShowButtons();
    }
}

static void CloseMenu(void) {
    InteractMenu *menu = sMenu;

    if (menu == NULL) {
        return;
    }
    DeletePanel(menu);
    DeleteSprites(menu);
    GFL_FontFree(menu->smallFont);
    GFL_StrBufFree(menu->expandBuf);
    GFL_StrBufFree(menu->strbuf);
    GFL_WordSetSystemFree(menu->wordSet);
    MsgBGPrinter_DeleteMsgData(menu->msgData);
    GFL_HeapFree(menu);
    sMenu = NULL;
    sEntryCount = 0;
}

// A string's width in a font, for centring
static u32 GetTextWidth(StrBuf *text, Font *font) {
    const u16 *chars = GFL_StrBufGetStringPtr(text);
    u32 count = GFL_StrBufGetCharCount(text);
    u32 width = 0;
    u32 i;

    for (i = 0; i < count; i++) {
        width += GFL_FontGetCharWidth(font, chars[i]);
    }
    return width;
}

// A berry's name without its " Berry", which every one ends with (the list shows its icon)
static void TrimBerry(StrBuf *name) {
    static const u16 suffix[] = { ' ', 'B', 'e', 'r', 'r', 'y' };
    const u16 *chars = GFL_StrBufGetStringPtr(name);
    u32 count = GFL_StrBufGetCharCount(name);
    u32 i;

    if (count <= NELEMS(suffix)) {
        return;
    }
    for (i = 0; i < NELEMS(suffix); i++) {
        if (chars[count - NELEMS(suffix) + i] != suffix[i]) {
            return;
        }
    }
    GFL_StrBufInsertTerminator(name, count - NELEMS(suffix));
}

static void PrintText(InteractMenu *menu, StrBuf *text, s32 x, s32 y, Font *font) {
    GFL_TextRendererDrawToBitmapEx(BmpWin_GetBitmap(menu->panel), x, y, text, font, TEXT_COLOR);
}

// The arrows at the window's right edge, when there are rows above or below
static void PrintArrows(InteractMenu *menu, u32 rows) {
    u32 x = BmpWin_GetSizeX(menu->panel) * 8 - ARROW_INSET;

    if (menu->row > 0) {
        GFL_MsgDataLoadStrbuf(menu->msgData, Startmenu_Text_InteractUp, menu->strbuf);
        PrintText(menu, menu->strbuf, x, ARROW_UP_Y + SMALL_FONT_DROP, menu->smallFont);
    }
    if (menu->row + 1 < rows) {
        GFL_MsgDataLoadStrbuf(menu->msgData, Startmenu_Text_InteractDown, menu->strbuf);
        PrintText(menu, menu->strbuf, x, ARROW_DOWN_Y + SMALL_FONT_DROP, menu->smallFont);
    }
}

// The berry shown: its icon, its name and how many the bag has
static void DrawBerry(InteractMenu *menu) {
    NNSG2dPaletteData *palette;
    NNSG2dCharacterData *character;
    ArcTool *itemArc;
    void *nclr;
    void *ncgr;
    u32 count;
    u32 item = GetBerry(menu->bag, menu->row, &count);

    PaperWhite2_CGearBerry_Show(item, menu->species);
    itemArc = GFL_ArcSysCreateFileHandle(ARCID_ITEMGRA, menu->heapId);
    nclr = GFL_G2DIOReadNCLRArc(itemArc, GetItemGraphicsDatID(item, ITEM_FILE_ICON_PLTT), &palette,
                                HEAPID_TAIL(menu->heapId));
    ncgr = GFL_G2DIOReadOBJNCGRArc(itemArc, GetItemGraphicsDatID(item, ITEM_FILE_ICON_CHAR), FALSE, &character,
                                   HEAPID_TAIL(menu->heapId));
    ClActSys_ReplacePlttData(menu->berryPalette, palette, 1);
    ClActSys_ReplaceCharData(menu->berryChars, character);
    GFL_HeapFree(ncgr);
    GFL_HeapFree(nclr);
    GFL_ArcToolFree(itemArc);
    ClActor_SetVisible(menu->berryIcon, TRUE);

    loadItemNameToStrbuf(menu->wordSet, 0, item);
    GFL_MsgDataLoadStrbuf(menu->msgData, Startmenu_Text_InteractBerry, menu->strbuf);
    GFL_WordSetFormatStrbuf(menu->wordSet, menu->expandBuf, menu->strbuf);
    TrimBerry(menu->expandBuf);
    PrintText(menu, menu->expandBuf, 0, NAME_Y, MsgBGPrinter_GetFont(menu->msgBG));
    WordSetNumber(menu->wordSet, 1, count, 3, 0, TRUE);
    GFL_MsgDataLoadStrbuf(menu->msgData, Startmenu_Text_InteractBerryCount, menu->strbuf);
    GFL_WordSetFormatStrbuf(menu->wordSet, menu->expandBuf, menu->strbuf);
    PrintText(menu, menu->expandBuf, 0, COUNT_Y + SMALL_FONT_DROP, menu->smallFont);
}

// The entry shown: its message of the script's text, with the script's words, in the window's middle
static void DrawEntry(InteractMenu *menu) {
    ScriptWork *work = FieldScriptEnv_GetScriptWork(menu->env);
    Font *font = MsgBGPrinter_GetFont(menu->msgBG);
    u32 width = BmpWin_GetSizeX(menu->panel) * 8;
    u32 textWidth;

    GFL_MsgDataLoadStrbuf(GetFieldScriptMsgData(menu->env), sEntries[menu->row].message, menu->strbuf);
    GFL_WordSetFormatStrbuf(ScriptWork_GetWordSet(work), menu->expandBuf, menu->strbuf);
    textWidth = GetTextWidth(menu->expandBuf, font);
    PrintText(menu, menu->expandBuf, textWidth < width ? (width - textWidth) / 2 : 0,
              (TEXT_HEIGHT * 8 - GFL_FontGetCharHeight(font)) / 2, font);
}

static u32 CountRows(InteractMenu *menu) {
    return menu->panelKind == PANEL_BERRIES ? CountBerries(menu->bag) : sEntryCount;
}

static void DrawPanel(InteractMenu *menu) {
    GFL_BitmapFill(BmpWin_GetBitmap(menu->panel), 0);
    if (menu->panelKind == PANEL_BERRIES) {
        DrawBerry(menu);
    } else {
        DrawEntry(menu);
    }
    PrintArrows(menu, CountRows(menu));
    BmpWin_Transfer(menu->panel);
}

// A list beside the pair at its button's height, in its button's colours: the wide hexagon, and its text over it on
// the message BG. The berries start on the berry fed last if the bag still has it
static void OpenPanel(InteractMenu *menu, u32 kind) {
    u32 button = kind == PANEL_BERRIES ? BUTTON_FEED : BUTTON_INTERACT;
    s32 left = kind == PANEL_BERRIES ? FEED_PANEL_X : INTERACT_PANEL_X;
    s32 top = sButtonPlaces[menu->place][button].y - HEXAGON_HALF;
    ClActorPos pos;
    u32 last, i, item;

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
    SetButtonLook(menu, button, LOOK_STILL, FALSE);
    for (i = 0; i < WIDE_ACTORS; i++) {
        menu->wide[i] =
            CreateSprite(menu, menu->chars[(i / 2 == 1 ? PIECE_WIDE_MIDDLE_TOP : PIECE_WIDE_END_TOP) + i % 2],
                         menu->palettes[button], left + PIECE_HALF + (i / 2) * PIECE_HALF * 2,
                         top + PIECE_HALF + (i % 2) * PIECE_HALF * 2, 1);
        // The right end is the left one flipped
        ClActor_SetFlip(menu->wide[i], FLIP_HORIZONTAL, i / 2 == WIDE_PIECES - 1);
    }
    if (kind == PANEL_BERRIES) {
        pos.x = left + BERRY_ICON_X + ICON_OFFSET;
        pos.y = top + HEXAGON_HALF + ICON_OFFSET;
        ClActor_SetSurfacePos(menu->berryIcon, &pos, CLACT_SURFACE_MAIN);
        menu->panel = BmpWin_CreateDynamic(TEXT_BG, FEED_TEXT_X, (top + HEXAGON_HALF) / 8 - TEXT_HEIGHT / 2,
                                           FEED_TEXT_WIDTH, TEXT_HEIGHT, TEXT_PALETTE_ROW, TRUE);
    } else {
        menu->panel = BmpWin_CreateDynamic(TEXT_BG, INTERACT_TEXT_X, (top + HEXAGON_HALF) / 8 - TEXT_HEIGHT / 2,
                                           INTERACT_TEXT_WIDTH, TEXT_HEIGHT, TEXT_PALETTE_ROW, TRUE);
    }
    menu->panelKind = kind;
    DrawPanel(menu);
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

// The cursor to a button: it flashes and then pulses, and the one before goes still
static void MoveCursor(InteractMenu *menu, u32 button) {
    u32 old = menu->cursor;

    if (old == button) {
        return;
    }
    menu->cursor = button;
    GFL_SndSEPlay(SEQ_SE_SELECT1);
    if (old != CURSOR_NONE) {
        SetButtonLook(menu, old, LOOK_STILL, FALSE);
    }
    SetButtonLook(menu, button, LOOK_SELECTED_A, TRUE);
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
    AnimateButtons(menu);
    // A's flash plays out before the choice is made
    if (menu->choosing != 0) {
        if (--menu->choosing != 0) {
            return FALSE;
        }
        return Choose(menu, menu->cursor);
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
        SetButtonLook(menu, menu->cursor, LOOK_SELECTED_A, TRUE);
        menu->choosing = FLASH_FRAMES;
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
