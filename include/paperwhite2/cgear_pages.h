#ifndef PAPERWHITE2_CGEAR_PAGES_H
#define PAPERWHITE2_CGEAR_PAGES_H

#include "types.h"
#include "gfl/clact.h"
#include "gfl/overlay.h"
#include "paperwhite2/cgear_bars.h"
#include "save/c_gear_savedata.h"
#include "struct_decls.h"
#include "system/printsys.h"

// Paper White 2: the C-Gear's pages other than Home (docs/paperwhite2/plugins.md, C-Gear): DexNav and Party, in
// overlay 82, the Union Room's touch screen's, which the hack never shows (docs/paperwhite2/design/wireless-shells.md);
// it loads in the C-Gear's place, so a page costs the DS arena nothing up to that place's size. The field's touch
// screen (src/ov036/field_subscreen.c) shows the C-Gear's mode, FLD_SUBSCREEN_ID_DEFAULT, as the page the C-Gear's
// settings keep: Home is the C-Gear itself (overlay 79), the others these. Tapping a tab saves the page and changes
// the touch screen to it, behind the sub screen's fade, while the field runs

#define OVERLAY_CGEAR_PAGES OVERLAY_ID(82)

// The page the settings keep, Home for a value out of range
static inline u32 CGearSettings_GetPage(CGearSettings *settings) {
    return settings->page < CGEAR_PAGE_COUNT ? settings->page : CGEAR_PAGE_HOME;
}

typedef struct CGearPages CGearPages;

CGearPages *CGearPages_Create(FieldSubscreen *subscreen, GameSystem *gsys, u32 page);
void CGearPages_Free(CGearPages *pages);
// active is whether no event runs: the page takes touches and is lit only then
void CGearPages_Update(CGearPages *pages, BOOL active);
GameEvent *CGearPages_CheckEvent(CGearPages *pages, BOOL enabled);

// What the pages' own parts share: the BGs, palette rows and characters, and the text's tools

// The BGs (the sub engine's 0 to 3): text and icons over the art, the art (the bezel, the bars and the page's), the
// DexNav's cursor, and the grid, all with their characters from 0
enum {
    CGEAR_PAGE_BG_TEXT = 4,
    CGEAR_PAGE_BG_ART,
    CGEAR_PAGE_BG_CURSOR,
    CGEAR_PAGE_BG_GRID,
};
#define CGEAR_PAGE_CHARS_MAX 768

// The BG palette rows
enum {
    CGEAR_PAGE_ROW_BEZEL,
    CGEAR_PAGE_ROW_GRID,
    CGEAR_PAGE_ROW_STATUS,
    CGEAR_PAGE_ROW_TABS,
    CGEAR_PAGE_ROW_TEXT,
    CGEAR_PAGE_ROW_ART,
    CGEAR_PAGE_ROW_ART_2,
    CGEAR_PAGE_ROW_MARKS,
    CGEAR_PAGE_ROW_ICONS,
    CGEAR_PAGE_ROW_BALLS = CGEAR_PAGE_ROW_ICONS + CGEAR_STATUS_ICON_ROWS,
    CGEAR_PAGE_ROW_POKEMON,
    CGEAR_PAGE_ROW_COUNT = 16,
};

// The text's colours (the text piece's palette): letters, shadow, dim letters, the HP bar's green, yellow, red and
// empty part, and a prestige level's gold letters and black shadow (8 and 9: the party list's plates' gold and black,
// PRESTIGE_PLATE_PRINT_COLOR's colours, paperwhite2/prestige.h)
#define CGEAR_TEXT_COLOR PRINT_COLOR(1, 2, 0)
#define CGEAR_TEXT_DIM_COLOR PRINT_COLOR(3, 2, 0)
#define CGEAR_TEXT_PRESTIGE_COLOR PRINT_COLOR(8, 9, 0)
#define CGEAR_TEXT_HP_GREEN 4
#define CGEAR_TEXT_HP_YELLOW 5
#define CGEAR_TEXT_HP_RED 6
#define CGEAR_TEXT_HP_EMPTY 7

typedef struct {
    GameSystem *gsys;
    GameData *gameData;
    HeapID heapId;
    const void *art;
    ClActUnit *unit;
    // A palette resource for the actors, whose rows each actor's proxy moves to its own
    u32 palette;
    Font *font;
    MsgData *msgData;
    WordSet *wordSet;
    StrBuf *format;
    StrBuf *text;
    // The next free character of the BGs
    u16 nextChar;
} CGearPageContext;

// Takes count characters of the BGs, the first's index
u32 CGearPage_AllocChars(CGearPageContext *context, u32 count);
// Formats a message of the text bank with the word set into context->text
const StrBuf *CGearPage_Format(CGearPageContext *context, u32 message);
// A Pokémon icon's frame: 32 by 32 pixels, 4 by 4 tiles in rows
#define CGEAR_ICON_SIZE 32
#define CGEAR_ICON_FRAME_SIZE 0x200
// Moves the pixels of an icon's frames so that their art, the frames' opaque pixels together, is centred in the frame:
// its box's middle at the frame's, an odd pixel left or up, the same move for every frame so that it doesn't jump
// as it animates (the icons' art sits low and to one side in their frames)
void CGearPage_CentreIcon(u8 *pixels, u32 frames, HeapID heapId);
// A field app to open: the C-Gear's event opens it once no event runs
typedef struct {
    s32 appId;
    s32 appParam;
} CGearPageRequest;

// The Party page (paperwhite2_cgear_party.c)
typedef struct CGearParty CGearParty;
CGearParty *CGearParty_Create(CGearPageContext *context);
void CGearParty_Free(CGearParty *party);
// Returns TRUE with a request when a touch opens an app
BOOL CGearParty_Update(CGearParty *party, BOOL active, CGearPageRequest *request);

// The DexNav page (paperwhite2_cgear_dexnav.c)
typedef struct CGearDexnav CGearDexnav;
CGearDexnav *CGearDexnav_Create(CGearPageContext *context, CGearSettings *settings);
void CGearDexnav_Free(CGearDexnav *dexnav);
BOOL CGearDexnav_Update(CGearDexnav *dexnav, BOOL active, CGearPageRequest *request);

// The summary's appParam from the C-Gear's Party page: the party slot, in the summary's place for a page
#define CGEAR_SUMMARY_SLOT_PARAM 0x100

#endif // PAPERWHITE2_CGEAR_PAGES_H
