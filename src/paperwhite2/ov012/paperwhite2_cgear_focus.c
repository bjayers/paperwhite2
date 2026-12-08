#include "types.h"
#include "constants/directions.h"
#include "constants/sound.h"
#include "field/field.h"
#include "field/field_actor.h"
#include "field/subscreen.h"
#include "gfl/key.h"
#include "gfl/sound.h"
#include "paperwhite2/cgear_bars.h"
#include "paperwhite2/cgear_focus.h"
#include "system/game_event.h"
#include "system/game_system.h"

// Paper White 2: the C-Gear's X focus. See include/paperwhite2/cgear_focus.h

// The focus event's steps: focus once the touch screen is ready, run while focused, and run an event the page started
enum {
    FOCUS_START,
    FOCUS_RUN,
    FOCUS_APP,
};

typedef struct {
    GameSystem *gsys;
} CGearFocusEvent;

// What a control more than 45 degrees off the direction adds to its distance, more than any distance on the screen
#define FOCUS_OFF_LINE 0x400

// Each page's last highlight, for the next focus
static u8 sHighlights[CGEAR_PAGE_COUNT];
// Whether the application the focus last opened ended as a cancelled one
static u8 sAppCancelled;
// Whether the event the focus started keeps the top screen dimmed (PaperWhite2_CGearFocus_KeepBackdrop)
static u8 sKeepBackdrop;

// Undoes the focus: the page lets go of the keys (focus, CGEAR_FOCUS_*), the top screen as the field menu leaves it
// when cancelled (FieldMenu_RestoreSubscreenOnCancel) unless the event started keeps it dimmed, and the actors move
// again
static void CGearFocus_End(Field *field, u32 focus) {
    FieldSubscreen *subscreen = Field_GetSubscreen(field);

    FieldSubscreen_SetCGearFocus(subscreen, focus);
    if (!sKeepBackdrop) {
        FieldSubscreen_ResumeField(subscreen, Field_GetHeapID(field));
    }
    EnableAllActorsMovement(Field_GetActorSystem(field));
}

static GameEventReturnCode CGearFocus_Main(GameEvent *event, u32 *state, void *data) {
    CGearFocusEvent *work = data;
    Field *field = GSYS_GetField(work->gsys);
    FieldSubscreen *subscreen;
    GameEvent *next;

    if (field == NULL) {
        return GAMEEVENT_DONE;
    }
    subscreen = Field_GetSubscreen(field);
    switch (*state) {
    case FOCUS_START:
        if (!FieldSubscreen_IsReady(subscreen)) {
            break;
        }
        if (FieldSubscreen_GetScreenID(subscreen) != FLD_SUBSCREEN_ID_DEFAULT) {
            return GAMEEVENT_DONE;
        }
        // As the field menu opens: the actors stop, the top screen darkens and shows the arrow bar
        DisableAllActorsMovement(Field_GetActorSystem(field));
        FieldSubscreen_LoadBackdrop(subscreen, Field_GetHeapID(field));
        FieldSubscreen_SetCGearFocus(subscreen, CGEAR_FOCUS_ON);
        GFL_SndSEPlay(SEQ_SE_OPEN1);
        *state = FOCUS_RUN;
        break;
    case FOCUS_RUN:
        // X ends the focus from anywhere; B at the page's top level ends it in the page (FieldSubscreen_SetCGearFocus);
        // a screen other than the C-Gear's ends it too. The field's next check for events is the next frame's, so
        // this X doesn't focus it again
        if ((GCTX_HIDGetPressedKeys() & PAD_BUTTON_X) || !FieldSubscreen_IsCGearFocused(subscreen) ||
            (FieldSubscreen_IsReady(subscreen) && FieldSubscreen_GetScreenID(subscreen) != FLD_SUBSCREEN_ID_DEFAULT)) {
            CGearFocus_End(field, CGEAR_FOCUS_ENDING);
            GFL_SndSEPlay(SEQ_SE_CLOSE1);
            return GAMEEVENT_DONE;
        }
        // What the page started (a touch or A): the field as a touch leaves it, then the event
        next = FieldSubscreen_CheckGameEvents(subscreen, TRUE);
        if (next != NULL) {
            CGearFocus_End(field, CGEAR_FOCUS_NONE);
            sAppCancelled = FALSE;
            GameEvent_ChainNext(event, next);
            *state = FOCUS_APP;
        }
        break;
    case FOCUS_APP:
        // Back from the event: an application closed as the field menu's return to its menu would be, back to the
        // focus
        sKeepBackdrop = FALSE;
        if (!sAppCancelled) {
            return GAMEEVENT_DONE;
        }
        *state = FOCUS_START;
        break;
    }
    return GAMEEVENT_CONTINUE;
}

GameEvent *PaperWhite2_EventCGearFocus_Create(GameSystem *gsys, Field *field) {
    GameEvent *event = GameEvent_Create(gsys, NULL, CGearFocus_Main, sizeof(CGearFocusEvent));
    CGearFocusEvent *work = GameEvent_GetData(event);

    work->gsys = gsys;
    return event;
}

int PaperWhite2_CGearFocus_FindNearest(const CGearFocusPoint *points, int count, int from, u32 dir) {
    int best = -1;
    int bestScore = 0;
    int i;

    for (i = 0; i < count; i++) {
        int along;
        int across;
        int score;

        if (i == from || !points[i].enabled) {
            continue;
        }
        if (dir == DIR_UP || dir == DIR_DOWN) {
            along = points[i].y - points[from].y;
            across = points[i].x - points[from].x;
        } else {
            along = points[i].x - points[from].x;
            across = points[i].y - points[from].y;
        }
        if (dir == DIR_UP || dir == DIR_LEFT) {
            along = -along;
        }
        if (along <= 0) {
            continue;
        }
        if (across < 0) {
            across = -across;
        }
        // Within 45 degrees of the direction first, then the nearest
        score = along + across;
        if (across > along) {
            score += FOCUS_OFF_LINE;
        }
        if (best < 0 || score < bestScore) {
            best = i;
            bestScore = score;
        }
    }
    return best;
}

int PaperWhite2_CGearFocus_GetDirection(void) {
    u32 keys = GCTX_HIDGetTypedKeys();

    if (keys & PAD_KEY_UP) {
        return DIR_UP;
    }
    if (keys & PAD_KEY_DOWN) {
        return DIR_DOWN;
    }
    if (keys & PAD_KEY_LEFT) {
        return DIR_LEFT;
    }
    if (keys & PAD_KEY_RIGHT) {
        return DIR_RIGHT;
    }
    return -1;
}

u32 PaperWhite2_CGearFocus_GetHighlight(u32 page) {
    return sHighlights[page];
}

void PaperWhite2_CGearFocus_SetHighlight(u32 page, u32 control) {
    sHighlights[page] = control;
}

void PaperWhite2_CGearFocus_NoteAppCancelled(void) {
    sAppCancelled = TRUE;
}

void PaperWhite2_CGearFocus_KeepBackdrop(void) {
    sKeepBackdrop = TRUE;
}

BOOL PaperWhite2_CGearFocus_KeepsBackdrop(void) {
    return sKeepBackdrop;
}
