#include "types.h"
#include "gfl/heap.h"
#include "nitro/fx.h"
#include "nitro/gx.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nnsys/g3d.h"
#include "nnsys/gfd.h"
#include "paperwhite2/screen_shadow.h"

// Paper White 2: a soft shadow over the field's 3D (paperwhite2/screen_shadow.h): a quad in screen space, after the
// field's own 3D, of an A5I3 texture that is the ellipse's top left quarter, one texel a pixel, repeated flipped right
// and down, black at SHADOW_ALPHA (of 31) inside SHADOW_CORE and fading out to the edge along a smoothstep, as the
// season switcher's banner shadow (paperwhite2_season_preview.c). Its texture is made when it is shown, sent by the
// field's VBlank task (PaperWhite2_ScreenShadow_VBlank), and freed when it is hidden; without the VRAM for it, it
// doesn't show. A load from the field's update would map the texture banks to the CPU while the 3D engine renders
// lines, which blanks a line across the screen on hardware (paperwhite2_following_effects.c's WaitVramWindow says more)

#define SCREEN_WIDTH 256
#define SCREEN_HEIGHT 192
#define SHADOW_ALPHA 18
#define SHADOW_CORE 36
#define SHADOW_TEXTURE_SIZE (SCREEN_SHADOW_MAX_RADIUS * SCREEN_SHADOW_MAX_RADIUS)
// An A5I3 texture's palette, 8 colours, all black
#define SHADOW_PALETTE_SIZE (8 * sizeof(GXRgb))
// A polygon ID that the map's translucent polygons don't have, so that the shadow blends over them, and an alpha under
// 31, so that the shadow is drawn with the translucent polygons, after the map; in front of everything
#define SHADOW_POLYGON_ID 63
#define SHADOW_POLYGON_ALPHA 30
#define SHADOW_DEPTH (-FX16_ONE + 0x40)

typedef struct {
    // Whether it is drawn: once its texture is in VRAM
    BOOL shown;
    // Whether its texture waits for the field's VBlank task to send it
    BOOL pending;
    // Its texture and palette, made by Show and freed once sent (by the next draw) or by Hide
    u8 *texels;
    s16 x;
    s16 y;
    u8 radiusX;
    u8 radiusY;
    NNSGfdTexKey texKey;
    NNSGfdPlttKey plttKey;
} ScreenShadow;

static ScreenShadow sShadow = {
    FALSE, FALSE, NULL, 0, 0, 0, 0, NNS_GFD_ALLOC_ERROR_TEXKEY, NNS_GFD_ALLOC_ERROR_PLTTKEY
};

// The ellipse's quarter, its middle at the texture's bottom right corner
static void ScreenShadow_Fill(u8 *texels, u32 radiusX, u32 radiusY) {
    u32 radiusX2 = radiusX * 2;
    u32 radiusY2 = radiusY * 2;
    // The squared distances from the middle in half texels, scaled so that the edge is at whole, then down by 16 bits
    // for the fade, whose square must fit in 32 bits
    u32 whole = radiusX2 * radiusX2 * radiusY2 * radiusY2;
    u32 core = (whole >> 16) * (256 - SHADOW_CORE) / 256;
    u32 x, y;

    for (y = 0; y < SCREEN_SHADOW_MAX_RADIUS; y++) {
        u32 dy2 = (SCREEN_SHADOW_MAX_RADIUS - 1 - y) * 2 + 1;

        for (x = 0; x < SCREEN_SHADOW_MAX_RADIUS; x++) {
            u32 dx2 = (SCREEN_SHADOW_MAX_RADIUS - 1 - x) * 2 + 1;
            u32 distance = dx2 * dx2 * radiusY2 * radiusY2 + dy2 * dy2 * radiusX2 * radiusX2;
            u32 alpha = 0;

            if (distance < whole) {
                u32 fade = (whole - distance) >> 16;

                // smoothstep(s) = s * s * (3 - 2s), with s = fade / core, in integers
                alpha = fade >= core ? SHADOW_ALPHA
                                     : SHADOW_ALPHA * fade * fade / core * (3 * core - 2 * fade) / (core * core);
            }
            // A5I3: the alpha in the top 5 bits, over colour 0
            texels[y * SCREEN_SHADOW_MAX_RADIUS + x] = alpha << 3;
        }
    }
}

void PaperWhite2_ScreenShadow_Show(s32 x, s32 y, u32 radiusX, u32 radiusY) {
    u8 *texels;

    PaperWhite2_ScreenShadow_Hide();
    sShadow.texKey = NNS_GfdAllocTexVram(SHADOW_TEXTURE_SIZE, FALSE, 0);
    sShadow.plttKey = NNS_GfdAllocPlttVram(SHADOW_PALETTE_SIZE, FALSE, 0);
    if (sShadow.texKey == NNS_GFD_ALLOC_ERROR_TEXKEY || sShadow.plttKey == NNS_GFD_ALLOC_ERROR_PLTTKEY) {
        PaperWhite2_ScreenShadow_Hide();
        return;
    }
    texels = GFL_HeapAllocate(HEAPID_TAIL(HEAPID_FIELDMAP), SHADOW_TEXTURE_SIZE + SHADOW_PALETTE_SIZE, FALSE,
                              "paperwhite2_screen_shadow.c", __LINE__);
    ScreenShadow_Fill(texels, radiusX, radiusY);
    MI_CpuClear16(texels + SHADOW_TEXTURE_SIZE, SHADOW_PALETTE_SIZE);
    DC_FlushRange(texels, SHADOW_TEXTURE_SIZE + SHADOW_PALETTE_SIZE);
    sShadow.x = x;
    sShadow.y = y;
    sShadow.radiusX = radiusX;
    sShadow.radiusY = radiusY;
    // (last, once the rest is set: the VBlank task may run at any point)
    sShadow.texels = texels;
    sShadow.pending = TRUE;
}

void PaperWhite2_ScreenShadow_VBlank(void) {
    u8 *texels = sShadow.texels;

    if (!sShadow.pending) {
        return;
    }
    GX_BeginLoadTex();
    GX_LoadTex(texels, NNS_GfdGetTexKeyAddr(sShadow.texKey), SHADOW_TEXTURE_SIZE);
    GX_EndLoadTex();
    GX_BeginLoadTexPltt();
    GX_LoadTexPltt(texels + SHADOW_TEXTURE_SIZE, NNS_GfdGetPlttKeyAddr(sShadow.plttKey), SHADOW_PALETTE_SIZE);
    GX_EndLoadTexPltt();
    sShadow.pending = FALSE;
    sShadow.shown = TRUE;
}

void PaperWhite2_ScreenShadow_Hide(void) {
    // (the VBlank task sees nothing to send before the buffer goes)
    sShadow.pending = FALSE;
    sShadow.shown = FALSE;
    if (sShadow.texels != NULL) {
        GFL_HeapFree(sShadow.texels);
        sShadow.texels = NULL;
    }
    if (sShadow.texKey != NNS_GFD_ALLOC_ERROR_TEXKEY) {
        NNS_GfdFreeTexVram(sShadow.texKey);
        sShadow.texKey = NNS_GFD_ALLOC_ERROR_TEXKEY;
    }
    if (sShadow.plttKey != NNS_GFD_ALLOC_ERROR_PLTTKEY) {
        NNS_GfdFreePlttVram(sShadow.plttKey);
        sShadow.plttKey = NNS_GFD_ALLOC_ERROR_PLTTKEY;
    }
}

// A pixel's column and line as the viewport maps them, from -1 at the left to 1 at the right, and from 1 at the top
// to -1 at the bottom
static fx16 ScreenShadow_GetX(int x) {
    return x * FX16_ONE * 2 / SCREEN_WIDTH - FX16_ONE;
}

static fx16 ScreenShadow_GetY(int y) {
    return FX16_ONE - y * FX16_ONE * 2 / SCREEN_HEIGHT;
}

void PaperWhite2_ScreenShadow_Draw(void) {
    fx16 left, right, top, bottom;
    // The shadow's middle is the texture's bottom right corner, where it flips
    fx32 s0, s1, t0, t1;

    if (!sShadow.shown) {
        return;
    }
    if (sShadow.texels != NULL) {
        // (sent: its buffer goes here, outside the VBlank task)
        GFL_HeapFree(sShadow.texels);
        sShadow.texels = NULL;
    }
    left = ScreenShadow_GetX(sShadow.x - sShadow.radiusX);
    right = ScreenShadow_GetX(sShadow.x + sShadow.radiusX);
    top = ScreenShadow_GetY(sShadow.y - sShadow.radiusY);
    bottom = ScreenShadow_GetY(sShadow.y + sShadow.radiusY);
    s0 = (SCREEN_SHADOW_MAX_RADIUS - sShadow.radiusX) * FX32_ONE;
    s1 = (SCREEN_SHADOW_MAX_RADIUS + sShadow.radiusX) * FX32_ONE;
    t0 = (SCREEN_SHADOW_MAX_RADIUS - sShadow.radiusY) * FX32_ONE;
    t1 = (SCREEN_SHADOW_MAX_RADIUS + sShadow.radiusY) * FX32_ONE;
    NNS_G3dGeFlushBuffer();
    G3_MtxMode(GX_MTXMODE_PROJECTION);
    G3_PushMtx();
    G3_Identity();
    G3_MtxMode(GX_MTXMODE_TEXTURE);
    G3_Identity();
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    G3_PushMtx();
    G3_Identity();
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, SHADOW_POLYGON_ID, SHADOW_POLYGON_ALPHA,
                   0);
    G3_TexImageParam(GX_TEXFMT_A5I3, GX_TEXGEN_TEXCOORD, GX_TEXSIZE_S64, GX_TEXSIZE_T64, GX_TEXREPEAT_ST, GX_TEXFLIP_ST,
                     GX_TEXPLTTCOLOR0_USE, NNS_GfdGetTexKeyAddr(sShadow.texKey));
    G3_TexPlttBase(NNS_GfdGetPlttKeyAddr(sShadow.plttKey), GX_TEXFMT_A5I3);
    G3_Color(GX_RGB(0, 0, 0));
    G3_Begin(GX_BEGIN_QUADS);
    G3_TexCoord(s0, t0);
    G3_Vtx(left, top, SHADOW_DEPTH);
    G3_TexCoord(s0, t1);
    G3_Vtx(left, bottom, SHADOW_DEPTH);
    G3_TexCoord(s1, t1);
    G3_Vtx(right, bottom, SHADOW_DEPTH);
    G3_TexCoord(s1, t0);
    G3_Vtx(right, top, SHADOW_DEPTH);
    G3_End();
    G3_PopMtx(1);
    G3_MtxMode(GX_MTXMODE_PROJECTION);
    G3_PopMtx(1);
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
}
