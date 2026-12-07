#include "types.h"
#include "app/townmap/townmap_data.h"
#include "constants/arc.h"
#include "constants/sound.h"
#include "constants/zones.h"
#include "field/app_call.h"
#include "field/field.h"
#include "field/hidden_event.h"
#include "field/player_action.h"
#include "field/player_state.h"
#include "field/townmap_util.h"
#include "gfl/arc.h"
#include "gfl/clact.h"
#include "gfl/heap.h"
#include "gfl/key.h"
#include "gfl/sound.h"
#include "gfl/touchpanel.h"
#include "nitro/gx.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nnsys/g2d.h"
#include "paperwhite2/cgear_event.h"
#include "paperwhite2/cgear_pages.h"
#include "paperwhite2/field_moves.h"
#include "paperwhite2/roamers.h"
#include "paperwhite2/version_places.h"
#include "save/event_work.h"
#include "save/player_info.h"
#include "save/records.h"
#include "system/game_data.h"
#include "system/game_event.h"
#include "system/game_system.h"
#include "system/palanm.h"
#include "system/poke_icon.h"

// Paper White 2: the C-Gear's Map page, in overlay 82 with the DexNav (since 2026-12-05; overlay 85 before, which
// Party's menu needed), the pages' and bars' code there its own. See
// include/paperwhite2/cgear_pages.h and
// docs/paperwhite2/plugins.md, C-Gear, "Map". Its sprites are OBJs of the Pokémon icons' 32 by 32 cell, each picture at
// its frame's top left (cgear_pages.py's SPRITES), so a sprite's top left is where it is placed

// The sprites' frames: the round Fly button (Home's circle with map_buttons.png's icon), map_marks.png's, then a
// roamer's icon for each roamer (its shape's cell of map_roamers.png, which the build centres on the frame's (7, 7) for
// 8 by 8 cells)
enum {
    MAP_FRAME_FLY_BUTTON,
    MAP_FRAME_PLAYER,
    MAP_FRAME_FILL_BIG,
    MAP_FRAME_FILL_SMALL,
    MAP_FRAME_MINOR,
    MAP_FRAME_MARKS_COUNT,
    MAP_FRAME_ROAMERS = MAP_FRAME_MARKS_COUNT,
    MAP_FRAME_COUNT = MAP_FRAME_ROAMERS + ROAMERS_COUNT,
};

// The OBJ palette rows: a roamer's own (map_roamers.png's palette with the roamer's colour in 1, made by the build),
// the status icons' (the bars'), the marks' (the player marker's and the minor places' markers'), the visited fills' (a
// copy of the marks' that pulses in the fly mode) and the round Fly button's, normal and pressed (Home's buttons' rows
// 0 and 1, the player's gender's)
#define ROW_ROAMERS 0
#define ROW_MARKS 12
#define ROW_FILLS 13
#define ROW_BUTTONS 14
// The marks' piece's palettes: the marks', then the buttons' normal and pressed for the boy, then for the girl
#define MARKS_PALETTES 5
#define BUTTON_PALETTES 2

// The round Fly button, as Home's side buttons: its middle at Home's Trainer Card's, its touch area a circle round it
#define BUTTON_MIDDLE_X 19
#define BUTTON_MIDDLE_Y 70
#define BUTTON_RADIUS 10
// The circle's middle in its 32 by 32 frame (Home's cells put the circle at -16, -16)
#define BUTTON_MIDDLE 16
// Each sprite's pixel that is on its place: the player marker's point, a fill's, a minor place's marker's and a
// roamer's middle
#define PLAYER_POINT_X 7
#define PLAYER_POINT_Y 23
#define FILL_BIG_MIDDLE 7
#define FILL_SMALL_MIDDLE 3
#define MINOR_MIDDLE 3
#define ROAMER_MIDDLE 7
// How near a touch must be to a visited place's middle to fly there, in the fly mode
#define FILL_BIG_REACH 8
#define FILL_SMALL_REACH 6

// The focused Fly button (paperwhite2/cgear_focus.h), as Home's highlighted side buttons: its pressed row, which fades
// from its pressed colours towards its normal ones and back, FOCUS_FADE_FRAMES updates a cycle, by the square of a
// triangle (near the pressed colours most of the cycle)
#define FOCUS_FADE_FRAMES 32
// The fills' pulse in the fly mode: towards the theme's highlight and back, up to this many sixteenths
#define PULSE_FRAMES 32
#define PULSE_MAX 12
// The player marker bobs as the town map's does (its sequence 6): a pixel a step up to 3, a step every 8 frames
#define BOB_FRAMES 8
#define BOB_STEPS 6
// The most places with a fill (the places the player can fly to: 25 in White 2's town map)
#define FILLS_MAX 28
// The most minor places with a marker (the save's visited places, a bit each in a u32: 30 in White 2's town map)
#define MINORS_MAX 32
// How often the places, the roamers and whether Fly can be used are read again
#define REFRESH_FRAMES 30
// The record a flight adds to, as the town map's Fly does (FieldAppCall_GetTownMapResult)
#define RECORD_FLIGHTS 0x2a

// Where the Pokémon icons' cell puts its OBJ: 16 pixels left of and above the actor, as measured on the screen with
// these sprites (a fill's middle on its circle's). The icons' own CGEAR_ICON_OBJ_LEFT, 11, is 5 more to the right
#define OBJ_OFFSET 16
#define OBJ_X(left) ((left) + OBJ_OFFSET)
#define OBJ_Y(top) ((top) + OBJ_OFFSET)

struct CGearMap {
    CGearPageContext *context;
    CGearMapPlaces *places;
    u32 chars;
    u32 cells;
    ClActor *button;
    ClActor *player;
    ClActor *roamers[ROAMERS_COUNT];
    // A fill for each place with a kind, in the places' order
    ClActor *fills[FILLS_MAX];
    u8 fillPlaces[FILLS_MAX];
    // A marker for each minor place, in the places' order
    ClActor *minors[MINORS_MAX];
    u8 minorPlaces[MINORS_MAX];
    u8 fillCount;
    u8 minorCount;
    u8 canFly;
    u8 flyMode;
    u8 refreshWait;
    u8 frame;
    // The player's place, or the count for none
    u8 playerPlace;
    // Whether the Fly button has the focus's highlight, and the update it took it
    u8 highlighted;
    u8 highlightFrame;
    // The button's normal and pressed colours (in marksColours), and its pressed row as shown
    u16 *buttonColours;
    u16 fadeColours[16];
    // The routes' and connectors' cells, and which of them show (a bit each)
    CGearMapLines *lines;
    u32 shownLines[CGEAR_MAP_LINES_MAX / 32];
    u16 routeColours[16];
    u16 marksColours[MARKS_PALETTES * 16];
    u16 fillColours[16];
    u16 roamerColours[ROAMERS_COUNT * 16];
};

static void CGearMap_SetPos(ClActor *actor, int left, int top) {
    ClActorPos pos;

    pos.x = OBJ_X(left);
    pos.y = OBJ_Y(top);
    ClActor_SetPos(actor, &pos);
}

static ClActor *CGearMap_CreateActor(CGearMap *map, u32 frame, u32 row, u8 priority, u8 bgPriority) {
    CGearPageContext *context = map->context;
    ClActorSetup setup;
    ClActor *actor;
    NNSG2dImageProxy image;
    NNSG2dImagePaletteProxy palette;

    MI_CpuFill8(&setup, 0, sizeof(ClActorSetup));
    setup.priority = priority;
    setup.bgPriority = bgPriority;
    actor = ClActor_Create(context->unit, map->chars, context->palette, map->cells, &setup, CLACT_SURFACE_SUB,
                           context->heapId);
    ClActor_SetAutoAnim(actor, FALSE);
    ClActSys_GetCharProxy(map->chars, &image);
    image.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] += frame * CGEAR_ICON_FRAME_SIZE;
    ClActor_SetImageProxy(actor, &image);
    ClActor_GetPlttProxy(actor, &palette);
    palette.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] = row * CGEAR_PALETTE_SIZE;
    ClActor_SetPlttProxy(actor, &palette);
    ClActor_SetPalette(actor, 0, TRUE);
    ClActor_SetVisible(actor, FALSE);
    return actor;
}

// A sprite piece's frames (4 tiles across, its map's size a multiple of 4, so the tiles follow it at once), after
// the blank tile 0, into the page's characters from frame first
static void CGearMap_LoadFrames(CGearMap *map, const CGearArtPiece *piece, u32 first) {
    const u16 *tiles = CGearArt_GetMap(piece) + piece->width * piece->height;

    ClActSys_WriteCharData(map->chars, (void *)(tiles + CGEAR_TILE_SIZE / sizeof(u16)),
                           (piece->tileCount - 1) * CGEAR_TILE_SIZE, first * CGEAR_ICON_FRAME_SIZE, CLACT_VRAM_SUB);
}

// The place of a zone as the town map shows it (indoors their town's, the Union Room's the one it was entered from),
// or the count for none
static u32 CGearMap_FindPlace(CGearMap *map, u32 zone) {
    u32 i;

    zone = TownMap_GetMapZone(map->context->gameData, zone);
    for (i = 0; i < map->places->count; i++) {
        if (map->places->places[i].zone == zone) {
            break;
        }
    }
    return i;
}

// Whether the town map shows a place (some only once a flag is set)
static BOOL CGearMap_IsShown(GameData *gameData, const CGearMapPlace *place) {
    return place->shownFlag == TOWNMAP_NO_FLAG || TownMap_CheckFlag(gameData, place->shownFlag);
}

// Whether the player can fly to a place: it is shown and arrived at, and it isn't the other one of Black City and
// White Forest, which share a circle (TownMap_GetMapZone's choice)
static BOOL CGearMap_IsVisited(CGearMap *map, const CGearMapPlace *place) {
    GameData *gameData = map->context->gameData;
    BOOL black2 = PaperWhite2_IsPlaceBlack2(GameData_GetEventWork(gameData), VERSION_PLACE_BLACK_CITY);

    if ((place->zone == ZONE_BLACK_CITY && !black2) || (place->zone == ZONE_WHITE_FOREST && black2)) {
        return FALSE;
    }
    if (!CGearMap_IsShown(gameData, place)) {
        return FALSE;
    }
    return place->arrivalFlag != TOWNMAP_NO_FLAG && TownMap_CheckFlag(gameData, place->arrivalFlag);
}

// Whether the player has been in a minor place that is shown: by the save's visited places, as it has no arrival flag
static BOOL CGearMap_IsMinorVisited(CGearMap *map, const RoamersSave *save, const CGearMapPlace *place) {
    return CGearMap_IsShown(map->context->gameData, place) && Roamers_IsPlaceVisited(save, place->visitedPlace);
}

// Whether Fly can be used where the player stands, by a party Pokémon that knows it or can learn it with the HM in
// the bag (the Town Map's and the party's rule)
static BOOL CGearMap_CanFly(GameSystem *gsys) {
    PlayerActionPossibilities action;

    CalcPlayerActionPossibilities(GSYS_GetField(gsys), &action);
    return PaperWhite2_FieldMoves_FindFlyUser(gsys, &action) != FIELD_MOVE_NO_USER;
}

// The fills' colours: the marks', or in the fly mode a step of the pulse towards the theme's highlight
static void CGearMap_LoadFillColours(CGearMap *map) {
    u32 step = map->frame % PULSE_FRAMES;
    u32 fraction = 0;

    if (map->flyMode) {
        fraction = (step < PULSE_FRAMES / 2 ? step : PULSE_FRAMES - step) * PULSE_MAX / (PULSE_FRAMES / 2);
    }
    BlendColors(map->marksColours, map->fillColours, 16, fraction, map->context->theme[0]);
    DC_FlushRange(map->fillColours, sizeof(map->fillColours));
    GXS_LoadOBJPltt(map->fillColours, ROW_FILLS * CGEAR_PALETTE_SIZE, CGEAR_PALETTE_SIZE);
}

// The player marker's point on the player's place, bobbing as the town map's does
static void CGearMap_PutPlayer(CGearMap *map) {
    static const s8 sBob[BOB_STEPS] = { 0, -1, -2, -3, -2, -1 };

    if (map->playerPlace < map->places->count) {
        const CGearMapPlace *here = &map->places->places[map->playerPlace];

        CGearMap_SetPos(map->player, here->x - PLAYER_POINT_X,
                        here->y - PLAYER_POINT_Y + sBob[map->frame / BOB_FRAMES % BOB_STEPS]);
    }
}

// The visited routes' palette, in the row after the art's: the art's first, with the theme's, and its routes' lines in
// the theme's highlight
static void CGearMap_LoadRouteColours(CGearMap *map) {
    const CGearArtPiece *art = map->context->art;

    MI_CpuCopy16(art->colours, map->routeColours, CGEAR_PALETTE_SIZE);
    CGearTheme_Apply(map->routeColours, 1, map->context->theme);
    map->routeColours[CGEAR_MAP_ROUTE_INDEX] = map->context->theme[0];
    DC_FlushRange(map->routeColours, sizeof(map->routeColours));
    GXS_LoadBGPltt(map->routeColours, (CGEAR_ROW_ART + art->paletteCount) * CGEAR_PALETTE_SIZE, CGEAR_PALETTE_SIZE);
}

// Whether a line's end (CGEAR_MAP_END_*) is visited: a route or a place with no arrival flag by the save, another
// place as its fill shows
static BOOL CGearMap_IsEndVisited(CGearMap *map, const RoamersSave *save, u32 end) {
    if (end >= CGEAR_MAP_END_PLACE) {
        return CGearMap_IsVisited(map, &map->places->places[end - CGEAR_MAP_END_PLACE]);
    }
    if (end >= CGEAR_MAP_END_VISITED_PLACE) {
        return Roamers_IsPlaceVisited(save, end - CGEAR_MAP_END_VISITED_PLACE);
    }
    return Roamers_IsRouteVisited(save, end);
}

// Each route and connector whose ends are both visited, once: its cells in the highlight's palette (the art put them
// in its own; a cell two lines share lit if either is). The save and the arrival flags only ever add places
static void CGearMap_ShowRoutes(CGearMap *map, const RoamersSave *save) {
    const CGearArtPiece *art = map->context->art;
    const CGearMapLine *line = (const CGearMapLine *)(map->lines + 1);
    BOOL changed = FALSE;
    u32 i, j;

    for (i = 0; i < map->lines->count; i++) {
        if (!(map->shownLines[i / 32] & (1 << (i % 32))) && CGearMap_IsEndVisited(map, save, line->ends[0]) &&
            CGearMap_IsEndVisited(map, save, line->ends[1])) {
            map->shownLines[i / 32] |= 1 << (i % 32);
            changed = TRUE;
            for (j = 0; j < line->cellCount; j++) {
                CGearArt_Put(art, CGEAR_BG_ART, CGEAR_PAGE_ART_FIRST_CHAR, CGEAR_ROW_ART + art->paletteCount,
                             line->cells[j].x, line->cells[j].y, line->cells[j].x, line->cells[j].y, 1, 1);
            }
        }
        line = (const CGearMapLine *)&line->cells[line->cellCount];
    }
    if (changed) {
        CGearScreens_Queue(CGEAR_BG_ART);
    }
}

// Shows what the save says: the player marker, the roamers, the visited places (fills and minor places' markers) and
// routes and the Fly button
static void CGearMap_Refresh(CGearMap *map) {
    GameData *gameData = map->context->gameData;
    RoamersSave *save = Roamers_GetSave(gameData);
    u32 i;

    CGearMap_ShowRoutes(map, save);
    map->playerPlace = CGearMap_FindPlace(map, PlayerState_GetZoneID(GameData_GetPlayerState(gameData)));
    CGearMap_PutPlayer(map);
    ClActor_SetVisible(map->player, map->playerPlace < map->places->count);
    for (i = 0; i < ROAMERS_COUNT; i++) {
        const Roamer *roamer = &save->roamers[i];
        u32 place = CGearMap_FindPlace(map, roamer->zone);
        BOOL shown = roamer->state == ROAMER_STATE_ROAMING && place < map->places->count && !map->flyMode;

        if (shown) {
            CGearMap_SetPos(map->roamers[i], map->places->places[place].x - ROAMER_MIDDLE,
                            map->places->places[place].y - ROAMER_MIDDLE);
        }
        ClActor_SetVisible(map->roamers[i], shown);
    }
    for (i = 0; i < map->fillCount; i++) {
        ClActor_SetVisible(map->fills[i], CGearMap_IsVisited(map, &map->places->places[map->fillPlaces[i]]));
    }
    for (i = 0; i < map->minorCount; i++) {
        ClActor_SetVisible(map->minors[i],
                           CGearMap_IsMinorVisited(map, save, &map->places->places[map->minorPlaces[i]]));
    }
    map->canFly = CGearMap_CanFly(map->context->gsys);
    if (!map->canFly) {
        map->flyMode = FALSE;
    }
    ClActor_SetVisible(map->button, map->canFly);
}

// The fly mode on or off: the button pressed (its pressed row) while it is on, the roamers hidden, the fills' pulse;
// the minor places' markers, which aren't places to fly to, stay as they are
static void CGearMap_SetFlyMode(CGearMap *map, BOOL on) {
    map->flyMode = on;
    ClActor_SetPalette(map->button, on, TRUE);
    CGearMap_Refresh(map);
    CGearMap_LoadFillColours(map);
}

// A place's visited mark, hidden until the place is visited: its frame's middle on the place's anchor
static ClActor *CGearMap_CreateMark(CGearMap *map, const CGearMapPlace *place, u32 frame, u32 row, int middle) {
    ClActor *mark = CGearMap_CreateActor(map, frame, row, 2, 1);

    CGearMap_SetPos(mark, place->x - middle, place->y - middle);
    return mark;
}

CGearMap *CGearMap_Create(CGearPageContext *context) {
    CGearMap *map = GFL_HeapAllocate(context->heapId, sizeof(CGearMap), TRUE, "paperwhite2_cgear_map.c", __LINE__);
    ArcTool *arc = GFL_ArcSysCreateFileHandle(ARCID_POKEICON, context->heapId);
    CGearArtPiece *piece;
    u32 gender;
    u32 i;

    map->context = context;
    map->cells = ClActSys_LoadCellAnims(arc, PokeIcon_GetCellFile_Sub(), getOBJTileMapping_SubEng(), context->heapId);
    GFL_ArcToolFree(arc);
    map->chars = ClActSys_AllocChars(MAP_FRAME_COUNT * CGEAR_ICON_FRAME_SIZE, CLACT_VRAM_SUB, context->heapId);
    map->places = (CGearMapPlaces *)CGearArt_Read(context->arc, CGEAR_ART_MAP_PLACES, context->heapId);
    map->lines = (CGearMapLines *)CGearArt_Read(context->arc, CGEAR_ART_MAP_ROUTES, context->heapId);
    CGearMap_LoadRouteColours(map);

    // The marks in the art's colours with the theme's, the fills in a copy of them, the Fly button in the player's
    // gender's; each roamer in its own block
    piece = CGearArt_Read(context->arc, CGEAR_ART_MAP_MARKS, HEAPID_TAIL(context->heapId));
    CGearMap_LoadFrames(map, piece, MAP_FRAME_FLY_BUTTON);
    CGearArt_GetColours(piece, map->marksColours, context->theme);
    GFL_HeapFree(piece);
    DC_FlushRange(map->marksColours, sizeof(map->marksColours));
    GXS_LoadOBJPltt(map->marksColours, ROW_MARKS * CGEAR_PALETTE_SIZE, CGEAR_PALETTE_SIZE);
    gender = getTrainerGender(GetGameDataPlayerInfo(context->gameData)) & 1;
    map->buttonColours = &map->marksColours[(1 + gender * BUTTON_PALETTES) * 16];
    GXS_LoadOBJPltt(map->buttonColours, ROW_BUTTONS * CGEAR_PALETTE_SIZE, BUTTON_PALETTES * CGEAR_PALETTE_SIZE);
    piece = CGearArt_Read(context->arc, CGEAR_ART_MAP_ROAMERS, HEAPID_TAIL(context->heapId));
    CGearMap_LoadFrames(map, piece, MAP_FRAME_ROAMERS);
    CGearArt_GetColours(piece, map->roamerColours, NULL);
    GFL_HeapFree(piece);
    DC_FlushRange(map->roamerColours, sizeof(map->roamerColours));
    GXS_LoadOBJPltt(map->roamerColours, ROW_ROAMERS * CGEAR_PALETTE_SIZE, sizeof(map->roamerColours));

    // The player marker over the roamers, both over the fills and the minor places' markers (in the marks' row, so
    // they don't pulse); the round Fly button over the bezel
    map->player = CGearMap_CreateActor(map, MAP_FRAME_PLAYER, ROW_MARKS, 0, 1);
    for (i = 0; i < ROAMERS_COUNT; i++) {
        map->roamers[i] = CGearMap_CreateActor(map, MAP_FRAME_ROAMERS + i, ROW_ROAMERS + i, 1, 1);
    }
    for (i = 0; i < map->places->count; i++) {
        const CGearMapPlace *place = &map->places->places[i];

        if (place->kind == CGEAR_MAP_KIND_MINOR) {
            if (map->minorCount < MINORS_MAX) {
                map->minors[map->minorCount] =
                    CGearMap_CreateMark(map, place, MAP_FRAME_MINOR, ROW_MARKS, MINOR_MIDDLE);
                map->minorPlaces[map->minorCount] = i;
                map->minorCount++;
            }
        } else if (place->kind != CGEAR_MAP_KIND_NONE && map->fillCount < FILLS_MAX) {
            BOOL big = place->kind == CGEAR_MAP_KIND_BIG;
            u32 frame = big ? MAP_FRAME_FILL_BIG : MAP_FRAME_FILL_SMALL;

            map->fills[map->fillCount] =
                CGearMap_CreateMark(map, place, frame, ROW_FILLS, big ? FILL_BIG_MIDDLE : FILL_SMALL_MIDDLE);
            map->fillPlaces[map->fillCount] = i;
            map->fillCount++;
        }
    }
    map->button = CGearMap_CreateActor(map, MAP_FRAME_FLY_BUTTON, ROW_BUTTONS, 0, 0);
    CGearMap_SetPos(map->button, BUTTON_MIDDLE_X - BUTTON_MIDDLE, BUTTON_MIDDLE_Y - BUTTON_MIDDLE);
    CGearMap_SetFlyMode(map, FALSE);
    return map;
}

void CGearMap_Free(CGearMap *map) {
    u32 i;

    ClActor_Delete(map->button);
    ClActor_Delete(map->player);
    for (i = 0; i < ROAMERS_COUNT; i++) {
        ClActor_Delete(map->roamers[i]);
    }
    for (i = 0; i < map->fillCount; i++) {
        ClActor_Delete(map->fills[i]);
    }
    for (i = 0; i < map->minorCount; i++) {
        ClActor_Delete(map->minors[i]);
    }
    GFL_HeapFree(map->lines);
    GFL_HeapFree(map->places);
    ClActSys_FreeChars(map->chars);
    ClActSys_FreeCellAnims(map->cells);
    GFL_HeapFree(map);
}

// The visited place a touch in the fly mode is on, or the count for none (only the places with a fill: the minor
// places aren't places to fly to)
static u32 CGearMap_GetTouchedPlace(CGearMap *map, u32 x, u32 y) {
    u32 i;

    for (i = 0; i < map->fillCount; i++) {
        const CGearMapPlace *place = &map->places->places[map->fillPlaces[i]];
        int reach = place->kind == CGEAR_MAP_KIND_BIG ? FILL_BIG_REACH : FILL_SMALL_REACH;
        int dx = (int)x - place->x;
        int dy = (int)y - place->y;

        if (dx * dx + dy * dy <= reach * reach && CGearMap_IsVisited(map, place)) {
            return map->fillPlaces[i];
        }
    }
    return map->places->count;
}

// The focus's highlight on the Fly button where it shows, out of the fly mode: the button in its pressed row, which
// fades (FOCUS_FADE_FRAMES) from the pressed colours in the first update; the row's own colours again without it
static void CGearMap_UpdateHighlight(CGearMap *map) {
    BOOL highlighted = map->context->focused && map->canFly && !map->flyMode;
    s32 half = FOCUS_FADE_FRAMES / 2;
    s32 part;
    u32 i;

    if (highlighted != map->highlighted) {
        map->highlighted = highlighted;
        map->highlightFrame = map->frame;
        ClActor_SetPalette(map->button, highlighted || map->flyMode, TRUE);
    }
    part = (u8)(map->frame - map->highlightFrame) % FOCUS_FADE_FRAMES;
    if (part > half) {
        part = FOCUS_FADE_FRAMES - part;
    }
    part = highlighted ? part * part * 16 / (half * half) : 0;
    for (i = 0; i < 16; i++) {
        BlendColors(&map->buttonColours[16 + i], &map->fadeColours[i], 1, part, map->buttonColours[i]);
    }
    DC_FlushRange(map->fadeColours, sizeof(map->fadeColours));
    GXS_LoadOBJPltt(map->fadeColours, (ROW_BUTTONS + 1) * CGEAR_PALETTE_SIZE, CGEAR_PALETTE_SIZE);
}

BOOL CGearMap_Update(CGearMap *map, BOOL active, CGearPageRequest *request) {
    u32 x, y, place;
    int dx, dy;

    map->frame++;
    if (++map->refreshWait >= REFRESH_FRAMES) {
        map->refreshWait = 0;
        CGearMap_Refresh(map);
    }
    CGearMap_PutPlayer(map);
    if (map->flyMode) {
        CGearMap_LoadFillColours(map);
    }
    if (!active) {
        if (map->flyMode) {
            CGearMap_SetFlyMode(map, FALSE);
        }
        CGearMap_UpdateHighlight(map);
        return FALSE;
    }
    CGearMap_UpdateHighlight(map);
    // Focused, A on the Fly button flies as the party's Fly does: the Town Map in its fly mode
    if (map->highlighted && (GCTX_HIDGetPressedKeys() & PAD_BUTTON_A)) {
        request->appId = CGEAR_REQUEST_FLY;
        request->appParam = CGEAR_MAP_FLY_TOWN_MAP;
        return TRUE;
    }
    if (!GFL_HIDGetTouchPressedPoint(&x, &y)) {
        return FALSE;
    }
    dx = (int)x - BUTTON_MIDDLE_X;
    dy = (int)y - BUTTON_MIDDLE_Y;
    if (map->canFly && dx * dx + dy * dy <= BUTTON_RADIUS * BUTTON_RADIUS) {
        GFL_SndSEPlay(map->flyMode ? SEQ_SE_CANCEL1 : SEQ_SE_SELECT1);
        CGearMap_SetFlyMode(map, !map->flyMode);
        CGearMap_UpdateHighlight(map);
        return FALSE;
    }
    if (!map->flyMode) {
        return FALSE;
    }
    place = CGearMap_GetTouchedPlace(map, x, y);
    if (place >= map->places->count) {
        return FALSE;
    }
    request->appId = CGEAR_REQUEST_FLY;
    request->appParam = map->places->places[place].flyZone;
    return TRUE;
}

GameEvent *CGearMap_CreateFlyEvent(GameSystem *gsys, Field *field, u32 zone) {
    PlayerActionPossibilities action;
    HiddenEventArgs args;
    u32 slot;

    CalcPlayerActionPossibilities(field, &action);
    slot = PaperWhite2_FieldMoves_FindFlyUser(gsys, &action);
    if (slot == FIELD_MOVE_NO_USER) {
        return NULL;
    }
    if (zone == CGEAR_MAP_FLY_TOWN_MAP) {
        return PaperWhite2_CGearEvent_CreateWithParam(gsys, field, FIELD_APP_TOWNMAP,
                                                      PAPERWHITE2_TOWNMAP_FLY_PARAM + slot);
    }
    RecordAddOne(GameData_GetRecords(GSYS_GetGameData(gsys)), RECORD_FLIGHTS);
    HiddenEventArgs_Set(&args, slot, HM_EVENT_FLY, zone);
    return CreateHMEvent(HM_EVENT_FLY, &args, &action);
}
