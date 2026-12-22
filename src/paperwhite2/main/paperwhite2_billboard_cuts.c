#include "types.h"
#include "gfl/billboard_actor.h"
#include "nitro/fx.h"
#include "paperwhite2/billboard_cuts.h"

// Paper White 2: billboard actors drawn cut (paperwhite2/billboard_cuts.h), kept apart from the scenes' actors so that
// their layout stays the original's: a small table of the actors cut, which BillboardActorScene_Draw looks each actor
// up in. An actor's going (BillboardActorScene_ClearActorMaterial) and its scene's drop their entries

// An actor drawn cut: its scene, its index in it and the share of its face cut off (0 for a free entry)
typedef struct {
    const BillboardActorScene *scene;
    u16 actor;
    u16 share;
} BillboardActorCut;

static BillboardActorCut sCuts[BILLBOARD_ACTOR_CUTS];

void PaperWhite2_BillboardActorCuts_Set(BillboardActorScene *scene, u32 actor, fx32 share) {
    BillboardActorCut *empty = NULL;
    int i;

    if (share < 0) {
        share = 0;
    } else if (share > FX32_ONE) {
        share = FX32_ONE;
    }
    for (i = 0; i < BILLBOARD_ACTOR_CUTS; i++) {
        if (sCuts[i].share != 0 && sCuts[i].scene == scene && sCuts[i].actor == actor) {
            sCuts[i].share = (u16)share;
            return;
        }
        if (sCuts[i].share == 0 && empty == NULL) {
            empty = &sCuts[i];
        }
    }
    if (share != 0 && empty != NULL) {
        empty->scene = scene;
        empty->actor = (u16)actor;
        empty->share = (u16)share;
    }
}

u32 PaperWhite2_BillboardActorCuts_Get(const BillboardActorScene *scene, u32 actor, u32 faceHeight) {
    int i;

    for (i = 0; i < BILLBOARD_ACTOR_CUTS; i++) {
        if (sCuts[i].share != 0 && sCuts[i].scene == scene && sCuts[i].actor == actor) {
            // (whole rows, so that its pixels stay whole)
            return (faceHeight * sCuts[i].share + FX32_HALF) >> FX32_SHIFT;
        }
    }
    return 0;
}

void PaperWhite2_BillboardActorCuts_DropScene(const BillboardActorScene *scene) {
    int i;

    for (i = 0; i < BILLBOARD_ACTOR_CUTS; i++) {
        if (sCuts[i].scene == scene) {
            sCuts[i].share = 0;
        }
    }
}
