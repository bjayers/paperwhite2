#ifndef PAPERWHITE2_JOIN_H
#define PAPERWHITE2_JOIN_H

#include "types.h"
#include "struct_decls.h"

// Paper White 2: a Pokémon that joins the player from the field (the interaction menu's joining, global 10858, and a
// met wanderer's, global 10257) joins as a caught one does: the field fades out and the return of the Entree Forest's
// capture (overlay 330's event_pdc_return.c) registers it as caught in the Pokédex, shows the Pokédex's entry page for
// a species caught the first time (the cry alone otherwise), asks for a nickname and puts it in the party, or in a box
// with the box's message where the party is full. src/paperwhite2/ov012/paperwhite2_join.c; the script's side is the
// interaction command's JOIN (paperwhite2/interact_actions.h)

// The work that the Pokémon is made from, the gift routine's (global 10256): species, level, ball (an item; 0 a Poké
// Ball), form, shininess (PML_GenPID's PID_RARE_*: 0 never, 1 always, 2 by chance), held item, ability (0 the first, 1
// the second, 2 either at random, 3 the hidden one) and gender (0 male, 1 female, 2 by the species' ratio)
#define JOIN_WORK_SPECIES 0x8010
#define JOIN_WORK_LEVEL 0x8011
#define JOIN_WORK_BALL 0x8013
#define JOIN_WORK_FORM 0x8014
#define JOIN_WORK_SHINY 0x8015
#define JOIN_WORK_ITEM 0x8016
#define JOIN_WORK_ABILITY 0x8017
#define JOIN_WORK_GENDER 0x8018

// Where the Pokémon went (or would go)
enum {
    JOIN_NONE,
    JOIN_PARTY,
    JOIN_BOX,
};

// Where a Pokémon joining now goes: JOIN_NONE where the party and the boxes are full
u32 PaperWhite2_Join_Where(GameData *gameData);
// The Pokémon of the work joins: with personality pid where fixedPid (a wanderer's own, so that its shininess, its
// shiny variant and its palette variation are the ones seen), or a new one as a wild Pokémon's is rolled (shiny by
// chance with the Shiny Charm's and the Pass Power's rolls, and the debug menu's Always shiny). The script waits for it
// (the event is called); where it goes, JOIN_NONE (and nothing called) where there's no room
u32 PaperWhite2_Join_Start(FieldScriptEnv *env, BOOL fixedPid, u32 pid);

#endif // PAPERWHITE2_JOIN_H
