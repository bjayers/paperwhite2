#ifndef PAPERWHITE2_CGEAR_BARS_H
#define PAPERWHITE2_CGEAR_BARS_H

#include "types.h"
#include "gfl/bmp.h"
#include "gfl/clact.h"
#include "struct_decls.h"

// Paper White 2: what every page of the C-Gear shares (docs/paperwhite2/plugins.md, C-Gear): the touch screen's
// layout, the art (each page's whole picture, res/paperwhite2/cgear/), canvases of BG tiles to draw text and icons on,
// the status bar's clock, date and icons and the tabs, and the loading screen that shows while the pages change. The
// code is src/paperwhite2/ov082/paperwhite2_cgear_bars.c, compiled into the pages' overlay (82), for Home into the
// C-Gear's own (79) by src/paperwhite2/ov079/paperwhite2_cgear_home_bars.c, for Pocket into the beacon view's (84) by
// src/paperwhite2/ov084/paperwhite2_cgear_pocket_bars.c and for Party into the Funfest mission view's (85) by
// src/paperwhite2/ov085/paperwhite2_cgear_party_bars.c: the overlays share one place in memory and never load
// together, so each has its copy, Home's under the names CGEAR_BARS_HOME gives it, Pocket's under those
// CGEAR_PAGES_POCKET gives it and Party's under those CGEAR_PAGES_PARTY gives it, so that the link has each name once

#ifdef CGEAR_BARS_HOME
#define CGearArt_Read CGearHomeArt_Read
#define CGearArt_GetMap CGearHomeArt_GetMap
#define CGearArt_LoadTiles CGearHomeArt_LoadTiles
#define CGearArt_GetColours CGearHomeArt_GetColours
#define CGearArt_Put CGearHomeArt_Put
#define CGearArt_BufferBezel CGearHomeArt_BufferBezel
#define CGearTheme_Read CGearHomeTheme_Read
#define CGearTheme_Apply CGearHomeTheme_Apply
#define CGearCanvas_Init CGearHomeCanvas_Init
#define CGearCanvas_Free CGearHomeCanvas_Free
#define CGearCanvas_SetArt CGearHomeCanvas_SetArt
#define CGearCanvas_Clear CGearHomeCanvas_Clear
#define CGearCanvas_Print CGearHomeCanvas_Print
#define CGearCanvas_DrawImage CGearHomeCanvas_DrawImage
#define CGearCanvas_Fill CGearHomeCanvas_Fill
#define CGearCanvas_DrawPiece CGearHomeCanvas_DrawPiece
#define CGearCanvas_Flush CGearHomeCanvas_Flush
#define CGearCanvas_PutCells CGearHomeCanvas_PutCells
#define CGearCanvas_SendTiles CGearHomeCanvas_SendTiles
#define CGearBars_Create CGearHomeBars_Create
#define CGearBars_Free CGearHomeBars_Free
#define CGearBars_Update CGearHomeBars_Update
#define CGearBars_GetTouchedPage CGearHomeBars_GetTouchedPage
#define CGearBars_GetKeyedPage CGearHomeBars_GetKeyedPage
#define CGearBars_GetConditions CGearHomeBars_GetConditions
#define CGearBars_GetFont CGearHomeBars_GetFont
#define CGearScreens_Queue CGearHomeScreens_Queue
#define CGearScreens_Hold CGearHomeScreens_Hold
#define CGearSwap_Create CGearHomeSwap_Create
#define CGearSwap_IsShown CGearHomeSwap_IsShown
#define CGearSwap_Free CGearHomeSwap_Free
#define CGearBars_PutClock CGearHomeBars_PutClock
#define CGearBars_InitIconCanvas CGearHomeBars_InitIconCanvas
#define CGearBars_GetIconColours CGearHomeBars_GetIconColours
#define CGearBars_Redraw CGearHomeBars_Redraw
#define CGearBerryPage_Update CGearHomeBerryPage_Update
#define CGearBerryPage_Free CGearHomeBerryPage_Free
#elif defined(CGEAR_PAGES_POCKET)
#define CGearArt_Read CGearPocketArt_Read
#define CGearArt_GetMap CGearPocketArt_GetMap
#define CGearArt_LoadTiles CGearPocketArt_LoadTiles
#define CGearArt_GetColours CGearPocketArt_GetColours
#define CGearArt_Put CGearPocketArt_Put
#define CGearArt_BufferBezel CGearPocketArt_BufferBezel
#define CGearTheme_Read CGearPocketTheme_Read
#define CGearTheme_Apply CGearPocketTheme_Apply
#define CGearCanvas_Init CGearPocketCanvas_Init
#define CGearCanvas_Free CGearPocketCanvas_Free
#define CGearCanvas_SetArt CGearPocketCanvas_SetArt
#define CGearCanvas_Clear CGearPocketCanvas_Clear
#define CGearCanvas_Print CGearPocketCanvas_Print
#define CGearCanvas_DrawImage CGearPocketCanvas_DrawImage
#define CGearCanvas_Fill CGearPocketCanvas_Fill
#define CGearCanvas_DrawPiece CGearPocketCanvas_DrawPiece
#define CGearCanvas_Flush CGearPocketCanvas_Flush
#define CGearCanvas_PutCells CGearPocketCanvas_PutCells
#define CGearCanvas_SendTiles CGearPocketCanvas_SendTiles
#define CGearBars_Create CGearPocketBars_Create
#define CGearBars_Free CGearPocketBars_Free
#define CGearBars_Update CGearPocketBars_Update
#define CGearBars_GetTouchedPage CGearPocketBars_GetTouchedPage
#define CGearBars_GetKeyedPage CGearPocketBars_GetKeyedPage
#define CGearBars_GetConditions CGearPocketBars_GetConditions
#define CGearBars_GetFont CGearPocketBars_GetFont
#define CGearScreens_Queue CGearPocketScreens_Queue
#define CGearScreens_Hold CGearPocketScreens_Hold
#define CGearSwap_Create CGearPocketSwap_Create
#define CGearSwap_IsShown CGearPocketSwap_IsShown
#define CGearSwap_Free CGearPocketSwap_Free
#define CGearBars_PutClock CGearPocketBars_PutClock
#define CGearBars_InitIconCanvas CGearPocketBars_InitIconCanvas
#define CGearBars_GetIconColours CGearPocketBars_GetIconColours
#define CGearBars_Redraw CGearPocketBars_Redraw
#define CGearBerryPage_Update CGearPocketBerryPage_Update
#define CGearBerryPage_Free CGearPocketBerryPage_Free
#elif defined(CGEAR_PAGES_PARTY)
#define CGearArt_Read CGearPartyArt_Read
#define CGearArt_GetMap CGearPartyArt_GetMap
#define CGearArt_LoadTiles CGearPartyArt_LoadTiles
#define CGearArt_GetColours CGearPartyArt_GetColours
#define CGearArt_Put CGearPartyArt_Put
#define CGearArt_BufferBezel CGearPartyArt_BufferBezel
#define CGearTheme_Read CGearPartyTheme_Read
#define CGearTheme_Apply CGearPartyTheme_Apply
#define CGearCanvas_Init CGearPartyCanvas_Init
#define CGearCanvas_Free CGearPartyCanvas_Free
#define CGearCanvas_SetArt CGearPartyCanvas_SetArt
#define CGearCanvas_Clear CGearPartyCanvas_Clear
#define CGearCanvas_Print CGearPartyCanvas_Print
#define CGearCanvas_DrawImage CGearPartyCanvas_DrawImage
#define CGearCanvas_Fill CGearPartyCanvas_Fill
#define CGearCanvas_DrawPiece CGearPartyCanvas_DrawPiece
#define CGearCanvas_Flush CGearPartyCanvas_Flush
#define CGearCanvas_PutCells CGearPartyCanvas_PutCells
#define CGearCanvas_SendTiles CGearPartyCanvas_SendTiles
#define CGearBars_Create CGearPartyBars_Create
#define CGearBars_Free CGearPartyBars_Free
#define CGearBars_Update CGearPartyBars_Update
#define CGearBars_GetTouchedPage CGearPartyBars_GetTouchedPage
#define CGearBars_GetKeyedPage CGearPartyBars_GetKeyedPage
#define CGearBars_GetConditions CGearPartyBars_GetConditions
#define CGearBars_GetFont CGearPartyBars_GetFont
#define CGearScreens_Queue CGearPartyScreens_Queue
#define CGearScreens_Hold CGearPartyScreens_Hold
#define CGearSwap_Create CGearPartySwap_Create
#define CGearSwap_IsShown CGearPartySwap_IsShown
#define CGearSwap_Free CGearPartySwap_Free
#define CGearBars_PutClock CGearPartyBars_PutClock
#define CGearBars_InitIconCanvas CGearPartyBars_InitIconCanvas
#define CGearBars_GetIconColours CGearPartyBars_GetIconColours
#define CGearBars_Redraw CGearPartyBars_Redraw
#define CGearBerryPage_Update CGearPartyBerryPage_Update
#define CGearBerryPage_Free CGearPartyBerryPage_Free
#endif

// The C-Gear's archive's member with the pages' art, before the background pictures
// (tools/paperwhite2/cgear_pages.py)
#define CGEAR_ART_MEMBER 31

// The art's pieces, each a PNG of res/paperwhite2/cgear/ (its README has each one's place, palettes and limits): the
// pages' whole pictures first, in the pages' order
enum {
    CGEAR_ART_HOME,
    CGEAR_ART_DEXNAV,
    CGEAR_ART_PARTY,
    CGEAR_ART_LOADING,
    CGEAR_ART_GRID,
    CGEAR_ART_DEXNAV_MARKS,
    CGEAR_ART_GAME_COLOURS,
    // Party's slot frame, put at each slot with a Pokémon, under its art and blended over the grid (after the others,
    // so that their numbers stay)
    CGEAR_ART_PARTY_SLOT,
    // Home's rings and vignette merged into one layer, with the C-Gear on and off (the tool makes them from the
    // C-Gear's own graphics, tools/paperwhite2/cgear_pages_rings.py): five palettes, one for each panel's cells
    CGEAR_ART_RINGS_ON,
    CGEAR_ART_RINGS_OFF,
    // The later pages' whole pictures in the pages' order, Pocket's and Map's; Pocket's marks: the two hexagons
    // (blended over the grid) and the arrows
    CGEAR_ART_POCKET,
    CGEAR_ART_MAP,
    CGEAR_ART_POCKET_MARKS,
    // The Map page's vignette (map_vignette.png, Home's), under its art and blended over its bottom layer; its sprites
    // as OBJ frames of 32 by 32 (the marks: the round Fly button, with its palettes normal and pressed for the boy and
    // the girl, the player marker, the visited fills and the minor places' marker; a roamer's icon for each roamer, a
    // palette a roamer); its places with their anchors on the art (CGearMapPlaces,
    // paperwhite2/cgear_pages.h)
    CGEAR_ART_MAP_VIGNETTE,
    CGEAR_ART_MAP_MARKS,
    CGEAR_ART_MAP_ROAMERS,
    CGEAR_ART_MAP_PLACES,
    // The Map page's bottom layer, in the grid's place, still: the land (map_land.png) over the background
    // (map_bg.png), mixed by the build as the DS would blend them (the Map page has no grid; after the others, so that
    // their numbers stay)
    CGEAR_ART_MAP_BG,
    // The Map page's routes: each route's cells on its art (CGearMapLines, paperwhite2/cgear_pages.h)
    CGEAR_ART_MAP_ROUTES,
    // The Party page's menu (party_menu.png): its button and the button pressed
    CGEAR_ART_PARTY_MENU,
    // The Party slot's selected looks (CGearPartySlotLooks)
    CGEAR_ART_PARTY_SLOT_LOOKS,
    // Pocket's hexagons' looks (CGearPocketMarkLooks)
    CGEAR_ART_POCKET_MARK_LOOKS,
    // The berry page's art (berry_page.png): the user's frame for its text, over the loading screen's grid, clear by
    // default (paperwhite2_cgear_berry_page.c)
    CGEAR_ART_BERRY_PAGE,
    CGEAR_ART_COUNT,
};

// The Party slot's selected looks (party_slot.png's frames after the slot: the bright flash and the two pulse states),
// each the slot recoloured: for each index of the slot's palette, the index whose colour the look shows there (the
// theme's slots among them, so every look follows the bezel)
enum {
    CGEAR_PARTY_LOOK_FLASH,
    CGEAR_PARTY_LOOK_PULSE,
    CGEAR_PARTY_LOOK_PULSE_OTHER,
    CGEAR_PARTY_LOOK_COUNT,
};

typedef struct {
    u8 index[CGEAR_PARTY_LOOK_COUNT][16];
} CGearPartySlotLooks;

// Pocket's hexagons' looks (pocket_marks.png's rows after the pieces: the X focus's hover look and the tap look), each
// the hexagons recoloured as the Party slot's are: for each index of the marks' palette, the index whose colour the
// look shows there. A lit hexagon's cells take a palette row of their own; the cells where it meets its neighbour show
// the neighbour's half in spare indices (spare: the one for each index, 0 for none), which that row gives the normal
// colours. The tool gives a pixel of an index that a look colours differently elsewhere an index of its own (alias:
// the index whose normal colour it shows, 0 for none)
enum {
    CGEAR_POCKET_LOOK_HOVER,
    CGEAR_POCKET_LOOK_TAP,
    CGEAR_POCKET_LOOK_COUNT,
};

typedef struct {
    u8 index[CGEAR_POCKET_LOOK_COUNT][16];
    u8 spare[16];
    u8 alias[16];
} CGearPocketMarkLooks;

// A piece: its size in tiles, its tile count with the blank tile 0, its palettes (16 colours each), then its map, a
// cell's tile with the screen's flip bits and its palette (0 where the piece is clear); its tiles follow, from the
// blank tile 0, after the map padded to 4 bytes
typedef struct {
    u8 width;
    u8 height;
    u16 tileCount;
    u8 paletteCount;
    u8 unused;
    u16 unused2;
    u16 colours[];
} CGearArtPiece;

// The pages (the settings keep one), and the tab bar's tabs from the left: Map, DexNav, Home (the raised one in the
// middle), Party and Pocket
enum {
    CGEAR_PAGE_HOME,
    CGEAR_PAGE_DEXNAV,
    CGEAR_PAGE_PARTY,
    CGEAR_PAGE_POCKET,
    CGEAR_PAGE_MAP,
    CGEAR_PAGE_COUNT,
};
#define CGEAR_TAB_COUNT 5

// A page's whole picture: Home's, the DexNav's and Party's first in the art, Pocket's and Map's after the merged rings
static inline u32 CGearArt_GetPagePiece(u32 page) {
    return page >= CGEAR_PAGE_POCKET ? CGEAR_ART_POCKET + (page - CGEAR_PAGE_POCKET) : CGEAR_ART_HOME + page;
}

// ------------------------------------------------------------------------------------------------ The layout
// Every page has the same layers (res/paperwhite2/cgear/README.md, "How it is layered"), so that the bezel and the
// art stay on the screen while the pages change:
// - the bezel's BG (the sub engine's BG0, priority 0, screen 0x7000): the bezel, and on DexNav and Party the icons
//   and the game's own colours (HP bars, a prestige level); the loading screen while the pages change;
// - the art's BG (BG2, screen 0x6800, priority 1): the page's art with its text drawn in, on Home above the picture;
// - BG1 (screen 0x7800): Home's background picture (its characters from 0x4000, priority 2, blended over BG3), the
//   DexNav's cursor, Party's slot frames (party_slot.png at each slot with a Pokémon), Pocket's hexagons, the Map's
//   land (map_land.png), each blended over the grid (the Map's over its background);
// - BG3 (screen 0x6000): Home's rings and vignette merged into one layer, the pages' grid; on Map its still
//   background (map_bg.png) in the grid's place.
#define CGEAR_BG_BEZEL 4
#define CGEAR_BG_LAYER 5
#define CGEAR_BG_ART 6
#define CGEAR_BG_BACK 7
#define CGEAR_ART_PRIORITY 1

// The BG characters (32 KB of BG VRAM, 768 tiles before the four screens). The bezel's are the C-Gear's first, on
// every page. While the pages change, the last ones are the change's (CGEAR_SWAP_FIRST_CHAR on): the status icons'
// and the clock's, drawn for the next page, and the loading screen's (CGEAR_LOADING_TILES_MAX), which no page writes
// while it loads. Home has the bezel's and the merged rings' characters in the C-Gear's sheet's place
// (CGEAR_HOME_SHEET_TILES), its art and its canvases up to 512, the picture from 512 (loaded when Home shows). The
// pages have their art from the bezel's end and their own characters up to the change's, whose clock (and the DexNav's
// status icons) are theirs too: the same pictures in the same places. Party's art and its slot piece share Party's
// budget (150; the slot's 65 is all of its 13 by 5 cells). Paper White 2: the loading screen's 88 (the user's of
// 2026-12-01 is 81) came from Party's art (135 to 85), and 6 of those went to the status icons' canvas when the
// icons moved a pixel out (82); the DexNav's and Pocket's art budgets (296 before) gave 24 and 90 to the texts they
// show when there is nothing (the user's art is 84 and 119); Pocket's marks (96 before) gave 8 to its BG icons'
// canvases, a column wider for the rows 4 pixels off the grid (the user's marks are 14 with the tool's copies of the
// hexagons 4 pixels right). At their budgets the pages end at Party 595 (40 bezel,
// 150 art and slot, 64 grid, 342 for the six slots' canvases), DexNav 617, Pocket 616 and Home 511 (its picture loads
// when it shows) and Map 600 (40 bezel, then its art, vignette and bottom layer, which share CGEAR_MAP_TILES_MAX, 580:
// 296, 140 and 144 by default, any split the user's art needs; its sprites are OBJs), all below the change's first
// (620: the icons 620-661, the clock 662-685, the loading screen 686-767). Party's menu, open only while the page
// stays, also takes the change's: its piece and labels from Party's end up past 620, the labels skipping the clock's
// 662-685 to the loading screen's (paperwhite2_cgear_party.c, CGearParty_DrawButton). The Map page takes its
// characters by the pieces' sizes (CGearPage_AllocChars), and the build checks the three together
// (tools/paperwhite2/cgear_pages.py)
#define CGEAR_BEZEL_TILES 40
#define CGEAR_CHARS_MAX 768
#define CGEAR_LOADING_TILES_MAX 82
#define CGEAR_LOADING_FIRST_CHAR (CGEAR_CHARS_MAX - CGEAR_LOADING_TILES_MAX)
#define CGEAR_SWAP_CLOCK_FIRST_CHAR (CGEAR_LOADING_FIRST_CHAR - CGEAR_BARS_CHARS)
#define CGEAR_SWAP_ICONS_FIRST_CHAR (CGEAR_SWAP_CLOCK_FIRST_CHAR - CGEAR_BARS_ICON_CHARS)
#define CGEAR_SWAP_FIRST_CHAR CGEAR_SWAP_ICONS_FIRST_CHAR
#define CGEAR_HOME_SHEET_TILES 307
#define CGEAR_HOME_ART_FIRST_CHAR CGEAR_HOME_SHEET_TILES
#define CGEAR_HOME_ART_TILES_MAX 181
#define CGEAR_PAGE_ART_FIRST_CHAR CGEAR_BEZEL_TILES
#define CGEAR_DEXNAV_ART_TILES_MAX 272
#define CGEAR_PARTY_ART_TILES_MAX 85
#define CGEAR_PARTY_SLOT_TILES_MAX 65
#define CGEAR_POCKET_ART_TILES_MAX 206
#define CGEAR_POCKET_MARKS_TILES_MAX 88
#define CGEAR_MAP_ART_TILES_MAX 296
#define CGEAR_MAP_VIGNETTE_TILES_MAX 140
#define CGEAR_MAP_BG_TILES_MAX 144
#define CGEAR_MAP_TILES_MAX (CGEAR_SWAP_FIRST_CHAR - CGEAR_BEZEL_TILES)

// The BG palette rows every page keeps the same: the bezel's, the art's (CGEAR_ART_PALETTES_MAX), the loading
// screen's (while the pages change)
#define CGEAR_ROW_BEZEL 0
#define CGEAR_ROW_ART 4
#define CGEAR_ART_PALETTES_MAX 4
// The status icons' rows when they are BG tiles (DexNav, and every page change), the Area sheet's
// CGEAR_STATUS_ICON_ROWS rows: no page writes others there until it shows
#define CGEAR_ROW_STATUS_ICONS (CGEAR_ROW_ART + CGEAR_ART_PALETTES_MAX)
#define CGEAR_ROW_LOADING 14
#define CGEAR_LOADING_PALETTES_MAX 2

// The theme's colours: in every palette of the art, the loading screen, the grid and the marks, colours 13 to 15 are
// the bezel's 1, 2 and 8 as the skin and the gender show it (its highlight, main and shade tones)
#define CGEAR_THEME_FIRST 13
#define CGEAR_THEME_COUNT 3

// The text's colours, the art's own: colour 1 is the letters' and 2 their shadow, in every palette of the art
#define CGEAR_TEXT_LETTER 1
#define CGEAR_TEXT_SHADOW 2

// The bars, in tiles
#define CGEAR_STATUS_BAR_Y 0
#define CGEAR_TAB_BAR_Y 21
#define CGEAR_BAR_HEIGHT 3

// Where the icons' OBJs land from their actors: the Pokémon icons' cells (32 by 32) and the type icons' (32 by 16,
// the status icons on Home) both put the OBJ 11 pixels left of the actor's x, not 16 (as the sub OAM shows them);
// a Pokémon icon's is 16 above its y
#define CGEAR_ICON_OBJ_LEFT 11
#define CGEAR_ICON_OBJ_TOP 16

#define CGEAR_TILE_SIZE 0x20
#define CGEAR_PALETTE_SIZE 0x20

// The pages' font: ARCID_FONT's small font, with lines 10 pixels apart, as the Pokédex's Info panels use
#define CGEAR_FONT_FILE 1
// The rule for the small font's places: its letters sit 2 pixels higher in their line than the large font's, so every
// y it is printed at is 2 lower than the text's box (each layout's *_TEXT_Y, NAME_Y and LEVEL_Y add this)
#define CGEAR_FONT_DROP 2

// Queues a BG's screen for the next VBlank, or while the screens are held (a page loading behind the loading screen)
// keeps it for when they no longer are
void CGearScreens_Queue(u32 bg);
void CGearScreens_Hold(BOOL held);

// Reads a piece of the art into the heap, from the C-Gear's archive
CGearArtPiece *CGearArt_Read(ArcTool *arc, u32 piece, HeapID heapId);
// A piece's map: a u16 a cell, as a screen's (its tile, 0 for none, the flips, and its palette from the piece's first
// in the bits from CGEAR_ART_CELL_PALETTE_SHIFT)
const u16 *CGearArt_GetMap(const CGearArtPiece *piece);
#define CGEAR_ART_CELL_PALETTE_SHIFT 12
// Sends a piece's tiles to a BG from firstChar (its tile 1 at firstChar)
void CGearArt_LoadTiles(const CGearArtPiece *piece, u8 bg, u32 firstChar);
// Copies a piece's palettes to colours, with the theme's colours in its slots (theme NULL: as drawn)
void CGearArt_GetColours(const CGearArtPiece *piece, u16 *colours, const u16 *theme);
// Writes a rectangle of a piece's cells, width by height from its cell srcX, srcY, into the BG's screen buffer at x, y
// (tiles), each in its palette from row, leaving the cells where the piece is clear as they are. The caller sends the
// screen
void CGearArt_Put(const CGearArtPiece *piece, u8 bg, u32 firstChar, u32 row, u32 x, u32 y, u32 srcX, u32 srcY,
                  u32 width, u32 height);

// The bezel's screen into the bezel's BG's screen buffer
void CGearArt_BufferBezel(ArcTool *arc, HeapID heapId);

// The theme's colours from the bezel's palette row as the skin and the gender show it
void CGearTheme_Read(const u16 *bezelColours, u16 *theme);
// Puts the theme's colours in the slots of count palettes
void CGearTheme_Apply(u16 *colours, u32 count, const u16 *theme);

// A rectangle of a BG's cells with tiles of its own, drawn in main RAM and sent at once: text and icons at any pixel,
// over the art of a piece (the text on a page's art) or clear (the icons). Each cell has a palette row: an image's,
// where one is drawn, the art's cell's, or the canvas's. The art (CGearCanvas_SetArt) is also what
// CGearCanvas_DrawPiece takes its pieces from
typedef struct {
    GFLBitmap *bitmap;
    const CGearArtPiece *art;
    u8 bg;
    u8 x;
    u8 y;
    u8 width;
    u8 height;
    u8 row;
    // The art under the canvas: the canvas's place in it (tiles), and whether there is any
    u8 artX;
    u8 artY;
    u8 hasArt;
    u8 unused;
    u16 firstChar;
    u8 *cellRows;
} CGearCanvas;

void CGearCanvas_Init(CGearCanvas *canvas, u8 bg, u32 x, u32 y, u32 width, u32 height, u32 firstChar, u32 row,
                      HeapID heapId);
void CGearCanvas_Free(CGearCanvas *canvas);
// Its art: a piece's cells under it, from the piece's cell artX, artY, each in its palette from row
void CGearCanvas_SetArt(CGearCanvas *canvas, const CGearArtPiece *art, u32 artX, u32 artY, u32 row);
void CGearCanvas_Clear(CGearCanvas *canvas);
// Text at x, y (pixels), its right end at x if alignRight; returns its width
u32 CGearCanvas_Print(CGearCanvas *canvas, Font *font, const StrBuf *text, int x, int y, u16 color, BOOL alignRight);
// An image of widthTiles by heightTiles 4bpp tiles in rows (a GFL bitmap's order) at x, y, its colour 0 clear, in a
// palette row: the cells it covers take that row
void CGearCanvas_DrawImage(CGearCanvas *canvas, const void *tiles, u32 widthTiles, u32 heightTiles, int x, int y,
                           u32 row, HeapID heapId);
// A rectangle of a piece's cells, width by height from its cell srcX, srcY, at x, y (pixels), in the row
void CGearCanvas_DrawPiece(CGearCanvas *canvas, const CGearArtPiece *piece, u32 srcX, u32 srcY, u32 width, u32 height,
                           int x, int y, u32 row, HeapID heapId);
void CGearCanvas_Fill(CGearCanvas *canvas, int x, int y, u32 width, u32 height, u8 colour);
// Sends its tiles and writes its cells into the BG's screen buffer; the caller sends the screen
void CGearCanvas_Flush(CGearCanvas *canvas);
// Flush's two halves: its tiles sent, and its cells written into the BG's screen buffer (Paper White 2: Party sends a
// changed slot's tiles in the VBlank that sends the screens, 2026-12-08)
void CGearCanvas_SendTiles(CGearCanvas *canvas);
void CGearCanvas_PutCells(CGearCanvas *canvas);

typedef struct CGearBars CGearBars;

// Where a page puts the bars' clock, date and icons
typedef struct {
    GameData *gameData;
    // The field's font (its message system's), whose character maps the pages' small font shares: a font of their own
    // with its own maps takes 21 KB of the touch screen's heap, and Home has 17 KB free
    Font *font;
    // The page's art, under the clock and the date, and the first character of their canvases
    const CGearArtPiece *art;
    u16 firstChar;
    // The status icons: OBJs in the given unit, palette resource and OBJ rows (Home and Party), or a canvas on the
    // bezel's BG from iconFirstChar in its BG rows (DexNav)
    u8 iconsOnObj;
    u8 iconRow;
    u16 iconFirstChar;
    ClActUnit *unit;
    u32 palette;
} CGearBarsSetup;

// The characters of the clock's and the date's canvases, and the status icons' on the bezel's BG
#define CGEAR_BARS_CHARS 24
#define CGEAR_BARS_ICON_CHARS 42
// The status icons' palette rows (the Area tab's sheet's, tools/paperwhite2/pokedex_area.py)
#define CGEAR_STATUS_ICON_ROWS 4
// The status icons (the season, the time of day and the weather): as OBJs (Home, Party, Map), one actor each in the
// page's unit (setup's unit)
#define CGEAR_STATUS_ICON_COUNT 3

CGearBars *CGearBars_Create(const CGearBarsSetup *setup, HeapID heapId);
void CGearBars_Free(CGearBars *bars);
// Keeps the clock, the date and the icons current; queues the screens that changed
void CGearBars_Update(CGearBars *bars);
// The pages' font: the game's small font (CGEAR_FONT_FILE), on the field font's maps (GFL_FontCreateWithMaps), which
// the bars make and free
Font *CGearBars_GetFont(CGearBars *bars);
// The page (CGEAR_PAGE_*) of the tab touched this frame, or -1 for none
int CGearBars_GetTouchedPage(void);
// The page of the tab left of page's for L, right of it for R, pressed this frame (the tabs' order, Map, DexNav, Home,
// Party, Pocket, wrapping round: L on Map is Pocket, R on Pocket is Map), or -1 for none (neither or both). The game's
// options have no button mode, so L is always L (the keys' L = A table, KeyRemap's, is never chosen). While the C-Gear
// is focused (paperwhite2/cgear_focus.h) START is Home on the other pages
int CGearBars_GetKeyedPage(u32 page, BOOL focused);
// The season, the time of day and the weather group shown now
void CGearBars_GetConditions(GameData *gameData, u8 *season, u8 *period, u8 *weatherGroup);

// What the berry page (below) shows of the bars: the clock's and the date's cells into the art's BG's screen buffer
// (their characters are the bars' own, which they keep current), and the status icons shown on a canvas of the
// bezel's BG in the change's characters (CGEAR_SWAP_ICONS_FIRST_CHAR) with its cells in the bezel's BG's screen buffer,
// their colours the CGEAR_STATUS_ICON_ROWS rows from CGEAR_ROW_STATUS_ICONS (as the loading screen shows them)
void CGearBars_PutClock(CGearBars *bars);
void CGearBars_InitIconCanvas(CGearBars *bars, CGearCanvas *canvas, HeapID heapId);
const u16 *CGearBars_GetIconColours(CGearBars *bars);
// Draws the clock, the date and the status icons again at the next update (once the berry page has given their
// characters back)
void CGearBars_Redraw(CGearBars *bars);

// Changing pages. The page left shows the loading screen with the next page's art in one VBlank: the bezel and the
// loading screen on the bezel's BG, the next page's art on the art's BG with the time and the date drawn into it, the
// status icons on the bezel's BG, and nothing else (no grid, cursor, picture, rings or OBJs). The field's touch screen
// then ends it and starts the next page without a wipe (FieldSubscreen_ChangeCGearPage), which leaves those as they are
// while it loads, and shows itself in the VBlank after it starts. The theme's colours are the bezel's as the skin and
// the gender show it
typedef struct CGearSwap CGearSwap;

// arc is the C-Gear's archive, bars the page left's (its font, text and the status icons it shows)
CGearSwap *CGearSwap_Create(ArcTool *arc, u32 nextPage, const u16 *bezelColours, CGearBars *bars, HeapID heapId);
// Whether the VBlank has shown it
BOOL CGearSwap_IsShown(CGearSwap *swap);
void CGearSwap_Free(CGearSwap *swap);

// The berry page (paperwhite2/cgear_berry.h; src/paperwhite2/ov082/paperwhite2_cgear_berry_page.c, compiled into every
// page's overlay as the bars are; docs/paperwhite2/plugins.md, C-Gear, "The berry page"): while the interaction menu's
// berry list is open, the page shown lends the touch screen to it, in any page and focused or not. The loading
// screen's art with its grid in the middle (no centre animation), the page's own status bar, and over the grid the
// berry's name, count, flavour chart and description and what the player has learned of the species' flavours. The page
// stops while it shows (no touches, keys, animations or VBlank work) and gets its screens, characters, colours and
// display settings back as they were when the list closes
typedef struct CGearBerryPage CGearBerryPage;

// The ranges of characters a page lends the berry page, besides the hidden BGs' screens
#define CGEAR_BERRY_HOST_RANGES 2

// What the page shown gives the berry page
typedef struct {
    GameSystem *gsys;
    CGearBars *bars;
    ArcTool *arc;
    // The page's art and its first character: the art's BG shows its status bar (and the art in the bezel's clear
    // pixels where the loading screen is clear), so its characters stay
    const CGearArtPiece *art;
    u16 artFirstChar;
    // Characters that only BG1 and BG3 show (hidden while the berry page shows): each range's first and its end, an
    // empty range for none. The berry page takes them first, then the screens of BG3 and BG1, and gives them back
    u16 chars[CGEAR_BERRY_HOST_RANGES][2];
    // The art's colours as lit, where the page darkens its palettes while an event runs (Home's palette fade), else
    // NULL
    const u16 *artColours;
} CGearBerryHost;

// Each frame while the page shows (berry NULL until the request shows): shows the berry page, follows the request's
// berry, and gives the page back. TRUE while the berry page has the touch screen: the page does nothing then
BOOL CGearBerryPage_Update(CGearBerryPage **berry, const CGearBerryHost *host);
// When the page ends with the berry page up (the touch screen's mode changing): its memory only
void CGearBerryPage_Free(CGearBerryPage *berry);

#endif // PAPERWHITE2_CGEAR_BARS_H
