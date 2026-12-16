#include "types.h"
#include "constants/arc.h"
#include "constants/text_banks.h"
#include "gfl/arc.h"
#include "gfl/bg_sys.h"
#include "gfl/bmp.h"
#include "gfl/clact.h"
#include "gfl/gx_layers.h"
#include "gfl/heap.h"
#include "gfl/key.h"
#include "gfl/msg.h"
#include "gfl/rtc_cache.h"
#include "gfl/str.h"
#include "gfl/tcb.h"
#include "gfl/touchpanel.h"
#include "gfl/ui.h"
#include "nitro/gx.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nitro/rtc.h"
#include "nnsys/g2d.h"
#include "paperwhite2/cgear_bars.h"
#include "paperwhite2/weather_groups.h"
#include "save/c_gear_savedata.h"
#include "system/app_menu_common.h"
#include "system/game_data.h"
#include "system/gf_font.h"
#include "system/printsys.h"
#include "system/rtc.h"
#include "system/str_tool.h"
#include "system/wordset.h"
#include "text/system/dexnav.h"

// Paper White 2: the C-Gear's art, canvases, bars and page changes, which every page shares. See
// include/paperwhite2/cgear_bars.h

// The art member's header: its magic, version and piece count, then each piece's offset
#define ART_HEADER_SIZE 8
#define PIECE_HEADER_SIZE 8

#define SCREEN_FLIPS 0xc00
#define SCREEN_TILE 0x3ff
#define SCREEN_PALETTE_SHIFT 12

// The C-Gear's bezel's screen, and its colours' indices that the theme copies: its highlight, main and shade tones
#define C_GEAR_BEZEL_SCREEN 9
static const u8 sThemeIndices[CGEAR_THEME_COUNT] = { 1, 2, 8 };

// The Area tab's icons (tools/paperwhite2/pokedex_area.py, paperwhite2_pokedex_info_area.c): ARCID_POKEDEX_GRA's
// member, its rows' colours, each icon's row and the icons' tiles (32 by 16 each, a 32 by 16 OBJ's order), the
// seasons first, then the times of day and the weather groups, five slots each
#define AREA_ICONS_FILE 163
#define AREA_ICON_COUNT 25
#define AREA_ICON_SEASONS 0
#define AREA_ICON_PERIODS 5
#define AREA_ICON_WEATHERS 10
#define AREA_ICON_ROWS_OFFSET (CGEAR_STATUS_ICON_ROWS * CGEAR_PALETTE_SIZE)
#define AREA_ICON_TILES_OFFSET ((AREA_ICON_ROWS_OFFSET + AREA_ICON_COUNT * 2 + 3) & ~3)
#define AREA_ICON_SIZE 0x100
#define AREA_ICON_WIDTH 4
#define AREA_ICON_HEIGHT 2

// The status bar's three icons: the season, the time of day and the weather, at their top left corners (pixels), so
// that as BG tiles no cell has two icons (113 and 146 put the second's last column in the third's cell, in its palette
// row). Paper White 2: the user's spacing of 2026-12-01, the season a pixel left of 80 and the weather a pixel right of
// 144: the first's left column and the third's right one each have a cell of their own (columns 9 and 22)
#define STATUS_ICON_COUNT CGEAR_STATUS_ICON_COUNT
static const u8 sStatusIconX[STATUS_ICON_COUNT] = { 79, 112, 145 };
#define STATUS_ICON_Y 4
// The icons' canvas on the bezel's BG, columns 9 to 22 of the bar (CGEAR_BARS_ICON_CHARS)
#define ICON_CANVAS_X 9
#define ICON_CANVAS_WIDTH 14
// The type icons' cells for the sub engine's 32 KB 1D mapping: a 32 by 16 OBJ CGEAR_ICON_OBJ_LEFT left of its actor
// and 8 above it
#define TYPE_ICON_MAPPING_32K 0
#define TYPE_ICON_CELL_TOP 8

// The time and the date: their canvases over the art, rows 1 and 2 (columns), and the text's place in them (pixels;
// its box from the screen's y 7, the small font CGEAR_FONT_DROP lower)
#define CLOCK_CANVAS_Y 1
#define CLOCK_CANVAS_HEIGHT 2
#define TIME_CANVAS_X 4
#define TIME_CANVAS_WIDTH 6
// The time centred in the slot that the 24 hours' widest usual time, "23:20", fills from x 8 (the screen's 40: its
// letters x 41-61), TIME_SLOT_WIDTH its width in the small font: "23:20" keeps its pixels, "1:32" or "9:05" sit in its
// middle (Paper White 2, 2026-12-02; left-aligned before)
#define TIME_TEXT_X 8
#define TIME_SLOT_WIDTH 22
#define DATE_CANVAS_X 23
#define DATE_CANVAS_WIDTH 6
#define DATE_TEXT_X 6
#define STATUS_TEXT_Y (7 + CGEAR_FONT_DROP - CLOCK_CANVAS_Y * 8)
#define STATUS_TEXT_COLOR PRINT_COLOR(CGEAR_TEXT_LETTER, CGEAR_TEXT_SHADOW, 0)
// The letters in the theme's highlight instead (CGEAR_STATUS_BAR_HIGHLIGHT), the shadow the art's
#define STATUS_TEXT_HIGHLIGHT_COLOR PRINT_COLOR(CGEAR_THEME_FIRST, CGEAR_TEXT_SHADOW, 0)
#define HOURS_12 12
// The battery under the date, in the date's canvas (so that the page changes' copy of the date has it too), its group
// BATTERY_WIDTH pixels wide and centred under the date's letters, y 20-21 on the screen: in DSi mode three dots of 3 by
// 2 pixels, in DS mode two bars of 5 by 2, each 1 apart. Lit from the left in the letters' own colour (the art's 1, or
// the theme's highlight when the date is), the others in the art's 2; at the lowest level the first in red, the art's
// unused colour 10 (res/paperwhite2/cgear/README.md), the others empty. The level as the original C-Gear read it
// (GCTX_HIDGetBatteryLevel, which the system reads every 600 VBlanks, src/gfl/ui.c): in DSi mode 0 to 5, mapped as its
// battery icon's four frames were (the original's sBatteryFrames in src/ov079/c_gear_sw.c) to 0 to 3 dots, 0 the
// warning; in DS mode only 5 (the battery high, both bars) or 1 (low, the warning)
#define BATTERY_DOTS 3
#define BATTERY_BARS 2
#define BATTERY_WIDTH 11
#define BATTERY_GAP 1
#define BATTERY_Y 12
#define BATTERY_HEIGHT 2
#define BATTERY_LEVELS 6
#define BATTERY_EMPTY CGEAR_TEXT_SHADOW
#define BATTERY_WARNING 10
static const u8 sBatteryDots[BATTERY_LEVELS] = { 0, 0, 1, 1, 2, 3 };
// The words the time and the date fill in
#define BARS_WORDS 2
#define BARS_WORD_LENGTH 16

// The tab bar's touch areas, from the left (CGEAR_TAB_COUNT): Map, DexNav, Home, Party and Pocket, between the tab
// bar art's separators at x 59, 90, 165 and 196 (the outer tabs each take theirs), the outer ones from where the
// outer tabs' slanted edges are at the bar's middle (x 24 and 231); Home's raised tab from y 167
// clang-format off
static const TouchRect sTabRects[] = {
    { 168, 191, 24, 58 }, { 168, 191, 59, 90 }, { 167, 191, 91, 164 }, { 168, 191, 165, 196 }, { 168, 191, 197, 231 },
    { TOUCH_RECT_END, 0, 0, 0 },
};
// clang-format on

// Each tab's page
static const s8 sTabPages[CGEAR_TAB_COUNT] = { CGEAR_PAGE_MAP, CGEAR_PAGE_DEXNAV, CGEAR_PAGE_HOME, CGEAR_PAGE_PARTY,
                                               CGEAR_PAGE_POCKET };

static const u32 sWeatherGroupWeathers[WEATHER_GROUP_COUNT] = WEATHER_GROUP_WEATHERS_INIT;

static const u16 sMonthNames[12] = {
    Dexnav_Text_CGearJanuary,   Dexnav_Text_CGearFebruary, Dexnav_Text_CGearMarch,    Dexnav_Text_CGearApril,
    Dexnav_Text_CGearMay,       Dexnav_Text_CGearJune,     Dexnav_Text_CGearJuly,     Dexnav_Text_CGearAugust,
    Dexnav_Text_CGearSeptember, Dexnav_Text_CGearOctober,  Dexnav_Text_CGearNovember, Dexnav_Text_CGearDecember,
};

struct CGearBars {
    CGearBarsSetup setup;
    HeapID heapId;
    Font *font;
    MsgData *msgData;
    WordSet *wordSet;
    StrBuf *format;
    StrBuf *text;
    CGearCanvas time;
    CGearCanvas date;
    CGearCanvas icons;
    // The Area sheet's rows' colours and each icon's row, and the three icons' tiles as shown
    u8 iconHeader[AREA_ICON_TILES_OFFSET];
    u8 iconTiles[STATUS_ICON_COUNT][AREA_ICON_SIZE];
    u32 iconChars;
    u32 iconCells;
    ClActor *iconActors[STATUS_ICON_COUNT];
    // What shows: each status icon, and the clock's minute and the date's day, 0xff before the first update
    u8 shownIcons[STATUS_ICON_COUNT];
    u8 shownMinute;
    u8 shownDay;
    // The settings the clock and the date were printed with (CGEAR_STATUS_BAR_*), and the battery's dots
    u8 shownStyle;
    u8 shownBattery;
};

struct CGearSwap {
    // The loading screen's and the next art's tiles from the clear tile 0, and how many with it: all the VBlank sends
    // of the two pieces (their tiles but the clear one)
    u8 *loadingTiles;
    u8 *artTiles;
    u16 loadingTileCount;
    u16 artTileCount;
    u8 loadingPalettes;
    u8 artPalettes;
    u32 artFirstChar;
    u16 artColours[CGEAR_ART_PALETTES_MAX * 16];
    u16 loadingColours[CGEAR_LOADING_PALETTES_MAX * 16];
    // The status icons' rows' colours, and the time, the date and the status icons drawn for the next page, whose
    // characters the VBlank sends with the rest
    u16 iconColours[CGEAR_STATUS_ICON_ROWS * 16];
    CGearCanvas time;
    CGearCanvas date;
    CGearCanvas icons;
    TCB *tcb;
    BOOL shown;
};

// The screens held back while a page loads behind the loading screen (CGearScreens_Hold), BGs 4 to 7
static u8 sScreensHeld;
static u8 sScreensPending;

// ------------------------------------------------------------------------------------------------ Screens

void CGearScreens_Queue(u32 bg) {
    if (sScreensHeld) {
        sScreensPending |= 1 << (bg - CGEAR_BG_BEZEL);
    } else {
        GFL_BGSysQueueScrLoad(bg);
    }
}

void CGearScreens_Hold(BOOL held) {
    u32 bg;

    sScreensHeld = held;
    if (held) {
        return;
    }
    for (bg = CGEAR_BG_BEZEL; bg <= CGEAR_BG_BACK; bg++) {
        if (sScreensPending & 1 << (bg - CGEAR_BG_BEZEL)) {
            GFL_BGSysQueueScrLoad(bg);
        }
    }
    sScreensPending = 0;
}

// ------------------------------------------------------------------------------------------------ The art

// A piece's last size bytes (its last tiles), or the whole piece for 0, flushed from the cache for a DMA
static void *CGearArt_ReadEnd(ArcTool *arc, u32 piece, u32 size, HeapID heapId) {
    u32 offsets[CGEAR_ART_COUNT + 1];
    void *data;

    GFL_ArcToolReadRange(arc, CGEAR_ART_MEMBER, ART_HEADER_SIZE, sizeof(u32) * CGEAR_ART_COUNT, offsets);
    offsets[CGEAR_ART_COUNT] = GFL_ArcToolGetDataLength(arc, CGEAR_ART_MEMBER);
    if (size == 0) {
        size = offsets[piece + 1] - offsets[piece];
    }
    data = GFL_HeapAllocate(heapId, size, FALSE, "paperwhite2_cgear_bars.c", __LINE__);
    GFL_ArcToolReadRange(arc, CGEAR_ART_MEMBER, offsets[piece + 1] - size, size, data);
    DC_FlushRange(data, size);
    return data;
}

CGearArtPiece *CGearArt_Read(ArcTool *arc, u32 piece, HeapID heapId) {
    return CGearArt_ReadEnd(arc, piece, 0, heapId);
}

const u16 *CGearArt_GetMap(const CGearArtPiece *piece) {
    return &piece->colours[piece->paletteCount * 16];
}

// A piece's tile 0, after its map
static const u8 *CGearArt_GetTiles(const CGearArtPiece *piece) {
    u32 offset =
        (PIECE_HEADER_SIZE + piece->paletteCount * CGEAR_PALETTE_SIZE + piece->width * piece->height * 2 + 3) & ~3;

    return (const u8 *)piece + offset;
}

void CGearArt_LoadTiles(const CGearArtPiece *piece, u8 bg, u32 firstChar) {
    if (piece->tileCount > 1) {
        GFL_BGSysLoadChar(bg, CGearArt_GetTiles(piece) + CGEAR_TILE_SIZE, (piece->tileCount - 1) * CGEAR_TILE_SIZE,
                          firstChar);
    }
}

void CGearArt_GetColours(const CGearArtPiece *piece, u16 *colours, const u16 *theme) {
    MI_CpuCopy16(piece->colours, colours, piece->paletteCount * CGEAR_PALETTE_SIZE);
    if (theme != NULL) {
        CGearTheme_Apply(colours, piece->paletteCount, theme);
    }
}

void CGearArt_Put(const CGearArtPiece *piece, u8 bg, u32 firstChar, u32 row, u32 x, u32 y, u32 srcX, u32 srcY,
                  u32 width, u32 height) {
    const u16 *map = CGearArt_GetMap(piece);
    u32 i, j;

    for (j = 0; j < height; j++) {
        for (i = 0; i < width; i++) {
            u16 cell = map[(srcY + j) * piece->width + srcX + i];

            if ((cell & SCREEN_TILE) != 0) {
                GFL_BGSysSetScrTile(bg, x + i, y + j,
                                    ((cell & SCREEN_TILE) - 1 + firstChar) | (cell & SCREEN_FLIPS) |
                                        (row + (cell >> SCREEN_PALETTE_SHIFT)) << SCREEN_PALETTE_SHIFT);
            }
        }
    }
}

void CGearArt_BufferBezel(ArcTool *arc, HeapID heapId) {
    void *file = GFL_ArcToolReadHeapNew(arc, C_GEAR_BEZEL_SCREEN, HEAPID_TAIL(heapId));
    NNSG2dScreenData *bezel;

    NNS_G2dGetUnpackedScreenData(file, &bezel);
    GFL_BGSysBufferScrDefault(CGEAR_BG_BEZEL, bezel->rawData, bezel->szByte);
    GFL_HeapFree(file);
}

// ------------------------------------------------------------------------------------------------ The theme

void CGearTheme_Read(const u16 *bezelColours, u16 *theme) {
    u32 i;

    for (i = 0; i < CGEAR_THEME_COUNT; i++) {
        theme[i] = bezelColours[sThemeIndices[i]];
    }
}

void CGearTheme_Apply(u16 *colours, u32 count, const u16 *theme) {
    u32 i, j;

    for (i = 0; i < count; i++) {
        for (j = 0; j < CGEAR_THEME_COUNT; j++) {
            colours[i * 16 + CGEAR_THEME_FIRST + j] = theme[j];
        }
    }
}

// ------------------------------------------------------------------------------------------------ Canvases

void CGearCanvas_Init(CGearCanvas *canvas, u8 bg, u32 x, u32 y, u32 width, u32 height, u32 firstChar, u32 row,
                      HeapID heapId) {
    canvas->bg = bg;
    canvas->x = x;
    canvas->y = y;
    canvas->width = width;
    canvas->height = height;
    canvas->firstChar = firstChar;
    canvas->row = row;
    canvas->hasArt = FALSE;
    canvas->bitmap = GFL_BitmapCreate(width, height, CGEAR_TILE_SIZE, heapId);
    canvas->cellRows = GFL_HeapAllocate(heapId, width * height, FALSE, "paperwhite2_cgear_bars.c", __LINE__);
}

void CGearCanvas_Free(CGearCanvas *canvas) {
    GFL_HeapFree(canvas->cellRows);
    GFL_BitmapFree(canvas->bitmap);
}

void CGearCanvas_SetArt(CGearCanvas *canvas, const CGearArtPiece *art, u32 artX, u32 artY, u32 row) {
    canvas->art = art;
    canvas->artX = artX;
    canvas->artY = artY;
    canvas->row = row;
    canvas->hasArt = TRUE;
}

// A tile of the art into dest as the screen shows it, its flips undone
static void CGearCanvas_CopyTile(u8 *dest, const u8 *src, u16 cell) {
    u32 x, y;

    for (y = 0; y < 8; y++) {
        const u8 *line = &src[((cell & 0x800) ? 7 - y : y) * 4];

        for (x = 0; x < 4; x++) {
            if (cell & 0x400) {
                u8 pair = line[3 - x];

                dest[y * 4 + x] = (pair >> 4) | (pair << 4);
            } else {
                dest[y * 4 + x] = line[x];
            }
        }
    }
}

// A piece's cell into a tile of a bitmap's pixels, blank where the piece is clear; returns the cell's palette
static u32 CGearCanvas_CopyCell(u8 *dest, const CGearArtPiece *piece, u32 x, u32 y) {
    u16 cell = CGearArt_GetMap(piece)[y * piece->width + x];

    if ((cell & SCREEN_TILE) == 0) {
        MI_CpuFill8(dest, 0, CGEAR_TILE_SIZE);
        return 0;
    }
    CGearCanvas_CopyTile(dest, CGearArt_GetTiles(piece) + (cell & SCREEN_TILE) * CGEAR_TILE_SIZE, cell);
    return cell >> SCREEN_PALETTE_SHIFT;
}

void CGearCanvas_Clear(CGearCanvas *canvas) {
    u8 *pixels = GFL_BitmapGetPixelData(canvas->bitmap);
    u32 i, j;

    MI_CpuFill8(canvas->cellRows, canvas->row, canvas->width * canvas->height);
    if (!canvas->hasArt) {
        GFL_BitmapFill(canvas->bitmap, 0);
        return;
    }
    for (j = 0; j < canvas->height; j++) {
        for (i = 0; i < canvas->width; i++) {
            u32 index = j * canvas->width + i;

            canvas->cellRows[index] +=
                CGearCanvas_CopyCell(&pixels[index * CGEAR_TILE_SIZE], canvas->art, canvas->artX + i, canvas->artY + j);
        }
    }
}

u32 CGearCanvas_Print(CGearCanvas *canvas, Font *font, const StrBuf *text, int x, int y, u16 color, BOOL alignRight) {
    u32 width = GFL_FontGetBlockWidth(text, font, 0);

    GFL_TextRendererDrawToBitmapEx(canvas->bitmap, alignRight ? x - (int)width : x, y, text, font, color);
    return width;
}

void CGearCanvas_DrawImage(CGearCanvas *canvas, const void *tiles, u32 widthTiles, u32 heightTiles, int x, int y,
                           u32 row, HeapID heapId) {
    GFLBitmap *image = GFL_BitmapWrap((void *)tiles, widthTiles, heightTiles, CGEAR_TILE_SIZE, heapId);
    int left = x < 0 ? 0 : x / 8;
    int top = y < 0 ? 0 : y / 8;
    int right = (x + (int)widthTiles * 8 - 1) / 8;
    int bottom = (y + (int)heightTiles * 8 - 1) / 8;
    int i, j;

    GFL_BitmapCopyArea(image, canvas->bitmap, 0, 0, x, y, widthTiles * 8, heightTiles * 8, 0);
    GFL_BitmapFree(image);
    for (j = top; j <= bottom && j < canvas->height; j++) {
        for (i = left; i <= right && i < canvas->width; i++) {
            canvas->cellRows[j * canvas->width + i] = row;
        }
    }
}

// Not in Party's copy, which has no use for it (overlay 85 sets the C-Gear slot's top, and so the DS arena's start)
#ifndef CGEAR_PAGES_PARTY
void CGearCanvas_DrawPiece(CGearCanvas *canvas, const CGearArtPiece *piece, u32 srcX, u32 srcY, u32 width, u32 height,
                           int x, int y, u32 row, HeapID heapId) {
    u8 *tiles = GFL_HeapAllocate(HEAPID_TAIL(heapId), width * height * CGEAR_TILE_SIZE, FALSE,
                                 "paperwhite2_cgear_bars.c", __LINE__);
    u32 i, j;

    for (j = 0; j < height; j++) {
        for (i = 0; i < width; i++) {
            CGearCanvas_CopyCell(&tiles[(j * width + i) * CGEAR_TILE_SIZE], piece, srcX + i, srcY + j);
        }
    }
    CGearCanvas_DrawImage(canvas, tiles, width, height, x, y, row, heapId);
    GFL_HeapFree(tiles);
}
#endif

void CGearCanvas_Fill(CGearCanvas *canvas, int x, int y, u32 width, u32 height, u8 colour) {
    GFL_BitmapFillArea(canvas->bitmap, x, y, width, height, colour);
}

void CGearCanvas_PutCells(CGearCanvas *canvas) {
    u32 i, j;

    for (j = 0; j < canvas->height; j++) {
        for (i = 0; i < canvas->width; i++) {
            u32 index = j * canvas->width + i;

            GFL_BGSysSetScrTile(canvas->bg, canvas->x + i, canvas->y + j,
                                (canvas->firstChar + index) | canvas->cellRows[index] << SCREEN_PALETTE_SHIFT);
        }
    }
}

void CGearCanvas_SendTiles(CGearCanvas *canvas) {
    GFL_BGSysLoadChar(canvas->bg, GFL_BitmapGetPixelData(canvas->bitmap),
                      canvas->width * canvas->height * CGEAR_TILE_SIZE, canvas->firstChar);
}

void CGearCanvas_Flush(CGearCanvas *canvas) {
    CGearCanvas_SendTiles(canvas);
    CGearCanvas_PutCells(canvas);
}

// ------------------------------------------------------------------------------------------------ The bars

void CGearBars_GetConditions(GameData *gameData, u8 *season, u8 *period, u8 *weatherGroup) {
    u32 weather = GetNowWeather(gameData);
    u32 i;

    *season = GameData_GetSeason(gameData);
    *period = GetRealTimeDayPeriod(*season);
    *weatherGroup = WEATHER_GROUP_CLEAR;
    for (i = 0; i < WEATHER_GROUP_COUNT; i++) {
        if (sWeatherGroupWeathers[i] & WEATHER_BIT(weather)) {
            *weatherGroup = i;
            break;
        }
    }
}

// The status icons as OBJs: the type icons' cells, each OBJ's characters a slot of the icons' and its palette row
// the icon's
static void CGearBars_CreateIconActors(CGearBars *bars) {
    ArcTool *arc = GFL_ArcSysCreateFileHandle(ARCID_APP_MENU_COMMON, bars->heapId);
    ClActorSetup setup;
    u32 i;

    bars->iconCells = ClActSys_LoadCellAnims(arc, AppMenuCommon_GetTypeIconCellFile(TYPE_ICON_MAPPING_32K),
                                             AppMenuCommon_GetTypeIconAnimFile(TYPE_ICON_MAPPING_32K), bars->heapId);
    GFL_ArcToolFree(arc);
    bars->iconChars = ClActSys_AllocChars(STATUS_ICON_COUNT * AREA_ICON_SIZE, CLACT_VRAM_SUB, bars->heapId);
    MI_CpuFill8(&setup, 0, sizeof(ClActorSetup));
    for (i = 0; i < STATUS_ICON_COUNT; i++) {
        NNSG2dImageProxy proxy;

        setup.x = sStatusIconX[i] + CGEAR_ICON_OBJ_LEFT;
        setup.y = STATUS_ICON_Y + TYPE_ICON_CELL_TOP;
        bars->iconActors[i] = ClActor_Create(bars->setup.unit, bars->iconChars, bars->setup.palette, bars->iconCells,
                                             &setup, CLACT_SURFACE_SUB, bars->heapId);
        ClActSys_GetCharProxy(bars->iconChars, &proxy);
        proxy.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] += i * AREA_ICON_SIZE;
        ClActor_SetImageProxy(bars->iconActors[i], &proxy);
        ClActor_SetVisible(bars->iconActors[i], FALSE);
    }
}

// The status icons shown, on a canvas of the status bar's icons' cells, in the Area sheet's rows from
// CGEAR_ROW_STATUS_ICONS (the DexNav's, and the loading screen's on every page)
static void CGearBars_DrawIcons(CGearBars *bars, CGearCanvas *canvas) {
    const u8 *rows = &bars->iconHeader[AREA_ICON_ROWS_OFFSET];
    u32 i;

    CGearCanvas_Clear(canvas);
    for (i = 0; i < STATUS_ICON_COUNT; i++) {
        CGearCanvas_DrawImage(canvas, bars->iconTiles[i], AREA_ICON_WIDTH, AREA_ICON_HEIGHT,
                              sStatusIconX[i] - ICON_CANVAS_X * 8, STATUS_ICON_Y,
                              CGEAR_ROW_STATUS_ICONS + rows[bars->shownIcons[i]], bars->heapId);
    }
}

// Shows the season, time of day and weather icons that changed
static void CGearBars_UpdateIcons(CGearBars *bars, GameData *gameData, BOOL force) {
    const u8 *rows = &bars->iconHeader[AREA_ICON_ROWS_OFFSET];
    u8 values[STATUS_ICON_COUNT];
    u8 icons[STATUS_ICON_COUNT];
    BOOL changed = FALSE;
    u32 i;

    CGearBars_GetConditions(gameData, &values[0], &values[1], &values[2]);
    icons[0] = AREA_ICON_SEASONS + values[0];
    icons[1] = AREA_ICON_PERIODS + values[1];
    icons[2] = AREA_ICON_WEATHERS + values[2];
    for (i = 0; i < STATUS_ICON_COUNT; i++) {
        if (!force && icons[i] == bars->shownIcons[i]) {
            continue;
        }
        changed = TRUE;
        bars->shownIcons[i] = icons[i];
        GFL_ArcSysReadRange(bars->iconTiles[i], ARCID_POKEDEX_GRA, AREA_ICONS_FILE,
                            AREA_ICON_TILES_OFFSET + icons[i] * AREA_ICON_SIZE, AREA_ICON_SIZE);
        if (bars->setup.iconsOnObj) {
            NNSG2dImagePaletteProxy proxy;

            ClActSys_WriteCharData(bars->iconChars, bars->iconTiles[i], AREA_ICON_SIZE, i * AREA_ICON_SIZE,
                                   CLACT_VRAM_SUB);
            ClActor_GetPlttProxy(bars->iconActors[i], &proxy);
            proxy.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] =
                (bars->setup.iconRow + rows[icons[i]]) * CGEAR_PALETTE_SIZE;
            ClActor_SetPlttProxy(bars->iconActors[i], &proxy);
            ClActor_SetPalette(bars->iconActors[i], 0, TRUE);
            ClActor_SetVisible(bars->iconActors[i], TRUE);
        }
    }
    if (changed && !bars->setup.iconsOnObj) {
        CGearBars_DrawIcons(bars, &bars->icons);
        CGearCanvas_Flush(&bars->icons);
        CGearScreens_Queue(CGEAR_BG_BEZEL);
    }
}

// The status bar's settings (CGEAR_STATUS_BAR_*), which Home's edit mode toggles
static u32 CGearBars_GetStyle(CGearBars *bars) {
    return CGearSettings_GetFromGameData(bars->setup.gameData)->statusBar;
}

// The battery under the date, on its canvas (sBatteryDots' number of dots, out of three), the group centred on
// middle, lit in the letters' colour
static void CGearBars_DrawBattery(CGearCanvas *dateCanvas, u32 dots, u32 middle, u32 lit) {
    u32 count = OS_IsRunOnTwl() ? BATTERY_DOTS : BATTERY_BARS;
    u32 width = (BATTERY_WIDTH + BATTERY_GAP) / count - BATTERY_GAP;
    u32 shown = dots * count / BATTERY_DOTS;
    u32 x = middle - BATTERY_WIDTH / 2;
    u32 i;

    for (i = 0; i < count; i++) {
        u32 colour = BATTERY_EMPTY;

        if (i < shown) {
            colour = lit;
        } else if (dots == 0 && i == 0) {
            colour = BATTERY_WARNING;
        }
        CGearCanvas_Fill(dateCanvas, x + i * (width + BATTERY_GAP), BATTERY_Y, width, BATTERY_HEIGHT, colour);
    }
}

// The time and the date on their canvases (the bars' own, or the loading screen's for the next page), as the settings
// say: 24 hours (0:00 to 23:59) or 12 (1:00 to 12:59), the hour unpadded in both, centred in the time's slot, the
// letters white or in the theme's highlight
static void CGearBars_PrintClock(CGearBars *bars, CGearCanvas *timeCanvas, CGearCanvas *dateCanvas, const RTCDate *date,
                                 const RTCTime *time) {
    u32 style = CGearBars_GetStyle(bars);
    u16 color = (style & CGEAR_STATUS_BAR_HIGHLIGHT) ? STATUS_TEXT_HIGHLIGHT_COLOR : STATUS_TEXT_COLOR;
    u32 hour = time->hour;

    CGearCanvas_Clear(timeCanvas);
    if (style & CGEAR_STATUS_BAR_12_HOUR) {
        hour = (hour + HOURS_12 - 1) % HOURS_12 + 1;
    }
    WordSetNumber(bars->wordSet, 0, hour, 2, NUM_PAD_NONE, TRUE);
    WordSetNumber(bars->wordSet, 1, time->minute, 2, NUM_PAD_ZERO, TRUE);
    GFL_MsgDataLoadStrbuf(bars->msgData, Dexnav_Text_CGearTime, bars->format);
    GFL_WordSetFormatStrbuf(bars->wordSet, bars->text, bars->format);
    CGearCanvas_Print(timeCanvas, bars->font, bars->text,
                      (TIME_TEXT_X * 2 + TIME_SLOT_WIDTH - GFL_FontGetBlockWidth(bars->text, bars->font, 0)) / 2,
                      STATUS_TEXT_Y, color, FALSE);

    CGearCanvas_Clear(dateCanvas);
    GFL_MsgDataLoadStrbuf(bars->msgData, sMonthNames[(date->month + 11) % 12], bars->format);
    GFL_WordSetSetStrbuf(bars->wordSet, 0, bars->format, 0, TRUE, 0);
    WordSetNumber(bars->wordSet, 1, date->day, 2, NUM_PAD_NONE, TRUE);
    GFL_MsgDataLoadStrbuf(bars->msgData, Dexnav_Text_CGearDate, bars->format);
    GFL_WordSetFormatStrbuf(bars->wordSet, bars->text, bars->format);
    CGearCanvas_Print(dateCanvas, bars->font, bars->text, DATE_TEXT_X, STATUS_TEXT_Y, color, FALSE);
    CGearBars_DrawBattery(dateCanvas, bars->shownBattery,
                          DATE_TEXT_X + GFL_FontGetBlockWidth(bars->text, bars->font, 0) / 2,
                          (style & CGEAR_STATUS_BAR_HIGHLIGHT) ? CGEAR_THEME_FIRST : CGEAR_TEXT_LETTER);
}

// The time's and the date's canvases over a piece of art, from firstChar
static void CGearBars_InitClock(CGearCanvas *timeCanvas, CGearCanvas *dateCanvas, const CGearArtPiece *art,
                                u32 firstChar, HeapID heapId) {
    CGearCanvas_Init(timeCanvas, CGEAR_BG_ART, TIME_CANVAS_X, CLOCK_CANVAS_Y, TIME_CANVAS_WIDTH, CLOCK_CANVAS_HEIGHT,
                     firstChar, CGEAR_ROW_ART, heapId);
    CGearCanvas_SetArt(timeCanvas, art, TIME_CANVAS_X, CLOCK_CANVAS_Y, CGEAR_ROW_ART);
    CGearCanvas_Init(dateCanvas, CGEAR_BG_ART, DATE_CANVAS_X, CLOCK_CANVAS_Y, DATE_CANVAS_WIDTH, CLOCK_CANVAS_HEIGHT,
                     firstChar + TIME_CANVAS_WIDTH * CLOCK_CANVAS_HEIGHT, CGEAR_ROW_ART, heapId);
    CGearCanvas_SetArt(dateCanvas, art, DATE_CANVAS_X, CLOCK_CANVAS_Y, CGEAR_ROW_ART);
}

// The status icons' canvas on the bezel's BG, from firstChar
static void CGearBars_InitIcons(CGearCanvas *canvas, u32 firstChar, HeapID heapId) {
    CGearCanvas_Init(canvas, CGEAR_BG_BEZEL, ICON_CANVAS_X, CGEAR_STATUS_BAR_Y, ICON_CANVAS_WIDTH, CGEAR_BAR_HEIGHT,
                     firstChar, CGEAR_ROW_STATUS_ICONS, heapId);
}

CGearBars *CGearBars_Create(const CGearBarsSetup *setup, HeapID heapId) {
    CGearBars *bars = GFL_HeapAllocate(heapId, sizeof(CGearBars), TRUE, "paperwhite2_cgear_bars.c", __LINE__);

    bars->setup = *setup;
    bars->heapId = heapId;
    bars->font = GFL_FontCreateWithMaps(ARCID_FONT, CGEAR_FONT_FILE, setup->font, heapId);
    bars->msgData = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_DEXNAV, heapId);
    bars->wordSet = GFL_WordSetSystemCreate(BARS_WORDS, BARS_WORD_LENGTH, heapId);
    bars->format = GFL_StrBufCreate(64, heapId);
    bars->text = GFL_StrBufCreate(64, heapId);
    MI_CpuFill8(bars->shownIcons, 0xff, sizeof(bars->shownIcons));
    bars->shownMinute = 0xff;
    bars->shownDay = 0xff;

    // The time's and the date's canvases over the art
    CGearBars_InitClock(&bars->time, &bars->date, setup->art, setup->firstChar, heapId);

    // The icons: their rows' colours, and their OBJs or canvas
    GFL_ArcSysReadRange(bars->iconHeader, ARCID_POKEDEX_GRA, AREA_ICONS_FILE, 0, AREA_ICON_TILES_OFFSET);
    if (setup->iconsOnObj) {
        DC_FlushRange(bars->iconHeader, AREA_ICON_ROWS_OFFSET);
        GXS_LoadOBJPltt(bars->iconHeader, setup->iconRow * CGEAR_PALETTE_SIZE, AREA_ICON_ROWS_OFFSET);
        CGearBars_CreateIconActors(bars);
    } else {
        GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, bars->iconHeader, AREA_ICON_ROWS_OFFSET,
                                  CGEAR_ROW_STATUS_ICONS * CGEAR_PALETTE_SIZE);
        CGearBars_InitIcons(&bars->icons, setup->iconFirstChar, heapId);
    }
    CGearBars_Update(bars);
    return bars;
}

void CGearBars_Free(CGearBars *bars) {
    u32 i;

    if (bars->setup.iconsOnObj) {
        for (i = 0; i < STATUS_ICON_COUNT; i++) {
            ClActor_Delete(bars->iconActors[i]);
        }
        ClActSys_FreeChars(bars->iconChars);
        ClActSys_FreeCellAnims(bars->iconCells);
    } else {
        CGearCanvas_Free(&bars->icons);
    }
    CGearCanvas_Free(&bars->date);
    CGearCanvas_Free(&bars->time);
    GFL_StrBufFree(bars->text);
    GFL_StrBufFree(bars->format);
    GFL_WordSetSystemFree(bars->wordSet);
    GFL_MsgDataFree(bars->msgData);
    GFL_FontFreeWithMaps(bars->font);
    GFL_HeapFree(bars);
}

Font *CGearBars_GetFont(CGearBars *bars) {
    return bars->font;
}

void CGearBars_Update(CGearBars *bars) {
    RTCDate date;
    RTCTime time;
    u32 style = CGearBars_GetStyle(bars);
    u32 battery = sBatteryDots[GCTX_HIDGetBatteryLevel()];

    RTC_GetCachedDateTime(&date, &time);
    if (time.minute != bars->shownMinute || date.day != bars->shownDay || style != bars->shownStyle ||
        battery != bars->shownBattery) {
        bars->shownMinute = time.minute;
        bars->shownDay = date.day;
        bars->shownStyle = style;
        bars->shownBattery = battery;
        CGearBars_PrintClock(bars, &bars->time, &bars->date, &date, &time);
        CGearCanvas_Flush(&bars->time);
        CGearCanvas_Flush(&bars->date);
        CGearScreens_Queue(CGEAR_BG_ART);
    }
    CGearBars_UpdateIcons(bars, bars->setup.gameData, bars->shownIcons[0] == 0xff);
}

int CGearBars_GetTouchedPage(void) {
    int tab = GFL_HIDGetTouchPressedRect(sTabRects);

    if (tab == TOUCH_RECT_NONE) {
        return -1;
    }
    return sTabPages[tab];
}

int CGearBars_GetKeyedPage(u32 page, BOOL focused) {
    u32 keys = GCTX_HIDGetPressedKeys() & (PAD_BUTTON_L | PAD_BUTTON_R);
    u32 tab = 0;

    if (focused && page != CGEAR_PAGE_HOME && (GCTX_HIDGetPressedKeys() & PAD_BUTTON_START)) {
        return CGEAR_PAGE_HOME;
    }

    while (tab < CGEAR_TAB_COUNT - 1 && sTabPages[tab] != page) {
        tab++;
    }
    if (keys == PAD_BUTTON_L) {
        return sTabPages[tab != 0 ? tab - 1 : CGEAR_TAB_COUNT - 1];
    }
    if (keys == PAD_BUTTON_R) {
        return sTabPages[tab != CGEAR_TAB_COUNT - 1 ? tab + 1 : 0];
    }
    return -1;
}

// ------------------------------------------------------------------------------------------------ The berry page's
// bars

void CGearBars_PutClock(CGearBars *bars) {
    CGearCanvas_PutCells(&bars->time);
    CGearCanvas_PutCells(&bars->date);
}

void CGearBars_InitIconCanvas(CGearBars *bars, CGearCanvas *canvas, HeapID heapId) {
    CGearBars_InitIcons(canvas, CGEAR_SWAP_ICONS_FIRST_CHAR, heapId);
    CGearBars_DrawIcons(bars, canvas);
    CGearCanvas_PutCells(canvas);
}

const u16 *CGearBars_GetIconColours(CGearBars *bars) {
    return (const u16 *)bars->iconHeader;
}

void CGearBars_Redraw(CGearBars *bars) {
    MI_CpuFill8(bars->shownIcons, 0xff, sizeof(bars->shownIcons));
    bars->shownMinute = 0xff;
}

// ------------------------------------------------------------------------------------------------ Changing pages

// A canvas's characters, in the VBlank (the canvas's pixels flushed from the cache)
static void CGearSwap_LoadCanvas(CGearCanvas *canvas) {
    GXS_LoadBG0Char(GFL_BitmapGetPixelData(canvas->bitmap), canvas->firstChar * CGEAR_TILE_SIZE,
                    canvas->width * canvas->height * CGEAR_TILE_SIZE);
}

// Shows the loading screen and the next page's art with the status bar's time, date and icons, in one VBlank: their
// characters and colours, the screens, and only the bezel's and the art's BGs
static void CGearSwap_VBlank(TCB *tcb, void *data) {
    CGearSwap *swap = data;

    if (swap->shown) {
        return;
    }
    if (swap->loadingTileCount > 1) {
        GXS_LoadBG0Char(swap->loadingTiles + CGEAR_TILE_SIZE, CGEAR_LOADING_FIRST_CHAR * CGEAR_TILE_SIZE,
                        (swap->loadingTileCount - 1) * CGEAR_TILE_SIZE);
    }
    if (swap->artTileCount > 1) {
        GXS_LoadBG0Char(swap->artTiles + CGEAR_TILE_SIZE, swap->artFirstChar * CGEAR_TILE_SIZE,
                        (swap->artTileCount - 1) * CGEAR_TILE_SIZE);
    }
    GXS_LoadBGPltt(swap->artColours, CGEAR_ROW_ART * CGEAR_PALETTE_SIZE, swap->artPalettes * CGEAR_PALETTE_SIZE);
    GXS_LoadBGPltt(swap->loadingColours, CGEAR_ROW_LOADING * CGEAR_PALETTE_SIZE,
                   swap->loadingPalettes * CGEAR_PALETTE_SIZE);
    CGearSwap_LoadCanvas(&swap->time);
    CGearSwap_LoadCanvas(&swap->date);
    CGearSwap_LoadCanvas(&swap->icons);
    GXS_LoadBGPltt(swap->iconColours, CGEAR_ROW_STATUS_ICONS * CGEAR_PALETTE_SIZE, sizeof(swap->iconColours));
    // The whole mask: what the system keeps of it can be out of date (the field clears it without the register)
    GFL_BGSysSetEnabledBGsB(GX_PLANEMASK_BG0 | GX_PLANEMASK_BG2);
    G2S_BlendNone();
    GFL_BGSysSetBGPriority(CGEAR_BG_ART, CGEAR_ART_PRIORITY);
    // The screens follow in this VBlank (GFL_BGSysUpdate, after the VBlank's tasks)
    GFL_BGSysQueueScrLoad(CGEAR_BG_BEZEL);
    GFL_BGSysQueueScrLoad(CGEAR_BG_ART);
    swap->shown = TRUE;
}

CGearSwap *CGearSwap_Create(ArcTool *arc, u32 nextPage, const u16 *bezelColours, CGearBars *bars, HeapID heapId) {
    CGearSwap *swap = GFL_HeapAllocate(heapId, sizeof(CGearSwap), TRUE, "paperwhite2_cgear_bars.c", __LINE__);
    u32 artPiece = CGearArt_GetPagePiece(nextPage);
    u16 theme[CGEAR_THEME_COUNT];
    CGearArtPiece *piece;
    const u16 *map;
    u16 *screen;
    u16 *artScreen;
    u16 entry;
    u32 i;
    RTCDate date;
    RTCTime time;

    // Paper White 2: the two pieces are read whole one at a time, at the heap's tail, and freed once their colours and
    // maps are used: only their tiles stay for the VBlank, read again at the end. Both kept whole, with the page left
    // still up, they took the touch screen's heap down to 3.1 KB free from Home to Map (design/cgear.md, "The page
    // changes' heap")
    swap->artFirstChar = nextPage == CGEAR_PAGE_HOME ? CGEAR_HOME_ART_FIRST_CHAR : CGEAR_PAGE_ART_FIRST_CHAR;
    CGearTheme_Read(bezelColours, theme);

    // The bezel's BG: the bezel, and the loading screen in every cell the bezel leaves clear. The art's BG: the next
    // page's art, and the loading screen in the bezel's cells, under the bezel, so that it shows through the bezel's
    // clear pixels there too and nothing of the art does where the loading screen has a cell
    CGearArt_BufferBezel(arc, heapId);
    piece = CGearArt_Read(arc, artPiece, HEAPID_TAIL(heapId));
    swap->artTileCount = piece->tileCount;
    swap->artPalettes = piece->paletteCount;
    CGearArt_GetColours(piece, swap->artColours, theme);
    GFL_BGSysFillScrArea(CGEAR_BG_ART, 0, 0, 0, 32, 32, 0);
    CGearArt_Put(piece, CGEAR_BG_ART, swap->artFirstChar, CGEAR_ROW_ART, 0, 0, 0, 0, piece->width, piece->height);
    // The status bar's time and date drawn into the next page's art as the page draws them, in the change's
    // characters, which the next page draws the same (or Home leaves alone until it shows), so that they stay. Printed
    // here once: the canvases don't read the art again
    CGearBars_InitClock(&swap->time, &swap->date, piece, CGEAR_SWAP_CLOCK_FIRST_CHAR, heapId);
    RTC_GetCachedDateTime(&date, &time);
    CGearBars_PrintClock(bars, &swap->time, &swap->date, &date, &time);
    CGearCanvas_PutCells(&swap->time);
    CGearCanvas_PutCells(&swap->date);
    GFL_HeapFree(piece);

    piece = CGearArt_Read(arc, CGEAR_ART_LOADING, HEAPID_TAIL(heapId));
    swap->loadingTileCount = piece->tileCount;
    swap->loadingPalettes = piece->paletteCount;
    CGearArt_GetColours(piece, swap->loadingColours, theme);
    screen = GFL_BGSysIsScrHeapExists(CGEAR_BG_BEZEL);
    artScreen = GFL_BGSysIsScrHeapExists(CGEAR_BG_ART);
    map = CGearArt_GetMap(piece);
    for (i = 0; i < piece->width * piece->height; i++) {
        if ((map[i] & SCREEN_TILE) == 0) {
            continue;
        }
        entry = ((map[i] & SCREEN_TILE) - 1 + CGEAR_LOADING_FIRST_CHAR) | (map[i] & SCREEN_FLIPS) |
                (CGEAR_ROW_LOADING + (map[i] >> SCREEN_PALETTE_SHIFT)) << SCREEN_PALETTE_SHIFT;
        if ((screen[i] & SCREEN_TILE) == 0) {
            screen[i] = entry;
        } else {
            artScreen[i] = entry;
        }
    }
    GFL_HeapFree(piece);

    // The status icons the page left shows, as the DexNav draws them, over the loading screen
    CGearBars_InitIconCanvas(bars, &swap->icons, heapId);
    MI_CpuCopy16(bars->iconHeader, swap->iconColours, sizeof(swap->iconColours));
    DC_FlushRange(GFL_BitmapGetPixelData(swap->time.bitmap), TIME_CANVAS_WIDTH * CLOCK_CANVAS_HEIGHT * CGEAR_TILE_SIZE);
    DC_FlushRange(GFL_BitmapGetPixelData(swap->date.bitmap), DATE_CANVAS_WIDTH * CLOCK_CANVAS_HEIGHT * CGEAR_TILE_SIZE);
    DC_FlushRange(GFL_BitmapGetPixelData(swap->icons.bitmap), ICON_CANVAS_WIDTH * CGEAR_BAR_HEIGHT * CGEAR_TILE_SIZE);

    // A piece's tiles are its end
    swap->loadingTiles = CGearArt_ReadEnd(arc, CGEAR_ART_LOADING, swap->loadingTileCount * CGEAR_TILE_SIZE, heapId);
    swap->artTiles = CGearArt_ReadEnd(arc, artPiece, swap->artTileCount * CGEAR_TILE_SIZE, heapId);
    DC_FlushRange(swap->artColours,
                  sizeof(swap->artColours) + sizeof(swap->loadingColours) + sizeof(swap->iconColours));
    swap->tcb = GFL_VBlankTCBAdd(CGearSwap_VBlank, swap, 0);
    return swap;
}

BOOL CGearSwap_IsShown(CGearSwap *swap) {
    return swap->shown;
}

void CGearSwap_Free(CGearSwap *swap) {
    GFL_TCBRemove(swap->tcb);
    CGearCanvas_Free(&swap->icons);
    CGearCanvas_Free(&swap->date);
    CGearCanvas_Free(&swap->time);
    GFL_HeapFree(swap->artTiles);
    GFL_HeapFree(swap->loadingTiles);
    GFL_HeapFree(swap);
}
