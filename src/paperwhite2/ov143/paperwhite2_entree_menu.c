#include "types.h"
#include "app/monolith/monolith_tool.h"
#include "constants/arc.h"
#include "constants/sound.h"
#include "gfl/arc.h"
#include "gfl/arc_util.h"
#include "gfl/bg_sys.h"
#include "gfl/bmp.h"
#include "gfl/bmpwin.h"
#include "gfl/gx_layers.h"
#include "gfl/heap.h"
#include "gfl/key.h"
#include "gfl/msg.h"
#include "gfl/proc.h"
#include "gfl/sound.h"
#include "gfl/std.h"
#include "gfl/str.h"
#include "gfl/touchpanel.h"
#include "gfl/ui.h"
#include "nitro/gx.h"
#include "paperwhite2/entralink_progress.h"
#include "paperwhite2/entralink_records_config.h"
#include "paperwhite2/entralink_run_config.h"
#include "paperwhite2/entree_menu.h"
#include "system/app_menu_common.h"
#include "system/bmp_winframe.h"
#include "system/palanm.h"
#include "system/printsys.h"
#include "system/wordset.h"
#include "text/system/btl_main_title.h"

// Paper White 2: the Entree's menu (include/paperwhite2/entree_menu.h): the Status screen on top, the menu, and the
// pages of rows (the Status's milestones, the Records) on the bottom screen. The screens follow the monolith's own
// (src/ov143/monolith_status.c, monolith_top.c and monolith_record.c), with their backgrounds and actors

// ---- Shared ---------------------------------------------------------------------------------------------------------

// The text's longest line, and a number's most digits
#define TEXT_LENGTH 128
#define NUMBER_DIGITS 6

// A message of the monolith's bank, with the monolith's words in it, into dest
static void Entree_Format(MonolithWork *wk, u32 msgId, StrBuf *dest) {
    StrBuf *raw = GFL_MsgDataLoadStrbufNew(wk->msgMonolith, msgId);

    GFL_WordSetFormatStrbuf(wk->wordSet, dest, raw);
    GFL_StrBufFree(raw);
}

static void Entree_SetNumber(MonolithWork *wk, u32 word, u32 number) {
    WordSetNumber(wk->wordSet, word, number, NUMBER_DIGITS, 0, TRUE);
}

// A new string of a message with the words in it
static StrBuf *Entree_FormatNew(MonolithWork *wk, u32 msgId) {
    StrBuf *str = GFL_StrBufCreate(TEXT_LENGTH, HEAPID_MONOLITH);

    Entree_Format(wk, msgId, str);
    return str;
}

// Prints a message into a window at a place
static void Entree_Print(MonolithWork *wk, PrintWindow *print, u32 msgId, u16 x, u16 y) {
    StrBuf *str = Entree_FormatNew(wk, msgId);

    PrintWindow_PrintNoColor(print, wk->printQueue, x, y, str, wk->font);
    GFL_StrBufFree(str);
}

// Creates a window of the text BG and its print, as the monolith's screens make theirs
static BmpWin *Entree_CreateWindow(u32 bg, u8 x, u8 y, u8 width, u8 height, PrintWindow *print) {
    BmpWin *window = BmpWin_CreateDynamic(bg, x, y, width, height, 13, TRUE);

    BmpWin_FlushChar(window);
    BmpWin_FlushMap(window);
    PrintWindow_Init(print, window);
    return window;
}

static void Entree_ClearWindow(BmpWin *window) {
    GFL_BitmapFill(BmpWin_GetBitmap(window), 0);
    BmpWin_FlushChar(window);
}

// Flushes the prints; returns whether all of them are printed
static BOOL Entree_FlushPrints(MonolithWork *wk, PrintWindow *prints, u32 count) {
    BOOL printed = TRUE;
    u32 i;

    for (i = 0; i < count; i++) {
        PrintWindow_Flush(&prints[i], wk->printQueue);
        if (PrintWindow_IsPrinted(&prints[i]) == FALSE) {
            printed = FALSE;
        }
    }
    return printed;
}

// ---- Changing screens -----------------------------------------------------------------------------------------------

// A screen's change fades it to black and back by the engine's master brightness, a step a VBlank: a screen's art
// takes several frames to load and its sheet, maps and palette land on different frames, mid-scan, so a screen shown
// while it loads shows the old maps over the new sheet in the wrong colors (entree-art.md, "Changing screens")
#define FADE_COVERED (-16)
#define FADE_STEP 4

enum {
    FADE_TOP,
    FADE_BOTTOM,
    FADE_SCREENS,
};

// Each screen's brightness now and the one it fades to
static s8 sFadeLevels[FADE_SCREENS];
static s8 sFadeTargets[FADE_SCREENS];

void Entree_CoverAll(void) {
    u32 i;

    for (i = 0; i < FADE_SCREENS; i++) {
        sFadeLevels[i] = FADE_COVERED;
        sFadeTargets[i] = FADE_COVERED;
    }
}

void Entree_FadeVBlank(void) {
    u32 i;

    for (i = 0; i < FADE_SCREENS; i++) {
        if (sFadeLevels[i] == sFadeTargets[i]) {
            continue;
        }
        sFadeLevels[i] += sFadeTargets[i] < sFadeLevels[i] ? -FADE_STEP : FADE_STEP;
        if (i == FADE_TOP) {
            GX_SetMasterBrightness(sFadeLevels[i]);
        } else {
            GXS_SetMasterBrightness(sFadeLevels[i]);
        }
    }
}

BOOL Entree_Cover(BOOL top) {
    u32 screen = top ? FADE_TOP : FADE_BOTTOM;

    sFadeTargets[screen] = FADE_COVERED;
    return sFadeLevels[screen] == FADE_COVERED;
}

void Entree_Uncover(BOOL top) {
    sFadeTargets[top ? FADE_TOP : FADE_BOTTOM] = 0;
}

// Whether the Entree is closing (the monolith's own fade covers both screens then): its screens' art isn't put back
BOOL Entree_IsClosing(MonolithScreenParam *screen) {
    return screen->exiting == TRUE || screen->next == MONOLITH_SCREEN_EXIT;
}

// A top screen's end: at once when the Entree closes, else once its screen is covered
BOOL Entree_EndTop(MonolithScreenParam *screen) {
    if (Entree_IsClosing(screen)) {
        return TRUE;
    }
    return screen->endTop == TRUE && Entree_Cover(TRUE);
}

// ---- The backgrounds ------------------------------------------------------------------------------------------------

// Each screen's art, members of the monolith's archive that tools/paperwhite2/screen_art.py makes from the user's art
// (res/paperwhite2/art/targets.json's entree_*, docs/paperwhite2/design/entree-art.md): its palette, its sheet of
// characters, its backdrop's screen and its panels' (blended over the backdrop, monolith_main.c's blend), or
// ART_NO_PANELS. The backdrop and the panels share the sheet, as the monolith's own screens share theirs
#define ART_NO_PANELS 0xffff

typedef struct {
    u16 palette;
    u16 chars;
    u16 backdrop;
    u16 panels;
} EntreeArt;

static const EntreeArt sArts[ENTREE_ART_COUNT] = {
    { 20, 21, 22, 23 }, { 24, 25, 26, 27 }, { 28, 29, 30, 31 },
    { 32, 33, 34, 35 }, { 36, 37, 38, 39 }, { 40, 41, 42, ART_NO_PANELS },
};

// The monolith's own, which the art takes the place of while it shows (Monolith_LoadBGGraphics): the sheets, the
// palettes and the backdrops of the main and sub BGs
#define MONOLITH_MAIN_CHARS 17
#define MONOLITH_SUB_CHARS 16
#define MONOLITH_MAIN_PALETTE 18
#define MONOLITH_SUB_PALETTE 19
#define MONOLITH_MAIN_BACKDROP 11
#define MONOLITH_SUB_BACKDROP 4

// The BGs of the panels, under the text's (BG 0 and 4), and the touch bar's palette row (Monolith_LoadBGGraphics)
#define ART_MAIN_PANELS_BG 2
#define ART_SUB_PANELS_BG 6
#define TOUCH_BAR_PALETTE 12

// The palette rows the art may use from the first, the art's targets' rows: on top the Status's rank bar takes the
// next and the font 13; on the touch screen the page arrows take the next, the touch bar 12 and the font 13
#define ART_MAIN_ROWS 12
#define ART_SUB_ROWS 11

#define COLOR_BYTES 2
#define ROW_COLORS 16
#define CHAR_BYTES 0x20

static BOOL Entree_IsArtOnTop(u32 art) {
    return art == ENTREE_ART_STATUS_TOP || art == ENTREE_ART_LIST_TOP;
}

// Rows of a palette file of the monolith's archive from its row srcRow to the BG palette's row dstRow, in VRAM now and
// in the fade's buffer, which goes to VRAM every frame
static void Entree_LoadPaletteRows(MonolithWork *wk, BOOL top, u32 fileId, u32 srcRow, u32 dstRow, u32 rows) {
    GFL_G2DIOLoadArcNCLR(wk->arc, fileId, top ? PALTYPE_MAIN_BG : PALTYPE_SUB_BG, srcRow * ROW_COLORS * COLOR_BYTES,
                         dstRow * ROW_COLORS * COLOR_BYTES, rows * ROW_COLORS * COLOR_BYTES, HEAPID_MONOLITH);
    PaletteFade_LoadArcNCLREx(wk->fade, wk->arc, fileId, HEAPID_MONOLITH,
                              top ? PALFADE_BUFFER_MAIN_BG : PALFADE_BUFFER_SUB_BG, rows * ROW_COLORS * COLOR_BYTES,
                              dstRow * ROW_COLORS, srcRow * ROW_COLORS);
}

// The touch bar on the sub backdrop's last rows, as Monolith_LoadBGGraphics draws it, over a backdrop just loaded
static void Entree_LoadTouchBar(MonolithWork *wk) {
    ArcTool *menuArc = GFL_ArcSysCreateFileHandle(ARCID_APP_MENU_COMMON, HEAPID_MONOLITH);

    AppMenuCommon_LoadBarScreen(menuArc, MONOLITH_BG_SUB, HEAPID_MONOLITH, wk->barChar, TOUCH_BAR_PALETTE);
    GFL_ArcToolFree(menuArc);
}

u32 Entree_ShowArt(MonolithWork *wk, u32 art) {
    const EntreeArt *entry = &sArts[art];
    BOOL top = Entree_IsArtOnTop(art);
    u32 backdropBg = top ? MONOLITH_BG_MAIN : MONOLITH_BG_SUB;
    // The sheet over the monolith's, from its first character: the panels' BG shares the backdrop's characters
    u32 size = GFL_BGSysLoadArcNCGRStatic(wk->arc, entry->chars, backdropBg, 0, 0, FALSE, HEAPID_MONOLITH);

    loadBGScrToVramByFileNoReserveNegAlign(wk->arc, entry->backdrop, backdropBg, 0, 0, FALSE, HEAPID_MONOLITH);
    if (top == FALSE) {
        Entree_LoadTouchBar(wk);
    }
    GFL_BGSysLoadScr(backdropBg);
    if (entry->panels != ART_NO_PANELS) {
        loadBGScrToVramByFileNoReserveNegAlign(wk->arc, entry->panels, top ? ART_MAIN_PANELS_BG : ART_SUB_PANELS_BG, 0,
                                               0, FALSE, HEAPID_MONOLITH);
    }
    Entree_LoadPaletteRows(wk, top, entry->palette, 0, 0, top ? ART_MAIN_ROWS : ART_SUB_ROWS);
    return size;
}

// The monolith's sheet, backdrop and palette back: on the touch screen only the characters the art took, before the
// touch bar's; the rows after the art's too (the rank bar's or the arrows')
void Entree_HideArt(MonolithWork *wk, u32 art, u32 charsSize) {
    if (Entree_IsArtOnTop(art)) {
        GFL_BGSysLoadArcNCGRStatic(wk->arc, MONOLITH_MAIN_CHARS, MONOLITH_BG_MAIN, 0, 0, TRUE, HEAPID_MONOLITH);
        loadBGScrToVramByFileNoReserveNegAlign(wk->arc, MONOLITH_MAIN_BACKDROP, MONOLITH_BG_MAIN, 0, 0, TRUE,
                                               HEAPID_MONOLITH);
        GFL_BGSysLoadScr(MONOLITH_BG_MAIN);
        Entree_LoadPaletteRows(wk, TRUE, MONOLITH_MAIN_PALETTE, 0, 0, ART_MAIN_ROWS + 1);
    } else {
        GFL_BGSysLoadArcNCGRStatic(wk->arc, MONOLITH_SUB_CHARS, MONOLITH_BG_SUB, 0, charsSize, TRUE, HEAPID_MONOLITH);
        loadBGScrToVramByFileNoReserveNegAlign(wk->arc, MONOLITH_SUB_BACKDROP, MONOLITH_BG_SUB, 0, 0, TRUE,
                                               HEAPID_MONOLITH);
        Entree_LoadTouchBar(wk);
        GFL_BGSysLoadScr(MONOLITH_BG_SUB);
        Entree_LoadPaletteRows(wk, FALSE, MONOLITH_SUB_PALETTE, 0, 0, ART_SUB_ROWS + 1);
    }
}

// ---- The Status screen, on top --------------------------------------------------------------------------------------

// The BGs of the text and of the art's panels (ENTREE_ART_STATUS_TOP)
#define STATUS_BG_TEXT 0
#define STATUS_BG 2

// The title, the White Tree's rank and progress, and the Black Tree's
enum {
    STATUS_WINDOW_TITLE,
    STATUS_WINDOW_WHITE,
    STATUS_WINDOW_WHITE_PROGRESS,
    STATUS_WINDOW_BLACK,
    STATUS_WINDOW_BLACK_PROGRESS,
    STATUS_WINDOW_COUNT,
};

// The bar of the White rank against the Black: its row of the background, its width in pixels and tiles, and the
// characters of a tile of the Black part (STATUS_BAR_FULL) to an empty one in the monolith's sheet, in its palette's
// row 1 (monolith_tool.c's). The art takes the sheet and the row's place, so the bar's characters are loaded after
// the art's at most STATUS_BAR_CHARS (its target's max_tiles) and its colors in the row after the art's
#define STATUS_BAR_ROW 20
#define STATUS_BAR_WIDTH 240
#define STATUS_BAR_TILES 30
#define STATUS_BAR_FULL 1
#define STATUS_BAR_EMPTY 9
#define STATUS_BAR_SOURCE_ROW 1
#define STATUS_BAR_CHARS 1015
#define STATUS_BAR_CHAR_COUNT (STATUS_BAR_EMPTY - STATUS_BAR_FULL + 1)
#define STATUS_BAR_PALETTE (ART_MAIN_ROWS << 12)

typedef struct {
    BmpWin *windows[STATUS_WINDOW_COUNT];
    PrintWindow prints[STATUS_WINDOW_COUNT];
    // The art's characters' size, for Entree_HideArt
    u32 artSize;
} EntreeStatusWork;

static const BGSetup sStatusBGSetups[2] = {
    { 0, 0, 0x800, 0, BGRES_256x256, GX_BG_COLORMODE_16, GX_BG_SCRBASE(0x1000), GX_BG_CHARBASE(0x0c000), 0x8000,
      GX_BG_EXTPLTT_01, 2, GX_BG_AREAOVER_XLU, FALSE },
    { 0, 0, 0x800, 0, BGRES_256x256, GX_BG_COLORMODE_16, GX_BG_SCRBASE(0x2000), GX_BG_CHARBASE(0x04000), 0x8000,
      GX_BG_EXTPLTT_01, 3, GX_BG_AREAOVER_XLU, FALSE },
};

// The bar, as MonolithTool_DrawLevelBar draws the pass powers' levels: the Black part from the left, an even bar at
// equal ranks
static void EntreeStatus_DrawBar(u32 white, u32 black) {
    u16 screen[STATUS_BAR_TILES];
    int blackWidth;
    int i;

    if (white == black) {
        blackWidth = STATUS_BAR_WIDTH / 2;
    } else {
        blackWidth = STATUS_BAR_WIDTH * black / (white + black);
    }
    for (i = 0; i < STATUS_BAR_TILES; i++) {
        if (blackWidth >= 8) {
            screen[i] = STATUS_BAR_CHARS | STATUS_BAR_PALETTE;
            blackWidth -= 8;
        } else {
            screen[i] = (STATUS_BAR_CHARS + STATUS_BAR_EMPTY - STATUS_BAR_FULL - blackWidth) | STATUS_BAR_PALETTE;
            blackWidth = 0;
        }
    }
    GFL_BGSysLoadScrAreaAll(STATUS_BG, screen, 1, STATUS_BAR_ROW, STATUS_BAR_TILES, 1);
}

// The bar's characters from the monolith's sheet after the art's, and its colors in the row after the art's
static void EntreeStatus_LoadBar(MonolithWork *wk) {
    NNSG2dCharacterData *chars;
    void *file = GFL_G2DIOReadBGNCGRArc(wk->arc, MONOLITH_MAIN_CHARS, TRUE, &chars, HEAPID_MONOLITH);

    GFL_BGSysLoadChar(STATUS_BG, (const u8 *)chars->pRawData + STATUS_BAR_FULL * CHAR_BYTES,
                      STATUS_BAR_CHAR_COUNT * CHAR_BYTES, STATUS_BAR_CHARS);
    GFL_HeapFree(file);
    Entree_LoadPaletteRows(wk, TRUE, MONOLITH_MAIN_PALETTE, STATUS_BAR_SOURCE_ROW, ART_MAIN_ROWS, 1);
}

static void EntreeStatus_Draw(MonolithScreenParam *screen, MonolithWork *wk, EntreeStatusWork *sw) {
    EntralinkProgress *progress = Entree_GetProgress(screen);
    u32 white = EntralinkRanks_GetWhite(progress);
    u32 black = EntralinkRanks_GetBlack(progress);
    u32 next = EntralinkRanks_GetNextBlack(progress);

    Entree_Print(wk, &sw->prints[STATUS_WINDOW_TITLE], BtlMainTitle_Text_Entree, 0, 4);
    Entree_SetNumber(wk, 0, white);
    Entree_SetNumber(wk, 1, EntralinkRanks_GetWhiteMax());
    Entree_Print(wk, &sw->prints[STATUS_WINDOW_WHITE], BtlMainTitle_Text_EntreeWhiteRank, 0, 0);
    Entree_Print(wk, &sw->prints[STATUS_WINDOW_WHITE_PROGRESS], BtlMainTitle_Text_EntreeWhiteProgress, 8, 0);
    Entree_SetNumber(wk, 0, black);
    Entree_SetNumber(wk, 1, EntralinkRanks_GetBlackMax());
    Entree_Print(wk, &sw->prints[STATUS_WINDOW_BLACK], BtlMainTitle_Text_EntreeBlackRank, 0, 0);
    Entree_SetNumber(wk, 0, progress->records.shardsEarned);
    Entree_SetNumber(wk, 1, next);
    Entree_Print(wk, &sw->prints[STATUS_WINDOW_BLACK_PROGRESS],
                 next != 0 ? BtlMainTitle_Text_EntreeBlackProgress : BtlMainTitle_Text_EntreeBlackHighest, 8, 0);
    EntreeStatus_DrawBar(white, black);
}

static BOOL EntreeStatus_Init(GameProc *proc, u32 *state, void *param, void *work) {
    MonolithScreenParam *screen = param;
    EntreeStatusWork *sw;

    switch (*state) {
    case 0:
        sw = GFL_ProcInitSubsystem(proc, sizeof(EntreeStatusWork), HEAPID_MONOLITH);
        MI_CpuFill8(sw, 0, sizeof(EntreeStatusWork));
        GFL_BGSysCreateBG(STATUS_BG_TEXT, &sStatusBGSetups[0], BGMODE_TEXT);
        GFL_BGSysCreateBG(STATUS_BG, &sStatusBGSetups[1], BGMODE_TEXT);
        GFL_BGSysFillScrArea(STATUS_BG_TEXT, 0, 0, 0, 32, 32, 17);
        GFL_BGSysFillScrArea(STATUS_BG, 0, 0, 0, 32, 32, 17);
        sw->artSize = Entree_ShowArt(screen->work, ENTREE_ART_STATUS_TOP);
        EntreeStatus_LoadBar(screen->work);
        sw->windows[STATUS_WINDOW_TITLE] =
            Entree_CreateWindow(STATUS_BG_TEXT, 2, 0, 30, 3, &sw->prints[STATUS_WINDOW_TITLE]);
        sw->windows[STATUS_WINDOW_WHITE] =
            Entree_CreateWindow(STATUS_BG_TEXT, 2, 8, 30, 2, &sw->prints[STATUS_WINDOW_WHITE]);
        sw->windows[STATUS_WINDOW_WHITE_PROGRESS] =
            Entree_CreateWindow(STATUS_BG_TEXT, 2, 10, 30, 2, &sw->prints[STATUS_WINDOW_WHITE_PROGRESS]);
        sw->windows[STATUS_WINDOW_BLACK] =
            Entree_CreateWindow(STATUS_BG_TEXT, 2, 12, 30, 2, &sw->prints[STATUS_WINDOW_BLACK]);
        sw->windows[STATUS_WINDOW_BLACK_PROGRESS] =
            Entree_CreateWindow(STATUS_BG_TEXT, 2, 14, 30, 2, &sw->prints[STATUS_WINDOW_BLACK_PROGRESS]);
        EntreeStatus_Draw(screen, screen->work, sw);
        GFL_BGSysLoadScr(STATUS_BG);
        GFL_BGSysLoadScr(STATUS_BG_TEXT);
        (*state)++;
        break;
    case 1:
        sw = work;
        if (Entree_FlushPrints(screen->work, sw->prints, STATUS_WINDOW_COUNT)) {
            GFL_BGSysSetBGEnabled(STATUS_BG_TEXT, TRUE);
            GFL_BGSysSetBGEnabled(STATUS_BG, TRUE);
            GFL_BGSysSetBGEnabledA(GX_PLANEMASK_OBJ, TRUE);
            Entree_Uncover(TRUE);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static BOOL EntreeStatus_Main(GameProc *proc, u32 *state, void *param, void *work) {
    MonolithScreenParam *screen = param;
    EntreeStatusWork *sw = work;

    Entree_FlushPrints(screen->work, sw->prints, STATUS_WINDOW_COUNT);
    return Entree_EndTop(screen);
}

static BOOL EntreeStatus_Exit(GameProc *proc, u32 *state, void *param, void *work) {
    MonolithScreenParam *screen = param;
    EntreeStatusWork *sw = work;
    int i;

    if (PrintQueue_IsEmpty(screen->work->printQueue) == FALSE) {
        return FALSE;
    }
    if (!Entree_IsClosing(screen)) {
        Entree_HideArt(screen->work, ENTREE_ART_STATUS_TOP, sw->artSize);
    }
    GFL_BGSysSetEnabledBGsA(GX_PLANEMASK_BG3);
    for (i = 0; i < STATUS_WINDOW_COUNT; i++) {
        BmpWin_Free(sw->windows[i]);
    }
    GFL_BGSysSetBGEnabled(STATUS_BG_TEXT, FALSE);
    GFL_BGSysSetBGEnabled(STATUS_BG, FALSE);
    GFL_BGSysReleaseBG(STATUS_BG_TEXT);
    GFL_BGSysReleaseBG(STATUS_BG);
    GFL_ProcReleaseSubsystem(proc);
    return TRUE;
}

const GameProcFunctions ENTREE_STATUS_PROC_FUNCTIONS = { EntreeStatus_Init, EntreeStatus_Main, EntreeStatus_Exit };

// ---- The menu, on the bottom screen ---------------------------------------------------------------------------------

// The panel whose palette marks the cursor's item, and the return button's place after the items
#define MENU_PANEL 3
#define MENU_RETURN ENTREE_ITEM_COUNT

// The items' rows: two columns, and Exit alone in the last row's middle
#define MENU_COLUMNS 2
#define MENU_LAST_ROW_FIRST ENTREE_ITEM_EXIT

// The color of the items' text (monolith_top.c's for an item that can be picked)
#define MENU_TEXT_COLOR 0x3c40

enum {
    MENU_SEQ_INPUT,
    MENU_SEQ_PICKED,
    MENU_SEQ_WAIT,
    // The next screen is set (the top screen ends too where it changes); the menu ends once its screen is covered
    MENU_SEQ_COVER,
};

typedef struct {
    MonolithTextActor texts[ENTREE_ITEM_COUNT];
    MonolithReturnButton returnButton;
    s8 cursor;
    // The item picked, or MENU_RETURN
    s8 picked;
    // Set while the player uses the touch screen, so that the next key press only shows the cursor
    u8 touching;
    // The art's characters' size, for Entree_HideArt
    u32 artSize;
} EntreeMenuWork;

// An item: its frame's center and its text
typedef struct {
    s16 x;
    s16 y;
    u16 msgId;
} EntreeMenuItem;

static const EntreeMenuItem sMenuItems[ENTREE_ITEM_COUNT] = {
    { 66, 28, BtlMainTitle_Text_EntreeStatus },     { 190, 28, BtlMainTitle_Text_EntreeRecords },
    { 66, 60, BtlMainTitle_Text_EntreeNightmares }, { 190, 60, BtlMainTitle_Text_EntreeBosses },
    { 66, 92, BtlMainTitle_Text_EntreeSpecial },    { 190, 92, BtlMainTitle_Text_EntreeCatchable },
    { 66, 124, BtlMainTitle_Text_EntreeBuffs },     { 190, 124, BtlMainTitle_Text_EntreeHallOfFame },
    { 128, 156, BtlMainTitle_Text_EntreeExit },
};

// The items' frames (a narrow frame is 112 pixels wide, 16 high), then the return button
static const TouchRect sMenuTouchRects[] = {
    { 20, 36, 10, 122 },   { 20, 36, 134, 246 },   { 52, 68, 10, 122 },         { 52, 68, 134, 246 },
    { 84, 100, 10, 122 },  { 84, 100, 134, 246 },  { 116, 132, 10, 122 },       { 116, 132, 134, 246 },
    { 148, 164, 72, 184 }, { 172, 188, 232, 248 }, { TOUCH_RECT_END, 0, 0, 0 },
};

// The screen each item leads to
static u32 EntreeMenu_GetScreen(u32 item) {
    switch (item) {
    case ENTREE_ITEM_STATUS:
    case ENTREE_ITEM_RECORDS:
        return ENTREE_SCREEN_PAGES;
    case ENTREE_ITEM_EXIT:
    case MENU_RETURN:
        return MONOLITH_SCREEN_EXIT;
    }
    return ENTREE_SCREEN_LIST;
}

static void EntreeMenu_ShowCursor(MonolithScreenParam *screen, EntreeMenuWork *mw) {
    MonolithTool_SetTextCursor(screen, mw->texts, ENTREE_ITEM_COUNT, mw->cursor, MENU_PANEL);
    GFL_SndSEPlay(SEQ_SE_SELECT1);
}

// The cursor's item after a key: up and down by rows (into and out of Exit's row), left and right within a row
static s8 EntreeMenu_Move(s8 cursor, u32 typed) {
    if (typed & PAD_KEY_DOWN) {
        if (cursor == ENTREE_ITEM_EXIT) {
            return 0;
        }
        cursor += MENU_COLUMNS;
        return cursor > MENU_LAST_ROW_FIRST ? MENU_LAST_ROW_FIRST : cursor;
    }
    if (typed & PAD_KEY_UP) {
        if (cursor == ENTREE_ITEM_EXIT) {
            return MENU_LAST_ROW_FIRST - MENU_COLUMNS;
        }
        return cursor < MENU_COLUMNS ? ENTREE_ITEM_EXIT : cursor - MENU_COLUMNS;
    }
    if ((typed & (PAD_KEY_LEFT | PAD_KEY_RIGHT)) && cursor != ENTREE_ITEM_EXIT) {
        return cursor ^ 1;
    }
    return cursor;
}

// Returns whether an item or the return button was picked
static BOOL EntreeMenu_Input(MonolithScreenParam *screen, EntreeMenuWork *mw) {
    int hit = GFL_HIDGetTouchPressedRect(sMenuTouchRects);
    u32 typed;
    u32 pressed;
    s8 cursor;

    if (hit != TOUCH_RECT_NONE) {
        GCTX_HIDSetUsingTouch(TRUE);
        mw->touching = FALSE;
        if (hit != MENU_RETURN) {
            mw->cursor = hit;
        }
        mw->picked = hit;
        return TRUE;
    }
    typed = GCTX_HIDGetTypedKeys();
    pressed = GCTX_HIDGetPressedKeys();
    if (pressed != 0 && mw->touching == TRUE) {
        GCTX_HIDSetUsingTouch(FALSE);
        mw->touching = FALSE;
        EntreeMenu_ShowCursor(screen, mw);
    } else if (pressed & PAD_BUTTON_A) {
        mw->picked = mw->cursor;
        return TRUE;
    } else if (pressed & PAD_BUTTON_B) {
        mw->picked = MENU_RETURN;
        return TRUE;
    } else {
        cursor = EntreeMenu_Move(mw->cursor, typed);
        if (cursor != mw->cursor) {
            mw->cursor = cursor;
            EntreeMenu_ShowCursor(screen, mw);
        }
    }
    return FALSE;
}

static BOOL EntreeMenu_Init(GameProc *proc, u32 *state, void *param, void *work) {
    MonolithScreenParam *screen = param;
    EntreeMenuWork *mw = GFL_ProcInitSubsystem(proc, sizeof(EntreeMenuWork), HEAPID_MONOLITH);
    int i;

    MI_CpuFill8(mw, 0, sizeof(EntreeMenuWork));
    mw->cursor = screen->state->menuCursor;
    if (mw->cursor < 0 || mw->cursor >= ENTREE_ITEM_COUNT) {
        mw->cursor = ENTREE_ITEM_STATUS;
    }
    MonolithTool_InitPanels(screen);
    mw->artSize = Entree_ShowArt(screen->work, ENTREE_ART_MENU);
    for (i = 0; i < ENTREE_ITEM_COUNT; i++) {
        MonolithTool_CreateTextCentered(screen->work, &mw->texts[i], 1, MONOLITH_TEXT_NARROW, sMenuItems[i].x,
                                        sMenuItems[i].y, sMenuItems[i].msgId, NULL, MENU_TEXT_COLOR);
    }
    if (GCTX_HIDIsUsingTouch() == FALSE) {
        MonolithTool_SetTextCursor(screen, mw->texts, ENTREE_ITEM_COUNT, mw->cursor, MENU_PANEL);
    } else {
        mw->touching = TRUE;
    }
    MonolithTool_CreateReturnButton(screen->work, &mw->returnButton);
    GFL_BGSysSetBGEnabledB(GX_PLANEMASK_OBJ, TRUE);
    Entree_Uncover(FALSE);
    return TRUE;
}

static BOOL EntreeMenu_Main(GameProc *proc, u32 *state, void *param, void *work) {
    MonolithScreenParam *screen = param;
    EntreeMenuWork *mw = work;
    int i;

    MonolithTool_UpdatePanel(screen, MENU_PANEL);
    for (i = 0; i < ENTREE_ITEM_COUNT; i++) {
        MonolithTool_UpdateText(screen->work, &mw->texts[i]);
    }
    MonolithTool_UpdateReturnButton(&mw->returnButton);
    if (screen->exiting == TRUE) {
        return TRUE;
    }
    switch (*state) {
    case MENU_SEQ_INPUT:
        if (EntreeMenu_Input(screen, mw) == TRUE) {
            (*state)++;
        }
        break;
    case MENU_SEQ_PICKED:
        if (mw->picked != MENU_RETURN) {
            MonolithTool_SetTextPicked(screen, mw->texts, ENTREE_ITEM_COUNT, mw->cursor, MENU_PANEL);
            GFL_SndSEPlay(mw->picked == ENTREE_ITEM_EXIT ? SEQ_SE_CANCEL1 : SEQ_SE_DECIDE1);
        } else {
            MonolithTool_PressReturnButton(&mw->returnButton);
            GFL_SndSEPlay(SEQ_SE_CANCEL1);
        }
        (*state)++;
        break;
    case MENU_SEQ_WAIT:
        if (mw->picked != MENU_RETURN ? MonolithTool_GetPanelMode(screen, MENU_PANEL) != PANEL_MODE_FLASH
                                      : MonolithTool_IsReturnButtonBlinking(&mw->returnButton) == FALSE) {
            screen->state->menuCursor = mw->cursor;
            screen->next = EntreeMenu_GetScreen(mw->picked);
            if (screen->next == MONOLITH_SCREEN_EXIT) {
                return TRUE;
            }
            (*state)++;
        }
        break;
    case MENU_SEQ_COVER:
        return Entree_Cover(FALSE);
    }
    return FALSE;
}

static BOOL EntreeMenu_Exit(GameProc *proc, u32 *state, void *param, void *work) {
    MonolithScreenParam *screen = param;
    EntreeMenuWork *mw = work;
    int i;

    if (PrintQueue_IsEmpty(screen->work->printQueue) == FALSE) {
        return FALSE;
    }
    if (!Entree_IsClosing(screen)) {
        Entree_HideArt(screen->work, ENTREE_ART_MENU, mw->artSize);
    }
    GFL_BGSysSetEnabledBGsB(GX_PLANEMASK_BG3);
    for (i = 0; i < ENTREE_ITEM_COUNT; i++) {
        MonolithTool_DeleteText(&mw->texts[i]);
    }
    MonolithTool_DeleteReturnButton(&mw->returnButton);
    GFL_ProcReleaseSubsystem(proc);
    return TRUE;
}

const GameProcFunctions ENTREE_MENU_PROC_FUNCTIONS = { EntreeMenu_Init, EntreeMenu_Main, EntreeMenu_Exit };

// ---- The pages of rows, on the bottom screen ------------------------------------------------------------------------

// The BGs of the text and of the art's panels (ENTREE_ART_STATUS or ENTREE_ART_RECORDS)
#define PAGES_BG_TEXT 4
#define PAGES_BG 6

// The title, the rows and the page number
enum {
    PAGES_WINDOW_TITLE,
    PAGES_WINDOW_ROWS,
    PAGES_WINDOW_PAGE,
    PAGES_WINDOW_COUNT,
};

// The rows a page shows (16 pixels each), the most rows, where the values end and how far a row's label is indented.
// The rows' window is 16 pixels in from both edges, so that the art has the same room on either side
#define PAGES_ROWS 8
#define PAGES_ROWS_MAX 24
#define PAGES_ROW_HEIGHT 16
#define PAGES_ROWS_X 2
#define PAGES_ROWS_WIDTH 28
#define PAGES_VALUE_RIGHT (PAGES_ROWS_WIDTH * 8)
#define PAGES_INDENT 8

// The title bar, 3 tiles high: the title from its left, and on its right the page number between the page arrows (2
// by 3 tiles each), each shown only where there is a page that way. The arrows are the art of
// res/paperwhite2/art/targets.json's entree_page_arrows: its palette, sheet and screen of 4 by 3 tiles, the left
// arrow's then the right one's, put on the text's BG in the palette row after the art's
#define PAGES_TITLE_WIDTH 20
#define PAGES_BAR_HEIGHT 3
#define PAGES_PAGE_X 24
#define PAGES_PAGE_WIDTH 4
#define PAGES_TEXT_Y 4
#define ARROWS_PALETTE 43
#define ARROWS_CHARS 44
#define ARROWS_SCREEN 45
#define ARROW_WIDTH 2
#define ARROWS_ACROSS (ARROW_WIDTH * 2)
#define ARROW_LEFT_X (PAGES_PAGE_X - ARROW_WIDTH)
#define ARROW_RIGHT_X (PAGES_PAGE_X + PAGES_PAGE_WIDTH)

enum {
    PAGES_SEQ_INPUT,
    PAGES_SEQ_RETURN,
    // Back to the menu once the screen is covered
    PAGES_SEQ_COVER,
};

// A row: its label and value (NULL: none), and whether the label is indented
typedef struct {
    StrBuf *label;
    StrBuf *value;
    BOOL indent;
} EntreePageRow;

typedef struct {
    BmpWin *windows[PAGES_WINDOW_COUNT];
    PrintWindow prints[PAGES_WINDOW_COUNT];
    MonolithReturnButton returnButton;
    EntreePageRow rows[PAGES_ROWS_MAX];
    u32 rowCount;
    u32 page;
    // ENTREE_ART_STATUS or ENTREE_ART_RECORDS, and its characters' size, for Entree_HideArt
    u32 art;
    u32 artSize;
    // The arrows' characters on the text's BG, and their map entries there (ARROWS_ACROSS by PAGES_BAR_HEIGHT)
    u32 arrowChars;
    u16 arrows[ARROWS_ACROSS * PAGES_BAR_HEIGHT];
} EntreePagesWork;

// The return button, then the page arrows
enum {
    PAGES_TOUCH_RETURN,
    PAGES_TOUCH_LEFT,
    PAGES_TOUCH_RIGHT,
};

static const TouchRect sPagesTouchRects[] = {
    { 172, 188, 232, 248 },
    { 0, PAGES_BAR_HEIGHT * 8 - 1, ARROW_LEFT_X * 8, (ARROW_LEFT_X + ARROW_WIDTH) * 8 - 1 },
    { 0, PAGES_BAR_HEIGHT * 8 - 1, ARROW_RIGHT_X * 8, (ARROW_RIGHT_X + ARROW_WIDTH) * 8 - 1 },
    { TOUCH_RECT_END, 0, 0, 0 },
};

static const BGSetup sPagesBGSetups[2] = {
    { 0, 0, 0x800, 0, BGRES_256x256, GX_BG_COLORMODE_16, GX_BG_SCRBASE(0x1000), GX_BG_CHARBASE(0x0c000), 0x8000,
      GX_BG_EXTPLTT_01, 2, GX_BG_AREAOVER_XLU, FALSE },
    { 0, 0, 0x800, 0, BGRES_256x256, GX_BG_COLORMODE_16, GX_BG_SCRBASE(0x2000), GX_BG_CHARBASE(0x04000), 0x8000,
      GX_BG_EXTPLTT_01, 3, GX_BG_AREAOVER_XLU, FALSE },
};

// The White Tree's milestones' labels, by ENTREE_MILESTONE_*
static const u16 sMilestoneMsgs[ENTREE_MILESTONE_COUNT] = {
    BtlMainTitle_Text_EntreeMilestoneBeatFinal, BtlMainTitle_Text_EntreeMilestoneCatchAll,
    BtlMainTitle_Text_EntreeMilestoneFillCodex, BtlMainTitle_Text_EntreeMilestoneShopCap,
    BtlMainTitle_Text_EntreeMilestoneAllRooms,
};

// Adds a row of a label message and a value message (or none, ENTREE_NO_VALUE) with the words set
#define ENTREE_NO_VALUE 0xffff

static void EntreePages_AddRow(MonolithWork *wk, EntreePagesWork *pw, u32 labelMsg, u32 valueMsg) {
    EntreePageRow *row;

    if (pw->rowCount >= PAGES_ROWS_MAX) {
        return;
    }
    row = &pw->rows[pw->rowCount++];
    row->value = valueMsg != ENTREE_NO_VALUE ? Entree_FormatNew(wk, valueMsg) : NULL;
    row->label = Entree_FormatNew(wk, labelMsg);
    row->indent = FALSE;
}

static void EntreePages_AddNumberRow(MonolithWork *wk, EntreePagesWork *pw, u32 labelMsg, u32 number) {
    Entree_SetNumber(wk, 0, number);
    EntreePages_AddRow(wk, pw, labelMsg, BtlMainTitle_Text_EntreeNumber);
}

// A number that 0 means none of: shown as "-"
static void EntreePages_AddNumberOrNoneRow(MonolithWork *wk, EntreePagesWork *pw, u32 labelMsg, u32 number) {
    if (number == 0) {
        EntreePages_AddRow(wk, pw, labelMsg, BtlMainTitle_Text_EntreeNotDone);
    } else {
        EntreePages_AddNumberRow(wk, pw, labelMsg, number);
    }
}

static void EntreePages_AddCountRow(MonolithWork *wk, EntreePagesWork *pw, u32 labelMsg, u32 count, u32 total) {
    Entree_SetNumber(wk, 0, count);
    Entree_SetNumber(wk, 1, total);
    EntreePages_AddRow(wk, pw, labelMsg, BtlMainTitle_Text_EntreeCount);
}

// A milestone's label, with its words: the final room's by the final room's Pokémon (rooms/'s, "Win a run" with none)
static u32 EntreePages_GetMilestoneMsg(MonolithWork *wk, u32 milestone) {
    u32 species;

    if (milestone != ENTREE_MILESTONE_BEAT_FINAL) {
        return sMilestoneMsgs[milestone];
    }
    species = Entree_GetFinalSpecies();
    if (species == 0) {
        return BtlMainTitle_Text_EntreeMilestoneWinRun;
    }
    WordSet_LoadSpeciesName(wk->wordSet, 0, species);
    return sMilestoneMsgs[milestone];
}

// The Status's rows: the White Tree's milestones that count, done or not, then the Black Tree's Shards
static void EntreePages_AddStatusRows(MonolithScreenParam *screen, MonolithWork *wk, EntreePagesWork *pw) {
    EntralinkProgress *progress = Entree_GetProgress(screen);
    u32 reached = EntralinkRanks_GetMilestones(progress);
    u32 next = EntralinkRanks_GetNextBlack(progress);
    u32 i;

    EntreePages_AddRow(wk, pw, BtlMainTitle_Text_EntreeWhiteHeading, ENTREE_NO_VALUE);
    for (i = 0; i < ENTREE_MILESTONE_COUNT; i++) {
        if (ENTRALINK_RECORDS_WHITE_MILESTONES & (1 << i)) {
            EntreePages_AddRow(wk, pw, EntreePages_GetMilestoneMsg(wk, i),
                               (reached & (1 << i)) ? BtlMainTitle_Text_EntreeDone : BtlMainTitle_Text_EntreeNotDone);
            pw->rows[pw->rowCount - 1].indent = TRUE;
        }
    }
    EntreePages_AddNumberRow(wk, pw, BtlMainTitle_Text_EntreeShardsEarned, progress->records.shardsEarned);
    if (next != 0) {
        EntreePages_AddNumberRow(wk, pw, BtlMainTitle_Text_EntreeNextRank, next);
    } else {
        EntreePages_AddRow(wk, pw, BtlMainTitle_Text_EntreeNextRank, BtlMainTitle_Text_EntreeHighest);
    }
}

// The rooms not yet discovered under the rooms discovered, by where they can come up and without naming them, so that
// the White Tree's all_rooms can be chased: a row for each round or pair of rounds, any round, and the final rooms
static void EntreePages_AddUndiscoveredRows(MonolithWork *wk, EntreePagesWork *pw, EntralinkProgress *progress) {
    u8 counts[ENTREE_ROUND_GROUPS];
    u32 anyRound = (1 << ENTRALINK_RUN_ROUND_COUNT) - 1;
    u32 rounds;
    u32 msg;
    u32 word;
    u32 i;

    Entree_CountUndiscovered(progress, counts);
    for (rounds = 1; rounds < ENTREE_ROUND_GROUPS; rounds++) {
        if (counts[rounds] == 0) {
            continue;
        }
        if (rounds == anyRound) {
            msg = BtlMainTitle_Text_EntreeUndiscoveredAnyRound;
        } else {
            // Its rounds in words 1 and 2: one round, or two (with three rounds, three are any round)
            msg = BtlMainTitle_Text_EntreeUndiscoveredRound;
            word = 1;
            for (i = 0; i < ENTRALINK_RUN_ROUND_COUNT; i++) {
                if (rounds & (1 << i)) {
                    Entree_SetNumber(wk, word, i + 1);
                    if (word == 2) {
                        msg = BtlMainTitle_Text_EntreeUndiscoveredRounds;
                    }
                    word++;
                }
            }
        }
        Entree_SetNumber(wk, 0, counts[rounds]);
        EntreePages_AddRow(wk, pw, msg, BtlMainTitle_Text_EntreeNumber);
        pw->rows[pw->rowCount - 1].indent = TRUE;
    }
    if (counts[0] != 0) {
        Entree_SetNumber(wk, 0, counts[0]);
        EntreePages_AddRow(wk, pw, BtlMainTitle_Text_EntreeUndiscoveredFinal, BtlMainTitle_Text_EntreeNumber);
        pw->rows[pw->rowCount - 1].indent = TRUE;
    }
}

// The Records' rows
static void EntreePages_AddRecordRows(MonolithScreenParam *screen, MonolithWork *wk, EntreePagesWork *pw) {
    EntralinkProgress *progress = Entree_GetProgress(screen);
    const EntralinkRecords *records = &progress->records;
    u32 rooms = Entree_GetRoomCount();

    if (records->deepestPlace != 0) {
        Entree_SetNumber(wk, 0, records->deepestRound);
        Entree_SetNumber(wk, 1, records->deepestPlace);
        EntreePages_AddRow(wk, pw, BtlMainTitle_Text_EntreeDeepest, BtlMainTitle_Text_EntreeDeepestValue);
    } else {
        EntreePages_AddRow(wk, pw, BtlMainTitle_Text_EntreeDeepest, BtlMainTitle_Text_EntreeNotDone);
    }
    EntreePages_AddNumberRow(wk, pw, BtlMainTitle_Text_EntreeRunsStarted, records->runsStarted);
    EntreePages_AddNumberRow(wk, pw, BtlMainTitle_Text_EntreeWins, progress->runsCompleted);
    if (Entree_GetHighestTierBeaten(progress) >= 0) {
        Entree_SetTierWord(wk->wordSet, 0, Entree_GetHighestTierBeaten(progress));
        EntreePages_AddRow(wk, pw, BtlMainTitle_Text_EntreeBestTier, BtlMainTitle_Text_EntreeNumber);
    } else {
        EntreePages_AddRow(wk, pw, BtlMainTitle_Text_EntreeBestTier, BtlMainTitle_Text_EntreeNotDone);
    }
    EntreePages_AddNumberRow(wk, pw, BtlMainTitle_Text_EntreeStreak, records->winStreak);
    EntreePages_AddNumberRow(wk, pw, BtlMainTitle_Text_EntreeBestStreak, records->bestWinStreak);
    EntreePages_AddNumberRow(wk, pw, BtlMainTitle_Text_EntreeShardsEarned, records->shardsEarned);
    EntreePages_AddNumberOrNoneRow(wk, pw, BtlMainTitle_Text_EntreeBestHit, records->bestHit.damage);
    if (records->bestHit.damage != 0) {
        WordSet_LoadSpeciesName(wk->wordSet, 0, records->bestHit.species);
        loadMoveNameToStrbuf(wk->wordSet, 1, records->bestHit.move);
        EntreePages_AddRow(wk, pw, BtlMainTitle_Text_EntreeBestHitBy, ENTREE_NO_VALUE);
        pw->rows[pw->rowCount - 1].indent = TRUE;
    }
    EntreePages_AddNumberOrNoneRow(wk, pw, BtlMainTitle_Text_EntreeBestTurns, records->bestWinTurns);
    EntreePages_AddCountRow(wk, pw, BtlMainTitle_Text_EntreeRoomsBeaten, Entree_CountRooms(records->roomsBeaten),
                            rooms);
    EntreePages_AddCountRow(wk, pw, BtlMainTitle_Text_EntreeRoomsFound, Entree_CountRooms(records->roomsDiscovered),
                            rooms);
    EntreePages_AddUndiscoveredRows(wk, pw, progress);
}

static u32 EntreePages_GetPageCount(EntreePagesWork *pw) {
    return pw->rowCount == 0 ? 1 : (pw->rowCount + PAGES_ROWS - 1) / PAGES_ROWS;
}

// The arrows' characters onto the text's BG, their entries moved to them, and their colors
static void EntreePages_LoadArrows(MonolithWork *wk, EntreePagesWork *pw) {
    NNSG2dScreenData *screen;
    void *file;
    const u16 *entries;
    u32 i;

    pw->arrowChars = GFL_BGSysLoadArcNCGRDynamic(wk->arc, ARROWS_CHARS, PAGES_BG_TEXT, 0, FALSE, HEAPID_MONOLITH);
    file = GFL_G2DIOReadNSCRArc(wk->arc, ARROWS_SCREEN, FALSE, &screen, HEAPID_MONOLITH);
    entries = (const u16 *)screen->rawData;
    for (i = 0; i < ARROWS_ACROSS * PAGES_BAR_HEIGHT; i++) {
        pw->arrows[i] = entries[i] + CHAR_POS(pw->arrowChars);
    }
    GFL_HeapFree(file);
    Entree_LoadPaletteRows(wk, FALSE, ARROWS_PALETTE, ART_SUB_ROWS, ART_SUB_ROWS, 1);
}

// An arrow, the left (0) or the right (1), shown or cleared
static void EntreePages_DrawArrow(EntreePagesWork *pw, u32 arrow, BOOL shown) {
    u16 entries[ARROW_WIDTH * PAGES_BAR_HEIGHT];
    u32 x;
    u32 y;

    for (y = 0; y < PAGES_BAR_HEIGHT; y++) {
        for (x = 0; x < ARROW_WIDTH; x++) {
            entries[y * ARROW_WIDTH + x] = shown ? pw->arrows[y * ARROWS_ACROSS + arrow * ARROW_WIDTH + x] : 0;
        }
    }
    GFL_BGSysLoadScrAreaAll(PAGES_BG_TEXT, entries, arrow == 0 ? ARROW_LEFT_X : ARROW_RIGHT_X, 0, ARROW_WIDTH,
                            PAGES_BAR_HEIGHT);
}

static void EntreePages_DrawPage(MonolithWork *wk, EntreePagesWork *pw) {
    PrintWindow *print = &pw->prints[PAGES_WINDOW_ROWS];
    EntreePageRow *row;
    StrBuf *str;
    u32 pages = EntreePages_GetPageCount(pw);
    u32 y;
    u32 i;

    Entree_ClearWindow(pw->windows[PAGES_WINDOW_ROWS]);
    Entree_ClearWindow(pw->windows[PAGES_WINDOW_PAGE]);
    for (i = pw->page * PAGES_ROWS; i < pw->rowCount && i < (pw->page + 1) * PAGES_ROWS; i++) {
        row = &pw->rows[i];
        y = (i % PAGES_ROWS) * PAGES_ROW_HEIGHT;
        PrintWindow_PrintNoColor(print, wk->printQueue, row->indent ? PAGES_INDENT : 0, y, row->label, wk->font);
        if (row->value != NULL) {
            PrintWindow_PrintNoColor(print, wk->printQueue,
                                     PAGES_VALUE_RIGHT - GFL_FontGetBlockWidth(row->value, wk->font, 0), y, row->value,
                                     wk->font);
        }
    }
    // The page number in the middle of its window, between the arrows
    if (pages > 1) {
        Entree_SetNumber(wk, 0, pw->page + 1);
        Entree_SetNumber(wk, 1, pages);
        str = Entree_FormatNew(wk, BtlMainTitle_Text_EntreePage);
        PrintWindow_PrintNoColor(&pw->prints[PAGES_WINDOW_PAGE], wk->printQueue,
                                 (PAGES_PAGE_WIDTH * 8 - GFL_FontGetBlockWidth(str, wk->font, 0)) / 2, PAGES_TEXT_Y,
                                 str, wk->font);
        GFL_StrBufFree(str);
    }
    EntreePages_DrawArrow(pw, 0, pw->page > 0);
    EntreePages_DrawArrow(pw, 1, pw->page + 1 < pages);
    GFL_BGSysQueueScrLoad(PAGES_BG_TEXT);
}

static BOOL EntreePages_Init(GameProc *proc, u32 *state, void *param, void *work) {
    MonolithScreenParam *screen = param;
    MonolithWork *wk = screen->work;
    EntreePagesWork *pw;
    BOOL status;

    switch (*state) {
    case 0:
        pw = GFL_ProcInitSubsystem(proc, sizeof(EntreePagesWork), HEAPID_MONOLITH);
        MI_CpuFill8(pw, 0, sizeof(EntreePagesWork));
        status = screen->state->menuCursor == ENTREE_ITEM_STATUS;
        GFL_BGSysCreateBG(PAGES_BG_TEXT, &sPagesBGSetups[0], BGMODE_TEXT);
        GFL_BGSysCreateBG(PAGES_BG, &sPagesBGSetups[1], BGMODE_TEXT);
        GFL_BGSysFillScrArea(PAGES_BG_TEXT, 0, 0, 0, 32, 32, 17);
        GFL_BGSysFillScrArea(PAGES_BG, 0, 0, 0, 32, 32, 17);
        pw->art = status ? ENTREE_ART_STATUS : ENTREE_ART_RECORDS;
        pw->artSize = Entree_ShowArt(wk, pw->art);
        pw->windows[PAGES_WINDOW_TITLE] = Entree_CreateWindow(PAGES_BG_TEXT, PAGES_ROWS_X, 0, PAGES_TITLE_WIDTH,
                                                              PAGES_BAR_HEIGHT, &pw->prints[PAGES_WINDOW_TITLE]);
        pw->windows[PAGES_WINDOW_ROWS] = Entree_CreateWindow(PAGES_BG_TEXT, PAGES_ROWS_X, 4, PAGES_ROWS_WIDTH,
                                                             PAGES_ROWS * 2, &pw->prints[PAGES_WINDOW_ROWS]);
        pw->windows[PAGES_WINDOW_PAGE] = Entree_CreateWindow(PAGES_BG_TEXT, PAGES_PAGE_X, 0, PAGES_PAGE_WIDTH,
                                                             PAGES_BAR_HEIGHT, &pw->prints[PAGES_WINDOW_PAGE]);
        EntreePages_LoadArrows(wk, pw);
        Entree_Print(wk, &pw->prints[PAGES_WINDOW_TITLE],
                     status ? BtlMainTitle_Text_EntreeStatus : BtlMainTitle_Text_EntreeRecords, 0, PAGES_TEXT_Y);
        if (status) {
            EntreePages_AddStatusRows(screen, wk, pw);
        } else {
            EntreePages_AddRecordRows(screen, wk, pw);
        }
        EntreePages_DrawPage(wk, pw);
        MonolithTool_CreateReturnButton(wk, &pw->returnButton);
        GFL_BGSysLoadScr(PAGES_BG);
        GFL_BGSysLoadScr(PAGES_BG_TEXT);
        (*state)++;
        break;
    case 1:
        pw = work;
        if (Entree_FlushPrints(wk, pw->prints, PAGES_WINDOW_COUNT)) {
            GFL_BGSysSetBGEnabled(PAGES_BG_TEXT, TRUE);
            GFL_BGSysSetBGEnabled(PAGES_BG, TRUE);
            GFL_BGSysSetBGEnabledB(GX_PLANEMASK_OBJ, TRUE);
            Entree_Uncover(FALSE);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static BOOL EntreePages_Main(GameProc *proc, u32 *state, void *param, void *work) {
    MonolithScreenParam *screen = param;
    EntreePagesWork *pw = work;
    u32 pressed;
    u32 typed;
    u32 pages;
    u32 page;
    int touched;

    if (screen->exiting == TRUE) {
        return TRUE;
    }
    Entree_FlushPrints(screen->work, pw->prints, PAGES_WINDOW_COUNT);
    MonolithTool_UpdateReturnButton(&pw->returnButton);
    switch (*state) {
    case PAGES_SEQ_INPUT:
        pressed = GCTX_HIDGetPressedKeys();
        typed = GCTX_HIDGetTypedKeys();
        pages = EntreePages_GetPageCount(pw);
        touched = GFL_HIDGetTouchPressedRect(sPagesTouchRects);
        if (touched == PAGES_TOUCH_RETURN || (pressed & PAD_BUTTON_B)) {
            MonolithTool_PressReturnButton(&pw->returnButton);
            GCTX_HIDSetUsingTouch((pressed & PAD_BUTTON_B) == 0);
            GFL_SndSEPlay(SEQ_SE_CANCEL1);
            (*state)++;
            break;
        }
        // The page that way, up to the first and the last, where the arrows end
        page = pw->page;
        if ((touched == PAGES_TOUCH_RIGHT || (typed & (PAD_KEY_RIGHT | PAD_BUTTON_R))) && page + 1 < pages) {
            page++;
        } else if ((touched == PAGES_TOUCH_LEFT || (typed & (PAD_KEY_LEFT | PAD_BUTTON_L))) && page > 0) {
            page--;
        }
        if (page != pw->page) {
            pw->page = page;
            EntreePages_DrawPage(screen->work, pw);
            GFL_SndSEPlay(SEQ_SE_SELECT1);
        }
        break;
    case PAGES_SEQ_RETURN:
        if (MonolithTool_IsReturnButtonBlinking(&pw->returnButton) == FALSE) {
            screen->next = ENTREE_SCREEN_MENU;
            (*state)++;
        }
        break;
    case PAGES_SEQ_COVER:
        return Entree_Cover(FALSE);
    }
    return FALSE;
}

static BOOL EntreePages_Exit(GameProc *proc, u32 *state, void *param, void *work) {
    MonolithScreenParam *screen = param;
    EntreePagesWork *pw = work;
    u32 i;

    if (PrintQueue_IsEmpty(screen->work->printQueue) == FALSE) {
        return FALSE;
    }
    if (!Entree_IsClosing(screen)) {
        Entree_HideArt(screen->work, pw->art, pw->artSize);
    }
    GFL_BGSysSetEnabledBGsB(GX_PLANEMASK_BG3);
    MonolithTool_DeleteReturnButton(&pw->returnButton);
    for (i = 0; i < pw->rowCount; i++) {
        GFL_StrBufFree(pw->rows[i].label);
        if (pw->rows[i].value != NULL) {
            GFL_StrBufFree(pw->rows[i].value);
        }
    }
    for (i = 0; i < PAGES_WINDOW_COUNT; i++) {
        BmpWin_Free(pw->windows[i]);
    }
    GFL_BGSysFreeCharMemory(PAGES_BG_TEXT, CHAR_POS(pw->arrowChars), CHAR_SIZE(pw->arrowChars));
    GFL_BGSysSetBGEnabled(PAGES_BG_TEXT, FALSE);
    GFL_BGSysSetBGEnabled(PAGES_BG, FALSE);
    GFL_BGSysReleaseBG(PAGES_BG_TEXT);
    GFL_BGSysReleaseBG(PAGES_BG);
    GFL_ProcReleaseSubsystem(proc);
    return TRUE;
}

const GameProcFunctions ENTREE_PAGES_PROC_FUNCTIONS = { EntreePages_Init, EntreePages_Main, EntreePages_Exit };
