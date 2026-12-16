#ifndef PAPERWHITE2_INTERACT_H
#define PAPERWHITE2_INTERACT_H

#include "types.h"
#include "struct_decls.h"
#include "system/vm.h"

// Paper White 2: the Pokémon interaction menu (docs/paperwhite2/design/pokemon-interaction.md; the script command's
// actions and values in paperwhite2/interact_actions.h). In ARM9 main (paperwhite2_interact_memory.c), so that the
// field's overlays and the bag share them and a battle doesn't clear them: each berry's flavour strengths, the
// species' flavours and the reactions, and the memory of the actors of the area, a mood and marks each, cleared when
// the area changes

// The flavours, in the berry charts' order, and their bits in the species' flavours
enum {
    INTERACT_FLAVOR_SPICY,
    INTERACT_FLAVOR_DRY,
    INTERACT_FLAVOR_SWEET,
    INTERACT_FLAVOR_BITTER,
    INTERACT_FLAVOR_SOUR,
    INTERACT_FLAVOR_COUNT,
};

// A berry's five strengths (res/paperwhite2/berry_flavours.json), or NULL for an item that isn't a berry
const u8 *PaperWhite2_Berry_GetStrengths(u32 item);
// The tier (INTERACT_REACTION_*) of a berry for a species, and its score
u32 PaperWhite2_Interact_BerryReaction(u32 species, u32 item, s32 *score);
// A tier's change of mood (res/paperwhite2/interact/interact.json)
s32 PaperWhite2_Interact_TierMood(u32 tier);

// The area's memory: cleared when the player is in another zone than before, at a map change, the field's seamless
// change or a field's load (ZoneChange_OnMapChange, ZoneChange_OnFieldLoad, fieldmap.c); a battle's field reload is
// in the same zone, so it keeps it
void PaperWhite2_Interact_OnZoneChange(u32 zoneId);
s32 PaperWhite2_Interact_GetMood(u32 actorId);
// Changes the mood within its range and returns it
s32 PaperWhite2_Interact_AddMood(u32 actorId, s32 amount);
u32 PaperWhite2_Interact_GetMarks(u32 actorId);
void PaperWhite2_Interact_SetMarks(u32 actorId, u32 marks);
// Whether a zone's actor is marked gone, so that it isn't made again (SpawnAllZoneNPCs)
BOOL PaperWhite2_Interact_IsGone(u32 zoneId, u32 actorId);
// The berry fed last, the berry list's first row next time (0 for none)
u32 PaperWhite2_Interact_GetLastBerry(void);
void PaperWhite2_Interact_SetLastBerry(u32 item);

// The script command, Interact action, arg1, arg2, result (src/paperwhite2/ov012/paperwhite2_interact_commands.c)
BOOL Scrcmd_PaperWhite2_Interact(VM *vm, FieldScriptEnv *env);

#endif // PAPERWHITE2_INTERACT_H
