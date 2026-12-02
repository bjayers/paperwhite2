// The pages' names in overlay 84 (paperwhite2/cgear_pages.h), before its headers
#define CGEAR_PAGES_POCKET

#include "types.h"
#include "app/bag_item_order.h"
#include "constants/arc.h"
#include "constants/bag.h"
#include "constants/items.h"
#include "constants/sound.h"
#include "field/app_call.h"
#include "field/field.h"
#include "field/field_actor.h"
#include "field/field_script.h"
#include "field/field_script_event.h"
#include "field/item_use_block.h"
#include "field/itemuse_event.h"
#include "field/player_action.h"
#include "field/shortcut_menu.h"
#include "gfl/arc.h"
#include "gfl/bg_sys.h"
#include "gfl/clact.h"
#include "gfl/heap.h"
#include "gfl/sound.h"
#include "gfl/touchpanel.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nnsys/g2d.h"
#include "paperwhite2/cgear_event.h"
#include "paperwhite2/cgear_pages.h"
#include "pml/item.h"
#include "save/bag.h"
#include "save/encounter.h"
#include "save/save_control.h"
#include "system/game_data.h"
#include "system/game_event.h"
#include "system/game_system.h"
#include "system/poke_icon.h"
#include "system/printsys.h"
#include "system/shortcut_util.h"
#include "system/wordset.h"
#include "text/system/dexnav.h"

// Paper White 2: the C-Gear's Pocket page: the bag's Free Space as the bag shows it (every item, in the order of their
// names), each item's icon on a hexagon blended over the grid: a wide one with its count for an item the bag stacks, a
// short one for a key item, a TM or an HM. Up to three rows of as many as fit, each row centred and the rows centred
// in the area between the bars to the pixel, the hexagons edge to edge (their padding is drawn inside them); arrows
// page through more. A Repel's count is its steps left while one lasts, in the game's yellow at 50 or fewer and red at
// 20 or fewer. Touching an item uses it by its kind (PaperWhite2_CGearEvent_UseItem); the art's bar of the bag's
// pockets opens the bag on the pocket touched. See include/paperwhite2/cgear_pages.h

// The bar of the bag's pockets' buttons in the art (tiles), above the tab bar
#define POCKET_BAR_Y 18
#define POCKET_BAR_HEIGHT 3
// The items' area (pixels): between the arrows across, and down between the art's status bar (to y 25) and the
// pockets' bar. The hexagons are edge to edge, each row centred across and the block of rows centred down, to the
// pixel: a slot's place is in pixels
#define AREA_LEFT 8
#define AREA_WIDTH 240
#define AREA_TOP 26
#define AREA_BOTTOM (POCKET_BAR_Y * 8)
#define ROW_COUNT 3
#define HEX_HEIGHT 32
#define WIDE_WIDTH 64
#define SHORT_WIDTH 40
// The hexagons are BG cells on CGEAR_BG_LAYER. Down, a row is 32 pixels, so the block's top moves by 16 a row and is
// the same distance under the 8 pixel grid whatever the rows (37, 53 or 69 for three, two or one: 5 under it): the
// layer is scrolled by LAYER_SHIFT and its cells' rows are the grid's above. Across, a row is a sum of 64 and 40, so
// its centred left edge is on the grid or 4 pixels right of it: the rows 4 off take the hexagons' copies 4 pixels
// right (MARK_*_SHIFTED_X), which tools/paperwhite2/cgear_pages.py adds to pocket_marks.png's
#define LAYER_SHIFT (((AREA_TOP + AREA_BOTTOM - HEX_HEIGHT) / 2) % 8)
#define HEX_ROWS (HEX_HEIGHT / 8)
#define LAYER_TOP_ROW (AREA_TOP / 8)
#define LAYER_ROWS (AREA_BOTTOM / 8 - LAYER_TOP_ROW)
// The most items a page holds (three rows of short hexagons) and the most with a count (three rows of wide ones)
#define SLOT_MAX (ROW_COUNT * (AREA_WIDTH / SHORT_WIDTH))
#define WIDE_MAX (ROW_COUNT * (AREA_WIDTH / WIDE_WIDTH))
// The Repels, the items whose count can be steps
#define STEPS_MAX 3

// pocket_marks.png as packed (tiles): the wide hexagon 8 by 4 at 0, 0, the short one 5 by 4 at 8, 0, the arrows 1 by 2
// at 13, 0 and 14, 0; then the tool's: the hexagons 4 pixels right, the wide one 9 by 4 at 15, 0 and the short one 6 by
// 4 at 24, 0, and the columns where two of those meet in a row (the first's last 4 pixels beside the second's first 4),
// 1 by 4 from 30, 0: wide then wide, wide then short, short then wide, short then short
#define MARK_WIDE_X 0
#define MARK_SHORT_X 8
#define MARK_ARROW_LEFT_X 13
#define MARK_ARROW_RIGHT_X 14
#define MARK_WIDE_SHIFTED_X 15
#define MARK_SHORT_SHIFTED_X 24
#define MARK_JOIN_X 30
#define MARK_JOIN_SHORT_FIRST 2
#define MARK_JOIN_SHORT_SECOND 1

// The pockets' buttons in the art's bar, from the left in the bag's order (BAG_POCKET_ITEMS to BAG_POCKET_FREE_SPACE):
// Items, Medicine, TMs & HMs, Berries, Key Items, Free Space. Their edges (pixels) are halfway between the art's icons
// (their middles at x 52, 81, 111, 143, 173 and 203), the outer ones where the bar's slanted ends are at its middle
#define POCKET_BUTTON_COUNT (BAG_POCKET_FREE_SPACE + 1)
static const u8 sPocketButtonEdges[POCKET_BUTTON_COUNT + 1] = { 24, 67, 96, 127, 158, 188, 232 };

// The arrows' cells on the bezel's BG, at the screen's edges, and their touch areas (pixels)
#define ARROW_Y 10
#define ARROW_LEFT_COLUMN 0
#define ARROW_RIGHT_COLUMN 31
#define ARROW_TOUCH_WIDTH 8
#define ARROW_TOUCH_TOP 64
#define ARROW_TOUCH_HEIGHT 48

// In a hexagon (pixels): the icon's 32 by 32 square, its art the upper-left 24 by 24, at 8, 4, so that the art is in
// the short hexagon's middle and at the wide one's left. On the bezel's BG an icon is a canvas of the 4 by 4 cells
// round its art wherever the hexagon is (the art's 24 pixels from LAYER_SHIFT + 4 down cover 4 rows, and from 8 or
// 12 across 3 or 4 columns)
#define ICON_X 8
#define ICON_Y 4
#define ICON_TILES 4
#define ICON_FRAME_SIZE CGEAR_ICON_FRAME_SIZE
#define ICON_ART_SIZE 24
#define ICON_CANVAS_WIDTH 4
#define ICON_CANVAS_HEIGHT 4
// A wide hexagon's count: its text from the hexagon's x 34, its box from y 11 (its middle at the hexagon's), the small
// font CGEAR_FONT_DROP lower; its canvas the 4 by 2 cells from the one with the text's first pixel (the letters, 10
// rows from the box's top + CGEAR_FONT_DROP, end in its second row, and "x999" fits in its 32 pixels from x 6)
#define COUNT_TEXT_LEFT 34
#define COUNT_TEXT_TOP (11 + CGEAR_FONT_DROP)
#define COUNT_WIDTH 4
#define COUNT_HEIGHT 2
// With the Free Space empty, two lines in the middle of the items' area over the art, in its colours 1 and 2: their
// canvas, columns 1-30 of rows 9-11, and the lines (EMPTY_LINE_HEIGHT apart) with their letters' pixels in the middle
// of the area, half a pixel high: the small font's letters start where it is printed, and the second line's
// descenders end EMPTY_INK_HEIGHT rows from the first's top (the screen's y 76-92)
#define EMPTY_CANVAS_X 1
#define EMPTY_CANVAS_Y 9
#define EMPTY_CANVAS_WIDTH 30
#define EMPTY_CANVAS_HEIGHT 3
#define EMPTY_LINE_HEIGHT 10
#define EMPTY_INK_HEIGHT 17
#define EMPTY_TEXT_Y ((AREA_TOP + AREA_BOTTOM - EMPTY_INK_HEIGHT) / 2 - EMPTY_CANVAS_Y * 8)
// The Repel's steps: in the art's colours above 50, the game's yellow at 50 or fewer and red at 20 or fewer
#define STEPS_YELLOW 50
#define STEPS_RED 20
#define STEPS_YELLOW_COLOR PRINT_COLOR(CGEAR_GAME_HP_YELLOW, 6, 0)
#define STEPS_RED_COLOR PRINT_COLOR(CGEAR_GAME_HP_RED, 6, 0)

// The icons' palettes: the OBJ rows, then BG rows on the bezel's BG for the icons past them (as the DexNav page's);
// icons with the same palette file share a row
#define OBJ_ICON_ROWS 16
#define BG_ICON_ROWS (CGEAR_PAGE_ROW_POKEMON_END - CGEAR_PAGE_ROW_POKEMON)
#define ICON_ROW_NONE 0xff
#define CANVAS_NONE 0xff

// The field actions (PlayerActionPerms) of the items the bag leaves to use on the field, as ItemMenu_UseEscapeRope and
// ItemMenu_UseHoney check them
#define FIELD_ACTION_ESCAPE_ROPE 3
#define FIELD_ACTION_HONEY 4

// How often the page checks the Free Space and the counts
#define CHECK_FRAMES 30

// The touch areas
enum {
    TOUCH_ARROW_LEFT,
    TOUCH_ARROW_RIGHT,
    TOUCH_POCKET,
    TOUCH_SLOT = TOUCH_POCKET + POCKET_BUTTON_COUNT,
    TOUCH_COUNT = TOUCH_SLOT + SLOT_MAX,
};

typedef struct {
    // The item's index in the list, its hexagon's place (pixels) and whether it is wide
    u16 entry;
    u8 x;
    u8 y;
    u8 wide;
    // Its palette row (ICON_ROW_NONE while not loaded) and palette file, its count's and steps' canvases (CANVAS_NONE
    // for none), and what its text shows (the count, or the steps plus STEPS_SHOWN)
    u8 row;
    u16 paletteFile;
    u8 countCanvas;
    u8 stepsCanvas;
    u16 shown;
} CGearPocketSlot;

// A slot's shown value of steps, beside a count (up to 999)
#define STEPS_SHOWN 0x8000

struct CGearPocket {
    CGearPageContext *context;
    BagSave *bag;
    EncountSave *encount;
    // The Free Space's items in the bag's order, and how many
    BagItem *entries;
    u16 entryCount;
    // The page shown, the pages and the page's first item
    u16 page;
    u16 pageCount;
    CGearPocketSlot slots[SLOT_MAX];
    u8 slotCount;
    // The next slot whose icon to load, one a frame; whether the slots' text waits for the next update (after the
    // VBlank that cleared the page before)
    u8 nextSlot;
    u8 textPending;
    u8 checkWait;
    // The Repel's steps shown, 0 for none lasting
    u8 shownSteps;
    u8 countsUsed;
    u8 stepsUsed;
    CGearArtPiece *marks;
    u32 marksChar;
    CGearCanvas counts[WIDE_MAX];
    CGearCanvas steps[STEPS_MAX];
    // The empty Free Space's text, and whether it shows
    CGearCanvas empty;
    u8 emptyShown;
    CGearCanvas iconCanvases[BG_ICON_ROWS];
    u8 iconCanvasSlots[BG_ICON_ROWS];
    ClActor *icons[SLOT_MAX];
    u32 iconChars;
    u32 iconCells;
    // The item icons' archive, open while the page shows
    ArcTool *iconArc;
    // An icon's characters and colours, kept in main RAM for the DMA
    u8 iconPixels[ICON_FRAME_SIZE];
    u16 iconColours[16];
    TouchRect rects[TOUCH_COUNT + 1];
};

static const u16 sItemNameOrder[ITEM_LAST + 1] = BAG_ITEM_NAME_ORDER_INIT;

static BOOL CGearPocket_IsRepel(u32 item) {
    return item == ITEM_REPEL || item == ITEM_SUPER_REPEL || item == ITEM_MAX_REPEL;
}

// The Repel's steps left, 0 for none lasting
static u32 CGearPocket_GetSteps(CGearPocket *pocket) {
    return EncountSave_IsRepelDepleted(pocket->encount) ? 0 : pocket->encount->repelSteps;
}

// ------------------------------------------------------------------------------------------------ The list

// The Free Space's items with their counts, sorted as the bag's Free Space shows every item (BagItemList_SortByName);
// the caller frees the list
static BagItem *CGearPocket_ReadList(CGearPocket *pocket, u16 *count) {
    BagItem *list;
    u32 item, n = 0;
    s32 i, j;

    for (item = 1; item <= ITEM_LAST; item++) {
        if (BagSave_IsItemFreeSpaceBit(pocket->bag, item) && BagSave_GetExistingItemCount(pocket->bag, item) != 0) {
            n++;
        }
    }
    list = GFL_HeapAllocate(pocket->context->heapId, (n + 1) * sizeof(BagItem), FALSE, "paperwhite2_cgear_pocket.c",
                            __LINE__);
    n = 0;
    for (item = 1; item <= ITEM_LAST; item++) {
        u32 itemCount;

        if (!BagSave_IsItemFreeSpaceBit(pocket->bag, item)) {
            continue;
        }
        itemCount = BagSave_GetExistingItemCount(pocket->bag, item);
        if (itemCount == 0) {
            continue;
        }
        // Into its place by its name's order, then its number
        for (i = n; i > 0; i--) {
            u32 other = list[i - 1].item;

            if (sItemNameOrder[other] < sItemNameOrder[item] ||
                (sItemNameOrder[other] == sItemNameOrder[item] && other < item)) {
                break;
            }
        }
        for (j = n; j > i; j--) {
            list[j] = list[j - 1];
        }
        list[i].item = item;
        list[i].count = itemCount;
        n++;
    }
    *count = n;
    return list;
}

// Whether an item has the wide hexagon with its count: those the bag stacks, not key items, TMs and HMs
static BOOL CGearPocket_IsWide(CGearPocket *pocket, u32 item) {
    u32 bagPocket = BagSave_GetExistingItemPocket(pocket->bag, item);

    return bagPocket != BAG_POCKET_KEY_ITEMS && bagPocket != BAG_POCKET_TMS_HMS;
}

// Lays out a page from its first item into slots (NULL to count only): up to ROW_COUNT rows of as many as fit, each
// centred across and the block of rows down, to the pixel. Returns how many items it holds
static u32 CGearPocket_LayOut(CGearPocket *pocket, u32 first, CGearPocketSlot *slots) {
    u32 rowStarts[ROW_COUNT + 1];
    u32 rowWidths[ROW_COUNT];
    u32 rows = 0, index = first, width = 0;
    u32 r, i, x, top;

    rowStarts[0] = first;
    while (index < pocket->entryCount) {
        u32 itemWidth = CGearPocket_IsWide(pocket, pocket->entries[index].item) ? WIDE_WIDTH : SHORT_WIDTH;

        if (width + itemWidth > AREA_WIDTH) {
            rowWidths[rows++] = width;
            if (rows == ROW_COUNT) {
                break;
            }
            rowStarts[rows] = index;
            width = 0;
        }
        width += itemWidth;
        index++;
    }
    if (rows < ROW_COUNT && width != 0) {
        rowWidths[rows++] = width;
    }
    rowStarts[rows] = index;
    if (slots == NULL) {
        return index - first;
    }
    top = (AREA_TOP + AREA_BOTTOM - rows * HEX_HEIGHT) / 2;
    for (r = 0; r < rows; r++) {
        x = AREA_LEFT + (AREA_WIDTH - rowWidths[r]) / 2;
        for (i = rowStarts[r]; i < rowStarts[r + 1]; i++) {
            CGearPocketSlot *slot = &slots[i - first];

            slot->entry = i;
            slot->x = x;
            slot->y = top + r * HEX_HEIGHT;
            slot->wide = CGearPocket_IsWide(pocket, pocket->entries[i].item);
            x += slot->wide ? WIDE_WIDTH : SHORT_WIDTH;
        }
    }
    return index - first;
}

// The first item of a page, and the pages
static u32 CGearPocket_GetPageStart(CGearPocket *pocket, u32 page, u32 *pages) {
    u32 start = 0, n = 0, found = 0;

    do {
        if (n == page) {
            found = start;
        }
        start += CGearPocket_LayOut(pocket, start, NULL);
        n++;
    } while (start < pocket->entryCount);
    *pages = n;
    return found;
}

// ------------------------------------------------------------------------------------------------ Drawing

// A wide slot's text: the count, or a Repel's steps while one lasts (in the art's colours above STEPS_YELLOW, the
// game's yellow and red on the bezel's BG at or below it). Drawn when what it shows changed
static void CGearPocket_DrawText(CGearPocket *pocket, CGearPocketSlot *slot, BOOL force) {
    CGearPageContext *context = pocket->context;
    const BagItem *entry = &pocket->entries[slot->entry];
    u32 steps = CGearPocket_IsRepel(entry->item) ? CGearPocket_GetSteps(pocket) : 0;
    u16 shown = steps != 0 ? STEPS_SHOWN + steps : entry->count;
    CGearCanvas *count;
    int x, y;

    if (slot->countCanvas == CANVAS_NONE || (shown == slot->shown && !force)) {
        return;
    }
    slot->shown = shown;
    count = &pocket->counts[slot->countCanvas];
    x = slot->x + COUNT_TEXT_LEFT - count->x * 8;
    y = slot->y + COUNT_TEXT_TOP - count->y * 8;
    CGearCanvas_Clear(count);
    if (slot->stepsCanvas != CANVAS_NONE) {
        CGearCanvas_Clear(&pocket->steps[slot->stepsCanvas]);
    }
    if (steps == 0) {
        WordSetNumber(context->wordSet, 0, entry->count, 3, NUM_PAD_NONE, TRUE);
        CGearCanvas_Print(count, context->font, CGearPage_Format(context, Dexnav_Text_CGearPocketCount), x, y,
                          CGEAR_TEXT_COLOR, FALSE);
    } else {
        WordSetNumber(context->wordSet, 0, steps, 3, NUM_PAD_NONE, TRUE);
        if (steps > STEPS_YELLOW) {
            CGearCanvas_Print(count, context->font, CGearPage_Format(context, Dexnav_Text_CGearPocketSteps), x, y,
                              CGEAR_TEXT_COLOR, FALSE);
        } else {
            CGearCanvas_Print(&pocket->steps[slot->stepsCanvas], context->font,
                              CGearPage_Format(context, Dexnav_Text_CGearPocketSteps), x, y,
                              steps > STEPS_RED ? STEPS_YELLOW_COLOR : STEPS_RED_COLOR, FALSE);
        }
    }
    CGearCanvas_Flush(count);
    if (slot->stepsCanvas != CANVAS_NONE) {
        CGearCanvas_Flush(&pocket->steps[slot->stepsCanvas]);
    }
    CGearScreens_Queue(CGEAR_BG_ART);
    CGearScreens_Queue(CGEAR_BG_BEZEL);
}

// The empty Free Space's two lines, centred, while it has no item (the page's clear puts the art back once it has one,
// before the counts that may take those cells)
static void CGearPocket_DrawEmpty(CGearPocket *pocket, BOOL force) {
    static const u16 lines[] = { Dexnav_Text_CGearPocketEmpty, Dexnav_Text_CGearPocketEmptyHint };
    CGearPageContext *context = pocket->context;
    CGearCanvas *canvas = &pocket->empty;
    u32 i;

    if (pocket->entryCount != 0 || (pocket->emptyShown && !force)) {
        return;
    }
    pocket->emptyShown = TRUE;
    CGearCanvas_Clear(canvas);
    for (i = 0; i < NELEMS(lines); i++) {
        const StrBuf *text = CGearPage_Format(context, lines[i]);

        CGearCanvas_Print(canvas, context->font, text,
                          (EMPTY_CANVAS_WIDTH * 8 - (int)GFL_FontGetBlockWidth(text, context->font, 0)) / 2,
                          EMPTY_TEXT_Y + i * EMPTY_LINE_HEIGHT, CGEAR_TEXT_COLOR, FALSE);
    }
    CGearCanvas_Flush(canvas);
    CGearScreens_Queue(CGEAR_BG_ART);
}

static void CGearPocket_DrawTexts(CGearPocket *pocket, BOOL force) {
    u32 i;

    for (i = 0; i < pocket->slotCount; i++) {
        CGearPocket_DrawText(pocket, &pocket->slots[i], force);
    }
    CGearPocket_DrawEmpty(pocket, force);
}

// Clears what the page shown drew: the icons (hidden, their BG canvases' cells cleared), the counts' and steps' cells
// and the empty Free Space's text (the art back in them), the hexagons and the arrows. On the screen from the next
// VBlank
static void CGearPocket_Clear(CGearPocket *pocket) {
    const CGearArtPiece *art = pocket->context->art;
    u32 i;

    for (i = 0; i < SLOT_MAX; i++) {
        ClActor_SetVisible(pocket->icons[i], FALSE);
    }
    for (i = 0; i < BG_ICON_ROWS; i++) {
        CGearCanvas *canvas = &pocket->iconCanvases[i];

        if (pocket->iconCanvasSlots[i] != CANVAS_NONE) {
            GFL_BGSysFillScrArea(CGEAR_BG_BEZEL, 0, canvas->x, canvas->y, canvas->width, canvas->height, 0);
            pocket->iconCanvasSlots[i] = CANVAS_NONE;
        }
    }
    for (i = 0; i < pocket->countsUsed; i++) {
        CGearCanvas *canvas = &pocket->counts[i];

        GFL_BGSysFillScrArea(CGEAR_BG_ART, 0, canvas->x, canvas->y, COUNT_WIDTH, COUNT_HEIGHT, 0);
        CGearArt_Put(art, CGEAR_BG_ART, CGEAR_PAGE_ART_FIRST_CHAR, CGEAR_ROW_ART, canvas->x, canvas->y, canvas->x,
                     canvas->y, COUNT_WIDTH, COUNT_HEIGHT);
    }
    for (i = 0; i < pocket->stepsUsed; i++) {
        CGearCanvas *canvas = &pocket->steps[i];

        GFL_BGSysFillScrArea(CGEAR_BG_BEZEL, 0, canvas->x, canvas->y, COUNT_WIDTH, COUNT_HEIGHT, 0);
    }
    if (pocket->emptyShown) {
        GFL_BGSysFillScrArea(CGEAR_BG_ART, 0, EMPTY_CANVAS_X, EMPTY_CANVAS_Y, EMPTY_CANVAS_WIDTH, EMPTY_CANVAS_HEIGHT,
                             0);
        CGearArt_Put(art, CGEAR_BG_ART, CGEAR_PAGE_ART_FIRST_CHAR, CGEAR_ROW_ART, EMPTY_CANVAS_X, EMPTY_CANVAS_Y,
                     EMPTY_CANVAS_X, EMPTY_CANVAS_Y, EMPTY_CANVAS_WIDTH, EMPTY_CANVAS_HEIGHT);
        pocket->emptyShown = FALSE;
    }
    GFL_BGSysFillScrArea(CGEAR_BG_LAYER, 0, 0, LAYER_TOP_ROW, 32, LAYER_ROWS, 0);
    GFL_BGSysFillScrArea(CGEAR_BG_BEZEL, 0, ARROW_LEFT_COLUMN, ARROW_Y, 1, 2, 0);
    GFL_BGSysFillScrArea(CGEAR_BG_BEZEL, 0, ARROW_RIGHT_COLUMN, ARROW_Y, 1, 2, 0);
    pocket->countsUsed = 0;
    pocket->stepsUsed = 0;
    pocket->slotCount = 0;
}

// Puts a slot's hexagon on the layer: the piece itself in a row on the 8 pixel grid; in a row 4 pixels off it, its copy
// 4 pixels right (a cell more), and where it meets the row's slot before, the column the two share
static void CGearPocket_PutHexagon(CGearPocket *pocket, const CGearPocketSlot *slot, const CGearPocketSlot *before) {
    u32 x = slot->x / 8;
    u32 y = (slot->y - LAYER_SHIFT) / 8;
    u32 width = (slot->wide ? WIDE_WIDTH : SHORT_WIDTH) / 8;

    if (slot->x % 8 == 0) {
        CGearArt_Put(pocket->marks, CGEAR_BG_LAYER, pocket->marksChar, CGEAR_PAGE_ROW_MARKS, x, y,
                     slot->wide ? MARK_WIDE_X : MARK_SHORT_X, 0, width, HEX_ROWS);
        return;
    }
    CGearArt_Put(pocket->marks, CGEAR_BG_LAYER, pocket->marksChar, CGEAR_PAGE_ROW_MARKS, x, y,
                 slot->wide ? MARK_WIDE_SHIFTED_X : MARK_SHORT_SHIFTED_X, 0, width + 1, HEX_ROWS);
    if (before != NULL && before->y == slot->y) {
        CGearArt_Put(pocket->marks, CGEAR_BG_LAYER, pocket->marksChar, CGEAR_PAGE_ROW_MARKS, x, y,
                     MARK_JOIN_X + (before->wide ? 0 : MARK_JOIN_SHORT_FIRST) +
                         (slot->wide ? 0 : MARK_JOIN_SHORT_SECOND),
                     0, 1, HEX_ROWS);
    }
}

// Shows a page: its hexagons and the arrows from the next VBlank, the slots' text and their icons in the updates after
// it (so that no character an earlier page's cell still shows is written before that VBlank)
static void CGearPocket_ShowPage(CGearPocket *pocket, u32 page) {
    u32 first, i;

    CGearPocket_Clear(pocket);
    if (pocket->entryCount == 0) {
        pocket->page = 0;
        pocket->pageCount = 0;
    } else {
        first = CGearPocket_GetPageStart(pocket, page, &i);
        pocket->pageCount = i;
        pocket->page = page;
        pocket->slotCount = CGearPocket_LayOut(pocket, first, pocket->slots);
    }
    for (i = 0; i < pocket->slotCount; i++) {
        CGearPocketSlot *slot = &pocket->slots[i];

        CGearPocket_PutHexagon(pocket, slot, i != 0 ? slot - 1 : NULL);
        slot->row = ICON_ROW_NONE;
        slot->countCanvas = CANVAS_NONE;
        slot->stepsCanvas = CANVAS_NONE;
        if (slot->wide) {
            CGearCanvas *count = &pocket->counts[pocket->countsUsed];

            slot->countCanvas = pocket->countsUsed++;
            count->x = (slot->x + COUNT_TEXT_LEFT) / 8;
            count->y = (slot->y + COUNT_TEXT_TOP) / 8;
            CGearCanvas_SetArt(count, pocket->context->art, count->x, count->y, CGEAR_ROW_ART);
            if (CGearPocket_IsRepel(pocket->entries[slot->entry].item)) {
                CGearCanvas *steps = &pocket->steps[pocket->stepsUsed];

                slot->stepsCanvas = pocket->stepsUsed++;
                steps->x = count->x;
                steps->y = count->y;
            }
        }
    }
    if (pocket->pageCount > 1) {
        CGearArt_Put(pocket->marks, CGEAR_BG_BEZEL, pocket->marksChar, CGEAR_PAGE_ROW_MARKS, ARROW_LEFT_COLUMN, ARROW_Y,
                     MARK_ARROW_LEFT_X, 0, 1, 2);
        CGearArt_Put(pocket->marks, CGEAR_BG_BEZEL, pocket->marksChar, CGEAR_PAGE_ROW_MARKS, ARROW_RIGHT_COLUMN,
                     ARROW_Y, MARK_ARROW_RIGHT_X, 0, 1, 2);
    }
    CGearScreens_Queue(CGEAR_BG_LAYER);
    CGearScreens_Queue(CGEAR_BG_ART);
    CGearScreens_Queue(CGEAR_BG_BEZEL);
    pocket->nextSlot = 0;
    pocket->textPending = TRUE;
}

// A palette row for a slot's icon: an earlier slot's with the same palette file (shared TRUE), else the next free one
// (OBJ rows first). ICON_ROW_NONE if none is left
static u32 CGearPocket_FindRow(CGearPocket *pocket, u32 index, BOOL *shared) {
    CGearPocketSlot *slot = &pocket->slots[index];
    u32 used = 0;
    u32 i;

    *shared = FALSE;
    for (i = 0; i < index; i++) {
        CGearPocketSlot *other = &pocket->slots[i];

        if (other->row == ICON_ROW_NONE) {
            continue;
        }
        if (other->paletteFile == slot->paletteFile) {
            *shared = TRUE;
            return other->row;
        }
        used |= 1 << other->row;
    }
    for (i = 0; i < OBJ_ICON_ROWS + BG_ICON_ROWS; i++) {
        if (!(used & (1 << i))) {
            return i;
        }
    }
    return ICON_ROW_NONE;
}

// Loads one slot's icon, a slot a frame, into its own characters and a palette row that no shown icon uses (a row
// shared with an earlier slot holds the same colours): an OBJ placed to the pixel, its art on the hexagon, or past the
// OBJ rows a canvas on the bezel's BG
static void CGearPocket_LoadIcon(CGearPocket *pocket, u32 index) {
    CGearPageContext *context = pocket->context;
    CGearPocketSlot *slot = &pocket->slots[index];
    u32 item = pocket->entries[slot->entry].item;
    NNSG2dCharacterData *chars;
    NNSG2dPaletteData *palette;
    BOOL shared;
    void *file;
    u32 row;

    slot->paletteFile = GetItemGraphicsDatID(item, ITEM_FILE_ICON_PLTT);
    row = CGearPocket_FindRow(pocket, index, &shared);
    if (row == ICON_ROW_NONE) {
        return;
    }
    file = GFL_ArcToolReadHeapNew(pocket->iconArc, GetItemGraphicsDatID(item, ITEM_FILE_ICON_CHAR),
                                  HEAPID_TAIL(context->heapId));
    NNS_G2dGetUnpackedCharacterData(file, &chars);
    MI_CpuCopy8(chars->pRawData, pocket->iconPixels, ICON_FRAME_SIZE);
    GFL_HeapFree(file);
    file = GFL_ArcToolReadHeapNew(pocket->iconArc, slot->paletteFile, HEAPID_TAIL(context->heapId));
    NNS_G2dGetUnpackedPaletteData(file, &palette);
    MI_CpuCopy16(palette->pRawData, pocket->iconColours, CGEAR_PALETTE_SIZE);
    GFL_HeapFree(file);
    DC_FlushRange(pocket->iconColours, sizeof(pocket->iconColours));
    slot->row = row;
    if (row < OBJ_ICON_ROWS) {
        NNSG2dImagePaletteProxy proxy;
        ClActorPos pos;

        ClActSys_WriteCharData(pocket->iconChars, pocket->iconPixels, ICON_FRAME_SIZE, index * ICON_FRAME_SIZE,
                               CLACT_VRAM_SUB);
        if (!shared) {
            GXS_LoadOBJPltt(pocket->iconColours, row * CGEAR_PALETTE_SIZE, CGEAR_PALETTE_SIZE);
        }
        ClActor_GetPlttProxy(pocket->icons[index], &proxy);
        proxy.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] = row * CGEAR_PALETTE_SIZE;
        ClActor_SetPlttProxy(pocket->icons[index], &proxy);
        ClActor_SetPalette(pocket->icons[index], 0, TRUE);
        pos.x = slot->x + ICON_X + CGEAR_ICON_OBJ_LEFT;
        pos.y = slot->y + ICON_Y + CGEAR_ICON_OBJ_TOP;
        ClActor_SetSurfacePos(pocket->icons[index], &pos, CLACT_SURFACE_SUB);
        ClActor_SetVisible(pocket->icons[index], TRUE);
    } else {
        u32 canvasIndex = row - OBJ_ICON_ROWS;
        CGearCanvas *canvas = &pocket->iconCanvases[canvasIndex];

        if (!shared) {
            GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, pocket->iconColours, CGEAR_PALETTE_SIZE,
                                      (CGEAR_PAGE_ROW_POKEMON + canvasIndex) * CGEAR_PALETTE_SIZE);
        }
        // The 4 by 4 cells from the art's first row and back from its last column: in a row on the grid the hexagon's
        // columns 0-3, clear of a wide one's Repel steps (from column 4); in a row 4 pixels off columns 1-4, which a
        // wide one's steps would share, but a wide one there has at most three others in its row (an odd number of
        // short ones), so it is never the page's 17th or 18th item, the only ones on the BG
        canvas->x = (slot->x + ICON_X + ICON_ART_SIZE - 1) / 8 + 1 - ICON_CANVAS_WIDTH;
        canvas->y = (slot->y + ICON_Y) / 8;
        CGearCanvas_Clear(canvas);
        CGearCanvas_DrawImage(canvas, pocket->iconPixels, ICON_TILES, ICON_TILES, slot->x + ICON_X - canvas->x * 8,
                              slot->y + ICON_Y - canvas->y * 8, CGEAR_PAGE_ROW_POKEMON + canvasIndex, context->heapId);
        CGearCanvas_Flush(canvas);
        pocket->iconCanvasSlots[canvasIndex] = index;
        CGearScreens_Queue(CGEAR_BG_BEZEL);
    }
}

// ------------------------------------------------------------------------------------------------ Input

static void CGearPocket_SetTouchRect(TouchRect *rect, int x, int y, int width, int height) {
    rect->top = y;
    rect->bottom = y + height - 1;
    rect->left = x;
    rect->right = x + width - 1;
}

static int CGearPocket_GetTouched(CGearPocket *pocket) {
    TouchRect *rects = pocket->rects;
    u32 i;

    CGearPocket_SetTouchRect(&rects[TOUCH_ARROW_LEFT], 0, ARROW_TOUCH_TOP, ARROW_TOUCH_WIDTH, ARROW_TOUCH_HEIGHT);
    CGearPocket_SetTouchRect(&rects[TOUCH_ARROW_RIGHT], 256 - ARROW_TOUCH_WIDTH, ARROW_TOUCH_TOP, ARROW_TOUCH_WIDTH,
                             ARROW_TOUCH_HEIGHT);
    if (pocket->pageCount < 2) {
        rects[TOUCH_ARROW_LEFT].top = TOUCH_RECT_SKIP;
        rects[TOUCH_ARROW_RIGHT].top = TOUCH_RECT_SKIP;
    }
    for (i = 0; i < POCKET_BUTTON_COUNT; i++) {
        CGearPocket_SetTouchRect(&rects[TOUCH_POCKET + i], sPocketButtonEdges[i], POCKET_BAR_Y * 8,
                                 sPocketButtonEdges[i + 1] - sPocketButtonEdges[i], POCKET_BAR_HEIGHT * 8);
    }
    for (i = 0; i < SLOT_MAX; i++) {
        const CGearPocketSlot *slot = &pocket->slots[i];

        CGearPocket_SetTouchRect(&rects[TOUCH_SLOT + i], slot->x, slot->y, slot->wide ? WIDE_WIDTH : SHORT_WIDTH,
                                 HEX_HEIGHT);
        if (i >= pocket->slotCount) {
            rects[TOUCH_SLOT + i].top = TOUCH_RECT_SKIP;
        }
    }
    rects[TOUCH_COUNT].top = TOUCH_RECT_END;
    return GFL_HIDGetTouchPressedRect(rects);
}

static BOOL CGearPocket_Touch(CGearPocket *pocket, CGearPageRequest *request) {
    int touched = CGearPocket_GetTouched(pocket);

    if (touched == TOUCH_RECT_NONE) {
        return FALSE;
    }
    if (touched == TOUCH_ARROW_LEFT || touched == TOUCH_ARROW_RIGHT) {
        GFL_SndSEPlay(SEQ_SE_SELECT1);
        CGearPocket_ShowPage(pocket, (pocket->page + (touched == TOUCH_ARROW_LEFT ? pocket->pageCount - 1 : 1)) %
                                         pocket->pageCount);
        return FALSE;
    }
    if (touched < TOUCH_SLOT) {
        request->appId = FIELD_APP_BAG;
        request->appParam = BAG_POCKET_ITEMS + touched - TOUCH_POCKET;
        return TRUE;
    }
    request->appId = CGEAR_REQUEST_ITEM;
    request->appParam = pocket->entries[pocket->slots[touched - TOUCH_SLOT].entry].item;
    return TRUE;
}

// ------------------------------------------------------------------------------------------------ Using an item

// A key item that the Y button can register: its shortcut started as the Y button does when only it is registered
// (EventShortcutCallDirect_Callback, which takes the shortcut from paperWhite2Shortcut)
static GameEvent *CGearPocket_UseShortcut(GameSystem *gsys, Field *field, u32 shortcut) {
    GameEvent *event = GameEvent_Create(gsys, NULL, EventShortcutCallDirect_Callback, sizeof(ShortcutMenuWork));
    ShortcutMenuWork *work = GameEvent_GetData(event);

    MI_CpuFill8(work, 0, sizeof(ShortcutMenuWork));
    work->gameSystem = gsys;
    work->event = event;
    work->field = field;
    work->code = Field_GetHeapID(field);
    work->paperWhite2Shortcut = shortcut + 1;
    work->input =
        GFL_HeapAllocate(HEAPID_GAMEEVENT, sizeof(FieldAppCallInput), TRUE, "paperwhite2_cgear_pocket.c", __LINE__);
    work->input->gameSystem = gsys;
    work->input->field = field;
    work->input->parent = event;
    work->input->appParam = -1;
    DisableAllActorsMovement(Field_GetActorSystem(field));
    return event;
}

// A Repel used as the bag uses it (ItemMenu_StateUseRepel): with no Repel lasting its steps start and the item is
// taken, else the player is told that one still lasts; the message is a script's on the field
static GameEvent *CGearPocket_UseRepel(GameSystem *gsys, Field *field, u32 item) {
    GameData *gameData = GSYS_GetGameData(gsys);
    EncountSave *encount = SaveControl_GetEncountSave(GameData_GetSaveControl(gameData));
    u16 script = SCRID_CGEAR_REPEL_LINGERS;
    GameEvent *event;

    if (EncountSave_IsRepelDepleted(encount)) {
        EncountSave_SetRepelSteps(encount, GetItemParam(item, ITEM_PARAM_HOLD_PARAM, HEAPID_GAMEEVENT));
        EncountSave_SetUsedRepelItemID(encount, item);
        BagSave_SubItem(GameData_GetBag(gameData), item, 1, HEAPID_GAMEEVENT);
        GFL_SndSEPlay(SEQ_SE_SYS_92);
        script = SCRID_CGEAR_REPEL_USED;
    }
    event = EventScriptCall_Create(gsys, script, NULL, Field_GetHeapID(field));
    ScriptWork_SetParams(EventScriptCall_GetWork(event), item, 0, 0, 0);
    return event;
}

// An item that the bag leaves to use on the field (ItemMenu_UseInField): its common event where the player may use it,
// the item taken, else the field's "not now" (the professor's words, EventFieldItemUseBlock_Create)
static GameEvent *CGearPocket_UseInField(GameSystem *gsys, Field *field, u32 item, u32 action, u32 eventId) {
    PlayerActionPerms perms;

    PlayerActionPerms_Create(&perms, gsys, field);
    if (PlayerActionPerms_IsActionBlocked(&perms, action)) {
        return EventFieldItemUseBlock_Create(gsys, 0, 0);
    }
    BagSave_SubItem(GameData_GetBag(GSYS_GetGameData(gsys)), item, 1, HEAPID_GAMEEVENT);
    return CallFieldCommonEventFunc(eventId, gsys, field);
}

// Whether the bag's Use would open the party screen for the item: an item with a field use (the bag shows Use only
// for those, ItemMenu_SetUseAction) outside the Key Items: a TM or HM, an evolution stone, medicine, berries and
// vitamins (the Repels, the Escape Rope and Honey are taken first); mail opens its own screen
static BOOL CGearPocket_IsUsedOnPokemon(GameSystem *gsys, u32 item) {
    BagSave *bag = GameData_GetBag(GSYS_GetGameData(gsys));

    return FieldAppCall_GetBagMode(gsys) == 0 && BagSave_GetExistingItemPocket(bag, item) != BAG_POCKET_KEY_ITEMS &&
           !PML_ItemIsMail(item) && GetItemParam(item, ITEM_PARAM_FIELD_FUNC, HEAPID_GAMEEVENT) != 0;
}

GameEvent *CGearPocket_UseItem(GameSystem *gsys, Field *field, u32 item) {
    u32 shortcut = ShortcutUtil_GetItemShortcut(item);

    if (shortcut != SHORTCUT_NONE) {
        return CGearPocket_UseShortcut(gsys, field, shortcut);
    }
    if (FieldAppCall_GetBagMode(gsys) == 0) {
        switch (item) {
        case ITEM_REPEL:
        case ITEM_SUPER_REPEL:
        case ITEM_MAX_REPEL:
            return CGearPocket_UseRepel(gsys, field, item);
        case ITEM_ESCAPE_ROPE:
            return CGearPocket_UseInField(gsys, field, item, FIELD_ACTION_ESCAPE_ROPE, FIELD_COMMON_EVENT_ESCAPE_ROPE);
        case ITEM_HONEY:
            return CGearPocket_UseInField(gsys, field, item, FIELD_ACTION_HONEY, FIELD_COMMON_EVENT_SWEET_SCENT);
        }
    }
    if (CGearPocket_IsUsedOnPokemon(gsys, item)) {
        if (!PaperWhite2_CGearEvent_CanOpen(gsys, FIELD_APP_POKELIST)) {
            return NULL;
        }
        return PaperWhite2_CGearEvent_CreateWithParam(gsys, field, FIELD_APP_POKELIST,
                                                      PAPERWHITE2_POKELIST_USE_ITEM_PARAM + item);
    }
    if (!PaperWhite2_CGearEvent_CanOpen(gsys, FIELD_APP_BAG)) {
        return NULL;
    }
    return PaperWhite2_CGearEvent_CreateWithParam(gsys, field, FIELD_APP_BAG, PAPERWHITE2_BAG_ITEM_PARAM + item);
}

// ------------------------------------------------------------------------------------------------ The page

// Reads the Free Space again: the items that came or went show the page again (the same page, or the last if it is
// past the end), counts that changed redraw their slots' text
static void CGearPocket_Refresh(CGearPocket *pocket) {
    u16 count;
    BagItem *list = CGearPocket_ReadList(pocket, &count);
    BOOL same = count == pocket->entryCount;
    u32 i, pages;

    for (i = 0; same && i < count; i++) {
        same = list[i].item == pocket->entries[i].item;
    }
    GFL_HeapFree(pocket->entries);
    pocket->entries = list;
    pocket->entryCount = count;
    if (same) {
        CGearPocket_DrawTexts(pocket, FALSE);
        return;
    }
    CGearPocket_GetPageStart(pocket, 0, &pages);
    CGearPocket_ShowPage(pocket, pocket->page < pages ? pocket->page : pages - 1);
}

CGearPocket *CGearPocket_Create(CGearPageContext *context) {
    CGearPocket *pocket =
        GFL_HeapAllocate(context->heapId, sizeof(CGearPocket), TRUE, "paperwhite2_cgear_pocket.c", __LINE__);
    ArcTool *arc = GFL_ArcSysCreateFileHandle(ARCID_POKEICON, context->heapId);
    CGearArtPiece *gameColours;
    ClActorSetup setup;
    u32 i;

    pocket->context = context;
    pocket->bag = GameData_GetBag(context->gameData);
    pocket->encount = SaveControl_GetEncountSave(GameData_GetSaveControl(context->gameData));

    // The marks: the hexagons on the BG under the art, the arrows on the bezel's BG
    pocket->marks = CGearArt_Read(context->arc, CGEAR_ART_POCKET_MARKS, context->heapId);
    pocket->marksChar = CGearPage_AllocChars(context, pocket->marks->tileCount - 1);
    CGearArt_LoadTiles(pocket->marks, CGEAR_BG_LAYER, pocket->marksChar);
    GFL_BGSysMoveBGReq(CGEAR_BG_LAYER, BG_MOVE_SET_X, 0);
    GFL_BGSysMoveBGReq(CGEAR_BG_LAYER, BG_MOVE_SET_Y, -LAYER_SHIFT);
    // Its colours from the piece, in main RAM: a DMA can't read the stack (DTCM)
    CGearTheme_Apply(pocket->marks->colours, pocket->marks->paletteCount, context->theme);
    GFL_BGSysUploadStdPalette(CGEAR_BG_LAYER, pocket->marks->colours, CGEAR_PALETTE_SIZE,
                              CGEAR_PAGE_ROW_MARKS * CGEAR_PALETTE_SIZE);
    gameColours = CGearArt_Read(context->arc, CGEAR_ART_GAME_COLOURS, HEAPID_TAIL(context->heapId));
    GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, gameColours->colours, CGEAR_PALETTE_SIZE,
                              CGEAR_PAGE_ROW_POCKET_GAME * CGEAR_PALETTE_SIZE);
    GFL_HeapFree(gameColours);

    // The canvases: the counts over the art, the Repels' steps and the icons past the OBJ rows on the bezel's BG
    for (i = 0; i < WIDE_MAX; i++) {
        CGearCanvas_Init(&pocket->counts[i], CGEAR_BG_ART, 0, 0, COUNT_WIDTH, COUNT_HEIGHT,
                         CGearPage_AllocChars(context, COUNT_WIDTH * COUNT_HEIGHT), CGEAR_ROW_ART, context->heapId);
    }
    CGearCanvas_Init(&pocket->empty, CGEAR_BG_ART, EMPTY_CANVAS_X, EMPTY_CANVAS_Y, EMPTY_CANVAS_WIDTH,
                     EMPTY_CANVAS_HEIGHT, CGearPage_AllocChars(context, EMPTY_CANVAS_WIDTH * EMPTY_CANVAS_HEIGHT),
                     CGEAR_ROW_ART, context->heapId);
    CGearCanvas_SetArt(&pocket->empty, context->art, EMPTY_CANVAS_X, EMPTY_CANVAS_Y, CGEAR_ROW_ART);
    for (i = 0; i < STEPS_MAX; i++) {
        CGearCanvas_Init(&pocket->steps[i], CGEAR_BG_BEZEL, 0, 0, COUNT_WIDTH, COUNT_HEIGHT,
                         CGearPage_AllocChars(context, COUNT_WIDTH * COUNT_HEIGHT), CGEAR_PAGE_ROW_POCKET_GAME,
                         context->heapId);
    }
    for (i = 0; i < BG_ICON_ROWS; i++) {
        CGearCanvas_Init(&pocket->iconCanvases[i], CGEAR_BG_BEZEL, 0, 0, ICON_CANVAS_WIDTH, ICON_CANVAS_HEIGHT,
                         CGearPage_AllocChars(context, ICON_CANVAS_WIDTH * ICON_CANVAS_HEIGHT),
                         CGEAR_PAGE_ROW_POKEMON + i, context->heapId);
        pocket->iconCanvasSlots[i] = CANVAS_NONE;
    }

    // The icons: an OBJ for each slot, on the Pokémon icons' 32 by 32 cells, all on one character resource
    pocket->iconCells =
        ClActSys_LoadCellAnims(arc, PokeIcon_GetCellFile_Sub(), getOBJTileMapping_SubEng(), context->heapId);
    GFL_ArcToolFree(arc);
    pocket->iconArc = GFL_ArcSysCreateFileHandle(PML_ItemGetIconArcID(), context->heapId);
    pocket->iconChars = ClActSys_AllocChars(SLOT_MAX * ICON_FRAME_SIZE, CLACT_VRAM_SUB, context->heapId);
    MI_CpuFill8(&setup, 0, sizeof(ClActorSetup));
    setup.bgPriority = 1;
    for (i = 0; i < SLOT_MAX; i++) {
        NNSG2dImageProxy proxy;

        pocket->icons[i] = ClActor_Create(context->unit, pocket->iconChars, context->palette, pocket->iconCells, &setup,
                                          CLACT_SURFACE_SUB, context->heapId);
        ClActor_SetAutoAnim(pocket->icons[i], FALSE);
        ClActor_SetVisible(pocket->icons[i], FALSE);
        ClActSys_GetCharProxy(pocket->iconChars, &proxy);
        proxy.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] += i * ICON_FRAME_SIZE;
        ClActor_SetImageProxy(pocket->icons[i], &proxy);
    }

    pocket->entries = CGearPocket_ReadList(pocket, &pocket->entryCount);
    pocket->shownSteps = CGearPocket_GetSteps(pocket);
    CGearPocket_ShowPage(pocket, 0);
    // Behind the loading screen nothing shows the page's characters yet: its text at once
    CGearPocket_DrawTexts(pocket, TRUE);
    pocket->textPending = FALSE;
    return pocket;
}

void CGearPocket_Free(CGearPocket *pocket) {
    u32 i;

    for (i = 0; i < SLOT_MAX; i++) {
        ClActor_Delete(pocket->icons[i]);
    }
    ClActSys_FreeChars(pocket->iconChars);
    ClActSys_FreeCellAnims(pocket->iconCells);
    for (i = 0; i < BG_ICON_ROWS; i++) {
        CGearCanvas_Free(&pocket->iconCanvases[i]);
    }
    for (i = 0; i < STEPS_MAX; i++) {
        CGearCanvas_Free(&pocket->steps[i]);
    }
    for (i = 0; i < WIDE_MAX; i++) {
        CGearCanvas_Free(&pocket->counts[i]);
    }
    CGearCanvas_Free(&pocket->empty);
    GFL_ArcToolFree(pocket->iconArc);
    GFL_HeapFree(pocket->entries);
    GFL_HeapFree(pocket->marks);
    GFL_HeapFree(pocket);
}

BOOL CGearPocket_Update(CGearPocket *pocket, BOOL active, CGearPageRequest *request) {
    u32 steps;

    if (pocket->textPending) {
        CGearPocket_DrawTexts(pocket, TRUE);
        pocket->textPending = FALSE;
    } else {
        // One icon a frame, from the update after the page's text
        while (pocket->nextSlot < pocket->slotCount) {
            u32 index = pocket->nextSlot++;

            if (pocket->slots[index].row == ICON_ROW_NONE) {
                CGearPocket_LoadIcon(pocket, index);
                break;
            }
        }
    }
    // The Repel's steps as the player walks, and the Free Space and the counts every CHECK_FRAMES
    steps = CGearPocket_GetSteps(pocket);
    if (steps != pocket->shownSteps) {
        pocket->shownSteps = steps;
        if (!pocket->textPending) {
            CGearPocket_DrawTexts(pocket, FALSE);
        }
    }
    if (++pocket->checkWait >= CHECK_FRAMES) {
        pocket->checkWait = 0;
        if (!pocket->textPending) {
            CGearPocket_Refresh(pocket);
        }
    }
    if (!active) {
        return FALSE;
    }
    return CGearPocket_Touch(pocket, request);
}
