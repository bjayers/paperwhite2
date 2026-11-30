#ifndef PAPERWHITE2_ENCOUNTER_CHAIN_H
#define PAPERWHITE2_ENCOUNTER_CHAIN_H

#include "types.h"
#include "struct_decls.h"

// Paper White 2: encounter chains (src/paperwhite2/main/paperwhite2_encounter_chain.c, docs/paperwhite2/plugins.md,
// Encounter chains). A chain is consecutive wild battles with one species (its forms and sexes alike), each ended by
// catching or knocking it out. A step's encounter (grass, surf, fishing, rustling spots, dark grass, the hack's
// triples) and a wanderer's count; trainers, roamers, N's Pokémon, scripted wild battles and the Entralink run's
// neither count nor break it. A won or caught battle of the chain's species adds one, one of another species starts
// a new chain at one, and running, the foe fleeing or a loss end it. It lives in RAM only, so a reset ends it.
// It never makes the species more likely to appear: it only changes how the chain's species is made, with the chain
// as it stands when the Pokémon is made

// The setup flag of a battle that counts, set where the field makes a step's or a wanderer's battle
// (FieldEncount_SetupNormal with an encounter type); the battle code doesn't read it
#define ENCOUNTER_CHAIN_BTL_SETUP_FLAG (1 << 22)

// The most the count shows and keeps
#define ENCOUNTER_CHAIN_MAX 999
// One extra shiny PID roll for this many links, up to ENCOUNTER_CHAIN_SHINY_CAP links (10 rolls)
#define ENCOUNTER_CHAIN_SHINY_LINKS 4
#define ENCOUNTER_CHAIN_SHINY_CAP 40
// Each IV is the best of one roll, and one more for this many links, up to ENCOUNTER_CHAIN_IV_CAP links (4 rolls)
#define ENCOUNTER_CHAIN_IV_LINKS 10
#define ENCOUNTER_CHAIN_IV_CAP 30
// The hidden ability's chance grows by this many tenths of a percent a link, up to ENCOUNTER_CHAIN_HIDDEN_CAP links
// (+20 percentage points)
#define ENCOUNTER_CHAIN_HIDDEN_TENTHS 5
#define ENCOUNTER_CHAIN_HIDDEN_CAP 40

// The chain's species (0 with no chain) and its count (0 with no chain)
u32 PaperWhite2_EncounterChain_GetSpecies(void);
u32 PaperWhite2_EncounterChain_GetCount(void);
// Sets the chain, for the debug menu; a count of 0 ends it
void PaperWhite2_EncounterChain_Set(u32 species, u32 count);

// The bonuses for a Pokémon of species made now, 0 (or 1 IV roll) when it isn't the chain's: the extra shiny PID
// rolls, on top of the Shiny Charm's and the Pass Power's; the rolls each IV takes the best of; and the tenths of a
// percent added to the hidden ability's chance, for any species (the caller checks that it has one)
u32 PaperWhite2_EncounterChain_GetShinyRolls(u32 species);
u32 PaperWhite2_EncounterChain_GetIVRolls(u32 species);
u32 PaperWhite2_EncounterChain_GetHiddenBonus(u32 species);

// Rerolls each IV of a Pokémon just made with random IVs, keeping the best of the chain's rolls; the caller
// recalculates its stats (FieldEncount_CreateWildPkm)
void PaperWhite2_EncounterChain_RollIVs(PartyPkm *pkm, u32 species);

// After a field battle (EventBattleCall_SyncGameDataOnReturn): counts, starts or ends the chain by a counting wild
// battle's result and wild Pokémon, which the battle copies back into the setup
void PaperWhite2_EncounterChain_OnBattleEnd(BtlSetup *setup);

#endif // PAPERWHITE2_ENCOUNTER_CHAIN_H
