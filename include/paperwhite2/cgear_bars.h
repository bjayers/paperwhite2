#ifndef PAPERWHITE2_CGEAR_BARS_H
#define PAPERWHITE2_CGEAR_BARS_H

#include "types.h"
#include "gfl/bmp.h"
#include "gfl/clact.h"
#include "struct_decls.h"

// Paper White 2: what every page of the C-Gear shares (docs/paperwhite2/plugins.md, C-Gear): its art, canvases of
// BG tiles to draw text and icons on, and the bars, the status bar at the top (the time, the season, time of day and
// weather icons, the date) and the tab bar at the bottom. The code is src/paperwhite2/ov082/paperwhite2_cgear_bars.c,
// compiled into the pages' overlay (82) and, for Home, into the C-Gear's own (79) by
// src/paperwhite2/ov079/paperwhite2_cgear_home_bars.c: the two overlays share one place in memory and never load
// together, so each has its copy, Home's under the names CGEAR_BARS_HOME gives it, so that the link has each name once

#ifdef CGEAR_BARS_HOME
#define CGearArt_Load CGearHomeArt_Load
#define CGearArt_GetPiece CGearHomeArt_GetPiece
#define CGearArt_LoadTiles CGearHomeArt_LoadTiles
#define CGearArt_LoadPalette CGearHomeArt_LoadPalette
#define CGearArt_Put CGearHomeArt_Put
#define CGearCanvas_Init CGearHomeCanvas_Init
#define CGearCanvas_Free CGearHomeCanvas_Free
#define CGearCanvas_SetArt CGearHomeCanvas_SetArt
#define CGearCanvas_Clear CGearHomeCanvas_Clear
#define CGearCanvas_Print CGearHomeCanvas_Print
#define CGearCanvas_DrawImage CGearHomeCanvas_DrawImage
#define CGearCanvas_Fill CGearHomeCanvas_Fill
#define CGearCanvas_DrawPiece CGearHomeCanvas_DrawPiece
#define CGearCanvas_Flush CGearHomeCanvas_Flush
#define CGearBars_Create CGearHomeBars_Create
#define CGearBars_Free CGearHomeBars_Free
#define CGearBars_Update CGearHomeBars_Update
#define CGearBars_GetTouchedTab CGearHomeBars_GetTouchedTab
#define CGearBars_GetConditions CGearHomeBars_GetConditions
#define CGearBars_GetFont CGearHomeBars_GetFont
#endif

// The C-Gear's archive's member with the pages' art, before the background pictures
// (tools/paperwhite2/cgear_pages.py)
#define CGEAR_ART_MEMBER 31

// The art's pieces, each a PNG of res/paperwhite2/cgear/ (its README has each one's place, palette and limits)
enum {
    CGEAR_ART_STATUS_BAR,
    CGEAR_ART_TAB_BAR,
    CGEAR_ART_GRID,
    CGEAR_ART_DEXNAV_BAR,
    CGEAR_ART_DEXNAV_METHODS,
    CGEAR_ART_DEXNAV_MARKS,
    CGEAR_ART_PARTY_SLOT,
    CGEAR_ART_TEXT,
    CGEAR_ART_COUNT,
};

// A piece: its size in tiles, its tile count without the blank tile 0, its colours, then its map, a cell's tile with
// the screen's flip bits (0 where the piece is clear); its tiles follow, from tile 1, after the map padded to 4 bytes
typedef struct {
    u8 width;
    u8 height;
    u16 tileCount;
    u16 colours[16];
    u16 map[];
} CGearArtPiece;

// The pages, in the tabs' order, and the tab bar's tabs (the last one has no page yet)
enum {
    CGEAR_PAGE_HOME,
    CGEAR_PAGE_DEXNAV,
    CGEAR_PAGE_PARTY,
    CGEAR_PAGE_COUNT,
};
#define CGEAR_TAB_COUNT 4

// The bars, in tiles
#define CGEAR_STATUS_BAR_Y 0
#define CGEAR_TAB_BAR_Y 21
#define CGEAR_BAR_HEIGHT 3

// Where the icons' OBJs land from their actors: the Pokémon icons' cells (32 by 32) and the type icons' (32 by 16,
// the status icons on Home) both put the OBJ 11 pixels left of the actor's x, not 16 (as the sub OAM shows them);
// a Pokémon icon's is 16 above its y
#define CGEAR_ICON_OBJ_LEFT 11
#define CGEAR_ICON_OBJ_TOP 16

// The tiles a canvas can have: the whole touch screen
#define CGEAR_CANVAS_CELLS_MAX (32 * 24)

#define CGEAR_TILE_SIZE 0x20
#define CGEAR_PALETTE_SIZE 0x20

// The pages' font: ARCID_FONT's small font, with lines 10 pixels apart, as the Pokédex's Info panels use
#define CGEAR_FONT_FILE 1
// The rule for the small font's places: its letters sit 2 pixels higher in their line than the large font's, so every
// y it is printed at is 2 lower than the text's box (each layout's *_TEXT_Y, NAME_Y and LEVEL_Y add this)
#define CGEAR_FONT_DROP 2

// The text's colours: in the text piece's palette on the pages' text BG, and the same indices in the status bar's
// palette, whose time and date are drawn on its art
#define CGEAR_TEXT_LETTER 15
#define CGEAR_TEXT_SHADOW 14

void *CGearArt_Load(ArcTool *arc, HeapID heapId);
const CGearArtPiece *CGearArt_GetPiece(const void *art, u32 piece);
// Sends a piece's tiles to a BG from firstChar (its tile 1 at firstChar), and its colours to a palette row
void CGearArt_LoadTiles(const void *art, u32 piece, u8 bg, u32 firstChar);
void CGearArt_LoadPalette(const void *art, u32 piece, u8 bg, u32 row);
// Writes a rectangle of a piece's cells, width by height from its cell srcX, srcY, into the BG's screen buffer at x, y
// (tiles), leaving the cells where the piece is clear as they are. The caller sends the screen
void CGearArt_Put(const void *art, u32 piece, u8 bg, u32 firstChar, u32 row, u32 x, u32 y, u32 srcX, u32 srcY,
                  u32 width, u32 height);

// A rectangle of a BG's cells with tiles of its own, drawn in main RAM and sent at once: text and icons at any pixel,
// over the art of a piece (a status bar's time) or clear (the pages' text BG). Each cell has a palette row: an
// image's, where one is drawn, or the canvas's. The art (CGearCanvas_SetArt) is also what CGearCanvas_DrawPiece takes
// its pieces from
typedef struct {
    GFLBitmap *bitmap;
    const void *art;
    u8 bg;
    u8 x;
    u8 y;
    u8 width;
    u8 height;
    u8 row;
    // The art under the canvas: its piece, the canvas's place in it (tiles), and whether there is any
    u8 artPiece;
    u8 artX;
    u8 artY;
    u8 hasArt;
    u16 firstChar;
    u8 *cellRows;
} CGearCanvas;

void CGearCanvas_Init(CGearCanvas *canvas, u8 bg, u32 x, u32 y, u32 width, u32 height, u32 firstChar, u32 row,
                      HeapID heapId);
void CGearCanvas_Free(CGearCanvas *canvas);
// Its art: a piece's cells under it, from the piece's cell artX, artY, drawn in the piece's row
void CGearCanvas_SetArt(CGearCanvas *canvas, const void *art, u32 piece, u32 artX, u32 artY, u32 row);
void CGearCanvas_Clear(CGearCanvas *canvas);
// Text at x, y (pixels), its right end at x if alignRight; returns its width
u32 CGearCanvas_Print(CGearCanvas *canvas, Font *font, const StrBuf *text, int x, int y, u16 color, BOOL alignRight);
// An image of widthTiles by heightTiles 4bpp tiles in rows (a GFL bitmap's order) at x, y, its colour 0 clear, in a
// palette row: the cells it covers take that row
void CGearCanvas_DrawImage(CGearCanvas *canvas, const void *tiles, u32 widthTiles, u32 heightTiles, int x, int y,
                           u32 row, HeapID heapId);
// A rectangle of a piece's cells, width by height from its cell srcX, srcY, at x, y (pixels), in the piece's row
void CGearCanvas_DrawPiece(CGearCanvas *canvas, u32 piece, u32 srcX, u32 srcY, u32 width, u32 height, int x, int y,
                           u32 row, HeapID heapId);
void CGearCanvas_Fill(CGearCanvas *canvas, int x, int y, u32 width, u32 height, u8 colour);
// Sends its tiles and writes its cells into the BG's screen buffer; the caller sends the screen
void CGearCanvas_Flush(CGearCanvas *canvas);

typedef struct CGearBars CGearBars;

// Where a page puts the bars
typedef struct {
    GameData *gameData;
    // The field's font (its message system's), whose character maps the pages' small font shares: a font of their own
    // with its own maps takes 21 KB of the touch screen's heap, and Home has 17 KB free
    Font *font;
    // The art (CGearArt_Load), the BG of the bars' art, the first character of theirs, and their palette rows
    const void *art;
    u8 bg;
    u8 statusRow;
    u8 tabRow;
    // The status icons: OBJs in the given unit, palette resource and rows (Home, which has no BG above its bars), or
    // a canvas on iconBg in its rows (the pages)
    u8 iconsOnObj;
    u8 iconBg;
    u8 iconRow;
    u16 firstChar;
    u16 iconFirstChar;
    ClActUnit *unit;
    u32 palette;
    // The page shown, whose tab is lit
    u8 page;
} CGearBarsSetup;

// How many characters the bars take on their BG from firstChar: the status bar's art and its time and date (36),
// then from the half the tab bar's art; and on the icons' BG for the pages
#define CGEAR_BARS_CHARS_MAX 192
#define CGEAR_BARS_ICON_CHARS 39
// The status icons' palette rows (the Area tab's sheet's, tools/paperwhite2/pokedex_area.py)
#define CGEAR_STATUS_ICON_ROWS 4

CGearBars *CGearBars_Create(const CGearBarsSetup *setup, HeapID heapId);
void CGearBars_Free(CGearBars *bars);
// Keeps the clock, the date and the icons current; sends what changed
void CGearBars_Update(CGearBars *bars);
// The pages' font: the game's small font (CGEAR_FONT_FILE), on the field font's maps (GFL_FontCreateWithMaps), which
// the bars make and free
Font *CGearBars_GetFont(CGearBars *bars);
// The tab touched this frame, or -1
int CGearBars_GetTouchedTab(void);
// The season, the time of day and the weather group shown now
void CGearBars_GetConditions(GameData *gameData, u8 *season, u8 *period, u8 *weatherGroup);

#endif // PAPERWHITE2_CGEAR_BARS_H
