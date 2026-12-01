#include "types.h"
#include "constants/arc.h"
#include "constants/text_banks.h"
#include "gfl/arc.h"
#include "gfl/bg_sys.h"
#include "gfl/bmp.h"
#include "gfl/clact.h"
#include "gfl/heap.h"
#include "gfl/msg.h"
#include "gfl/rtc_cache.h"
#include "gfl/str.h"
#include "gfl/touchpanel.h"
#include "nitro/gx.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nitro/rtc.h"
#include "paperwhite2/cgear_bars.h"
#include "paperwhite2/weather_groups.h"
#include "system/app_menu_common.h"
#include "system/game_data.h"
#include "system/gf_font.h"
#include "system/printsys.h"
#include "system/rtc.h"
#include "system/str_tool.h"
#include "system/wordset.h"
#include "text/system/dexnav.h"

// Paper White 2: the C-Gear's art, canvases and bars, which every page shows. See include/paperwhite2/cgear_bars.h

// The art member's header: its magic, version and piece count, then each piece's offset
#define ART_HEADER_SIZE 8
#define PIECE_HEADER_SIZE (4 + 16 * 2)

#define SCREEN_FLIPS 0xc00
#define SCREEN_TILE 0x3ff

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

// The status bar's three icons: the season, the time of day and the weather, at their top left corners (pixels)
#define STATUS_ICON_COUNT 3
static const u8 sStatusIconX[STATUS_ICON_COUNT] = { 80, 113, 146 };
#define STATUS_ICON_Y 4
// The icons' canvas on the pages, columns 10 to 22 of the bar
#define ICON_CANVAS_X 10
#define ICON_CANVAS_WIDTH 13
// The type icons' cells for the sub engine's 32 KB 1D mapping: a 32 by 16 OBJ CGEAR_ICON_OBJ_LEFT left of its actor
// and 8 above it
#define TYPE_ICON_MAPPING_32K 0
#define TYPE_ICON_CELL_TOP 8

// The time and the date: their canvases over the status bar's art (columns), and the text's place in them (pixels;
// its box from y 7, the small font CGEAR_FONT_DROP lower)
#define TIME_CANVAS_X 4
#define TIME_CANVAS_WIDTH 6
#define TIME_TEXT_X 8
#define DATE_CANVAS_X 23
#define DATE_CANVAS_WIDTH 6
#define DATE_TEXT_X 6
#define STATUS_TEXT_Y (7 + CGEAR_FONT_DROP)
#define STATUS_TEXT_COLOR PRINT_COLOR(CGEAR_TEXT_LETTER, CGEAR_TEXT_SHADOW, 0)
// The words the time and the date fill in
#define BARS_WORDS 2
#define BARS_WORD_LENGTH 16

// The tab bar's tabs, their columns, the last one's end the next's start; and their touch areas
static const u8 sTabColumns[CGEAR_TAB_COUNT + 1] = { 2, 9, 16, 23, 30 };
// clang-format off
static const TouchRect sTabRects[] = {
    { 168, 191, 16, 71 }, { 168, 191, 72, 127 }, { 168, 191, 128, 183 }, { 168, 191, 184, 239 },
    { TOUCH_RECT_END, 0, 0, 0 },
};
// clang-format on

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
};

// ------------------------------------------------------------------------------------------------ The art

void *CGearArt_Load(ArcTool *arc, HeapID heapId) {
    return GFL_ArcToolReadHeapNew(arc, CGEAR_ART_MEMBER, heapId);
}

const CGearArtPiece *CGearArt_GetPiece(const void *art, u32 piece) {
    const u32 *offsets = (const u32 *)((const u8 *)art + ART_HEADER_SIZE);

    return (const CGearArtPiece *)((const u8 *)art + offsets[piece]);
}

// A piece's tile 1, after its map
static const u8 *CGearArt_GetTiles(const CGearArtPiece *piece) {
    u32 offset = (PIECE_HEADER_SIZE + piece->width * piece->height * 2 + 3) & ~3;

    return (const u8 *)piece + offset + CGEAR_TILE_SIZE;
}

void CGearArt_LoadTiles(const void *art, u32 piece, u8 bg, u32 firstChar) {
    const CGearArtPiece *data = CGearArt_GetPiece(art, piece);

    if (data->tileCount != 0) {
        GFL_BGSysLoadChar(bg, CGearArt_GetTiles(data), data->tileCount * CGEAR_TILE_SIZE, firstChar);
    }
}

void CGearArt_LoadPalette(const void *art, u32 piece, u8 bg, u32 row) {
    GFL_BGSysUploadStdPalette(bg, CGearArt_GetPiece(art, piece)->colours, CGEAR_PALETTE_SIZE, row * CGEAR_PALETTE_SIZE);
}

void CGearArt_Put(const void *art, u32 piece, u8 bg, u32 firstChar, u32 row, u32 x, u32 y, u32 srcX, u32 srcY,
                  u32 width, u32 height) {
    const CGearArtPiece *data = CGearArt_GetPiece(art, piece);
    u32 i, j;

    for (j = 0; j < height; j++) {
        for (i = 0; i < width; i++) {
            u16 cell = data->map[(srcY + j) * data->width + srcX + i];

            if ((cell & SCREEN_TILE) != 0) {
                GFL_BGSysSetScrTile(bg, x + i, y + j,
                                    ((cell & SCREEN_TILE) - 1 + firstChar) | (cell & SCREEN_FLIPS) | row << 12);
            }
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

void CGearCanvas_SetArt(CGearCanvas *canvas, const void *art, u32 piece, u32 artX, u32 artY, u32 row) {
    canvas->art = art;
    canvas->artPiece = piece;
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

// A piece's cell into a tile of a bitmap's pixels, blank where the piece is clear
static void CGearCanvas_CopyCell(u8 *dest, const CGearArtPiece *piece, u32 x, u32 y) {
    u16 cell = piece->map[y * piece->width + x];

    if ((cell & SCREEN_TILE) == 0) {
        MI_CpuFill8(dest, 0, CGEAR_TILE_SIZE);
    } else {
        CGearCanvas_CopyTile(dest, CGearArt_GetTiles(piece) + ((cell & SCREEN_TILE) - 1) * CGEAR_TILE_SIZE, cell);
    }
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
            CGearCanvas_CopyCell(&pixels[(j * canvas->width + i) * CGEAR_TILE_SIZE],
                                 CGearArt_GetPiece(canvas->art, canvas->artPiece), canvas->artX + i, canvas->artY + j);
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

void CGearCanvas_DrawPiece(CGearCanvas *canvas, u32 piece, u32 srcX, u32 srcY, u32 width, u32 height, int x, int y,
                           u32 row, HeapID heapId) {
    const CGearArtPiece *data = CGearArt_GetPiece(canvas->art, piece);
    u8 *tiles = GFL_HeapAllocate(heapId, width * height * CGEAR_TILE_SIZE, FALSE, "paperwhite2_cgear_bars.c", __LINE__);
    u32 i, j;

    for (j = 0; j < height; j++) {
        for (i = 0; i < width; i++) {
            CGearCanvas_CopyCell(&tiles[(j * width + i) * CGEAR_TILE_SIZE], data, srcX + i, srcY + j);
        }
    }
    CGearCanvas_DrawImage(canvas, tiles, width, height, x, y, row, heapId);
    GFL_HeapFree(tiles);
}

void CGearCanvas_Fill(CGearCanvas *canvas, int x, int y, u32 width, u32 height, u8 colour) {
    GFL_BitmapFillArea(canvas->bitmap, x, y, width, height, colour);
}

void CGearCanvas_Flush(CGearCanvas *canvas) {
    u32 i, j;

    GFL_BGSysLoadChar(canvas->bg, GFL_BitmapGetPixelData(canvas->bitmap),
                      canvas->width * canvas->height * CGEAR_TILE_SIZE, canvas->firstChar);
    for (j = 0; j < canvas->height; j++) {
        for (i = 0; i < canvas->width; i++) {
            u32 index = j * canvas->width + i;

            GFL_BGSysSetScrTile(canvas->bg, canvas->x + i, canvas->y + j,
                                (canvas->firstChar + index) | canvas->cellRows[index] << 12);
        }
    }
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

// The tab bar with the page's tab lit: each tab's columns from the art's bottom half where it is the page's
static void CGearBars_PutTabs(CGearBars *bars) {
    const CGearBarsSetup *setup = &bars->setup;
    u32 tab;

    CGearArt_Put(setup->art, CGEAR_ART_TAB_BAR, setup->bg, setup->firstChar + CGEAR_BARS_CHARS_MAX / 2, setup->tabRow,
                 0, CGEAR_TAB_BAR_Y, 0, 0, 32, CGEAR_BAR_HEIGHT);
    for (tab = 0; tab < CGEAR_TAB_COUNT; tab++) {
        const CGearArtPiece *piece = CGearArt_GetPiece(setup->art, CGEAR_ART_TAB_BAR);
        u32 x, y;

        if (tab != setup->page) {
            continue;
        }
        for (y = 0; y < CGEAR_BAR_HEIGHT; y++) {
            for (x = sTabColumns[tab]; x < sTabColumns[tab + 1]; x++) {
                u16 cell = piece->map[(CGEAR_BAR_HEIGHT + y) * piece->width + x];

                if ((cell & SCREEN_TILE) != 0) {
                    GFL_BGSysSetScrTile(setup->bg, x, CGEAR_TAB_BAR_Y + y,
                                        ((cell & SCREEN_TILE) - 1 + setup->firstChar + CGEAR_BARS_CHARS_MAX / 2) |
                                            (cell & SCREEN_FLIPS) | setup->tabRow << 12);
                }
            }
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
        CGearCanvas_Clear(&bars->icons);
        for (i = 0; i < STATUS_ICON_COUNT; i++) {
            CGearCanvas_DrawImage(&bars->icons, bars->iconTiles[i], AREA_ICON_WIDTH, AREA_ICON_HEIGHT,
                                  sStatusIconX[i] - ICON_CANVAS_X * 8, STATUS_ICON_Y,
                                  bars->setup.iconRow + rows[icons[i]], bars->heapId);
        }
        CGearCanvas_Flush(&bars->icons);
        GFL_BGSysQueueScrLoad(bars->setup.iconBg);
    }
}

static void CGearBars_DrawClock(CGearBars *bars, const RTCDate *date, const RTCTime *time) {
    CGearCanvas_Clear(&bars->time);
    WordSetNumber(bars->wordSet, 0, time->hour, 2, NUM_PAD_ZERO, TRUE);
    WordSetNumber(bars->wordSet, 1, time->minute, 2, NUM_PAD_ZERO, TRUE);
    GFL_MsgDataLoadStrbuf(bars->msgData, Dexnav_Text_CGearTime, bars->format);
    GFL_WordSetFormatStrbuf(bars->wordSet, bars->text, bars->format);
    CGearCanvas_Print(&bars->time, bars->font, bars->text, TIME_TEXT_X, STATUS_TEXT_Y, STATUS_TEXT_COLOR, FALSE);
    CGearCanvas_Flush(&bars->time);

    CGearCanvas_Clear(&bars->date);
    GFL_MsgDataLoadStrbuf(bars->msgData, sMonthNames[(date->month + 11) % 12], bars->format);
    GFL_WordSetSetStrbuf(bars->wordSet, 0, bars->format, 0, TRUE, 0);
    WordSetNumber(bars->wordSet, 1, date->day, 2, NUM_PAD_NONE, TRUE);
    GFL_MsgDataLoadStrbuf(bars->msgData, Dexnav_Text_CGearDate, bars->format);
    GFL_WordSetFormatStrbuf(bars->wordSet, bars->text, bars->format);
    CGearCanvas_Print(&bars->date, bars->font, bars->text, DATE_TEXT_X, STATUS_TEXT_Y, STATUS_TEXT_COLOR, FALSE);
    CGearCanvas_Flush(&bars->date);
}

CGearBars *CGearBars_Create(const CGearBarsSetup *setup, HeapID heapId) {
    CGearBars *bars = GFL_HeapAllocate(heapId, sizeof(CGearBars), TRUE, "paperwhite2_cgear_bars.c", __LINE__);
    u32 iconChar;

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

    // The art: the status bar's tiles first, then the time's and the date's canvases over it, and the tab bar's tiles
    // from the second half
    CGearArt_LoadTiles(setup->art, CGEAR_ART_STATUS_BAR, setup->bg, setup->firstChar);
    CGearArt_LoadPalette(setup->art, CGEAR_ART_STATUS_BAR, setup->bg, setup->statusRow);
    CGearArt_Put(setup->art, CGEAR_ART_STATUS_BAR, setup->bg, setup->firstChar, setup->statusRow, 0, CGEAR_STATUS_BAR_Y,
                 0, 0, 32, CGEAR_BAR_HEIGHT);
    iconChar = setup->firstChar + CGearArt_GetPiece(setup->art, CGEAR_ART_STATUS_BAR)->tileCount;
    CGearCanvas_Init(&bars->time, setup->bg, TIME_CANVAS_X, CGEAR_STATUS_BAR_Y, TIME_CANVAS_WIDTH, CGEAR_BAR_HEIGHT,
                     iconChar, setup->statusRow, heapId);
    CGearCanvas_SetArt(&bars->time, setup->art, CGEAR_ART_STATUS_BAR, TIME_CANVAS_X, 0, setup->statusRow);
    iconChar += TIME_CANVAS_WIDTH * CGEAR_BAR_HEIGHT;
    CGearCanvas_Init(&bars->date, setup->bg, DATE_CANVAS_X, CGEAR_STATUS_BAR_Y, DATE_CANVAS_WIDTH, CGEAR_BAR_HEIGHT,
                     iconChar, setup->statusRow, heapId);
    CGearCanvas_SetArt(&bars->date, setup->art, CGEAR_ART_STATUS_BAR, DATE_CANVAS_X, 0, setup->statusRow);
    CGearArt_LoadTiles(setup->art, CGEAR_ART_TAB_BAR, setup->bg, setup->firstChar + CGEAR_BARS_CHARS_MAX / 2);
    CGearArt_LoadPalette(setup->art, CGEAR_ART_TAB_BAR, setup->bg, setup->tabRow);
    CGearBars_PutTabs(bars);

    // The icons: their rows' colours, and their OBJs or canvas
    GFL_ArcSysReadRange(bars->iconHeader, ARCID_POKEDEX_GRA, AREA_ICONS_FILE, 0, AREA_ICON_TILES_OFFSET);
    if (setup->iconsOnObj) {
        DC_FlushRange(bars->iconHeader, AREA_ICON_ROWS_OFFSET);
        GXS_LoadOBJPltt(bars->iconHeader, setup->iconRow * CGEAR_PALETTE_SIZE, AREA_ICON_ROWS_OFFSET);
        CGearBars_CreateIconActors(bars);
    } else {
        GFL_BGSysUploadStdPalette(setup->iconBg, bars->iconHeader, AREA_ICON_ROWS_OFFSET,
                                  setup->iconRow * CGEAR_PALETTE_SIZE);
        CGearCanvas_Init(&bars->icons, setup->iconBg, ICON_CANVAS_X, CGEAR_STATUS_BAR_Y, ICON_CANVAS_WIDTH,
                         CGEAR_BAR_HEIGHT, setup->iconFirstChar, setup->iconRow, heapId);
    }
    CGearBars_Update(bars);
    GFL_BGSysLoadScr(setup->bg);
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

    RTC_GetCachedDateTime(&date, &time);
    if (time.minute != bars->shownMinute || date.day != bars->shownDay) {
        bars->shownMinute = time.minute;
        bars->shownDay = date.day;
        CGearBars_DrawClock(bars, &date, &time);
        GFL_BGSysQueueScrLoad(bars->setup.bg);
    }
    CGearBars_UpdateIcons(bars, bars->setup.gameData, bars->shownIcons[0] == 0xff);
}

int CGearBars_GetTouchedTab(void) {
    int tab = GFL_HIDGetTouchPressedRect(sTabRects);

    if (tab == TOUCH_RECT_NONE || tab >= CGEAR_PAGE_COUNT) {
        return -1;
    }
    return tab;
}
