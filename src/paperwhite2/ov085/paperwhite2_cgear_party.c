#define CGEAR_PAGES_PARTY

#include "types.h"
#include "constants/arc.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/pokemon.h"
#include "constants/sound.h"
#include "constants/species.h"
#include "constants/text_banks.h"
#include "field/app_call.h"
#include "field/field.h"
#include "field/field_script.h"
#include "field/field_script_event.h"
#include "field/hidden_event.h"
#include "field/player_action.h"
#include "field/player_state.h"
#include "field/zone.h"
#include "gfl/arc.h"
#include "gfl/bg_sys.h"
#include "gfl/clact.h"
#include "gfl/heap.h"
#include "gfl/key.h"
#include "gfl/msg.h"
#include "gfl/sound.h"
#include "gfl/str.h"
#include "gfl/touchpanel.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nnsys/g2d.h"
#include "paperwhite2/cgear_event.h"
#include "paperwhite2/cgear_pages.h"
#include "paperwhite2/field_moves.h"
#include "paperwhite2/icon_palettes.h"
#include "paperwhite2/prestige.h"
#include "paperwhite2/species.h"
#include "pml/item.h"
#include "pml/poke_party.h"
#include "save/bag.h"
#include "save/pokedex_savedata.h"
#include "system/app_menu_common.h"
#include "system/game_data.h"
#include "system/game_event.h"
#include "system/game_system.h"
#include "system/poke_icon.h"
#include "system/printsys.h"
#include "system/str_tool.h"
#include "system/wordset.h"
#include "text/script/global_10130.h"
#include "text/system/btl_main_11.h"
#include "text/system/dexnav.h"

// Paper White 2: the C-Gear's Party page, in overlay 85 (the Funfest mission view's, a shell) with its own copies of
// the pages' host and bars, under the names CGEAR_PAGES_PARTY gives them: a slot for each party Pokémon with its icon,
// its held item's mark, nickname, level, HP bar and HP. A slot with a Pokémon has a frame, party_slot.png, under the
// art; the nickname, level and HP are drawn into the art in its text colours, the HP bar and a prestige level (the
// party list's gold and black, paperwhite2/prestige.h) over it on the bezel's BG in the game's colours; a Pokémon with
// a status condition (or fainted) shows the party list's badge for it in the level's place, as the party list does.
// Touching a Pokémon selects it (its frame in party_slot.png's selected colours) and opens its menu, the party screen's
// in the field (docs/paperwhite2/plugins.md, C-Gear, "Party's menu"). See include/paperwhite2/cgear_pages.h

#define SLOT_COUNT 6
#define SLOT_WIDTH_TILES 13
#define SLOT_HEIGHT_TILES 5
#define SLOT_HEIGHT (SLOT_HEIGHT_TILES * 8)
// Each slot's top left corner (pixels): two columns, three rows, 104 by 40 (party_slot.png's hexagon inside it, its
// rows 1-38). Paper White 2: the block of six centred down between the user's bars of 2026-12-01 (the status bar's
// art to y 25, the tab bar's from y 169, so y 26-168), the hexagons' 118 rows from y 38: 12 rows clear above them and
// 13 below (the middle is half a pixel off). The slots are SLOT_TOP_SHIFT under the 8 pixel grid; the frames' BG is
// scrolled by it and everything else is placed to the pixel (the canvases below)
#define SLOT_TOP 37
#define SLOT_TOP_SHIFT (SLOT_TOP % 8)
static const u8 sSlotX[SLOT_COUNT] = { 24, 128, 24, 128, 24, 128 };
static const u8 sSlotY[SLOT_COUNT] = {
    SLOT_TOP,
    SLOT_TOP,
    SLOT_TOP + SLOT_HEIGHT,
    SLOT_TOP + SLOT_HEIGHT,
    SLOT_TOP + SLOT_HEIGHT * 2,
    SLOT_TOP + SLOT_HEIGHT * 2,
};
// The places in a slot (pixels from its corner), after the mockup in the small font: the nickname right of the icon,
// the HP bar under it, and the level under the icon with the HP right-aligned under the bar; each text's y is its
// box's, the small font CGEAR_FONT_DROP lower, its letters TEXT_HEIGHT rows from there. Over the art: the nickname from
// the slot's 41, 7, the line's level from 16, 27 and the HP right-aligned to 89. On the bezel's BG in the game's
// colours: the HP bar at 41, 19, 48 by 3, and a prestige level where the line's level is. Each is drawn on a canvas of
// the cells its pixels cover at the slot's place: with SLOT_TOP_SHIFT 5 the name's are rows 1-2 from the slot's grid
// row (its top's), the HP bar's row 3, the line's and a prestige level's rows 4-5, so a slot takes 5 rows of cells
// (its row 5 is the next slot's grid row, whose row 0 that slot leaves free) and 53 characters
#define TEXT_HEIGHT 10
#define NAME_LEFT 41
#define NAME_TOP (5 + CGEAR_FONT_DROP)
#define LINE_LEFT 16
#define LINE_TOP (25 + CGEAR_FONT_DROP)
#define HP_RIGHT 89
#define HP_BAR_LEFT 41
#define HP_BAR_TOP 19
#define HP_BAR_WIDTH 48
#define HP_BAR_HEIGHT 3
// A canvas's first row and its rows (from the slot's grid row) for pixels from top, height rows, of a slot
#define CELL_ROW(top) ((SLOT_TOP_SHIFT + (top)) / 8)
#define CELL_ROWS(top, height) (CELL_ROW((top) + (height) - 1) - CELL_ROW(top) + 1)
#define NAME_COLUMN 5
#define NAME_WIDTH 8
#define NAME_ROW CELL_ROW(NAME_TOP)
#define NAME_HEIGHT CELL_ROWS(NAME_TOP, TEXT_HEIGHT)
#define LINE_COLUMN 2
#define LINE_WIDTH 10
#define LINE_ROW CELL_ROW(LINE_TOP)
#define LINE_HEIGHT CELL_ROWS(LINE_TOP, TEXT_HEIGHT)
#define HP_COLUMN 5
#define HP_WIDTH 7
#define HP_ROW CELL_ROW(HP_BAR_TOP)
#define HP_HEIGHT CELL_ROWS(HP_BAR_TOP, HP_BAR_HEIGHT)
#define PRESTIGE_WIDTH 5
// The places in the canvases
#define NAME_X (NAME_LEFT - NAME_COLUMN * 8)
#define NAME_Y (SLOT_TOP_SHIFT + NAME_TOP - NAME_ROW * 8)
#define LEVEL_X (LINE_LEFT - LINE_COLUMN * 8)
#define LEVEL_Y (SLOT_TOP_SHIFT + LINE_TOP - LINE_ROW * 8)
#define HP_RIGHT_X (HP_RIGHT - LINE_COLUMN * 8)
#define HP_BAR_X (HP_BAR_LEFT - HP_COLUMN * 8)
#define HP_BAR_Y (SLOT_TOP_SHIFT + HP_BAR_TOP - HP_ROW * 8)
#define SLOT_CHARS                                                                                                     \
    (NAME_WIDTH * NAME_HEIGHT + LINE_WIDTH * LINE_HEIGHT + HP_WIDTH * HP_HEIGHT + PRESTIGE_WIDTH * LINE_HEIGHT)
// A status condition's badge (the party list's, ARCID_APP_MENU_COMMON's status icons: 32 by 8 each, in the order of
// AppMenuCommon_GetStatusIcon's values), in place of the level, drawn on the prestige level's canvas: from the slot's
// (16, 28), its 6 rows of art (y 28-33) on the level's letters (y 27-33), as low as can be. That canvas's palette row
// (CGEAR_PAGE_ROW_PARTY_CONDITIONS) is the badges' colours with a prestige level's two in their free entries 1 and 4,
// so that a badge and a level never need another row: the canvas's characters land at once, its screen in a VBlank,
// and with a row of their own a new badge showed in the game colours' row for the frames between (4 in py-desmume)
#define CONDITION_X (LINE_LEFT - LINE_COLUMN * 8)
#define CONDITION_Y (SLOT_TOP_SHIFT + 28 - LINE_ROW * 8)
#define CONDITION_WIDTH_TILES 4
#define CONDITION_SIZE (CONDITION_WIDTH_TILES * CGEAR_TILE_SIZE)
#define PRESTIGE_LETTER 1
#define PRESTIGE_SHADOW 4
#define PRESTIGE_COLOR PRINT_COLOR(PRESTIGE_LETTER, PRESTIGE_SHADOW, 0)
// The icon's center, from the slot's corner: its art centred there (CGearPage_CentreIcon)
#define ICON_CENTER_X 22
#define ICON_CENTER_Y 13

// An icon's two frames, 32 by 32 each; the shown frame changes every ICON_FRAME_TIME frames, as the party list's
#define ICON_FRAME_SIZE CGEAR_ICON_FRAME_SIZE
#define ICON_SIZE (ICON_FRAME_SIZE * 2)
#define ICON_FRAME_TIME 16
// How often the slots check the party for changes (HP lost to poison while walking)
#define REFRESH_FRAMES 30

// The held item's mark (the party list's: ARCID_APP_MENU_COMMON's item icon, sequence 0 an item and 1 mail), 8 right
// of and 8 below the icon's actor, as the party list's plates put it (plist_plate.c: the icon at 24, 16 and the mark
// at 32, 24), in front of the icon, in its own OBJ row; the sub screen's OBJs are mapped as the status icons' (32 KB)
#define ITEM_MARK_OFFSET 8
#define ITEM_MARK_OBJ_ROW 6
#define ITEM_MARK_MAPPING 0
#define ITEM_MARK_SEQUENCE_MAIL 1

// The menu's buttons (party_menu.png): a button is 8 by 2 cells, from the piece's cell (0, 0), pressed from (0, 2);
// the panel round them its 3 by 3 cells from (8, 0), one cell all round. The buttons go in one column for up to
// MENU_ONE_COLUMN_MAX, else two, edge to edge, the panel centred on the screen. Up to MENU_BUTTON_MAX buttons (the
// party screen's field menu has at most 5 and the field moves 7): each button's label is a canvas of the cells its
// letters cover, the rest of the button the piece's own cells
#define MENU_BUTTON_WIDTH 8
#define MENU_BUTTON_HEIGHT 2
#define MENU_PANEL_SRC_X 8
#define MENU_ROWS_MAX 6
#define MENU_BUTTON_MAX (MENU_ROWS_MAX * 2)
#define MENU_ONE_COLUMN_MAX 4
#define SCREEN_WIDTH_TILES 32
#define SCREEN_HEIGHT_TILES 24
// The label's box in a button, the small font CGEAR_FONT_DROP lower (its letters TEXT_HEIGHT rows from there)
#define MENU_TEXT_Y ((MENU_BUTTON_HEIGHT * 8 - TEXT_HEIGHT) / 2 + CGEAR_FONT_DROP)
// How long a pressed button shows before its action, and the selected slot's flashing while the Pokémon to switch
// with or to share HP with is chosen
#define MENU_PRESS_FRAMES 8
#define CHOOSE_FLASH_FRAMES 8

// The moves usable outside battle (plist_sys.c's sHMMoves), each at its kind: CheckAllowHMEvent's and CreateHMEvent's,
// the party screen's result less FIELD_MOVE_RESULT_FIRST; Milk Drink and Soft-Boiled share HP in the party
#define FIELD_MOVE_KINDS 13
#define FIELD_MOVE_KIND_FLY HM_EVENT_FLY
#define FIELD_MOVE_KIND_MILK_DRINK 11
#define FIELD_MOVE_KIND_SOFTBOILED 12
#define HM_COUNT 6
enum {
    HM_NOT_LISTED,
    HM_LEARNABLE,
    HM_CHOSEN,
};
static const u16 sFieldMoves[FIELD_MOVE_KINDS] = {
    MOVE_CUT, MOVE_SURF,        MOVE_WATERFALL, MOVE_STRENGTH, MOVE_FLY,        MOVE_FLASH,      MOVE_TELEPORT,
    MOVE_DIG, MOVE_SWEET_SCENT, MOVE_CHATTER,   MOVE_DIVE,     MOVE_MILK_DRINK, MOVE_SOFTBOILED,
};

// What the buttons do: the Pokémon's menu (the party screen's in the field: SUMMARY, SWITCH, ITEM or MAIL, the field
// moves, POKéDEX, CANCEL) and the item's (GIVE, TAKE, or for mail READ; CANCEL)
enum {
    MENU_SUMMARY,
    MENU_SWITCH,
    MENU_ITEM,
    MENU_MAIL,
    MENU_MOVE,
    MENU_POKEDEX,
    MENU_CANCEL,
    MENU_GIVE,
    MENU_TAKE,
    MENU_READ,
    MENU_ACTION_COUNT,
};
// Each one's label in the party screen's text (TEXT_BANK_BTL_MAIN_11); a move's is its name
static const u16 sMenuLabels[MENU_ACTION_COUNT] = {
    BtlMain11_Text_Summary, BtlMain11_Text_Switch, BtlMain11_Text_Item, BtlMain11_Text_Mail,   0,
    BtlMain11_Text_Pokedex, BtlMain11_Text_Cancel, BtlMain11_Text_Give, BtlMain11_Text_Take_2, BtlMain11_Text_Read,
};

// What the page is doing: showing the slots, a Pokémon's menu or its item's open, or choosing the Pokémon to switch
// with or to share HP with
enum {
    PARTY_STATE_SLOTS,
    PARTY_STATE_MENU,
    PARTY_STATE_ITEM_MENU,
    PARTY_STATE_SWITCH,
    PARTY_STATE_SHARE,
};

// What CGEAR_REQUEST_PARTY's appParam asks the field for (CGearParty_CreateEvent): an action, the Pokémon's slot and
// the action's argument (a move's kind, the slot to share HP with, a message)
enum {
    PARTY_ACTION_GIVE,
    PARTY_ACTION_TAKE,
    PARTY_ACTION_READ,
    PARTY_ACTION_MOVE,
    PARTY_ACTION_SHARE,
    PARTY_ACTION_MESSAGE,
};
#define PARTY_REQUEST(action, slot, arg) ((action) | (slot) << 8 | (arg) << 16)
#define PARTY_REQUEST_ACTION(param) ((param) & 0xff)
#define PARTY_REQUEST_SLOT(param) ((param) >> 8 & 0xff)
#define PARTY_REQUEST_ARG(param) ((u32)(param) >> 16)

typedef struct {
    u16 species;
    u16 hp;
    u16 maxHp;
    // The level shown (100 plus a prestige level), and whether it is a prestige level
    u16 level;
    u8 egg;
    u8 prestige;
    // The status condition's badge (APP_STATUS_ICON_*)
    u8 condition;
    u32 personality;
    // The held item, for its mark
    u16 item;
} CGearPartyShown;

typedef struct {
    u8 action;
    u16 move;
} CGearPartyButton;

typedef struct {
    // party_menu.png, its colours and its tiles' first character (on the bezel's BG), while the menu is open
    CGearArtPiece *piece;
    MsgData *labels;
    MsgData *moveNames;
    StrBuf *label;
    u16 colours[CGEAR_PALETTE_SIZE / sizeof(u16)];
    u16 firstChar;
    // The labels' canvases' next character: after the page's, to the change's clock (CGEAR_SWAP_CLOCK_FIRST_CHAR),
    // then the loading screen's, which nothing else uses while the page shows
    u16 nextChar;
    u8 count;
    u8 columns;
    u8 x;
    u8 y;
    u8 width;
    u8 height;
    CGearPartyButton buttons[MENU_BUTTON_MAX];
    CGearCanvas labelCanvases[MENU_BUTTON_MAX];
    u8 hasLabel[MENU_BUTTON_MAX];
} CGearPartyMenu;

struct CGearParty {
    CGearPageContext *context;
    PokeParty *party;
    CGearCanvas names[SLOT_COUNT];
    CGearCanvas lines[SLOT_COUNT];
    CGearCanvas hpBars[SLOT_COUNT];
    CGearCanvas prestige[SLOT_COUNT];
    CGearPartyShown shown[SLOT_COUNT];
    ClActor *icons[SLOT_COUNT];
    ClActor *itemMarks[SLOT_COUNT];
    u32 iconChars;
    u32 iconCells;
    u32 itemChars;
    u32 itemCells;
    u32 itemPalette;
    // The status condition badges' file (their characters), and the prestige canvas's colours (sent from here: a
    // DMA can't read the stack)
    void *conditionFile;
    NNSG2dCharacterData *conditions;
    u16 prestigeColours[CGEAR_PALETTE_SIZE / sizeof(u16)];
    u16 iconColours[SLOT_COUNT][ICON_BATTLE_COLOURS];
    CGearPartyMenu menu;
    u8 count;
    // The next slot whose icon to load and the next to draw, one a frame each so that no frame reads every icon or
    // prints every slot's text (the small font reads its letters from the file)
    u8 nextIcon;
    u8 nextDraw;
    u8 frame;
    u8 frameWait;
    u8 refreshWait;
    // The slots whose Pokémon changed, their icons hidden in the last update, to load in this one: never into the
    // characters or palette row of an icon on the screen
    u8 reloads;
    // PARTY_STATE_*, the selected Pokémon's slot, the button pressed (MENU_BUTTON_MAX for none) and the frames until
    // its action, and the frames until the selected slot's frame flashes again
    u8 state;
    u8 selected;
    u8 pressed;
    u8 pressWait;
    u8 flashWait;
    u8 flashOn;
};

// The slot's icon, while its OBJ is hidden: its two frames, centred by their art, into its place of the icons'
// characters, its colours (normal or shiny) into the OBJ row of its slot
static void CGearParty_LoadIcon(CGearParty *party, u32 slot, PartyPkm *pkm) {
    BoxPkm *boxPkm = PokeParty_ToBoxPkm(pkm);
    void *file =
        GFL_ArcSysReadHeapNew(ARCID_POKEICON, PaperWhite2_GetIconBattleFileOfPkm(boxPkm), party->context->heapId);
    NNSG2dCharacterData *chars;
    NNSG2dImagePaletteProxy proxy;

    NNS_G2dGetUnpackedCharacterData(file, &chars);
    CGearPage_CentreIcon(chars->pRawData, 2, party->context->heapId);
    ClActSys_WriteCharData(party->iconChars, chars->pRawData, ICON_SIZE, slot * ICON_SIZE, CLACT_VRAM_SUB);
    GFL_HeapFree(file);
    PaperWhite2_ReadIconColoursOfPkm(party->iconColours[slot], boxPkm);
    DC_FlushRange(party->iconColours[slot], sizeof(party->iconColours[slot]));
    GXS_LoadOBJPltt(party->iconColours[slot], slot * CGEAR_PALETTE_SIZE, CGEAR_PALETTE_SIZE);
    ClActor_GetPlttProxy(party->icons[slot], &proxy);
    proxy.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] = slot * CGEAR_PALETTE_SIZE;
    ClActor_SetPlttProxy(party->icons[slot], &proxy);
    ClActor_SetPalette(party->icons[slot], 0, TRUE);
    ClActor_SetVisible(party->icons[slot], TRUE);
    ClActor_SetVisible(party->itemMarks[slot], party->shown[slot].item != 0);
}

// Points each icon at its frame
static void CGearParty_ShowFrame(CGearParty *party) {
    u32 i;

    for (i = 0; i < party->count; i++) {
        NNSG2dImageProxy proxy;

        ClActSys_GetCharProxy(party->iconChars, &proxy);
        proxy.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] += i * ICON_SIZE + party->frame * ICON_FRAME_SIZE;
        ClActor_SetImageProxy(party->icons[i], &proxy);
    }
}

static void CGearParty_DrawSlot(CGearParty *party, u32 slot, PartyPkm *pkm) {
    CGearPageContext *context = party->context;
    CGearCanvas *name = &party->names[slot];
    CGearCanvas *line = &party->lines[slot];
    CGearCanvas *hpBar = &party->hpBars[slot];
    CGearCanvas *prestige = &party->prestige[slot];
    CGearPartyShown *shown = &party->shown[slot];

    CGearCanvas_Clear(name);
    CGearCanvas_Clear(line);
    CGearCanvas_Clear(hpBar);
    CGearCanvas_Clear(prestige);
    loadPokemonNicknameToStrbuf(context->wordSet, 0, pkm);
    CGearCanvas_Print(name, context->font, CGearPage_Format(context, Dexnav_Text_Name), NAME_X, NAME_Y,
                      CGEAR_TEXT_COLOR, FALSE);
    if (!shown->egg) {
        u32 filled = shown->maxHp != 0 ? (shown->hp * HP_BAR_WIDTH + shown->maxHp - 1) / shown->maxHp : 0;
        u8 colour = shown->hp * 2 > shown->maxHp   ? CGEAR_GAME_HP_GREEN
                    : shown->hp * 5 > shown->maxHp ? CGEAR_GAME_HP_YELLOW
                                                   : CGEAR_GAME_HP_RED;

        CGearCanvas_Fill(hpBar, HP_BAR_X, HP_BAR_Y, HP_BAR_WIDTH, HP_BAR_HEIGHT, CGEAR_GAME_HP_EMPTY);
        CGearCanvas_Fill(hpBar, HP_BAR_X, HP_BAR_Y, filled, HP_BAR_HEIGHT, colour);
        WordSetNumber(context->wordSet, 0, shown->level, 3, NUM_PAD_NONE, TRUE);
        if (shown->condition != APP_STATUS_ICON_NONE) {
            CGearCanvas_DrawImage(prestige, (const u8 *)party->conditions->pRawData + shown->condition * CONDITION_SIZE,
                                  CONDITION_WIDTH_TILES, 1, CONDITION_X, CONDITION_Y, CGEAR_PAGE_ROW_PARTY_CONDITIONS,
                                  context->heapId);
        } else if (shown->prestige) {
            CGearCanvas_Print(prestige, context->font, CGearPage_Format(context, Dexnav_Text_CGearPartyLevel), LEVEL_X,
                              LEVEL_Y, PRESTIGE_COLOR, FALSE);
        } else {
            CGearCanvas_Print(line, context->font, CGearPage_Format(context, Dexnav_Text_CGearPartyLevel), LEVEL_X,
                              LEVEL_Y, CGEAR_TEXT_COLOR, FALSE);
        }
        WordSetNumber(context->wordSet, 0, shown->hp, 3, NUM_PAD_NONE, TRUE);
        WordSetNumber(context->wordSet, 1, shown->maxHp, 3, NUM_PAD_NONE, TRUE);
        CGearCanvas_Print(line, context->font, CGearPage_Format(context, Dexnav_Text_CGearHp), HP_RIGHT_X, LEVEL_Y,
                          CGEAR_TEXT_COLOR, TRUE);
    }
    CGearCanvas_Flush(name);
    CGearCanvas_Flush(line);
    CGearCanvas_Flush(hpBar);
    CGearCanvas_Flush(prestige);
    // The held item's mark, mail's for mail, shown with the icon
    ClActor_SetSequence(party->itemMarks[slot], PML_ItemIsMail(shown->item) ? ITEM_MARK_SEQUENCE_MAIL : 0);
    ClActor_SetVisible(party->itemMarks[slot], shown->item != 0 && slot < party->nextIcon);
}

// Reads what a slot shows; TRUE if it changed since it was drawn
static BOOL CGearParty_ReadSlot(CGearParty *party, u32 slot, PartyPkm *pkm) {
    CGearPartyShown now;

    // Cleared first, the padding too, since a slot is compared with what it showed byte by byte
    MI_CpuFill8(&now, 0, sizeof(CGearPartyShown));
    now.species = PokeParty_GetParam(pkm, PKM_PARAM_SPECIES, NULL);
    now.hp = PokeParty_GetParam(pkm, PKM_PARAM_HP, NULL);
    now.maxHp = PokeParty_GetParam(pkm, PKM_PARAM_MAX_HP, NULL);
    now.level = PaperWhite2_GetShownLevel(PokeParty_ToBoxPkm(pkm));
    now.prestige = PaperWhite2_HasPrestige(PokeParty_ToBoxPkm(pkm));
    now.egg = PokeParty_GetParam(pkm, PKM_PARAM_IS_EGG, NULL);
    now.condition = AppMenuCommon_GetStatusIcon(pkm);
    now.personality = PokeParty_GetParam(pkm, PKM_PARAM_PID, NULL);
    now.item = PokeParty_GetParam(pkm, PKM_PARAM_ITEM, NULL);
    if (MI_CpuComp8(&now, &party->shown[slot], sizeof(CGearPartyShown)) == 0) {
        return FALSE;
    }
    party->shown[slot] = now;
    return TRUE;
}

void CGearParty_PutFrames(CGearPageContext *context, const CGearArtPiece *frame, u32 firstChar, u32 row) {
    u32 count = PokeParty_GetPkmCount(GameData_GetParty(context->gameData));
    u32 i;

    // The frames' cells on the 8 pixel grid, the BG scrolled down to the slots' place
    GFL_BGSysMoveBGReq(CGEAR_BG_LAYER, BG_MOVE_SET_Y, -SLOT_TOP_SHIFT);
    for (i = 0; i < count; i++) {
        CGearArt_Put(frame, CGEAR_BG_LAYER, firstChar, row, sSlotX[i] / 8, sSlotY[i] / 8, 0, 0, SLOT_WIDTH_TILES,
                     SLOT_HEIGHT_TILES);
    }
}

// A slot's frame in its colours or selected (party_slot.png's second palette, CGEAR_PAGE_ROW_PANELS' next row)
static void CGearParty_SetSlotSelected(u32 slot, BOOL selected) {
    GFL_BGSysSetScrPaletteNo(CGEAR_BG_LAYER, sSlotX[slot] / 8, sSlotY[slot] / 8, SLOT_WIDTH_TILES, SLOT_HEIGHT_TILES,
                             CGEAR_PAGE_ROW_PANELS + (selected ? 1 : 0));
    CGearScreens_Queue(CGEAR_BG_LAYER);
}

CGearParty *CGearParty_Create(CGearPageContext *context) {
    CGearParty *party =
        GFL_HeapAllocate(context->heapId, sizeof(CGearParty), TRUE, "paperwhite2_cgear_party.c", __LINE__);
    ArcTool *arc = GFL_ArcSysCreateFileHandle(ARCID_POKEICON, context->heapId);
    ClActorSetup setup;
    CGearArtPiece *gameColours;
    NNSG2dPaletteData *palette;
    void *file;
    u32 i;

    party->context = context;
    party->party = GameData_GetParty(context->gameData);
    party->count = PokeParty_GetPkmCount(party->party);
    party->pressed = MENU_BUTTON_MAX;
    party->iconCells =
        ClActSys_LoadCellAnims(arc, PokeIcon_GetCellFile_Sub(), getOBJTileMapping_SubEng(), context->heapId);
    GFL_ArcToolFree(arc);
    party->iconChars = ClActSys_AllocChars(SLOT_COUNT * ICON_SIZE, CLACT_VRAM_SUB, context->heapId);
    arc = GFL_ArcSysCreateFileHandle(ARCID_APP_MENU_COMMON, context->heapId);
    party->conditionFile = GFL_ArcToolReadHeapNew(arc, AppMenuCommon_GetStatusIconCharFile(), context->heapId);
    NNS_G2dGetUnpackedCharacterData(party->conditionFile, &party->conditions);
    file = GFL_ArcToolReadHeapNew(arc, AppMenuCommon_GetStatusIconPaletteFile(), HEAPID_TAIL(context->heapId));
    NNS_G2dGetUnpackedPaletteData(file, &palette);
    MI_CpuCopy16(palette->pRawData, party->prestigeColours, CGEAR_PALETTE_SIZE);
    GFL_HeapFree(file);
    party->itemChars =
        ClActSys_LoadChars(arc, AppMenuCommon_GetItemIconCharFile(), FALSE, CLACT_VRAM_SUB, context->heapId);
    party->itemCells = ClActSys_LoadCellAnims(arc, AppMenuCommon_GetItemIconCellFile(ITEM_MARK_MAPPING),
                                              AppMenuCommon_GetItemIconAnimFile(ITEM_MARK_MAPPING), context->heapId);
    party->itemPalette = ClActSys_LoadPlttRange(arc, AppMenuCommon_GetItemIconPaletteFile(), CLACT_VRAM_SUB,
                                                ITEM_MARK_OBJ_ROW * CGEAR_PALETTE_SIZE, 0, 1, context->heapId);
    GFL_ArcToolFree(arc);

    gameColours = CGearArt_Read(context->arc, CGEAR_ART_GAME_COLOURS, HEAPID_TAIL(context->heapId));
    GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, gameColours->colours, CGEAR_PALETTE_SIZE,
                              CGEAR_PAGE_ROW_GAME * CGEAR_PALETTE_SIZE);
    party->prestigeColours[PRESTIGE_LETTER] = gameColours->colours[CGEAR_GAME_PRESTIGE_LETTER];
    party->prestigeColours[PRESTIGE_SHADOW] = gameColours->colours[CGEAR_GAME_PRESTIGE_SHADOW];
    DC_FlushRange(party->prestigeColours, sizeof(party->prestigeColours));
    GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, party->prestigeColours, CGEAR_PALETTE_SIZE,
                              CGEAR_PAGE_ROW_PARTY_CONDITIONS * CGEAR_PALETTE_SIZE);
    GFL_HeapFree(gameColours);
    MI_CpuFill8(&setup, 0, sizeof(ClActorSetup));
    setup.bgPriority = 1;
    for (i = 0; i < party->count; i++) {
        PartyPkm *pkm = PokeParty_GetPkm(party->party, i);
        u32 x = sSlotX[i] / 8;
        u32 y = sSlotY[i] / 8;
        u32 slotChar = CGearPage_AllocChars(context, SLOT_CHARS);

        CGearCanvas_Init(&party->names[i], CGEAR_BG_ART, x + NAME_COLUMN, y + NAME_ROW, NAME_WIDTH, NAME_HEIGHT,
                         slotChar, CGEAR_ROW_ART, context->heapId);
        CGearCanvas_SetArt(&party->names[i], context->art, x + NAME_COLUMN, y + NAME_ROW, CGEAR_ROW_ART);
        slotChar += NAME_WIDTH * NAME_HEIGHT;
        CGearCanvas_Init(&party->lines[i], CGEAR_BG_ART, x + LINE_COLUMN, y + LINE_ROW, LINE_WIDTH, LINE_HEIGHT,
                         slotChar, CGEAR_ROW_ART, context->heapId);
        CGearCanvas_SetArt(&party->lines[i], context->art, x + LINE_COLUMN, y + LINE_ROW, CGEAR_ROW_ART);
        slotChar += LINE_WIDTH * LINE_HEIGHT;
        CGearCanvas_Init(&party->hpBars[i], CGEAR_BG_BEZEL, x + HP_COLUMN, y + HP_ROW, HP_WIDTH, HP_HEIGHT, slotChar,
                         CGEAR_PAGE_ROW_GAME, context->heapId);
        slotChar += HP_WIDTH * HP_HEIGHT;
        CGearCanvas_Init(&party->prestige[i], CGEAR_BG_BEZEL, x + LINE_COLUMN, y + LINE_ROW, PRESTIGE_WIDTH,
                         LINE_HEIGHT, slotChar, CGEAR_PAGE_ROW_PARTY_CONDITIONS, context->heapId);
        setup.x = sSlotX[i] + ICON_CENTER_X - CGEAR_ICON_SIZE / 2 + CGEAR_ICON_OBJ_LEFT;
        setup.y = sSlotY[i] + ICON_CENTER_Y - CGEAR_ICON_SIZE / 2 + CGEAR_ICON_OBJ_TOP;
        setup.priority = 1;
        party->icons[i] = ClActor_Create(context->unit, party->iconChars, context->palette, party->iconCells, &setup,
                                         CLACT_SURFACE_SUB, context->heapId);
        ClActor_SetAutoAnim(party->icons[i], FALSE);
        ClActor_SetVisible(party->icons[i], FALSE);
        setup.x += ITEM_MARK_OFFSET;
        setup.y += ITEM_MARK_OFFSET;
        setup.priority = 0;
        party->itemMarks[i] = ClActor_Create(context->unit, party->itemChars, party->itemPalette, party->itemCells,
                                             &setup, CLACT_SURFACE_SUB, context->heapId);
        ClActor_SetAutoAnim(party->itemMarks[i], FALSE);
        ClActor_SetVisible(party->itemMarks[i], FALSE);
        CGearParty_ReadSlot(party, i, pkm);
    }
    CGearParty_ShowFrame(party);
    return party;
}

// Frees the menu's labels' canvases
static void CGearParty_FreeLabels(CGearPartyMenu *menu) {
    u32 i;

    for (i = 0; i < MENU_BUTTON_MAX; i++) {
        if (menu->hasLabel[i]) {
            CGearCanvas_Free(&menu->labelCanvases[i]);
            menu->hasLabel[i] = FALSE;
        }
    }
}

// Frees what the menu holds while it is open: its labels' canvases, its piece and texts
static void CGearParty_FreeMenu(CGearPartyMenu *menu) {
    CGearParty_FreeLabels(menu);
    if (menu->piece != NULL) {
        GFL_StrBufFree(menu->label);
        GFL_MsgDataFree(menu->moveNames);
        GFL_MsgDataFree(menu->labels);
        GFL_HeapFree(menu->piece);
        menu->piece = NULL;
    }
}

void CGearParty_Free(CGearParty *party) {
    u32 i;

    CGearParty_FreeMenu(&party->menu);
    for (i = 0; i < party->count; i++) {
        ClActor_Delete(party->itemMarks[i]);
        ClActor_Delete(party->icons[i]);
        CGearCanvas_Free(&party->prestige[i]);
        CGearCanvas_Free(&party->hpBars[i]);
        CGearCanvas_Free(&party->lines[i]);
        CGearCanvas_Free(&party->names[i]);
    }
    GFL_HeapFree(party->conditionFile);
    ClActSys_FreePltt(party->itemPalette);
    ClActSys_FreeCellAnims(party->itemCells);
    ClActSys_FreeChars(party->itemChars);
    ClActSys_FreeChars(party->iconChars);
    ClActSys_FreeCellAnims(party->iconCells);
    GFL_HeapFree(party);
}

BOOL CGearParty_IsReady(CGearParty *party) {
    return party->nextDraw >= party->count;
}

BOOL CGearParty_IsBusy(CGearParty *party) {
    return party->state != PARTY_STATE_SLOTS;
}

// ------------------------------------------------------------------------------------------------ The menu

// A move's kind, FIELD_MOVE_KINDS for a move not used outside battle
static u32 CGearParty_GetMoveKind(u32 move) {
    u32 kind;

    for (kind = 0; kind < FIELD_MOVE_KINDS; kind++) {
        if (sFieldMoves[kind] == move) {
            break;
        }
    }
    return kind;
}

static BOOL CGearParty_Knows(PartyPkm *pkm, u32 move) {
    u32 slot;

    for (slot = 0; slot < 4; slot++) {
        if (PokeParty_GetParam(pkm, PKM_PARAM_MOVE1 + slot, NULL) == move) {
            return TRUE;
        }
    }
    return FALSE;
}

static void CGearParty_AddButton(CGearPartyMenu *menu, u32 action, u32 move) {
    menu->buttons[menu->count].action = action;
    menu->buttons[menu->count].move = move;
    menu->count++;
}

// The Pokémon's field moves, as the party screen's FIELD MOVES lists them: the moves it knows that can be used outside
// battle, then the HMs' moves it can use by learning them (paperwhite2/field_moves.h), in room buttons; when the HMs
// don't all fit, those usable where the player stands first (PaperWhite2_PokeList_AddLearnableHMs)
static void CGearParty_AddFieldMoves(CGearParty *party, PartyPkm *pkm, u32 room) {
    CGearPartyMenu *menu = &party->menu;
    BagSave *bag = GameData_GetBag(party->context->gameData);
    PlayerActionPossibilities action;
    // Each HM: HM_NOT_LISTED, HM_LEARNABLE, or HM_CHOSEN when they don't all fit
    u8 learnable[HM_COUNT];
    u32 count = 0;
    u32 wanted = HM_LEARNABLE;
    u32 slot, hm, pass;

    for (slot = 0; slot < 4; slot++) {
        u32 move = PokeParty_GetParam(pkm, PKM_PARAM_MOVE1 + slot, NULL);

        if (CGearParty_GetMoveKind(move) < FIELD_MOVE_KINDS && room != 0) {
            CGearParty_AddButton(menu, MENU_MOVE, move);
            room--;
        }
    }
    for (hm = 0; hm < HM_COUNT; hm++) {
        u32 move = PML_ItemGetTMMoveID(ITEM_HM01 + hm);

        learnable[hm] = CGearParty_GetMoveKind(move) < FIELD_MOVE_KINDS &&
                                PaperWhite2_FieldMoves_CanUseHM(pkm, bag, move) && !CGearParty_Knows(pkm, move)
                            ? HM_LEARNABLE
                            : HM_NOT_LISTED;
        count += learnable[hm] == HM_LEARNABLE;
    }
    if (count > room) {
        // The usable ones first, then the rest by number
        CalcPlayerActionPossibilities(GSYS_GetField(party->context->gsys), &action);
        count = 0;
        wanted = HM_CHOSEN;
        for (pass = 0; pass < 2; pass++) {
            for (hm = 0; hm < HM_COUNT; hm++) {
                if (learnable[hm] == HM_LEARNABLE && count < room &&
                    (pass != 0 ||
                     CheckAllowHMEvent(CGearParty_GetMoveKind(PML_ItemGetTMMoveID(ITEM_HM01 + hm)), &action) == 0)) {
                    learnable[hm] = HM_CHOSEN;
                    count++;
                }
            }
        }
    }
    for (hm = 0; hm < HM_COUNT; hm++) {
        if (learnable[hm] == wanted) {
            CGearParty_AddButton(menu, MENU_MOVE, PML_ItemGetTMMoveID(ITEM_HM01 + hm));
        }
    }
}

// The menu's buttons for the selected Pokémon: its menu, as the party screen's in the field (an egg's SUMMARY, SWITCH
// and CANCEL), or its item's
static void CGearParty_ListButtons(CGearParty *party) {
    CGearPartyMenu *menu = &party->menu;
    PartyPkm *pkm = PokeParty_GetPkm(party->party, party->selected);
    CGearPartyShown *shown = &party->shown[party->selected];
    BOOL mail = PML_ItemIsMail(PokeParty_GetParam(pkm, PKM_PARAM_ITEM, NULL));
    BOOL pokedex = !PaperWhite2_IsNotInPokedex(shown->species);

    menu->count = 0;
    if (party->state == PARTY_STATE_ITEM_MENU) {
        if (mail) {
            CGearParty_AddButton(menu, MENU_READ, 0);
        } else {
            CGearParty_AddButton(menu, MENU_GIVE, 0);
            CGearParty_AddButton(menu, MENU_TAKE, 0);
        }
    } else {
        CGearParty_AddButton(menu, MENU_SUMMARY, 0);
        CGearParty_AddButton(menu, MENU_SWITCH, 0);
        if (!shown->egg) {
            CGearParty_AddButton(menu, mail ? MENU_MAIL : MENU_ITEM, 0);
            CGearParty_AddFieldMoves(party, pkm, MENU_BUTTON_MAX - menu->count - 1 - pokedex);
            if (pokedex) {
                CGearParty_AddButton(menu, MENU_POKEDEX, 0);
            }
        }
    }
    CGearParty_AddButton(menu, MENU_CANCEL, 0);
}

// The cells of a button's place
static void CGearParty_GetButtonPlace(CGearPartyMenu *menu, u32 button, u32 *x, u32 *y) {
    *x = menu->x + 1 + button % menu->columns * MENU_BUTTON_WIDTH;
    *y = menu->y + 1 + button / menu->columns * MENU_BUTTON_HEIGHT;
}

// A button, normal or pressed: the piece's cells, its label on a canvas of the cells under its letters
static void CGearParty_DrawButton(CGearParty *party, u32 button, BOOL pressed) {
    CGearPageContext *context = party->context;
    CGearPartyMenu *menu = &party->menu;
    CGearPartyButton *entry = &menu->buttons[button];
    CGearCanvas *canvas = &menu->labelCanvases[button];
    u32 srcY = pressed ? MENU_BUTTON_HEIGHT : 0;
    u32 x, y, width, textX, first, cells;

    CGearParty_GetButtonPlace(menu, button, &x, &y);
    CGearArt_Put(menu->piece, CGEAR_BG_BEZEL, menu->firstChar, CGEAR_PAGE_ROW_PARTY_MENU, x, y, 0, srcY,
                 MENU_BUTTON_WIDTH, MENU_BUTTON_HEIGHT);
    if (entry->action == MENU_MOVE) {
        GFL_MsgDataLoadStrbuf(menu->moveNames, entry->move, menu->label);
    } else {
        GFL_MsgDataLoadStrbuf(menu->labels, sMenuLabels[entry->action], menu->label);
    }
    width = GFL_FontGetBlockWidth(menu->label, context->font, 0);
    if (width > MENU_BUTTON_WIDTH * 8) {
        width = MENU_BUTTON_WIDTH * 8;
    }
    textX = (MENU_BUTTON_WIDTH * 8 - width) / 2;
    first = textX / 8;
    cells = (textX + width + 7) / 8 - first;
    if (!menu->hasLabel[button]) {
        // The labels' characters: up to the change's clock, then the loading screen's; a label with no room left
        // shows the button alone
        if (menu->nextChar < CGEAR_SWAP_CLOCK_FIRST_CHAR &&
            menu->nextChar + cells * MENU_BUTTON_HEIGHT > CGEAR_SWAP_CLOCK_FIRST_CHAR) {
            menu->nextChar = CGEAR_LOADING_FIRST_CHAR;
        }
        if (menu->nextChar + cells * MENU_BUTTON_HEIGHT > CGEAR_CHARS_MAX) {
            return;
        }
        CGearCanvas_Init(canvas, CGEAR_BG_BEZEL, x + first, y, cells, MENU_BUTTON_HEIGHT, menu->nextChar,
                         CGEAR_PAGE_ROW_PARTY_MENU, context->heapId);
        menu->nextChar += cells * MENU_BUTTON_HEIGHT;
        menu->hasLabel[button] = TRUE;
    }
    CGearCanvas_Clear(canvas);
    CGearCanvas_DrawPiece(canvas, menu->piece, first, srcY, cells, MENU_BUTTON_HEIGHT, 0, 0, CGEAR_PAGE_ROW_PARTY_MENU,
                          context->heapId);
    CGearCanvas_Print(canvas, context->font, menu->label, textX - first * 8, MENU_TEXT_Y, CGEAR_TEXT_COLOR, FALSE);
    CGearCanvas_Flush(canvas);
}

// Frees the menu's labels and clears its cells; the slots' cells on the bezel's BG (HP bars, levels) come back
static void CGearParty_ClearMenu(CGearParty *party) {
    CGearPartyMenu *menu = &party->menu;
    u32 i;

    CGearParty_FreeLabels(menu);
    if (menu->width == 0) {
        return;
    }
    GFL_BGSysFillScrArea(CGEAR_BG_BEZEL, 0, menu->x, menu->y, menu->width, menu->height, 0);
    for (i = 0; i < party->count; i++) {
        CGearCanvas_Flush(&party->hpBars[i]);
        CGearCanvas_Flush(&party->prestige[i]);
    }
    menu->width = 0;
    CGearScreens_Queue(CGEAR_BG_BEZEL);
}

// Shows the menu of party->state for the selected Pokémon: the panel, sized for its buttons and centred, and the
// buttons
static void CGearParty_ShowMenu(CGearParty *party) {
    CGearPageContext *context = party->context;
    CGearPartyMenu *menu = &party->menu;
    u32 i, j;

    CGearParty_ClearMenu(party);
    if (menu->piece == NULL) {
        menu->piece = CGearArt_Read(context->arc, CGEAR_ART_PARTY_MENU, context->heapId);
        menu->firstChar = context->nextChar;
        CGearArt_LoadTiles(menu->piece, CGEAR_BG_BEZEL, menu->firstChar);
        CGearArt_GetColours(menu->piece, menu->colours, context->theme);
        DC_FlushRange(menu->colours, sizeof(menu->colours));
        GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, menu->colours, CGEAR_PALETTE_SIZE,
                                  CGEAR_PAGE_ROW_PARTY_MENU * CGEAR_PALETTE_SIZE);
        menu->labels = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_BTL_MAIN_11, context->heapId);
        menu->moveNames = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_MOVE_NAMES, context->heapId);
        menu->label = GFL_StrBufCreate(32, context->heapId);
    }
    menu->nextChar = menu->firstChar + menu->piece->tileCount - 1;
    CGearParty_ListButtons(party);
    menu->columns = menu->count > MENU_ONE_COLUMN_MAX ? 2 : 1;
    menu->width = menu->columns * MENU_BUTTON_WIDTH + 2;
    menu->height = (menu->count + menu->columns - 1) / menu->columns * MENU_BUTTON_HEIGHT + 2;
    menu->x = (SCREEN_WIDTH_TILES - menu->width) / 2;
    menu->y = (SCREEN_HEIGHT_TILES - menu->height) / 2;
    for (j = 0; j < menu->height; j++) {
        u32 srcY = j == 0 ? 0 : j == menu->height - 1u ? 2 : 1;

        for (i = 0; i < menu->width; i++) {
            u32 srcX = MENU_PANEL_SRC_X + (i == 0 ? 0 : i == menu->width - 1u ? 2 : 1);

            CGearArt_Put(menu->piece, CGEAR_BG_BEZEL, menu->firstChar, CGEAR_PAGE_ROW_PARTY_MENU, menu->x + i,
                         menu->y + j, srcX, srcY, 1, 1);
        }
    }
    for (i = 0; i < menu->count; i++) {
        CGearParty_DrawButton(party, i, FALSE);
    }
    CGearScreens_Queue(CGEAR_BG_BEZEL);
}

// Closes the menu and ends the selection
static void CGearParty_CloseMenu(CGearParty *party) {
    CGearPartyMenu *menu = &party->menu;

    if (party->state != PARTY_STATE_SLOTS) {
        CGearParty_SetSlotSelected(party->selected, FALSE);
    }
    party->state = PARTY_STATE_SLOTS;
    party->pressed = MENU_BUTTON_MAX;
    CGearParty_ClearMenu(party);
    CGearParty_FreeMenu(menu);
}

// The slot touched, TOUCH_RECT_NONE for none
static int CGearParty_GetTouchedSlot(CGearParty *party) {
    TouchRect rects[SLOT_COUNT + 1];
    u32 i;

    for (i = 0; i < party->count; i++) {
        rects[i].top = sSlotY[i];
        rects[i].bottom = sSlotY[i] + SLOT_HEIGHT - 1;
        rects[i].left = sSlotX[i];
        rects[i].right = sSlotX[i] + SLOT_WIDTH_TILES * 8 - 1;
    }
    rects[party->count].top = TOUCH_RECT_END;
    return GFL_HIDGetTouchPressedRect(rects);
}

// The button touched, MENU_BUTTON_MAX for a touch outside the panel and the panel's count for one in it between
// buttons; -1 with no touch
static int CGearParty_GetTouchedButton(CGearPartyMenu *menu) {
    u32 x, y, column, row;

    if (!GFL_HIDGetTouchPressedPoint(&x, &y)) {
        return -1;
    }
    x /= 8;
    y /= 8;
    if (x < menu->x || y < menu->y || x >= (u32)menu->x + menu->width || y >= (u32)menu->y + menu->height) {
        return MENU_BUTTON_MAX;
    }
    if (x == menu->x || y == menu->y || x == menu->x + menu->width - 1u || y == menu->y + menu->height - 1u) {
        return menu->count;
    }
    column = (x - menu->x - 1) / MENU_BUTTON_WIDTH;
    row = (y - menu->y - 1) / MENU_BUTTON_HEIGHT;
    if (row * menu->columns + column >= menu->count) {
        return menu->count;
    }
    return row * menu->columns + column;
}

// The party screen's checks of a field move that the page can make (the rest need the field's action possibilities,
// CGearParty_CreateEvent): Milk Drink and Soft-Boiled outside the Union Room and the like (IsZoneNormal) and with more
// than a fifth of the user's HP; FALSE with the message's request when they fail
static BOOL CGearParty_CheckShare(CGearParty *party, CGearPageRequest *request) {
    CGearPartyShown *shown = &party->shown[party->selected];
    u32 message = 0;

    if (!IsZoneNormal(PlayerState_GetZoneID(GSYS_GetPlayerState(party->context->gsys)))) {
        message = Global10130_Text_CGearPartyCantUseHere;
    } else if (shown->hp <= shown->maxHp / 5) {
        message = Global10130_Text_CGearPartyNotEnoughHp;
    }
    if (message == 0) {
        return TRUE;
    }
    request->appId = CGEAR_REQUEST_PARTY;
    request->appParam = PARTY_REQUEST(PARTY_ACTION_MESSAGE, party->selected, message);
    return FALSE;
}

// Does what the pressed button does; TRUE with a request for the field
static BOOL CGearParty_DoButton(CGearParty *party, CGearPartyButton *entry, CGearPageRequest *request) {
    u32 slot = party->selected;

    switch (entry->action) {
    case MENU_SUMMARY:
        request->appId = FIELD_APP_POKESTATUS;
        request->appParam = CGEAR_SUMMARY_SLOT_PARAM + slot;
        break;
    case MENU_POKEDEX:
        request->appId = FIELD_APP_POKEDEX_INFO;
        request->appParam = party->shown[slot].species;
        break;
    case MENU_SWITCH:
        // Which Pokémon to switch with: the selected one flashes
        CGearParty_ClearMenu(party);
        party->state = PARTY_STATE_SWITCH;
        return FALSE;
    case MENU_ITEM:
    case MENU_MAIL:
        party->state = PARTY_STATE_ITEM_MENU;
        CGearParty_ShowMenu(party);
        return FALSE;
    case MENU_CANCEL:
        if (party->state == PARTY_STATE_ITEM_MENU) {
            party->state = PARTY_STATE_MENU;
            CGearParty_ShowMenu(party);
        } else {
            CGearParty_CloseMenu(party);
        }
        return FALSE;
    case MENU_GIVE:
        request->appId = CGEAR_REQUEST_PARTY;
        request->appParam = PARTY_REQUEST(PARTY_ACTION_GIVE, slot, 0);
        break;
    case MENU_TAKE:
        request->appId = CGEAR_REQUEST_PARTY;
        request->appParam = PARTY_REQUEST(PARTY_ACTION_TAKE, slot, 0);
        break;
    case MENU_READ:
        request->appId = CGEAR_REQUEST_PARTY;
        request->appParam = PARTY_REQUEST(PARTY_ACTION_READ, slot, 0);
        break;
    case MENU_MOVE: {
        u32 kind = CGearParty_GetMoveKind(entry->move);

        if (kind == FIELD_MOVE_KIND_MILK_DRINK || kind == FIELD_MOVE_KIND_SOFTBOILED) {
            // As the party screen: the Pokémon to share HP with is chosen next
            if (CGearParty_CheckShare(party, request)) {
                CGearParty_ClearMenu(party);
                party->state = PARTY_STATE_SHARE;
                return FALSE;
            }
            break;
        }
        request->appId = CGEAR_REQUEST_PARTY;
        request->appParam = PARTY_REQUEST(PARTY_ACTION_MOVE, slot, kind);
        break;
    }
    }
    CGearParty_CloseMenu(party);
    return TRUE;
}

// The second Pokémon of a switch or of sharing HP touched (or the first again, which ends it)
static BOOL CGearParty_Choose(CGearParty *party, int touched, CGearPageRequest *request) {
    u32 slot = party->selected;
    u32 state = party->state;

    CGearParty_CloseMenu(party);
    if (touched == (int)slot || touched == TOUCH_RECT_NONE) {
        GFL_SndSEPlay(SEQ_SE_CANCEL1);
        return FALSE;
    }
    if (state == PARTY_STATE_SHARE) {
        request->appId = CGEAR_REQUEST_PARTY;
        request->appParam = PARTY_REQUEST(PARTY_ACTION_SHARE, slot, touched);
        return TRUE;
    }
    // As the party screen's switch: the two Pokémon swap places, their held items with them, and the slots show it in
    // the next update (the follower follows the new lead in its next check)
    PokeParty_SwapPkms(party->party, slot, touched, party->context->heapId);
    GFL_SndSEPlay(SEQ_SE_SYS_03);
    party->refreshWait = REFRESH_FRAMES;
    return FALSE;
}

// The menu and the choosing of a second Pokémon: TRUE with a request for the field
static BOOL CGearParty_UpdateMenu(CGearParty *party, CGearPageRequest *request) {
    CGearPartyMenu *menu = &party->menu;
    int touched;

    if (party->pressed != MENU_BUTTON_MAX) {
        if (--party->pressWait != 0) {
            return FALSE;
        }
        touched = party->pressed;
        party->pressed = MENU_BUTTON_MAX;
        return CGearParty_DoButton(party, &menu->buttons[touched], request);
    }
    if (party->state == PARTY_STATE_SWITCH || party->state == PARTY_STATE_SHARE) {
        if (--party->flashWait == 0) {
            party->flashWait = CHOOSE_FLASH_FRAMES;
            party->flashOn ^= 1;
            CGearParty_SetSlotSelected(party->selected, party->flashOn);
        }
        touched = CGearParty_GetTouchedSlot(party);
        if (touched != TOUCH_RECT_NONE || GFL_HIDIsTouchPressed() || (GCTX_HIDGetPressedKeys() & PAD_BUTTON_B)) {
            return CGearParty_Choose(party, touched, request);
        }
        return FALSE;
    }
    touched = CGearParty_GetTouchedButton(menu);
    if (touched == MENU_BUTTON_MAX || (GCTX_HIDGetPressedKeys() & PAD_BUTTON_B)) {
        // A touch outside the panel or B: closed
        GFL_SndSEPlay(SEQ_SE_CANCEL1);
        CGearParty_CloseMenu(party);
    } else if (touched >= 0 && touched < menu->count) {
        GFL_SndSEPlay(SEQ_SE_DECIDE1);
        CGearParty_DrawButton(party, touched, TRUE);
        CGearScreens_Queue(CGEAR_BG_BEZEL);
        party->pressed = touched;
        party->pressWait = MENU_PRESS_FRAMES;
    }
    return FALSE;
}

BOOL CGearParty_Update(CGearParty *party, BOOL active, CGearPageRequest *request) {
    int touched;
    u32 i;

    for (i = 0; i < party->count; i++) {
        if (party->reloads & 1 << i) {
            CGearParty_LoadIcon(party, i, PokeParty_GetPkm(party->party, i));
        }
    }
    party->reloads = 0;
    if (party->nextIcon < party->count) {
        CGearParty_LoadIcon(party, party->nextIcon, PokeParty_GetPkm(party->party, party->nextIcon));
        party->nextIcon++;
    }
    if (party->nextDraw < party->count) {
        CGearParty_DrawSlot(party, party->nextDraw, PokeParty_GetPkm(party->party, party->nextDraw));
        party->nextDraw++;
        CGearScreens_Queue(CGEAR_BG_ART);
        CGearScreens_Queue(CGEAR_BG_BEZEL);
        return FALSE;
    }
    if (++party->frameWait >= ICON_FRAME_TIME) {
        party->frameWait = 0;
        party->frame ^= 1;
        CGearParty_ShowFrame(party);
    }
    if (++party->refreshWait >= REFRESH_FRAMES) {
        BOOL changed = FALSE;

        party->refreshWait = 0;
        for (i = 0; i < party->count; i++) {
            PartyPkm *pkm = PokeParty_GetPkm(party->party, i);
            u16 species = party->shown[i].species;
            u32 personality = party->shown[i].personality;

            if (CGearParty_ReadSlot(party, i, pkm)) {
                if (i < party->nextIcon &&
                    (species != party->shown[i].species || personality != party->shown[i].personality)) {
                    ClActor_SetVisible(party->icons[i], FALSE);
                    ClActor_SetVisible(party->itemMarks[i], FALSE);
                    party->reloads |= 1 << i;
                }
                CGearParty_DrawSlot(party, i, pkm);
                changed = TRUE;
            }
        }
        if (changed) {
            // The menu's panel stays over the slots' cells on the bezel's BG
            if (party->menu.width != 0) {
                CGearParty_ShowMenu(party);
            }
            CGearScreens_Queue(CGEAR_BG_ART);
            CGearScreens_Queue(CGEAR_BG_BEZEL);
        }
    }
    if (!active) {
        // An event (the page's own request among them) closes the menu
        if (party->state != PARTY_STATE_SLOTS) {
            CGearParty_CloseMenu(party);
        }
        return FALSE;
    }
    if (party->state != PARTY_STATE_SLOTS) {
        return CGearParty_UpdateMenu(party, request);
    }
    touched = CGearParty_GetTouchedSlot(party);
    if (touched == TOUCH_RECT_NONE) {
        return FALSE;
    }
    // A Pokémon touched: selected, and its menu
    GFL_SndSEPlay(SEQ_SE_SELECT1);
    party->selected = touched;
    party->state = PARTY_STATE_MENU;
    party->flashWait = CHOOSE_FLASH_FRAMES;
    party->flashOn = TRUE;
    CGearParty_SetSlotSelected(touched, TRUE);
    CGearParty_ShowMenu(party);
    return FALSE;
}

// ------------------------------------------------------------------------------------------------ The field's part

// A message of the party screen's, in the field's message window (SCRID_CGEAR_PARTY_MESSAGE)
static GameEvent *CGearParty_CreateMessage(GameSystem *gsys, Field *field, u32 message, u32 slot, u32 item,
                                           u32 number) {
    GameEvent *event = EventScriptCall_Create(gsys, SCRID_CGEAR_PARTY_MESSAGE, NULL, Field_GetHeapID(field));

    ScriptWork_SetParams(EventScriptCall_GetWork(event), message, slot, item, number);
    return event;
}

// TAKE, as the party screen's: the held item into the bag ("Received the ... from ..."), unless the bag has 999 of it
// or no room; Arceus's plate, Genesect's drive and Giratina's Griseous Orb taken change their forms back
static GameEvent *CGearParty_Take(GameSystem *gsys, Field *field, u32 slot) {
    GameData *gameData = GSYS_GetGameData(gsys);
    BagSave *bag = GameData_GetBag(gameData);
    PartyPkm *pkm = PokeParty_GetPkm(GameData_GetParty(gameData), slot);
    u32 item = PokeParty_GetParam(pkm, PKM_PARAM_ITEM, NULL);
    u32 species = PokeParty_GetParam(pkm, PKM_PARAM_SPECIES, NULL);

    if (item == 0) {
        return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyNotHolding, slot, 0, 0);
    }
    if (BagSave_GetItemCountByID(bag, item, HEAPID_GAMEEVENT) == 999 ||
        !BagSave_AddItem(bag, item, 1, HEAPID_GAMEEVENT)) {
        return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyBagFull, slot, 0, 0);
    }
    PokeParty_SetParam(pkm, PKM_PARAM_ITEM, 0);
    if ((species == SPECIES_ARCEUS || species == SPECIES_GENESECT || species == SPECIES_GIRATINA) &&
        PokeParty_GetParam(pkm, PKM_PARAM_FORM, NULL) != 0) {
        PokeParty_ChangeForme(pkm, 0);
        addPkmToDex(GameData_GetPokedex(gameData), pkm);
    }
    return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyReceivedFrom, slot, item, 0);
}

// A field move, as the party screen uses it: Fly opens the Town Map to fly with this Pokémon, the others start their
// event where CheckAllowHMEvent allows them, else the party screen's message
static GameEvent *CGearParty_UseMove(GameSystem *gsys, Field *field, u32 slot, u32 kind) {
    PlayerActionPossibilities action;
    HiddenEventArgs args;
    GameEvent *event;

    CalcPlayerActionPossibilities(field, &action);
    switch (CheckAllowHMEvent(kind, &action)) {
    case 0:
        if (kind == FIELD_MOVE_KIND_FLY) {
            return PaperWhite2_CGearEvent_CreateWithParam(gsys, field, FIELD_APP_TOWNMAP,
                                                          PAPERWHITE2_TOWNMAP_FLY_PARAM + slot);
        }
        HiddenEventArgs_Set(&args, slot, kind, 0);
        return CreateHMEvent(kind, &args, &action);
    case 2:
        return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyNewBadge, slot, 0, 0);
    case 3:
        event = EventScriptCall_Create(gsys, SCRID_CGEAR_PARTY_WITH_SOMEONE, NULL, Field_GetHeapID(field));
        ScriptWork_SetParams(EventScriptCall_GetWork(event), sFieldMoves[kind], 0, 0, 0);
        return event;
    case 4:
        return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyAlreadySurfing, slot, 0, 0);
    }
    return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyCantUseHere, slot, 0, 0);
}

// Milk Drink or Soft-Boiled from user to target, as the party screen shares HP: a fifth of the user's most HP, no more
// than the target lacks; not on the user itself, a fainted Pokémon or one with all its HP
static GameEvent *CGearParty_ShareHp(GameSystem *gsys, Field *field, u32 user, u32 target) {
    PokeParty *party = GameData_GetParty(GSYS_GetGameData(gsys));
    PartyPkm *giver = PokeParty_GetPkm(party, user);
    PartyPkm *pkm = PokeParty_GetPkm(party, target);
    u32 hp = PokeParty_GetParam(pkm, PKM_PARAM_HP, NULL);
    u32 maxHp = PokeParty_GetParam(pkm, PKM_PARAM_MAX_HP, NULL);
    u32 amount = PokeParty_GetParam(giver, PKM_PARAM_MAX_HP, NULL) / 5;

    if (hp == 0 || hp == maxHp) {
        return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyCantUseOnPokemon, target, 0, 0);
    }
    if (hp + amount > maxHp) {
        amount = maxHp - hp;
    }
    PokeParty_SetParam(giver, PKM_PARAM_HP, PokeParty_GetParam(giver, PKM_PARAM_HP, NULL) - amount);
    PokeParty_SetParam(pkm, PKM_PARAM_HP, hp + amount);
    GFL_SndSEPlay(SEQ_SE_RECOVERY);
    return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyHpRestored, target, 0, amount);
}

GameEvent *CGearParty_CreateEvent(GameSystem *gsys, Field *field, u32 param) {
    u32 slot = PARTY_REQUEST_SLOT(param);
    u32 arg = PARTY_REQUEST_ARG(param);

    switch (PARTY_REQUEST_ACTION(param)) {
    case PARTY_ACTION_GIVE:
        return PaperWhite2_CGearEvent_CreateWithParam(gsys, field, FIELD_APP_BAG, PAPERWHITE2_BAG_GIVE_PARAM + slot);
    case PARTY_ACTION_READ:
        return PaperWhite2_CGearEvent_CreateWithParam(gsys, field, FIELD_APP_MAIL, PAPERWHITE2_MAIL_READ_PARAM + slot);
    case PARTY_ACTION_TAKE:
        return CGearParty_Take(gsys, field, slot);
    case PARTY_ACTION_MOVE:
        return CGearParty_UseMove(gsys, field, slot, arg);
    case PARTY_ACTION_SHARE:
        return CGearParty_ShareHp(gsys, field, slot, arg);
    }
    return CGearParty_CreateMessage(gsys, field, arg, slot, 0, 0);
}
