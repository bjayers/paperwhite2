#ifndef PAPERWHITE2_CGEAR_FOCUS_H
#define PAPERWHITE2_CGEAR_FOCUS_H

#include "types.h"
#include "struct_decls.h"

// Paper White 2: the C-Gear's X focus (docs/paperwhite2/plugins.md, C-Gear, "The X focus"). On the C-Gear's pages X
// focuses the touch screen instead of opening the field menu: the field pauses, its top screen darkens and shows the
// menu's arrow bar as the field menu does (FieldSubscreen_LoadBackdrop), and the page takes the keys: the D-pad moves a
// highlight between its controls, A presses the highlighted one as a touch would, B goes back one level (at the top it
// ends the focus), START goes to Home (on Home it saves), L and R change tabs, and X ends the focus from anywhere.
// Touches keep working. The event is in src/paperwhite2/ov012/paperwhite2_cgear_focus.c (overlay 12, loaded while the
// field and its applications run); the field's touch screen keeps whether the page is focused
// (FieldSubscreen_IsCGearFocused), which the pages read in their updates

// The event that focuses the C-Gear, from the field's X (src/ov036/fieldmap_event.c), where the field menu's would
// start. While focused, an event the page starts (an application, a save) ends the focus and runs; if it ends as a
// cancelled application does (the field menu's return to its menu: the app closed with B, a save not made), the
// C-Gear is focused again
GameEvent *PaperWhite2_EventCGearFocus_Create(GameSystem *gsys, Field *field);

// A control a page can highlight: its middle on the touch screen, and whether it can take the highlight now
typedef struct {
    s16 x;
    s16 y;
    BOOL enabled;
} CGearFocusPoint;

// The enabled control nearest to points[from] in the direction (DIR_UP, DIR_DOWN, DIR_LEFT or DIR_RIGHT,
// constants/directions.h), by the middles: of those within 45 degrees of the direction the nearest (the distance along
// it plus the distance across it), else the nearest of those further off it; -1 if no enabled control is that way
int PaperWhite2_CGearFocus_FindNearest(const CGearFocusPoint *points, int count, int from, u32 dir);

// The direction of the D-pad key typed this frame (with the keys' repeat), or -1
int PaperWhite2_CGearFocus_GetDirection(void);

// The highlight each page last had (its own index of its controls), kept while the field closes for an application,
// so that the focus comes back to it
u32 PaperWhite2_CGearFocus_GetHighlight(u32 page);
void PaperWhite2_CGearFocus_SetHighlight(u32 page, u32 control);

// Notes that an application the C-Gear opened ended as a cancelled one does (paperwhite2_cgear_event.c), so that the
// focus that opened it comes back
void PaperWhite2_CGearFocus_NoteAppCancelled(void);

// Keeps the top screen dimmed through the event the page starts now: saving (Home's save button or START), which dims
// it as the focus does. The focus's end leaves the dimming, and saving's No leaves it for the focus that comes back,
// so the top screen stays dark throughout (2026-12-07: it brightened for the save button's animation, 26 frames, and
// for 5 frames after No)
void PaperWhite2_CGearFocus_KeepBackdrop(void);
// Whether the focus keeps the dimming for the event it started (PaperWhite2_CGearFocus_KeepBackdrop)
BOOL PaperWhite2_CGearFocus_KeepsBackdrop(void);

#endif // PAPERWHITE2_CGEAR_FOCUS_H
