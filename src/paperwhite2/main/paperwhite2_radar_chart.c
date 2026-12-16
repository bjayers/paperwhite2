#include "types.h"
#include "gfl/bmp.h"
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

static u32 NextAxis(const RadarChartStyle *style, u32 axis) {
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

static s32 LineValue(const ChartLine *line, s32 x, s32 y) {
    return line->a * x + line->b * y + line->c;
}

static BOOL IsNear(const ChartLine *line, s32 value) {
    return value < line->near && value > -line->near;
}

static void SetLines(ChartLines *lines, const RadarChartStyle *style, const s32 *lengths) {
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
        GetOffset(lines->axes, i, lengths[i], a);
        GetOffset(lines->axes, next, lengths[next], b);
        SetLine(&lines->shape[i], a, b);
    }
}

// The sector a point is in, from each axis's cross product with it (its distance from the axis's line, signed, in
// eighths times 256): between the axis it is clockwise of and the next
static u32 GetSector(const ChartLines *lines, const s32 *crosses) {
    u32 i;

    for (i = 0; i < lines->style->axes; i++) {
        if (crosses[i] >= 0 && crosses[NextAxis(lines->style, i)] < 0) {
            return i;
        }
    }
    return 0;
}

static BOOL IsOnSpoke(const ChartLines *lines, const s32 *crosses, u32 sector, s32 halfWidth) {
    s32 here = crosses[sector];
    s32 next = crosses[NextAxis(lines->style, sector)];

    return (here < halfWidth * 256 && here > -halfWidth * 256) || (next < halfWidth * 256 && next > -halfWidth * 256);
}

// What a point falls on, in eighths from the centre. A spoke is a sector's own axis or the next one's. With near, also
// whether anything that changes is within NEAR_DISTANCE of the point (for a pixel's centre: whether to sample it)
static u32 GetPart(const ChartLines *lines, s32 x, s32 y, BOOL *near) {
    const RadarChartStyle *style = lines->style;
    s32 crosses[RADAR_CHART_MAX_AXES];
    u32 i, sector;
    s32 frame, inset, shape;
    BOOL inShape, onSpoke;

    for (i = 0; i < style->axes; i++) {
        crosses[i] = lines->axes[i][0] * y - lines->axes[i][1] * x;
    }
    sector = GetSector(lines, crosses);
    frame = LineValue(&lines->frame[sector], x, y);
    inset = LineValue(&lines->inset[sector], x, y);
    shape = LineValue(&lines->shape[sector], x, y);
    if (near != NULL) {
        *near = IsOnSpoke(lines, crosses, sector, style->spokeHalfWidth + NEAR_DISTANCE) ||
                IsNear(&lines->frame[sector], frame) || IsNear(&lines->inset[sector], inset) ||
                IsNear(&lines->shape[sector], shape);
    }
    if (frame < 0) {
        return RADAR_PART_BACKGROUND;
    }
    inShape = shape >= 0;
    if (inset < 0) {
        // (the shape covers the border where it reaches it, so it has no light rim)
        return inShape ? RADAR_PART_SHAPE : RADAR_PART_EDGE;
    }
    onSpoke = IsOnSpoke(lines, crosses, sector, style->spokeHalfWidth);
    if (inShape) {
        return onSpoke ? RADAR_PART_SHAPE_SPOKE : RADAR_PART_SHAPE;
    }
    return onSpoke ? RADAR_PART_SPOKE : RADAR_PART_INSIDE;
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
static void SetPixel(GFLBitmap *bitmap, s32 x, s32 y, u32 color) {
    u8 *pixel;
    u32 shift;

    if (x < 0 || y < 0 || x >= bitmap->width || y >= bitmap->height) {
        return;
    }
    pixel = &bitmap->pixels[((y / 8) * (bitmap->width / 8) + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2];
    shift = (x & 1) * 4;
    *pixel = (*pixel & ~(15 << shift)) | (color << shift);
}

void RadarChart_Draw(GFLBitmap *bitmap, const RadarChartStyle *style, const s32 *lengths) {
    s32 reach = style->radius + 1;

    RadarChart_DrawArea(bitmap, style, lengths, -reach, -reach, reach, reach);
}

void RadarChart_DrawArea(GFLBitmap *bitmap, const RadarChartStyle *style, const s32 *lengths, s32 left, s32 top,
                         s32 right, s32 bottom) {
    ChartLines lines;
    u8 counts[RADAR_PART_COUNT];
    s32 reach = style->radius + 1;
    s32 x, y, i, j, dx, dy, part;
    BOOL near;

    SetLines(&lines, style, lengths);
    for (y = top; y <= bottom; y++) {
        for (x = left; x <= right; x++) {
            if (x * x + y * y > (reach + 1) * (reach + 1)) {
                continue;
            }
            // (the pixel's corner, in eighths from the centre, which is a pixel's middle)
            dx = x * RADAR_CHART_SUB - RADAR_CHART_SUB / 2;
            dy = y * RADAR_CHART_SUB - RADAR_CHART_SUB / 2;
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
                    counts[GetPart(&lines, dx + j * SAMPLE_STEP + SAMPLE_STEP / 2,
                                   dy + i * SAMPLE_STEP + SAMPLE_STEP / 2, NULL)]++;
                }
            }
            if (counts[RADAR_PART_BACKGROUND] != SAMPLES * SAMPLES) {
                SetPixel(bitmap, style->centreX + x, style->centreY + y, BlendColor(style, counts));
            }
        }
    }
}
