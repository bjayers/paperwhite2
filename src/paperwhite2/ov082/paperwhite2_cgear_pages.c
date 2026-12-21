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
#include "gfl/gx_layers.h"
#include "gfl/heap.h"
#include "gfl/key.h"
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
#include "paperwhite2/cgear_berry.h"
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

// Paper White 2: the C-Gear's DexNav and Map pages, on the summary screen's diagonally scrolling grid under the page's
// art and the bezel, the Map's on its still bottom layer (its land over map_bg.png) instead; compiled again into
// overlay 84 for the Pocket page (CGEAR_PAGES_POCKET, src/paperwhite2/ov084/paperwhite2_cgear_pocket_pages.c) and into
// overlay 85 for the Party page (CGEAR_PAGES_PARTY, src/paperwhite2/ov085/paperwhite2_cgear_party_pages.c). See
// include/paperwhite2/cgear_pages.h

// The C-Gear's archive: the bezel's colours, six for each gender (c_gear_sw.c's skinColors),
// of which the settings' sixth panel is the chosen one (CGearSw_LoadColors). The bezel's characters are the C-Gear's
// first (all that its screen uses)
#define C_GEAR_BG_CHARS 8
#define C_GEAR_BEZEL_COLOURS 7
#define BEZEL_COLOURS_PER_GENDER 6
#define BEZEL_COLOUR_PANEL 5

// The grid moves a pixel right and down every this many VBlanks, as the summary screen's does (p_sta_sys.c)
#define GRID_SCROLL_FRAMES 4
// How much the screen darkens while an event runs
#define DARK_BRIGHTNESS (-6)

// Party's slot frames (party_slot.png at each slot with a Pokémon, on CGEAR_BG_LAYER), Pocket's hexagons and the
// DexNav's cursor (on CGEAR_BG_LAYER too) blended over the grid as the summary screen's panels are (p_sta_sys.c):
// PANEL_EVA sixteenths of the layer plus PANEL_EVB of the grid, 13 and 16 there, which adds the two (the sum is held at
// white). The bars, the text, the HP bars, the balls and the method bar (the art's and the bezel's BGs) and the icons
// (OBJs) aren't the blend's first target, so they stay solid
#define PANEL_EVA 13
#define PANEL_EVB 16
// The Map's vignette (Home's, CGEAR_BG_LAYER) over its bottom layer (the land over the background, which the build
// mixes at 14 and 4 sixteenths, as this blend showed the land before): MAP_VIGNETTE_EVA sixteenths of the vignette
// plus MAP_VIGNETTE_EVB of the land, half and half, so that the rings show and darken the corners (the user's pick of
// 2026-12-03)
#define MAP_VIGNETTE_EVA 8
#define MAP_VIGNETTE_EVB 8

#define SCREEN_SIZE 0x800
// The Map page's actors, at most: the 3 status icons, the Fly button, the player marker, 8 roamers, 28 places' fills
// and 32 minor places' markers (paperwhite2_cgear_map.c's FILLS_MAX and MINORS_MAX; 68 in White 2: 25 fills, 30
// markers)
#define MAP_ACTOR_MAX 73
// DexNav's, Pocket's and Party's (Party's 15: 6 icons, 6 held items' marks, 3 status icons)
#define ACTOR_MAX 40

struct CGearPages {
    FieldSubscreen *subscreen;
    CGearSettings *settings;
    CGearPageContext context;
    CGearBars *bars;
    CGearArtPiece *art;
    ClActRenderer *renderer;
    void *page;
    // The page's art's colours with the theme's, which the first VBlank shows with everything else (CGearPages_Show)
    u16 artColours[CGEAR_ART_PALETTES_MAX * 16];
    u16 bezelColours[16];
    // Party's slot frames' or the Map's vignette's colours, shown with the art's (the loading screen's status icons
    // are in their rows until then), and how many palettes
    u16 panelColours[CGEAR_PANELS_PALETTES_MAX * 16];
    u8 panelPalettes;
    TCB *showTcb;
    // The loading screen while the next page loads (paperwhite2/cgear_bars.h), NULL before a tab is touched
    CGearSwap *swap;
    u8 shown;
    u8 dark;
    u8 scrollFrames;
    u8 visible;
    // Whether the page has drawn everything, which it may do over its first updates behind the loading screen
    u8 ready;
    u32 lastVBlank;
    CGearPageRequest request;
    BOOL requested;
    // The berry page while it has the touch screen (paperwhite2/cgear_bars.h), else NULL
    CGearBerryPage *berry;
};

// clang-format off
static const ClActSurfaceSetup sSurfaceSetup = { 0, 0, 256, 192, 1, 2 };
// clang-format on

u32 CGearPage_AllocChars(CGearPageContext *context, u32 count) {
    u32 first = context->nextChar;

    context->nextChar += count;
    return first;
}

// Not in Party's copy, which keeps its texts' formats and so has no context->format (overlay 85 sets the C-Gear slot's
// top, and so the DS arena's start)
#ifndef CGEAR_PAGES_PARTY
const StrBuf *CGearPage_Format(CGearPageContext *context, u32 message) {
    GFL_MsgDataLoadStrbuf(context->msgData, message, context->format);
    GFL_WordSetFormatStrbuf(context->wordSet, context->text, context->format);
    return context->text;
}
#endif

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

// A BG of the page, its characters from 0. Only its registers and its screen's buffer: what the screen shows changes
// in the VBlank that shows the page (CGearPages_Show), so that the bezel and the loading screen stay while the page
// loads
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
        CGEAR_CHARS_MAX * CGEAR_TILE_SIZE,
        GX_BG_EXTPLTT_01,
        0,
        GX_BG_AREAOVER_XLU,
        FALSE,
    };

    setup.screenBase = screenBase;
    setup.priority = priority;
    GFL_BGSysCreateBG(bg, &setup, BGMODE_TEXT);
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
    MI_CpuCopy16(&((u16 *)palette->pRawData)[(gender * BEZEL_COLOURS_PER_GENDER + colour) * 16], pages->bezelColours,
                 CGEAR_PALETTE_SIZE);
    GFL_HeapFree(file);
    // The same colours as the page before showed, so sent at once
    GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, pages->bezelColours, CGEAR_PALETTE_SIZE,
                              CGEAR_ROW_BEZEL * CGEAR_PALETTE_SIZE);
}

#ifndef CGEAR_PAGES_POCKET
// Party's slot frames on CGEAR_BG_LAYER, under the art, at each slot with a Pokémon, or the Map's vignette, the whole
// layer: the piece's characters after the art's; its colours (CGEAR_PAGE_ROW_PANELS) go with the art's when the page
// shows (CGearPages_Show), the slot's with its selected colours in the next row
static void CGearPages_LoadPanels(CGearPages *pages, u32 piece) {
    CGearPageContext *context = &pages->context;
    CGearArtPiece *panels = CGearArt_Read(context->arc, piece, HEAPID_TAIL(context->heapId));
    u32 firstChar = CGearPage_AllocChars(context, panels->tileCount - 1);

    CGearArt_LoadTiles(panels, CGEAR_BG_LAYER, firstChar);
    CGearArt_GetColours(panels, pages->panelColours, context->theme);
    DC_FlushRange(pages->panelColours, sizeof(pages->panelColours));
    pages->panelPalettes = panels->paletteCount;
#ifdef CGEAR_PAGES_PARTY
    // Paper White 2: one frame a slot, not a whole layer (the user's art, 2026-12-01): empty slots show none
    CGearParty_PutFrames(context, panels, firstChar, CGEAR_PAGE_ROW_PANELS);
#else
    CGearArt_Put(panels, CGEAR_BG_LAYER, firstChar, CGEAR_PAGE_ROW_PANELS, 0, 0, 0, 0, panels->width, panels->height);
#endif
    GFL_HeapFree(panels);
}
#endif

// The BG under the page's art and layer: the grid, which drifts, or on Map its still background
static u32 CGearPages_GetBackPiece(CGearPages *pages) {
    return pages->shown == CGEAR_PAGE_MAP ? CGEAR_ART_MAP_BG : CGEAR_ART_GRID;
}

// The BGs, the bezel, the page's art and the grid (or the Map's bottom layer)
static void CGearPages_InitBG(CGearPages *pages) {
    CGearPageContext *context = &pages->context;
    ArcTool *arc = context->arc;
    u16 *theme = context->theme;
    CGearArtPiece *back;
    u32 backChar;

    CGearPages_CreateBG(CGEAR_BG_BACK, GX_BG_SCRBASE(0x6000), 3);
    CGearPages_CreateBG(CGEAR_BG_LAYER, GX_BG_SCRBASE(0x7800), 2);
    CGearPages_CreateBG(CGEAR_BG_BEZEL, GX_BG_SCRBASE(0x7000), 0);
    CGearPages_CreateBG(CGEAR_BG_ART, GX_BG_SCRBASE(0x6800), CGEAR_ART_PRIORITY);
    GXS_SetVisibleWnd(0);

    // The bezel: the C-Gear's first characters (the same as every page's) and its screen, in Home's colours. On the
    // bezel's BG, above the art, so that its curve stays whole over the art
    GFL_BGSysLoadArcNCGRStatic(arc, C_GEAR_BG_CHARS, CGEAR_BG_BEZEL, 0, CGEAR_BEZEL_TILES * CGEAR_TILE_SIZE, FALSE,
                               HEAPID_TAIL(context->heapId));
    CGearArt_BufferBezel(arc, context->heapId);
    CGearPages_LoadBezelColours(pages, arc);
    CGearTheme_Read(pages->bezelColours, theme);

    // The page's art: its characters are where the page before put them for its loading screen
    pages->art = CGearArt_Read(arc, CGearArt_GetPagePiece(pages->shown), context->heapId);
    context->art = pages->art;
    CGearArt_LoadTiles(pages->art, CGEAR_BG_ART, CGEAR_PAGE_ART_FIRST_CHAR);
    CGearArt_GetColours(pages->art, pages->artColours, theme);
    DC_FlushRange(pages->artColours, sizeof(pages->artColours));
    CGearArt_Put(pages->art, CGEAR_BG_ART, CGEAR_PAGE_ART_FIRST_CHAR, CGEAR_ROW_ART, 0, 0, 0, 0, pages->art->width,
                 pages->art->height);
    context->nextChar = CGEAR_PAGE_ART_FIRST_CHAR + pages->art->tileCount - 1;
#if defined(CGEAR_PAGES_PARTY)
    CGearPages_LoadPanels(pages, CGEAR_ART_PARTY_SLOT);
#elif !defined(CGEAR_PAGES_POCKET)
    if (pages->shown == CGEAR_PAGE_MAP) {
        CGearPages_LoadPanels(pages, CGEAR_ART_MAP_VIGNETTE);
    }
#endif

    // The grid (256 by 256, the whole BG, which wraps as it drifts) or the Map's bottom layer (the screen's 256 by 192)
    back = CGearArt_Read(arc, CGearPages_GetBackPiece(pages), HEAPID_TAIL(context->heapId));
    backChar = CGearPage_AllocChars(context, back->tileCount - 1);
    CGearArt_LoadTiles(back, CGEAR_BG_BACK, backChar);
    // Its colours from the piece, in main RAM: a DMA can't read the stack (DTCM)
    CGearTheme_Apply(back->colours, back->paletteCount, theme);
    GFL_BGSysUploadStdPalette(CGEAR_BG_BACK, back->colours, CGEAR_PALETTE_SIZE,
                              CGEAR_PAGE_ROW_GRID * CGEAR_PALETTE_SIZE);
    CGearArt_Put(back, CGEAR_BG_BACK, backChar, CGEAR_PAGE_ROW_GRID, 0, 0, 0, 0, back->width, back->height);
    GFL_HeapFree(back);
}

static void CGearPages_InitText(CGearPageContext *context) {
    context->msgData = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_DEXNAV, context->heapId);
    context->wordSet = GFL_WordSetSystemCreateDefault(context->heapId);
#ifndef CGEAR_PAGES_PARTY
    context->format = GFL_StrBufCreate(128, context->heapId);
#endif
    context->text = GFL_StrBufCreate(128, context->heapId);
}

// The actors: a unit drawn on the touch screen, and a palette resource (the icons' banks, rows 0 to 2) that each
// actor's proxy moves to its own row. The OBJs show from the VBlank that shows the page
static void CGearPages_InitActors(CGearPages *pages) {
    CGearPageContext *context = &pages->context;
    ArcTool *arc = GFL_ArcSysCreateFileHandle(ARCID_POKEICON, context->heapId);

    context->unit = ClActUnit_Create(pages->shown == CGEAR_PAGE_MAP ? MAP_ACTOR_MAX : ACTOR_MAX, 0, context->heapId);
    pages->renderer = ClActRenderer_Create(&sSurfaceSetup, 1, context->heapId);
    ClActUnit_SetRenderer(context->unit, pages->renderer);
    context->palette = ClActSys_LoadPlttEx(arc, PokeIcon_GetPaletteFile(), CLACT_VRAM_SUB, 0, context->heapId);
    GFL_ArcToolFree(arc);
}

// The page's blend: Party's slot frames, Pocket's hexagons, the DexNav's cursor and the Map's vignette (BG1 on each)
// over the grid or the Map's bottom layer (BG3). Set when the page shows and again after an event's darkening
static void CGearPages_SetBlend(CGearPages *pages) {
    if (pages->shown == CGEAR_PAGE_MAP) {
        G2x_SetBlendAlpha_(REG_DB_BLDCNT_ADDR, GX_BLEND_PLANEMASK_BG1, GX_BLEND_PLANEMASK_BG3, MAP_VIGNETTE_EVA,
                           MAP_VIGNETTE_EVB);
    } else {
        G2x_SetBlendAlpha_(REG_DB_BLDCNT_ADDR, GX_BLEND_PLANEMASK_BG1, GX_BLEND_PLANEMASK_BG3, PANEL_EVA, PANEL_EVB);
    }
}

// Once the page has drawn everything, its screens go in the next VBlank, which shows it (CGearPages_Show)
static void CGearPages_CheckReady(CGearPages *pages) {
    if (pages->ready) {
        return;
    }
#ifdef CGEAR_PAGES_PARTY
    if (!CGearParty_IsReady(pages->page)) {
        return;
    }
#endif
    pages->ready = TRUE;
    CGearScreens_Hold(FALSE);
}

// Shows the page, in the first VBlank after it loaded: the art's colours, the BGs and OBJs; its screens, queued while
// it loaded, follow in the same VBlank. Until then the bezel and the loading screen stay as the page before left them
static void CGearPages_Show(TCB *tcb, void *data) {
    CGearPages *pages = data;

#if defined(CGEAR_PAGES_PARTY)
    // Paper White 2: Party's fading, in the VBlanks after the one that shows it (none while the berry page shows, nor
    // once a page change is asked for: the loading screen's status icons use its palette rows, audit 2026-12-20)
    if (pages->visible && pages->berry == NULL && pages->swap == NULL) {
        CGearParty_VBlank(pages->page);
    }
#elif defined(CGEAR_PAGES_POCKET)
    // Paper White 2: Pocket's lit hexagon, the same
    if (pages->visible && pages->berry == NULL && pages->swap == NULL) {
        CGearPocket_VBlank(pages->page);
    }
#endif
    if (pages->visible || !pages->ready) {
        return;
    }
    GXS_LoadBGPltt(pages->artColours, CGEAR_ROW_ART * CGEAR_PALETTE_SIZE,
                   pages->art->paletteCount * CGEAR_PALETTE_SIZE);
    if (pages->panelPalettes != 0) {
        GXS_LoadBGPltt(pages->panelColours, CGEAR_PAGE_ROW_PANELS * CGEAR_PALETTE_SIZE,
                       pages->panelPalettes * CGEAR_PALETTE_SIZE);
    }
    CGearPages_SetBlend(pages);
    GFL_BGSysSetBGPriority(CGEAR_BG_ART, CGEAR_ART_PRIORITY);
    GFL_BGSysSetEnabledBGsB(GX_PLANEMASK_BG0 | GX_PLANEMASK_BG1 | GX_PLANEMASK_BG2 | GX_PLANEMASK_BG3 |
                            GX_PLANEMASK_OBJ);
    pages->visible = TRUE;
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
    context->arc = GFL_ArcSysCreateFileHandle(ARCID_C_GEAR, context->heapId);
    // The screens wait for the page to be ready, so that the loading screen stays until then
    CGearScreens_Hold(TRUE);
    CGearPages_InitBG(pages);
    CGearPages_InitText(context);
    CGearPages_InitActors(pages);

    // The clock and the date over the art; the status icons on the bezel's BG on DexNav and Pocket, whose OBJ rows
    // their icons take, OBJs on Party and Map. The clock and the DexNav's icons in the change's characters, which the
    // loading screen showed them in (the same pictures), so that they stay while the page loads
    MI_CpuFill8(&setup, 0, sizeof(CGearBarsSetup));
    setup.gameData = context->gameData;
    setup.font = MsgBGPrinter_GetFont(Field_GetMsgBGSys(GSYS_GetField(context->gsys)));
    setup.art = context->art;
    setup.firstChar = CGEAR_SWAP_CLOCK_FIRST_CHAR;
    setup.iconRow = CGEAR_PAGE_ROW_ICONS;
    if (page == CGEAR_PAGE_DEXNAV || page == CGEAR_PAGE_POCKET) {
        setup.iconFirstChar = CGEAR_SWAP_ICONS_FIRST_CHAR;
    } else {
        setup.iconsOnObj = TRUE;
        setup.iconRow = CGEAR_PARTY_OBJ_ROW_ICONS;
        setup.unit = context->unit;
        setup.palette = context->palette;
    }
    pages->bars = CGearBars_Create(&setup, context->heapId);
    // The bars' small font, for the page's text too
    context->font = CGearBars_GetFont(pages->bars);

#if defined(CGEAR_PAGES_POCKET)
    pages->page = CGearPocket_Create(context, pages->settings);
#elif defined(CGEAR_PAGES_PARTY)
    pages->page = CGearParty_Create(context);
#else
    if (page == CGEAR_PAGE_MAP) {
        pages->page = CGearMap_Create(context);
    } else {
        pages->page = CGearDexnav_Create(context, pages->settings);
    }
#endif

    CGearScreens_Queue(CGEAR_BG_BEZEL);
    CGearScreens_Queue(CGEAR_BG_LAYER);
    CGearScreens_Queue(CGEAR_BG_ART);
    CGearScreens_Queue(CGEAR_BG_BACK);
    pages->showTcb = GFL_VBlankTCBAdd(CGearPages_Show, pages, 0);
    CGearPages_CheckReady(pages);
    return pages;
}

void CGearPages_Free(CGearPages *pages) {
    CGearPageContext *context = &pages->context;
    BOOL change = FieldSubscreen_IsCGearPageChange(pages->subscreen);
    int bg;

    GFL_TCBRemove(pages->showTcb);
    if (pages->swap != NULL) {
        CGearSwap_Free(pages->swap);
    }
    if (pages->berry != NULL) {
        CGearBerryPage_Free(pages->berry);
    }
#if defined(CGEAR_PAGES_POCKET)
    CGearPocket_Free(pages->page);
#elif defined(CGEAR_PAGES_PARTY)
    CGearParty_Free(pages->page);
#else
    if (pages->shown == CGEAR_PAGE_MAP) {
        CGearMap_Free(pages->page);
    } else {
        CGearDexnav_Free(pages->page);
    }
#endif
    CGearBars_Free(pages->bars);
    ClActSys_FreePltt(context->palette);
    ClActRenderer_Delete(pages->renderer);
    ClActUnit_Delete(context->unit);
    GFL_StrBufFree(context->text);
#ifndef CGEAR_PAGES_PARTY
    GFL_StrBufFree(context->format);
#endif
    GFL_WordSetSystemFree(context->wordSet);
    GFL_MsgDataFree(context->msgData);
    if (pages->art != NULL) {
        GFL_HeapFree(pages->art);
    }
    GFL_ArcToolFree(context->arc);
    // Changing pages, the bezel and the loading screen stay on the screen for the next page
    if (!change) {
        G2S_BlendNone();
        GXS_SetVisibleWnd(GX_WNDMASK_NONE);
    }
    for (bg = CGEAR_BG_BEZEL; bg <= CGEAR_BG_BACK; bg++) {
        if (!change) {
            GFL_BGSysSetBGEnabled(bg, FALSE);
        }
        GFL_BGSysReleaseBG(bg);
    }
    GFL_HeapFree(pages);
}

// The grid's diagonal drift, by the VBlanks since the last frame (the Map's bottom layer stays still)
static void CGearPages_ScrollGrid(CGearPages *pages) {
    u32 vblank = OS_GetVBlankCount();

    if (pages->shown == CGEAR_PAGE_MAP) {
        return;
    }

    pages->scrollFrames += (u8)(vblank - pages->lastVBlank);
    pages->lastVBlank = vblank;
    while (pages->scrollFrames >= GRID_SCROLL_FRAMES) {
        GFL_BGSysMoveBGReq(CGEAR_BG_BACK, BG_MOVE_RIGHT, 1);
        GFL_BGSysMoveBGReq(CGEAR_BG_BACK, BG_MOVE_DOWN, 1);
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
        CGearPages_SetBlend(pages);
    }
}

// The berry page while the interaction menu asks for it, once the page shows: the page lends it the characters after
// its art up to the change's (its own canvases, grid and layer's, which the berry page's screens hide). TRUE while it
// has the touch screen
static BOOL CGearPages_UpdateBerry(CGearPages *pages) {
    CGearBerryHost host;

    if (pages->berry == NULL && (!pages->visible || !PaperWhite2_CGearBerry_GetRequest()->shown)) {
        return FALSE;
    }
    host.gsys = pages->context.gsys;
    host.bars = pages->bars;
    host.arc = pages->context.arc;
    host.art = pages->art;
    host.artFirstChar = CGEAR_PAGE_ART_FIRST_CHAR;
    host.chars[0][0] = CGEAR_PAGE_ART_FIRST_CHAR + pages->art->tileCount - 1;
    host.chars[0][1] = CGEAR_SWAP_FIRST_CHAR;
    host.chars[1][0] = 0;
    host.chars[1][1] = 0;
    host.artColours = NULL;
    // The grid drifts on from where it was, not by the time it was hidden
    pages->lastVBlank = OS_GetVBlankCount();
    return CGearBerryPage_Update(&pages->berry, &host);
}

// Starts the change to a page (this page's own to start it again): the loading screen, then the field's touch screen
// ends this page and starts it
static void CGearPages_StartSwap(CGearPages *pages, u32 page) {
    pages->settings->page = page;
    // The page's art makes room for the next page's: nothing draws on it any more
    GFL_HeapFree(pages->art);
    pages->art = NULL;
    pages->swap = CGearSwap_Create(pages->context.arc, page, pages->bezelColours, pages->bars, pages->context.heapId);
}

void CGearPages_Update(CGearPages *pages, BOOL active) {
    int touched;

    // Leaving for another page: nothing changes on the screen once the loading screen is asked for, and once it
    // shows the field's touch screen changes the page
    if (pages->swap != NULL) {
        if (CGearSwap_IsShown(pages->swap) && FieldSubscreen_IsReady(pages->subscreen)) {
            FieldSubscreen_ChangeCGearPage(pages->subscreen);
        }
        return;
    }
    // The berry page: the page stops (no touches, keys, darkening or drift) until it is given back as it was
    if (CGearPages_UpdateBerry(pages)) {
        return;
    }
    if (!pages->ready) {
        // Still drawing behind the loading screen: no touches yet
        active = FALSE;
    } else if (pages->visible) {
        CGearPages_SetDark(pages, !active);
    }
    CGearPages_ScrollGrid(pages);
    CGearBars_Update(pages->bars);
    // Focused (paperwhite2/cgear_focus.h) while it takes touches: the page moves its highlight and takes A and its own
    // keys
    pages->context.focused = active && !pages->requested && FieldSubscreen_IsCGearFocused(pages->subscreen);
    pages->context.keysTaken = FALSE;
#if defined(CGEAR_PAGES_POCKET)
    pages->requested = CGearPocket_Update(pages->page, active && !pages->requested, &pages->request);
#elif defined(CGEAR_PAGES_PARTY)
    pages->requested = CGearParty_Update(pages->page, active && !pages->requested, &pages->request);
#else
    if (pages->shown == CGEAR_PAGE_MAP) {
        pages->requested = CGearMap_Update(pages->page, active && !pages->requested, &pages->request);
    } else {
        pages->requested = CGearDexnav_Update(pages->page, active && !pages->requested, &pages->request);
    }
#endif
    CGearPages_CheckReady(pages);
    if (!active || pages->requested || !pages->visible || !FieldSubscreen_IsReady(pages->subscreen)) {
        return;
    }
#ifdef CGEAR_PAGES_PARTY
    // Party's menu open, or a second Pokémon being chosen: the tabs wait, and the menu takes B, START, L and R
    if (CGearParty_IsBusy(pages->page)) {
        return;
    }
    // Paper White 2: the party's size changed while the page was up (an event's gift, egg or trade): the page starts
    // again, as a change to itself, for the slots it makes at its start (audit 2026-12-20)
    if (CGearParty_HasCountChanged(pages->page)) {
        CGearPages_StartSwap(pages, pages->shown);
        return;
    }
#endif
    if (pages->context.keysTaken) {
        return;
    }
    // Focused, B at the page's top level ends the focus
    if (pages->context.focused && (GCTX_HIDGetPressedKeys() & PAD_BUTTON_B)) {
        FieldSubscreen_SetCGearFocus(pages->subscreen, CGEAR_FOCUS_ENDING);
        return;
    }
    // A tab, or L or R for the tab left or right of this page's (focused, START for Home)
    touched = CGearBars_GetTouchedPage();
    if (touched < 0) {
        touched = CGearBars_GetKeyedPage(pages->shown, pages->context.focused);
    }
    if (touched >= 0 && touched != pages->shown) {
        GFL_SndSEPlay(SEQ_SE_MSCL_07);
        CGearPages_StartSwap(pages, touched);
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
    if (!enabled || field == NULL || pages->swap != NULL) {
        return NULL;
    }
#ifdef CGEAR_PAGES_POCKET
    // An item of the Pocket page, used as its kind is
    if (pages->request.appId == CGEAR_REQUEST_ITEM) {
        event = CGearPocket_UseItem(pages->context.gsys, field, pages->request.appParam);
        GFL_SndSEPlay(event != NULL ? SEQ_SE_DECIDE3 : SEQ_SE_SYS_100);
        return event;
    }
#endif
#if defined(CGEAR_PAGES_PARTY)
    // Party's menu, as the party screen does it
    if (pages->request.appId == CGEAR_REQUEST_PARTY) {
        return CGearParty_CreateEvent(pages->context.gsys, field, pages->request.appParam);
    }
#elif !defined(CGEAR_PAGES_POCKET)
    // A place of the Map page's fly mode, flown to as the party's Fly does
    if (pages->request.appId == CGEAR_REQUEST_FLY) {
        event = CGearMap_CreateFlyEvent(pages->context.gsys, field, pages->request.appParam);
        GFL_SndSEPlay(event != NULL ? SEQ_SE_DECIDE1 : SEQ_SE_SYS_100);
        return event;
    }
#endif
    if (PaperWhite2_CGearEvent_CanOpen(pages->context.gsys, pages->request.appId)) {
        GFL_SndSEPlay(SEQ_SE_DECIDE3);
        event = PaperWhite2_CGearEvent_CreateWithParam(pages->context.gsys, field, pages->request.appId,
                                                       pages->request.appParam);
    } else {
        GFL_SndSEPlay(SEQ_SE_SYS_100);
    }
    return event;
}
