#include "types.h"
#include "app/itemmenu.h"
#include "constants/arc.h"
#include "constants/bag.h"
#include "gfl/bg_sys.h"
#include "gfl/bmp.h"
#include "gfl/bmpwin.h"
#include "gfl/msg.h"
#include "paperwhite2/berry_chart.h"
#include "paperwhite2/berry_flavours_config.h"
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

// The berry's name, centred over the icon box (whose middle is x 56 on the screen), and its count beside the box
#define NAME_CENTRE_X 48
#define NAME_Y 18
#define COUNT_X 82
#define COUNT_Y 46

// The pentagon: its centre and the radius a berry's highest strength reaches
#define CENTRE_X 180
#define CENTRE_Y 40
#define RADIUS 20
// A flavour of 0 still reaches this far, in doubled pixels, so that a berry of one flavour is a thin kite, not a line
#define LEAST_LENGTH 5

// The colours, from the window palette: the pentagon's inside and edge, its spokes, and the berry's shape and edge
#define COLOR_INSIDE 1
#define COLOR_EDGE 4
#define COLOR_SPOKE 3
#define COLOR_SHAPE 12
#define COLOR_SHAPE_EDGE 13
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

// The axes, from the top clockwise, as 256 times the unit vector (sin, -cos of 0, 72, 144, 216 and 288 degrees)
static const s16 sAxes[FLAVOR_COUNT][2] = {
    { 0, -256 }, { 243, -79 }, { 150, 207 }, { -150, 207 }, { -243, -79 },
};

static const u8 sStrengths[PAPERWHITE2_BERRY_COUNT][FLAVOR_COUNT] = PAPERWHITE2_BERRY_FLAVOURS;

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
    { BtlMain_Text_BerryFlavorSpicy, 0, -16, ALIGN_CENTRE },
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

BOOL PaperWhite2_BerryChart_Shows(u32 pocket, u32 item) {
    return pocket == BAG_POCKET_BERRIES && item >= PAPERWHITE2_BERRY_FIRST &&
           item < PAPERWHITE2_BERRY_FIRST + PAPERWHITE2_BERRY_COUNT;
}

void PaperWhite2_BerryChart_Hide(void) {
    if (sShown) {
        BmpWin_ClearScreen(sWindow);
        GFL_BGSysQueueScrLoad(CHART_BG);
        sShown = FALSE;
    }
}

static void SetPixel(GFLBitmap *bitmap, s32 x, s32 y, u32 color) {
    u8 *pixel;
    u32 shift;

    if (x < 0 || y < 0 || x >= CHART_TILES_WIDE * 8 || y >= CHART_TILES_HIGH * 8) {
        return;
    }
    pixel = &bitmap->pixels[((y / 8) * CHART_TILES_WIDE + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2];
    shift = (x & 1) * 4;
    *pixel = (*pixel & ~(15 << shift)) | (color << shift);
}

// A line between two pixels (Bresenham's)
static void DrawLine(GFLBitmap *bitmap, s32 x0, s32 y0, s32 x1, s32 y1, u32 color) {
    s32 dx = x1 > x0 ? x1 - x0 : x0 - x1;
    s32 dy = y1 > y0 ? y0 - y1 : y1 - y0;
    s32 stepX = x0 < x1 ? 1 : -1;
    s32 stepY = y0 < y1 ? 1 : -1;
    s32 error = dx + dy;
    s32 twice;

    while (TRUE) {
        SetPixel(bitmap, x0, y0, color);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        // (both steps test the error from before either)
        twice = error * 2;
        if (twice >= dy) {
            error += dy;
            x0 += stepX;
        }
        if (twice <= dx) {
            error += dx;
            y0 += stepY;
        }
    }
}

// Which side of the edge from a to b a point is on, in doubled pixels
static s32 EdgeSide(const s32 *a, const s32 *b, s32 x, s32 y) {
    return (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]);
}

// The pixels whose centres are inside the triangle of the centre and two corners, corners in doubled pixels
static void FillWedge(GFLBitmap *bitmap, const s32 *a, const s32 *b, u32 color) {
    s32 centre[2] = { CENTRE_X * 2 + 1, CENTRE_Y * 2 + 1 };
    s32 x, y, s0, s1, s2;

    if (EdgeSide(centre, a, b[0], b[1]) == 0) {
        return;
    }
    for (y = CENTRE_Y - RADIUS - 1; y <= CENTRE_Y + RADIUS + 1; y++) {
        for (x = CENTRE_X - RADIUS - 1; x <= CENTRE_X + RADIUS + 1; x++) {
            s0 = EdgeSide(centre, a, x * 2 + 1, y * 2 + 1);
            s1 = EdgeSide(a, b, x * 2 + 1, y * 2 + 1);
            s2 = EdgeSide(b, centre, x * 2 + 1, y * 2 + 1);
            if ((s0 >= 0 && s1 >= 0 && s2 >= 0) || (s0 <= 0 && s1 <= 0 && s2 <= 0)) {
                SetPixel(bitmap, x, y, color);
            }
        }
    }
}

// The corners of a shape, in doubled pixels, each axis's at its share of the radius
static void GetCorners(s32 corners[FLAVOR_COUNT][2], const u8 *strengths, u32 highest) {
    s32 i, length;

    for (i = 0; i < FLAVOR_COUNT; i++) {
        if (highest == 0) {
            length = RADIUS * 2;
        } else {
            length = RADIUS * 2 * strengths[i] / highest;
            if (length < LEAST_LENGTH) {
                length = LEAST_LENGTH;
            }
        }
        corners[i][0] = CENTRE_X * 2 + 1 + sAxes[i][0] * length / 256;
        corners[i][1] = CENTRE_Y * 2 + 1 + sAxes[i][1] * length / 256;
    }
}

static void DrawOutline(GFLBitmap *bitmap, s32 corners[FLAVOR_COUNT][2], u32 color) {
    s32 i, next;

    for (i = 0; i < FLAVOR_COUNT; i++) {
        next = (i + 1) % FLAVOR_COUNT;
        DrawLine(bitmap, corners[i][0] / 2, corners[i][1] / 2, corners[next][0] / 2, corners[next][1] / 2, color);
    }
}

static void DrawChart(GFLBitmap *bitmap, const u8 *strengths, u32 highest) {
    s32 frame[FLAVOR_COUNT][2];
    s32 shape[FLAVOR_COUNT][2];
    s32 i;

    GetCorners(frame, strengths, 0);
    GetCorners(shape, strengths, highest);
    for (i = 0; i < FLAVOR_COUNT; i++) {
        FillWedge(bitmap, frame[i], frame[(i + 1) % FLAVOR_COUNT], COLOR_INSIDE);
    }
    for (i = 0; i < FLAVOR_COUNT; i++) {
        DrawLine(bitmap, CENTRE_X, CENTRE_Y, frame[i][0] / 2, frame[i][1] / 2, COLOR_SPOKE);
    }
    for (i = 0; i < FLAVOR_COUNT; i++) {
        FillWedge(bitmap, shape[i], shape[(i + 1) % FLAVOR_COUNT], COLOR_SHAPE);
    }
    DrawOutline(bitmap, shape, COLOR_SHAPE_EDGE);
    DrawOutline(bitmap, frame, COLOR_EDGE);
}

static void Print(ItemMenuWork *work, StrBuf *text, s32 x, s32 y, Font *font) {
    PrintQueue_PrintColor(work->printQueue, BmpWin_GetBitmap(sWindow), x, y, text, font, TEXT_COLOR);
    sFlushPending = TRUE;
}

static void PrintLabels(ItemMenuWork *work, const u8 *strengths) {
    s32 corners[FLAVOR_COUNT][2];
    s32 i, x, width;

    GetCorners(corners, strengths, 0);
    for (i = 0; i < FLAVOR_COUNT; i++) {
        GFL_MsgDataLoadStrbuf(work->msgData, sLabels[i].text, work->strbuf);
        WordSetNumber(work->wordSet, 0, strengths[i], 2, 0, TRUE);
        GFL_WordSetFormatStrbuf(work->wordSet, work->expandBuf, work->strbuf);
        width = GFL_FontGetBlockWidth(work->expandBuf, sSmallFont, 0);
        x = corners[i][0] / 2 + sLabels[i].x;
        if (sLabels[i].align == ALIGN_CENTRE) {
            x -= width / 2;
        } else if (sLabels[i].align == ALIGN_RIGHT) {
            x -= width;
        }
        Print(work, work->expandBuf, x, corners[i][1] / 2 + sLabels[i].y, sSmallFont);
    }
}

void PaperWhite2_BerryChart_Draw(ItemMenuWork *work, u32 item, u32 count) {
    const u8 *strengths;
    GFLBitmap *bitmap;
    u32 i, highest;

    if (!PaperWhite2_BerryChart_Shows(work->pocket, item)) {
        return;
    }
    strengths = sStrengths[item - PAPERWHITE2_BERRY_FIRST];
    highest = 0;
    for (i = 0; i < FLAVOR_COUNT; i++) {
        if (strengths[i] > highest) {
            highest = strengths[i];
        }
    }
    bitmap = BmpWin_GetBitmap(sWindow);
    GFL_BitmapFill(bitmap, 0);
    DrawChart(bitmap, strengths, highest);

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
    return PaperWhite2_BerryChart_Shows(work->pocket, item) ? x - 72 : x;
}
