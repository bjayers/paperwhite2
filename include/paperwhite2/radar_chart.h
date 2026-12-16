#ifndef PAPERWHITE2_RADAR_CHART_H
#define PAPERWHITE2_RADAR_CHART_H

#include "types.h"
#include "gfl/bmp.h"

// Paper White 2: radar charts drawn into a 16-colour bitmap (src/paperwhite2/main/paperwhite2_radar_chart.c), in ARM9
// main for every screen that shows one: the bag's berry flavours (5 axes, paperwhite2_berry_chart.c), the C-Gear's
// berry page (paperwhite2_cgear_berry_page.c) and later the summary's stats (6). A regular polygon, its first axis
// straight up and the rest clockwise, with a light inside, a border, a value's shape over them and the spokes over
// both, anti-aliased: pixels within about a pixel of an edge or a spoke are sampled 2x2 (in eighths of a pixel, by each
// sample's sector between two axes and that sector's three edges) and take the palette colour nearest their blend

// The most axes a chart has
#define RADAR_CHART_MAX_AXES 6
// Lengths and corners are in eighths of a pixel
#define RADAR_CHART_SUB 8

// What a sample falls on: the background (blended into, never drawn alone), the border, the inside, the value's shape,
// and the spokes over the inside and over the shape
enum {
    RADAR_PART_BACKGROUND,
    RADAR_PART_EDGE,
    RADAR_PART_INSIDE,
    RADAR_PART_SHAPE,
    RADAR_PART_SPOKE,
    RADAR_PART_SHAPE_SPOKE,
    RADAR_PART_COUNT,
};

typedef struct {
    // 5 or 6
    u8 axes;
    // The centre's pixel in the bitmap, and the polygon's radius in pixels
    s16 centreX;
    s16 centreY;
    u8 radius;
    // The border's width off the corners' radius, in eighths (a pixel over cos(180 / axes degrees): 10 for 5 axes,
    // 9 for 6), and half a spoke's width, in eighths
    u8 edgeInset;
    u8 spokeHalfWidth;
    // Each part's palette index, and the indices a blend may take
    const u8 *partColors;
    const u8 *blendColors;
    u8 blendColorCount;
    // The 16 colours of the bitmap's palette row, for the blends (the palette RAM, so that a screen's colours by the
    // player's sex follow)
    const u16 *palette;
} RadarChartStyle;

// An axis's corner at a length (in eighths), in eighths of a pixel in the bitmap: for labels
void RadarChart_GetCorner(const RadarChartStyle *style, u32 axis, s32 length, s32 *corner);
// Draws the chart over the bitmap's pixels, each axis's shape corner at its length (in eighths, the radius's at most)
void RadarChart_Draw(GFLBitmap *bitmap, const RadarChartStyle *style, const s32 *lengths);
// The same for the pixels of a rectangle, from left, top to right, bottom (inclusive, from the centre's pixel; the
// chart is within radius + 1 each way): a chart drawn over several frames, or over a copy of another (the C-Gear's
// berry page draws each berry's shape over the chart drawn once without one)
void RadarChart_DrawArea(GFLBitmap *bitmap, const RadarChartStyle *style, const s32 *lengths, s32 left, s32 top,
                         s32 right, s32 bottom);

#endif // PAPERWHITE2_RADAR_CHART_H
