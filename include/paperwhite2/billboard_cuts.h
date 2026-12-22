#ifndef PAPERWHITE2_BILLBOARD_CUTS_H
#define PAPERWHITE2_BILLBOARD_CUTS_H

#include "types.h"
#include "gfl/billboard_actor.h"
#include "nitro/fx.h"

// Paper White 2: billboard actors drawn cut (src/paperwhite2/main/paperwhite2_billboard_cuts.c): a share of an actor's
// face, in whole rows, cut off its bottom and the rest lowered by as much, so that it looks sunk where its quad's
// bottom is (a wanderer half in the water, paperwhite2_wanderers.c). BillboardActorScene_Draw draws the quad's top
// lower and stops the texture short; nothing else of the actor changes

// The most actors drawn cut at once; further ones are drawn whole
#define BILLBOARD_ACTOR_CUTS 8

// An actor of a scene drawn with a share of its face (FX32_ONE the whole) cut off its bottom: 0 draws it whole again,
// FX32_ONE not at all
void PaperWhite2_BillboardActorCuts_Set(BillboardActorScene *scene, u32 actor, fx32 share);
// The rows of a face faceHeight rows tall cut off an actor's bottom, 0 for none
u32 PaperWhite2_BillboardActorCuts_Get(const BillboardActorScene *scene, u32 actor, u32 faceHeight);
// A scene's cuts dropped as it goes, so that a scene made later at its address draws whole
void PaperWhite2_BillboardActorCuts_DropScene(const BillboardActorScene *scene);

#endif // PAPERWHITE2_BILLBOARD_CUTS_H
