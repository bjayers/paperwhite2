#include "types.h"
#include "constants/arc.h"
#include "constants/text_banks.h"
#include "field/zone.h"
#include "gfl/msg.h"
#include "gfl/random.h"
#include "gfl/str.h"
#include "paperwhite2/gate_hints.h"
#include "paperwhite2/roamers.h"
#include "system/wordset.h"

// Paper White 2: the gates' electronic boards' hints at the roaming legendaries, in overlay 104 with the boards. See
// include/paperwhite2/gate_hints.h and docs/paperwhite2/design/roaming-legendaries.md, section 12

// A roamer's weight by its route's links from the gate: on the gate's own route 8, then halved each link, at least 1
#define HINT_WEIGHT_NEAREST 3

static const RoamerHints sRoamerHints[ROAMERS_COUNT] = ROAMERS_HINTS;

static u32 GateHints_GetWeight(u32 distance);

u32 PaperWhite2_GateHints_Pick(GameData *gameData, u32 gateZone, const u32 *nearZones, u32 count) {
    RoamersSave *save = Roamers_GetSave(gameData);
    u8 distances[ROAMERS_ROUTE_COUNT];
    u32 weights[ROAMERS_COUNT];
    u32 gateRoutes = 0;
    u32 total = 0;
    u32 route;
    u32 pick;
    u32 i;

    if (GFL_RandomLCAlt(100) >= ROAMERS_HINT_CHANCE) {
        return GATE_HINT_NONE;
    }
    // The gate's routes: its parent zone's (most gates are their route's), and those of its board's weather zones
    route = Roamers_GetRoute(GetZoneParentZone(gateZone));
    if (route != ROAMERS_NONE) {
        gateRoutes |= 1 << route;
    }
    for (i = 0; i < count; i++) {
        route = Roamers_GetRoute(nearZones[i]);
        if (route != ROAMERS_NONE) {
            gateRoutes |= 1 << route;
        }
    }
    Roamers_GetDistances(gateRoutes, distances);
    for (i = 0; i < ROAMERS_COUNT; i++) {
        const Roamer *roamer = &save->roamers[i];

        weights[i] = 0;
        if (roamer->state != ROAMER_STATE_ROAMING || roamer->zone == ROAMERS_ZONE_NONE || sRoamerHints[i].count == 0) {
            continue;
        }
        route = Roamers_GetRoute(roamer->zone);
        // A gate with no route near it (the Skyarrow Bridge's) reaches none, so weighs every roamer the same
        weights[i] = GateHints_GetWeight(route == ROAMERS_NONE ? ROAMERS_NONE : distances[route]);
        total += weights[i];
    }
    if (total == 0) {
        return GATE_HINT_NONE;
    }
    pick = GFL_RandomLCAlt(total);
    for (i = 0; i < ROAMERS_COUNT; i++) {
        if (pick < weights[i]) {
            return GATE_HINT(i, GFL_RandomLCAlt(sRoamerHints[i].count));
        }
        pick -= weights[i];
    }
    return GATE_HINT_NONE;
}

// 8 on the gate's own route, 4 a link away, 2 two links away, else 1 (also for a route not reached)
static u32 GateHints_GetWeight(u32 distance) {
    if (distance > HINT_WEIGHT_NEAREST) {
        return 1;
    }
    return 1 << (HINT_WEIGHT_NEAREST - distance);
}

u32 PaperWhite2_GateHints_Format(GameData *gameData, u32 code, WordSet *wordSet, u16 heapId) {
    u32 slot = GATE_HINT_SLOT(code);
    u32 hint = GATE_HINT_INDEX(code);
    const Roamer *roamer;
    MsgData *placeNames;
    StrBuf *routeName;

    if (code == GATE_HINT_UNCHOSEN || code == GATE_HINT_NONE || slot >= ROAMERS_COUNT ||
        hint >= sRoamerHints[slot].count) {
        return GATE_HINT_NONE;
    }
    roamer = &Roamers_GetSave(gameData)->roamers[slot];
    if (roamer->state != ROAMER_STATE_ROAMING || roamer->zone == ROAMERS_ZONE_NONE) {
        return GATE_HINT_NONE;
    }
    placeNames = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_PLACE_NAMES, heapId);
    routeName = GFL_MsgDataLoadStrbufNew(placeNames, ZoneData_GetPlaceNameID(roamer->zone));
    GFL_WordSetSetStrbuf(wordSet, 0, routeName, 0, 1, 0);
    GFL_StrBufFree(routeName);
    GFL_MsgDataFree(placeNames);
    return sRoamerHints[slot].first + hint;
}
