#ifndef PAPERWHITE2_SCREEN_SHADOW_H
#define PAPERWHITE2_SCREEN_SHADOW_H

#include "types.h"

// Paper White 2: a soft shadow over the field's 3D, behind the top screen's 2D (src/paperwhite2/ov036/
// paperwhite2_screen_shadow.c): an ellipse that fades out to its edge, drawn as the season switcher's banner shadow is
// (paperwhite2_season_preview.c), for the interaction menu's lists. One at a time; Show replaces it

// The shadow about a pixel of the screen, with these radii (each at most SCREEN_SHADOW_MAX_RADIUS)
#define SCREEN_SHADOW_MAX_RADIUS 64

void PaperWhite2_ScreenShadow_Show(s32 x, s32 y, u32 radiusX, u32 radiusY);
void PaperWhite2_ScreenShadow_Hide(void);
// The field's VBlank task (FldActSys_AsyncMatLoadTCBFunc): sends a texture that Show made, which is drawn from then on
void PaperWhite2_ScreenShadow_VBlank(void);
// The field's 3D draw (FieldRenderPhase2_Fieldmap), after the rest
void PaperWhite2_ScreenShadow_Draw(void);

#endif // PAPERWHITE2_SCREEN_SHADOW_H
