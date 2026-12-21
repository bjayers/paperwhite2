// The copy's names (paperwhite2/cgear_dexnav_names.h), before paperwhite2/dexnav.h
// clang-format off
#include "paperwhite2/cgear_dexnav_names.h"
// clang-format on
#include "types.h"
#include "constants/arc.h"
#include "constants/directions.h"
#include "constants/sound.h"
#include "field/app_call.h"
#include "field/enc_pokeset.h"
#include "field/player_state.h"
#include "field/zone.h"
#include "gfl/arc.h"
#include "gfl/bg_sys.h"
#include "gfl/clact.h"
#include "gfl/heap.h"
#include "gfl/key.h"
#include "gfl/sound.h"
#include "gfl/touchpanel.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nnsys/g2d.h"
#include "paperwhite2/cgear_focus.h"
#include "paperwhite2/cgear_pages.h"
#include "paperwhite2/dexnav.h"
#include "paperwhite2/encounter_chain.h"
#include "paperwhite2/encounters.h"
#include "paperwhite2/icon_palettes.h"
#include "system/game_data.h"
#include "system/game_system.h"
#include "system/poke_icon.h"
#include "system/printsys.h"
#include "system/str_tool.h"
#include "system/wordset.h"
#include "text/system/dexnav.h"

// Paper White 2: the C-Gear's DexNav page: what can appear here now by a method, as the DexNav app's lists
// (paperwhite2/dexnav.h), on the touch screen while walking. The info bar has the area and, on the right, the chosen
// Pokémon (its ball, name, share and levels; touching a seen one's name opens its Pokédex page) or, with none chosen,
// the chain; the grid 6 by 3 of the method's icons (only the chosen one moves, over the cursor; arrows page through
// more than 18); and the method bar Grass, Dark Grass, Surf and Fishing and the star for their special method
// (Rustling, Surf Ripple, Rod Ripple). The page opens with no Pokémon chosen; touching an icon chooses it, and touching
// the page off the icons and the controls, paging or another method leaves none chosen. The lists are built again when
// the zone, the season, the time of day or the weather changes. See include/paperwhite2/cgear_pages.h

// The grid: icons of 32 by 32, 36 apart across and 32 down from the first's top left corner
#define GRID_COLUMNS 6
#define GRID_ROWS 3
#define GRID_CELLS (GRID_COLUMNS * GRID_ROWS)
#define GRID_X 20
#define GRID_Y 48
#define GRID_STEP_X 36
#define GRID_STEP_Y 32
#define ICON_SIZE_PIXELS CGEAR_ICON_SIZE
#define ICON_FRAME_SIZE CGEAR_ICON_FRAME_SIZE
#define ICON_TILES 4
// The chosen icon's second frame shows every other ICON_FRAME_TIME frames
#define ICON_FRAME_TIME 16
// The chosen entry while none is
#define CHOSEN_NONE 0xff

// The icons' palettes: the OBJ rows, then BG rows on the text BG for the icons past them, each icon drawn on a
// canvas of its own over its cell; the "?" icon shares one
#define OBJ_ICON_ROWS 16
#define BG_ICON_ROWS (CGEAR_PAGE_ROW_POKEMON_END - CGEAR_PAGE_ROW_POKEMON)
#define ICON_CANVAS_WIDTH 5
#define ICON_ROW_NONE 0xff

// The bars (tiles), and the canvases over them: the info bar's text over the art (rows 4 and 5), its ball and the
// method bar's icons on the bezel's BG, between the bezel's cells (columns 0-1 and 30-31 of rows 3-4 and 19-20)
#define INFO_BAR_Y 3
#define INFO_CANVAS_Y 4
#define INFO_CANVAS_HEIGHT 2
#define METHOD_BAR_Y 18
#define BAR_CANVAS_X 2
#define BAR_CANVAS_WIDTH 28
// In the bars' canvases (pixels from their left, x 16 on the screen), in the small font: the area's name, and the
// chosen Pokémon's right-aligned parts or the chain, ending at the screen's x 236; the text's box from y 7, its middle
// at the bar's (the screen's y 35), and the small font CGEAR_FONT_DROP lower in it. The area's name is left out while
// it would come nearer than BAR_GAP to the right-hand parts
#define AREA_NAME_X 3
#define BAR_TEXT_Y (7 + CGEAR_FONT_DROP + (INFO_BAR_Y - INFO_CANVAS_Y) * 8)
#define BAR_RIGHT_X 220
#define BAR_GAP 8
// The ball's 16 by 16 on a canvas of 2 by 3 cells from the bar's row (the screen's y 24), at its y 5: y 29-44 on the
// screen, the middle of the bar (y 3 had it 2 pixels high, Paper White 2, 2026-12-02)
#define BALL_SIZE_TILES 2
#define BALL_Y 5
#define BALL_CANVAS_HEIGHT 3
// Paper White 2: the info bar's text in the art's colours 5 (letters) and 9 (shadow), the user's for that bar
// (2026-12-01); every other text of the pages is in 1 and 2
#define INFO_TEXT_COLOR PRINT_COLOR(5, 9, 0)
// With no Pokémon here by any method (most towns), "No Pokémon Found" in the middle of the grid's area (y 48-143),
// over the art in its colours 1 and 2: its canvas, columns 10-21 of rows 11-12, and the text's box from the screen's
// y 91 (its middle at the area's), the small font CGEAR_FONT_DROP lower
#define EMPTY_CANVAS_X 10
#define EMPTY_CANVAS_Y 11
#define EMPTY_CANVAS_WIDTH 12
#define EMPTY_CANVAS_HEIGHT 2
#define EMPTY_TEXT_Y (91 + CGEAR_FONT_DROP - EMPTY_CANVAS_Y * 8)
// The method bar: the icons of the methods the area has with no gaps, then the star, METHOD_STEP apart, centred
// across the screen (the star's 16 pixels counted), to the 8 pixel grid: each icon is on whole cells of its own, since
// a BG cell has one palette row (35 apart, two icons shared a cell, which showed one's last 3 columns in the other's
// colours). Centred exactly, four and two methods start at the screen's x 40 and 80; three and one would be at 60 and
// 100, so they start at 56 and 96, 4 pixels left of the middle
#define METHOD_STEP 40
#define METHOD_STAR_WIDTH 16
#define SCREEN_MIDDLE_X 128
#define METHOD_ICON_WIDTH 4
#define METHOD_ICON_HEIGHT 2
#define METHOD_ICON_Y 4
// The marks' piece: the cursor's cells, the arrows', the star's off, on and disabled
#define MARK_CURSOR_X 0
#define MARK_ARROW_LEFT_X 4
#define MARK_ARROW_RIGHT_X 5
#define MARK_STAR_X 6
#define MARK_STAR_DISABLED_X 4
#define CURSOR_TILES 4
// Where the cursor waits while there is no Pokémon: under the screen, above the BG's wrap
#define CURSOR_HIDDEN_Y 200
// The arrows' cells (tiles) on the art BG
#define ARROW_Y 10
#define ARROW_LEFT_COLUMN 0
#define ARROW_RIGHT_COLUMN 31

// The Area sheet's method icons, and their grey copies after the sheet's 25 (paperwhite2_bars.c)
#define AREA_ICONS_FILE 163
#define AREA_ICON_GREY 25
// The grey copies' colours (tools/paperwhite2/pokedex_area.py's GREY_DARK to GREY_LIGHT: greys 22 to 27 of 31, which
// no coloured icon uses), barely there on the Pokédex's white panels. Paper White 2: on the C-Gear's method bar, the
// user's lighter grey of 2026-12-01 ((180, 179, 193), 22 of 31), they are this much darker, so that a method not shown
// still reads
#define AREA_GREY_DARK 22
#define AREA_GREY_LIGHT 27
#define METHOD_GREY_DARKEN 8
#define AREA_ICON_SIZE 0x100
#define AREA_ICON_ROWS_OFFSET 0x80
#define AREA_ICON_TILES_OFFSET ((AREA_ICON_ROWS_OFFSET + AREA_ICON_GREY * 2 + 3) & ~3)
// The Evo page's balls (pokedex_evo.py): their colours, then caught, seen and not seen, 2 by 2 tiles each
#define EVO_BALLS_FILE 160
#define BALL_CAUGHT 0
#define BALL_SEEN 1
#define BALL_UNSEEN 2
#define BALLS_TILES_OFFSET CGEAR_PALETTE_SIZE
#define BALL_SIZE (BALL_SIZE_TILES * BALL_SIZE_TILES * CGEAR_TILE_SIZE)

// The methods the bar shows, their Area icons and their special methods (ENCTYPE_NONE for none)
#define METHOD_COUNT 4
static const u8 sMethods[METHOD_COUNT] = { ENCTYPE_GRASS, ENCTYPE_GRASS_RARE, ENCTYPE_SURF, ENCTYPE_FISHING };
static const u8 sSpecialMethods[METHOD_COUNT] = { ENCTYPE_GRASS_SHAKING, ENCTYPE_NONE, ENCTYPE_SURF_RARE,
                                                  ENCTYPE_FISHING_RARE };
static const u8 sMethodIcons[METHOD_COUNT] = { 15, 16, 20, 22 };
// The setting's special bit, beside the method plus one
#define SETTING_SPECIAL 0x10

// How often the page checks whether the zone or the conditions changed
#define CHECK_FRAMES 30

// The touch areas
enum {
    TOUCH_METHOD,
    TOUCH_STAR = TOUCH_METHOD + METHOD_COUNT,
    TOUCH_ARROW_LEFT,
    TOUCH_ARROW_RIGHT,
    TOUCH_NAME,
    TOUCH_CELL,
    // The page above the tab bar, off every other area: no Pokémon chosen
    TOUCH_PAGE = TOUCH_CELL + GRID_CELLS,
    TOUCH_COUNT,
};

struct CGearDexnav {
    CGearPageContext *context;
    CGearSettings *settings;
    DexnavData data;
    // The shown method's entries without the items, by their order in the list
    u8 entries[DEXNAV_ENTRY_MAX];
    u8 entryCount;
    u8 method;
    u8 special;
    u8 chosen;
    u8 page;
    // Whether the page was focused in its last update
    u8 focused;
    // What the lists were built for
    u16 zone;
    u16 area;
    u8 season;
    u8 period;
    u8 weatherGroup;
    u8 checkWait;
    // The chain shown
    u16 chainCount;
    u16 chainSpecies;
    // The methods the bar shows, in its order, and how many
    u8 shownMethods[METHOD_COUNT];
    u8 shownMethodCount;
    // The cells: each one's row (ICON_ROW_NONE while not loaded), the next to load, the chosen frame and its timer.
    // The chosen one's second frame has its own characters, which no OBJ may show while they are written: a new one
    // is written (chosenPending) in the update after every OBJ was moved off them, and shown from then (chosenLoaded)
    u8 cellRows[GRID_CELLS];
    u8 nextCell;
    u8 frame;
    u8 frameWait;
    u8 chosenLoaded;
    u8 chosenPending;
    // The name's touch area, from its left to its right (pixels)
    u16 nameLeft;
    u16 nameRight;
    u8 nameTouchable;
    CGearCanvas info;
    CGearCanvas ball;
    CGearCanvas methods;
    CGearCanvas empty;
    // The method bar's first icon (pixels in its canvas)
    u16 methodsLeft;
    CGearArtPiece *marks;
    u8 ballShown;
    CGearCanvas iconCanvases[BG_ICON_ROWS];
    u8 iconCanvasCells[BG_ICON_ROWS];
    ClActor *icons[GRID_CELLS];
    u32 iconChars;
    u32 iconCells;
    u32 cursorChar;
    u32 marksChar;
    // The cells' and the chosen one's second frame's characters and colours, kept in main RAM for the DMA
    u8 iconPixels[ICON_FRAME_SIZE * 2];
    u16 iconColours[ICON_BATTLE_COLOURS];
    u8 areaIconHeader[AREA_ICON_TILES_OFFSET];
    u8 methodIcons[METHOD_COUNT][AREA_ICON_SIZE];
    u8 balls[BALLS_TILES_OFFSET + BALL_SIZE * 3];
    TouchRect rects[TOUCH_COUNT + 1];
};

static int CGearDexnav_GetCellX(u32 cell) {
    return GRID_X + (cell % GRID_COLUMNS) * GRID_STEP_X;
}

static int CGearDexnav_GetCellY(u32 cell) {
    return GRID_Y + (cell / GRID_COLUMNS) * GRID_STEP_Y;
}

static const DexnavMethod *CGearDexnav_GetMethod(CGearDexnav *dexnav, u32 method, BOOL special) {
    u32 encType = special ? sSpecialMethods[method] : sMethods[method];

    return encType == ENCTYPE_NONE ? NULL : &dexnav->data.methods[encType];
}

static BOOL CGearDexnav_HasPokemon(const DexnavMethod *method) {
    u32 i;

    if (method == NULL) {
        return FALSE;
    }
    for (i = 0; i < method->count; i++) {
        if (method->entries[i].from != DEXNAV_FROM_ITEMS) {
            return TRUE;
        }
    }
    return FALSE;
}

static const DexnavEntry *CGearDexnav_GetEntry(CGearDexnav *dexnav, u32 index) {
    const DexnavMethod *method = CGearDexnav_GetMethod(dexnav, dexnav->method, dexnav->special);

    return index < dexnav->entryCount ? &method->entries[dexnav->entries[index]] : NULL;
}

// The shown method's Pokémon, without a dust cloud's or a bridge shadow's items
static void CGearDexnav_ListEntries(CGearDexnav *dexnav) {
    const DexnavMethod *method = CGearDexnav_GetMethod(dexnav, dexnav->method, dexnav->special);
    u32 i;

    dexnav->entryCount = 0;
    for (i = 0; method != NULL && i < method->count; i++) {
        if (method->entries[i].from != DEXNAV_FROM_ITEMS) {
            dexnav->entries[dexnav->entryCount++] = i;
        }
    }
    dexnav->chosen = CHOSEN_NONE;
    dexnav->page = 0;
}

// The method shown. Paper White 2 (2026-12-02): the saved one is the user's choice, the method and whether its special
// one, which only a touch of a method or the star changes (CGearDexnav_Touch): shown wherever it has Pokémon; where
// only its plain method has, that; else the first method that has, without changing the choice, so that the next
// area that has it shows it again
static void CGearDexnav_ChooseMethod(CGearDexnav *dexnav) {
    u32 saved = dexnav->settings->dexnavMethod;
    u32 i;

    if (saved != 0) {
        dexnav->method = ((saved & ~SETTING_SPECIAL) - 1) % METHOD_COUNT;
        dexnav->special = (saved & SETTING_SPECIAL) != 0;
        if (CGearDexnav_HasPokemon(CGearDexnav_GetMethod(dexnav, dexnav->method, dexnav->special))) {
            return;
        }
        dexnav->special = FALSE;
        if (CGearDexnav_HasPokemon(CGearDexnav_GetMethod(dexnav, dexnav->method, FALSE))) {
            return;
        }
    }
    dexnav->special = FALSE;
    for (i = 0; i < METHOD_COUNT; i++) {
        if (CGearDexnav_HasPokemon(CGearDexnav_GetMethod(dexnav, i, FALSE))) {
            dexnav->method = i;
            return;
        }
    }
    dexnav->method = 0;
}

static u32 CGearDexnav_GetSetting(u32 method, BOOL special) {
    return (method + 1) | (special ? SETTING_SPECIAL : 0);
}

// Builds the lists for where the player is now, as the DexNav app would show them
static void CGearDexnav_BuildLists(CGearDexnav *dexnav) {
    CGearPageContext *context = dexnav->context;

    PaperWhite2_EncountersField_SaveViewContext(GSYS_GetField(context->gsys));
    Dexnav_Build(&dexnav->data, PaperWhite2_Encounters_GetViewContext(), context->gameData);
    dexnav->zone = PlayerState_GetZoneID(GameData_GetPlayerState(context->gameData));
    dexnav->area = PaperWhite2_Encounters_GetCurrentAreaId();
    CGearBars_GetConditions(context->gameData, &dexnav->season, &dexnav->period, &dexnav->weatherGroup);
}

// ------------------------------------------------------------------------------------------------ Drawing

// The info bar: the chosen Pokémon's ball, name, share and levels on the right, or with none chosen the chain; the
// area on the left, if it ends BAR_GAP before them (measured, so that a long name and a long line don't meet)
static void CGearDexnav_DrawInfo(CGearDexnav *dexnav) {
    CGearPageContext *context = dexnav->context;
    CGearCanvas *canvas = &dexnav->info;
    const DexnavEntry *entry = CGearDexnav_GetEntry(dexnav, dexnav->chosen);
    int right = BAR_RIGHT_X;
    const StrBuf *area;
    u32 ball;

    CGearCanvas_Clear(canvas);
    if (dexnav->ballShown) {
        GFL_BGSysFillScrArea(CGEAR_BG_BEZEL, 0, dexnav->ball.x, dexnav->ball.y, dexnav->ball.width, dexnav->ball.height,
                             0);
        dexnav->ballShown = FALSE;
    }
    dexnav->nameTouchable = FALSE;
    dexnav->chainCount = PaperWhite2_EncounterChain_GetCount();
    dexnav->chainSpecies = PaperWhite2_EncounterChain_GetSpecies();
    if (entry != NULL) {
        WordSetNumber(context->wordSet, 0, entry->minLevel, 3, NUM_PAD_NONE, TRUE);
        WordSetNumber(context->wordSet, 1, entry->maxLevel, 3, NUM_PAD_NONE, TRUE);
        right -= CGearCanvas_Print(canvas, context->font,
                                   CGearPage_Format(context, entry->minLevel == entry->maxLevel ? Dexnav_Text_Level
                                                                                                : Dexnav_Text_Levels),
                                   right, BAR_TEXT_Y, INFO_TEXT_COLOR, TRUE) +
                 BAR_GAP;
        WordSetNumber(context->wordSet, 0, entry->share / 10, 3, NUM_PAD_NONE, TRUE);
        WordSetNumber(context->wordSet, 1, entry->share % 10, 1, NUM_PAD_NONE, TRUE);
        right -= CGearCanvas_Print(canvas, context->font, CGearPage_Format(context, Dexnav_Text_CGearShare), right,
                                   BAR_TEXT_Y, INFO_TEXT_COLOR, TRUE) +
                 BAR_GAP;
        dexnav->nameRight = BAR_CANVAS_X * 8 + right;
        if (entry->seen) {
            WordSet_LoadSpeciesName(context->wordSet, 0, entry->species);
            right -= CGearCanvas_Print(canvas, context->font, CGearPage_Format(context, Dexnav_Text_Name), right,
                                       BAR_TEXT_Y, INFO_TEXT_COLOR, TRUE);
            dexnav->nameTouchable = TRUE;
        } else {
            right -= CGearCanvas_Print(canvas, context->font, CGearPage_Format(context, Dexnav_Text_Unknown), right,
                                       BAR_TEXT_Y, INFO_TEXT_COLOR, TRUE);
        }
        dexnav->nameLeft = BAR_CANVAS_X * 8 + right;
        // The ball in whole cells of the bezel's BG left of the name, in the balls' colours
        ball = entry->caught ? BALL_CAUGHT : (entry->seen ? BALL_SEEN : BALL_UNSEEN);
        right = (right - 4) / 8 * 8 - BALL_SIZE_TILES * 8;
        dexnav->ball.x = BAR_CANVAS_X + right / 8;
        CGearCanvas_Clear(&dexnav->ball);
        CGearCanvas_DrawImage(&dexnav->ball, &dexnav->balls[BALLS_TILES_OFFSET + ball * BALL_SIZE], BALL_SIZE_TILES,
                              BALL_SIZE_TILES, 0, BALL_Y, CGEAR_PAGE_ROW_BALLS, context->heapId);
        CGearCanvas_Flush(&dexnav->ball);
        dexnav->ballShown = TRUE;
    } else if (dexnav->chainCount != 0) {
        WordSet_LoadSpeciesName(context->wordSet, 0, dexnav->chainSpecies);
        WordSetNumber(context->wordSet, 1, dexnav->chainCount, 3, NUM_PAD_NONE, TRUE);
        right -= CGearCanvas_Print(canvas, context->font, CGearPage_Format(context, Dexnav_Text_CGearChain), right,
                                   BAR_TEXT_Y, INFO_TEXT_COLOR, TRUE);
    }
    loadLocationNameToStrbuf(context->wordSet, 0, ZoneData_GetPlaceNameID(dexnav->zone));
    area = CGearPage_Format(context, Dexnav_Text_Name);
    if (AREA_NAME_X + (int)GFL_FontGetBlockWidth(area, context->font, 0) + BAR_GAP <= right) {
        CGearCanvas_Print(canvas, context->font, area, AREA_NAME_X, BAR_TEXT_Y, INFO_TEXT_COLOR, FALSE);
    }
    CGearCanvas_Flush(canvas);
    CGearScreens_Queue(CGEAR_BG_ART);
    CGearScreens_Queue(CGEAR_BG_BEZEL);
}

// The method bar's place of the k-th icon shown, or of the star after the last (pixels in its canvas)
static int CGearDexnav_GetMethodX(CGearDexnav *dexnav, u32 k) {
    return dexnav->methodsLeft + k * METHOD_STEP;
}

// "No Pokémon Found" in the middle of the grid's area while no method has Pokémon here, else the art
static void CGearDexnav_DrawEmpty(CGearDexnav *dexnav) {
    CGearPageContext *context = dexnav->context;
    CGearCanvas *canvas = &dexnav->empty;
    const StrBuf *text;

    CGearCanvas_Clear(canvas);
    if (dexnav->shownMethodCount == 0) {
        text = CGearPage_Format(context, Dexnav_Text_CGearNoPokemon);
        CGearCanvas_Print(canvas, context->font, text,
                          (EMPTY_CANVAS_WIDTH * 8 - (int)GFL_FontGetBlockWidth(text, context->font, 0)) / 2,
                          EMPTY_TEXT_Y, CGEAR_TEXT_COLOR, FALSE);
    }
    CGearCanvas_Flush(canvas);
    CGearScreens_Queue(CGEAR_BG_ART);
}

// The method bar: the icons of the methods the area has Pokémon by (or by their special method) with no gaps, the
// shown one in colour and the others grey, and the star after them, centred; with none, neither (the grid's area says
// so, CGearDexnav_DrawEmpty)
static void CGearDexnav_DrawMethods(CGearDexnav *dexnav) {
    CGearPageContext *context = dexnav->context;
    CGearCanvas *canvas = &dexnav->methods;
    const u8 *rows = &dexnav->areaIconHeader[AREA_ICON_ROWS_OFFSET];
    int starX;
    u32 i;

    CGearCanvas_Clear(canvas);
    dexnav->shownMethodCount = 0;
    for (i = 0; i < METHOD_COUNT; i++) {
        if (CGearDexnav_HasPokemon(CGearDexnav_GetMethod(dexnav, i, FALSE)) ||
            CGearDexnav_HasPokemon(CGearDexnav_GetMethod(dexnav, i, TRUE))) {
            dexnav->shownMethods[dexnav->shownMethodCount++] = i;
        }
    }
    dexnav->methodsLeft =
        (SCREEN_MIDDLE_X - (dexnav->shownMethodCount * METHOD_STEP + METHOD_STAR_WIDTH) / 2) / 8 * 8 - BAR_CANVAS_X * 8;
    CGearDexnav_DrawEmpty(dexnav);
    if (dexnav->shownMethodCount == 0) {
        CGearCanvas_Flush(canvas);
        return;
    }
    for (i = 0; i < dexnav->shownMethodCount; i++) {
        u32 method = dexnav->shownMethods[i];
        u32 icon = sMethodIcons[method] + (method == dexnav->method ? 0 : AREA_ICON_GREY);

        CGearCanvas_DrawImage(canvas, dexnav->methodIcons[method], METHOD_ICON_WIDTH, METHOD_ICON_HEIGHT,
                              CGearDexnav_GetMethodX(dexnav, i), METHOD_ICON_Y, CGEAR_PAGE_ROW_ICONS + rows[icon],
                              context->heapId);
    }
    starX = CGearDexnav_GetMethodX(dexnav, dexnav->shownMethodCount);
    if (!CGearDexnav_HasPokemon(CGearDexnav_GetMethod(dexnav, dexnav->method, TRUE))) {
        CGearCanvas_DrawPiece(canvas, dexnav->marks, MARK_STAR_DISABLED_X, 2, 2, 2, starX, METHOD_ICON_Y,
                              CGEAR_PAGE_ROW_MARKS, context->heapId);
    } else {
        CGearCanvas_DrawPiece(canvas, dexnav->marks, MARK_STAR_X, dexnav->special ? 2 : 0, 2, 2, starX, METHOD_ICON_Y,
                              CGEAR_PAGE_ROW_MARKS, context->heapId);
    }
    CGearCanvas_Flush(canvas);
}

// Reads the method icons' tiles for their state: colour for the shown method, grey for the others
static void CGearDexnav_LoadMethodIcons(CGearDexnav *dexnav) {
    u32 i;

    for (i = 0; i < METHOD_COUNT; i++) {
        u32 icon = sMethodIcons[i] + (i == dexnav->method ? 0 : AREA_ICON_GREY);

        GFL_ArcSysReadRange(dexnav->methodIcons[i], ARCID_POKEDEX_GRA, AREA_ICONS_FILE,
                            AREA_ICON_TILES_OFFSET + icon * AREA_ICON_SIZE, AREA_ICON_SIZE);
    }
}

// Whether a cell of the page shown holds the chosen entry
static BOOL CGearDexnav_IsChosen(CGearDexnav *dexnav, u32 cell) {
    return dexnav->chosen != CHOSEN_NONE && dexnav->page * GRID_CELLS + cell == dexnav->chosen;
}

// The cursor behind the chosen icon (the cursor BG moved under it) and the arrows where there are more pages
static void CGearDexnav_DrawCursor(CGearDexnav *dexnav) {
    BOOL visible = dexnav->chosen != CHOSEN_NONE;
    u32 cell = visible ? dexnav->chosen % GRID_CELLS : 0;
    BOOL pages = dexnav->entryCount > GRID_CELLS;

    // The cursor is the BG's top left cells, moved under the cell, or below the screen with none chosen
    GFL_BGSysMoveBGReq(CGEAR_BG_LAYER, BG_MOVE_SET_X, -CGearDexnav_GetCellX(cell));
    GFL_BGSysMoveBGReq(CGEAR_BG_LAYER, BG_MOVE_SET_Y, visible ? -CGearDexnav_GetCellY(cell) : -CURSOR_HIDDEN_Y);
    if (pages) {
        CGearArt_Put(dexnav->marks, CGEAR_BG_BEZEL, dexnav->marksChar, CGEAR_PAGE_ROW_MARKS, ARROW_LEFT_COLUMN, ARROW_Y,
                     MARK_ARROW_LEFT_X, 0, 1, 2);
        CGearArt_Put(dexnav->marks, CGEAR_BG_BEZEL, dexnav->marksChar, CGEAR_PAGE_ROW_MARKS, ARROW_RIGHT_COLUMN,
                     ARROW_Y, MARK_ARROW_RIGHT_X, 0, 1, 2);
    } else {
        GFL_BGSysFillScrArea(CGEAR_BG_BEZEL, 0, ARROW_LEFT_COLUMN, ARROW_Y, 1, 2, 0);
        GFL_BGSysFillScrArea(CGEAR_BG_BEZEL, 0, ARROW_RIGHT_COLUMN, ARROW_Y, 1, 2, 0);
    }
    CGearScreens_Queue(CGEAR_BG_BEZEL);
}

// Clears the grid, every icon to be loaded again over the next frames
static void CGearDexnav_ResetGrid(CGearDexnav *dexnav) {
    u32 i;

    for (i = 0; i < GRID_CELLS; i++) {
        ClActor_SetVisible(dexnav->icons[i], FALSE);
        dexnav->cellRows[i] = ICON_ROW_NONE;
    }
    for (i = 0; i < BG_ICON_ROWS; i++) {
        CGearCanvas *canvas = &dexnav->iconCanvases[i];

        if (dexnav->iconCanvasCells[i] != ICON_ROW_NONE) {
            GFL_BGSysFillScrArea(CGEAR_BG_BEZEL, 0, canvas->x, canvas->y, canvas->width, canvas->height, 0);
            dexnav->iconCanvasCells[i] = ICON_ROW_NONE;
        }
    }
    CGearScreens_Queue(CGEAR_BG_BEZEL);
    dexnav->nextCell = 0;
    dexnav->chosenLoaded = FALSE;
    dexnav->chosenPending = FALSE;
}

static void CGearDexnav_DrawAll(CGearDexnav *dexnav) {
    CGearDexnav_ListEntries(dexnav);
    CGearDexnav_LoadMethodIcons(dexnav);
    CGearDexnav_DrawInfo(dexnav);
    CGearDexnav_DrawMethods(dexnav);
    CGearDexnav_DrawCursor(dexnav);
    CGearDexnav_ResetGrid(dexnav);
}

// A palette row for a cell's icon: the "?" icon's row if another cell has it on an OBJ row, else the next free one (OBJ
// rows first). ICON_ROW_NONE if none is left. A BG row is never shared: its canvas is the one cell's
static u32 CGearDexnav_FindRow(CGearDexnav *dexnav, u32 cell, BOOL unseen) {
    u32 used = 0;
    u32 i;

    for (i = 0; i < cell; i++) {
        const DexnavEntry *other = CGearDexnav_GetEntry(dexnav, dexnav->page * GRID_CELLS + i);

        if (dexnav->cellRows[i] == ICON_ROW_NONE) {
            continue;
        }
        // Paper White 2 (audit 2026-12-20): a "?" on a BG row isn't shared, or two cells would draw one canvas
        if (unseen && !other->seen && dexnav->cellRows[i] < OBJ_ICON_ROWS) {
            return dexnav->cellRows[i];
        }
        used |= 1 << dexnav->cellRows[i];
    }
    for (i = 0; i < OBJ_ICON_ROWS + BG_ICON_ROWS; i++) {
        if (!(used & (1 << i))) {
            return i;
        }
    }
    return ICON_ROW_NONE;
}

// Reads an entry's icon, both frames, into iconPixels, centred in its frame by its art (CGearPage_CentreIcon)
static void CGearDexnav_ReadIcon(CGearDexnav *dexnav, const DexnavEntry *entry) {
    CGearPageContext *context = dexnav->context;
    u32 species = entry->seen ? entry->species : 0;
    u32 form = entry->seen ? entry->form : 0;
    void *file =
        GFL_ArcSysReadHeapNew(ARCID_POKEICON, PaperWhite2_GetIconBattleFile(species, form, 0, FALSE), context->heapId);
    NNSG2dCharacterData *chars;

    NNS_G2dGetUnpackedCharacterData(file, &chars);
    MI_CpuCopy8(chars->pRawData, dexnav->iconPixels, ICON_FRAME_SIZE * 2);
    GFL_HeapFree(file);
    CGearPage_CentreIcon(dexnav->iconPixels, 2, context->heapId);
}

// Loads one cell's icon: its first frame and colours. Done a cell a frame, so that a page never reads every icon in
// one, and only into a palette row and characters that no OBJ shows: the cell's own characters, and a row that the
// grid's reset or the cell's own reload freed, while its OBJ is hidden. The chosen one's second frame follows in the
// next update (CGearDexnav_LoadChosenFrame)
static void CGearDexnav_LoadCell(CGearDexnav *dexnav, u32 cell) {
    CGearPageContext *context = dexnav->context;
    const DexnavEntry *entry = CGearDexnav_GetEntry(dexnav, dexnav->page * GRID_CELLS + cell);
    u32 row;

    if (entry == NULL) {
        return;
    }
    row = CGearDexnav_FindRow(dexnav, cell, !entry->seen);
    if (row == ICON_ROW_NONE) {
        return;
    }
    CGearDexnav_ReadIcon(dexnav, entry);
    PaperWhite2_ReadIconColours(dexnav->iconColours, entry->seen ? entry->species : 0, entry->seen ? entry->form : 0, 0,
                                FALSE, FALSE);
    dexnav->cellRows[cell] = row;
    if (row < OBJ_ICON_ROWS) {
        NNSG2dImagePaletteProxy proxy;

        ClActSys_WriteCharData(dexnav->iconChars, dexnav->iconPixels, ICON_FRAME_SIZE, cell * ICON_FRAME_SIZE,
                               CLACT_VRAM_SUB);
        DC_FlushRange(dexnav->iconColours, sizeof(dexnav->iconColours));
        GXS_LoadOBJPltt(dexnav->iconColours, row * CGEAR_PALETTE_SIZE, CGEAR_PALETTE_SIZE);
        ClActor_GetPlttProxy(dexnav->icons[cell], &proxy);
        proxy.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] = row * CGEAR_PALETTE_SIZE;
        ClActor_SetPlttProxy(dexnav->icons[cell], &proxy);
        ClActor_SetPalette(dexnav->icons[cell], 0, TRUE);
        ClActor_SetVisible(dexnav->icons[cell], TRUE);
        if (CGearDexnav_IsChosen(dexnav, cell)) {
            dexnav->chosenPending = TRUE;
        }
    } else {
        u32 slot = row - OBJ_ICON_ROWS;
        CGearCanvas *canvas = &dexnav->iconCanvases[slot];
        int x = CGearDexnav_GetCellX(cell);

        // On the BG the icon is its first frame, centred as the OBJs are, its 32 by 32 square at the cell's
        GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, dexnav->iconColours, CGEAR_PALETTE_SIZE,
                                  (CGEAR_PAGE_ROW_POKEMON + slot) * CGEAR_PALETTE_SIZE);
        canvas->x = x / 8;
        canvas->y = CGearDexnav_GetCellY(cell) / 8;
        CGearCanvas_Clear(canvas);
        CGearCanvas_DrawImage(canvas, dexnav->iconPixels, ICON_TILES, ICON_TILES, x % 8, 0,
                              CGEAR_PAGE_ROW_POKEMON + slot, context->heapId);
        CGearCanvas_Flush(canvas);
        dexnav->iconCanvasCells[slot] = cell;
        CGearScreens_Queue(CGEAR_BG_BEZEL);
    }
}

// The chosen icon's second frame, into its characters, which no OBJ shows since the update that chose it or loaded it
// (CGearDexnav_PointIcons); an OBJ icon shows it every other step from now
static void CGearDexnav_LoadChosenFrame(CGearDexnav *dexnav) {
    const DexnavEntry *entry = CGearDexnav_GetEntry(dexnav, dexnav->chosen);

    dexnav->chosenPending = FALSE;
    if (entry == NULL || dexnav->cellRows[dexnav->chosen % GRID_CELLS] >= OBJ_ICON_ROWS) {
        return;
    }
    CGearDexnav_ReadIcon(dexnav, entry);
    ClActSys_WriteCharData(dexnav->iconChars, &dexnav->iconPixels[ICON_FRAME_SIZE], ICON_FRAME_SIZE,
                           GRID_CELLS * ICON_FRAME_SIZE, CLACT_VRAM_SUB);
    dexnav->chosenLoaded = TRUE;
}

// Points each OBJ icon at its frame: the chosen one at its second frame every other step once that is loaded, every
// other at its first
static void CGearDexnav_PointIcons(CGearDexnav *dexnav) {
    u32 i;

    for (i = 0; i < GRID_CELLS; i++) {
        NNSG2dImageProxy proxy;
        u32 slot = CGearDexnav_IsChosen(dexnav, i) && dexnav->frame && dexnav->chosenLoaded ? GRID_CELLS : i;

        ClActSys_GetCharProxy(dexnav->iconChars, &proxy);
        proxy.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] += slot * ICON_FRAME_SIZE;
        ClActor_SetImageProxy(dexnav->icons[i], &proxy);
    }
}

// Steps the chosen icon's frame, pointing the icons again when it or what is loaded changed
static void CGearDexnav_Animate(CGearDexnav *dexnav, BOOL changed) {
    if (++dexnav->frameWait >= ICON_FRAME_TIME) {
        dexnav->frameWait = 0;
        dexnav->frame ^= 1;
        changed = TRUE;
    }
    if (changed) {
        CGearDexnav_PointIcons(dexnav);
    }
}

// ------------------------------------------------------------------------------------------------ Input

static void CGearDexnav_SetTouchRect(TouchRect *rect, int x, int y, int width, int height) {
    rect->top = y;
    rect->bottom = y + height - 1;
    rect->left = x;
    rect->right = x + width - 1;
}

static int CGearDexnav_GetTouched(CGearDexnav *dexnav) {
    TouchRect *rects = dexnav->rects;
    u32 i;

    for (i = 0; i < METHOD_COUNT; i++) {
        CGearDexnav_SetTouchRect(&rects[TOUCH_METHOD + i], BAR_CANVAS_X * 8 + CGearDexnav_GetMethodX(dexnav, i),
                                 METHOD_BAR_Y * 8, METHOD_ICON_WIDTH * 8, 24);
        if (i >= dexnav->shownMethodCount) {
            rects[TOUCH_METHOD + i].top = TOUCH_RECT_SKIP;
        }
    }
    CGearDexnav_SetTouchRect(&rects[TOUCH_STAR],
                             BAR_CANVAS_X * 8 + CGearDexnav_GetMethodX(dexnav, dexnav->shownMethodCount) - 4,
                             METHOD_BAR_Y * 8, 24, 24);
    // No star with no method
    if (dexnav->shownMethodCount == 0) {
        rects[TOUCH_STAR].top = TOUCH_RECT_SKIP;
    }
    CGearDexnav_SetTouchRect(&rects[TOUCH_ARROW_LEFT], 0, GRID_Y + 16, 18, 64);
    CGearDexnav_SetTouchRect(&rects[TOUCH_ARROW_RIGHT], 238, GRID_Y + 16, 18, 64);
    CGearDexnav_SetTouchRect(&rects[TOUCH_NAME], dexnav->nameLeft, INFO_BAR_Y * 8,
                             dexnav->nameTouchable ? dexnav->nameRight - dexnav->nameLeft : 0, 24);
    for (i = 0; i < GRID_CELLS; i++) {
        CGearDexnav_SetTouchRect(&rects[TOUCH_CELL + i], CGearDexnav_GetCellX(i), CGearDexnav_GetCellY(i),
                                 ICON_SIZE_PIXELS, ICON_SIZE_PIXELS);
    }
    CGearDexnav_SetTouchRect(&rects[TOUCH_PAGE], 0, 0, 256, CGEAR_TAB_BAR_Y * 8);
    rects[TOUCH_COUNT].top = TOUCH_RECT_END;
    if (!dexnav->nameTouchable) {
        rects[TOUCH_NAME].top = TOUCH_RECT_SKIP;
    }
    return GFL_HIDGetTouchPressedRect(rects);
}

// The user chose a method, or the special one of the same: it becomes the saved choice (also when it was shown
// already, in place of another choice this area hasn't), and shows if it isn't shown
static void CGearDexnav_ShowMethod(CGearDexnav *dexnav, u32 method, BOOL special) {
    u32 setting = CGearDexnav_GetSetting(method, special);

    if (!CGearDexnav_HasPokemon(CGearDexnav_GetMethod(dexnav, method, special))) {
        GFL_SndSEPlay(SEQ_SE_SYS_100);
        return;
    }
    if (setting == dexnav->settings->dexnavMethod && method == dexnav->method && special == dexnav->special) {
        return;
    }
    GFL_SndSEPlay(SEQ_SE_MSCL_07);
    dexnav->settings->dexnavMethod = setting;
    if (method != dexnav->method || special != dexnav->special) {
        dexnav->method = method;
        dexnav->special = special;
        CGearDexnav_DrawAll(dexnav);
    }
}

// Chooses an entry of the page shown. Every icon shows its first frame from this update, so that the next one can
// write the new chosen one's second frame where the last one's was (CGearDexnav_LoadChosenFrame)
static void CGearDexnav_Choose(CGearDexnav *dexnav, u32 index) {
    dexnav->chosen = index;
    dexnav->chosenLoaded = FALSE;
    dexnav->chosenPending = dexnav->cellRows[index % GRID_CELLS] < OBJ_ICON_ROWS;
    CGearDexnav_DrawInfo(dexnav);
    CGearDexnav_DrawCursor(dexnav);
    CGearDexnav_PointIcons(dexnav);
    CGearScreens_Queue(CGEAR_BG_BEZEL);
}

// Leaves no entry chosen: every icon on its first frame from this update (no characters written), the cursor away,
// the chain on the info bar
static void CGearDexnav_Unchoose(CGearDexnav *dexnav) {
    if (dexnav->chosen == CHOSEN_NONE) {
        return;
    }
    dexnav->chosen = CHOSEN_NONE;
    dexnav->chosenLoaded = FALSE;
    dexnav->chosenPending = FALSE;
    CGearDexnav_DrawInfo(dexnav);
    CGearDexnav_DrawCursor(dexnav);
    CGearDexnav_PointIcons(dexnav);
    CGearScreens_Queue(CGEAR_BG_BEZEL);
}

// Shows another page of the grid, with no entry chosen
static void CGearDexnav_ShowPage(CGearDexnav *dexnav, u32 page) {
    GFL_SndSEPlay(SEQ_SE_SELECT1);
    dexnav->chosen = CHOSEN_NONE;
    dexnav->page = page;
    CGearDexnav_DrawInfo(dexnav);
    CGearDexnav_DrawCursor(dexnav);
    CGearDexnav_ResetGrid(dexnav);
}

static BOOL CGearDexnav_Touch(CGearDexnav *dexnav, CGearPageRequest *request) {
    int touched = CGearDexnav_GetTouched(dexnav);
    u32 pages = (dexnav->entryCount + GRID_CELLS - 1) / GRID_CELLS;

    if (touched == TOUCH_RECT_NONE) {
        return FALSE;
    }
    if (touched < TOUCH_STAR) {
        CGearDexnav_ShowMethod(dexnav, dexnav->shownMethods[touched - TOUCH_METHOD], FALSE);
    } else if (touched == TOUCH_STAR) {
        CGearDexnav_ShowMethod(dexnav, dexnav->method, !dexnav->special);
    } else if (touched == TOUCH_ARROW_LEFT || touched == TOUCH_ARROW_RIGHT) {
        if (pages > 1) {
            CGearDexnav_ShowPage(dexnav, (dexnav->page + (touched == TOUCH_ARROW_LEFT ? pages - 1 : 1)) % pages);
        } else {
            CGearDexnav_Unchoose(dexnav);
        }
    } else if (touched == TOUCH_NAME) {
        const DexnavEntry *entry = CGearDexnav_GetEntry(dexnav, dexnav->chosen);

        if (entry != NULL && entry->seen) {
            request->appId = FIELD_APP_POKEDEX_INFO;
            request->appParam = entry->species;
            return TRUE;
        }
    } else if (touched == TOUCH_PAGE) {
        CGearDexnav_Unchoose(dexnav);
    } else {
        u32 index = dexnav->page * GRID_CELLS + touched - TOUCH_CELL;

        if (index >= dexnav->entryCount) {
            CGearDexnav_Unchoose(dexnav);
        } else if (index != dexnav->chosen) {
            GFL_SndSEPlay(SEQ_SE_SELECT1);
            CGearDexnav_Choose(dexnav, index);
        }
    }
    return FALSE;
}

// The keys while focused (paperwhite2/cgear_focus.h): the D-pad moves the chosen Pokémon through the grid (down to a
// shorter last row, its nearest cell: the row's last, as the rows fill from the left), past its left or right edge to
// the page before or after (to the same row's far end, or the last Pokémon); SELECT shows the next method of the bar,
// wrapping, Y the star; A opens a seen Pokémon's Pokédex page, as a touch of its name
static BOOL CGearDexnav_Keys(CGearDexnav *dexnav, CGearPageRequest *request) {
    u32 keys = GCTX_HIDGetPressedKeys();
    u32 pages = (dexnav->entryCount + GRID_CELLS - 1) / GRID_CELLS;
    u32 index = dexnav->chosen;
    u32 cell = index % GRID_CELLS;
    u32 column = cell % GRID_COLUMNS;
    u32 page = dexnav->page;
    const DexnavEntry *entry;
    u32 i, method;

    if (keys & PAD_BUTTON_SELECT) {
        for (i = 0; i < dexnav->shownMethodCount && dexnav->shownMethods[i] != dexnav->method; i++) {
        }
        if (dexnav->shownMethodCount != 0) {
            method = dexnav->shownMethods[(i + 1) % dexnav->shownMethodCount];
            CGearDexnav_ShowMethod(dexnav, method,
                                   !CGearDexnav_HasPokemon(CGearDexnav_GetMethod(dexnav, method, FALSE)));
        }
        return FALSE;
    }
    if (keys & PAD_BUTTON_Y) {
        if (dexnav->shownMethodCount != 0) {
            CGearDexnav_ShowMethod(dexnav, dexnav->method, !dexnav->special);
        }
        return FALSE;
    }
    if (index == CHOSEN_NONE) {
        return FALSE;
    }
    if (keys & PAD_BUTTON_A) {
        entry = CGearDexnav_GetEntry(dexnav, index);
        if (entry->seen) {
            request->appId = FIELD_APP_POKEDEX_INFO;
            request->appParam = entry->species;
            return TRUE;
        }
        GFL_SndSEPlay(SEQ_SE_SYS_100);
        return FALSE;
    }
    switch (PaperWhite2_CGearFocus_GetDirection()) {
    case DIR_UP:
        if (cell < GRID_COLUMNS) {
            return FALSE;
        }
        index -= GRID_COLUMNS;
        break;
    case DIR_DOWN:
        if (cell >= GRID_CELLS - GRID_COLUMNS || index - column + GRID_COLUMNS >= dexnav->entryCount) {
            return FALSE;
        }
        index += GRID_COLUMNS;
        break;
    case DIR_LEFT:
        if (column != 0) {
            index--;
            break;
        }
        page = (page + pages - 1) % pages;
        index = page * GRID_CELLS + cell + GRID_COLUMNS - 1;
        break;
    case DIR_RIGHT:
        if (column != GRID_COLUMNS - 1 && index + 1 < dexnav->entryCount) {
            index++;
            break;
        }
        page = (page + 1) % pages;
        index = page * GRID_CELLS + cell - column;
        break;
    default:
        return FALSE;
    }
    if (page != dexnav->page) {
        if (pages < 2) {
            return FALSE;
        }
        CGearDexnav_ShowPage(dexnav, page);
    } else {
        GFL_SndSEPlay(SEQ_SE_SELECT1);
    }
    CGearDexnav_Choose(dexnav, index < dexnav->entryCount ? index : dexnav->entryCount - 1);
    return FALSE;
}

// ------------------------------------------------------------------------------------------------ The page

// The Area sheet's rows with the grey copies' colours METHOD_GREY_DARKEN darker, over the bars' (the status icons'
// colours, which use none of them, stay as they are): the method bar's grey icons show on the bar
static void CGearDexnav_DarkenGreys(CGearDexnav *dexnav) {
    u16 *colours = (u16 *)dexnav->areaIconHeader;
    u32 i;

    for (i = 0; i < AREA_ICON_ROWS_OFFSET / sizeof(u16); i++) {
        u32 grey = colours[i] & 0x1f;

        if (colours[i] == (grey | grey << 5 | grey << 10) && grey >= AREA_GREY_DARK && grey <= AREA_GREY_LIGHT) {
            grey -= METHOD_GREY_DARKEN;
            colours[i] = grey | grey << 5 | grey << 10;
        }
    }
    DC_FlushRange(dexnav->areaIconHeader, AREA_ICON_ROWS_OFFSET);
    GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, dexnav->areaIconHeader, AREA_ICON_ROWS_OFFSET,
                              CGEAR_PAGE_ROW_ICONS * CGEAR_PALETTE_SIZE);
}

CGearDexnav *CGearDexnav_Create(CGearPageContext *context, CGearSettings *settings) {
    CGearDexnav *dexnav =
        GFL_HeapAllocate(context->heapId, sizeof(CGearDexnav), TRUE, "paperwhite2_cgear_dexnav.c", __LINE__);
    ArcTool *arc = GFL_ArcSysCreateFileHandle(ARCID_POKEICON, context->heapId);
    ClActorSetup setup;
    u32 barChar;
    u32 i;

    dexnav->context = context;
    dexnav->settings = settings;

    // The marks: the cursor on its BG, the arrows and the star's three states on the bezel's BG
    dexnav->marks = CGearArt_Read(context->arc, CGEAR_ART_DEXNAV_MARKS, context->heapId);
    dexnav->marksChar = CGearPage_AllocChars(context, dexnav->marks->tileCount - 1);
    CGearArt_LoadTiles(dexnav->marks, CGEAR_BG_LAYER, dexnav->marksChar);
    // Its colours from the piece, in main RAM: a DMA can't read the stack (DTCM)
    CGearTheme_Apply(dexnav->marks->colours, dexnav->marks->paletteCount, context->theme);
    GFL_BGSysUploadStdPalette(CGEAR_BG_LAYER, dexnav->marks->colours, CGEAR_PALETTE_SIZE,
                              CGEAR_PAGE_ROW_MARKS * CGEAR_PALETTE_SIZE);
    CGearArt_Put(dexnav->marks, CGEAR_BG_LAYER, dexnav->marksChar, CGEAR_PAGE_ROW_MARKS, 0, 0, MARK_CURSOR_X, 0,
                 CURSOR_TILES, CURSOR_TILES);

    // The canvases: the info bar's text over the art, its ball, the method bar's icons, the icons past the OBJs' rows;
    // and the Area sheet's and the Evo page's icons
    CGearCanvas_Init(&dexnav->info, CGEAR_BG_ART, BAR_CANVAS_X, INFO_CANVAS_Y, BAR_CANVAS_WIDTH, INFO_CANVAS_HEIGHT,
                     CGearPage_AllocChars(context, BAR_CANVAS_WIDTH * INFO_CANVAS_HEIGHT), CGEAR_ROW_ART,
                     context->heapId);
    CGearCanvas_SetArt(&dexnav->info, context->art, BAR_CANVAS_X, INFO_CANVAS_Y, CGEAR_ROW_ART);
    CGearCanvas_Init(&dexnav->ball, CGEAR_BG_BEZEL, BAR_CANVAS_X, INFO_BAR_Y, BALL_SIZE_TILES, BALL_CANVAS_HEIGHT,
                     CGearPage_AllocChars(context, BALL_SIZE_TILES * BALL_CANVAS_HEIGHT), CGEAR_PAGE_ROW_BALLS,
                     context->heapId);
    CGearCanvas_Init(&dexnav->methods, CGEAR_BG_BEZEL, BAR_CANVAS_X, METHOD_BAR_Y, BAR_CANVAS_WIDTH, 3,
                     CGearPage_AllocChars(context, BAR_CANVAS_WIDTH * 3), CGEAR_PAGE_ROW_MARKS, context->heapId);
    CGearCanvas_Init(&dexnav->empty, CGEAR_BG_ART, EMPTY_CANVAS_X, EMPTY_CANVAS_Y, EMPTY_CANVAS_WIDTH,
                     EMPTY_CANVAS_HEIGHT, CGearPage_AllocChars(context, EMPTY_CANVAS_WIDTH * EMPTY_CANVAS_HEIGHT),
                     CGEAR_ROW_ART, context->heapId);
    CGearCanvas_SetArt(&dexnav->empty, context->art, EMPTY_CANVAS_X, EMPTY_CANVAS_Y, CGEAR_ROW_ART);
    for (i = 0; i < BG_ICON_ROWS; i++) {
        CGearCanvas_Init(&dexnav->iconCanvases[i], CGEAR_BG_BEZEL, 0, 0, ICON_CANVAS_WIDTH, ICON_TILES,
                         CGearPage_AllocChars(context, ICON_CANVAS_WIDTH * ICON_TILES), CGEAR_PAGE_ROW_POKEMON + i,
                         context->heapId);
        dexnav->iconCanvasCells[i] = ICON_ROW_NONE;
    }
    GFL_ArcSysReadRange(dexnav->areaIconHeader, ARCID_POKEDEX_GRA, AREA_ICONS_FILE, 0, AREA_ICON_TILES_OFFSET);
    CGearDexnav_DarkenGreys(dexnav);
    GFL_ArcSysReadRange(dexnav->balls, ARCID_POKEDEX_GRA, EVO_BALLS_FILE, 0, sizeof(dexnav->balls));
    GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, dexnav->balls, CGEAR_PALETTE_SIZE,
                              CGEAR_PAGE_ROW_BALLS * CGEAR_PALETTE_SIZE);

    // The icons: an OBJ for each cell, all on one character resource, a cell's first frame each and the chosen one's
    // second after them
    dexnav->iconCells =
        ClActSys_LoadCellAnims(arc, PokeIcon_GetCellFile_Sub(), getOBJTileMapping_SubEng(), context->heapId);
    GFL_ArcToolFree(arc);
    dexnav->iconChars = ClActSys_AllocChars((GRID_CELLS + 1) * ICON_FRAME_SIZE, CLACT_VRAM_SUB, context->heapId);
    MI_CpuFill8(&setup, 0, sizeof(ClActorSetup));
    setup.bgPriority = 1;
    for (i = 0; i < GRID_CELLS; i++) {
        setup.x = CGearDexnav_GetCellX(i) + CGEAR_ICON_OBJ_LEFT;
        setup.y = CGearDexnav_GetCellY(i) + CGEAR_ICON_OBJ_TOP;
        dexnav->icons[i] = ClActor_Create(context->unit, dexnav->iconChars, context->palette, dexnav->iconCells, &setup,
                                          CLACT_SURFACE_SUB, context->heapId);
        ClActor_SetAutoAnim(dexnav->icons[i], FALSE);
        ClActor_SetVisible(dexnav->icons[i], FALSE);
    }

    CGearDexnav_BuildLists(dexnav);
    CGearDexnav_ChooseMethod(dexnav);
    CGearDexnav_DrawAll(dexnav);
    CGearDexnav_Animate(dexnav, TRUE);
    return dexnav;
}

void CGearDexnav_Free(CGearDexnav *dexnav) {
    u32 i;

    for (i = 0; i < GRID_CELLS; i++) {
        ClActor_Delete(dexnav->icons[i]);
    }
    ClActSys_FreeChars(dexnav->iconChars);
    ClActSys_FreeCellAnims(dexnav->iconCells);
    for (i = 0; i < BG_ICON_ROWS; i++) {
        CGearCanvas_Free(&dexnav->iconCanvases[i]);
    }
    CGearCanvas_Free(&dexnav->empty);
    CGearCanvas_Free(&dexnav->methods);
    CGearCanvas_Free(&dexnav->ball);
    CGearCanvas_Free(&dexnav->info);
    GFL_HeapFree(dexnav->marks);
    GFL_HeapFree(dexnav);
}

// Whether the zone or the conditions changed since the lists were built
static BOOL CGearDexnav_HasChanged(CGearDexnav *dexnav) {
    CGearPageContext *context = dexnav->context;
    u8 season, period, weatherGroup;

    CGearBars_GetConditions(context->gameData, &season, &period, &weatherGroup);
    return dexnav->zone != PlayerState_GetZoneID(GameData_GetPlayerState(context->gameData)) ||
           dexnav->area != PaperWhite2_Encounters_GetCurrentAreaId() || dexnav->season != season ||
           dexnav->period != period || dexnav->weatherGroup != weatherGroup;
}

BOOL CGearDexnav_Update(CGearDexnav *dexnav, BOOL active, CGearPageRequest *request) {
    BOOL loaded = FALSE;

    // The chosen icon's second frame, an update after no OBJ shows its characters
    if (dexnav->chosenPending) {
        CGearDexnav_LoadChosenFrame(dexnav);
        loaded = TRUE;
    }
    if (++dexnav->checkWait >= CHECK_FRAMES) {
        dexnav->checkWait = 0;
        if (CGearDexnav_HasChanged(dexnav)) {
            CGearDexnav_BuildLists(dexnav);
            CGearDexnav_ChooseMethod(dexnav);
            CGearDexnav_DrawAll(dexnav);
            return FALSE;
        }
        if (PaperWhite2_EncounterChain_GetCount() != dexnav->chainCount ||
            PaperWhite2_EncounterChain_GetSpecies() != dexnav->chainSpecies) {
            CGearDexnav_DrawInfo(dexnav);
            CGearScreens_Queue(CGEAR_BG_BEZEL);
        }
    }
    // One icon a frame
    while (dexnav->nextCell < GRID_CELLS) {
        u32 cell = dexnav->nextCell++;

        if (dexnav->cellRows[cell] == ICON_ROW_NONE &&
            CGearDexnav_GetEntry(dexnav, dexnav->page * GRID_CELLS + cell) != NULL) {
            CGearDexnav_LoadCell(dexnav, cell);
            loaded = TRUE;
            break;
        }
    }
    CGearDexnav_Animate(dexnav, loaded);
    // Focused, a Pokémon is always chosen (the first of the page shown, after the method or the page changes), which
    // the keys move; the focus's end leaves none
    if (dexnav->context->focused) {
        dexnav->focused = TRUE;
        if (dexnav->chosen == CHOSEN_NONE && dexnav->entryCount != 0) {
            CGearDexnav_Choose(dexnav, dexnav->page * GRID_CELLS);
        }
        if (CGearDexnav_Keys(dexnav, request)) {
            return TRUE;
        }
    } else if (dexnav->focused) {
        dexnav->focused = FALSE;
        CGearDexnav_Unchoose(dexnav);
    }
    if (!active) {
        return FALSE;
    }
    return CGearDexnav_Touch(dexnav, request);
}
