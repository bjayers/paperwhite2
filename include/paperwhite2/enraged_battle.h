#ifndef PAPERWHITE2_ENRAGED_BATTLE_H
#define PAPERWHITE2_ENRAGED_BATTLE_H

#include "types.h"
#include "struct_decls.h"

// Paper White 2: an enraged wild Pokémon's battle (src/paperwhite2/ov167/paperwhite2_enraged_battle.c;
// docs/paperwhite2/encounters.md, "Wanderers: a rare friendly one"). A friendly wanderer upset into attacking starts
// its battle with its stats raised, as a Gen 7 totem Pokémon's aura raises its own: each foe, as it first comes in,
// gets the stages of ENRAGED_STAT_STAGES with the usual stat-rise animation and message. Nothing else of the battle
// changes. ARM9 main's flag (PaperWhite2_Interact_IsEnraged, paperwhite2/interact.h) says it's such a battle

// The stat stages an enraged foe starts with: +1 Attack and +1 Sp. Atk (modest: a totem's aura raises one to five
// stats by one to three)
#define ENRAGED_STAT_STAGES { { BATTLEMON_ATTACK_STAGE, 1 }, { BATTLEMON_SP_ATTACK_STAGE, 1 } }

// The battle's server starts (BtlServerFlow_InitWork): in an enraged battle, adds the event item that raises the foes'
// stats as they come in
void PaperWhite2_EnragedBattle_Start(BtlServerFlow *flow);

#endif // PAPERWHITE2_ENRAGED_BATTLE_H
