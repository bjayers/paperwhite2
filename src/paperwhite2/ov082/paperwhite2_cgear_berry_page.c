#include "types.h"
#include "constants/arc.h"
#include "constants/bag.h"
#include "constants/text_banks.h"
#include "field/field.h"
#include "field/field_msgbg.h"
#include "gfl/bg_sys.h"
#include "gfl/bmp.h"
#include "gfl/gx_layers.h"
#include "gfl/heap.h"
#include "gfl/msg.h"
#include "gfl/str.h"
#include "gfl/tcb.h"
#include "nitro/gx.h"
#include "nitro/hw.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "paperwhite2/cgear_bars.h"
#include "paperwhite2/cgear_berry.h"
#include "paperwhite2/interact.h"
#include "paperwhite2/radar_chart.h"
#include "save/bag.h"
#include "system/game_data.h"
#include "system/game_system.h"
#include "system/gf_font.h"
#include "system/palanm.h"
#include "system/printsys.h"
#include "system/str_tool.h"
#include "system/wordset.h"
#include "text/system/dexnav.h"

// Paper White 2: the C-Gear's berry page (include/paperwhite2/cgear_bars.h; docs/paperwhite2/plugins.md, C-Gear, "The
// berry page"; design/cgear.md, "The berry page"). Compiled into every page's overlay as the bars are: Home's (79) by
// src/paperwhite2/ov079/paperwhite2_cgear_home_berry_page.c, Pocket's (84) and Party's (85) by theirs.
//
// It shows on the bezel's BG and the art's, as the loading screen does (CGearSwap): the bezel, the loading screen's art
// in every cell the bezel leaves clear (in the bezel's cells on the art's BG, under it), the page's art with its clock
// on the art's BG (its status bar shows where the loading screen is clear) and the status icons on the bezel's BG. Over
// the loading screen's middle, its grid tile in every cell (no centre animation), a canvas with the berry's name,
// count, chart and description and the species' flavours: only its cells with something drawn take characters, from
// the page's that only BG1 and BG3 show, then BG3's and BG1's screens (those BGs are hidden). Everything it writes over
// the page's (the characters, the two screens' buffers, the palettes, the BGs shown and the blend) is kept first and
// put back in one VBlank when the request ends

#define SCREEN_TILE 0x3ff
#define SCREEN_FLIPS 0xc00
#define SCREEN_PALETTE_SHIFT 12
#define SCREEN_WIDTH 32
#define SCREEN_CELLS (SCREEN_WIDTH * SCREEN_WIDTH)
#define SCREEN_SIZE (SCREEN_CELLS * 2)
#define PALETTE_COLOURS 16

// The hidden BGs' screens (BG3's at 0x6000, BG1's at 0x7800, paperwhite2/cgear_bars.h), as characters of the bezel's
// BG, whose characters start at 0
#define BACK_SCREEN_CHAR (0x6000 / CGEAR_TILE_SIZE)
#define LAYER_SCREEN_CHAR (0x7800 / CGEAR_TILE_SIZE)
#define SCREEN_CHARS (SCREEN_SIZE / CGEAR_TILE_SIZE)
#define RANGE_COUNT (CGEAR_BERRY_HOST_RANGES + 2)

// The canvas: the middle between the status bar and the tab bar, inside the bezel's sides (tiles)
#define CANVAS_X 2
#define CANVAS_Y 4
#define CANVAS_WIDTH 28
#define CANVAS_HEIGHT 17
#define CANVAS_CELLS (CANVAS_WIDTH * CANVAS_HEIGHT)
#define CANVAS_LEFT (CANVAS_X * 8)
#define CANVAS_TOP (CANVAS_Y * 8)

// The berry page's own palette row: the loading screen's colours (its grid's are the same), with the text's and the
// chart's in the indices its grid leaves (below), and the theme's in 13 to 15
#define ROW_BERRY (CGEAR_ROW_LOADING - 1)

// The layout, in the screen's pixels: the chart on the left, the name, the count and the species' flavours on the
// right, the description under both. Small-font text is 2 pixels lower than its box (CGEAR_FONT_DROP)
#define NAME_X 148
#define NAME_Y (42 + CGEAR_FONT_DROP)
#define COUNT_X 148
#define COUNT_Y (54 + CGEAR_FONT_DROP)
#define LIKES_X 148
#define LIKES_Y (74 + CGEAR_FONT_DROP)
#define DISLIKES_Y (LIKES_Y + 12)
#define DESCRIPTION_X 24
#define DESCRIPTION_Y (132 + CGEAR_FONT_DROP)
#define LINE_HEIGHT 10

// The small font's glyphs loaded with the berry page (GFL_FontPreloadGlyphs): ' ' to 'z' (2.5 KB); read a glyph at a
// time from the file, a berry's text took about twice as long
#define PRELOADED_GLYPHS 91

// The pentagon (the bag's, paperwhite2_berry_chart.c, at 1.6 times its radius): its centre and radius in pixels, its
// border about a pixel wide and half a spoke's width (in eighths, paperwhite2/radar_chart.h)
#define CENTRE_X 80
#define CENTRE_Y 82
#define RADIUS 32
#define EDGE_INSET 10
#define SPOKE_HALF_WIDTH 4
// The chart's pixels from its centre's each way, its cells of the canvas, the rows an update draws of the chart without
// a shape (5 of the whole chart's rows took about 0.75 of a frame in py-desmume; more often held the field's top screen
// a frame) and of a shape's rectangle, and the margin around a shape's corners that its anti-aliasing reaches
#define CHART_REACH (RADIUS + 1)
#define CHART_CELL_LEFT ((CENTRE_X - CANVAS_LEFT - CHART_REACH) / 8)
#define CHART_CELL_TOP ((CENTRE_Y - CANVAS_TOP - CHART_REACH) / 8)
#define CHART_CELLS_WIDE ((CENTRE_X - CANVAS_LEFT + CHART_REACH) / 8 - CHART_CELL_LEFT + 1)
#define CHART_CELLS_HIGH ((CENTRE_Y - CANVAS_TOP + CHART_REACH) / 8 - CHART_CELL_TOP + 1)
#define BASE_ROWS_PER_UPDATE 5
#define SHAPE_ROWS_PER_UPDATE 6
#define SHAPE_MARGIN 2

// A strength's share of the radius in thousandths at each strength of 10, the bag's (straight in between, the whole
// radius past the last)
static const u16 sScale[] = { 200, 500, 700, 850, 1000 };
#define SCALE_STEP 10

// The colours of the berry page's row. The text: the loading screen's 1 and 2. The chart: the grid's background (4) to
// blend into, the loading screen's greys for the pentagon's border (9), inside (5) and spokes (6), the theme's
// highlight for the berry's shape and its main tone for the spokes over it; the indices the grid doesn't use (7, 8 and
// 10 to 12) are halfway blends of two of those, for the edges' anti-aliasing
enum {
    COLOUR_TEXT = 1,
    COLOUR_SHADOW,
    COLOUR_GRID = 4,
    COLOUR_INSIDE,
    COLOUR_SPOKE,
    COLOUR_GRID_SHAPE,
    COLOUR_SPOKE_SHAPE,
    COLOUR_BORDER,
    COLOUR_GRID_BORDER,
    COLOUR_INSIDE_SHAPE,
    COLOUR_BORDER_SHAPE,
    COLOUR_SHAPE,
    COLOUR_SHAPE_SPOKE,
};

#define TEXT_COLOR PRINT_COLOR(COLOUR_TEXT, COLOUR_SHADOW, 0)

static const u8 sPartColors[RADAR_PART_COUNT] = {
    COLOUR_GRID, COLOUR_BORDER, COLOUR_INSIDE, COLOUR_SHAPE, COLOUR_SPOKE, COLOUR_SHAPE_SPOKE,
};

static const u8 sBlendColors[] = {
    COLOUR_GRID,        COLOUR_INSIDE,       COLOUR_SPOKE,        COLOUR_GRID_SHAPE, COLOUR_SPOKE_SHAPE, COLOUR_BORDER,
    COLOUR_GRID_BORDER, COLOUR_INSIDE_SHAPE, COLOUR_BORDER_SHAPE, COLOUR_SHAPE,      COLOUR_SHAPE_SPOKE,
};

// Each blend's index and the two it is halfway between
typedef struct {
    u8 index;
    u8 from;
    u8 to;
} ColourBlend;

static const ColourBlend sColourBlends[] = {
    { COLOUR_GRID_SHAPE, COLOUR_GRID, COLOUR_SHAPE },     { COLOUR_SPOKE_SHAPE, COLOUR_SPOKE, COLOUR_SHAPE },
    { COLOUR_GRID_BORDER, COLOUR_GRID, COLOUR_BORDER },   { COLOUR_INSIDE_SHAPE, COLOUR_INSIDE, COLOUR_SHAPE },
    { COLOUR_BORDER_SHAPE, COLOUR_BORDER, COLOUR_SHAPE },
};
#define HALFWAY 8

// Each flavour's label: its text, where it sits beside its corner (y with the small font's drop), and how it lines up
// with that point (the bag's)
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

// clang-format off
static const ChartLabel sLabels[INTERACT_FLAVOR_COUNT] = {
    { Dexnav_Text_CGearBerrySpicy, 0, -10, ALIGN_CENTRE },
    { Dexnav_Text_CGearBerryDry, 4, -5, ALIGN_LEFT },
    { Dexnav_Text_CGearBerrySweet, -2, 3, ALIGN_LEFT },
    { Dexnav_Text_CGearBerryBitter, 2, 3, ALIGN_RIGHT },
    { Dexnav_Text_CGearBerrySour, -4, -5, ALIGN_RIGHT },
};
// clang-format on

static const u16 sFlavourNames[INTERACT_FLAVOR_COUNT] = {
    Dexnav_Text_CGearFlavorSpicy,  Dexnav_Text_CGearFlavorDry,  Dexnav_Text_CGearFlavorSweet,
    Dexnav_Text_CGearFlavorBitter, Dexnav_Text_CGearFlavorSour,
};

// The steps of a berry's drawing, one an update
enum {
    DRAW_TEXT_INIT,
    DRAW_FONT_INIT,
    DRAW_BASE,
    DRAW_NAME,
    DRAW_LIKES,
    DRAW_DESCRIPTION,
    DRAW_LABELS,
    DRAW_SHAPE,
    DRAW_PACK,
    DRAW_DONE,
};

// What the VBlank sends next: the berry page's first look, its canvas's characters and cells, or the page's things back
enum {
    PENDING_SHOW = 1 << 0,
    PENDING_CONTENT = 1 << 1,
    PENDING_RESTORE = 1 << 2,
};

// The two screens it shows, in their buffers' order
enum {
    SCREEN_BEZEL,
    SCREEN_ART,
    SCREEN_COUNT,
};

static const u8 sScreenBGs[SCREEN_COUNT] = { CGEAR_BG_BEZEL, CGEAR_BG_ART };

// The page's characters kept: the change's status icons' and loading screen's, then the canvas's from the pool
#define SAVED_ICONS 0
#define SAVED_LOADING (SAVED_ICONS + CGEAR_BARS_ICON_CHARS * CGEAR_TILE_SIZE)
#define SAVED_POOL (SAVED_LOADING + CGEAR_LOADING_TILES_MAX * CGEAR_TILE_SIZE)
#define SAVED_SIZE (SAVED_POOL + CANVAS_CELLS * CGEAR_TILE_SIZE)

struct CGearBerryPage {
    CGearBerryHost host;
    HeapID heapId;
    TCB *tcb;
    CGearArtPiece *loading;
    // The pages' bank, loaded whole, and the items' names and descriptions, read a message at a time
    MsgData *msgData;
    MsgData *itemNames;
    MsgData *itemDescriptions;
    WordSet *wordSet;
    StrBuf *format;
    StrBuf *text;
    StrBuf *word;
    // The pages' small font, on the field's font's maps with its letters loaded
    Font *font;
    CGearCanvas canvas;
    CGearCanvas icons;
    // The characters lent, each range's first and end: the host's, then BG3's and BG1's screens
    u16 ranges[RANGE_COUNT][2];
    // The loading screen's grid cell as the screen shows it, and its pixels
    u16 gridEntry;
    u8 gridTile[CGEAR_TILE_SIZE];
    // The pool's size, the canvas's characters sent, and how many of the pool's the page had are kept
    u16 poolSize;
    u16 contentChars;
    u16 savedChars;
    // The berry being drawn and its next step (DRAW_*) and description line, the chart's lengths, the rectangle its
    // shape covers (left, top, right, bottom from the centre) and its next row, and the chart without a shape's next
    // row (past CHART_REACH once drawn) and its cells
    u16 item;
    u16 species;
    u8 step;
    u8 serial;
    u8 line;
    s16 chartRow;
    s16 baseRow;
    s16 shapeBox[4];
    s32 lengths[INTERACT_FLAVOR_COUNT];
    u8 *chartBase;
    // Whether the berry page has been asked to show, what the VBlank sends next (PENDING_*), and whether the page's
    // things are back
    u8 shown;
    u8 pending;
    u8 restored;
    // The page's BGs shown and blend
    u8 savedPlanes;
    u16 savedBlend;
    // The colours: the berry page's row, the loading screen's, the status icons', and the art's lit (artPalettes of
    // them, 0 where the page's are lit), and the page's
    u8 artPalettes;
    u16 colours[PALETTE_COLOURS];
    u16 loadingColours[PALETTE_COLOURS];
    u16 iconColours[CGEAR_STATUS_ICON_ROWS * PALETTE_COLOURS];
    u16 artColours[CGEAR_ART_PALETTES_MAX * PALETTE_COLOURS];
    u16 savedPalette[PALETTE_COLOURS * PALETTE_COLOURS];
    // The screens shown, and the page's
    u16 screens[SCREEN_COUNT][SCREEN_CELLS];
    u16 savedScreens[SCREEN_COUNT][SCREEN_CELLS];
    u8 *saved;
};

// ------------------------------------------------------------------------------------------------ The pool

// The pool's nth character
static u32 CGearBerryPage_GetPoolChar(CGearBerryPage *page, u32 n) {
    u32 i;

    for (i = 0; i < RANGE_COUNT; i++) {
        u32 size = page->ranges[i][1] - page->ranges[i][0];

        if (n < size) {
            return page->ranges[i][0] + n;
        }
        n -= size;
    }
    return 0;
}

static u32 CGearBerryPage_GetPoolSize(CGearBerryPage *page) {
    u32 size = 0;
    u32 i;

    for (i = 0; i < RANGE_COUNT; i++) {
        size += page->ranges[i][1] - page->ranges[i][0];
    }
    return size;
}

// Sends count tiles to the pool's characters from its first, or (read) reads them from VRAM into tiles, range by range
static void CGearBerryPage_CopyPool(CGearBerryPage *page, u8 *tiles, u32 first, u32 count, BOOL read) {
    u32 i;

    for (i = 0; i < RANGE_COUNT && count != 0; i++) {
        u32 size = page->ranges[i][1] - page->ranges[i][0];
        u32 length;

        if (first >= size) {
            first -= size;
            continue;
        }
        length = size - first < count ? size - first : count;
        if (read) {
            MI_CpuCopy16((const u8 *)HW_DB_BG_VRAM + (page->ranges[i][0] + first) * CGEAR_TILE_SIZE, tiles,
                         length * CGEAR_TILE_SIZE);
        } else {
            GXS_LoadBG0Char(tiles, (page->ranges[i][0] + first) * CGEAR_TILE_SIZE, length * CGEAR_TILE_SIZE);
        }
        tiles += length * CGEAR_TILE_SIZE;
        count -= length;
        first = 0;
    }
}

// ------------------------------------------------------------------------------------------------ The VBlank

static void CGearBerryPage_LoadScreens(u16 (*screens)[SCREEN_CELLS]) {
    u32 i;

    for (i = 0; i < SCREEN_COUNT; i++) {
        MI_CpuCopy16(screens[i], GFL_BGSysIsScrHeapExists(sScreenBGs[i]), SCREEN_SIZE);
        // Sent after the VBlank's tasks, in this VBlank
        GFL_BGSysQueueScrLoad(sScreenBGs[i]);
    }
}

static void CGearBerryPage_VBlank(TCB *tcb, void *data) {
    CGearBerryPage *page = data;

    if (page->pending & PENDING_SHOW) {
        CGearArt_LoadTiles(page->loading, CGEAR_BG_BEZEL, CGEAR_LOADING_FIRST_CHAR);
        CGearCanvas_SendTiles(&page->icons);
        GXS_LoadBGPltt(page->loadingColours, CGEAR_ROW_LOADING * CGEAR_PALETTE_SIZE, CGEAR_PALETTE_SIZE);
        GXS_LoadBGPltt(page->colours, ROW_BERRY * CGEAR_PALETTE_SIZE, CGEAR_PALETTE_SIZE);
        GXS_LoadBGPltt(page->iconColours, CGEAR_ROW_STATUS_ICONS * CGEAR_PALETTE_SIZE, sizeof(page->iconColours));
        if (page->artPalettes != 0) {
            GXS_LoadBGPltt(page->artColours, CGEAR_ROW_ART * CGEAR_PALETTE_SIZE,
                           page->artPalettes * CGEAR_PALETTE_SIZE);
        }
        // Only the bezel's and the art's BGs, lit: the page's darkening (a blend) is off while it shows
        GFL_BGSysSetEnabledBGsB(GX_PLANEMASK_BG0 | GX_PLANEMASK_BG2);
        reg_G2S_DB_BLDCNT = 0;
    }
    if (page->pending & (PENDING_SHOW | PENDING_CONTENT)) {
        CGearBerryPage_CopyPool(page, GFL_BitmapGetPixelData(page->canvas.bitmap), 0, page->contentChars, FALSE);
        CGearBerryPage_LoadScreens(page->screens);
    }
    if (page->pending & PENDING_RESTORE) {
        CGearBerryPage_CopyPool(page, &page->saved[SAVED_POOL], 0, page->savedChars, FALSE);
        GXS_LoadBG0Char(&page->saved[SAVED_ICONS], CGEAR_SWAP_ICONS_FIRST_CHAR * CGEAR_TILE_SIZE,
                        CGEAR_BARS_ICON_CHARS * CGEAR_TILE_SIZE);
        GXS_LoadBG0Char(&page->saved[SAVED_LOADING], CGEAR_LOADING_FIRST_CHAR * CGEAR_TILE_SIZE,
                        CGEAR_LOADING_TILES_MAX * CGEAR_TILE_SIZE);
        GXS_LoadBGPltt(page->savedPalette, 0, sizeof(page->savedPalette));
        CGearBerryPage_LoadScreens(page->savedScreens);
        GFL_BGSysSetEnabledBGsB(page->savedPlanes);
        reg_G2S_DB_BLDCNT = page->savedBlend;
        page->restored = TRUE;
    }
    page->pending = 0;
}

// ------------------------------------------------------------------------------------------------ Drawing

// A strength's distance from the centre, in eighths of a pixel
static s32 CGearBerryPage_ScaledLength(u32 strength) {
    u32 step = strength / SCALE_STEP;
    s32 share;

    if (step >= NELEMS(sScale) - 1) {
        share = sScale[NELEMS(sScale) - 1];
    } else {
        share = sScale[step] + (sScale[step + 1] - sScale[step]) * (s32)(strength % SCALE_STEP) / SCALE_STEP;
    }
    return RADIUS * RADAR_CHART_SUB * share / 1000;
}

static void CGearBerryPage_GetStyle(CGearBerryPage *page, RadarChartStyle *style) {
    style->axes = INTERACT_FLAVOR_COUNT;
    style->centreX = CENTRE_X - CANVAS_LEFT;
    style->centreY = CENTRE_Y - CANVAS_TOP;
    style->radius = RADIUS;
    style->edgeInset = EDGE_INSET;
    style->spokeHalfWidth = SPOKE_HALF_WIDTH;
    style->partColors = sPartColors;
    style->blendColors = sBlendColors;
    style->blendColorCount = NELEMS(sBlendColors);
    style->palette = page->colours;
}

// Text at a place of the screen, in the canvas: its left end at x, its middle for ALIGN_CENTRE, its right end for
// ALIGN_RIGHT
static void CGearBerryPage_Print(CGearBerryPage *page, Font *font, const StrBuf *text, int x, int y, u32 align) {
    if (align == ALIGN_CENTRE) {
        x -= GFL_FontGetBlockWidth(text, font, 0) / 2;
    }
    CGearCanvas_Print(&page->canvas, font, text, x - CANVAS_LEFT, y - CANVAS_TOP, TEXT_COLOR, align == ALIGN_RIGHT);
}

// A message of the bank with the word set into page->text
static const StrBuf *CGearBerryPage_Format(CGearBerryPage *page, u32 message) {
    GFL_MsgDataLoadStrbuf(page->msgData, message, page->format);
    GFL_WordSetFormatStrbuf(page->wordSet, page->text, page->format);
    return page->text;
}

// Word 0, the species' flavours: their names (one or two), "???" before the player has seen the species react, or a
// dash for none
static void CGearBerryPage_SetFlavours(CGearBerryPage *page, u32 flavours, BOOL learned) {
    BOOL first = TRUE;
    u32 i;

    if (!learned) {
        GFL_MsgDataLoadStrbuf(page->msgData, Dexnav_Text_CGearBerryUnknown, page->word);
    } else if (flavours == 0) {
        GFL_MsgDataLoadStrbuf(page->msgData, Dexnav_Text_CGearBerryNone, page->word);
    } else {
        for (i = 0; i < INTERACT_FLAVOR_COUNT; i++) {
            if (!(flavours & (1 << i))) {
                continue;
            }
            if (first) {
                GFL_MsgDataLoadStrbuf(page->msgData, sFlavourNames[i], page->word);
                first = FALSE;
            } else {
                GFL_WordSetSetStrbuf(page->wordSet, 0, page->word, 0, TRUE, 0);
                GFL_MsgDataLoadStrbuf(page->msgData, sFlavourNames[i], page->word);
                GFL_WordSetSetStrbuf(page->wordSet, 1, page->word, 0, TRUE, 0);
                GFL_StrBufCopy(page->word, CGearBerryPage_Format(page, Dexnav_Text_CGearFlavorPair));
            }
        }
    }
    GFL_WordSetSetStrbuf(page->wordSet, 0, page->word, 0, TRUE, 0);
}

// The chart's cells of the canvas, from the bitmap's start: each row of them is CHART_CELLS_WIDE tiles in a row
static u8 *CGearBerryPage_GetChartCells(CGearBerryPage *page, u32 row) {
    return &GFL_BitmapGetPixelData(
        page->canvas.bitmap)[((CHART_CELL_TOP + row) * CANVAS_WIDTH + CHART_CELL_LEFT) * CGEAR_TILE_SIZE];
}

// The grid in every cell, and the chart without a berry's shape over it once that is drawn
static void CGearBerryPage_Clear(CGearBerryPage *page) {
    u8 *pixels = GFL_BitmapGetPixelData(page->canvas.bitmap);
    u32 i;

    for (i = 0; i < CANVAS_CELLS; i++) {
        MI_CpuCopy32(page->gridTile, &pixels[i * CGEAR_TILE_SIZE], CGEAR_TILE_SIZE);
    }
    if (page->baseRow > CHART_REACH) {
        for (i = 0; i < CHART_CELLS_HIGH; i++) {
            MI_CpuCopy32(&page->chartBase[i * CHART_CELLS_WIDE * CGEAR_TILE_SIZE],
                         CGearBerryPage_GetChartCells(page, i), CHART_CELLS_WIDE * CGEAR_TILE_SIZE);
        }
    }
}

// The chart's lengths for strengths, all 0 for the chart without a berry (its shape is then the core every berry's
// covers)
static void CGearBerryPage_SetLengths(s32 *lengths, const u8 *strengths) {
    u32 i;

    for (i = 0; i < INTERACT_FLAVOR_COUNT; i++) {
        lengths[i] = CGearBerryPage_ScaledLength(strengths != NULL ? strengths[i] : 0);
    }
}

// The chart without a berry's shape, a few rows an update before the first berry, kept in chartBase once whole
static void CGearBerryPage_DrawBase(CGearBerryPage *page) {
    RadarChartStyle style;
    s32 lengths[INTERACT_FLAVOR_COUNT];
    s32 last = page->baseRow + BASE_ROWS_PER_UPDATE - 1;
    u32 i;

    CGearBerryPage_GetStyle(page, &style);
    CGearBerryPage_SetLengths(lengths, NULL);
    RadarChart_DrawArea(page->canvas.bitmap, &style, lengths, -CHART_REACH, page->baseRow, CHART_REACH,
                        last < CHART_REACH ? last : CHART_REACH);
    page->baseRow += BASE_ROWS_PER_UPDATE;
    if (page->baseRow > CHART_REACH) {
        for (i = 0; i < CHART_CELLS_HIGH; i++) {
            MI_CpuCopy32(CGearBerryPage_GetChartCells(page, i),
                         &page->chartBase[i * CHART_CELLS_WIDE * CGEAR_TILE_SIZE], CHART_CELLS_WIDE * CGEAR_TILE_SIZE);
        }
    }
}

// How many of the berry the Berries pocket holds (found in the pocket as the berry list finds it: the bag's own count
// by item reads the item's data to find its pocket)
static u32 CGearBerryPage_GetCount(CGearBerryPage *page) {
    BagSave *bag = GameData_GetBag(GSYS_GetGameData(page->host.gsys));
    BagItem *slot;
    u32 i;

    for (i = 0; (slot = BagSave_GetItemIndexHandle(bag, BAG_POCKET_BERRIES, i)) != NULL && slot->item != 0; i++) {
        if (slot->item == page->item) {
            return slot->count;
        }
    }
    return 0;
}

// The berry's name and count
static void CGearBerryPage_DrawName(CGearBerryPage *page) {
    GFL_MsgDataLoadStrbuf(page->itemNames, page->item, page->text);
    CGearBerryPage_Print(page, page->font, page->text, NAME_X, NAME_Y, ALIGN_LEFT);
    WordSetNumber(page->wordSet, 0, CGearBerryPage_GetCount(page), 3, NUM_PAD_NONE, TRUE);
    CGearBerryPage_Print(page, page->font, CGearBerryPage_Format(page, Dexnav_Text_CGearPocketCount), COUNT_X, COUNT_Y,
                         ALIGN_LEFT);
}

// What the player has learned of the species' flavours (none for no species)
static void CGearBerryPage_DrawLikes(CGearBerryPage *page) {
    GameData *gameData = GSYS_GetGameData(page->host.gsys);
    u32 liked, disliked;
    BOOL learned;

    if (page->species == 0) {
        return;
    }
    learned = PaperWhite2_Interact_AreFlavoursLearned(gameData, page->species);
    PaperWhite2_Interact_GetSpeciesFlavours(page->species, &liked, &disliked);
    CGearBerryPage_SetFlavours(page, liked, learned);
    CGearBerryPage_Print(page, page->font, CGearBerryPage_Format(page, Dexnav_Text_CGearBerryLikes), LIKES_X, LIKES_Y,
                         ALIGN_LEFT);
    CGearBerryPage_SetFlavours(page, disliked, learned);
    CGearBerryPage_Print(page, page->font, CGearBerryPage_Format(page, Dexnav_Text_CGearBerryDislikes), LIKES_X,
                         DISLIKES_Y, ALIGN_LEFT);
}

// A line of the description, the pages' 10 pixels below the last (the renderer's are 16); FALSE past its last
static BOOL CGearBerryPage_DrawDescriptionLine(CGearBerryPage *page, u32 line) {
    GFL_MsgDataLoadStrbuf(page->itemDescriptions, page->item, page->format);
    if (!GFL_FontCopyLine(page->format, page->text, line)) {
        return FALSE;
    }
    CGearBerryPage_Print(page, page->font, page->text, DESCRIPTION_X, DESCRIPTION_Y + line * LINE_HEIGHT, ALIGN_LEFT);
    return TRUE;
}

// The chart's labels, each flavour's name and strength beside its corner, its lengths, and the rectangle its shape
// covers (its corners' with a margin for the anti-aliasing); FALSE for an item with no strengths
static BOOL CGearBerryPage_DrawLabels(CGearBerryPage *page) {
    const u8 *strengths = PaperWhite2_Berry_GetStrengths(page->item);
    RadarChartStyle style;
    s32 corner[2];
    u32 i;

    if (strengths == NULL) {
        return FALSE;
    }
    CGearBerryPage_GetStyle(page, &style);
    CGearBerryPage_SetLengths(page->lengths, strengths);
    page->shapeBox[0] = page->shapeBox[1] = CHART_REACH;
    page->shapeBox[2] = page->shapeBox[3] = -CHART_REACH;
    for (i = 0; i < INTERACT_FLAVOR_COUNT; i++) {
        RadarChart_GetCorner(&style, i, page->lengths[i], corner);
        corner[0] = corner[0] / RADAR_CHART_SUB - style.centreX;
        corner[1] = corner[1] / RADAR_CHART_SUB - style.centreY;
        page->shapeBox[0] = corner[0] - SHAPE_MARGIN < page->shapeBox[0] ? corner[0] - SHAPE_MARGIN : page->shapeBox[0];
        page->shapeBox[1] = corner[1] - SHAPE_MARGIN < page->shapeBox[1] ? corner[1] - SHAPE_MARGIN : page->shapeBox[1];
        page->shapeBox[2] = corner[0] + SHAPE_MARGIN > page->shapeBox[2] ? corner[0] + SHAPE_MARGIN : page->shapeBox[2];
        page->shapeBox[3] = corner[1] + SHAPE_MARGIN > page->shapeBox[3] ? corner[1] + SHAPE_MARGIN : page->shapeBox[3];

        RadarChart_GetCorner(&style, i, RADIUS * RADAR_CHART_SUB, corner);
        WordSetNumber(page->wordSet, 0, strengths[i], 2, NUM_PAD_NONE, TRUE);
        CGearBerryPage_Print(page, page->font, CGearBerryPage_Format(page, sLabels[i].text),
                             corner[0] / RADAR_CHART_SUB + CANVAS_LEFT + sLabels[i].x,
                             corner[1] / RADAR_CHART_SUB + CANVAS_TOP + sLabels[i].y, sLabels[i].align);
    }
    page->chartRow = page->shapeBox[1];
    return TRUE;
}

// The berry's shape, a few rows of its rectangle an update, over the chart without one; TRUE once whole
static BOOL CGearBerryPage_DrawShape(CGearBerryPage *page) {
    RadarChartStyle style;
    s32 last = page->chartRow + SHAPE_ROWS_PER_UPDATE - 1;

    CGearBerryPage_GetStyle(page, &style);
    RadarChart_DrawArea(page->canvas.bitmap, &style, page->lengths, page->shapeBox[0], page->chartRow,
                        page->shapeBox[2], last < page->shapeBox[3] ? last : page->shapeBox[3]);
    page->chartRow += SHAPE_ROWS_PER_UPDATE;
    return page->chartRow > page->shapeBox[3];
}

// Sends nothing: packs the tiles of the canvas's cells that show more than the grid into its bitmap's start for the
// VBlank, and writes every cell into the screens (the bezel's BG, or the art's in a cell of the bezel)
static void CGearBerryPage_Pack(CGearBerryPage *page) {
    u8 *pixels = GFL_BitmapGetPixelData(page->canvas.bitmap);
    u32 i, j, count;

    count = 0;
    for (j = 0; j < CANVAS_HEIGHT; j++) {
        for (i = 0; i < CANVAS_WIDTH; i++) {
            u32 cell = (CANVAS_Y + j) * SCREEN_WIDTH + CANVAS_X + i;
            u8 *tile = &pixels[(j * CANVAS_WIDTH + i) * CGEAR_TILE_SIZE];
            u32 screen = SCREEN_BEZEL;
            u16 entry = page->gridEntry;

            // The bezel's characters are the first: in its cells the berry page is under it
            if ((page->screens[SCREEN_BEZEL][cell] & SCREEN_TILE) != 0 &&
                (page->screens[SCREEN_BEZEL][cell] & SCREEN_TILE) < CGEAR_BEZEL_TILES) {
                screen = SCREEN_ART;
            }
            // A cell with more than the grid, while the pool lasts
            if (count < page->poolSize && MI_CpuComp8(tile, page->gridTile, CGEAR_TILE_SIZE) != 0) {
                entry = CGearBerryPage_GetPoolChar(page, count) | ROW_BERRY << SCREEN_PALETTE_SHIFT;
                if (tile != &pixels[count * CGEAR_TILE_SIZE]) {
                    MI_CpuCopy32(tile, &pixels[count * CGEAR_TILE_SIZE], CGEAR_TILE_SIZE);
                }
                count++;
            }
            page->screens[screen][cell] = entry;
        }
    }
    // The page's characters under the new ones are kept before they are first written
    if (count > page->savedChars) {
        CGearBerryPage_CopyPool(page, &page->saved[SAVED_POOL + page->savedChars * CGEAR_TILE_SIZE], page->savedChars,
                                count - page->savedChars, TRUE);
        page->savedChars = count;
    }
    page->contentChars = count;
    DC_FlushRange(pixels, count * CGEAR_TILE_SIZE);
}

// The text's banks, word set and buffers
static void CGearBerryPage_InitText(CGearBerryPage *page) {
    HeapID heapId = page->heapId;

    page->msgData = GFL_MsgSysLoadData(TRUE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_DEXNAV, heapId);
    page->itemNames = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_ITEM_NAMES, heapId);
    page->itemDescriptions = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_ITEM_DESCRIPTIONS, heapId);
    page->wordSet = GFL_WordSetSystemCreateDefault(heapId);
    page->format = GFL_StrBufCreate(128, heapId);
    page->text = GFL_StrBufCreate(128, heapId);
    page->word = GFL_StrBufCreate(32, heapId);
}

// The pages' small font on the field font's maps (as the bars' is), with ' ' to 'z' loaded
static void CGearBerryPage_InitFont(CGearBerryPage *page) {
    page->font =
        GFL_FontCreateWithMaps(ARCID_FONT, CGEAR_FONT_FILE,
                               MsgBGPrinter_GetFont(Field_GetMsgBGSys(GSYS_GetField(page->host.gsys))), page->heapId);
    GFL_FontPreloadGlyphs(page->font, PRELOADED_GLYPHS, page->heapId);
}

// A berry to draw, from the next update (after the text's things and the chart without a shape, the first time)
static void CGearBerryPage_StartDraw(CGearBerryPage *page, const CGearBerryRequest *request) {
    page->serial = request->serial;
    page->item = request->item;
    page->species = request->species;
    if (page->msgData == NULL) {
        page->step = DRAW_TEXT_INIT;
    } else if (page->font == NULL) {
        page->step = DRAW_FONT_INIT;
    } else if (page->baseRow <= CHART_REACH) {
        page->step = DRAW_BASE;
    } else {
        page->step = DRAW_NAME;
    }
}

// The next step of the berry's drawing, one an update, each well under a frame, so that the field's top screen keeps
// its pace: drawn whole, the chart took about 7 frames and the text 2, which held the field as long at every Up and
// Down. TRUE once the canvas is drawn and packed for the VBlank
static BOOL CGearBerryPage_DrawStep(CGearBerryPage *page) {
    switch (page->step) {
    case DRAW_TEXT_INIT:
        CGearBerryPage_InitText(page);
        page->step = DRAW_FONT_INIT;
        break;
    case DRAW_FONT_INIT:
        CGearBerryPage_InitFont(page);
        page->step = DRAW_BASE;
        break;
    case DRAW_BASE:
        CGearBerryPage_DrawBase(page);
        if (page->baseRow > CHART_REACH) {
            page->step = DRAW_NAME;
        }
        break;
    case DRAW_NAME:
        CGearBerryPage_Clear(page);
        CGearBerryPage_DrawName(page);
        page->step = DRAW_LIKES;
        break;
    case DRAW_LIKES:
        CGearBerryPage_DrawLikes(page);
        page->step = DRAW_DESCRIPTION;
        page->line = 0;
        break;
    case DRAW_DESCRIPTION:
        if (!CGearBerryPage_DrawDescriptionLine(page, page->line)) {
            page->step = DRAW_LABELS;
        }
        page->line++;
        break;
    case DRAW_LABELS:
        page->step = CGearBerryPage_DrawLabels(page) ? DRAW_SHAPE : DRAW_PACK;
        break;
    case DRAW_SHAPE:
        if (CGearBerryPage_DrawShape(page)) {
            page->step = DRAW_PACK;
        }
        break;
    case DRAW_PACK:
        CGearBerryPage_Pack(page);
        page->step = DRAW_DONE;
        break;
    }
    return page->step == DRAW_DONE;
}

// ------------------------------------------------------------------------------------------------ Showing it

// The berry page's row: the loading screen's colours with the halfway blends
static void CGearBerryPage_InitColours(CGearBerryPage *page) {
    u16 *colours = page->colours;
    u32 i;

    MI_CpuCopy16(page->loadingColours, colours, CGEAR_PALETTE_SIZE);
    for (i = 0; i < NELEMS(sColourBlends); i++) {
        BlendColors(&colours[sColourBlends[i].from], &colours[sColourBlends[i].index], 1, HALFWAY,
                    colours[sColourBlends[i].to]);
    }
}

// The screens it shows, built in the BGs' buffers and copied, the page's put back until the VBlank: the bezel, the
// loading screen in every cell it leaves clear and in its cells under it on the art's BG, the page's art with its
// clock, the status icons, and the grid in every cell of the canvas
static void CGearBerryPage_InitScreens(CGearBerryPage *page) {
    const CGearArtPiece *art = page->host.art;
    const u16 *map = CGearArt_GetMap(page->loading);
    u16 *bezel = GFL_BGSysIsScrHeapExists(CGEAR_BG_BEZEL);
    u16 *artScreen = GFL_BGSysIsScrHeapExists(CGEAR_BG_ART);
    u32 i, best, count;

    CGearArt_BufferBezel(page->host.arc, page->heapId);
    GFL_BGSysFillScrArea(CGEAR_BG_ART, 0, 0, 0, SCREEN_WIDTH, SCREEN_WIDTH, 0);
    CGearArt_Put(art, CGEAR_BG_ART, page->host.artFirstChar, CGEAR_ROW_ART, 0, 0, 0, 0, art->width, art->height);
    CGearBars_PutClock(page->host.bars);
    for (i = 0; i < page->loading->width * page->loading->height; i++) {
        u16 entry;

        if ((map[i] & SCREEN_TILE) == 0) {
            continue;
        }
        entry = ((map[i] & SCREEN_TILE) - 1 + CGEAR_LOADING_FIRST_CHAR) | (map[i] & SCREEN_FLIPS) |
                (CGEAR_ROW_LOADING + (map[i] >> SCREEN_PALETTE_SHIFT)) << SCREEN_PALETTE_SHIFT;
        if ((bezel[i] & SCREEN_TILE) == 0) {
            bezel[i] = entry;
        } else {
            artScreen[i] = entry;
        }
    }
    CGearBars_InitIconCanvas(page->host.bars, &page->icons, page->heapId);

    // The grid: the cell that fills most of the canvas in the loading screen (a majority vote), as the screen shows it
    // (its flips undone)
    best = 0;
    count = 0;
    for (i = 0; i < CANVAS_CELLS; i++) {
        u16 cell = map[(CANVAS_Y + i / CANVAS_WIDTH) * SCREEN_WIDTH + CANVAS_X + i % CANVAS_WIDTH];

        if (count == 0) {
            best = i;
            count = 1;
        } else if (cell == map[(CANVAS_Y + best / CANVAS_WIDTH) * SCREEN_WIDTH + CANVAS_X + best % CANVAS_WIDTH]) {
            count++;
        } else {
            count--;
        }
    }
    CGearCanvas_SetArt(&page->canvas, page->loading, CANVAS_X, CANVAS_Y, CGEAR_ROW_LOADING);
    CGearCanvas_Clear(&page->canvas);
    MI_CpuCopy32(&GFL_BitmapGetPixelData(page->canvas.bitmap)[best * CGEAR_TILE_SIZE], page->gridTile, CGEAR_TILE_SIZE);
    page->gridEntry = bezel[(CANVAS_Y + best / CANVAS_WIDTH) * SCREEN_WIDTH + CANVAS_X + best % CANVAS_WIDTH];

    MI_CpuCopy16(bezel, page->screens[SCREEN_BEZEL], SCREEN_SIZE);
    MI_CpuCopy16(artScreen, page->screens[SCREEN_ART], SCREEN_SIZE);
    MI_CpuCopy16(page->savedScreens[SCREEN_BEZEL], bezel, SCREEN_SIZE);
    MI_CpuCopy16(page->savedScreens[SCREEN_ART], artScreen, SCREEN_SIZE);
}

static CGearBerryPage *CGearBerryPage_Create(const CGearBerryHost *host, const CGearBerryRequest *request) {
    Field *field = GSYS_GetField(host->gsys);
    HeapID heapId = Field_GetHeapID(field);
    CGearBerryPage *page =
        GFL_HeapAllocate(heapId, sizeof(CGearBerryPage), TRUE, "paperwhite2_cgear_berry_page.c", __LINE__);
    u16 theme[CGEAR_THEME_COUNT];
    u32 i;

    page->host = *host;
    page->heapId = heapId;
    for (i = 0; i < CGEAR_BERRY_HOST_RANGES; i++) {
        page->ranges[i][0] = host->chars[i][0];
        page->ranges[i][1] = host->chars[i][1];
    }
    page->ranges[CGEAR_BERRY_HOST_RANGES][0] = BACK_SCREEN_CHAR;
    page->ranges[CGEAR_BERRY_HOST_RANGES][1] = BACK_SCREEN_CHAR + SCREEN_CHARS;
    page->ranges[CGEAR_BERRY_HOST_RANGES + 1][0] = LAYER_SCREEN_CHAR;
    page->ranges[CGEAR_BERRY_HOST_RANGES + 1][1] = LAYER_SCREEN_CHAR + SCREEN_CHARS;
    page->poolSize = CGearBerryPage_GetPoolSize(page);
    page->saved = GFL_HeapAllocate(heapId, SAVED_SIZE, FALSE, "paperwhite2_cgear_berry_page.c", __LINE__);

    // The page's: its colours, BGs shown, blend, screens and the change's characters
    MI_CpuCopy16((const u16 *)HW_DB_BG_PLTT, page->savedPalette, sizeof(page->savedPalette));
    page->savedPlanes = GXS_GetVisiblePlane();
    page->savedBlend = reg_G2S_DB_BLDCNT;
    for (i = 0; i < SCREEN_COUNT; i++) {
        MI_CpuCopy16(GFL_BGSysIsScrHeapExists(sScreenBGs[i]), page->savedScreens[i], SCREEN_SIZE);
    }
    MI_CpuCopy16((const u8 *)HW_DB_BG_VRAM + CGEAR_SWAP_ICONS_FIRST_CHAR * CGEAR_TILE_SIZE, &page->saved[SAVED_ICONS],
                 CGEAR_BARS_ICON_CHARS * CGEAR_TILE_SIZE);
    MI_CpuCopy16((const u8 *)HW_DB_BG_VRAM + CGEAR_LOADING_FIRST_CHAR * CGEAR_TILE_SIZE, &page->saved[SAVED_LOADING],
                 CGEAR_LOADING_TILES_MAX * CGEAR_TILE_SIZE);

    // The colours: the theme's as the bezel shows them, the loading screen's, the status icons', and the art's lit
    CGearTheme_Read((const u16 *)HW_DB_BG_PLTT + CGEAR_ROW_BEZEL * PALETTE_COLOURS, theme);
    page->loading = CGearArt_Read(host->arc, CGEAR_ART_LOADING, heapId);
    CGearArt_GetColours(page->loading, page->loadingColours, theme);
    CGearBerryPage_InitColours(page);
    MI_CpuCopy16(CGearBars_GetIconColours(host->bars), page->iconColours, sizeof(page->iconColours));
    if (host->artColours != NULL) {
        page->artPalettes = host->art->paletteCount;
        MI_CpuCopy16(host->artColours, page->artColours, page->artPalettes * CGEAR_PALETTE_SIZE);
    }

    page->chartBase = GFL_HeapAllocate(heapId, CHART_CELLS_WIDE * CHART_CELLS_HIGH * CGEAR_TILE_SIZE, FALSE,
                                       "paperwhite2_cgear_berry_page.c", __LINE__);
    page->baseRow = -CHART_REACH;
    CGearCanvas_Init(&page->canvas, CGEAR_BG_BEZEL, CANVAS_X, CANVAS_Y, CANVAS_WIDTH, CANVAS_HEIGHT, 0, ROW_BERRY,
                     heapId);
    CGearBerryPage_InitScreens(page);
    CGearBerryPage_Clear(page);
    CGearBerryPage_StartDraw(page, request);
    DC_FlushRange(GFL_BitmapGetPixelData(page->icons.bitmap), page->icons.width * page->icons.height * CGEAR_TILE_SIZE);
    page->tcb = GFL_VBlankTCBAdd(CGearBerryPage_VBlank, page, 0);
    return page;
}

void CGearBerryPage_Free(CGearBerryPage *page) {
    GFL_TCBRemove(page->tcb);
    CGearCanvas_Free(&page->icons);
    CGearCanvas_Free(&page->canvas);
    // (the text's things and the font come with the drawing's first steps)
    if (page->font != NULL) {
        GFL_FontFreeWithMaps(page->font);
    }
    if (page->msgData != NULL) {
        GFL_StrBufFree(page->word);
        GFL_StrBufFree(page->text);
        GFL_StrBufFree(page->format);
        GFL_WordSetSystemFree(page->wordSet);
        GFL_MsgDataFree(page->itemDescriptions);
        GFL_MsgDataFree(page->itemNames);
        GFL_MsgDataFree(page->msgData);
    }
    GFL_HeapFree(page->chartBase);
    GFL_HeapFree(page->loading);
    GFL_HeapFree(page->saved);
    GFL_HeapFree(page);
}

BOOL CGearBerryPage_Update(CGearBerryPage **berry, const CGearBerryHost *host) {
    const CGearBerryRequest *request = PaperWhite2_CGearBerry_GetRequest();
    CGearBerryPage *page = *berry;

    if (page == NULL) {
        if (!request->shown) {
            return FALSE;
        }
        *berry = CGearBerryPage_Create(host, request);
        return TRUE;
    }
    // What the last update asked for waits for the VBlank
    if (page->pending != 0) {
        return TRUE;
    }
    // Given back: the page goes on, its bars drawn again in the characters the berry page had
    if (page->restored) {
        CGearBars_Redraw(page->host.bars);
        CGearBerryPage_Free(page);
        *berry = NULL;
        return FALSE;
    }
    if (!request->shown) {
        DC_FlushRange(page, sizeof(CGearBerryPage));
        DC_FlushRange(page->saved, SAVED_SIZE);
        page->pending = PENDING_RESTORE;
        return TRUE;
    }
    // A berry is drawn over the next updates and shows once whole, the first with the berry page; another berry
    // asked for meanwhile starts again
    if (request->serial != page->serial) {
        CGearBerryPage_StartDraw(page, request);
    } else if (page->step != DRAW_DONE && CGearBerryPage_DrawStep(page)) {
        // (its colours flushed for the VBlank's DMA before the VBlank is asked)
        DC_FlushRange(page, sizeof(CGearBerryPage));
        page->pending = page->shown ? PENDING_CONTENT : PENDING_SHOW | PENDING_CONTENT;
        page->shown = TRUE;
    }
    // The clock and the date go on in their own characters
    if (page->shown) {
        CGearBars_Update(page->host.bars);
    }
    return TRUE;
}
