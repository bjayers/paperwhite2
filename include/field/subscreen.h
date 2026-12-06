#ifndef POKEBW2_FIELD_SUBSCREEN_H
#define POKEBW2_FIELD_SUBSCREEN_H

#include "types.h"
#include "gfl/heap.h"
#include "struct_decls.h"

// The field touch screen's screens, swan's FieldSubscreenID
enum FieldSubscreenID {
    FLD_SUBSCREEN_ID_DEFAULT,
    FLD_SUBSCREEN_ID_FIELD_MENU,
    FLD_SUBSCREEN_ID_UNION_ROOM_STANDBY,
    FLD_SUBSCREEN_ID_BLANK_STANDBY,
    FLD_SUBSCREEN_ID_ENTRALINK,
    FLD_SUBSCREEN_ID_BLANK_STANDBY_2,
    FLD_SUBSCREEN_ID_DOWSING,
    FLD_SUBSCREEN_ID_SAVE_REPORT,
    FLD_SUBSCREEN_ID_CGEAR_WELCOME,
    FLD_SUBSCREEN_ID_CGEAR_POWEROFF,
    FLD_SUBSCREEN_ID_FUNFEST,
    FLD_SUBSCREEN_ID_PWT,
    // inf_dungeon_retire.c's menu for leaving the dungeon, which swan calls FLD_SUBSCREEN_ID_12
    FLD_SUBSCREEN_ID_INF_DUNGEON_RETIRE,
    FLD_SUBSCREEN_ID_MAX,
};

void FieldSubscreen_ReqChange(FieldSubscreen *subscreen, u32 mode);
// Changes the subscreen, calling the callback with work once it has changed
void FieldSubscreen_ReqChangeEx(FieldSubscreen *subscreen, u32 mode, void (*callback)(void *work), void *work);
u32 FieldSubscreen_GetIDForChange(FieldSubscreen *subscreen, u32 param);
u32 FieldSubscreen_GetScreenID(FieldSubscreen *subscreen);
u32 FieldSubscreen_GetReturnSubscreen(FieldSubscreen *subscreen);
// FieldSubscreen_SaveReturnSubscreen with FLD_SUBSCREEN_ID_DEFAULT
void FieldSubscreen_ResetReturnSubscreen(FieldSubscreen *subscreen);
void FieldSubscreen_SetMenuSelectedButton(FieldSubscreen *subscreen, u32 param);
BOOL FieldSubscreen_IsReady(FieldSubscreen *subscreen);
void FieldSubscreen_ResumeField(FieldSubscreen *subscreen, HeapID heapId);
// Sets the subscreen to change to once the field menu closes
void FieldSubscreen_SaveReturnSubscreen(FieldSubscreen *subscreen, u32 screenId);
void FieldSubscreen_LoadBackdrop(FieldSubscreen *subscreen, HeapID heapId);
// The report subscreen's save and its bar, through report.h's functions
BOOL FieldSubscreen_Report_IsReady(FieldSubscreen *subscreen);
void FieldSubscreen_Report_InitSave(FieldSubscreen *subscreen);
void FieldSubscreen_Report_StartBar(FieldSubscreen *subscreen);
BOOL FieldSubscreen_Report_IsBarFull(FieldSubscreen *subscreen);
void FieldSubscreen_Report_StopBar(FieldSubscreen *subscreen);
BOOL FieldSubscreen_Report_IsLargeSave(FieldSubscreen *subscreen);
u32 FieldSubscreen_GetMenuSelectedButton(FieldSubscreen *subscreen);
// heapId is a u32, not a HeapID: the original keeps the whole word and only truncates it to 16 bits where it passes it
// to GFL_HeapAllocate and stores it
FieldSubscreen *FieldSubscreen_Create(u32 heapId, Field *field, u32 mode);
u8 FieldSubscreen_Free(FieldSubscreen *subscreen);
void FieldSubscreen_Update(FieldSubscreen *subscreen);
void FieldSubscreen_UpdateAltFrame(FieldSubscreen *subscreen);
// The current screen's event, or NULL, while no change is under way
GameEvent *FieldSubscreen_CheckGameEvents(FieldSubscreen *subscreen, BOOL enabled);
// The C-Gear while it is the current screen, or NULL
CGearSw *FieldSubscreen_GetCGear(FieldSubscreen *subscreen);
#ifdef PAPERWHITE2
// Paper White 2: changes the C-Gear's page (paperwhite2/cgear_pages.h) without a wipe, in the next update: the page
// shown has put up the loading screen, which the page that ends leaves on the screen and the next one replaces.
// Anything that forces another screen changes to it as FieldSubscreen_ReqChange does
void FieldSubscreen_ChangeCGearPage(FieldSubscreen *subscreen);
// Whether the C-Gear's page that ends or starts now does so in such a change
BOOL FieldSubscreen_IsCGearPageChange(FieldSubscreen *subscreen);
// Paper White 2: the C-Gear's X focus (paperwhite2/cgear_focus.h): none, focused (the page takes the keys and stays lit
// while the focus's event runs), or ending (the page lets go of the keys but stays lit until the event has ended, so
// that it doesn't darken for a frame). The focus's event sets it; a page sets CGEAR_FOCUS_ENDING when B ends the focus
enum {
    CGEAR_FOCUS_NONE,
    CGEAR_FOCUS_ON,
    CGEAR_FOCUS_ENDING,
};
BOOL FieldSubscreen_IsCGearFocused(FieldSubscreen *subscreen);
void FieldSubscreen_SetCGearFocus(FieldSubscreen *subscreen, u32 focus);
#endif

#endif // POKEBW2_FIELD_SUBSCREEN_H
