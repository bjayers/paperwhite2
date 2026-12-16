#include "types.h"
#include "app/itemmenu.h"
#include "constants/arc.h"
#include "constants/bag.h"
#include "gfl/bg_sys.h"
#include "gfl/bmp.h"
#include "gfl/bmpwin.h"
#include "gfl/msg.h"
#include "nitro/hw.h"
#include "paperwhite2/berry_chart.h"
#include "paperwhite2/berry_flavours_config.h"
#include "paperwhite2/radar_chart.h"
#include "system/gf_font.h"
#include "system/printsys.h"
#include "system/wordset.h"
#include "text/system/btl_main.h"

// Paper White 2: the bag's flavour chart, a first look to be polished (include/paperwhite2/berry_chart.h)

// The window, on the top screen's text layer over the panel: columns 1 to 30 and rows 3 to 11, so its pixels are the
// screen's less (8, 24). Palette 0, the bag's text windows' own, whose colours follow the player's sex
#define CHART_BG 6
#define CHART_TILE_X 1
#define CHART_TILE_Y 3
#define CHART_TILES_WIDE 30
#define CHART_TILES_HIGH 9
#define CHART_PALETTE 0

// The berry's name, centred over the icon box (whose middle is x 64 on the screen), and its count beside the box,
// with room for "x999" before the chart's left labels
#define NAME_CENTRE_X 56
#define NAME_Y 18
#define COUNT_X 90
#define COUNT_Y 46

// The pentagon: its centre and its radius, in pixels
#define CENTRE_X 174
#define CENTRE_Y 40
#define RADIUS 20

// The pentagon's border, about a pixel wide (a pixel over cos 36 degrees, in eighths, off its corners' radius), and
// half a spoke's width (include/paperwhite2/radar_chart.h)
#define EDGE_INSET 10
#define SPOKE_HALF_WIDTH 4

// A strength's share of the radius, in thousandths, at each strength of 10: not straight, so a berry's 10 shows and
// its 40 still reaches further, and a flavour of 0 leaves a small core, so a berry of one flavour isn't a sliver. In
// between, straight; past the last, the whole radius
static const u16 sScale[] = { 200, 500, 700, 850, 1000 };
#define SCALE_STEP 10

// Each part's colour from the window palette (RADAR_PART_*): the panel's blue (to blend into), the pentagon's border,
// its inside, the berry's shape, and the spokes over the inside and over the shape
static const u8 sPartColors[RADAR_PART_COUNT] = { 8, 4, 1, 12, 3, 9 };

// The colours a blend may take: the window palette's two ramps, light to the panel's blue and on to dark (0 is
// clear, 6 and 7 the panel's dots, 14 and 15 the text's)
static const u8 sBlendColors[] = { 1, 2, 3, 4, 5, 8, 9, 10, 11, 12, 13 };

#define TEXT_COLOR PRINT_COLOR(15, 14, 0)

// The small font's archive member
#define SMALL_FONT_FILE 1

enum {
    FLAVOR_SPICY,
    FLAVOR_DRY,
    FLAVOR_SWEET,
    FLAVOR_BITTER,
    FLAVOR_SOUR,
    FLAVOR_COUNT,
};

static const u8 sStrengths[PAPERWHITE2_BERRY_COUNT][FLAVOR_COUNT] = PAPERWHITE2_BERRY_FLAVOURS;
// The berries outside Cheri to Rowap, the hack's own (the Roseli Berry)
static const u16 sExtraItems[PAPERWHITE2_BERRY_EXTRA_COUNT] = PAPERWHITE2_BERRY_EXTRA_ITEMS;
static const u8 sExtraStrengths[PAPERWHITE2_BERRY_EXTRA_COUNT][FLAVOR_COUNT] = PAPERWHITE2_BERRY_EXTRA_FLAVOURS;

// Each label: its text, where it sits beside its corner, and how it lines up with that point
enum {
    ALIGN_CENTRE,
    ALIGN_LEFT,
    ALIGN_RIGHT,
};

typedef struct {
    u16 text;
    s8 x;
    s8 y;
    u8 align;
} ChartLabel;

// (the small font sits about 2 pixels high, so each y is 2 lower than the text's top would be)
// clang-format off
static const ChartLabel sLabels[FLAVOR_COUNT] = {
    { BtlMain_Text_BerryFlavorSpicy, 0, -10, ALIGN_CENTRE },
    { BtlMain_Text_BerryFlavorDry, 4, -5, ALIGN_LEFT },
    { BtlMain_Text_BerryFlavorSweet, -2, 3, ALIGN_LEFT },
    { BtlMain_Text_BerryFlavorBitter, 2, 3, ALIGN_RIGHT },
    { BtlMain_Text_BerryFlavorSour, -4, -5, ALIGN_RIGHT },
};
// clang-format on

static BmpWin *sWindow;
static Font *sSmallFont;
static BOOL sFlushPending;
static BOOL sShown;

void PaperWhite2_BerryChart_Create(ItemMenuWork *work) {
    sWindow = BmpWin_CreateDynamic(CHART_BG, CHART_TILE_X, CHART_TILE_Y, CHART_TILES_WIDE, CHART_TILES_HIGH,
                                   CHART_PALETTE, TRUE);
    sSmallFont = GFL_FontCreate(ARCID_FONT, SMALL_FONT_FILE, 0, FALSE, work->heapId);
    sFlushPending = FALSE;
    sShown = FALSE;
}

void PaperWhite2_BerryChart_Free(void) {
    BmpWin_Free(sWindow);
    GFL_FontFree(sSmallFont);
    sWindow = NULL;
    sSmallFont = NULL;
}

// A berry's five strengths, or NULL for an item that isn't a berry
static const u8 *GetStrengths(u32 item) {
    u32 i;

    if (item >= PAPERWHITE2_BERRY_FIRST && item < PAPERWHITE2_BERRY_FIRST + PAPERWHITE2_BERRY_COUNT) {
        return sStrengths[item - PAPERWHITE2_BERRY_FIRST];
    }
    for (i = 0; i < PAPERWHITE2_BERRY_EXTRA_COUNT; i++) {
        if (sExtraItems[i] == item) {
            return sExtraStrengths[i];
        }
    }
    return NULL;
}

BOOL PaperWhite2_BerryChart_Shows(u32 pocket, u32 item) {
    return pocket == BAG_POCKET_BERRIES && GetStrengths(item) != NULL;
}

void PaperWhite2_BerryChart_Hide(void) {
    if (sShown) {
        BmpWin_ClearScreen(sWindow);
        GFL_BGSysQueueScrLoad(CHART_BG);
        sShown = FALSE;
    }
}

// A strength's distance from the centre, in eighths of a pixel
static s32 ScaledLength(u32 strength) {
    u32 step = strength / SCALE_STEP;
    s32 share;

    if (step >= NELEMS(sScale) - 1) {
        share = sScale[NELEMS(sScale) - 1];
    } else {
        share = sScale[step] + (sScale[step + 1] - sScale[step]) * (s32)(strength % SCALE_STEP) / SCALE_STEP;
    }
    return RADIUS * RADAR_CHART_SUB * share / 1000;
}

// The chart's style, with the window palette as the bag loaded it for the player's sex
static void GetStyle(RadarChartStyle *style) {
    style->axes = FLAVOR_COUNT;
    style->centreX = CENTRE_X;
    style->centreY = CENTRE_Y;
    style->radius = RADIUS;
    style->edgeInset = EDGE_INSET;
    style->spokeHalfWidth = SPOKE_HALF_WIDTH;
    style->partColors = sPartColors;
    style->blendColors = sBlendColors;
    style->blendColorCount = NELEMS(sBlendColors);
    style->palette = (const u16 *)HW_DB_BG_PLTT + CHART_PALETTE * 16;
}

static void Print(ItemMenuWork *work, StrBuf *text, s32 x, s32 y, Font *font) {
    PrintQueue_PrintColor(work->printQueue, BmpWin_GetBitmap(sWindow), x, y, text, font, TEXT_COLOR);
    sFlushPending = TRUE;
}

static void PrintLabels(ItemMenuWork *work, const u8 *strengths) {
    RadarChartStyle style;
    s32 corner[2];
    s32 i, x, width;

    GetStyle(&style);
    for (i = 0; i < FLAVOR_COUNT; i++) {
        RadarChart_GetCorner(&style, i, RADIUS * RADAR_CHART_SUB, corner);
        GFL_MsgDataLoadStrbuf(work->msgData, sLabels[i].text, work->strbuf);
        WordSetNumber(work->wordSet, 0, strengths[i], 2, 0, TRUE);
        GFL_WordSetFormatStrbuf(work->wordSet, work->expandBuf, work->strbuf);
        width = GFL_FontGetBlockWidth(work->expandBuf, sSmallFont, 0);
        x = corner[0] / RADAR_CHART_SUB + sLabels[i].x;
        if (sLabels[i].align == ALIGN_CENTRE) {
            x -= width / 2;
        } else if (sLabels[i].align == ALIGN_RIGHT) {
            x -= width;
        }
        Print(work, work->expandBuf, x, corner[1] / RADAR_CHART_SUB + sLabels[i].y, sSmallFont);
    }
}

void PaperWhite2_BerryChart_Draw(ItemMenuWork *work, u32 item, u32 count) {
    RadarChartStyle style;
    s32 lengths[FLAVOR_COUNT];
    const u8 *strengths;
    GFLBitmap *bitmap;
    u32 i;

    if (!PaperWhite2_BerryChart_Shows(work->pocket, item)) {
        return;
    }
    strengths = GetStrengths(item);
    bitmap = BmpWin_GetBitmap(sWindow);
    GFL_BitmapFill(bitmap, 0);
    GetStyle(&style);
    for (i = 0; i < FLAVOR_COUNT; i++) {
        lengths[i] = ScaledLength(strengths[i]);
    }
    RadarChart_Draw(bitmap, &style, lengths);

    // (the bag's own name string centres itself in its window, which this one isn't)
    GFL_MsgDataLoadStrbuf(work->msgData, BtlMain_Text_BerryName, work->strbuf);
    ItemMenu_SetItemName(work, 0, item);
    GFL_WordSetFormatStrbuf(work->wordSet, work->expandBuf, work->strbuf);
    Print(work, work->expandBuf, NAME_CENTRE_X - GFL_FontGetBlockWidth(work->expandBuf, work->font, 0) / 2, NAME_Y,
          work->font);
    GFL_MsgDataLoadStrbuf(work->msgData, BtlMain_Text_X, work->strbuf);
    WordSetNumber(work->wordSet, 0, count, 3, 0, TRUE);
    GFL_WordSetFormatStrbuf(work->wordSet, work->expandBuf, work->strbuf);
    Print(work, work->expandBuf, COUNT_X, COUNT_Y, work->font);
    PrintLabels(work, strengths);

    // The bag's name and count windows have written their maps; this one's goes over them
    BmpWin_FlushChar(sWindow);
    BmpWin_FlushMap(sWindow);
    GFL_BGSysQueueScrLoad(CHART_BG);
    sShown = TRUE;
}

void PaperWhite2_BerryChart_Flush(ItemMenuWork *work) {
    if (sWindow != NULL && sFlushPending && !PrintQueue_IsBitmapPending(work->printQueue, BmpWin_GetBitmap(sWindow))) {
        BmpWin_FlushChar(sWindow);
        sFlushPending = FALSE;
    }
}

s16 PaperWhite2_BerryChart_IconX(ItemMenuWork *work, u32 item, s16 x) {
    return PaperWhite2_BerryChart_Shows(work->pocket, item) ? x - 64 : x;
}
