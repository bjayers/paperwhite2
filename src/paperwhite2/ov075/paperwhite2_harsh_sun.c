#include "types.h"
#include "field/field_weather.h"
#include "gfl/clact.h"
#include "gfl/random.h"
#include "nitro/fx.h"
#include "nitro/gx.h"
#include "nitro/mi.h"
#include "paperwhite2/harsh_sun.h"
#include "system/rtc.h"

// Paper White 2: harsh sun, WEATHER_HARSH_SUN (paperwhite2/harsh_sun.h, docs/paperwhite2/design/harsh-sun.md), in
// overlay 75 with the particle weathers, whose speck graphics its motes of light are drawn over.
//
// Its light is its own weather light file, faded in as the rain's is; its period entries make the day warm and bright,
// the evening orange and the night warm. The weather fades the strength of overlay 36's shimmer and flare in and out.
// At night it spawns motes of light: round points with a warm white core and a gold halo, drawn over the specks' tiles
// (archive 0x37) with a palette of light, each rising, swaying, twinkling and fading. The glow is opaque pixels, a
// halo of colours brighter than the night around it, as the blend registers are the menus' and the banner's. They are
// the weather's OBJs, priority 3 as the snow's flakes, so the place name banner and the message boxes draw over them

#define WEATHER_ARC_ID 0x37
// The specks' graphics (overlay 75's SPECK_WEATHER)
#define SPECK_CHARS_FILE 0x1b
#define SPECK_PALETTE_FILE 0x1c
#define SPECK_CELLS_FILE 0x1a
#define SPECK_ANIMS_FILE 0x19
// ARCID_LIGHTS_BATTLE, which the weather overlays pass to the light functions
#define WEATHER_LIGHT_ARC_ID 0x3d

// The frames over which the light fades in (WeatherTask_FadeLight's) and the shimmer and flare fade in and out
#define HARSH_SUN_FADE_IN_FRAMES 60
#define HARSH_SUN_FADE_OUT_FRAMES 40

// A new mote every MOTE_INTERVAL frames at night, living MOTE_LIFE_MIN to MOTE_LIFE_MIN + MOTE_LIFE_RANGE frames;
// the motes that the field opens with at night
#define MOTE_INTERVAL 4
#define MOTE_LIFE_MIN 45
#define MOTE_LIFE_RANGE 40
#define MOTE_PREWARM_COUNT 12
// The rise a frame, in sixteenths of a pixel, and the sway's width in pixels and its step a frame (a turn is 0x10000)
#define MOTE_RISE_MIN 10
#define MOTE_RISE_RANGE 14
#define MOTE_SWAY_MIN 2
#define MOTE_SWAY_STEP_MIN 0x0300
#define MOTE_SWAY_STEP_RANGE 0x0400
// The twinkle: a mote swaps between its two halos every MOTE_TWINKLE_MIN to MOTE_TWINKLE_MIN + MOTE_TWINKLE_RANGE - 1
// frames
#define MOTE_TWINKLE_MIN 8
#define MOTE_TWINKLE_RANGE 8
// Where motes appear: anywhere across, from this line down
#define MOTE_SPAWN_TOP 64
#define MOTE_SPAWN_HEIGHT 136

// A mote's sizes, by its rings, and its cells: one for each size, halo (the twinkle's two) and brightness level, from
// the brightest. Cell n of the specks' cells draws the 8x8 tile at byte 64 * n of their characters
// (GX_OBJVRAMMODE_CHAR_1D_64K), so the motes' tiles go there, over the specks'
enum {
    MOTE_SIZE_SMALL,
    MOTE_SIZE_MEDIUM,
    MOTE_SIZE_LARGE,
    MOTE_SIZE_COUNT,
};

#define MOTE_HALOS 2
#define MOTE_LEVELS 4
#define MOTE_RINGS 4
#define MOTE_CELL_STRIDE 64
#define MOTE_TILE_SIZE 32
// The tile's middle pixel, which the rings are drawn around
#define MOTE_CENTER 3
// The colours of the palette, from the brightest; a ring dimmed past the last is not drawn
#define MOTE_COLOR_COUNT 6

// Each ring's outer edge, a squared distance from the middle pixel, from the core outward: the core takes colour 1,
// each ring out the next, and each brightness level the next colour again. The second halo is the twinkle's, a
// smaller outer ring
static const u8 sMoteRings[MOTE_SIZE_COUNT][MOTE_HALOS][MOTE_RINGS] = {
    { { 0, 1, 2, 4 }, { 0, 1, 2, 2 } },
    { { 1, 2, 4, 5 }, { 1, 2, 4, 4 } },
    { { 2, 5, 8, 10 }, { 2, 4, 5, 8 } },
};

// The specks' palette with the motes' light in its colours 1 to 6, from a warm white through pale gold to a soft
// amber that is about the warm night's own brightness, so a mote fades into it
static const GXRgb sMotePalette[16] = {
    GX_RGB(0, 0, 0),    GX_RGB(31, 31, 28), GX_RGB(31, 30, 21), GX_RGB(31, 27, 14),
    GX_RGB(28, 23, 11), GX_RGB(25, 19, 9),  GX_RGB(22, 16, 8),  GX_RGB(0, 0, 0),
    GX_RGB(0, 0, 0),    GX_RGB(0, 0, 0),    GX_RGB(0, 0, 0),    GX_RGB(0, 0, 0),
    GX_RGB(0, 0, 0),    GX_RGB(0, 0, 0),    GX_RGB(0, 0, 0),    GX_RGB(0, 0, 0),
};

// A mote's cell, by its size, halo and brightness level
static u16 Mote_GetCellIndex(int size, int halo, int level) {
    return (size * MOTE_HALOS + halo) * MOTE_LEVELS + level;
}

typedef struct {
    // The shimmer's and flare's strength, 0 to HARSH_SUN_LEVEL_MAX
    int level;
    // Set once the weather fades out: no more motes
    BOOL ending;
    int timer;
} HarshSunWork;

// One mote of light
typedef struct {
    int frame;
    int lifetime;
    // Its rise a frame and the fraction of a pixel it has risen, in sixteenths
    int rise;
    int riseFraction;
    u16 swayAngle;
    u16 swayStep;
    // The sway's width in pixels and the offset it was last moved by
    s16 swayWidth;
    s16 sway;
    int size;
    // The frames between its halo's swaps, and where in them it started
    u16 twinklePeriod;
    u16 twinklePhase;
} Mote;

static BOOL HarshSun_Init(WeatherTask *task, u32 arg, HeapID heapId);
static BOOL HarshSun_FadeIn(WeatherTask *task, u32 arg, HeapID heapId);
static BOOL HarshSun_InitNoFade(WeatherTask *task, u32 arg, HeapID heapId);
static BOOL HarshSun_Main(WeatherTask *task, u32 arg, HeapID heapId);
static BOOL HarshSun_InitFadeOut(WeatherTask *task, u32 arg, HeapID heapId);
static BOOL HarshSun_FadeOut(WeatherTask *task, u32 arg, HeapID heapId);
static BOOL HarshSun_Exit(WeatherTask *task, u32 arg, HeapID heapId);
static void Mote_DrawCells(WeatherTask *task);
static void Mote_Move(WeatherObj *obj);
static void Mote_Add(WeatherTask *task, int count, HeapID heapId);

WeatherData PAPERWHITE2_HARSH_SUN_WEATHER = {
    { WEATHER_ARC_ID, 1, 0, SPECK_CHARS_FILE, SPECK_PALETTE_FILE, SPECK_CELLS_FILE, SPECK_ANIMS_FILE },
    sizeof(HarshSunWork),
    {
        HarshSun_Init,
        HarshSun_FadeIn,
        HarshSun_InitNoFade,
        HarshSun_Main,
        HarshSun_InitFadeOut,
        HarshSun_FadeOut,
        HarshSun_Exit,
    },
    Mote_Move,
};

// Whether the motes rise: at night and at midnight
static BOOL HarshSun_IsNight(WeatherTask *task) {
    return GetRealTimeDayPeriod(WeatherTask_GetSeason(task)) >= DAY_PERIOD_NIGHT;
}

// The motes move with the camera, as the snow's flakes do
static void HarshSun_FollowCamera(WeatherTask *task) {
    int x;
    int y;

    WeatherTask_GetCameraScroll(task, &x, &y);
    WeatherTask_ShiftParticles(task, x, y);
}

static BOOL HarshSun_Init(WeatherTask *task, u32 arg, HeapID heapId) {
    HarshSunWork *work = WeatherTask_GetWorkBuffer(task);

    WeatherTask_SetupSpawner(task, 1, MOTE_INTERVAL, 1, MOTE_INTERVAL, 0, 1, 0, Mote_Add);
    WeatherTask_SetParticlePalette(task, sMotePalette);
    Mote_DrawCells(task);
    work->level = 0;
    work->ending = FALSE;
    work->timer = 0;
    WeatherTask_SaveCameraPos(task);
    return TRUE;
}

static BOOL HarshSun_FadeIn(WeatherTask *task, u32 arg, HeapID heapId) {
    HarshSunWork *work = WeatherTask_GetWorkBuffer(task);

    if (work->timer == 0) {
        WeatherTask_FadeLight(task, WEATHER_LIGHT_ARC_ID, HARSH_SUN_LIGHT_FILE);
    }
    work->timer++;
    work->level = HARSH_SUN_LEVEL_MAX * work->timer / HARSH_SUN_FADE_IN_FRAMES;
    PaperWhite2_HarshSun_SetLevel(work->level);
    WeatherTask_StepSpawnTimer(task, heapId);
    HarshSun_FollowCamera(task);
    return work->timer >= HARSH_SUN_FADE_IN_FRAMES;
}

static BOOL HarshSun_InitNoFade(WeatherTask *task, u32 arg, HeapID heapId) {
    HarshSunWork *work = WeatherTask_GetWorkBuffer(task);

    WeatherTask_SetLight(task, WEATHER_LIGHT_ARC_ID, HARSH_SUN_LIGHT_FILE);
    work->level = HARSH_SUN_LEVEL_MAX;
    PaperWhite2_HarshSun_SetLevel(work->level);
    WeatherTask_PrewarmParticles(task, Mote_Add, MOTE_PREWARM_COUNT, MOTE_LIFE_MIN / MOTE_PREWARM_COUNT, 1, heapId);
    return TRUE;
}

static BOOL HarshSun_Main(WeatherTask *task, u32 arg, HeapID heapId) {
    HarshSunWork *work = WeatherTask_GetWorkBuffer(task);

    PaperWhite2_HarshSun_SetLevel(work->level);
    WeatherTask_StepSpawnTimer(task, heapId);
    HarshSun_FollowCamera(task);
    return FALSE;
}

static BOOL HarshSun_InitFadeOut(WeatherTask *task, u32 arg, HeapID heapId) {
    HarshSunWork *work = WeatherTask_GetWorkBuffer(task);

    work->ending = TRUE;
    work->timer = 0;
    return TRUE;
}

static BOOL HarshSun_FadeOut(WeatherTask *task, u32 arg, HeapID heapId) {
    HarshSunWork *work = WeatherTask_GetWorkBuffer(task);

    if (work->timer < HARSH_SUN_FADE_OUT_FRAMES) {
        work->timer++;
        work->level = HARSH_SUN_LEVEL_MAX * (HARSH_SUN_FADE_OUT_FRAMES - work->timer) / HARSH_SUN_FADE_OUT_FRAMES;
        PaperWhite2_HarshSun_SetLevel(work->level);
    }
    HarshSun_FollowCamera(task);
    return work->timer >= HARSH_SUN_FADE_OUT_FRAMES && !WeatherTask_GetParticleCount(task);
}

// Also when the field closes (mode 0)
static BOOL HarshSun_Exit(WeatherTask *task, u32 arg, HeapID heapId) {
    PaperWhite2_HarshSun_SetLevel(0);
    WeatherTask_ResetLight(task, arg);
    return TRUE;
}

// Draws a mote's tile: each pixel takes the colour of the ring it is in, dimmed by the level, or none
static void Mote_DrawTile(u8 *tile, const u8 *rings, int level) {
    int x;
    int y;
    int ring;

    MI_CpuFill8(tile, 0, MOTE_TILE_SIZE);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            int distance = (x - MOTE_CENTER) * (x - MOTE_CENTER) + (y - MOTE_CENTER) * (y - MOTE_CENTER);

            for (ring = 0; ring < MOTE_RINGS; ring++) {
                if (distance <= rings[ring]) {
                    break;
                }
            }
            if (ring < MOTE_RINGS && ring + 1 + level <= MOTE_COLOR_COUNT) {
                tile[y * 4 + x / 2] |= (ring + 1 + level) << (x % 2 * 4);
            }
        }
    }
}

// Draws every mote cell's tile over the specks' characters
static void Mote_DrawCells(WeatherTask *task) {
    // Out of the stack, which is in DTCM, where the copy's DMA can't read
    static u8 tile[MOTE_TILE_SIZE];
    int size;
    int halo;
    int level;

    for (size = 0; size < MOTE_SIZE_COUNT; size++) {
        for (halo = 0; halo < MOTE_HALOS; halo++) {
            for (level = 0; level < MOTE_LEVELS; level++) {
                Mote_DrawTile(tile, sMoteRings[size][halo], level);
                WeatherTask_WriteParticleChars(task, tile, MOTE_TILE_SIZE,
                                               MOTE_CELL_STRIDE * Mote_GetCellIndex(size, halo, level));
            }
        }
    }
}

// The mote's cell by its age and its twinkle: dim as it lights, bright, then dimmer to the end
static u16 Mote_GetCell(const Mote *mote) {
    int age = mote->frame * 16 / mote->lifetime;
    int level;

    if (age < 2) {
        level = 2;
    } else if (age < 4) {
        level = 1;
    } else if (age < 9) {
        level = 0;
    } else if (age < 12) {
        level = 1;
    } else if (age < 14) {
        level = 2;
    } else {
        level = 3;
    }
    return Mote_GetCellIndex(mote->size, (mote->frame + mote->twinklePhase) / mote->twinklePeriod % MOTE_HALOS, level);
}

// Rises by its speed, sways from side to side, twinkles and fades; it goes when its life is over or it has left the top
static void Mote_Move(WeatherObj *obj) {
    Mote *mote = WeatherTask_GetParticleWork(obj);
    ClActorPos pos;
    s16 sway;

    if (++mote->frame >= mote->lifetime) {
        WeatherTask_RemoveParticle(obj);
        return;
    }
    WeatherTask_GetParticlePos(obj, &pos);
    mote->riseFraction += mote->rise;
    pos.y -= mote->riseFraction >> 4;
    mote->riseFraction &= 0xf;
    mote->swayAngle += mote->swayStep;
    sway = FX_SinIdx(mote->swayAngle) * mote->swayWidth >> FX16_SHIFT;
    pos.x += sway - mote->sway;
    mote->sway = sway;
    if (pos.y < -8) {
        WeatherTask_RemoveParticle(obj);
        return;
    }
    WeatherTask_SetParticlePos(obj, &pos);
    ClActor_SetAnimFrame(WeatherTask_GetParticleActor(obj), Mote_GetCell(mote));
}

// Adds motes at night, none by day or once the weather fades out: half of them small, three in eight medium, one in
// eight large
static void Mote_Add(WeatherTask *task, int count, HeapID heapId) {
    HarshSunWork *work = WeatherTask_GetWorkBuffer(task);
    int i;

    if (work->ending || !HarshSun_IsNight(task)) {
        return;
    }
    for (i = 0; i < count; i++) {
        WeatherObj *obj = WeatherTask_AddParticle(task, heapId);
        Mote *mote;
        u32 a;
        u32 b;
        u32 kind;
        ClActorPos pos;

        if (obj == NULL) {
            break;
        }
        mote = WeatherTask_GetParticleWork(obj);
        a = GFL_RandomLC(0);
        b = GFL_RandomLC(0);
        mote->frame = 0;
        mote->lifetime = MOTE_LIFE_MIN + a % MOTE_LIFE_RANGE;
        mote->rise = MOTE_RISE_MIN + b % MOTE_RISE_RANGE;
        mote->riseFraction = 0;
        mote->swayAngle = a >> 16;
        mote->swayStep = MOTE_SWAY_STEP_MIN + b % MOTE_SWAY_STEP_RANGE;
        mote->swayWidth = MOTE_SWAY_MIN + (a >> 8) % 2;
        mote->sway = 0;
        kind = (b >> 8) % 8;
        if (kind < 4) {
            mote->size = MOTE_SIZE_SMALL;
        } else if (kind < 7) {
            mote->size = MOTE_SIZE_MEDIUM;
        } else {
            mote->size = MOTE_SIZE_LARGE;
        }
        mote->twinklePeriod = MOTE_TWINKLE_MIN + (b >> 12) % MOTE_TWINKLE_RANGE;
        mote->twinklePhase = (a >> 12) % mote->twinklePeriod;
        pos.x = (a >> 4) % 256;
        pos.y = MOTE_SPAWN_TOP + (b >> 4) % MOTE_SPAWN_HEIGHT;
        WeatherTask_SetParticlePos(obj, &pos);
        ClActor_SetAnimFrame(WeatherTask_GetParticleActor(obj), Mote_GetCell(mote));
    }
}
