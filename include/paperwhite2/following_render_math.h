#ifndef PAPERWHITE2_FOLLOWING_RENDER_MATH_H
#define PAPERWHITE2_FOLLOWING_RENDER_MATH_H

#include "types.h"
#include "gfl/billboard_actor.h"
#include "nitro/fx.h"
#include "paperwhite2/following.h"

// Paper White 2: the depth corrections of the Following Pokémon's billboards, which move a quad along the camera's
// eye ray so that it sorts in front of or behind another while its picture stays where it is on the screen
// (src/paperwhite2/ov036/paperwhite2_following_render_math.c), ported from Pokeweb's render_math.h. The camera and
// the positions are 20.12 world units, the scales fx16

// The field's camera: projection is a G3DCAM_PROJECTION_*, and any other isn't a field camera
typedef struct {
    VecFx32 eye;
    VecFx32 target;
    u32 projection;
} FollowingCamera;

// A billboard's quad: its position and its scale
typedef struct {
    VecFx32 position;
    s32 scaleX;
    s32 scaleY;
} FollowingPose;

// An eighth of a world unit, against a tile of 16
#define FOLLOWING_RENDER_TIE_MARGIN 512

// A world unit is one of the hardware's depth steps at the field's camera. The four units used before pushed the quad
// through its shadow and through the walls of nearby stairs
#define FOLLOWING_RENDER_SORT_BEHIND (1 * FX32_ONE)
// A tile clears the shadow and a step of height: a wilder pose stops there instead of diving through the wall behind
// the player
#define FOLLOWING_RENDER_BEHIND_CAP (16 * FX32_ONE)
// The field's ordinary cameras are within this distance of their target. Past it the margin behind grows with the
// square of the distance over this, as the depth buffer's resolution drops, and stops at a tile
#define FOLLOWING_RENDER_CAMERA_REF (256u * FX32_ONE)
// The margin while the two cross in a swap and in the close pose after it, which blends back to the ordinary one
#define FOLLOWING_RENDER_SORT_STRONG (8 * FX32_ONE)
// The top row of a 56-unit body leaning forward a quarter is about 74 units forward at a 44-degree camera, and past
// this a steep camera's top rows lean back again
#define FOLLOWING_RENDER_SPLIT_CAP (5 * FOLLOWING_TILE)

// Where the top edges of the strips stand, along the ground from the feet (toward the camera when positive): base
// (-5 to 2 tiles), plus forward (0 to 2 tiles) ramped in over ramp units of height from rise up. A strip whose top
// already stands there or nearer doesn't move. No strip moves more than cap (0 to FOLLOWING_RENDER_SPLIT_CAP) of
// depth: FOLLOWING_RENDER_SPLIT_CAP for a 64-pixel body and a 32-pixel one
typedef struct {
    s32 base;
    s32 forward;
    s32 rise;
    s32 ramp;
    s32 cap;
} FollowingStripStack;

// The camera-facing axes that FollowingRender_Strips uses, built once a frame
typedef struct {
    VecFx32 eye;
    VecFx32 view;
    VecFx32 right;
    VecFx32 up;
    VecFx32 toward;
    s32 flat;
    s32 upToward;
    BOOL ortho;
} FollowingCameraBasis;

// Pushes the follower's quad back along the eye ray alone until it is margin behind the player, by cap at most. The
// player's quad, the shadow and the follower's position in the world stay
BOOL FollowingRender_KeepBehind(const FollowingPose *follower, const FollowingPose *player,
                                const FollowingCamera *camera, s32 margin, s32 cap, FollowingPose *output);
// FollowingRender_KeepBehind's margin. easeS is a smoothstep in 0 to 65536: 0 while the sprites cross or the
// follower holds the close pose, 65536 with no swap or ease. The strong margin blends to the ordinary one, so the
// last frame of the ease is an idle one. Past FOLLOWING_RENDER_CAMERA_REF both scale by the square of the distance
// over it, within a tile
s32 FollowingRender_SortMargin(const FollowingCamera *camera, u32 easeS);
// Moves a shadow back behind sprite by keep: a unit at rest, and the swap's margin while a tuck has pulled the sprite
// back through the oval. The shadow's picture doesn't move
BOOL FollowingRender_ShadowTuck(const FollowingPose *shadow, const VecFx32 *sprite, const FollowingCamera *camera,
                                s32 keep, FollowingPose *output);
// A billboard scene of the follower's own for a second submit, from the field's live one: its heap, scale and four
// light colors, with the rest zero. The live polygon ID isn't copied: with the copied tail, the field's ID is what the
// 3DS's edge buffer draws as black lines, which emulators don't keep. The ID is 1, or 2 when the live scene's is 1
void FollowingRender_PrivateScene(BillboardActorScene *scene, const BillboardActorScene *live, BillboardActor *actors,
                                  BillboardActorMaterial *materials, u16 actorCount, u16 materialCount);
// Grass, which faces the camera, clears the actor it belongs to, but stays behind a nearer body
BOOL FollowingRender_CoverFeet(const FollowingPose *grass, const FollowingPose *body, const FollowingPose *other,
                               const FollowingCamera *camera, FollowingPose *output);
// Raises a bubble attached to the follower in the camera's plane, keeping its horizontal center and depth with a
// perspective camera too. height is in world units
BOOL FollowingRender_HeadPosition(const VecFx32 *base, const FollowingCamera *camera, fx32 height, VecFx32 *output);
// Pulls a bubble on the follower's head toward the camera along the eye ray, so the map behind the follower can't hide
// it, with its picture where it was. When player is half a tile or more nearer than the bubble, the bubble stops a
// unit behind them instead of covering them. player can be NULL
BOOL FollowingRender_EmotePlace(const FollowingPose *bubble, const VecFx32 *player, const FollowingCamera *camera,
                                FollowingPose *output);
// Horizontal strips of a tall body, for a submit of their own. body is the camera-facing quad as submitted (anchored at
// the feet), half its half-width in the world. Strip i spans top - (i + 1) * strip to top - i * strip world units up
// the camera's plane, with scale stripScaleY. Each moves toward the camera along its own eye ray until its top edge
// stands where stack says, within stack's cap of depth, with its pixels where they were. FALSE for an
// unknown projection, a camera looking straight down or a pose that can't be used
BOOL FollowingRender_Strips(const FollowingPose *body, const FollowingCamera *camera, s32 half, s32 top, s32 strip,
                            u32 count, const FollowingStripStack *stack, s32 stripScaleY, FollowingPose *output);
BOOL FollowingRender_Basis(const FollowingCamera *camera, FollowingCameraBasis *output);
// Moves point distance world units along the ground away from the camera (its horizontal forward), with its height
// kept. FALSE, with the point kept, for an unknown projection or a camera looking straight down
BOOL FollowingRender_GroundBack(const VecFx32 *point, const FollowingCamera *camera, fx32 distance, VecFx32 *output);
// A quad lowered by lift (negative, 20.12 world units of Y) moved back to the depth it had before, along its eye ray,
// so that its picture stays the lowered one
BOOL FollowingRender_LiftOnScreen(const FollowingPose *lowered, const FollowingCamera *camera, fx32 lift,
                                  FollowingPose *output);

#endif // PAPERWHITE2_FOLLOWING_RENDER_MATH_H
