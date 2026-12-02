#include "types.h"
#include "constants/arc.h"
#include "constants/pokemon.h"
#include "field/app_call.h"
#include "gfl/arc.h"
#include "gfl/bg_sys.h"
#include "gfl/clact.h"
#include "gfl/heap.h"
#include "gfl/touchpanel.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nnsys/g2d.h"
#include "paperwhite2/cgear_pages.h"
#include "paperwhite2/icon_palettes.h"
#include "paperwhite2/prestige.h"
#include "pml/poke_party.h"
#include "system/app_menu_common.h"
#include "system/game_data.h"
#include "system/poke_icon.h"
#include "system/printsys.h"
#include "system/str_tool.h"
#include "system/wordset.h"
#include "text/system/dexnav.h"

// Paper White 2: the C-Gear's Party page: a slot for each party Pokémon with its icon, nickname, level, HP bar and HP;
// touching one opens its summary. A slot with a Pokémon has a frame, party_slot.png, under the art; the nickname, level
// and HP are drawn into the art in its text colours, the HP bar and a prestige level (the party list's gold and black,
// paperwhite2/prestige.h) over it on the bezel's BG in the game's colours; a Pokémon with a status condition (or
// fainted) shows the party list's badge for it in the level's place, as the party list does. See
// include/paperwhite2/cgear_pages.h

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
} CGearPartyShown;

struct CGearParty {
    CGearPageContext *context;
    PokeParty *party;
    CGearCanvas names[SLOT_COUNT];
    CGearCanvas lines[SLOT_COUNT];
    CGearCanvas hpBars[SLOT_COUNT];
    CGearCanvas prestige[SLOT_COUNT];
    CGearPartyShown shown[SLOT_COUNT];
    ClActor *icons[SLOT_COUNT];
    u32 iconChars;
    u32 iconCells;
    // The status condition badges' file (their characters), and the prestige canvas's colours (sent from here: a
    // DMA can't read the stack)
    void *conditionFile;
    NNSG2dCharacterData *conditions;
    u16 prestigeColours[CGEAR_PALETTE_SIZE / sizeof(u16)];
    u16 iconColours[SLOT_COUNT][ICON_BATTLE_COLOURS];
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
        party->icons[i] = ClActor_Create(context->unit, party->iconChars, context->palette, party->iconCells, &setup,
                                         CLACT_SURFACE_SUB, context->heapId);
        ClActor_SetAutoAnim(party->icons[i], FALSE);
        ClActor_SetVisible(party->icons[i], FALSE);
        CGearParty_ReadSlot(party, i, pkm);
    }
    CGearParty_ShowFrame(party);
    return party;
}

void CGearParty_Free(CGearParty *party) {
    u32 i;

    for (i = 0; i < party->count; i++) {
        ClActor_Delete(party->icons[i]);
        CGearCanvas_Free(&party->prestige[i]);
        CGearCanvas_Free(&party->hpBars[i]);
        CGearCanvas_Free(&party->lines[i]);
        CGearCanvas_Free(&party->names[i]);
    }
    GFL_HeapFree(party->conditionFile);
    ClActSys_FreeChars(party->iconChars);
    ClActSys_FreeCellAnims(party->iconCells);
    GFL_HeapFree(party);
}

BOOL CGearParty_IsReady(CGearParty *party) {
    return party->nextDraw >= party->count;
}

BOOL CGearParty_Update(CGearParty *party, BOOL active, CGearPageRequest *request) {
    TouchRect rects[SLOT_COUNT + 1];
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
                    party->reloads |= 1 << i;
                }
                CGearParty_DrawSlot(party, i, pkm);
                changed = TRUE;
            }
        }
        if (changed) {
            CGearScreens_Queue(CGEAR_BG_ART);
            CGearScreens_Queue(CGEAR_BG_BEZEL);
        }
    }
    if (!active) {
        return FALSE;
    }
    for (i = 0; i < party->count; i++) {
        rects[i].top = sSlotY[i];
        rects[i].bottom = sSlotY[i] + SLOT_HEIGHT - 1;
        rects[i].left = sSlotX[i];
        rects[i].right = sSlotX[i] + SLOT_WIDTH_TILES * 8 - 1;
    }
    rects[party->count].top = TOUCH_RECT_END;
    touched = GFL_HIDGetTouchPressedRect(rects);
    if (touched == TOUCH_RECT_NONE) {
        return FALSE;
    }
    request->appId = FIELD_APP_POKESTATUS;
    request->appParam = CGEAR_SUMMARY_SLOT_PARAM + touched;
    return TRUE;
}
