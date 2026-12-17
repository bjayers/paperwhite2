#include "types.h"
#include "gfl/bmp.h"
#include "gfl/heap.h"
#include "paperwhite2/radar_chart.h"

// Paper White 2: radar charts (include/paperwhite2/radar_chart.h)

// A pixel nearer than this to an edge or a spoke, in eighths, is sampled; any other takes the colour at its centre
#define NEAR_DISTANCE 6
// Samples a pixel each way, and their spacing in eighths
#define SAMPLES 2
#define SAMPLE_STEP (RADAR_CHART_SUB / SAMPLES)

// Each axis's direction, from the top clockwise, as 256 times its unit vector
static const s16 sAxes5[5][2] = {
    { 0, -256 }, { 243, -79 }, { 150, 207 }, { -150, 207 }, { -243, -79 },
};
static const s16 sAxes6[6][2] = {
    { 0, -256 }, { 222, -128 }, { 222, 128 }, { 0, 256 }, { -222, 128 }, { -222, -128 },
};

// A line through two points, as a * x + b * y + c, positive on the centre's side of a sector's outer edge, and the
// value within which a point is nearer than NEAR_DISTANCE to it
typedef struct {
    s32 a;
    s32 b;
    s32 c;
    s32 near;
} ChartLine;

// What a draw works from: the axes, and each sector's outer edges (the sector between axes i and i + 1): the
// polygon's, its border's inner edge and the shape's
typedef struct {
    const RadarChartStyle *style;
    const s16 (*axes)[2];
    ChartLine frame[RADAR_CHART_MAX_AXES];
    ChartLine inset[RADAR_CHART_MAX_AXES];
    ChartLine shape[RADAR_CHART_MAX_AXES];
} ChartLines;

static const s16 (*GetAxes(const RadarChartStyle *style))[2] {
    return style->axes == 6 ? sAxes6 : sAxes5;
}

static inline u32 NextAxis(const RadarChartStyle *style, u32 axis) {
    return axis + 1 == style->axes ? 0 : axis + 1;
}

// A corner, in eighths from the centre
static void GetOffset(const s16 (*axes)[2], u32 axis, s32 length, s32 *corner) {
    corner[0] = axes[axis][0] * length / 256;
    corner[1] = axes[axis][1] * length / 256;
}

void RadarChart_GetCorner(const RadarChartStyle *style, u32 axis, s32 length, s32 *corner) {
    GetOffset(GetAxes(style), axis, length, corner);
    corner[0] += style->centreX * RADAR_CHART_SUB + RADAR_CHART_SUB / 2;
    corner[1] += style->centreY * RADAR_CHART_SUB + RADAR_CHART_SUB / 2;
}

static s32 SquareRoot(s32 value) {
    s32 root = 0;
    s32 bit = 1 << 30;

    while (bit > value) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (value >= root + bit) {
            value -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

static void SetLine(ChartLine *line, const s32 *p, const s32 *q) {
    line->a = p[1] - q[1];
    line->b = q[0] - p[0];
    line->c = -(line->a * p[0] + line->b * p[1]);
    line->near = NEAR_DISTANCE * SquareRoot(line->a * line->a + line->b * line->b);
}

static inline s32 LineValue(const ChartLine *line, s32 x, s32 y) {
    return line->a * x + line->b * y + line->c;
}

static inline BOOL IsNear(const ChartLine *line, s32 value) {
    return value < line->near && value > -line->near;
}

// The polygon's lines and its border's inner edge's
static void SetFixedLines(ChartLines *lines, const RadarChartStyle *style) {
    s32 full = style->radius * RADAR_CHART_SUB;
    s32 a[2], b[2];
    u32 i, next;

    lines->style = style;
    lines->axes = GetAxes(style);
    for (i = 0; i < style->axes; i++) {
        next = NextAxis(style, i);
        GetOffset(lines->axes, i, full, a);
        GetOffset(lines->axes, next, full, b);
        SetLine(&lines->frame[i], a, b);
        GetOffset(lines->axes, i, full - style->edgeInset, a);
        GetOffset(lines->axes, next, full - style->edgeInset, b);
        SetLine(&lines->inset[i], a, b);
    }
}

// The value's shape's lines
static void SetShapeLines(ChartLines *lines, const s32 *lengths) {
    s32 a[2], b[2];
    u32 i, next;

    for (i = 0; i < lines->style->axes; i++) {
        next = NextAxis(lines->style, i);
        GetOffset(lines->axes, i, lengths[i], a);
        GetOffset(lines->axes, next, lengths[next], b);
        SetLine(&lines->shape[i], a, b);
    }
}

// The sector a point is in, from each axis's cross product with it (its distance from the axis's line, signed, in
// eighths times 256): between the axis it is clockwise of and the next
static inline u32 GetSector(const ChartLines *lines, const s32 *crosses) {
    u32 i;

    for (i = 0; i < lines->style->axes; i++) {
        if (crosses[i] >= 0 && crosses[NextAxis(lines->style, i)] < 0) {
            return i;
        }
    }
    return 0;
}

static inline BOOL IsOnSpoke(const ChartLines *lines, const s32 *crosses, u32 sector, s32 halfWidth) {
    s32 here = crosses[sector];
    s32 next = crosses[NextAxis(lines->style, sector)];

    return (here < halfWidth * 256 && here > -halfWidth * 256) || (next < halfWidth * 256 && next > -halfWidth * 256);
}

// The axes' cross products with a point (its distance from each axis's line, signed, in eighths times 256)
static inline void GetCrosses(const ChartLines *lines, s32 x, s32 y, s32 *crosses) {
    u32 i;

    for (i = 0; i < lines->style->axes; i++) {
        crosses[i] = lines->axes[i][0] * y - lines->axes[i][1] * x;
    }
}

// What a point falls on of the parts every value's chart has, in eighths from the centre, in its sector: the
// background, the border, the inside or a spoke (the inside's). With near, also whether one of their edges is within
// NEAR_DISTANCE of the point
static inline u32 GetFixedPart(const ChartLines *lines, const s32 *crosses, u32 sector, s32 x, s32 y, BOOL *near) {
    const RadarChartStyle *style = lines->style;
    s32 frame = LineValue(&lines->frame[sector], x, y);
    s32 inset = LineValue(&lines->inset[sector], x, y);

    if (near != NULL) {
        *near = IsOnSpoke(lines, crosses, sector, style->spokeHalfWidth + NEAR_DISTANCE) ||
                IsNear(&lines->frame[sector], frame) || IsNear(&lines->inset[sector], inset);
    }
    if (frame < 0) {
        return RADAR_PART_BACKGROUND;
    }
    if (inset < 0) {
        return RADAR_PART_EDGE;
    }
    return IsOnSpoke(lines, crosses, sector, style->spokeHalfWidth) ? RADAR_PART_SPOKE : RADAR_PART_INSIDE;
}

// A fixed part with the value's shape over it, or not: the shape covers the border where it reaches it (so it has no
// light rim) and the inside, under the spokes
static inline u32 CoverPart(u32 part, BOOL inShape) {
    if (!inShape || part == RADAR_PART_BACKGROUND) {
        return part;
    }
    return part == RADAR_PART_SPOKE ? RADAR_PART_SHAPE_SPOKE : RADAR_PART_SHAPE;
}

// What a point falls on, in eighths from the centre. A spoke is a sector's own axis or the next one's. With near, also
// whether anything that changes is within NEAR_DISTANCE of the point (for a pixel's centre: whether to sample it)
static u32 GetPart(const ChartLines *lines, s32 x, s32 y, BOOL *near) {
    s32 crosses[RADAR_CHART_MAX_AXES];
    u32 sector, part;
    s32 shape;

    GetCrosses(lines, x, y, crosses);
    sector = GetSector(lines, crosses);
    part = GetFixedPart(lines, crosses, sector, x, y, near);
    shape = LineValue(&lines->shape[sector], x, y);
    if (near != NULL && !*near) {
        *near = IsNear(&lines->shape[sector], shape);
    }
    return CoverPart(part, shape >= 0);
}

// The palette colour nearest to a blend of the parts' colours, weighted by how many samples fell on each
static u32 BlendColor(const RadarChartStyle *style, const u8 *counts) {
    s32 red = 0, green = 0, blue = 0;
    s32 i, dr, dg, db, distance, best, bestDistance;
    u16 color;

    for (i = 0; i < RADAR_PART_COUNT; i++) {
        color = style->palette[style->partColors[i]];
        red += (color & 31) * counts[i];
        green += (color >> 5 & 31) * counts[i];
        blue += (color >> 10 & 31) * counts[i];
    }
    best = style->blendColors[0];
    bestDistance = 0x7fffffff;
    for (i = 0; i < style->blendColorCount; i++) {
        color = style->palette[style->blendColors[i]];
        dr = red - (color & 31) * SAMPLES * SAMPLES;
        dg = green - (color >> 5 & 31) * SAMPLES * SAMPLES;
        db = blue - (color >> 10 & 31) * SAMPLES * SAMPLES;
        distance = dr * dr + dg * dg + db * db;
        if (distance < bestDistance) {
            bestDistance = distance;
            best = style->blendColors[i];
        }
    }
    return best;
}

// A pixel of the 16-colour bitmap, in its tiles
static inline void SetPixel(GFLBitmap *bitmap, s32 x, s32 y, u32 color) {
    u8 *pixel;
    u32 shift;

    if (x < 0 || y < 0 || x >= bitmap->width || y >= bitmap->height) {
        return;
    }
    pixel = &bitmap->pixels[((y / 8) * (bitmap->width / 8) + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2];
    shift = (x & 1) * 4;
    *pixel = (*pixel & ~(15 << shift)) | (color << shift);
}

// Whether a pixel, from the centre's, is within the chart's circle (the polygon and its anti-aliasing)
static inline BOOL IsInReach(s32 reach, s32 x, s32 y) {
    return x * x + y * y <= (reach + 1) * (reach + 1);
}

// A pixel's corner, in eighths from the centre (whose pixel's middle is the centre), and a sample's place from it
#define PIXEL_CORNER(v) ((v) * RADAR_CHART_SUB - RADAR_CHART_SUB / 2)
#define SAMPLE_OFFSET(i) ((i) * SAMPLE_STEP + SAMPLE_STEP / 2)
#define SAMPLE_COUNT (SAMPLES * SAMPLES)

void RadarChart_Draw(GFLBitmap *bitmap, const RadarChartStyle *style, const s32 *lengths) {
    ChartLines lines;
    u8 counts[RADAR_PART_COUNT];
    s32 reach = style->radius + 1;
    s32 x, y, i, j, dx, dy, part;
    BOOL near;

    SetFixedLines(&lines, style);
    SetShapeLines(&lines, lengths);
    for (y = -reach; y <= reach; y++) {
        for (x = -reach; x <= reach; x++) {
            if (!IsInReach(reach, x, y)) {
                continue;
            }
            dx = PIXEL_CORNER(x);
            dy = PIXEL_CORNER(y);
            part = GetPart(&lines, dx + RADAR_CHART_SUB / 2, dy + RADAR_CHART_SUB / 2, &near);
            if (!near) {
                if (part != RADAR_PART_BACKGROUND) {
                    SetPixel(bitmap, style->centreX + x, style->centreY + y, style->partColors[part]);
                }
                continue;
            }
            for (i = 0; i < RADAR_PART_COUNT; i++) {
                counts[i] = 0;
            }
            for (i = 0; i < SAMPLES; i++) {
                for (j = 0; j < SAMPLES; j++) {
                    counts[GetPart(&lines, dx + SAMPLE_OFFSET(j), dy + SAMPLE_OFFSET(i), NULL)]++;
                }
            }
            if (counts[RADAR_PART_BACKGROUND] != SAMPLE_COUNT) {
                SetPixel(bitmap, style->centreX + x, style->centreY + y, BlendColor(style, counts));
            }
        }
    }
}

// ------------------------------------------------------------------------------------------------ The cache

// A pixel's byte in the cache: its sector, its fixed part (a RADAR_PART_*), whether a fixed edge or spoke is near it
// (its record is then the cache's next), and whether it is outside the chart's circle; a near pixel past the records'
// room has both (its samples are found whole each time)
#define CACHE_SECTOR 0x07
#define CACHE_PART_SHIFT 3
#define CACHE_PART 0x38
#define CACHE_NEAR 0x40
#define CACHE_OUTSIDE 0x80
#define CACHE_UNSAMPLED (CACHE_NEAR | CACHE_OUTSIDE)

// A near pixel's record: each sample's byte (its sector and fixed part), the pixel's colours with all its samples off
// the shape and all on it (where its samples are in its sector and the shape's edge isn't near, which is most of them),
// and whether its samples are all in its sector
enum {
    RECORD_COLOUR_OFF = SAMPLE_COUNT,
    RECORD_COLOUR_ON,
    RECORD_ONE_SECTOR,
    RECORD_SIZE,
};

// The near pixels the cache keeps records of, at most: the border's two edges and the spokes have 840 at the C-Gear
// berry page's radius of 32 (5 axes)
#define CACHE_SAMPLED_MAX 1024
// The colours of 4 samples' parts, by the parts in order (each a RADAR_PART_*): found once each, 0 before
#define BLEND_KEYS (RADAR_PART_COUNT * RADAR_PART_COUNT * RADAR_PART_COUNT * RADAR_PART_COUNT)

struct RadarChartCache {
    RadarChartStyle style;
    ChartLines lines;
    s16 reach;
    s16 size;
    // The next row to find, from -reach, and the pixels with a record so far
    s16 nextRow;
    u16 sampledCount;
    // A byte a pixel of the chart's square, each row's first record, and the records
    u8 *pixels;
    u16 *rowSampled;
    u8 *records;
    u8 blends[BLEND_KEYS];
};

RadarChartCache *RadarChart_CreateCache(const RadarChartStyle *style, HeapID heapId) {
    RadarChartCache *cache =
        GFL_HeapAllocate(heapId, sizeof(RadarChartCache), TRUE, "paperwhite2_radar_chart.c", __LINE__);

    cache->style = *style;
    cache->reach = style->radius + 1;
    cache->size = cache->reach * 2 + 1;
    cache->nextRow = -cache->reach;
    cache->pixels = GFL_HeapAllocate(heapId, cache->size * cache->size, FALSE, "paperwhite2_radar_chart.c", __LINE__);
    cache->rowSampled =
        GFL_HeapAllocate(heapId, cache->size * sizeof(u16), FALSE, "paperwhite2_radar_chart.c", __LINE__);
    cache->records =
        GFL_HeapAllocate(heapId, CACHE_SAMPLED_MAX * RECORD_SIZE, FALSE, "paperwhite2_radar_chart.c", __LINE__);
    SetFixedLines(&cache->lines, &cache->style);
    return cache;
}

void RadarChart_FreeCache(RadarChartCache *cache) {
    GFL_HeapFree(cache->records);
    GFL_HeapFree(cache->rowSampled);
    GFL_HeapFree(cache->pixels);
    GFL_HeapFree(cache);
}

// The colour of 4 samples' parts (in any order; parts is sorted), found once for each set of parts: from their counts,
// as RadarChart_Draw's; 0 where all are the background
static u32 BlendCached(RadarChartCache *cache, u8 *parts) {
    u8 counts[RADAR_PART_COUNT];
    u32 i, j, key;
    u8 part;

    // (in order, so that the same parts in any places are one key)
    for (i = 1; i < SAMPLE_COUNT; i++) {
        part = parts[i];
        for (j = i; j > 0 && parts[j - 1] > part; j--) {
            parts[j] = parts[j - 1];
        }
        parts[j] = part;
    }
    // (the background is the lowest part)
    if (parts[SAMPLE_COUNT - 1] == RADAR_PART_BACKGROUND) {
        return 0;
    }
    key = ((parts[0] * RADAR_PART_COUNT + parts[1]) * RADAR_PART_COUNT + parts[2]) * RADAR_PART_COUNT + parts[3];
    // (a blend is never index 0, the bitmap's clear one)
    if (cache->blends[key] == 0) {
        for (i = 0; i < RADAR_PART_COUNT; i++) {
            counts[i] = 0;
        }
        for (i = 0; i < SAMPLE_COUNT; i++) {
            counts[parts[i]]++;
        }
        cache->blends[key] = BlendColor(&cache->style, counts);
    }
    return cache->blends[key];
}

// A point's sector and fixed part as the cache keeps them; with near, whether a fixed edge is near it
static u32 GetCacheByte(const ChartLines *lines, s32 x, s32 y, BOOL *near) {
    s32 crosses[RADAR_CHART_MAX_AXES];
    u32 sector;

    GetCrosses(lines, x, y, crosses);
    sector = GetSector(lines, crosses);
    return sector | GetFixedPart(lines, crosses, sector, x, y, near) << CACHE_PART_SHIFT;
}

// A near pixel's colour with all its samples off the shape or all on it
static u32 GetRecordColour(RadarChartCache *cache, const u8 *record, BOOL inShape) {
    u8 parts[SAMPLE_COUNT];
    u32 i;

    for (i = 0; i < SAMPLE_COUNT; i++) {
        parts[i] = CoverPart((record[i] & CACHE_PART) >> CACHE_PART_SHIFT, inShape);
    }
    return BlendCached(cache, parts);
}

// A pixel's byte, and its record where a fixed edge is near it, found whole
static void FillPixel(RadarChartCache *cache, u8 *pixel, s32 x, s32 y) {
    s32 dx = PIXEL_CORNER(x);
    s32 dy = PIXEL_CORNER(y);
    u8 *record;
    s32 i, j;
    BOOL near;

    if (!IsInReach(cache->reach, x, y)) {
        *pixel = CACHE_OUTSIDE;
        return;
    }
    *pixel = GetCacheByte(&cache->lines, dx + RADAR_CHART_SUB / 2, dy + RADAR_CHART_SUB / 2, &near);
    if (!near) {
        return;
    }
    if (cache->sampledCount == CACHE_SAMPLED_MAX) {
        *pixel = CACHE_UNSAMPLED;
        return;
    }
    record = &cache->records[cache->sampledCount++ * RECORD_SIZE];
    record[RECORD_ONE_SECTOR] = TRUE;
    for (i = 0; i < SAMPLES; i++) {
        for (j = 0; j < SAMPLES; j++) {
            record[i * SAMPLES + j] = GetCacheByte(&cache->lines, dx + SAMPLE_OFFSET(j), dy + SAMPLE_OFFSET(i), NULL);
            if ((record[i * SAMPLES + j] & CACHE_SECTOR) != (*pixel & CACHE_SECTOR)) {
                record[RECORD_ONE_SECTOR] = FALSE;
            }
        }
    }
    record[RECORD_COLOUR_OFF] = GetRecordColour(cache, record, FALSE);
    record[RECORD_COLOUR_ON] = GetRecordColour(cache, record, TRUE);
    *pixel |= CACHE_NEAR;
}

// A pixel's or a sample's byte for the point mirrored about the upright axis: the polygon is symmetric about it, so the
// point's part is the same, in the mirror sector
static u32 MirrorByte(const RadarChartCache *cache, u32 info) {
    return (info & ~CACHE_SECTOR) | (cache->style.axes - 1 - (info & CACHE_SECTOR));
}

BOOL RadarChart_FillCache(RadarChartCache *cache, u32 rows) {
    s32 reach = cache->reach;
    s32 x, y, i, j;
    u8 *row;
    const u8 *from;
    u8 *to;
    u32 info, mirrored;

    for (y = cache->nextRow; y <= reach && rows != 0; y++, rows--) {
        cache->rowSampled[y + reach] = cache->sampledCount;
        row = &cache->pixels[(y + reach) * cache->size + reach];
        // The left half and the middle column, found whole
        for (x = -reach; x < 0; x++) {
            FillPixel(cache, &row[x], x, y);
        }
        mirrored = cache->sampledCount;
        FillPixel(cache, &row[0], 0, y);
        // The right half, the left's mirror image: each pixel in the mirror sector, its samples the other column's (the
        // left's records from the last back), its colours the same
        for (x = 1; x <= reach; x++) {
            info = row[-x];
            if (info == CACHE_OUTSIDE || info == CACHE_UNSAMPLED) {
                row[x] = info;
                continue;
            }
            row[x] = MirrorByte(cache, info);
            if (!(info & CACHE_NEAR)) {
                continue;
            }
            mirrored--;
            if (cache->sampledCount == CACHE_SAMPLED_MAX) {
                row[x] = CACHE_UNSAMPLED;
                continue;
            }
            from = &cache->records[mirrored * RECORD_SIZE];
            to = &cache->records[cache->sampledCount++ * RECORD_SIZE];
            for (i = 0; i < SAMPLES; i++) {
                for (j = 0; j < SAMPLES; j++) {
                    to[i * SAMPLES + j] = MirrorByte(cache, from[i * SAMPLES + SAMPLES - 1 - j]);
                }
            }
            to[RECORD_COLOUR_OFF] = from[RECORD_COLOUR_OFF];
            to[RECORD_COLOUR_ON] = from[RECORD_COLOUR_ON];
            to[RECORD_ONE_SECTOR] = from[RECORD_ONE_SECTOR];
        }
    }
    cache->nextRow = y;
    return y > reach;
}

void RadarChart_DrawCached(GFLBitmap *bitmap, RadarChartCache *cache, const s32 *lengths, s32 left, s32 top, s32 right,
                           s32 bottom) {
    const RadarChartStyle *style = &cache->style;
    ChartLines *lines = &cache->lines;
    s32 reach = cache->reach;
    u8 parts[SAMPLE_COUNT];
    const u8 *pixel;
    const u8 *record;
    const ChartLine *shape;
    s32 x, y, i, j, dx, dy, value;
    u32 color, info, sample, inShape;

    SetShapeLines(lines, lengths);
    for (y = top; y <= bottom; y++) {
        pixel = &cache->pixels[(y + reach) * cache->size];
        record = &cache->records[cache->rowSampled[y + reach] * RECORD_SIZE];
        for (x = -reach; x <= right; x++, pixel++) {
            info = *pixel;
            if (x < left || info == CACHE_OUTSIDE) {
                if ((info & CACHE_UNSAMPLED) == CACHE_NEAR) {
                    record += RECORD_SIZE;
                }
                continue;
            }
            dx = PIXEL_CORNER(x);
            dy = PIXEL_CORNER(y);
            shape = &lines->shape[info & CACHE_SECTOR];
            value = LineValue(shape, dx + RADAR_CHART_SUB / 2, dy + RADAR_CHART_SUB / 2);
            if ((info & CACHE_UNSAMPLED) != CACHE_NEAR) {
                // No fixed edge near: its part's colour, under the shape or not, where the shape's edge isn't near
                // either (the shape never reaches past the polygon)
                if (info != CACHE_UNSAMPLED && (info & CACHE_PART) >> CACHE_PART_SHIFT == RADAR_PART_BACKGROUND) {
                    continue;
                }
                if (info != CACHE_UNSAMPLED && !IsNear(shape, value)) {
                    SetPixel(bitmap, style->centreX + x, style->centreY + y,
                             style->partColors[CoverPart((info & CACHE_PART) >> CACHE_PART_SHIFT, value >= 0)]);
                    continue;
                }
            } else {
                // A fixed edge near: its colour off or on the shape, where its samples are all on one side of it
                if (record[RECORD_ONE_SECTOR] && !IsNear(shape, value)) {
                    color = record[value >= 0 ? RECORD_COLOUR_ON : RECORD_COLOUR_OFF];
                    record += RECORD_SIZE;
                    if (color != 0) {
                        SetPixel(bitmap, style->centreX + x, style->centreY + y, color);
                    }
                    continue;
                }
            }
            // Sampled: each sample's fixed part (the pixel's where no fixed edge is near it), under the shape or not;
            // a pixel with a record whose samples are all off the shape or all on it has its colour
            inShape = 0;
            for (i = 0; i < SAMPLES; i++) {
                for (j = 0; j < SAMPLES; j++) {
                    if (info == CACHE_UNSAMPLED) {
                        parts[i * SAMPLES + j] = GetPart(lines, dx + SAMPLE_OFFSET(j), dy + SAMPLE_OFFSET(i), NULL);
                        continue;
                    }
                    sample = (info & CACHE_NEAR) ? record[i * SAMPLES + j] : info;
                    value =
                        LineValue(&lines->shape[sample & CACHE_SECTOR], dx + SAMPLE_OFFSET(j), dy + SAMPLE_OFFSET(i));
                    parts[i * SAMPLES + j] = CoverPart((sample & CACHE_PART) >> CACHE_PART_SHIFT, value >= 0);
                    inShape += value >= 0;
                }
            }
            if ((info & CACHE_UNSAMPLED) != CACHE_NEAR) {
                color = BlendCached(cache, parts);
            } else if (inShape == 0 || inShape == SAMPLE_COUNT) {
                color = record[inShape != 0 ? RECORD_COLOUR_ON : RECORD_COLOUR_OFF];
            } else {
                color = BlendCached(cache, parts);
            }
            if ((info & CACHE_UNSAMPLED) == CACHE_NEAR) {
                record += RECORD_SIZE;
            }
            if (color != 0) {
                SetPixel(bitmap, style->centreX + x, style->centreY + y, color);
            }
        }
    }
}
