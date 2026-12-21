#include "types.h"
#include "field/enc_pokeset.h"
#include "gfl/arc.h"
#include "paperwhite2/habitat_dex.h"
#include "save/pokedex_savedata.h"

// Paper White 2: how much of each kind of habitat of a Habitat List area the player has seen or caught, from the
// Habitat Dex's lists (paperwhite2/habitat_dex.h), which hold every Pokémon of the area. The Habitat List's own files
// hold 30 Pokémon an area, and 31 areas have more (Pinwheel Forest 78), so counting them stamped an area, or let its
// script's check pass, with most of its Pokémon not yet found. In main for the Pokédex (overlay 302, the stamps and
// the area list's marks) and the field's script command (overlay 36, the NPCs that reward a full list)

// The entries read at once
#define CHUNK_ENTRIES 8

// Each encounter type's kind of habitat, as encounters.py's HABITAT_KINDS: walking, dark grass and shaking grass are
// land, surfing and rippling water water, fishing and rippling fishing spots fishing
static const u8 sTypeKinds[ENCTYPE_MAX] = {
    HABITAT_DEX_KIND_LAND,  HABITAT_DEX_KIND_LAND,    HABITAT_DEX_KIND_LAND,    HABITAT_DEX_KIND_WATER,
    HABITAT_DEX_KIND_WATER, HABITAT_DEX_KIND_FISHING, HABITAT_DEX_KIND_FISHING,
};

BOOL PaperWhite2_HabitatDex_GetStates(ArcTool *arc, u32 file, PokeDexSave *pokedex, u32 *states) {
    HabitatDexHeader header;
    u32 range[2];
    u32 offset;
    u32 i;
    HabitatDexEntry entries[CHUNK_ENTRIES];

    if (GFL_ArcToolGetDataMax(arc) <= HABITAT_DEX_MEMBER) {
        return FALSE;
    }
    GFL_ArcToolReadRange(arc, HABITAT_DEX_MEMBER, 0, sizeof(HabitatDexHeader), &header);
    if (header.magic != HABITAT_DEX_MAGIC || header.version != HABITAT_DEX_VERSION || file >= header.count) {
        return FALSE;
    }
    // The area's offset and the next one's, which ends it
    GFL_ArcToolReadRange(arc, HABITAT_DEX_MEMBER, sizeof(HabitatDexHeader) + file * sizeof(u32), sizeof(range), range);
    for (i = 0; i < HABITAT_DEX_KIND_COUNT; i++) {
        states[i] = HABITAT_DEX_STATE_CAUGHT;
    }
    for (offset = range[0]; offset < range[1]; offset += sizeof(entries)) {
        u32 count = (range[1] - offset) / sizeof(HabitatDexEntry);

        if (count > CHUNK_ENTRIES) {
            count = CHUNK_ENTRIES;
        }
        GFL_ArcToolReadRange(arc, HABITAT_DEX_MEMBER, offset, count * sizeof(HabitatDexEntry), entries);
        for (i = 0; i < count; i++) {
            const HabitatDexEntry *entry = &entries[i];
            u32 *state;

            // An entry with no season isn't in the area, as the Habitat List leaves it out
            if (entry->method >= ENCTYPE_MAX || entry->seasons == 0) {
                continue;
            }
            state = &states[sTypeKinds[entry->method]];
            if (*state == HABITAT_DEX_STATE_CAUGHT && !PokeDex_IsCaught(pokedex, entry->species)) {
                *state = HABITAT_DEX_STATE_SEEN;
            }
            if (*state == HABITAT_DEX_STATE_SEEN && !PokeDex_IsSeen(pokedex, entry->species)) {
                *state = HABITAT_DEX_STATE_UNSEEN;
            }
        }
    }
    return TRUE;
}
