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

// The chart is drawn in eighths of a pixel, two samples a pixel each way, each pixel the blend of what its samples
// fall on in the nearest colour of the window palette
#define SUB 8
#define SAMPLES 2
// The samples' spacing, in eighths
#define SAMPLE_STEP (SUB / SAMPLES)
// The pentagon's border, about a pixel wide (a pixel over cos 36 degrees, in eighths, off its corners' radius), and
// half a spoke's width
#define EDGE_INSET 10
#define SPOKE_HALF_WIDTH 4

// A strength's share of the radius, in thousandths, at each strength of 10: not straight, so a berry's 10 shows and
// its 40 still reaches further, and a flavour of 0 leaves a small core, so a berry of one flavour isn't a sliver. In
// between, straight; past the last, the whole radius
static const u16 sScale[] = { 200, 500, 700, 850, 1000 };
#define SCALE_STEP 10

// What a sample falls on, each with its colour from the window palette: the panel (its blue), the pentagon's border,
// its inside, the berry's shape, and the spokes over the inside and over the shape
enum {
    PART_PANEL,
    PART_EDGE,
    PART_INSIDE,
    PART_SHAPE,
    PART_SPOKE,
    PART_SHAPE_SPOKE,
    PART_COUNT,
};

static const u8 sPartColors[PART_COUNT] = { 8, 4, 1, 12, 3, 9 };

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

// The axes, from the top clockwise, as 256 times the unit vector (sin, -cos of 0, 72, 144, 216 and 288 degrees)
static const s16 sAxes[FLAVOR_COUNT][2] = {
    { 0, -256 }, { 243, -79 }, { 150, 207 }, { -150, 207 }, { -243, -79 },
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

// A strength's distance from the centre, in eighths of a pixel
static s32 ScaledLength(u32 strength) {
    u32 step = strength / SCALE_STEP;
    s32 share;

    if (step >= NELEMS(sScale) - 1) {
        share = sScale[NELEMS(sScale) - 1];
    } else {
        share = sScale[step] + (sScale[step + 1] - sScale[step]) * (s32)(strength % SCALE_STEP) / SCALE_STEP;
    }
    return RADIUS * SUB * share / 1000;
}

// A corner, in eighths of a pixel from the centre: a flavour's axis at a length
static void GetCorner(s32 *corner, u32 flavor, s32 length) {
    corner[0] = sAxes[flavor][0] * length / 256;
    corner[1] = sAxes[flavor][1] * length / 256;
}

// The corners of the pentagon at its full radius, in eighths of a pixel in the window, for the labels
static void GetCorners(s32 corners[FLAVOR_COUNT][2]) {
    s32 i;

    for (i = 0; i < FLAVOR_COUNT; i++) {
        GetCorner(corners[i], i, RADIUS * SUB);
        corners[i][0] += CENTRE_X * SUB + SUB / 2;
        corners[i][1] += CENTRE_Y * SUB + SUB / 2;
    }
}

static s32 SquareRoot(s32 value) {
    s32 root = 0;
    s32 bit = 1 << 30;

    while (bit > value) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (value >= root + bit) {
            value -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

// A line through two points, as a * x + b * y + c, positive on the centre's side of a sector's outer edge, and the
// value within which a point is nearer than NEAR_DISTANCE to it
typedef struct {
    s32 a;
    s32 b;
    s32 c;
    s32 near;
} ChartLine;

// A pixel nearer than this to an edge or a spoke, in eighths, is sampled; any other takes the colour at its centre
#define NEAR_DISTANCE 6

static void SetLine(ChartLine *line, const s32 *p, const s32 *q) {
    line->a = p[1] - q[1];
    line->b = q[0] - p[0];
    line->c = -(line->a * p[0] + line->b * p[1]);
    line->near = NEAR_DISTANCE * SquareRoot(line->a * line->a + line->b * line->b);
}

static s32 LineValue(const ChartLine *line, s32 x, s32 y) {
    return line->a * x + line->b * y + line->c;
}

// Each sector's outer edges (the sector between flavours i and i + 1): the pentagon's, its border's inner edge and
// the berry's shape's
typedef struct {
    ChartLine frame[FLAVOR_COUNT];
    ChartLine inset[FLAVOR_COUNT];
    ChartLine shape[FLAVOR_COUNT];
} ChartLines;

static const u8 sNextFlavor[FLAVOR_COUNT] = { 1, 2, 3, 4, 0 };

static void SetLines(ChartLines *lines, const u8 *strengths) {
    s32 a[2], b[2];
    s32 i, next;

    for (i = 0; i < FLAVOR_COUNT; i++) {
        next = sNextFlavor[i];
        GetCorner(a, i, RADIUS * SUB);
        GetCorner(b, next, RADIUS * SUB);
        SetLine(&lines->frame[i], a, b);
        GetCorner(a, i, RADIUS * SUB - EDGE_INSET);
        GetCorner(b, next, RADIUS * SUB - EDGE_INSET);
        SetLine(&lines->inset[i], a, b);
        GetCorner(a, i, ScaledLength(strengths[i]));
        GetCorner(b, next, ScaledLength(strengths[next]));
        SetLine(&lines->shape[i], a, b);
    }
}

// Each axis's cross product with a point, in eighths of a pixel times 256: its distance from the axis's line, signed
static void GetCrosses(s32 *crosses, s32 x, s32 y) {
    s32 i;

    for (i = 0; i < FLAVOR_COUNT; i++) {
        crosses[i] = sAxes[i][0] * y - sAxes[i][1] * x;
    }
}

// The sector a point is in: between the axis it is clockwise of and the next
static u32 GetSector(const s32 *crosses) {
    s32 i;

    for (i = 0; i < FLAVOR_COUNT; i++) {
        if (crosses[i] >= 0 && crosses[sNextFlavor[i]] < 0) {
            return i;
        }
    }
    return 0;
}

static BOOL IsOnSpoke(const s32 *crosses, u32 sector, s32 halfWidth) {
    s32 here = crosses[sector];
    s32 next = crosses[sNextFlavor[sector]];

    return (here < halfWidth * 256 && here > -halfWidth * 256) || (next < halfWidth * 256 && next > -halfWidth * 256);
}

static BOOL IsNear(const ChartLine *line, s32 value) {
    return value < line->near && value > -line->near;
}

// What a point falls on, in eighths of a pixel from the centre. A spoke is a sector's own axis or the next one's.
// With near, also whether anything that changes is within NEAR_DISTANCE of the point (for a pixel's centre: whether
// the pixel needs its samples)
static u32 GetPart(const ChartLines *lines, s32 x, s32 y, BOOL *near) {
    s32 crosses[FLAVOR_COUNT];
    u32 sector;
    s32 frame, inset, shape;
    BOOL inShape, onSpoke;

    GetCrosses(crosses, x, y);
    sector = GetSector(crosses);
    frame = LineValue(&lines->frame[sector], x, y);
    inset = LineValue(&lines->inset[sector], x, y);
    shape = LineValue(&lines->shape[sector], x, y);
    if (near != NULL) {
        *near = IsOnSpoke(crosses, sector, SPOKE_HALF_WIDTH + NEAR_DISTANCE) || IsNear(&lines->frame[sector], frame) ||
                IsNear(&lines->inset[sector], inset) || IsNear(&lines->shape[sector], shape);
    }
    if (frame < 0) {
        return PART_PANEL;
    }
    inShape = shape >= 0;
    if (inset < 0) {
        // (the shape covers the border where it reaches it, so it has no light rim)
        return inShape ? PART_SHAPE : PART_EDGE;
    }
    onSpoke = IsOnSpoke(crosses, sector, SPOKE_HALF_WIDTH);
    if (inShape) {
        return onSpoke ? PART_SHAPE_SPOKE : PART_SHAPE;
    }
    return onSpoke ? PART_SPOKE : PART_INSIDE;
}

// The palette colour nearest to a blend of the parts' colours, weighted by how many samples fell on each
static u32 BlendColor(const u16 *palette, const u8 *counts) {
    s32 red = 0, green = 0, blue = 0;
    s32 i, dr, dg, db, distance, best, bestDistance;
    u16 color;

    for (i = 0; i < PART_COUNT; i++) {
        color = palette[sPartColors[i]];
        red += (color & 31) * counts[i];
        green += (color >> 5 & 31) * counts[i];
        blue += (color >> 10 & 31) * counts[i];
    }
    best = sBlendColors[0];
    bestDistance = 0x7fffffff;
    for (i = 0; i < NELEMS(sBlendColors); i++) {
        color = palette[sBlendColors[i]];
        dr = red - (color & 31) * SAMPLES * SAMPLES;
        dg = green - (color >> 5 & 31) * SAMPLES * SAMPLES;
        db = blue - (color >> 10 & 31) * SAMPLES * SAMPLES;
        distance = dr * dr + dg * dg + db * db;
        if (distance < bestDistance) {
            bestDistance = distance;
            best = sBlendColors[i];
        }
    }
    return best;
}

static void DrawChart(GFLBitmap *bitmap, const u8 *strengths) {
    // The window palette, as the bag loaded it for the player's sex
    const u16 *palette = (const u16 *)HW_DB_BG_PLTT + CHART_PALETTE * 16;
    ChartLines lines;
    u8 counts[PART_COUNT];
    s32 x, y, i, j, dx, dy, part;
    BOOL near;

    SetLines(&lines, strengths);
    for (y = -RADIUS - 1; y <= RADIUS + 1; y++) {
        for (x = -RADIUS - 1; x <= RADIUS + 1; x++) {
            if (x * x + y * y > (RADIUS + 2) * (RADIUS + 2)) {
                continue;
            }
            // (the pixel's corner, in eighths from the centre, which is a pixel's middle)
            dx = x * SUB - SUB / 2;
            dy = y * SUB - SUB / 2;
            part = GetPart(&lines, dx + SUB / 2, dy + SUB / 2, &near);
            if (!near) {
                if (part != PART_PANEL) {
                    SetPixel(bitmap, CENTRE_X + x, CENTRE_Y + y, sPartColors[part]);
                }
                continue;
            }
            for (i = 0; i < PART_COUNT; i++) {
                counts[i] = 0;
            }
            for (i = 0; i < SAMPLES; i++) {
                for (j = 0; j < SAMPLES; j++) {
                    counts[GetPart(&lines, dx + j * SAMPLE_STEP + SAMPLE_STEP / 2,
                                   dy + i * SAMPLE_STEP + SAMPLE_STEP / 2, NULL)]++;
                }
            }
            if (counts[PART_PANEL] != SAMPLES * SAMPLES) {
                SetPixel(bitmap, CENTRE_X + x, CENTRE_Y + y, BlendColor(palette, counts));
            }
        }
    }
}

static void Print(ItemMenuWork *work, StrBuf *text, s32 x, s32 y, Font *font) {
    PrintQueue_PrintColor(work->printQueue, BmpWin_GetBitmap(sWindow), x, y, text, font, TEXT_COLOR);
    sFlushPending = TRUE;
}

static void PrintLabels(ItemMenuWork *work, const u8 *strengths) {
    s32 corners[FLAVOR_COUNT][2];
    s32 i, x, width;

    GetCorners(corners);
    for (i = 0; i < FLAVOR_COUNT; i++) {
        GFL_MsgDataLoadStrbuf(work->msgData, sLabels[i].text, work->strbuf);
        WordSetNumber(work->wordSet, 0, strengths[i], 2, 0, TRUE);
        GFL_WordSetFormatStrbuf(work->wordSet, work->expandBuf, work->strbuf);
        width = GFL_FontGetBlockWidth(work->expandBuf, sSmallFont, 0);
        x = corners[i][0] / SUB + sLabels[i].x;
        if (sLabels[i].align == ALIGN_CENTRE) {
            x -= width / 2;
        } else if (sLabels[i].align == ALIGN_RIGHT) {
            x -= width;
        }
        Print(work, work->expandBuf, x, corners[i][1] / SUB + sLabels[i].y, sSmallFont);
    }
}

void PaperWhite2_BerryChart_Draw(ItemMenuWork *work, u32 item, u32 count) {
    const u8 *strengths;
    GFLBitmap *bitmap;

    if (!PaperWhite2_BerryChart_Shows(work->pocket, item)) {
        return;
    }
    strengths = GetStrengths(item);
    bitmap = BmpWin_GetBitmap(sWindow);
    GFL_BitmapFill(bitmap, 0);
    DrawChart(bitmap, strengths);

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
