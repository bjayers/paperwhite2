#include "types.h"
#include "constants/arc.h"
#include "constants/sound.h"
#include "constants/text_banks.h"
#include "field/field.h"
#include "field/field_msgbg.h"
#include "field/subscreen.h"
#include "gfl/arc.h"
#include "gfl/arc_util.h"
#include "gfl/bg_sys.h"
#include "gfl/clact.h"
#include "gfl/heap.h"
#include "gfl/msg.h"
#include "gfl/sound.h"
#include "gfl/str.h"
#include "gfl/tcb.h"
#include "gfl/touchpanel.h"
#include "gfl/ui.h"
#include "nitro/gx.h"
#include "nitro/hw.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nnsys/g2d.h"
#include "paperwhite2/cgear_event.h"
#include "paperwhite2/cgear_pages.h"
#include "save/c_gear_savedata.h"
#include "save/player_info.h"
#include "system/game_data.h"
#include "system/game_event.h"
#include "system/game_system.h"
#include "system/gf_font.h"
#include "system/poke_icon.h"
#include "system/printsys.h"
#include "system/wordset.h"

// Paper White 2: the C-Gear's DexNav and Party pages, on the summary screen's diagonally scrolling grid under the
// bezel and the bars. See include/paperwhite2/cgear_pages.h

// The C-Gear's art: the BG characters whose first tiles are the bezel's, its screen, and the bezel's colours, six for
// each gender (c_gear_sw.c's skinColors), of which the settings' sixth panel is the chosen one (CGearSw_LoadColors)
#define C_GEAR_BG_CHARS 8
#define C_GEAR_BEZEL_SCREEN 9
#define C_GEAR_BEZEL_COLOURS 7
#define BEZEL_COLOURS_PER_GENDER 6
#define BEZEL_COLOUR_PANEL 5
#define BEZEL_TILES 40

// The grid moves a pixel right and down every this many VBlanks, as the summary screen's does (p_sta_sys.c)
#define GRID_SCROLL_FRAMES 4
// How much the screen darkens while an event runs
#define DARK_BRIGHTNESS (-6)

#define SCREEN_SIZE 0x800
#define ACTOR_MAX 32

struct CGearPages {
    FieldSubscreen *subscreen;
    CGearSettings *settings;
    CGearPageContext context;
    CGearBars *bars;
    void *art;
    ClActRenderer *renderer;
    void *page;
    u8 shown;
    u8 dark;
    u8 scrollFrames;
    u32 lastVBlank;
    CGearPageRequest request;
    BOOL requested;
};

// clang-format off
static const ClActSurfaceSetup sSurfaceSetup = { 0, 0, 256, 192, 1, 2 };
// clang-format on

// Characters for the BGs, from what the bezel and the bars leave
u32 CGearPage_AllocChars(CGearPageContext *context, u32 count) {
    u32 first = context->nextChar;

    context->nextChar += count;
    return first;
}

const StrBuf *CGearPage_Format(CGearPageContext *context, u32 message) {
    GFL_MsgDataLoadStrbuf(context->msgData, message, context->format);
    GFL_WordSetFormatStrbuf(context->wordSet, context->text, context->format);
    return context->text;
}

// A pixel of an icon's frame, and setting one
static u32 CGearPage_GetIconPixel(const u8 *frame, u32 x, u32 y) {
    u8 pair = frame[((y / 8) * (CGEAR_ICON_SIZE / 8) + x / 8) * CGEAR_TILE_SIZE + (y % 8) * 4 + (x % 8) / 2];

    return x & 1 ? pair >> 4 : pair & 0xf;
}

static void CGearPage_SetIconPixel(u8 *frame, u32 x, u32 y, u32 colour) {
    u8 *pair = &frame[((y / 8) * (CGEAR_ICON_SIZE / 8) + x / 8) * CGEAR_TILE_SIZE + (y % 8) * 4 + (x % 8) / 2];

    *pair = x & 1 ? (*pair & 0xf) | colour << 4 : (*pair & 0xf0) | colour;
}

void CGearPage_CentreIcon(u8 *pixels, u32 frames, HeapID heapId) {
    int left = CGEAR_ICON_SIZE, right = -1, top = CGEAR_ICON_SIZE, bottom = -1;
    int moveX, moveY;
    u8 *copy;
    u32 frame, x, y;

    for (frame = 0; frame < frames; frame++) {
        for (y = 0; y < CGEAR_ICON_SIZE; y++) {
            for (x = 0; x < CGEAR_ICON_SIZE; x++) {
                if (CGearPage_GetIconPixel(&pixels[frame * CGEAR_ICON_FRAME_SIZE], x, y) == 0) {
                    continue;
                }
                left = (int)x < left ? (int)x : left;
                right = (int)x > right ? (int)x : right;
                top = (int)y < top ? (int)y : top;
                bottom = (int)y > bottom ? (int)y : bottom;
            }
        }
    }
    if (right < 0) {
        return;
    }
    moveX = (CGEAR_ICON_SIZE - (right - left + 1)) / 2 - left;
    moveY = (CGEAR_ICON_SIZE - (bottom - top + 1)) / 2 - top;
    if (moveX == 0 && moveY == 0) {
        return;
    }
    copy = GFL_HeapAllocate(HEAPID_TAIL(heapId), CGEAR_ICON_FRAME_SIZE, FALSE, "paperwhite2_cgear_pages.c", __LINE__);
    for (frame = 0; frame < frames; frame++) {
        u8 *dest = &pixels[frame * CGEAR_ICON_FRAME_SIZE];

        MI_CpuCopy8(dest, copy, CGEAR_ICON_FRAME_SIZE);
        MI_CpuFill8(dest, 0, CGEAR_ICON_FRAME_SIZE);
        for (y = top; y <= (u32)bottom; y++) {
            for (x = left; x <= (u32)right; x++) {
                CGearPage_SetIconPixel(dest, x + moveX, y + moveY, CGearPage_GetIconPixel(copy, x, y));
            }
        }
    }
    GFL_HeapFree(copy);
}

static void CGearPages_CreateBG(u8 bg, u32 screenBase, u8 priority) {
    BGSetup setup = {
        0,
        0,
        SCREEN_SIZE,
        0,
        BGRES_256x256,
        GX_BG_COLORMODE_16,
        GX_BG_SCRBASE(0x6000),
        GX_BG_CHARBASE(0x00000),
        CGEAR_PAGE_CHARS_MAX * CGEAR_TILE_SIZE,
        GX_BG_EXTPLTT_01,
        0,
        GX_BG_AREAOVER_XLU,
        FALSE,
    };

    setup.screenBase = screenBase;
    setup.priority = priority;
    GFL_BGSysCreateBG(bg, &setup, BGMODE_TEXT);
    GFL_BGSysClearScr(bg);
    GFL_BGSysSetBGEnabled(bg, TRUE);
}

// The bezel's colours as Home shows them: the colour the settings keep (Home's customize), for the player's gender
static void CGearPages_LoadBezelColours(CGearPages *pages, ArcTool *arc) {
    CGearPageContext *context = &pages->context;
    u32 gender = getTrainerGender(GetGameDataPlayerInfo(context->gameData)) & 1;
    u32 colour = CGearSettings_GetPanel(pages->settings, BEZEL_COLOUR_PANEL);
    NNSG2dPaletteData *palette;
    void *file = GFL_G2DIOReadNCLRArc(arc, C_GEAR_BEZEL_COLOURS, &palette, HEAPID_TAIL(context->heapId));

    if (colour >= BEZEL_COLOURS_PER_GENDER) {
        colour = 0;
    }
    GFL_BGSysUploadStdPalette(CGEAR_PAGE_BG_TEXT,
                              &((u16 *)palette->pRawData)[(gender * BEZEL_COLOURS_PER_GENDER + colour) * 16],
                              CGEAR_PALETTE_SIZE, CGEAR_PAGE_ROW_BEZEL * CGEAR_PALETTE_SIZE);
    GFL_HeapFree(file);
}

// The BGs, the bezel and the grid, which every page has
static void CGearPages_InitBG(CGearPages *pages) {
    CGearPageContext *context = &pages->context;
    ArcTool *arc = GFL_ArcSysCreateFileHandle(ARCID_C_GEAR, context->heapId);
    u32 grid;
    int bg;

    for (bg = CGEAR_PAGE_BG_TEXT; bg <= CGEAR_PAGE_BG_GRID; bg++) {
        GFL_BGSysSetBGEnabled(bg, FALSE);
    }
    CGearPages_CreateBG(CGEAR_PAGE_BG_GRID, GX_BG_SCRBASE(0x6000), 3);
    CGearPages_CreateBG(CGEAR_PAGE_BG_CURSOR, GX_BG_SCRBASE(0x6800), 2);
    CGearPages_CreateBG(CGEAR_PAGE_BG_TEXT, GX_BG_SCRBASE(0x7000), 0);
    CGearPages_CreateBG(CGEAR_PAGE_BG_ART, GX_BG_SCRBASE(0x7800), 1);
    G2S_BlendNone();
    GXS_SetVisibleWnd(0);

    // The bezel: the C-Gear's first characters (all that its screen uses) and its screen, in Home's colours. It is on
    // the text BG, above the bars on the art BG, so that its curve stays whole where the bars go under it; the text
    // keeps off its cells (res/paperwhite2/cgear/README.md)
    GFL_BGSysLoadArcNCGRStatic(arc, C_GEAR_BG_CHARS, CGEAR_PAGE_BG_TEXT, 0, BEZEL_TILES * CGEAR_TILE_SIZE, FALSE,
                               HEAPID_TAIL(context->heapId));
    loadBGScrToVramByFileNoReserveNegAlign(arc, C_GEAR_BEZEL_SCREEN, CGEAR_PAGE_BG_TEXT, 0, SCREEN_SIZE, FALSE,
                                           HEAPID_TAIL(context->heapId));
    CGearPages_LoadBezelColours(pages, arc);
    pages->art = CGearArt_Load(arc, context->heapId);
    context->art = pages->art;
    GFL_ArcToolFree(arc);
    context->nextChar = BEZEL_TILES;

    // The grid, the whole BG
    grid = CGearPage_AllocChars(context, CGearArt_GetPiece(context->art, CGEAR_ART_GRID)->tileCount);
    CGearArt_LoadTiles(context->art, CGEAR_ART_GRID, CGEAR_PAGE_BG_GRID, grid);
    CGearArt_LoadPalette(context->art, CGEAR_ART_GRID, CGEAR_PAGE_BG_GRID, CGEAR_PAGE_ROW_GRID);
    CGearArt_Put(context->art, CGEAR_ART_GRID, CGEAR_PAGE_BG_GRID, grid, CGEAR_PAGE_ROW_GRID, 0, 0, 0, 0, 32, 32);
    GFL_BGSysLoadScr(CGEAR_PAGE_BG_GRID);
    CGearArt_LoadPalette(context->art, CGEAR_ART_TEXT, CGEAR_PAGE_BG_TEXT, CGEAR_PAGE_ROW_TEXT);
}

static void CGearPages_InitText(CGearPageContext *context) {
    context->msgData = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_DEXNAV, context->heapId);
    context->wordSet = GFL_WordSetSystemCreateDefault(context->heapId);
    context->format = GFL_StrBufCreate(128, context->heapId);
    context->text = GFL_StrBufCreate(128, context->heapId);
}

// The actors: a unit drawn on the touch screen, and a palette resource (the icons' banks, rows 0 to 2) that each
// actor's proxy moves to its own row
static void CGearPages_InitActors(CGearPages *pages) {
    CGearPageContext *context = &pages->context;
    ArcTool *arc = GFL_ArcSysCreateFileHandle(ARCID_POKEICON, context->heapId);

    context->unit = ClActUnit_Create(ACTOR_MAX, 0, context->heapId);
    pages->renderer = ClActRenderer_Create(&sSurfaceSetup, 1, context->heapId);
    ClActUnit_SetRenderer(context->unit, pages->renderer);
    context->palette = ClActSys_LoadPlttEx(arc, PokeIcon_GetPaletteFile(), CLACT_VRAM_SUB, 0, context->heapId);
    GFL_ArcToolFree(arc);
    GFL_BGSysSetBGEnabledB(GX_PLANEMASK_OBJ, TRUE);
}

CGearPages *CGearPages_Create(FieldSubscreen *subscreen, GameSystem *gsys, u32 page) {
    CGearPages *pages =
        GFL_HeapAllocate(HEAPID_FIELD_MENU, sizeof(CGearPages), TRUE, "paperwhite2_cgear_pages.c", __LINE__);
    CGearPageContext *context = &pages->context;
    CGearBarsSetup setup;

    pages->subscreen = subscreen;
    pages->shown = page;
    context->gsys = gsys;
    context->gameData = GSYS_GetGameData(gsys);
    context->heapId = HEAPID_FIELD_MENU;
    pages->settings = CGearSettings_GetFromGameData(context->gameData);
    pages->lastVBlank = OS_GetVBlankCount();
    CGearPages_InitBG(pages);
    CGearPages_InitText(context);
    CGearPages_InitActors(pages);

    MI_CpuFill8(&setup, 0, sizeof(CGearBarsSetup));
    setup.gameData = context->gameData;
    setup.font = MsgBGPrinter_GetFont(Field_GetMsgBGSys(GSYS_GetField(context->gsys)));
    setup.art = context->art;
    setup.bg = CGEAR_PAGE_BG_ART;
    setup.statusRow = CGEAR_PAGE_ROW_STATUS;
    setup.tabRow = CGEAR_PAGE_ROW_TABS;
    setup.iconBg = CGEAR_PAGE_BG_TEXT;
    setup.iconRow = CGEAR_PAGE_ROW_ICONS;
    setup.firstChar = CGearPage_AllocChars(context, CGEAR_BARS_CHARS_MAX);
    setup.iconFirstChar = CGearPage_AllocChars(context, CGEAR_BARS_ICON_CHARS);
    setup.page = page;
    pages->bars = CGearBars_Create(&setup, context->heapId);
    // The bars' small font, for the page's text too
    context->font = CGearBars_GetFont(pages->bars);

    if (page == CGEAR_PAGE_DEXNAV) {
        pages->page = CGearDexnav_Create(context, pages->settings);
    } else {
        pages->page = CGearParty_Create(context);
    }
    GFL_BGSysLoadScr(CGEAR_PAGE_BG_TEXT);
    GFL_BGSysLoadScr(CGEAR_PAGE_BG_ART);
    GFL_BGSysLoadScr(CGEAR_PAGE_BG_CURSOR);
    return pages;
}

void CGearPages_Free(CGearPages *pages) {
    CGearPageContext *context = &pages->context;
    int bg;

    if (pages->shown == CGEAR_PAGE_DEXNAV) {
        CGearDexnav_Free(pages->page);
    } else {
        CGearParty_Free(pages->page);
    }
    CGearBars_Free(pages->bars);
    ClActSys_FreePltt(context->palette);
    ClActRenderer_Delete(pages->renderer);
    ClActUnit_Delete(context->unit);
    GFL_StrBufFree(context->text);
    GFL_StrBufFree(context->format);
    GFL_WordSetSystemFree(context->wordSet);
    GFL_MsgDataFree(context->msgData);
    GFL_HeapFree(pages->art);
    G2S_BlendNone();
    for (bg = CGEAR_PAGE_BG_TEXT; bg <= CGEAR_PAGE_BG_GRID; bg++) {
        GFL_BGSysSetBGEnabled(bg, FALSE);
        GFL_BGSysReleaseBG(bg);
    }
    GFL_HeapFree(pages);
}

// The grid's diagonal drift, by the VBlanks since the last frame
static void CGearPages_ScrollGrid(CGearPages *pages) {
    u32 vblank = OS_GetVBlankCount();

    pages->scrollFrames += (u8)(vblank - pages->lastVBlank);
    pages->lastVBlank = vblank;
    while (pages->scrollFrames >= GRID_SCROLL_FRAMES) {
        GFL_BGSysMoveBGReq(CGEAR_PAGE_BG_GRID, BG_MOVE_RIGHT, 1);
        GFL_BGSysMoveBGReq(CGEAR_PAGE_BG_GRID, BG_MOVE_DOWN, 1);
        pages->scrollFrames -= GRID_SCROLL_FRAMES;
    }
}

// Darkens the touch screen while an event runs, as the C-Gear's Home does
static void CGearPages_SetDark(CGearPages *pages, BOOL dark) {
    if (dark == pages->dark) {
        return;
    }
    pages->dark = dark;
    if (dark) {
        G2x_SetBlendBrightness_(REG_DB_BLDCNT_ADDR,
                                GX_BLEND_PLANEMASK_BG0 | GX_BLEND_PLANEMASK_BG1 | GX_BLEND_PLANEMASK_BG2 |
                                    GX_BLEND_PLANEMASK_BG3 | GX_BLEND_PLANEMASK_OBJ,
                                DARK_BRIGHTNESS);
    } else {
        G2S_BlendNone();
    }
}

void CGearPages_Update(CGearPages *pages, BOOL active) {
    int tab;

    CGearPages_SetDark(pages, !active);
    CGearPages_ScrollGrid(pages);
    CGearBars_Update(pages->bars);
    if (pages->shown == CGEAR_PAGE_DEXNAV) {
        pages->requested = CGearDexnav_Update(pages->page, active && !pages->requested, &pages->request);
    } else {
        pages->requested = CGearParty_Update(pages->page, active && !pages->requested, &pages->request);
    }
    if (!active || pages->requested || !FieldSubscreen_IsReady(pages->subscreen)) {
        return;
    }
    tab = CGearBars_GetTouchedTab();
    if (tab >= 0 && tab != pages->shown) {
        GFL_SndSEPlay(SEQ_SE_MSCL_07);
        pages->settings->page = tab;
        FieldSubscreen_ReqChange(pages->subscreen, FLD_SUBSCREEN_ID_DEFAULT);
    }
}

GameEvent *CGearPages_CheckEvent(CGearPages *pages, BOOL enabled) {
    GameEvent *event = NULL;
    Field *field;

    if (!pages->requested) {
        return NULL;
    }
    pages->requested = FALSE;
    field = GSYS_GetField(pages->context.gsys);
    if (!enabled || field == NULL) {
        return NULL;
    }
    if (PaperWhite2_CGearEvent_CanOpen(pages->context.gsys, pages->request.appId)) {
        GFL_SndSEPlay(SEQ_SE_DECIDE3);
        event = PaperWhite2_CGearEvent_CreateWithParam(pages->context.gsys, field, pages->request.appId,
                                                       pages->request.appParam);
    } else {
        GFL_SndSEPlay(SEQ_SE_SYS_100);
    }
    return event;
}
