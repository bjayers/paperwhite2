#include "types.h"
#include "battle/btl_result.h"
#include "battle/btl_setup.h"
#include "constants/pokemon.h"
#include "gfl/random.h"
#include "paperwhite2/encounter_chain.h"
#include "pml/poke_party.h"

// Paper White 2: encounter chains (paperwhite2/encounter_chain.h), in main so that the field's encounters (overlay 36),
// the battle's end (overlay 12), the hidden ability's roll (main), the DexNav (overlay 303) and the debug menu all
// reach the one chain. Four bytes of BSS, kept in RAM only

// The highest IV
#define IV_MAX 31

typedef struct {
    u16 species;
    u16 count;
} EncounterChain;

static EncounterChain sChain;

u32 PaperWhite2_EncounterChain_GetSpecies(void) {
    return sChain.species;
}

u32 PaperWhite2_EncounterChain_GetCount(void) {
    return sChain.count;
}

void PaperWhite2_EncounterChain_Set(u32 species, u32 count) {
    if (count > ENCOUNTER_CHAIN_MAX) {
        count = ENCOUNTER_CHAIN_MAX;
    }
    sChain.species = count != 0 ? species : 0;
    sChain.count = count;
}

// The chain's links for species, up to cap, or 0 when species isn't the chain's
static u32 EncounterChain_GetLinks(u32 species, u32 cap) {
    if (sChain.count == 0 || species != sChain.species) {
        return 0;
    }
    return sChain.count < cap ? sChain.count : cap;
}

u32 PaperWhite2_EncounterChain_GetShinyRolls(u32 species) {
    return EncounterChain_GetLinks(species, ENCOUNTER_CHAIN_SHINY_CAP) / ENCOUNTER_CHAIN_SHINY_LINKS;
}

u32 PaperWhite2_EncounterChain_GetIVRolls(u32 species) {
    return 1 + EncounterChain_GetLinks(species, ENCOUNTER_CHAIN_IV_CAP) / ENCOUNTER_CHAIN_IV_LINKS;
}

u32 PaperWhite2_EncounterChain_GetHiddenBonus(u32 species) {
    return EncounterChain_GetLinks(species, ENCOUNTER_CHAIN_HIDDEN_CAP) * ENCOUNTER_CHAIN_HIDDEN_TENTHS;
}

void PaperWhite2_EncounterChain_RollIVs(PartyPkm *pkm, u32 species) {
    u32 rolls = PaperWhite2_EncounterChain_GetIVRolls(species);
    u32 param;
    u32 best;
    u32 roll;
    u32 i;

    if (rolls <= 1) {
        return;
    }
    for (param = PKM_PARAM_IV_HP; param <= PKM_PARAM_IV_SP_DEFENSE; param++) {
        best = PokeParty_GetParam(pkm, param, NULL);
        for (i = 1; i < rolls; i++) {
            roll = GFL_RandomLC(IV_MAX + 1);
            if (roll > best) {
                best = roll;
            }
        }
        PokeParty_SetParam(pkm, param, best);
    }
}

void PaperWhite2_EncounterChain_OnBattleEnd(BtlSetup *setup) {
    PokeParty *party;
    u32 species;
    int count;
    int i;

    if (setup->battleType != 0 || !BtlSetup_CheckFlag(setup, ENCOUNTER_CHAIN_BTL_SETUP_FLAG)) {
        return;
    }
    // Running, the foe fleeing and a loss end it
    if (setup->result != BTL_RESULT_VICTORY && setup->result != BTL_RESULT_CAPTURE) {
        PaperWhite2_EncounterChain_Set(0, 0);
        return;
    }
    // Won or caught: every wild Pokémon was knocked out or caught. A double or triple battle is a link only when all
    // of them are one species, which starts a new chain if it isn't the chain's; one of two species ends the chain
    party = BtlSetup_GetParty(setup, 1);
    count = PokeParty_GetPkmCount(party);
    species = PokeParty_GetParam(PokeParty_GetPkm(party, 0), PKM_PARAM_SPECIES, NULL);
    for (i = 1; i < count; i++) {
        if (PokeParty_GetParam(PokeParty_GetPkm(party, i), PKM_PARAM_SPECIES, NULL) != species) {
            PaperWhite2_EncounterChain_Set(0, 0);
            return;
        }
    }
    PaperWhite2_EncounterChain_Set(species, species == sChain.species ? sChain.count + 1 : 1);
}
