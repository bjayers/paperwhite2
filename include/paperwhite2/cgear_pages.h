#ifndef PAPERWHITE2_CGEAR_PAGES_H
#define PAPERWHITE2_CGEAR_PAGES_H

#include "types.h"
#include "gfl/clact.h"
#include "gfl/overlay.h"
#include "paperwhite2/cgear_bars.h"
#include "save/c_gear_savedata.h"
#include "struct_decls.h"
#include "system/printsys.h"

// Paper White 2: the C-Gear's pages other than Home (docs/paperwhite2/plugins.md, C-Gear): DexNav and Map in overlay
// 82, the Union Room's touch screen's, which the hack never shows (docs/paperwhite2/design/wireless-shells.md);
// it loads in the C-Gear's place, so a page costs the DS arena nothing up to that place's size. The field's touch
// screen (src/ov036/field_subscreen.c) shows the C-Gear's mode, FLD_SUBSCREEN_ID_DEFAULT, as the page the C-Gear's
// settings keep: Home is the C-Gear itself (overlay 79), the others these. Tapping a tab saves the page, shows the
// loading screen over the next page's art (CGearSwap, paperwhite2/cgear_bars.h) and changes the touch screen to it
// without a wipe (FieldSubscreen_ChangeCGearPage), while the field runs

#define OVERLAY_CGEAR_PAGES OVERLAY_ID(82)
// The Pocket page: the beacon view's overlay (84), which the hack never shows either (a shell now,
// src/ov084/beacon_view.c), at the top of the same place; it has its own copies of the pages' host and of the bars
// (src/paperwhite2/ov084/), under the names CGEAR_PAGES_POCKET gives them, since overlay 82 has no room for a third
// page
#define OVERLAY_CGEAR_POCKET OVERLAY_ID(84)
// The Party page: the Funfest mission view's overlay (85), which the hack never shows either (a shell now,
// src/ov085/fmission_view.c; docs/paperwhite2/design/wireless-shells.md), at the same address as overlay 84; its own
// copies of the pages' host and the bars (src/paperwhite2/ov085/) under the names CGEAR_PAGES_PARTY gives them. Party's
// menu (2026-12-05) didn't fit in overlay 82 with the DexNav, so Party moved here and the Map page, here before, to 82
#define OVERLAY_CGEAR_PARTY OVERLAY_ID(85)

#ifdef CGEAR_PAGES_POCKET
#define CGearPages_Create CGearPocketPages_Create
#define CGearPages_Free CGearPocketPages_Free
#define CGearPages_Update CGearPocketPages_Update
#define CGearPages_CheckEvent CGearPocketPages_CheckEvent
#define CGearPage_AllocChars CGearPocketPage_AllocChars
#define CGearPage_Format CGearPocketPage_Format
#define CGearPage_CentreIcon CGearPocketPage_CentreIcon
#elif defined(CGEAR_PAGES_PARTY)
#define CGearPages_Create CGearPartyPages_Create
#define CGearPages_Free CGearPartyPages_Free
#define CGearPages_Update CGearPartyPages_Update
#define CGearPages_CheckEvent CGearPartyPages_CheckEvent
#define CGearPage_AllocChars CGearPartyPage_AllocChars
#define CGearPage_Format CGearPartyPage_Format
#define CGearPage_CentreIcon CGearPartyPage_CentreIcon
#endif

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
// The Pocket page's copies (overlay 84), which the field's touch screen calls for them
CGearPages *CGearPocketPages_Create(FieldSubscreen *subscreen, GameSystem *gsys, u32 page);
void CGearPocketPages_Free(CGearPages *pages);
void CGearPocketPages_Update(CGearPages *pages, BOOL active);
GameEvent *CGearPocketPages_CheckEvent(CGearPages *pages, BOOL enabled);
// overlay 85's for Party
CGearPages *CGearPartyPages_Create(FieldSubscreen *subscreen, GameSystem *gsys, u32 page);
void CGearPartyPages_Free(CGearPages *pages);
void CGearPartyPages_Update(CGearPages *pages, BOOL active);
GameEvent *CGearPartyPages_CheckEvent(CGearPages *pages, BOOL enabled);

// What the pages' own parts share: the BGs, palette rows and characters, and the text's tools. The BGs are
// paperwhite2/cgear_bars.h's: the bezel's (with the icons and the game's colours over the art), the art's (with the
// text drawn in), the DexNav's cursor on CGEAR_BG_LAYER and the grid on CGEAR_BG_BACK

// The BG palette rows: the bezel's, the art's and the loading screen's are every page's (paperwhite2/cgear_bars.h)
enum {
    CGEAR_PAGE_ROW_GRID = 1,
    CGEAR_PAGE_ROW_MARKS,
    CGEAR_PAGE_ROW_BALLS,
    // Pocket's game colours (the Repel's steps), in the DexNav's balls' row
    CGEAR_PAGE_ROW_POCKET_GAME = CGEAR_PAGE_ROW_BALLS,
    // Party's status condition badges (the party list's), in the same row
    CGEAR_PAGE_ROW_PARTY_CONDITIONS = CGEAR_PAGE_ROW_BALLS,
    CGEAR_PAGE_ROW_ICONS = CGEAR_ROW_STATUS_ICONS,
    // Party's slot frame (party_slot.png, up to CGEAR_PANELS_PALETTES_MAX: its colours, then its selected colours, in
    // the next row), in the rows of the status icons, which are OBJs there: sent when Party shows, since the loading
    // screen's status icons are in them until then
    CGEAR_PAGE_ROW_PANELS = CGEAR_PAGE_ROW_ICONS,
    // Party's menu (party_menu.png: its button's colours, then its pressed button's in the next row), after the slot
    // frame's two rows
    CGEAR_PAGE_ROW_PARTY_MENU = CGEAR_PAGE_ROW_PANELS + 2,
    // The game's own colours on Party (the HP bars, a prestige level), the Pokémon icons past the OBJs' on DexNav
    CGEAR_PAGE_ROW_GAME = CGEAR_PAGE_ROW_ICONS + CGEAR_STATUS_ICON_ROWS,
    CGEAR_PAGE_ROW_POKEMON = CGEAR_PAGE_ROW_GAME,
    CGEAR_PAGE_ROW_POKEMON_END = CGEAR_ROW_LOADING,
    // Party's faded slots' copies of their rows while a Pokémon's menu is open (paperwhite2_cgear_party.c): the frames'
    // in the DexNav's marks' row, the text's (the art's first) in the one after the game's, the HP bars' (the game's)
    // and the badges' in the loading screen's, which the next change sends again before the loading screen shows
    CGEAR_PAGE_ROW_PARTY_FADED_PANELS = CGEAR_PAGE_ROW_MARKS,
    CGEAR_PAGE_ROW_PARTY_FADED_ART = CGEAR_PAGE_ROW_GAME + 1,
    CGEAR_PAGE_ROW_PARTY_FADED_GAME = CGEAR_ROW_LOADING,
    CGEAR_PAGE_ROW_PARTY_FADED_CONDITIONS = CGEAR_ROW_LOADING + 1,
};

#define CGEAR_PANELS_PALETTES_MAX CGEAR_STATUS_ICON_ROWS

// The status icons' OBJ rows on Party, after the Pokémon icons'
#define CGEAR_PARTY_OBJ_ROW_ICONS 8

// The text's colours in the art (CGEAR_TEXT_LETTER and CGEAR_TEXT_SHADOW), and the game's colours
// (game_colours.png, in CGEAR_PAGE_ROW_GAME): the party screen's HP bar (Party's, as plist_plate.c draws it: the
// "HP" label from ARCID_APP_MENU_COMMON's HP bar characters, in their own indices 1, 4, 13 and 14, which
// game_colours.png has as that file's palette 0 has them; the bar's outline, its empty part (the label's black, 4)
// and each colour's fill, a row and its darker row below, from the party list's plate palette, archive 75's palette
// 0's 10-15), the yellow and red of a Repel's steps on Pocket, and a prestige level's gold letters and black shadow
// (the party list's plates' gold and black, PRESTIGE_PLATE_PRINT_COLOR's colours, paperwhite2/prestige.h; Party
// prints it in a copy of them, its status badges' row)
#define CGEAR_TEXT_COLOR PRINT_COLOR(CGEAR_TEXT_LETTER, CGEAR_TEXT_SHADOW, 0)
#define CGEAR_GAME_YELLOW 2
#define CGEAR_GAME_RED 3
#define CGEAR_GAME_HP_EMPTY 4
#define CGEAR_GAME_PRESTIGE_LETTER 5
#define CGEAR_GAME_PRESTIGE_SHADOW 6
// The HP bar's fills, green, yellow and red (in HPGauge_GetColor's order), each two: the top row's, then the bottom's
#define CGEAR_GAME_HP_FILLS 7
#define CGEAR_GAME_HP_OUTLINE 13

typedef struct {
    GameSystem *gsys;
    GameData *gameData;
    HeapID heapId;
    // The C-Gear's archive, open while the page shows, and the page's art, under its text
    ArcTool *arc;
    const CGearArtPiece *art;
    // The theme's colours (paperwhite2/cgear_bars.h)
    u16 theme[CGEAR_THEME_COUNT];
    ClActUnit *unit;
    // A palette resource for the actors, whose rows each actor's proxy moves to its own
    u32 palette;
    Font *font;
    MsgData *msgData;
    WordSet *wordSet;
    // CGearPage_Format's message and its text with the words set; Party (which formats its own) has no format
    StrBuf *format;
    StrBuf *text;
    // The next free character of the BGs
    u16 nextChar;
    // Whether the page is focused this update (paperwhite2/cgear_focus.h: the page takes the D-pad, A and its own
    // keys), and whether it took this update's keys, which the host then leaves (B ending the focus, START, L and R)
    u8 focused;
    u8 keysTaken;
} CGearPageContext;

// Takes count characters of the BGs, the first's index, in order from the art's end: the budgets keep every page's
// below the change's (CGEAR_SWAP_FIRST_CHAR), which show while the page loads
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
// A field app to open: the C-Gear's event opens it once no event runs. appId CGEAR_REQUEST_ITEM uses the item appParam
// as the Pocket page's touch does (PaperWhite2_CGearEvent_UseItem)
#define CGEAR_REQUEST_ITEM (-2)
typedef struct {
    s32 appId;
    s32 appParam;
} CGearPageRequest;

// The Party page (paperwhite2_cgear_party.c, overlay 85): a touched Pokémon is selected and its menu opens over the
// other column, the others faded, the party screen's in the field (SUMMARY, POKéDEX, FIELD MOVES, SWITCH, ITEM or MAIL;
// the field moves', and an item's GIVE and TAKE or a mail's READ, each with CANCEL): docs/paperwhite2/plugins.md,
// C-Gear, "Party's menu"
typedef struct CGearParty CGearParty;
CGearParty *CGearParty_Create(CGearPageContext *context);
void CGearParty_Free(CGearParty *party);
// Returns TRUE with a request when a touch opens an app or needs the field (CGEAR_REQUEST_PARTY). Its first updates
// draw the slots, one each
BOOL CGearParty_Update(CGearParty *party, BOOL active, CGearPageRequest *request);
// Whether every slot is drawn
BOOL CGearParty_IsReady(CGearParty *party);
// In each VBlank while the page shows: the faded rows' colours once, and the icons' colours that the fading changed
void CGearParty_VBlank(CGearParty *party);
// Whether a menu is open or a second Pokémon is being chosen: the tabs wait
BOOL CGearParty_IsBusy(CGearParty *party);
// Whether the party has more or fewer Pokémon than when the page started (an event's gift, egg or trade): the page
// starts again for its slots
BOOL CGearParty_HasCountChanged(CGearParty *party);
// What a CGEAR_REQUEST_PARTY's appParam does in the field, as the party screen does it: GIVE opens the bag in the
// party's Give mode, READ the mail, a field move its event (Fly the Town Map to fly with the Pokémon), TAKE and sharing
// HP happen at once; each failure and result is the party screen's message, in the field's window
GameEvent *CGearParty_CreateEvent(GameSystem *gsys, Field *field, u32 param);
#define CGEAR_REQUEST_PARTY (-4)
// Puts the slot's frame (party_slot.png, its tiles from firstChar) on CGEAR_BG_LAYER at each slot that has a Pokémon,
// in row; the caller sends the screen
void CGearParty_PutFrames(CGearPageContext *context, const CGearArtPiece *frame, u32 firstChar, u32 row);

// The DexNav page (paperwhite2_cgear_dexnav.c)
typedef struct CGearDexnav CGearDexnav;
CGearDexnav *CGearDexnav_Create(CGearPageContext *context, CGearSettings *settings);
void CGearDexnav_Free(CGearDexnav *dexnav);
BOOL CGearDexnav_Update(CGearDexnav *dexnav, BOOL active, CGearPageRequest *request);

// The Pocket page (paperwhite2_cgear_pocket.c, overlay 84)
typedef struct CGearPocket CGearPocket;
CGearPocket *CGearPocket_Create(CGearPageContext *context, CGearSettings *settings);
void CGearPocket_Free(CGearPocket *pocket);
BOOL CGearPocket_Update(CGearPocket *pocket, BOOL active, CGearPageRequest *request);
// In each VBlank while the page shows: the lit hexagon's colours (pressed, or highlighted and fading)
void CGearPocket_VBlank(CGearPocket *pocket);
// A touch of an item, by its kind (docs/paperwhite2/plugins.md, C-Gear, "Pocket"): a key item the Y button can
// register does what its shortcut does (the Y button's own event); a Repel, an Escape Rope or Honey is used as the bag
// uses it, the item taken; an item used on a Pokémon (medicine, berries, TMs and HMs, evolution stones) opens the party
// screen to choose one, as the bag does, and the field after; anything else opens the bag with the cursor on it. NULL
// if nothing can open (the bag in the Black Tower and White Treehollow)
GameEvent *CGearPocket_UseItem(GameSystem *gsys, Field *field, u32 item);

// The Map page (paperwhite2_cgear_map.c, overlay 82): the user's map (its art over its land, blended over its still
// background, map_bg.png), the player marker at the place the town map shows for the player's zone, the released
// roamers' icons on their routes, the visited places' fills and routes' lines (CGearMapLines, below), and the Fly
// button where Fly can be used: in the fly mode a touch of a visited place flies there (docs/paperwhite2/plugins.md,
// C-Gear, "Map")
typedef struct CGearMap CGearMap;
CGearMap *CGearMap_Create(CGearPageContext *context);
void CGearMap_Free(CGearMap *map);
BOOL CGearMap_Update(CGearMap *map, BOOL active, CGearPageRequest *request);
// The fly event to a place's zone (CGEAR_REQUEST_FLY's appParam), as the party's Fly makes it: NULL if Fly can't be
// used where the player stands or no party Pokémon can use it (paperwhite2/field_moves.h)
GameEvent *CGearMap_CreateFlyEvent(GameSystem *gsys, Field *field, u32 zone);
// The zone that opens the Town Map to fly instead, as the party's Fly does (the focused Fly button's A)
#define CGEAR_MAP_FLY_TOWN_MAP 0xffff
// appId CGEAR_REQUEST_FLY flies to the zone appParam
#define CGEAR_REQUEST_FLY (-3)

// The Map page's places (CGEAR_ART_MAP_PLACES, tools/paperwhite2/cgear_pages.py's places_blob): each town map place
// with an anchor on the map art, its kind of visited mark (CGEAR_MAP_KIND_*): a fill for the places the player can fly
// to (a big circle's for the towns, a small one's for the others), a marker for the minor places (the dungeons,
// forests, Anville Town and the places a flag shows: no arrival flag, so the save's visited places say whether the
// player has been there), none for the routes
enum {
    CGEAR_MAP_KIND_NONE,
    CGEAR_MAP_KIND_BIG,
    CGEAR_MAP_KIND_SMALL,
    CGEAR_MAP_KIND_MINOR,
};

typedef struct {
    u16 zone;
    // The zone a flight to it lands in (Join Avenue's is Route 4, as the town map flies)
    u16 flyZone;
    // Its arrival flag and the flag that shows it on the town map (TownMap_CheckFlag's), TOWNMAP_NO_FLAG for none
    u16 arrivalFlag;
    u16 shownFlag;
    u8 x;
    u8 y;
    u8 kind;
    // A minor place's bit in the roamers' save's visited places (ROAMERS_VISITED_PLACE_ZONES's index), 0 for another
    u8 visitedPlace;
} CGearMapPlace;

typedef struct {
    u16 count;
    u16 unused;
    CGearMapPlace places[];
} CGearMapPlaces;

// The Map page's lines (CGEAR_ART_MAP_ROUTES, tools/paperwhite2/cgear_routes.py's routes_blob): the cells of each
// route's line on the art, the pixels drawn in CGEAR_MAP_ROUTE_INDEX of its first palette, then of each connector, a
// piece of line between two places that no route takes. A line whose two ends are visited (a route's are itself:
// paperwhite2/roamers.h's Roamers_IsRouteVisited) shows its cells in the highlight palette, in the row after the
// art's: a copy of the first with that index in the theme's highlight (its first colour), so only the lines' pixels
// change
#define CGEAR_MAP_ROUTE_INDEX 12
// The most lines, routes and connectors (cgear_routes.py's LINES_MAX)
#define CGEAR_MAP_LINES_MAX 64
// A line's end: below CGEAR_MAP_END_VISITED_PLACE a route's index among the town map's routes
// (ROAMERS_VISITED_ROUTE_ZONES's: the places of type 1 in res/town_map/order.json's order), visited by the save's
// visited routes; from it a place with no arrival flag (ROAMERS_VISITED_PLACE_ZONES's index), by the save's visited
// places; from CGEAR_MAP_END_PLACE a place of CGearMapPlaces, visited when its fill shows
#define CGEAR_MAP_END_VISITED_PLACE 0x40
#define CGEAR_MAP_END_PLACE 0x80
typedef struct {
    u8 x;
    u8 y;
} CGearMapCell;
typedef struct {
    u8 ends[2];
    u8 cellCount;
    CGearMapCell cells[];
} CGearMapLine;
// The count, then the lines (the routes', then the connectors), each after the last one's cells
typedef struct {
    u16 count;
    u16 unused;
} CGearMapLines;

// The summary's appParam from the C-Gear's Party page: the party slot, in the summary's place for a page
#define CGEAR_SUMMARY_SLOT_PARAM 0x100

#endif // PAPERWHITE2_CGEAR_PAGES_H
