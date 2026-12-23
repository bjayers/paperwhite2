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
#include "paperwhite2/join.h"
#include "paperwhite2/screen_shadow.h"
#include "paperwhite2/wanderers.h"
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
// text on the message BG over it, the hexagons hidden meanwhile. Feed and each entry are used once for the actor, in
// its memory until the area changes, unless the script lets them repeat; a used one stays greyed and refuses with the
// shake and beep of a move that can't be made, so that the menu keeps its shape and says what was done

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
    PIECE_ARROW_UP,
    PIECE_ARROW_DOWN,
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
// left end flipped), top and bottom each, then the arrows over and under it; and the berry shown
enum {
    BUTTON_ACTOR_ICON = 4,
    BUTTON_ACTORS,
};

enum {
    WIDE_ACTOR_ARROW_UP = 6,
    WIDE_ACTOR_ARROW_DOWN,
    WIDE_ACTORS,
};

// The sprites' palette rows (the field's own take 1 to 4): each button's, its list's too, and the berry's
#define BUTTON_PALETTE_ROW 5
#define BERRY_PALETTE_ROW 8
// The lists' text's BG palette row (the field's message BG leaves it free) and the message BG, over the sprites; the
// rows above and below in the dimmer letters (3)
#define TEXT_PALETTE_ROW 7
#define TEXT_BG 1
#define TEXT_COLOR PRINT_COLOR(1, 2, 0)
#define NEIGHBOUR_COLOR PRINT_COLOR(3, 2, 0)
// The soft shadow behind a list, over the map (paperwhite2/screen_shadow.h): its radii about the list's middle
#define SHADOW_RADIUS_X 64
#define SHADOW_RADIUS_Y 48
// The lists' shadow is kept but not shown: the user prefers them without it (2026-12-18)
#define LIST_SHADOW FALSE
#define SMALL_FONT_FILE 1
// The small font's letters sit about 2 pixels high in its cell
#define SMALL_FONT_DROP 2

// The hexagon's 48 by 48 cell and the icons' 24 by 24 art in the top left of their 32 by 32 (as the items' icons are)
#define HEXAGON_HALF 24
#define ICON_OFFSET 4
#define PIECE_HALF 16

// A choice's look over time, as the C-Gear's selected party slot's (paperwhite2_cgear_party.c, the party screen's
// plates' glow), counted in VBlanks: a flash to LOOK_FLASH in FLASH_PEAK and back in as many, over the selected one's
// pulse between LOOK_SELECTED_A and LOOK_SELECTED_B, a sine of PULSE_ANGLE_STEP an angle a VBlank (64 a cycle) from
// its lowest
#define FLASH_PEAK 6
#define PULSE_START_ANGLE 0xc000
#define PULSE_ANGLE_STEP 0x400

// The lists: the wide hexagon, 96 wide (3 pieces) at its button's height, its outer end where its button's is (Feed's
// right end, Interact's left: the hexagon's art spans its cell's 3 to 44, the wide one's 3 to 92); the arrows over and
// under it (their middles ARROW_GAP from its middle) and the rows before and after beyond them, the shadow behind it
// all
#define WIDE_PIECES 3
#define WIDE_WIDTH 96
#define WIDE_RIGHT_ART 92
#define HEXAGON_RIGHT_ART 44
#define ARROW_GAP 22
// The text windows, in tiles: the shown row's over the hexagon (the berry's beside its icon), the rows before and after
// over and under the arrows, NEIGHBOUR_HEIGHT tall, starting NEIGHBOUR_OFFSET from the hexagon's middle
#define TEXT_HEIGHT 4
#define BERRY_TEXT_OFFSET 34
#define BERRY_TEXT_WIDTH 7
// The berry's name and count from its window's left edge (a tile in, so that a shake can move them left)
#define BERRY_TEXT_X 8
#define ENTRY_TEXT_OFFSET 6
#define ENTRY_TEXT_WIDTH 11
#define NEIGHBOUR_WIDTH 13
#define NEIGHBOUR_HEIGHT 2
#define NEIGHBOUR_ABOVE 40
#define NEIGHBOUR_BELOW 24
// The berry's icon's middle from the wide hexagon's left edge, and the text's rows
#define BERRY_ICON_X 24
#define NAME_Y 4
#define COUNT_Y 18
#define ENTRY_DROP 1
#define NEIGHBOUR_Y 0

// A move that can't be made (Battle's key while it is selected; in a list, the key away from the pair): the hexagon
// or the list shakes along that key's way, an offset each of the menu's updates (VBlanks would skip some at the
// field's pace, and the shake would go one way only), with the beep
#define SHAKE_NONE 0xff
#define SHAKE_PANEL BUTTON_COUNT

static const s8 sShakeOffsets[] = { 2, -2, 2, -2, 1, -1, 0 };

// The Interact list's most entries
#define ENTRY_MAX 12

// The frames the last bubble frame stays before the bubble goes
#define EMOTE_END_FRAMES 16

// The frames RECALL waits for its start (an effect that plays, a wanderer's sprite loading) before it gives up
#define RECALL_WAIT_MAX 60

// Where the menu goes: over the pair, or under it when the script's messages go at the top (GetPlace)
enum {
    PLACE_ABOVE,
    PLACE_BELOW,
};

typedef struct {
    u8 x;
    u8 y;
} ButtonPlace;

// Each hexagon's middle in pixels, by the menu's place (the camera keeps the player at the screen's middle): close
// together, as the user's mockup, so that the lists from Feed and Interact keep off the screen's edges
static const ButtonPlace sButtonPlaces[2][BUTTON_COUNT] = {
    { { 86, 72 }, { 128, 48 }, { 170, 72 } },
    { { 86, 112 }, { 128, 128 }, { 170, 112 } },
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
    // Whether it can be chosen again (INTERACT_ENTRY_REPEAT)
    BOOL repeats;
} InteractEntry;

// A button's colours over time: its look, and the VBlanks its pulse and flash started at
typedef struct {
    u8 look;
    BOOL flashing;
    u32 pulseStart;
    u32 flashStart;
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
    BmpWin *above;
    BmpWin *below;
    u16 *result;
    // The species the menu is for (MENU_SPECIES), for the C-Gear's berry page, and the actor, whose memory says what
    // was used
    u16 species;
    u16 actorId;
    u8 place;
    u16 mask;
    // Whether the script has the menu up (it hides after a choice, MENU_OPEN), which a bubble's end puts back
    u8 shown;
    u8 cursor;
    u8 panelKind;
    // The open list's button, its wide hexagon's left edge and middle in pixels, and how far its text is moved (a
    // shake)
    u8 panelButton;
    s16 panelLeft;
    s16 panelMiddle;
    s8 textShift;
    // What shakes (a button, SHAKE_PANEL or SHAKE_NONE) and its step
    u8 shaking;
    u8 shakeStep;
    // A's flash playing before the choice is made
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

// RECALL's actor and ball, and the variable it answers in once it starts
typedef struct {
    MMSys *system;
    u16 *result;
    u16 actorId;
    u16 ball;
    u16 wait;
    BOOL started;
} InteractRecall;

static InteractMenu *sMenu;
static InteractEmote sEmote;
static InteractRecall sRecall;
static u16 sBerryFed;
static u16 sEntryChosen;
static s32 sScore;
// The Interact list's entries, each a message of the script's text and the value it gives, which the script adds
// (LIST_ADD) before choosing
static InteractEntry sEntries[ENTRY_MAX];
static u8 sEntryCount;
// Paper White 2 (2026-12-22): a menu that was open when the field closed (a name entry, the bag, a battle, a joining's
// screens), freed with the field (PaperWhite2_Interact_OnFieldUnload) and opened again on the new field by the next
// MENU_CHOOSE or MENU_SHOW: its actor, mask and species. Everything the menu holds is the field's (its heap, the
// message BG's data, the cell actors, the windows), so the menu kept over the field's rebuild was freed later into the
// new field's heap and system, which froze the game or raised an exception (STATUS.md, 2026-12-22)
typedef struct {
    BOOL on;
    u16 actorId;
    u16 mask;
    u16 species;
} InteractSuspended;

static InteractSuspended sSuspended;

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

// Whether an entry of the list was chosen before and doesn't repeat
static BOOL IsEntryUsed(InteractMenu *menu, u32 row) {
    return !sEntries[row].repeats && PaperWhite2_Interact_IsEntryUsed(menu->actorId, sEntries[row].value);
}

// Whether a choice was used up: Feed once a berry was chosen (unless it repeats), Interact once every entry was
static BOOL IsUsedUp(InteractMenu *menu, u32 button) {
    u32 i;

    if (button == BUTTON_FEED) {
        return !(menu->mask & INTERACT_MENU_REPEAT_FEED) &&
               (PaperWhite2_Interact_GetMarks(menu->actorId) & INTERACT_MARK_FED);
    }
    if (button == BUTTON_INTERACT) {
        for (i = 0; i < sEntryCount; i++) {
            if (!IsEntryUsed(menu, i)) {
                return FALSE;
            }
        }
        return TRUE;
    }
    return FALSE;
}

// Whether a choice can be made: offered and not used up
static BOOL CanChoose(InteractMenu *menu, u32 button) {
    return IsOffered(menu, button) && !IsUsedUp(menu, button);
}

// A button's look while it isn't selected: still, or greyed once used up
static u32 GetRestLook(InteractMenu *menu, u32 button) {
    return IsUsedUp(menu, button) ? LOOK_GREYED : LOOK_STILL;
}

// A colour part of the way (of whole) from one RGB555 colour to another, channel by channel
static u16 MixColor(u16 from, u16 to, s32 part, s32 whole) {
    s32 red = (from & GX_RGB_R_MASK) >> GX_RGB_R_SHIFT;
    s32 green = (from & GX_RGB_G_MASK) >> GX_RGB_G_SHIFT;
    s32 blue = (from & GX_RGB_B_MASK) >> GX_RGB_B_SHIFT;

    red += (((to & GX_RGB_R_MASK) >> GX_RGB_R_SHIFT) - red) * part / whole;
    green += (((to & GX_RGB_G_MASK) >> GX_RGB_G_SHIFT) - green) * part / whole;
    blue += (((to & GX_RGB_B_MASK) >> GX_RGB_B_SHIFT) - blue) * part / whole;
    return GX_RGB(red, green, blue);
}

// A button's palette now: its look (the selected one's pulse), with the flash over it
static void LoadButtonColors(InteractMenu *menu, u32 button) {
    ButtonColors *colors = &menu->colors[button];
    u16 *palette = menu->palette;
    u32 now = OS_GetVBlankCount();
    NNSG2dPaletteData data;
    s32 pulse = 0;
    s32 flash = 0;
    u32 elapsed, i;
    const u16 *from = menu->looks[colors->look];
    const u16 *to = from;

    if (colors->look == LOOK_SELECTED_A) {
        to = menu->looks[LOOK_SELECTED_B];
        pulse = (FX_SinIdx((u16)(PULSE_START_ANGLE + (now - colors->pulseStart) * PULSE_ANGLE_STEP)) + FX32_ONE) / 2;
    }
    if (colors->flashing) {
        elapsed = now - colors->flashStart;
        if (elapsed <= FLASH_PEAK) {
            flash = elapsed;
        } else if (elapsed < FLASH_PEAK * 2) {
            flash = FLASH_PEAK * 2 - elapsed;
        } else {
            colors->flashing = FALSE;
        }
    }
    for (i = 0; i < PALETTE_COLORS; i++) {
        palette[i] = MixColor(MixColor(from[i], to[i], pulse, FX32_ONE), menu->looks[LOOK_FLASH][i], flash, FLASH_PEAK);
    }
    data.fmt = GX_TEXFMT_PLTT16;
    data.bExtendedPlt = FALSE;
    data.szByte = sizeof(menu->palette);
    data.pRawData = palette;
    ClActSys_ReplacePlttData(menu->palettes[button], &data, 1);
}

// A button's look from now, and a flash over it
static void SetButtonLook(InteractMenu *menu, u32 button, u32 look, BOOL flash) {
    ButtonColors *colors = &menu->colors[button];

    colors->look = look;
    colors->pulseStart = OS_GetVBlankCount();
    colors->flashing = flash;
    colors->flashStart = colors->pulseStart;
    LoadButtonColors(menu, button);
}

// A flash over a button's look as it is (A choosing it)
static void FlashButton(InteractMenu *menu, u32 button) {
    menu->colors[button].flashing = TRUE;
    menu->colors[button].flashStart = OS_GetVBlankCount();
    LoadButtonColors(menu, button);
}

// The buttons' colours now: the flashing ones' and the selected one's pulse
static void AnimateButtons(InteractMenu *menu) {
    u32 i;

    for (i = 0; i < BUTTON_COUNT; i++) {
        if (menu->colors[i].flashing || menu->colors[i].look == LOOK_SELECTED_A) {
            LoadButtonColors(menu, i);
        }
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

// The buttons offered, but not the one whose list is open; none while the script has the menu down
static void ShowButtons(void) {
    u32 i;

    if (sMenu == NULL) {
        return;
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        SetButtonVisible(sMenu, i,
                         sMenu->shown && IsOffered(sMenu, i) &&
                             !(sMenu->panelKind != PANEL_NONE && i == sMenu->panelButton));
    }
}

// The menu up or down for the script
static void SetShown(BOOL shown) {
    if (sMenu != NULL) {
        sMenu->shown = shown;
        ShowButtons();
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
        SetButtonLook(menu, i, GetRestLook(menu, i), FALSE);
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
    menu->actorId = actorId;
    menu->shown = TRUE;
    menu->cursor = CURSOR_NONE;
    menu->shaking = SHAKE_NONE;
    itemArc = GFL_ArcSysCreateFileHandle(ARCID_ITEMGRA, heapId);
    CreateSprites(menu, itemArc);
    GFL_ArcToolFree(itemArc);
    sMenu = menu;
    ShowButtons();
}

static void DeleteWindow(BmpWin **window) {
    if (*window != NULL) {
        BmpWin_ClearScreen(*window);
        GFL_BGSysQueueScrLoad(BmpWin_GetBGIndex(*window));
        BmpWin_Free(*window);
        *window = NULL;
    }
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
    DeleteWindow(&menu->panel);
    DeleteWindow(&menu->above);
    DeleteWindow(&menu->below);
    PaperWhite2_ScreenShadow_Hide();
    menu->panelKind = PANEL_NONE;
}

// Back from a list to the hexagons: the others still again, and its own selected as it was
static void ClosePanel(InteractMenu *menu) {
    u32 i;

    if (menu->panel != NULL) {
        DeletePanel(menu);
        for (i = 0; i < BUTTON_COUNT; i++) {
            SetButtonLook(menu, i, i == menu->cursor ? LOOK_SELECTED_A : GetRestLook(menu, i), FALSE);
        }
        ShowButtons();
    }
}

// The menu's sprites, text and memory freed; the entries stay
static void FreeMenu(InteractMenu *menu) {
    DeletePanel(menu);
    DeleteSprites(menu);
    GFL_FontFree(menu->smallFont);
    GFL_StrBufFree(menu->expandBuf);
    GFL_StrBufFree(menu->strbuf);
    GFL_WordSetSystemFree(menu->wordSet);
    MsgBGPrinter_DeleteMsgData(menu->msgData);
    GFL_HeapFree(menu);
    sMenu = NULL;
}

static void CloseMenu(void) {
    sSuspended.on = FALSE;
    if (sMenu == NULL) {
        return;
    }
    FreeMenu(sMenu);
    sEntryCount = 0;
}

void PaperWhite2_Interact_OnFieldUnload(void) {
    if (sMenu == NULL) {
        return;
    }
    sSuspended.on = TRUE;
    sSuspended.actorId = sMenu->actorId;
    sSuspended.mask = sMenu->mask;
    sSuspended.species = sMenu->species;
    FreeMenu(sMenu);
}

// The menu freed with the last field, opened again on this one
static void ResumeMenu(FieldScriptEnv *env) {
    if (!sSuspended.on || sMenu != NULL) {
        return;
    }
    sSuspended.on = FALSE;
    OpenMenu(env, sSuspended.actorId, sSuspended.mask);
    if (sMenu != NULL) {
        sMenu->species = sSuspended.species;
    }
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

static void PrintText(BmpWin *window, StrBuf *text, s32 x, s32 y, Font *font, u16 color) {
    GFL_TextRendererDrawToBitmapEx(BmpWin_GetBitmap(window), x, y, text, font, color);
}

// Text in a window, its middle at the list's (the wide hexagon's) middle, moved by a shake
static void PrintCentred(InteractMenu *menu, BmpWin *window, StrBuf *text, s32 y, u16 color) {
    Font *font = MsgBGPrinter_GetFont(menu->msgBG);
    s32 x = menu->panelMiddle + menu->textShift - BmpWin_GetPosX(window) * 8 - (s32)GetTextWidth(text, font) / 2;

    PrintText(window, text, x > 0 ? x : 0, y, font, color);
}

// A row's text in expandBuf: a berry's name (without " Berry"), or an entry's message of the script's text with the
// script's words
static void LoadRowText(InteractMenu *menu, u32 row) {
    if (menu->panelKind == PANEL_BERRIES) {
        loadItemNameToStrbuf(menu->wordSet, 0, GetBerry(menu->bag, row, NULL));
        GFL_MsgDataLoadStrbuf(menu->msgData, Startmenu_Text_InteractBerry, menu->strbuf);
        GFL_WordSetFormatStrbuf(menu->wordSet, menu->expandBuf, menu->strbuf);
        TrimBerry(menu->expandBuf);
    } else {
        GFL_MsgDataLoadStrbuf(GetFieldScriptMsgData(menu->env), sEntries[row].message, menu->strbuf);
        GFL_WordSetFormatStrbuf(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(menu->env)), menu->expandBuf,
                                menu->strbuf);
    }
}

// The berry shown's icon
static void LoadBerryIcon(InteractMenu *menu) {
    NNSG2dPaletteData *palette;
    NNSG2dCharacterData *character;
    ArcTool *itemArc;
    void *nclr;
    void *ncgr;
    u32 item = GetBerry(menu->bag, menu->row, NULL);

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
}

// The berry shown's name and how many the bag has
static void PrintBerry(InteractMenu *menu) {
    u32 count;

    GetBerry(menu->bag, menu->row, &count);
    LoadRowText(menu, menu->row);
    PrintText(menu->panel, menu->expandBuf, BERRY_TEXT_X + menu->textShift, NAME_Y, MsgBGPrinter_GetFont(menu->msgBG),
              TEXT_COLOR);
    WordSetNumber(menu->wordSet, 1, count, 3, 0, TRUE);
    GFL_MsgDataLoadStrbuf(menu->msgData, Startmenu_Text_InteractBerryCount, menu->strbuf);
    GFL_WordSetFormatStrbuf(menu->wordSet, menu->expandBuf, menu->strbuf);
    PrintText(menu->panel, menu->expandBuf, BERRY_TEXT_X + menu->textShift, COUNT_Y + SMALL_FONT_DROP, menu->smallFont,
              TEXT_COLOR);
}

static u32 CountRows(InteractMenu *menu) {
    return menu->panelKind == PANEL_BERRIES ? CountBerries(menu->bag) : sEntryCount;
}

// The row a step from the shown one, round from the last to the first and back
static u32 StepRow(InteractMenu *menu, s32 step) {
    u32 rows = CountRows(menu);

    return (menu->row + rows + step) % rows;
}

// A row before or after the shown one: a berry's name in line with the shown one's, an entry in the middle
static void PrintNeighbour(InteractMenu *menu, BmpWin *window) {
    if (menu->panelKind == PANEL_BERRIES) {
        PrintText(window, menu->expandBuf,
                  (BmpWin_GetPosX(menu->panel) - BmpWin_GetPosX(window)) * 8 + BERRY_TEXT_X + menu->textShift,
                  NEIGHBOUR_Y, MsgBGPrinter_GetFont(menu->msgBG), NEIGHBOUR_COLOR);
    } else {
        PrintCentred(menu, window, menu->expandBuf, NEIGHBOUR_Y, NEIGHBOUR_COLOR);
    }
}

// The list's text: the shown row in the hexagon, and the rows before and after it (round the ends) over and under,
// with their arrows, when there is more than one
static void DrawPanelText(InteractMenu *menu) {
    Font *font = MsgBGPrinter_GetFont(menu->msgBG);
    BOOL others = CountRows(menu) > 1;

    GFL_BitmapFill(BmpWin_GetBitmap(menu->panel), 0);
    GFL_BitmapFill(BmpWin_GetBitmap(menu->above), 0);
    GFL_BitmapFill(BmpWin_GetBitmap(menu->below), 0);
    if (menu->panelKind == PANEL_BERRIES) {
        PrintBerry(menu);
    } else {
        // (an entry used up in the dimmer letters)
        LoadRowText(menu, menu->row);
        PrintCentred(menu, menu->panel, menu->expandBuf,
                     (TEXT_HEIGHT * 8 - GFL_FontGetCharHeight(font)) / 2 + ENTRY_DROP,
                     IsEntryUsed(menu, menu->row) ? NEIGHBOUR_COLOR : TEXT_COLOR);
    }
    if (others) {
        LoadRowText(menu, StepRow(menu, -1));
        PrintNeighbour(menu, menu->above);
        LoadRowText(menu, StepRow(menu, 1));
        PrintNeighbour(menu, menu->below);
    }
    ClActor_SetVisible(menu->wide[WIDE_ACTOR_ARROW_UP], others);
    ClActor_SetVisible(menu->wide[WIDE_ACTOR_ARROW_DOWN], others);
    BmpWin_Transfer(menu->panel);
    BmpWin_Transfer(menu->above);
    BmpWin_Transfer(menu->below);
}

// The list's row shown, and the list greyed while that row is used up (its colours are its button's), else pulsing
static void DrawPanel(InteractMenu *menu) {
    BOOL usedUp;
    u32 look;

    if (menu->panelKind == PANEL_BERRIES) {
        LoadBerryIcon(menu);
        usedUp = IsUsedUp(menu, BUTTON_FEED);
    } else {
        usedUp = IsEntryUsed(menu, menu->row);
    }
    look = usedUp ? LOOK_GREYED : LOOK_SELECTED_A;
    if (menu->colors[menu->panelButton].look != look) {
        SetButtonLook(menu, menu->panelButton, look, FALSE);
    }
    DrawPanelText(menu);
}

static void PlaceSprite(ClActor *actor, s32 x, s32 y) {
    ClActorPos pos;

    pos.x = x;
    pos.y = y;
    ClActor_SetSurfacePos(actor, &pos, CLACT_SURFACE_MAIN);
}

// A button's sprites where it stands, moved by a shake's offset
static void PlaceButton(InteractMenu *menu, u32 button, s32 dx, s32 dy) {
    const ButtonPlace *place = &sButtonPlaces[menu->place][button];
    u32 i;

    for (i = 0; i < BUTTON_ACTOR_ICON; i++) {
        PlaceSprite(menu->buttons[button][i], place->x - HEXAGON_HALF + PIECE_HALF + (i % 2) * PIECE_HALF * 2 + dx,
                    place->y - HEXAGON_HALF + PIECE_HALF + (i / 2) * PIECE_HALF * 2 + dy);
    }
    PlaceSprite(menu->buttons[button][BUTTON_ACTOR_ICON], place->x + ICON_OFFSET + dx, place->y + ICON_OFFSET + dy);
}

// The open list's sprites where it stands, moved across by a shake's offset
static void PlacePanel(InteractMenu *menu, s32 dx) {
    s32 y = sButtonPlaces[menu->place][menu->panelButton].y;
    u32 i;

    for (i = 0; i < WIDE_ACTOR_ARROW_UP; i++) {
        PlaceSprite(menu->wide[i], menu->panelLeft + PIECE_HALF + (i / 2) * PIECE_HALF * 2 + dx,
                    y - HEXAGON_HALF + PIECE_HALF + (i % 2) * PIECE_HALF * 2);
    }
    PlaceSprite(menu->wide[WIDE_ACTOR_ARROW_UP], menu->panelMiddle + dx, y - ARROW_GAP);
    PlaceSprite(menu->wide[WIDE_ACTOR_ARROW_DOWN], menu->panelMiddle + dx, y + ARROW_GAP);
    PlaceSprite(menu->berryIcon, menu->panelLeft + BERRY_ICON_X + ICON_OFFSET + dx, y + ICON_OFFSET);
}

// A move that can't be made: what shakes, from now, with the beep
static void StartShake(InteractMenu *menu, u32 what) {
    menu->shaking = what;
    menu->shakeStep = 0;
    GFL_SndSEPlay(SEQ_SE_BEEP);
}

// A frame of the shake, along its key's way: Battle up and down, Feed, Interact and a list (with its text) left and
// right, back in place at its end
static void UpdateShake(InteractMenu *menu) {
    s32 offset;

    if (menu->shaking == SHAKE_NONE) {
        return;
    }
    offset = sShakeOffsets[menu->shakeStep];
    if (menu->shaking == SHAKE_PANEL) {
        if (menu->panel != NULL) {
            PlacePanel(menu, offset);
            menu->textShift = offset;
            DrawPanelText(menu);
        }
    } else if (menu->shaking == BUTTON_BATTLE) {
        PlaceButton(menu, menu->shaking, 0, offset);
    } else {
        PlaceButton(menu, menu->shaking, offset, 0);
    }
    if (++menu->shakeStep >= NELEMS(sShakeOffsets)) {
        menu->shaking = SHAKE_NONE;
    }
}

// A list beside the pair at its button's height, in its button's colours, its outer end where the button's is: the
// wide hexagon, its text over it on the message BG, the rows before and after over and under it with their arrows, and
// the shadow behind it all; its button's colours pulse on, as while it was selected, and the other buttons stay,
// greyed. The berries start on the berry fed last if the bag still has it
static void OpenPanel(InteractMenu *menu, u32 kind) {
    u32 button = kind == PANEL_BERRIES ? BUTTON_FEED : BUTTON_INTERACT;
    const ButtonPlace *place = &sButtonPlaces[menu->place][button];
    s32 left =
        kind == PANEL_BERRIES ? place->x - HEXAGON_HALF + HEXAGON_RIGHT_ART - WIDE_RIGHT_ART : place->x - HEXAGON_HALF;
    s32 top = place->y - HEXAGON_HALF;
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
    menu->panelKind = kind;
    menu->panelButton = button;
    menu->panelLeft = left;
    menu->panelMiddle = left + WIDE_WIDTH / 2;
    menu->textShift = 0;
    menu->shaking = SHAKE_NONE;
    for (i = 0; i < BUTTON_COUNT; i++) {
        SetButtonLook(menu, i, i == button ? LOOK_SELECTED_A : LOOK_GREYED, FALSE);
    }
    for (i = 0; i < WIDE_ACTOR_ARROW_UP; i++) {
        menu->wide[i] =
            CreateSprite(menu, menu->chars[(i / 2 == 1 ? PIECE_WIDE_MIDDLE_TOP : PIECE_WIDE_END_TOP) + i % 2],
                         menu->palettes[button], left + PIECE_HALF + (i / 2) * PIECE_HALF * 2,
                         top + PIECE_HALF + (i % 2) * PIECE_HALF * 2, 1);
        // The right end is the left one flipped
        ClActor_SetFlip(menu->wide[i], FLIP_HORIZONTAL, i / 2 == WIDE_PIECES - 1);
    }
    menu->wide[WIDE_ACTOR_ARROW_UP] = CreateSprite(menu, menu->chars[PIECE_ARROW_UP], menu->palettes[button],
                                                   menu->panelMiddle, place->y - ARROW_GAP, 1);
    menu->wide[WIDE_ACTOR_ARROW_DOWN] = CreateSprite(menu, menu->chars[PIECE_ARROW_DOWN], menu->palettes[button],
                                                     menu->panelMiddle, place->y + ARROW_GAP, 1);
    if (kind == PANEL_BERRIES) {
        PlaceSprite(menu->berryIcon, left + BERRY_ICON_X + ICON_OFFSET, place->y + ICON_OFFSET);
        menu->panel = BmpWin_CreateDynamic(TEXT_BG, (left + BERRY_TEXT_OFFSET) / 8, place->y / 8 - TEXT_HEIGHT / 2,
                                           BERRY_TEXT_WIDTH, TEXT_HEIGHT, TEXT_PALETTE_ROW, TRUE);
    } else {
        menu->panel = BmpWin_CreateDynamic(TEXT_BG, (left + ENTRY_TEXT_OFFSET) / 8, place->y / 8 - TEXT_HEIGHT / 2,
                                           ENTRY_TEXT_WIDTH, TEXT_HEIGHT, TEXT_PALETTE_ROW, TRUE);
    }
    menu->above = BmpWin_CreateDynamic(TEXT_BG, left / 8, (place->y - NEIGHBOUR_ABOVE) / 8, NEIGHBOUR_WIDTH,
                                       NEIGHBOUR_HEIGHT, TEXT_PALETTE_ROW, TRUE);
    menu->below = BmpWin_CreateDynamic(TEXT_BG, left / 8, (place->y + NEIGHBOUR_BELOW) / 8, NEIGHBOUR_WIDTH,
                                       NEIGHBOUR_HEIGHT, TEXT_PALETTE_ROW, TRUE);
    if (LIST_SHADOW) {
        PaperWhite2_ScreenShadow_Show(menu->panelMiddle, place->y, SHADOW_RADIUS_X, SHADOW_RADIUS_Y);
    }
    ShowButtons();
    DrawPanel(menu);
}

// The list's input: TRUE once a row is chosen (the berry in sBerryFed, the entry's value in sEntryChosen), or with B
// when the list is the menu's only choice (the result then Run). Up and Down go round the ends. The key toward the pair
// (Right in Feed's list, Left in Interact's) is B too, and the key away from it can't go anywhere: the list shakes, as
// it does for A on an entry used up (or on a berry when Feed is: its list opened as the only choice). A choice made is
// remembered for the actor: Feed's mark, or the entry's
static BOOL UpdatePanel(InteractMenu *menu, u32 typed, u32 pressed) {
    BOOL berries = menu->panelKind == PANEL_BERRIES;

    if (pressed & (berries ? PAD_KEY_RIGHT : PAD_KEY_LEFT)) {
        pressed |= PAD_BUTTON_B;
    } else if (pressed & (berries ? PAD_KEY_LEFT : PAD_KEY_RIGHT)) {
        StartShake(menu, SHAKE_PANEL);
        return FALSE;
    }
    if (pressed & PAD_BUTTON_A) {
        if (berries ? IsUsedUp(menu, BUTTON_FEED) : IsEntryUsed(menu, menu->row)) {
            StartShake(menu, SHAKE_PANEL);
            return FALSE;
        }
        if (berries) {
            sBerryFed = GetBerry(menu->bag, menu->row, NULL);
            PaperWhite2_Interact_SetLastBerry(menu->gameData, sBerryFed);
            PaperWhite2_Interact_SetMarks(menu->actorId,
                                          PaperWhite2_Interact_GetMarks(menu->actorId) | INTERACT_MARK_FED);
            *menu->result = INTERACT_CHOICE_FEED;
        } else {
            sEntryChosen = sEntries[menu->row].value;
            PaperWhite2_Interact_UseEntry(menu->actorId, sEntryChosen);
            *menu->result = INTERACT_CHOICE_INTERACT;
        }
        GFL_SndSEPlay(SEQ_SE_DECIDE1);
        menu->shaking = SHAKE_NONE;
        ClosePanel(menu);
        return TRUE;
    }
    if (pressed & PAD_BUTTON_B) {
        GFL_SndSEPlay(SEQ_SE_CANCEL1);
        menu->shaking = SHAKE_NONE;
        ClosePanel(menu);
        if (GetOnlyChoice(menu) != CURSOR_NONE) {
            *menu->result = INTERACT_CHOICE_RUN;
            return TRUE;
        }
        return FALSE;
    }
    if ((typed & (PAD_KEY_UP | PAD_KEY_DOWN)) && CountRows(menu) > 1) {
        menu->row = StepRow(menu, (typed & PAD_KEY_UP) ? -1 : 1);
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
        SetButtonLook(menu, old, GetRestLook(menu, old), FALSE);
    }
    SetButtonLook(menu, button, LOOK_SELECTED_A, TRUE);
}

// The others' looks as they are now (greyed once used up), and the cursor off a button that can no longer be chosen
// (the last berry fed, Feed or the entries used up, or the entries cleared) and onto the first of Feed and Interact
// that can, or none. Battle isn't taken, so that A pressed on in a hurry can't start a battle
static void KeepCursorOffered(InteractMenu *menu) {
    u32 old = menu->cursor;
    u32 i;

    for (i = 0; i < BUTTON_COUNT; i++) {
        if (i != old && !menu->colors[i].flashing && menu->colors[i].look != GetRestLook(menu, i)) {
            SetButtonLook(menu, i, GetRestLook(menu, i), FALSE);
        }
    }
    if (old == CURSOR_NONE || CanChoose(menu, old)) {
        return;
    }
    SetButtonLook(menu, old, GetRestLook(menu, old), FALSE);
    menu->cursor = CURSOR_NONE;
    for (i = 0; i < BUTTON_COUNT; i++) {
        if (i != BUTTON_BATTLE && CanChoose(menu, i)) {
            menu->cursor = i;
            SetButtonLook(menu, i, LOOK_SELECTED_A, FALSE);
            return;
        }
    }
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

static BOOL UpdateChoice(InteractMenu *menu);

// Waits for a choice; once it is made the menu hides, unless the script opened it with INTERACT_MENU_STAY
static BOOL WaitChoice(VM *vm, void *data) {
    if (sMenu == NULL) {
        return TRUE;
    }
    if (!UpdateChoice(sMenu)) {
        return FALSE;
    }
    if (!(sMenu->mask & INTERACT_MENU_STAY)) {
        SetShown(FALSE);
    }
    return TRUE;
}

static BOOL UpdateChoice(InteractMenu *menu) {
    u32 pressed = GCTX_HIDGetPressedKeys();
    u32 typed = GCTX_HIDGetTypedKeys();
    u32 i;

    AnimateButtons(menu);
    UpdateShake(menu);
    // A's flash plays out before the choice is made
    if (menu->choosing) {
        if (menu->colors[menu->cursor].flashing) {
            return FALSE;
        }
        menu->choosing = FALSE;
        return Choose(menu, menu->cursor);
    }
    if (menu->panel != NULL) {
        return UpdatePanel(menu, typed, pressed);
    }
    for (i = 0; i < BUTTON_COUNT; i++) {
        if ((pressed & sButtonKeys[menu->place][i]) && IsOffered(menu, i)) {
            // A choice used up can't be made: it shakes
            if (IsUsedUp(menu, i)) {
                StartShake(menu, i);
                return FALSE;
            }
            // Feed's or Interact's key again opens its list at once, without A's flash (the user, 2026-12-18;
            // not Battle's, which can't be backed out of)
            if (menu->cursor == i && i != BUTTON_BATTLE) {
                GFL_SndSEPlay(SEQ_SE_DECIDE1);
                return Choose(menu, i);
            }
            // Battle's key again can't go anywhere: it shakes
            if (menu->cursor == i) {
                StartShake(menu, i);
                return FALSE;
            }
            MoveCursor(menu, i);
            return FALSE;
        }
    }
    if (pressed & PAD_BUTTON_B) {
        GFL_SndSEPlay(SEQ_SE_CANCEL1);
        *menu->result = INTERACT_CHOICE_RUN;
        return TRUE;
    }
    if ((pressed & PAD_BUTTON_A) && menu->cursor != CURSOR_NONE && CanChoose(menu, menu->cursor)) {
        GFL_SndSEPlay(SEQ_SE_DECIDE1);
        FlashButton(menu, menu->cursor);
        menu->choosing = TRUE;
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

// Over the actor, or a friendly wanderer met (its actor ID from WANDERER_ACTOR_FIRST, paperwhite2/wanderers.h)
static BOOL StartEmote(FieldScriptEnv *env, u32 actorId, u32 bubble) {
    MMSys *system = GetScrEnvActorSys(env);
    FieldActor *actor = FindFieldActor(system, actorId);

    if (!FollowingTalk_GetBubble(system, bubble, &sEmote.bubble)) {
        return FALSE;
    }
    if (actor != NULL ? !FollowingEffects_EmoteBegin(actor, sEmote.bubble.emote)
                      : !PaperWhite2_WanderersEmote(actorId, sEmote.bubble.emote)) {
        return FALSE;
    }
    sEmote.actor = actor;
    sEmote.index = 0;
    sEmote.age = 0;
    HideButtons();
    return TRUE;
}

// RECALL's start, once no effect plays: on the map's actor of the ID, or a friendly wanderer met. FALSE while it can't
// start yet
static BOOL StartRecall(void) {
    FieldActor *actor;

    if (FollowingEffects_IsBusy()) {
        return FALSE;
    }
    actor = FindFieldActor(sRecall.system, sRecall.actorId);
    if (actor != NULL) {
        return FollowingEffects_RecallActor(actor, sRecall.ball);
    }
    return PaperWhite2_WanderersRecall(sRecall.actorId, sRecall.ball);
}

// Its start waited for (a wanderer's sprite still loading after a nickname's screen, the follower's own effect), then
// its end
static BOOL WaitRecall(VM *vm, void *data) {
    if (!sRecall.started) {
        if (StartRecall()) {
            sRecall.started = TRUE;
            *sRecall.result = TRUE;
        } else if (++sRecall.wait >= RECALL_WAIT_MAX) {
            return TRUE;
        }
        return FALSE;
    }
    return !FollowingEffects_IsBusy();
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
        sSuspended.on = FALSE;
        OpenMenu(env, arg1, arg2);
        *result = TRUE;
        return FALSE;
    case INTERACT_ACTION_MENU_CHOOSE:
        ResumeMenu(env);
        if (sMenu == NULL) {
            *result = INTERACT_CHOICE_RUN;
            return FALSE;
        }
        sMenu->result = result;
        sMenu->env = env;
        SetShown(TRUE);
        // The offered set can change between choices (the last berry fed, the entries cleared)
        KeepCursorOffered(sMenu);
        // With one choice alone it is made at once, unless it is used up: Battle's result, or its list open
        if (GetOnlyChoice(sMenu) != CURSOR_NONE && CanChoose(sMenu, GetOnlyChoice(sMenu)) && sMenu->panel == NULL &&
            Choose(sMenu, GetOnlyChoice(sMenu))) {
            if (!(sMenu->mask & INTERACT_MENU_STAY)) {
                SetShown(FALSE);
            }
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
            sEntries[sEntryCount].value = arg2 & ~INTERACT_ENTRY_REPEAT;
            sEntries[sEntryCount].repeats = (arg2 & INTERACT_ENTRY_REPEAT) != 0;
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
        sSuspended.species = arg1;
        *result = arg1;
        return FALSE;
    case INTERACT_ACTION_MENU_HIDE:
        SetShown(FALSE);
        *result = TRUE;
        return FALSE;
    case INTERACT_ACTION_MENU_SHOW:
        ResumeMenu(env);
        SetShown(TRUE);
        *result = TRUE;
        return FALSE;
    case INTERACT_ACTION_SET_CATCH_BONUS:
        PaperWhite2_Interact_SetCatchBonus(arg1);
        *result = arg1;
        return FALSE;
    case INTERACT_ACTION_CATCH_BONUS_FROM_MOOD:
        *result = PaperWhite2_Interact_CatchBonusFromMood(arg1);
        return FALSE;
    case INTERACT_ACTION_WANDERER_END:
        PaperWhite2_WanderersEndMeeting(arg1);
        *result = TRUE;
        return FALSE;
    case INTERACT_ACTION_RECALL:
        sRecall.system = GetScrEnvActorSys(env);
        sRecall.actorId = arg1;
        // (the item's ball ID: the HGSS balls' items are far past their IDs; 0 for an item that isn't a ball)
        sRecall.ball = PML_ItemGetMonsBallID(arg2);
        sRecall.result = result;
        sRecall.wait = 0;
        sRecall.started = FALSE;
        *result = FALSE;
        if (WaitRecall(vm, NULL)) {
            return FALSE;
        }
        VM_SetNativeCallback(vm, WaitRecall);
        return TRUE;
    case INTERACT_ACTION_JOIN:
        // (the script waits for the joining's event where there was room)
        *result = PaperWhite2_Join_Start(env, arg1 != 0 || arg2 != 0, arg1 | ((u32)arg2 << 16));
        return *result != JOIN_NONE;
    }
    *result = 0;
    return FALSE;
}
