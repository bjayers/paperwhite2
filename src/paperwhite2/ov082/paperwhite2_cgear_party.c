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
#include "system/game_data.h"
#include "system/poke_icon.h"
#include "system/printsys.h"
#include "system/str_tool.h"
#include "system/wordset.h"
#include "text/system/dexnav.h"

// Paper White 2: the C-Gear's Party page: a slot for each party Pokémon with its icon, nickname, level, HP bar and HP;
// touching one opens its summary. The level is the one the party list shows, a prestige level in its gold and black
// (paperwhite2/prestige.h). See include/paperwhite2/cgear_pages.h

#define SLOT_COUNT 6
#define SLOT_WIDTH_TILES 13
#define SLOT_HEIGHT_TILES 5
// Each slot's top left corner (pixels): two columns, three rows, its art 104 by 40 (the placeholder's hexagon 100 by 36
// inside it, so that 4 pixels part the slots each way)
static const u8 sSlotX[SLOT_COUNT] = { 24, 128, 24, 128, 24, 128 };
static const u8 sSlotY[SLOT_COUNT] = { 32, 32, 72, 72, 112, 112 };
// The text's canvas from the slot's third column to its end, and the places in it (pixels; the slot's are 16 more
// across), after the mockup in the small font: the nickname right of the icon, the HP bar under it, and the level
// under the icon with the HP right-aligned under the bar. The text's y is its box's, the small font CGEAR_FONT_DROP
// lower
#define TEXT_COLUMN 2
#define TEXT_WIDTH_TILES (SLOT_WIDTH_TILES - TEXT_COLUMN)
#define NAME_X 25
#define NAME_Y (5 + CGEAR_FONT_DROP)
#define HP_BAR_X 25
#define HP_BAR_Y 19
#define HP_BAR_WIDTH 48
#define HP_BAR_HEIGHT 3
#define LEVEL_X 0
#define LEVEL_Y (25 + CGEAR_FONT_DROP)
#define HP_RIGHT_X 73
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
    u32 personality;
} CGearPartyShown;

struct CGearParty {
    CGearPageContext *context;
    PokeParty *party;
    CGearCanvas canvases[SLOT_COUNT];
    CGearPartyShown shown[SLOT_COUNT];
    ClActor *icons[SLOT_COUNT];
    u32 iconChars;
    u32 iconCells;
    u16 iconColours[SLOT_COUNT][ICON_BATTLE_COLOURS];
    u8 count;
    // The next slot whose icon to load, one a frame so that the page's first frame doesn't read every icon
    u8 nextIcon;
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
    CGearCanvas *canvas = &party->canvases[slot];
    CGearPartyShown *shown = &party->shown[slot];

    CGearCanvas_Clear(canvas);
    loadPokemonNicknameToStrbuf(context->wordSet, 0, pkm);
    CGearCanvas_Print(canvas, context->font, CGearPage_Format(context, Dexnav_Text_Name), NAME_X, NAME_Y,
                      CGEAR_TEXT_COLOR, FALSE);
    if (!shown->egg) {
        u32 filled = shown->maxHp != 0 ? (shown->hp * HP_BAR_WIDTH + shown->maxHp - 1) / shown->maxHp : 0;
        u8 colour = shown->hp * 2 > shown->maxHp   ? CGEAR_TEXT_HP_GREEN
                    : shown->hp * 5 > shown->maxHp ? CGEAR_TEXT_HP_YELLOW
                                                   : CGEAR_TEXT_HP_RED;

        CGearCanvas_Fill(canvas, HP_BAR_X, HP_BAR_Y, HP_BAR_WIDTH, HP_BAR_HEIGHT, CGEAR_TEXT_HP_EMPTY);
        CGearCanvas_Fill(canvas, HP_BAR_X, HP_BAR_Y, filled, HP_BAR_HEIGHT, colour);
        WordSetNumber(context->wordSet, 0, shown->level, 3, NUM_PAD_NONE, TRUE);
        CGearCanvas_Print(canvas, context->font, CGearPage_Format(context, Dexnav_Text_CGearPartyLevel), LEVEL_X,
                          LEVEL_Y, shown->prestige ? CGEAR_TEXT_PRESTIGE_COLOR : CGEAR_TEXT_COLOR, FALSE);
        WordSetNumber(context->wordSet, 0, shown->hp, 3, NUM_PAD_NONE, TRUE);
        WordSetNumber(context->wordSet, 1, shown->maxHp, 3, NUM_PAD_NONE, TRUE);
        CGearCanvas_Print(canvas, context->font, CGearPage_Format(context, Dexnav_Text_CGearHp), HP_RIGHT_X, LEVEL_Y,
                          CGEAR_TEXT_COLOR, TRUE);
    }
    CGearCanvas_Flush(canvas);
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
    now.personality = PokeParty_GetParam(pkm, PKM_PARAM_PID, NULL);
    if (MI_CpuComp8(&now, &party->shown[slot], sizeof(CGearPartyShown)) == 0) {
        return FALSE;
    }
    party->shown[slot] = now;
    return TRUE;
}

CGearParty *CGearParty_Create(CGearPageContext *context) {
    CGearParty *party =
        GFL_HeapAllocate(context->heapId, sizeof(CGearParty), TRUE, "paperwhite2_cgear_party.c", __LINE__);
    ArcTool *arc = GFL_ArcSysCreateFileHandle(ARCID_POKEICON, context->heapId);
    ClActorSetup setup;
    u32 slotChar;
    u32 i;

    party->context = context;
    party->party = GameData_GetParty(context->gameData);
    party->count = PokeParty_GetPkmCount(party->party);
    party->iconCells =
        ClActSys_LoadCellAnims(arc, PokeIcon_GetCellFile_Sub(), getOBJTileMapping_SubEng(), context->heapId);
    GFL_ArcToolFree(arc);
    party->iconChars = ClActSys_AllocChars(SLOT_COUNT * ICON_SIZE, CLACT_VRAM_SUB, context->heapId);

    slotChar = CGearPage_AllocChars(context, CGearArt_GetPiece(context->art, CGEAR_ART_PARTY_SLOT)->tileCount);
    CGearArt_LoadTiles(context->art, CGEAR_ART_PARTY_SLOT, CGEAR_PAGE_BG_ART, slotChar);
    CGearArt_LoadPalette(context->art, CGEAR_ART_PARTY_SLOT, CGEAR_PAGE_BG_ART, CGEAR_PAGE_ROW_ART);
    MI_CpuFill8(&setup, 0, sizeof(ClActorSetup));
    setup.bgPriority = 1;
    for (i = 0; i < party->count; i++) {
        PartyPkm *pkm = PokeParty_GetPkm(party->party, i);

        CGearArt_Put(context->art, CGEAR_ART_PARTY_SLOT, CGEAR_PAGE_BG_ART, slotChar, CGEAR_PAGE_ROW_ART, sSlotX[i] / 8,
                     sSlotY[i] / 8, 0, 0, SLOT_WIDTH_TILES, SLOT_HEIGHT_TILES);
        CGearCanvas_Init(&party->canvases[i], CGEAR_PAGE_BG_TEXT, sSlotX[i] / 8 + TEXT_COLUMN, sSlotY[i] / 8,
                         TEXT_WIDTH_TILES, SLOT_HEIGHT_TILES,
                         CGearPage_AllocChars(context, TEXT_WIDTH_TILES * SLOT_HEIGHT_TILES), CGEAR_PAGE_ROW_TEXT,
                         context->heapId);
        setup.x = sSlotX[i] + ICON_CENTER_X - CGEAR_ICON_SIZE / 2 + CGEAR_ICON_OBJ_LEFT;
        setup.y = sSlotY[i] + ICON_CENTER_Y - CGEAR_ICON_SIZE / 2 + CGEAR_ICON_OBJ_TOP;
        party->icons[i] = ClActor_Create(context->unit, party->iconChars, context->palette, party->iconCells, &setup,
                                         CLACT_SURFACE_SUB, context->heapId);
        ClActor_SetAutoAnim(party->icons[i], FALSE);
        ClActor_SetVisible(party->icons[i], FALSE);
        CGearParty_ReadSlot(party, i, pkm);
        CGearParty_DrawSlot(party, i, pkm);
    }
    CGearParty_ShowFrame(party);
    return party;
}

void CGearParty_Free(CGearParty *party) {
    u32 i;

    for (i = 0; i < party->count; i++) {
        ClActor_Delete(party->icons[i]);
        CGearCanvas_Free(&party->canvases[i]);
    }
    ClActSys_FreeChars(party->iconChars);
    ClActSys_FreeCellAnims(party->iconCells);
    GFL_HeapFree(party);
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
            GFL_BGSysQueueScrLoad(CGEAR_PAGE_BG_TEXT);
        }
    }
    if (!active) {
        return FALSE;
    }
    for (i = 0; i < party->count; i++) {
        rects[i].top = sSlotY[i];
        rects[i].bottom = sSlotY[i] + SLOT_HEIGHT_TILES * 8 - 1;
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
