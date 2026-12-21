#ifndef PAPERWHITE2_WANDERERS_H
#define PAPERWHITE2_WANDERERS_H

#include "types.h"
#include "field/enc_pokeset.h"
#include "struct_decls.h"

// Paper White 2: the wanderers, wild Pokémon seen in tall and dark grass
// (src/paperwhite2/ov036/paperwhite2_wanderers.c, docs/paperwhite2/plugins.md, Wanderers;
// docs/paperwhite2/encounters.md, "Wanderers: kept, and the route's population"). A zone's population is placed over
// the area round the player, sparse, as data that outlives the field (ARM9 main's store,
// src/paperwhite2/main/paperwhite2_wanderer_store.c): menus, battles and the Bag keep them. Only those near the screen
// are drawn, as the ambients are, without an actor. Touching one starts a single battle with it

// The most on one screen at once: a spawn keeps to fewer within a screen's tiles round it, and no more are drawn near the
// screen while this many are
#define WANDERERS_MAX 3
// The most drawn at once (each with its own palette, paperwhite2/actor_palettes.h)
#define WANDERER_ACTORS 5
// The most kept in a zone, drawn or not
#define WANDERER_POPULATION 16

// None, for a wanderer's actor slot or the store's battle
#define WANDERER_NONE (-1)

// A wanderer, kept in main from its spawn to its going: its Pokémon, where it is and what it does, and, while it's
// drawn, its billboard and effects (forgotten when the field goes, made again when it comes back)
typedef struct {
    WildPkmParam param;
    // The material's flags and the billboard's index, as FldBillboardActor_AddActorPosOrReserve gives them
    u16 billboard[2];
    u16 objCode;
    // Its state's frames left, and its time out
    u16 timer;
    u16 life;
    s16 x;
    s16 z;
    // The tile it walks to, while it walks
    s16 toX;
    s16 toZ;
    // Its tile's ground and the one it walks to
    fx32 y;
    fx32 toY;
    u8 state;
    // Its actor slot while it's drawn (its palette and sparkle), or WANDERER_NONE; and whether its sprite is loading
    s8 actor;
    u8 loading;
    u8 facing;
    u8 encType;
    u8 shiny;
    u8 byDirection;
    // How it wanders (ENCOUNTERS_WANDERS_*), whether it floats over its grass, and whether it walks fast now (an
    // aggressive one going for the player)
    u8 wanders;
    u8 noGrass;
    u8 fast;
    // Whether it appears and goes in a puff of dust (its tile has no grass), whether it stands sunk into deep sand, its
    // model's footprint type, and whether its billboard is hidden now
    u8 puff;
    u8 sunk;
    u8 footprint;
    u8 hidden;
    // The animation it was last given
    u16 anim;
    // The grass it stands in, as an actor does (FLDEFF_GRASS); its sparkle's frames left, and the frames to its next
    FieldEffectTask *grass;
    u16 sparkleTimer;
    u16 sparkleNext;
    // Frames left of its sprite's load, and of its keeping away from the player after the player ran from its battle
    u16 loadTimer;
    u16 calm;
} Wanderer;

// The zone's wanderers, in main so that they outlive the field's overlay (a battle unloads it): whether there is a
// population and of which zone, and the one whose battle is on, until the field is back
typedef struct {
    u16 zone;
    u8 valid;
    s8 battle;
    Wanderer list[WANDERER_POPULATION];
} WandererStore;

WandererStore *PaperWhite2_WandererStore(void);

// The field made or gone: the wanderers' billboards and effects went with the old one, so they're forgotten (a step
// ended where it was going, a rise done, a sink gone) and made again for those near the screen. The population stays
void PaperWhite2_WanderersReset(void);
// The wanderers placed, spawned, moved, shown and drawn, which the field's update calls every frame, after the
// ambients'
void PaperWhite2_WanderersUpdate(Field *field);
// Whether an actor's step onto a tile is blocked by a wanderer there (or on its way there): blocked as the other
// checks found it, or TRUE (only a drawn one blocks). The player's step onto one touches it
BOOL PaperWhite2_WanderersCheckGridCollision(const FieldActor *actor, s16 x, s16 z, BOOL blocked);
// The touch's event, once one is waiting and the player is free, where the grid's checks found no event
GameEvent *PaperWhite2_WanderersGridEvent(GameSystem *gsys, Field *field, GameEvent *event);
// Whether a drawn wanderer draws, or waits for, an object code's sprite (which an actor's going doesn't unload then)
BOOL PaperWhite2_WanderersUseObjCode(u16 objCode);

// A drawn wanderer for the debug menu's readout: FALSE past the last
typedef struct {
    u16 species;
    u8 level;
    u8 shiny;
    u8 state;
    u8 pad;
    s16 x;
    s16 z;
} WandererInfo;

// The wanderer's states, as WandererInfo gives them (WANDERER_LOADING: its sprite is loading)
enum {
    WANDERER_FREE,
    WANDERER_LOADING,
    WANDERER_RISING,
    WANDERER_IDLE,
    WANDERER_WALKING,
    WANDERER_SINKING,
    WANDERER_TOUCHED,
};

#ifdef PAPERWHITE2_DEBUG_MENU
// The index-th of those drawn
BOOL PaperWhite2_WanderersGetInfo(u32 index, WandererInfo *out);
#endif

#endif // PAPERWHITE2_WANDERERS_H
