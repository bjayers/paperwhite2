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
// are drawn, as the ambients are, without an actor. Each comes and goes in its species' ways (rising out of its grass,
// swooping in to land or appearing; running off, flying away, vanishing or sinking), and keeps clear of the map's
// NPCs. Touching one starts a single battle with it, and one the player ran from goes at once; a rare friendly one (a
// passive one) shows a music note now and then, and touching or talking to it opens the interaction menu instead. A at
// any other may meet it too, or it attacks, or it runs off; and a shy common one may run off as the player comes near

// The most on one screen at once: a spawn keeps to fewer within a screen's tiles round it, and no more are drawn near
// the screen while this many are
#define WANDERERS_MAX 3
// The most drawn at once (each with its own palette, paperwhite2/actor_palettes.h)
#define WANDERER_ACTORS 5
// The most kept in a zone, drawn or not
#define WANDERER_POPULATION 16
// The store's records: the zone's population, and those of the zone before still leaving after the player crossed a
// seam into this one (each drawn, so one an actor slot, WANDERER_ACTORS at most), which the population never waits for
#define WANDERER_RECORDS (WANDERER_POPULATION + WANDERER_ACTORS)

// None, for a wanderer's actor slot or the store's battle
#define WANDERER_NONE (-1)

// A friendly wanderer's meeting (docs/paperwhite2/encounters.md, "Wanderers: a rare friendly one"): its script, the
// global script of the interaction menu's standard behaviours' file (res/field/scripts/global_10250.s), and its actor
// ID in the interaction's memory and commands, this plus its record's index (no map actor has one this high)
#define SCRID_WANDERER_FRIENDLY 10257
#define WANDERER_ACTOR_FIRST 0xf000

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
    // Frames left of its sprite's load
    u16 loadTimer;
    // A flight's or a landing's heading, clockwise from north (the way from its tile to where it flies to, or comes
    // from), and the shadow under it meanwhile, a billboard of the effects' shadows (BILLBOARD_ACTOR_NONE for none)
    u16 heading;
    u16 shadow;
    // Its ways of going and coming (ENCOUNTERS_LEAVES_* and ENCOUNTERS_ARRIVES_*, a bit each, from its species),
    // whether it goes as soon as it's drawn (the player ran from its battle), and a run's tiles left
    u8 leaves;
    u8 arrives;
    u8 leaveNow;
    u8 runLeft;
    // Whether it's of the zone before, going (or to go as soon as it stands) since the player crossed a seam out of
    // it: no part of the new zone's population, its spacing or its view's count, and gone with the field
    u8 leaving;
    // How far out a flight's or a landing's path reaches, in tiles (along heading; 0 for straight up or down), as
    // Wanderers_PickFlight found a path clear of the terrain round it
    u8 flyTiles;
    // A friendly one (a passive one, rarely): its music note's frames to the next, whether it was met (its memory of
    // the interaction menu started; any wanderer met with A, docs/paperwhite2/encounters.md, "Wanderers: A to meet
    // one"), and its sex as rolled at its spawn (for joining)
    u16 noteNext;
    u8 friendly;
    u8 met;
    u8 gender;
    // The tier of its area's it came from (ENCOUNTERS_TIER_*, paperwhite2/encounters.h): a passive common one is shy
    // (it may run off as the player comes near), and a rarer one starts its meeting at a lower mood; and whether the
    // player was near it when last checked (so that a shy one is rolled once an approach)
    u8 tier;
    u8 playerNear;
    // Whether it shows its species' flying sprite now (swooping in to land, flying away), where its species has one
    // (PaperWhite2_Encounters_GetSpeciesSprites); that sprite's billboard while it's drawn, as billboard
    // (BILLBOARD_ACTOR_NONE without one), whether it has one, and whether that sprite has one animation a direction
    u8 inFlight;
    u16 flyBillboard[2];
    u8 hasFly;
    u8 flyByDirection;
    // One on water (its encounter type ENCOUNTERS_SURF): the frames to its next ripple (sWaterLook's shallow water's),
    // the rows of its sprite's frame the water cuts off by facing (from its species' water cut or its drawn rows as
    // it's shown; 0 for one hovering over it), and its ring on the water while it's drawn there
    // (EncountTask_PlayLoopAt), moved with it
    u16 rippleNext;
    u8 waterCut[4];
    FieldEffectTask *ring;
    // Its walking sprite's faces (the first of each facing's animation), read as it's shown: each one's first and last
    // rows with a pixel drawn, and their height (0 where they couldn't be read), for its note over its head
    u8 faceTop[4];
    u8 faceBottom[4];
    u8 faceHeight;
} Wanderer;

// The zone's wanderers, in main so that they outlive the field's overlay (a battle unloads it): whether there is a
// population and of which zone, the one whose battle is on, until the field is back, and the records (the population's
// and those leaving at a seam)
typedef struct {
    u16 zone;
    u8 valid;
    s8 battle;
    Wanderer list[WANDERER_RECORDS];
} WandererStore;

WandererStore *PaperWhite2_WandererStore(void);

// The field made or gone: the wanderers' billboards and effects went with the old one, so they're forgotten (a step
// ended where it was going, a rise done, a sink gone) and made again for those near the screen. The population stays
void PaperWhite2_WanderersReset(void);
// The wanderers placed, spawned, moved, shown and drawn, which the field's update calls every frame, after the
// ambients'
void PaperWhite2_WanderersUpdate(Field *field);
// The rings round those on water (their rippling water's phenomenon), drawn with the actors' shadows, which the
// field's draw nearer than the effects' models: so their sprites cover them, as an actor covers its shadow
void PaperWhite2_WanderersDrawRings(void);
// The rings' model's textures sent to VRAM once it's read, which the field's VBlank task calls
// (FldActSys_AsyncMatLoadTCBFunc), so that they never go while the screen is drawn; the rings are drawn once they're
// sent
void PaperWhite2_WanderersVBlank(void);
// Whether an actor's step onto a tile is blocked by a wanderer there (or on its way there): blocked as the other
// checks found it, or TRUE (only a drawn one blocks). The player's step onto one touches it
BOOL PaperWhite2_WanderersCheckGridCollision(const FieldActor *actor, s16 x, s16 z, BOOL blocked);
// The touch's event, once one is waiting and the player is free, where the grid's checks found no event
GameEvent *PaperWhite2_WanderersGridEvent(GameSystem *gsys, Field *field, GameEvent *event);
// Whether a drawn wanderer draws, or waits for, an object code's sprite (which an actor's going doesn't unload then)
BOOL PaperWhite2_WanderersUseObjCode(u16 objCode);
// A friendly wanderer's meeting, for the interaction menu's commands (paperwhite2_interact_commands.c): a bubble over
// the wanderer of an actor ID (WANDERER_ACTOR_FIRST and on), a follower bubble's file
// (FollowingEffects_EmoteBeginQuad), FALSE where it isn't drawn; and how the meeting ends (INTERACT_WANDERER_*,
// paperwhite2/interact_actions.h), which a leave or a join carries out at once and a battle once the script is done
BOOL PaperWhite2_WanderersEmote(u32 actorId, u32 emote);
void PaperWhite2_WanderersEndMeeting(u32 outcome);
// The wanderer of an actor ID recalled into ball as the follower is (FollowingEffects_RecallQuad), and gone at once (a
// joining one: a meeting's WANDERER_END then finds it gone); FALSE where it isn't drawn or the effect can't play now
BOOL PaperWhite2_WanderersRecall(u32 actorId, u32 ball);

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
    // Coming: swooping in to land, or appearing in a sparkle (WANDERER_RISING: out of its grass)
    WANDERER_LANDING,
    WANDERER_APPEARING,
    // Going: running off over free tiles, flying up and away, or vanishing in a sparkle (WANDERER_SINKING: into its
    // grass)
    WANDERER_RUNNING,
    WANDERER_FLYING,
    WANDERER_VANISHING,
};

#ifdef PAPERWHITE2_DEBUG_MENU
// The index-th of those drawn
BOOL PaperWhite2_WanderersGetInfo(u32 index, WandererInfo *out);
#endif

#endif // PAPERWHITE2_WANDERERS_H
