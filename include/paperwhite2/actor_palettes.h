#ifndef PAPERWHITE2_ACTOR_PALETTES_H
#define PAPERWHITE2_ACTOR_PALETTES_H

#include "types.h"
#include "field/field_actor.h"
#include "gfl/billboard_actor.h"
#include "gfl/g3d.h"
#include "paperwhite2/wanderers.h"

// Paper White 2: field billboards with a palette of their own, so that each wanderer and the follower shows its own
// palette variation by its PID though its sprite's material is shared by object code
// (src/paperwhite2/ov036/paperwhite2_actor_palettes.c, docs/paperwhite2/design/palette-variation.md). Each owner has
// a slot: a copy of its billboard's material that draws the same texture with its own 16 colours in palette VRAM

// The slots: one a drawn wanderer's actor slot (0 to WANDERER_ACTORS - 1), then the follower's, then one a drawn
// wanderer's flying sprite (ACTOR_PALETTE_FLY plus its actor slot), made with its walking one's so that a switch
// between them as it lands or takes off only shows the other billboard
#define ACTOR_PALETTE_FOLLOWER WANDERER_ACTORS
#define ACTOR_PALETTE_FLY (WANDERER_ACTORS + 1)
#define ACTOR_PALETTES (2 * WANDERER_ACTORS + 1)

// The model table's member with the overworld Pokémon's palettes: each follower code's and walking Pokémon sheet's
// code's battle normal and shiny colours (tools/paperwhite2/overworld_palettes.py,
// docs/paperwhite2/design/follower-palette-remap.md)
#define FOLLOWING_PALETTES_FILE 24

// The individual a slot shows: its sprite's object code, species, PID and whether it is shiny, which takes its code's
// battle shiny palette. Called before its sprite's load is asked for, so that the load keeps the sprite's colours
// (PaperWhite2_ActorPalettes_Capture); objCode 0 for none
void PaperWhite2_ActorPalettes_Set(u32 slot, u16 objCode, u32 species, u32 personality, BOOL shiny);
// Gives the slot's billboard (a handle of the field actors' billboard system) its own palette, made the first time and
// again when the billboard, its material or the individual changes; called every frame its billboard is out. Where the
// sprite's colours weren't kept as it loaded, they're read from its file in the archive, once. Where there's no room (a
// material slot or palette VRAM) or the file has no palette, the billboard keeps its shared material
void PaperWhite2_ActorPalettes_Bind(u32 slot, MMSys *actorSystem, u16 billboard);
// Whether a sprite's object code has its battle group's colours (a follower code, or a walking Pokémon sheet's that
// doesn't opt out), so that a shiny one shows shiny on it
BOOL PaperWhite2_ActorPalettes_HasBattleColors(MMSys *actorSystem, u16 objCode);
// The first and last rows with a pixel drawn of count of a sprite's faces (each a texture of its sheet, by index; one
// with nothing drawn counts as drawn whole), and a face's height, of the sprite of a config (its own, so that it isn't
// read again), read from its sheet's file in the field actors' archive (a few hundred bytes a face) the first time
// and kept for the last ACTOR_SPRITE_FACES_KEPT sprites' faces asked for; FALSE where it isn't a 16-colour texture
// (tops and bottoms then unchanged, or partly written)
BOOL PaperWhite2_ActorSprite_GetFaceRows(MMSys *actorSystem, const FieldActorConfig *config, const u16 *faces,
                                         u32 count, u8 *tops, u8 *bottoms, u32 *height);
// The slot's palette freed, its billboard (if still out) back on its shared material, and the slot emptied
void PaperWhite2_ActorPalettes_Release(u32 slot);
// Every slot of sys freed, as the field's billboards go (FldBillboardActor_Exit), with the palette VRAM still held
void PaperWhite2_ActorPalettes_ReleaseAll(BillboardActorSys *sys);
// A field frame on, called once a frame (PaperWhite2_WanderersUpdate): a copy's palette VRAM, held from its freeing for
// ACTOR_PALETTE_HOLD_FRAMES field frames, is freed. The frames already drawn with it may still be on the screen until
// the next ones' geometry replaces them (the field draws at 30 frames a second, the screen at 60), and another palette
// put there meanwhile (a new NPC's sprite at a zone change) showed on the billboard that went, for a frame
void PaperWhite2_ActorPalettes_Tick(void);
// FldBillboardActor_LoadMaterial's hook, before the sheet is uploaded: keeps the colours of a follower sprite or of a
// sprite a slot waits for
void PaperWhite2_ActorPalettes_Capture(u16 objCode, G3DResource *resource);

#endif // PAPERWHITE2_ACTOR_PALETTES_H
