#ifndef PAPERWHITE2_FOLLOWING_FIELD_H
#define PAPERWHITE2_FOLLOWING_FIELD_H

#include "types.h"
#include "field/field_actor.h"
#include "paperwhite2/following.h"
#include "struct_decls.h"

// Paper White 2: the Following Pokémon's follower in the field: the party member that follows, its actor, which walks
// the player's trail, the C-Gear's follower button to switch it, and the hooks in the field's routines that run it
// (src/paperwhite2/ov036/paperwhite2_following_field.c), ported from Pokeweb's field.c
// (docs/paperwhite2/following-pokemon.md)

// The Following Pokémon are on in this ROM. The original's native.bin switched them for the whole ROM; the save's
// Followers Off choice (Config's followersOff) still turns them off
#define FOLLOWING_ENABLED 1

// The bits of a FieldActor's flags that the follower's code sets and tests, which the decomp doesn't name: the actor is
// in use, it isn't drawn, its animation is paused, it keeps its zone, and no actor or query sees it
#define FOLLOWING_ACTOR_FLAG_USE 0x1
#define FOLLOWING_ACTOR_FLAG_HIDDEN 0x4
#define FOLLOWING_ACTOR_FLAG_PAUSE_ANIMATION 0x10
#define FOLLOWING_ACTOR_FLAG_KEEP_ZONE 0x20
#define FOLLOWING_ACTOR_FLAG_NOT_BLOCKING (0x80 | 0x100 | 0x8000)
#define FOLLOWING_ACTOR_FLAG_NOT_QUERIED (0x200 | 0x400)

// The bits of its movement flags: its movement is disabled (DisableActorMovement), a new actor's terrain and height
// are still to be read (which keep FldAct_CanRunMoveProc from running its move), its shadow is up
// (RailActor_EnsureShadow sets it), its shadow is hidden (ACTOR_MOVEMENT_FLAG_HIDE_SHADOW), it is in shallow water
// (FldAct_SetSplashed), its map attribute effects are off (FldAct_SetMoveBitAttrEffectOff) and its landing dust is off
// (FldAct_SetLandingDustDisabled). Pokeweb's names for the last two were "not saved" and "no effect"
#define FOLLOWING_ACTOR_MOVEMENT_DISABLED 0x8
#define FOLLOWING_ACTOR_MOVEMENT_UNREAD (0x800 | 0x1000)
#define FOLLOWING_ACTOR_MOVEMENT_SHADOW_SET 0x4000
#define FOLLOWING_ACTOR_MOVEMENT_SHADOW_HIDDEN ACTOR_MOVEMENT_FLAG_HIDE_SHADOW
#define FOLLOWING_ACTOR_MOVEMENT_SPLASHED 0x40000
#define FOLLOWING_ACTOR_MOVEMENT_ATTR_EFFECT_OFF 0x100000
#define FOLLOWING_ACTOR_MOVEMENT_LANDING_DUST_OFF 0x200000

// The hooks, in fieldmap.c and field_player.c
// The follower's frame, in FieldRoutine_Run around the actors' update: creates, moves and recalls it
// (field-actor-update)
void PaperWhite2_FollowingUpdate(MMSys *system);
// Binds the follower's sprite while the map is spawned, before the entrance fade shows it (field-follower-matcache)
void PaperWhite2_FollowingPreloadFollower(Field *field, MMSys *system);
// Frees the follower before the field's actors, at FieldRoutine_MapUnload's start (field-unload)
void PaperWhite2_FollowingUnload(GameSystem *gsys, Field *field);
// The follower's VRAM uploads, in the field's VBlank task (FldActSys_AsyncMatLoadTCBFunc) with the actors' sheets
void PaperWhite2_FollowingVBlank(void);
// FieldRenderPhase2_Fieldmap's draws of the actors, the wild effects (the grass) and the effects (the shadows)
// (field-actor-billboard-draw, field-terrain-billboard-draw, field-billboard-draw)
void PaperWhite2_FollowingDraw(BillboardActorSys *system, G3DCamera *camera, G3DLight *lights);
void PaperWhite2_FollowingTerrainDraw(BillboardActorSys *system, G3DCamera *camera, G3DLight *lights);
void PaperWhite2_FollowingEffectsDraw(BillboardActorSys *system, G3DCamera *camera, G3DLight *lights);
// In fieldmap_event.c, after the field's own event checks on a grid and on rails, given the event they found: the
// scene notes a menu that the grid's checks opened, and with no event, A in front of the follower talks to it, which on
// a grid counts as a script called (follower-grid-event, follower-rail-event)
GameEvent *PaperWhite2_FollowingGridEvent(GameSystem *gsys, Field *field, GameEvent *event, BOOL *scriptCalled,
                                          BOOL menuOpened);
GameEvent *PaperWhite2_FollowingRailEvent(GameSystem *gsys, Field *field, GameEvent *event);
// The follower sprite's object code of a Pokémon by its species, form, gender (GENDER_*, or 2 for unknown) and
// shininess, the best match of the registry's rows; 0 where the species has none or the registry can't be read. For the
// wanderers (paperwhite2_wanderers.c)
u16 PaperWhite2_FollowingCodeFor(MMSys *system, u16 species, u8 form, u8 gender, u8 shiny);

// FldeffShadow_Draw's oval: for the follower's actor, moves pos and gives the oval's scale by the shadow variant
// (FollowingRender_PlaceOval) and returns TRUE; FALSE, with nothing changed, for any other actor
BOOL PaperWhite2_FollowingPlaceShadow(FieldActor *actor, VecFx32 *pos, s16 *scale);

// Whether the follower's tile is in the shade, for its light
BOOL FollowingField_IsShaded(void);
// Whether this frame is the first that draws the follower's body, which the effects wait out
BOOL FollowingField_IsFirstBody(void);
// The Pokémon chosen to follow the player and its actor, NULL while it has none: FALSE with none chosen (the debug
// menu's Follower entries)
BOOL PaperWhite2_FollowingGetSelection(FollowingPokemon *pokemon, FieldActor **actor);
// The species of the Pokémon that follows the player, or 0 with none (the debug menu's Info)
u16 PaperWhite2_FollowingGetSpecies(void);
// Switches the follower to the next party member that can follow, as R did before L and R changed the C-Gear's pages
// (the C-Gear Home's follower button until 2026-12-07, which opens the Xtransceiver since; no caller now): taken by the
// follower's next update where a switch can happen, else dropped
void PaperWhite2_FollowingRequestCycle(void);
// Switches the follower to the party's new lead, with the recall and the send-out, after the C-Gear's Party page
// moved another Pokémon into the first place (its drag and SWITCH): taken as PaperWhite2_FollowingRequestCycle's
// switch is, under the C-Gear's X focus too; nothing when the follower stays the same (a pick of FOLLOW's).
// During a switch's recall and send-out it is remembered, and any number of changes is one switch at its end
// (2026-12-07)
void PaperWhite2_FollowingRequestLead(void);
// The C-Gear's Party page's button for a party member (2026-12-07): RECALL on the follower (following on), FOLLOW on
// every other one that can follow (not an Egg, not fainted), none on the rest
#define FOLLOWING_PARTY_BUTTON_NONE 0
#define FOLLOWING_PARTY_BUTTON_RECALL 1
#define FOLLOWING_PARTY_BUTTON_FOLLOW 2
u32 PaperWhite2_FollowingGetPartyButton(GameData *gameData, u32 slot);
// FOLLOW: the party member follows, with the recall and the send-out as a switch to a new lead (under the C-Gear's X
// focus too), and stays the follower through changes of the lead, as the follower button's pick did, while it is in
// the party and can follow; on the lead, the lead follows. With following off it turns following on, as SELECT does,
// with this one; under the focus it comes out once the focus ends
void PaperWhite2_FollowingRequestFollow(GameData *gameData, u32 slot);
// RECALL: following turned off, as SELECT does (under the C-Gear's X focus too)
void PaperWhite2_FollowingRequestRecall(void);
// The tile under the follower, as its terrain update last read it on a grid map, or TILE_TYPE_NONE with none out or
// on rails (the conditions' follower terrain)
u32 PaperWhite2_FollowingGetTile(void);

#endif // PAPERWHITE2_FOLLOWING_FIELD_H
