#ifndef PAPERWHITE2_INTERACT_H
#define PAPERWHITE2_INTERACT_H

#include "types.h"
#include "struct_decls.h"
#include "system/vm.h"

// Paper White 2: the Pokémon interaction menu (docs/paperwhite2/design/pokemon-interaction.md; the script command's
// actions and values in paperwhite2/interact_actions.h). In ARM9 main (paperwhite2_interact_memory.c), so that the
// field's overlays and the bag share them and a battle doesn't clear them: each berry's flavour strengths, the
// species' flavours and the reactions, and the memory of the actors of the area, a mood, marks and the Interact entries
// chosen each, cleared when the area changes (in RAM only: not saved, so a continued save starts afresh too)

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
// A species' liked and disliked flavours, bits of INTERACT_FLAVOR_* (res/paperwhite2/interact/species_flavours.json);
// FALSE, both 0, for a species with no entry
BOOL PaperWhite2_Interact_GetSpeciesFlavours(u32 species, u32 *liked, u32 *disliked);
// The tier (INTERACT_REACTION_*) of a berry for a species, and its score
u32 PaperWhite2_Interact_BerryReaction(u32 species, u32 item, s32 *score);
// A tier's change of mood (res/paperwhite2/interact/interact.json)
s32 PaperWhite2_Interact_TierMood(u32 tier);

// The area's memory: cleared when the player is in another zone than before, at a map change, the field's seamless
// change or a field's load (ZoneChange_OnMapChange, ZoneChange_OnFieldLoad, fieldmap.c); a battle's field reload is
// in the same zone, so it keeps it
void PaperWhite2_Interact_OnZoneChange(u32 zoneId);
// A new meeting with an actor: its memory starts afresh (no marks, no entries chosen) at a mood (a wanderer's ID is
// reused by the next wanderer in its record, paperwhite2/wanderers.h)
void PaperWhite2_Interact_Reset(u32 actorId, s32 mood);
s32 PaperWhite2_Interact_GetMood(u32 actorId);
// Changes the mood within its range and returns it
s32 PaperWhite2_Interact_AddMood(u32 actorId, s32 amount);
u32 PaperWhite2_Interact_GetMarks(u32 actorId);
void PaperWhite2_Interact_SetMarks(u32 actorId, u32 marks);
// Whether the actor's Interact entry of a value (LIST_ADD's, 0 to 15) was chosen, which uses it up unless it repeats
// (MENU_OPEN); the entry marked chosen
BOOL PaperWhite2_Interact_IsEntryUsed(u32 actorId, u32 value);
void PaperWhite2_Interact_UseEntry(u32 actorId, u32 value);
// Whether a zone's actor is marked gone, so that it isn't made again (SpawnAllZoneNPCs)
BOOL PaperWhite2_Interact_IsGone(u32 zoneId, u32 actorId);
// The berry fed last, the berry list's first row next time (0 for none), kept in the save (the Pokédex area's
// lastBerry)
u32 PaperWhite2_Interact_GetLastBerry(GameData *gameData);
void PaperWhite2_Interact_SetLastBerry(GameData *gameData, u32 item);
// Whether the player has seen a species react to a berry it likes or dislikes (the Pokédex area's flavoursLearned),
// which the Pokédex's Likes and Dislikes will show; set by a reaction that isn't neutral (BERRY_REACTION)
BOOL PaperWhite2_Interact_AreFlavoursLearned(GameData *gameData, u32 species);
void PaperWhite2_Interact_LearnFlavours(GameData *gameData, u32 species);

// The catch bonus of the battle a script starts next: a percent of the catch rate (CheckBallCapture), set by the
// script directly or from an actor's mood (interact.json's catch_bonus, which returns the percent, 0 below its first
// step), cleared as every field opens, so it lasts the one battle
void PaperWhite2_Interact_SetCatchBonus(u32 percent);
u32 PaperWhite2_Interact_CatchBonusFromMood(u32 actorId);
// The catch rate (FX32) with the bonus
u32 PaperWhite2_Interact_ApplyCatchBonus(u32 rate);
// Whether the foe of the battle the field starts next is enraged: a friendly wanderer upset into attacking
// (paperwhite2/wanderers.h), whose stats rise as it comes in (paperwhite2/enraged_battle.h). Set as its battle starts,
// cleared as every field opens, as the catch bonus is
void PaperWhite2_Interact_SetEnraged(BOOL enraged);
BOOL PaperWhite2_Interact_IsEnraged(void);
// As every field opens (ZoneChange_OnFieldLoad): the bonus and the rage cleared, and the memory kept unless the zone
// differs
void PaperWhite2_Interact_OnFieldLoad(u32 zoneId);

// The script command, Interact action, arg1, arg2, result (src/paperwhite2/ov012/paperwhite2_interact_commands.c)
BOOL Scrcmd_PaperWhite2_Interact(VM *vm, FieldScriptEnv *env);
// As the field unloads (FieldRoutine_MapUnload; overlay 12 is loaded with the field): an open menu is freed with the
// field it was made on, and the next MENU_CHOOSE or MENU_SHOW opens it again on the new field
void PaperWhite2_Interact_OnFieldUnload(void);

#endif // PAPERWHITE2_INTERACT_H
