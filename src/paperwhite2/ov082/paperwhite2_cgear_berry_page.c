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
// the loading screen's middle, its grid tile in every cell (no centre animation), a canvas: the background (the user's
// berry page art, berry_page.png, and the chart without a berry's shape over the grid), worked out once, then the
// berry's name, count, likes, description, labels and shape over it. Only the canvas's cells with more than the grid
// get characters, each different tile once, from the page's that only BG1 and BG3 show, then BG3's and BG1's screens
// (those BGs are hidden): the background's first, sent once, then the berry's. Everything it writes over the page's
// (the characters, the two screens' buffers, the palettes, the BGs shown and the blend) is kept first and put back in
// one VBlank when the request ends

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
// The user's art's rows (berry_page.png, at most ART_PALETTES_MAX palettes), which nothing else shows while the berry
// page does (the bezel is row 0, the page's art 4-7, the status icons 8-11): each its own colours, with the text's and
// the grid's from the loading screen (ColourArt)
#define ROW_ART (CGEAR_ROW_BEZEL + 1)
#define ART_PALETTES_MAX 2

// The layout, in the screen's pixels: the berry's name (in the field's font), its count and the species' flavours on
// the left, the chart with its labels on the right, the description under both, as the bag's item screen has them.
// Small-font text is 2 pixels lower than its box (CGEAR_FONT_DROP). docs/paperwhite2/design/cgear.md, "The berry page",
// has the boxes, which res/paperwhite2/cgear/templates/berry_page.png shows
#define NAME_X 24
#define NAME_Y 38
#define COUNT_X 24
#define COUNT_Y (56 + CGEAR_FONT_DROP)
#define LIKES_X 24
#define LIKES_Y (84 + CGEAR_FONT_DROP)
#define DISLIKES_Y (LIKES_Y + 12)
#define DESCRIPTION_X 24
#define DESCRIPTION_Y (132 + CGEAR_FONT_DROP)
#define LINE_HEIGHT 10

// The fonts' glyphs loaded with the berry page (GFL_FontPreloadGlyphs): ' ' to 'z' (the small font's 2.5 KB, the field
// font's 5.7 KB); read a glyph at a time from the file, a berry's text took about twice as long. The berry's name is in
// the field's font (font 0, on its maps), the rest in the pages' small one
#define PRELOADED_GLYPHS 91
#define NAME_FONT_FILE 0
// A glyph's cell as the font gives it (GFL_FontGetGlyph): 16 by 16 pixels, 2 by 2 tiles; and the text's characters
// that end it, start a new line and start a command (printsys.c's)
#define GLYPH_SIZE 16
#define GLYPH_WORDS (GLYPH_SIZE * GLYPH_SIZE / 8)
// The small font's glyphs kept as drawn, ' ' to 'z' (11.6 KB): the font's giving a glyph took about 40 OS ticks, most
// of a berry's text's time once it was drawn a row at a time
#define FIRST_CACHED_CHAR ' '
#define CACHED_GLYPHS PRELOADED_GLYPHS
#define CHAR_END 0xffff
#define CHAR_NEWLINE 0xfffe
#define CHAR_COMMAND 0xf000

// The pentagon (the bag's, paperwhite2_berry_chart.c, at 1.6 times its radius): its centre and radius in pixels, its
// border about a pixel wide and half a spoke's width (in eighths, paperwhite2/radar_chart.h)
#define CENTRE_X 176
#define CENTRE_Y 82
#define RADIUS 32
#define EDGE_INSET 10
#define SPOKE_HALF_WIDTH 4
// The chart's pixels from its centre's each way, its cells of the canvas, and the margin around a shape's corners that
// its anti-aliasing reaches
#define CHART_REACH (RADIUS + 1)
#define CHART_CELL_LEFT ((CENTRE_X - CANVAS_LEFT - CHART_REACH) / 8)
#define CHART_CELL_TOP ((CENTRE_Y - CANVAS_TOP - CHART_REACH) / 8)
#define CHART_CELL_RIGHT ((CENTRE_X - CANVAS_LEFT + CHART_REACH) / 8)
#define CHART_CELL_BOTTOM ((CENTRE_Y - CANVAS_TOP + CHART_REACH) / 8)
#define SHAPE_MARGIN 2

// The drawing's pace: an update does steps until this many OS ticks (a 60th of a second is 8,753) have gone, more until
// the first berry shows (the field's top screen is held a few frames then, under the berry list opening), and the rows
// a step does of the chart's cache (found once an opening), of the chart without a shape and of a shape. In py-desmume
// a berry took about 11,000 ticks: with 4,400 an update it shows 6 to 8 frames after Up or Down, the field dropping a
// frame now and then (all in one update, 5 frames, a frame dropped each time), and the page opens 15 frames after
// Feed's A with 13,000 (29 with 4,400)
#define DRAW_TICKS 4400
#define OPENING_DRAW_TICKS 13000
#define CACHE_ROWS_PER_STEP 12
#define BASE_ROWS_PER_STEP 24
#define SHAPE_ROWS_PER_STEP 24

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

// The steps of the drawing: once an opening, the text's things, the fonts, the chart's cache and the background (which
// shows the page); then a berry's
enum {
    DRAW_TEXT_INIT,
    DRAW_FONT_INIT,
    DRAW_NAME_FONT_INIT,
    DRAW_CACHE,
    DRAW_ART,
    DRAW_BASE,
    DRAW_BACKGROUND,
    DRAW_CLEAR,
    DRAW_NAME,
    DRAW_LIKES,
    DRAW_DESCRIPTION,
    DRAW_LABELS,
    DRAW_SHAPE,
    DRAW_PACK,
    DRAW_DONE,
};

// What the VBlank sends next: the berry page's first look, the background's characters, the berry's, the screens, or
// the page's things back
enum {
    PENDING_SHOW = 1 << 0,
    PENDING_BACKGROUND = 1 << 1,
    PENDING_CONTENT = 1 << 2,
    PENDING_SCREENS = 1 << 3,
    PENDING_RESTORE = 1 << 4,
};

// The two screens it shows, in their buffers' order
enum {
    SCREEN_BEZEL,
    SCREEN_ART,
    SCREEN_COUNT,
};

static const u8 sScreenBGs[SCREEN_COUNT] = { CGEAR_BG_BEZEL, CGEAR_BG_ART };

// A canvas cell whose background is the grid's tile, not one of the background's characters
#define GRID_CELL 0xffff
// The packing's buckets of different tiles (by a sum of their words), and the end of a bucket's tiles
#define TILE_BUCKETS 64
#define NO_TILE 0xffff

// The page's characters kept: the change's status icons' and loading screen's, then the pool's it uses (at most a
// character a canvas cell)
#define SAVED_ICONS 0
#define SAVED_LOADING (SAVED_ICONS + CGEAR_BARS_ICON_CHARS * CGEAR_TILE_SIZE)
#define SAVED_POOL (SAVED_LOADING + CGEAR_LOADING_TILES_MAX * CGEAR_TILE_SIZE)
#define SAVED_SIZE (SAVED_POOL + CANVAS_CELLS * CGEAR_TILE_SIZE)

struct CGearBerryPage {
    CGearBerryHost host;
    HeapID heapId;
    TCB *tcb;
    CGearArtPiece *loading;
    CGearArtPiece *art;
    // The pages' bank, loaded whole, and the items' names and descriptions, read a message at a time
    MsgData *msgData;
    MsgData *itemNames;
    MsgData *itemDescriptions;
    WordSet *wordSet;
    StrBuf *format;
    StrBuf *text;
    StrBuf *word;
    StrBuf *description;
    // The pages' small font and the berry's name's, the field's, on the field's font's maps with their letters loaded
    Font *font;
    Font *nameFont;
    RadarChartCache *chart;
    CGearCanvas canvas;
    CGearCanvas icons;
    // The characters lent, each range's first and end: the host's, then BG3's and BG1's screens
    u16 ranges[RANGE_COUNT][2];
    // The loading screen's grid tile, as the screen shows it, and its cell. In words: MI_CpuCopy32 copies whole words,
    // and as a u8 array after a u16 it started 2 bytes off a word, so every copy of it had gridEntry's 2 bytes for its
    // first 4 pixels (the dots in each grid cell, until 2026-12-16)
    u32 gridTile[CGEAR_TILE_SIZE / 4];
    u16 gridEntry;
    // A glyph as the font gives it, a word a tile's row; the small font's ' ' to 'z' as they are first drawn (a glyph
    // each, and whether it is there), and their sizes
    u32 glyph[GLYPH_WORDS];
    u32 *glyphs;
    u8 glyphsCached[CACHED_GLYPHS];
    GlyphInfo glyphInfo[CACHED_GLYPHS];
    // The pool's characters it may use (the pool's, a canvas's cells' at most), the background's (the pool's first),
    // the berry's after them, and how many of the pool's the page had are kept
    u16 poolSize;
    u16 backgroundChars;
    u16 contentChars;
    u16 savedChars;
    // The berry being drawn and its next step (DRAW_*) and description line, the chart's lengths, the rectangle its
    // shape covers (left, top, right, bottom from the centre) and its next row
    u16 item;
    u16 species;
    u8 step;
    u8 serial;
    u8 line;
    // Whether the background is drawn, whether the berry page has been asked to show, whether a berry has, what the
    // VBlank sends next (PENDING_*), and whether the page's things are back
    u8 ready;
    u8 shown;
    u8 opened;
    u8 pending;
    u8 restored;
    s16 shapeRow;
    s16 shapeBox[4];
    s32 lengths[INTERACT_FLAVOR_COUNT];
    // The page's BGs shown and blend
    u8 savedPlanes;
    u16 savedBlend;
    // The colours: the berry page's row, the loading screen's, the status icons', the art's lit (artPalettes of them,
    // 0 where the page's are lit), the user's art's, and the page's
    u8 artPalettes;
    u16 colours[PALETTE_COLOURS];
    u16 loadingColours[PALETTE_COLOURS];
    u16 iconColours[CGEAR_STATUS_ICON_ROWS * PALETTE_COLOURS];
    u16 artColours[CGEAR_ART_PALETTES_MAX * PALETTE_COLOURS];
    u16 pieceColours[ART_PALETTES_MAX * PALETTE_COLOURS];
    u16 savedPalette[PALETTE_COLOURS * PALETTE_COLOURS];
    // Each canvas cell's palette row and its background (its character's index from the pool's first, or GRID_CELL),
    // the background's characters, and the different tiles packed by their buckets, each one's first and each tile's
    // next (the background's while it packs, then the berry's)
    u8 cellRows[CANVAS_CELLS];
    u16 backgroundCells[CANVAS_CELLS];
    u8 *backgroundTiles;
    u16 tileBuckets[TILE_BUCKETS];
    u16 tileNext[CANVAS_CELLS];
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
    return size < CANVAS_CELLS ? size : CANVAS_CELLS;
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

// Keeps the page's characters of the pool up to end before they are first written
static void CGearBerryPage_KeepPool(CGearBerryPage *page, u32 end) {
    if (end > page->savedChars) {
        CGearBerryPage_CopyPool(page, &page->saved[SAVED_POOL + page->savedChars * CGEAR_TILE_SIZE], page->savedChars,
                                end - page->savedChars, TRUE);
        page->savedChars = end;
    }
}

// Whether two tiles are the same, a word at a time
static inline BOOL CGearBerryPage_IsSameTile(const u8 *a, const u8 *b) {
    const u32 *wordsA = (const u32 *)a;
    const u32 *wordsB = (const u32 *)b;
    u32 i;

    for (i = 0; i < CGEAR_TILE_SIZE / 4; i++) {
        if (wordsA[i] != wordsB[i]) {
            return FALSE;
        }
    }
    return TRUE;
}

// A tile's bucket among the different tiles packed, from its words
static u32 CGearBerryPage_GetTileBucket(const u8 *tile) {
    const u32 *words = (const u32 *)tile;
    u32 sum = 0;
    u32 i;

    for (i = 0; i < CGEAR_TILE_SIZE / 4; i++) {
        sum = (sum << 5 | sum >> 27) ^ words[i];
    }
    return (sum ^ sum >> 16 ^ sum >> 8) % TILE_BUCKETS;
}

// No tiles packed yet
static void CGearBerryPage_StartPacking(CGearBerryPage *page) {
    MI_CpuFill16(page->tileBuckets, NO_TILE, sizeof(page->tileBuckets));
}

// A tile's index among the count different tiles packed at tiles, packed there as the next if it is new (each tile's
// next of its bucket in the page's); count is the new count
static u32 CGearBerryPage_PackTile(CGearBerryPage *page, u8 *tiles, u32 *count, const u8 *tile) {
    u32 bucket = CGearBerryPage_GetTileBucket(tile);
    u32 i;

    for (i = page->tileBuckets[bucket]; i != NO_TILE; i = page->tileNext[i]) {
        if (CGearBerryPage_IsSameTile(&tiles[i * CGEAR_TILE_SIZE], tile)) {
            return i;
        }
    }
    i = (*count)++;
    if (tile != &tiles[i * CGEAR_TILE_SIZE]) {
        MI_CpuCopy32(tile, &tiles[i * CGEAR_TILE_SIZE], CGEAR_TILE_SIZE);
    }
    page->tileNext[i] = page->tileBuckets[bucket];
    page->tileBuckets[bucket] = i;
    return i;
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
        GXS_LoadBGPltt(page->pieceColours, ROW_ART * CGEAR_PALETTE_SIZE, sizeof(page->pieceColours));
        GXS_LoadBGPltt(page->iconColours, CGEAR_ROW_STATUS_ICONS * CGEAR_PALETTE_SIZE, sizeof(page->iconColours));
        if (page->artPalettes != 0) {
            GXS_LoadBGPltt(page->artColours, CGEAR_ROW_ART * CGEAR_PALETTE_SIZE,
                           page->artPalettes * CGEAR_PALETTE_SIZE);
        }
        // Only the bezel's and the art's BGs, lit: the page's darkening (a blend) is off while it shows
        GFL_BGSysSetEnabledBGsB(GX_PLANEMASK_BG0 | GX_PLANEMASK_BG2);
        reg_G2S_DB_BLDCNT = 0;
    }
    if (page->pending & PENDING_BACKGROUND) {
        CGearBerryPage_CopyPool(page, page->backgroundTiles, 0, page->backgroundChars, FALSE);
    }
    if (page->pending & PENDING_CONTENT) {
        CGearBerryPage_CopyPool(page, GFL_BitmapGetPixelData(page->canvas.bitmap), page->backgroundChars,
                                page->contentChars, FALSE);
    }
    if (page->pending & PENDING_SCREENS) {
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

// Asks the VBlank for what (PENDING_*), what it reads flushed for its DMA first
static void CGearBerryPage_Send(CGearBerryPage *page, u32 what) {
    DC_FlushRange(page, sizeof(CGearBerryPage));
    page->pending = what;
}

// Whether the drawing goes on in this update: until a step asks the VBlank for something (the next steps write what it
// sends), or the update's ticks have gone
static BOOL CGearBerryPage_CanDraw(CGearBerryPage *page, OSTick start) {
    return page->step != DRAW_DONE && page->pending == 0 &&
           OS_GetTick() - start < (page->opened ? DRAW_TICKS : OPENING_DRAW_TICKS);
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

// A row of 8 of a glyph's pixels (a tile's row: its pixels from the low bits) over the canvas's from x, y: its clear
// pixels (0) leave the canvas's. It covers up to two of the canvas's tiles' rows
static void CGearBerryPage_PutGlyphRow(u8 *pixels, int x, int y, u32 row) {
    u32 mask, shift;
    u32 *dest;

    if (row == 0 || y < 0 || y >= CANVAS_HEIGHT * 8) {
        return;
    }
    // (each drawn pixel's 4 bits set)
    mask = row | row >> 1 | row >> 2 | row >> 3;
    mask = (mask & 0x11111111) * 0xf;
    shift = (x & 7) * 4;
    if (x >= 0 && x < CANVAS_WIDTH * 8) {
        dest = (u32 *)&pixels[((y / 8) * CANVAS_WIDTH + x / 8) * CGEAR_TILE_SIZE + (y & 7) * 4];
        *dest = (*dest & ~(mask << shift)) | row << shift;
    }
    if (shift != 0 && x + 8 >= 0 && x + 8 < CANVAS_WIDTH * 8) {
        dest = (u32 *)&pixels[((y / 8) * CANVAS_WIDTH + (x + 8) / 8) * CGEAR_TILE_SIZE + (y & 7) * 4];
        *dest = (*dest & ~(mask >> (32 - shift))) | row >> (32 - shift);
    }
}

// A character's glyph as the font gives it, in the text's colours: the small font's ' ' to 'z' kept once drawn
static const u32 *CGearBerryPage_GetGlyph(CGearBerryPage *page, Font *font, u16 c, GlyphInfo *info) {
    u32 slot = c - FIRST_CACHED_CHAR;
    u32 *glyph;

    if (font != page->font || slot >= CACHED_GLYPHS) {
        GFL_FontGetGlyph(font, c, page->glyph, info);
        return page->glyph;
    }
    glyph = &page->glyphs[slot * GLYPH_WORDS];
    if (!page->glyphsCached[slot]) {
        GFL_FontGetGlyph(font, c, glyph, &page->glyphInfo[slot]);
        page->glyphsCached[slot] = TRUE;
    }
    *info = page->glyphInfo[slot];
    return glyph;
}

// Draws plain text into the canvas from x, y (its pixels), in the text's colours, a row of 8 of each glyph's pixels at
// a time: the text renderer copies a glyph a pixel at a time (GFL_BitmapCopyArea, about twice the time the font takes
// to give the glyph), which was most of a berry's text's time. FALSE for text with a new line or a command, which the
// renderer draws
static BOOL CGearBerryPage_DrawText(CGearBerryPage *page, Font *font, const StrBuf *text, int x, int y) {
    const u16 *str = GFL_StrBufGetStringPtr(text);
    u8 *pixels = GFL_BitmapGetPixelData(page->canvas.bitmap);
    u8 letter, shadow, background;
    BOOL restore;
    GlyphInfo info;
    const u32 *glyph;
    u32 i, r, left, right;

    for (i = 0; str[i] != CHAR_END; i++) {
        if (str[i] == CHAR_NEWLINE || str[i] == CHAR_COMMAND) {
            return FALSE;
        }
    }
    // The glyphs in the text's colours, as the renderer has them
    restore = GFL_TextRndCheckColorIndexChange(COLOUR_TEXT, COLOUR_SHADOW, 0);
    if (restore) {
        GFL_TextRndGetGlobalColors(&letter, &shadow, &background);
        GFL_TextRndUpdateColorIndexLUT(COLOUR_TEXT, COLOUR_SHADOW, 0);
    }
    for (; *str != CHAR_END; str++) {
        glyph = CGearBerryPage_GetGlyph(page, font, *str, &info);
        // Each row's left and right 8 pixels (the glyph's 2 by 2 tiles), up to its width
        for (r = 0; r < info.height && r < GLYPH_SIZE; r++) {
            left = glyph[(r / 8 * 2) * 8 + r % 8];
            right = glyph[(r / 8 * 2 + 1) * 8 + r % 8];
            if (info.width < 8) {
                left &= (1 << info.width * 4) - 1;
                right = 0;
            } else if (info.width < GLYPH_SIZE) {
                right &= (1 << (info.width - 8) * 4) - 1;
            }
            CGearBerryPage_PutGlyphRow(pixels, x + info.x, y + r, left);
            CGearBerryPage_PutGlyphRow(pixels, x + info.x + 8, y + r, right);
        }
        x += info.advance;
    }
    if (restore) {
        GFL_TextRndUpdateColorIndexLUT(letter, shadow, background);
    }
    return TRUE;
}

// Text at a place of the screen, in the canvas: its left end at x, its middle for ALIGN_CENTRE, its right end for
// ALIGN_RIGHT
static void CGearBerryPage_Print(CGearBerryPage *page, Font *font, const StrBuf *text, int x, int y, u32 align) {
    if (align != ALIGN_LEFT) {
        x -= GFL_FontGetBlockWidth(text, font, 0) / (align == ALIGN_CENTRE ? 2 : 1);
    }
    if (!CGearBerryPage_DrawText(page, font, text, x - CANVAS_LEFT, y - CANVAS_TOP)) {
        CGearCanvas_Print(&page->canvas, font, text, x - CANVAS_LEFT, y - CANVAS_TOP, TEXT_COLOR, FALSE);
    }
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

// The chart's lengths for strengths, the least every berry's are for none (its shape is then the core every berry's
// covers)
static void CGearBerryPage_SetLengths(s32 *lengths, const u8 *strengths) {
    u32 i;

    for (i = 0; i < INTERACT_FLAVOR_COUNT; i++) {
        lengths[i] = CGearBerryPage_ScaledLength(strengths != NULL ? strengths[i] : 0);
    }
}

// The canvas's background in its bitmap: the grid's tile or the background's in each cell
static void CGearBerryPage_Clear(CGearBerryPage *page) {
    u8 *pixels = GFL_BitmapGetPixelData(page->canvas.bitmap);
    u32 i;

    for (i = 0; i < CANVAS_CELLS; i++) {
        if (page->backgroundCells[i] == GRID_CELL) {
            MI_CpuCopy32(page->gridTile, &pixels[i * CGEAR_TILE_SIZE], CGEAR_TILE_SIZE);
        } else {
            MI_CpuCopy32(&page->backgroundTiles[page->backgroundCells[i] * CGEAR_TILE_SIZE],
                         &pixels[i * CGEAR_TILE_SIZE], CGEAR_TILE_SIZE);
        }
    }
}

// The screen's cell of a canvas cell, and on which screen: the bezel's BG, or the art's in a cell of the bezel (the
// bezel's characters are the first: in its cells the berry page is under it)
static u16 *CGearBerryPage_GetScreenCell(CGearBerryPage *page, u32 i) {
    u32 cell = (CANVAS_Y + i / CANVAS_WIDTH) * SCREEN_WIDTH + CANVAS_X + i % CANVAS_WIDTH;
    u32 bezelTile = page->screens[SCREEN_BEZEL][cell] & SCREEN_TILE;

    // (a canvas cell on the bezel's BG holds the grid's or the pool's characters, all past the bezel's)
    if (bezelTile != 0 && bezelTile < CGEAR_BEZEL_TILES) {
        return &page->screens[SCREEN_ART][cell];
    }
    return &page->screens[SCREEN_BEZEL][cell];
}

// A canvas cell's background as the screen shows it: the loading screen's grid, or its character of the background
static u16 CGearBerryPage_GetBackgroundEntry(CGearBerryPage *page, u32 i) {
    if (page->backgroundCells[i] == GRID_CELL) {
        return page->gridEntry;
    }
    return CGearBerryPage_GetPoolChar(page, page->backgroundCells[i]) | page->cellRows[i] << SCREEN_PALETTE_SHIFT;
}

// Every canvas cell's background in the screens: a berry's taken down at once
static void CGearBerryPage_PutBackground(CGearBerryPage *page) {
    u32 i;

    for (i = 0; i < CANVAS_CELLS; i++) {
        *CGearBerryPage_GetScreenCell(page, i) = CGearBerryPage_GetBackgroundEntry(page, i);
    }
}

// The user's art (berry_page.png) over the grid in the canvas's cells it draws in, which take its palette rows
static void CGearBerryPage_DrawArt(CGearBerryPage *page) {
    CGearCanvas art;
    u8 *pixels = GFL_BitmapGetPixelData(page->canvas.bitmap);
    const u8 *artPixels;
    u32 i, j;

    CGearCanvas_Init(&art, CGEAR_BG_BEZEL, CANVAS_X, CANVAS_Y, CANVAS_WIDTH, CANVAS_HEIGHT, 0, ROW_ART,
                     HEAPID_TAIL(page->heapId));
    CGearCanvas_SetArt(&art, page->art, CANVAS_X, CANVAS_Y, ROW_ART);
    CGearCanvas_Clear(&art);
    artPixels = GFL_BitmapGetPixelData(art.bitmap);
    for (i = 0; i < CANVAS_CELLS; i++) {
        BOOL drawn = FALSE;

        for (j = i * CGEAR_TILE_SIZE; j < (i + 1) * CGEAR_TILE_SIZE; j++) {
            u8 pair = artPixels[j];
            u8 mask = ((pair & 0x0f) != 0 ? 0x0f : 0) | ((pair & 0xf0) != 0 ? 0xf0 : 0);

            if (mask != 0) {
                pixels[j] = (pixels[j] & ~mask) | pair;
                drawn = TRUE;
            }
        }
        if (drawn) {
            page->cellRows[i] = art.cellRows[i];
        }
    }
    CGearCanvas_Free(&art);
}

// The background, once an opening, over a few steps: the grid and the user's art (StartBackground), the chart without a
// berry's shape (a few rows a step, DrawBase), and each different tile of it once in the pool's first characters
// (PackBackground; the cells that are the grid's tile show the loading screen's), sent with the berry page's first look
static void CGearBerryPage_StartBackground(CGearBerryPage *page) {
    u32 i, j;

    for (i = 0; i < CANVAS_CELLS; i++) {
        page->backgroundCells[i] = GRID_CELL;
        page->cellRows[i] = ROW_BERRY;
    }
    CGearBerryPage_Clear(page);
    // (the default art is clear: it has only the blank tile)
    if (page->art->tileCount > 1) {
        CGearBerryPage_DrawArt(page);
    }
    // (the chart's cells are the berry page's row, whatever the art has there)
    for (j = CHART_CELL_TOP; j <= CHART_CELL_BOTTOM; j++) {
        for (i = CHART_CELL_LEFT; i <= CHART_CELL_RIGHT; i++) {
            page->cellRows[j * CANVAS_WIDTH + i] = ROW_BERRY;
        }
    }
    page->shapeRow = -CHART_REACH;
}

// The chart without a berry's shape, a few rows a step; TRUE once whole
static BOOL CGearBerryPage_DrawBase(CGearBerryPage *page) {
    s32 lengths[INTERACT_FLAVOR_COUNT];
    s32 last = page->shapeRow + BASE_ROWS_PER_STEP - 1;

    CGearBerryPage_SetLengths(lengths, NULL);
    RadarChart_DrawCached(page->canvas.bitmap, page->chart, lengths, -CHART_REACH, page->shapeRow, CHART_REACH,
                          last < CHART_REACH ? last : CHART_REACH);
    page->shapeRow += BASE_ROWS_PER_STEP;
    return page->shapeRow > CHART_REACH;
}

static void CGearBerryPage_PackBackground(CGearBerryPage *page) {
    u8 *pixels = GFL_BitmapGetPixelData(page->canvas.bitmap);
    u32 i, count;

    // Packed at the bitmap's start (each cell is read before any is packed over it), then kept
    count = 0;
    CGearBerryPage_StartPacking(page);
    for (i = 0; i < CANVAS_CELLS; i++) {
        const u8 *tile = &pixels[i * CGEAR_TILE_SIZE];

        if (count < page->poolSize && !CGearBerryPage_IsSameTile(tile, (const u8 *)page->gridTile)) {
            page->backgroundCells[i] = CGearBerryPage_PackTile(page, pixels, &count, tile);
        }
    }
    page->backgroundChars = count;
    page->backgroundTiles =
        GFL_HeapAllocate(page->heapId, count * CGEAR_TILE_SIZE + 4, FALSE, "paperwhite2_cgear_berry_page.c", __LINE__);
    MI_CpuCopy32(pixels, page->backgroundTiles, count * CGEAR_TILE_SIZE);
    DC_FlushRange(page->backgroundTiles, count * CGEAR_TILE_SIZE);
    CGearBerryPage_KeepPool(page, count);
    CGearBerryPage_PutBackground(page);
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

// The berry's name, in the field's font, and its count
static void CGearBerryPage_DrawName(CGearBerryPage *page) {
    GFL_MsgDataLoadStrbuf(page->itemNames, page->item, page->text);
    CGearBerryPage_Print(page, page->nameFont, page->text, NAME_X, NAME_Y, ALIGN_LEFT);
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

// A line of the description (read with the first), the pages' 10 pixels below the last (the renderer's are 16); FALSE
// past its last
static BOOL CGearBerryPage_DrawDescriptionLine(CGearBerryPage *page, u32 line) {
    if (line == 0) {
        GFL_MsgDataLoadStrbuf(page->itemDescriptions, page->item, page->description);
    }
    if (!GFL_FontCopyLine(page->description, page->text, line)) {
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
    // Within the chart's cache: a full-length corner (a strength of 40, the Enigma Berry's spicy) with its margin
    // reaches a pixel past it, and the cache has nothing there to draw
    page->shapeBox[0] = page->shapeBox[0] < -CHART_REACH ? -CHART_REACH : page->shapeBox[0];
    page->shapeBox[1] = page->shapeBox[1] < -CHART_REACH ? -CHART_REACH : page->shapeBox[1];
    page->shapeBox[2] = page->shapeBox[2] > CHART_REACH ? CHART_REACH : page->shapeBox[2];
    page->shapeBox[3] = page->shapeBox[3] > CHART_REACH ? CHART_REACH : page->shapeBox[3];
    page->shapeRow = page->shapeBox[1];
    return TRUE;
}

// The berry's shape, a few rows of its rectangle a step, over the chart without one; TRUE once whole
static BOOL CGearBerryPage_DrawShape(CGearBerryPage *page) {
    s32 last = page->shapeRow + SHAPE_ROWS_PER_STEP - 1;

    RadarChart_DrawCached(page->canvas.bitmap, page->chart, page->lengths, page->shapeBox[0], page->shapeRow,
                          page->shapeBox[2], last < page->shapeBox[3] ? last : page->shapeBox[3]);
    page->shapeRow += SHAPE_ROWS_PER_STEP;
    return page->shapeRow > page->shapeBox[3];
}

// Sends nothing: packs the different tiles of the canvas's cells that show more than their background, after the
// background's, into its bitmap's start for the VBlank, and writes every cell into the screens
static void CGearBerryPage_Pack(CGearBerryPage *page) {
    u8 *pixels = GFL_BitmapGetPixelData(page->canvas.bitmap);
    u32 room = page->poolSize - page->backgroundChars;
    u32 i, count, tileChar;

    count = 0;
    CGearBerryPage_StartPacking(page);
    for (i = 0; i < CANVAS_CELLS; i++) {
        const u8 *tile = &pixels[i * CGEAR_TILE_SIZE];
        const u8 *background = page->backgroundCells[i] == GRID_CELL
                                   ? (const u8 *)page->gridTile
                                   : &page->backgroundTiles[page->backgroundCells[i] * CGEAR_TILE_SIZE];
        u16 *entry = CGearBerryPage_GetScreenCell(page, i);

        // A cell that shows only its background, or past the pool, shows the background's
        if (count == room || CGearBerryPage_IsSameTile(tile, background)) {
            *entry = CGearBerryPage_GetBackgroundEntry(page, i);
            continue;
        }
        tileChar = page->backgroundChars + CGearBerryPage_PackTile(page, pixels, &count, tile);
        *entry = CGearBerryPage_GetPoolChar(page, tileChar) | page->cellRows[i] << SCREEN_PALETTE_SHIFT;
    }
    CGearBerryPage_KeepPool(page, page->backgroundChars + count);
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
    page->description = GFL_StrBufCreate(192, heapId);
}

// A font on the field font's maps (as the bars' is), with ' ' to 'z' loaded: the pages' small one, or the field's own
static Font *CGearBerryPage_CreateFont(CGearBerryPage *page, u32 file) {
    Font *font = GFL_FontCreateWithMaps(
        ARCID_FONT, file, MsgBGPrinter_GetFont(Field_GetMsgBGSys(GSYS_GetField(page->host.gsys))), page->heapId);

    GFL_FontPreloadGlyphs(font, PRELOADED_GLYPHS, page->heapId);
    return font;
}

// The chart's cache, found over the next steps
static void CGearBerryPage_InitChart(CGearBerryPage *page) {
    RadarChartStyle style;

    CGearBerryPage_GetStyle(page, &style);
    page->chart = RadarChart_CreateCache(&style, page->heapId);
}

// A berry to draw: the one shown taken down at once (the page shows the background until the new one is whole), and
// the new one drawn, after the opening's steps the first time
static void CGearBerryPage_StartDraw(CGearBerryPage *page, const CGearBerryRequest *request) {
    page->serial = request->serial;
    page->item = request->item;
    page->species = request->species;
    if (page->ready) {
        page->step = DRAW_CLEAR;
        CGearBerryPage_PutBackground(page);
    }
}

// The next step of the drawing (the last packs the canvas for the VBlank)
static void CGearBerryPage_DrawStep(CGearBerryPage *page) {
    switch (page->step) {
    case DRAW_TEXT_INIT:
        CGearBerryPage_InitText(page);
        page->step = DRAW_FONT_INIT;
        break;
    case DRAW_FONT_INIT:
        page->font = CGearBerryPage_CreateFont(page, CGEAR_FONT_FILE);
        page->glyphs = GFL_HeapAllocate(page->heapId, CACHED_GLYPHS * GLYPH_WORDS * sizeof(u32), FALSE,
                                        "paperwhite2_cgear_berry_page.c", __LINE__);
        page->step = DRAW_NAME_FONT_INIT;
        break;
    case DRAW_NAME_FONT_INIT:
        page->nameFont = CGearBerryPage_CreateFont(page, NAME_FONT_FILE);
        CGearBerryPage_InitChart(page);
        page->step = DRAW_CACHE;
        break;
    case DRAW_CACHE:
        if (RadarChart_FillCache(page->chart, CACHE_ROWS_PER_STEP)) {
            page->step = DRAW_ART;
        }
        break;
    case DRAW_ART:
        CGearBerryPage_StartBackground(page);
        page->step = DRAW_BASE;
        break;
    case DRAW_BASE:
        if (CGearBerryPage_DrawBase(page)) {
            page->step = DRAW_BACKGROUND;
        }
        break;
    case DRAW_BACKGROUND:
        // The berry page shows with its background, the berry following
        CGearBerryPage_PackBackground(page);
        page->ready = TRUE;
        page->shown = TRUE;
        page->step = DRAW_CLEAR;
        CGearBerryPage_Send(page, PENDING_SHOW | PENDING_BACKGROUND | PENDING_SCREENS);
        break;
    case DRAW_CLEAR:
        CGearBerryPage_Clear(page);
        page->step = DRAW_NAME;
        break;
    case DRAW_NAME:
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
        page->opened = TRUE;
        page->step = DRAW_DONE;
        CGearBerryPage_Send(page, PENDING_CONTENT | PENDING_SCREENS);
        break;
    }
}

// ------------------------------------------------------------------------------------------------ Showing it

// The colours: the berry page's row, the loading screen's colours with the halfway blends; and the user's art's, its
// own with the text's (1 and 2) and the grid's (the indices its tile uses) the loading screen's, since the art's cells
// show the grid under the art and the text over it
static void CGearBerryPage_InitColours(CGearBerryPage *page, const u16 *theme) {
    const u8 *grid = (const u8 *)page->gridTile;
    u16 *colours = page->colours;
    u32 i, p;

    MI_CpuCopy16(page->loadingColours, colours, CGEAR_PALETTE_SIZE);
    for (i = 0; i < NELEMS(sColourBlends); i++) {
        BlendColors(&colours[sColourBlends[i].from], &colours[sColourBlends[i].index], 1, HALFWAY,
                    colours[sColourBlends[i].to]);
    }
    CGearArt_GetColours(page->art, page->pieceColours, theme);
    for (p = 0; p < ART_PALETTES_MAX; p++) {
        u16 *row = &page->pieceColours[p * PALETTE_COLOURS];

        row[CGEAR_TEXT_LETTER] = page->loadingColours[CGEAR_TEXT_LETTER];
        row[CGEAR_TEXT_SHADOW] = page->loadingColours[CGEAR_TEXT_SHADOW];
        for (i = 0; i < CGEAR_TILE_SIZE; i++) {
            row[grid[i] & 0x0f] = page->loadingColours[grid[i] & 0x0f];
            row[grid[i] >> 4] = page->loadingColours[grid[i] >> 4];
        }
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

    page->loading = CGearArt_Read(host->arc, CGEAR_ART_LOADING, heapId);
    page->art = CGearArt_Read(host->arc, CGEAR_ART_BERRY_PAGE, heapId);
    CGearCanvas_Init(&page->canvas, CGEAR_BG_BEZEL, CANVAS_X, CANVAS_Y, CANVAS_WIDTH, CANVAS_HEIGHT, 0, ROW_BERRY,
                     heapId);
    CGearBerryPage_InitScreens(page);

    // The colours: the theme's as the bezel shows them, the loading screen's, the user's art's, the status icons', and
    // the page's art's lit
    CGearTheme_Read((const u16 *)HW_DB_BG_PLTT + CGEAR_ROW_BEZEL * PALETTE_COLOURS, theme);
    CGearArt_GetColours(page->loading, page->loadingColours, theme);
    CGearBerryPage_InitColours(page, theme);
    MI_CpuCopy16(CGearBars_GetIconColours(host->bars), page->iconColours, sizeof(page->iconColours));
    if (host->artColours != NULL) {
        page->artPalettes = host->art->paletteCount;
        MI_CpuCopy16(host->artColours, page->artColours, page->artPalettes * CGEAR_PALETTE_SIZE);
    }

    page->serial = request->serial;
    page->item = request->item;
    page->species = request->species;
    page->step = DRAW_TEXT_INIT;
    DC_FlushRange(GFL_BitmapGetPixelData(page->icons.bitmap), page->icons.width * page->icons.height * CGEAR_TILE_SIZE);
    page->tcb = GFL_VBlankTCBAdd(CGearBerryPage_VBlank, page, 0);
    return page;
}

void CGearBerryPage_Free(CGearBerryPage *page) {
    GFL_TCBRemove(page->tcb);
    CGearCanvas_Free(&page->icons);
    CGearCanvas_Free(&page->canvas);
    // (the text's things, the fonts, the chart and the background come with the drawing's first steps)
    if (page->backgroundTiles != NULL) {
        GFL_HeapFree(page->backgroundTiles);
    }
    if (page->chart != NULL) {
        RadarChart_FreeCache(page->chart);
    }
    if (page->nameFont != NULL) {
        GFL_FontFreeWithMaps(page->nameFont);
    }
    if (page->font != NULL) {
        GFL_HeapFree(page->glyphs);
        GFL_FontFreeWithMaps(page->font);
    }
    if (page->msgData != NULL) {
        GFL_StrBufFree(page->description);
        GFL_StrBufFree(page->word);
        GFL_StrBufFree(page->text);
        GFL_StrBufFree(page->format);
        GFL_WordSetSystemFree(page->wordSet);
        GFL_MsgDataFree(page->itemDescriptions);
        GFL_MsgDataFree(page->itemNames);
        GFL_MsgDataFree(page->msgData);
    }
    GFL_HeapFree(page->art);
    GFL_HeapFree(page->loading);
    GFL_HeapFree(page->saved);
    GFL_HeapFree(page);
}

BOOL CGearBerryPage_Update(CGearBerryPage **berry, const CGearBerryHost *host) {
    const CGearBerryRequest *request = PaperWhite2_CGearBerry_GetRequest();
    CGearBerryPage *page = *berry;
    OSTick start;
    BOOL changed;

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
        DC_FlushRange(page->saved, SAVED_SIZE);
        CGearBerryPage_Send(page, PENDING_RESTORE);
        return TRUE;
    }
    // Another berry asked for: the new one drawn, as many steps an update as the pace allows, and shown once whole;
    // the one shown taken down in the next VBlank unless the new one is whole by then
    changed = request->serial != page->serial;
    if (changed) {
        CGearBerryPage_StartDraw(page, request);
    }
    start = OS_GetTick();
    while (CGearBerryPage_CanDraw(page, start)) {
        CGearBerryPage_DrawStep(page);
    }
    if (changed && page->ready && page->pending == 0) {
        CGearBerryPage_Send(page, PENDING_SCREENS);
    }
    // The clock and the date go on in their own characters
    if (page->shown) {
        CGearBars_Update(page->host.bars);
    }
    return TRUE;
}
