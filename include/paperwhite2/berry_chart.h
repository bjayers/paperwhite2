#ifndef PAPERWHITE2_BERRY_CHART_H
#define PAPERWHITE2_BERRY_CHART_H

#include "types.h"
#include "struct_decls.h"

// Paper White 2: the bag's flavour chart (src/paperwhite2/ov142/paperwhite2_berry_chart.c). In the Berries pocket the
// top screen's panel has its icon box on the left (res/graphics/itemmenu/40.nscr, PAPERWHITE2_ITEMMENU_BERRY_FRAME),
// the berry's name above it and its count beside it, and a pentagon chart of the berry's five flavour strengths
// (res/paperwhite2/berry_flavours.json) on the right, with each flavour's name and strength, anti-aliased. The chart's
// window lies over the bag's own name and count windows, whose maps it replaces while it shows
// (docs/paperwhite2/design/ pokemon-interaction.md, The bag's flavour chart)

// The archive member of the Berries pocket's top panel, in place of 23 (ItemMenuDisp_Init,
// ItemMenuDisp_LoadPocketFrame)
#define PAPERWHITE2_ITEMMENU_BERRY_FRAME 40

// Its window and small font, with the bag's windows, and their freeing (ItemMenuDisp_CreateWindows, ItemMenuDisp_Exit)
void PaperWhite2_BerryChart_Create(ItemMenuWork *work);
void PaperWhite2_BerryChart_Free(void);
// Whether an item in a pocket shows the berry layout: a berry, in the Berries pocket
BOOL PaperWhite2_BerryChart_Shows(u32 pocket, u32 item);
// Takes the chart's window off the screen, at the start of ItemMenuDisp_DrawItemInfo, before the bag's windows' maps
void PaperWhite2_BerryChart_Hide(void);
// Draws the name, count and chart of the berry, after the bag's windows' maps, so that its map is on top
void PaperWhite2_BerryChart_Draw(ItemMenuWork *work, u32 item, u32 count);
// Sends the window's text to VRAM once printed (ItemMenuDisp_FlushWindows)
void PaperWhite2_BerryChart_Flush(ItemMenuWork *work);
// The x of the item icon: the berry layout's icon box is 64 pixels left of the original's
s16 PaperWhite2_BerryChart_IconX(ItemMenuWork *work, u32 item, s16 x);

#endif // PAPERWHITE2_BERRY_CHART_H
