#ifndef POKEBW2_PAPERWHITE2_GATE_HINTS_H
#define POKEBW2_PAPERWHITE2_GATE_HINTS_H

#include "types.h"
#include "struct_decls.h"

// Paper White 2: the gates' electronic boards' hints at the roaming legendaries (docs/paperwhite2/design/
// roaming-legendaries.md, section 12). When the player enters a gate, its board (src/ov104/field_gimmick_gate.c) may
// show, among its news, one hint at a roamer that is roaming: one of the "hints" of res/paperwhite2/roamers/
// roamers.json (the text bank TEXT_BANK_ROAMER_HINTS), with its route's name for {route}. The roamer is picked at
// random, those nearer the gate more likely. The code is in overlay 104, the gates' (src/paperwhite2/ov104/
// paperwhite2_gate_hints.c), and reads the roamers' save and route graph of overlay 12

// A roamer's hints in TEXT_BANK_ROAMER_HINTS (ROAMERS_HINTS, from roamers.json): its first message and how many
typedef struct {
    u8 first;
    u8 count;
} RoamerHints;

// The gate's choice, kept in its save (GimmickGateSave) so that the board says the same while the player stays in
// the gate: none chosen yet (the gate was just entered), none (no hint this time), else a roamer and its hint
#define GATE_HINT_UNCHOSEN 0
#define GATE_HINT_NONE 0xffff
#define GATE_HINT(slot, hint) ((((slot) + 1) << 8) | (hint))
#define GATE_HINT_SLOT(code) (((code) >> 8) - 1)
#define GATE_HINT_INDEX(code) ((code) & 0xff)

// Picks the hint of a gate whose zone is gateZone, near the zones of nearZones (its board's weather zones, ZONE_MAX
// for none): at ROAMERS_HINT_CHANCE percent, a roaming roamer with hints, weighted by its route's links from the
// gate's routes (its parent zone's and those of nearZones), and one of its hints; else GATE_HINT_NONE
u32 PaperWhite2_GateHints_Pick(GameData *gameData, u32 gateZone, const u32 *nearZones, u32 count);
// The message of TEXT_BANK_ROAMER_HINTS of a hint, with its roamer's route's name set as wordSet's word 0, or
// GATE_HINT_NONE when the roamer isn't roaming any more
u32 PaperWhite2_GateHints_Format(GameData *gameData, u32 code, WordSet *wordSet, u16 heapId);

#endif // POKEBW2_PAPERWHITE2_GATE_HINTS_H
