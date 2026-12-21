#include "types.h"
#include "app/cg_help.h"
#include "constants/arc.h"
#include "constants/sound.h"
#include "field/c_gear_sw.h"
#include "field/event_cgear_shutdown.h"
#include "field/event_comm_tvt.h"
#include "field/event_gsync.h"
#include "field/event_irc.h"
#include "field/event_research_radar.h"
#include "field/field.h"
#include "field/field_menu.h"
#include "field/field_sound.h"
#include "field/intrude_work.h"
#include "gfl/arc.h"
#include "gfl/arc_util.h"
#include "gfl/bg_sys.h"
#include "gfl/clact.h"
#include "gfl/graphics.h"
#include "gfl/gx_layers.h"
#include "gfl/heap.h"
#include "gfl/net.h"
#include "gfl/overlay.h"
#include "gfl/sound.h"
#include "gfl/std.h"
#include "gfl/tcb.h"
#include "gfl/tcbl.h"
#include "gfl/touchpanel.h"
#include "gfl/ui.h"
#include "nitro/fx.h"
#include "nitro/gx.h"
#include "nitro/hw.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nitro/rtc.h"
#include "nnsys/g2d.h"
#include "save/c_gear_savedata.h"
#include "save/cgear_picture_save.h"
#include "save/player_info.h"
#include "save/save_control.h"
#include "system/game_beacon.h"
#include "system/game_data.h"
#include "system/game_event.h"
#include "system/game_system.h"
#include "system/palanm.h"
#include "system/wipe.h"
#ifdef PAPERWHITE2
// Home's copy of the bars (src/paperwhite2/ov079/paperwhite2_cgear_home_bars.c), named before any header includes
// paperwhite2/cgear_bars.h
#define CGEAR_BARS_HOME
#include "constants/directions.h"
#include "field/app_call.h"
#include "field/field_msgbg.h"
#include "field/subscreen.h"
#include "gfl/key.h"
#include "gfl/rtc_cache.h"
#include "paperwhite2/cgear_bars.h"
#include "paperwhite2/cgear_berry.h"
#include "paperwhite2/cgear_event.h"
#include "paperwhite2/cgear_focus.h"
#include "paperwhite2/cgear_pages.h"
#endif

// The C-Gear, the field's touch screen while it is on, named after the ROM's "c_gear_sw.c" ("sw" is probably swan,
// Black 2 and White 2's code name). Five colored panels hold its buttons, and three markers that the player can move
// stand for infrared, wireless and online communication: touching one starts its feature, and its lamp blinks by what
// the communication is doing. The names are ours

#ifdef PAPERWHITE2
// Paper White 2: five markers, each with its lamp: red, yellow and blue as before, then green and purple
#define LAMP_COUNT 5
#define MARKER_COUNT 5
// The lamp palettes of 13.pal: the original's nine, two more rows (9 and 10, the original's beacon colours, read in
// CGearSw_LoadObjRes) and the new markers' dark green and dark purple (11 and 12)
#define LAMP_PALETTE_COUNT 13
#else
#define LAMP_COUNT 3
#define MARKER_COUNT 3
#define LAMP_PALETTE_COUNT 9
#endif
#define TOUCH_EFFECT_COUNT 4
#define PATTERN_COUNT 5
// The five panels, and the background as a sixth
#define PANEL_COUNT 5
#define SKIN_COUNT 5
#ifdef PAPERWHITE2
// Paper White 2: six more places, where the log and the survey button were, after the original's
#define MARKER_POS_COUNT 48
#else
#define MARKER_POS_COUNT 42
#endif
#define BEACON_COUNT 10
#ifdef PAPERWHITE2
// Paper White 2: the rings and the vignette merged into one layer on the vignette's BG (CGearSw_LoadRings), so that
// Home's art can be on its own BG above the picture. Each panel's cells have a palette row of their own, the vignette's
// colours with the panel's three in 1-3 (the rings' screens use one panel's colours in each cell), rows 8 to 12; the
// merged characters follow the bezel's, where the C-Gear's sheet's rings and vignette were
#define HOME_ROW_RINGS 8
#define HOME_PANEL_COLOUR(panel) ((HOME_ROW_RINGS + (panel)) * 16 + 1)
#define HOME_RINGS_FIRST_CHAR CGEAR_BEZEL_TILES
// The background picture's characters, BG1's from 0x4000 (CGearSw_InitBG)
#define HOME_PICTURE_FIRST_CHAR (0x4000 / CGEAR_TILE_SIZE)
#endif

// What the player touched, which CGearSw_CheckEvent makes an event of
enum {
    ACTION_NONE,
    ACTION_IRC,
    ACTION_TVT = 5,
    ACTION_GSYNC,
    ACTION_LOG,
    ACTION_RADAR = 11,
    ACTION_HELP,
    ACTION_POWER_OFF,
#ifdef PAPERWHITE2
    // Paper White 2: the markers open the field's apps
    ACTION_POKEDEX,
    ACTION_BAG,
    ACTION_PARTY,
    ACTION_MEDAL_BOX,
    ACTION_MAP,
    // Paper White 2: the power button saves
    ACTION_SAVE,
    // Paper White 2: the left side's top and bottom buttons open the trainer card and the options
    ACTION_TRAINER_CARD,
    ACTION_OPTIONS,
    // Paper White 2: the left side's middle button opens the Xtransceiver (the follower's switch until 2026-12-07)
    ACTION_XTRANSCEIVER,
#endif
};

// The touch areas: the markers, the eight of sCGearSwButtonRects, and with the editing on the six color buttons
enum {
    TOUCH_MARKER,
    TOUCH_CLOCK_LEFT = MARKER_COUNT,
    TOUCH_CLOCK_RIGHT,
    TOUCH_POWER,
    TOUCH_HELP,
    TOUCH_EDIT,
    TOUCH_RADAR,
    TOUCH_LOG,
    TOUCH_SKIN,
#ifdef PAPERWHITE2
    // Paper White 2: the left side's buttons, after the original's in sCGearSwButtonRects
    TOUCH_TRAINER_CARD,
    TOUCH_XTRANSCEIVER,
    TOUCH_OPTIONS,
#endif
    TOUCH_COLOR,
};

// The actors
enum {
    ACTOR_CLOCK_DIGIT,
    ACTOR_CLOCK = 4,
    ACTOR_BATTERY,
#ifdef PAPERWHITE2
    // Paper White 2: the right-hand circle, empty since the battery moved under the clock
    ACTOR_RIGHT_CIRCLE,
    // Paper White 2: the date in the right-hand circle in the clock's digits, the month above the day
    ACTOR_DATE_DIGIT,
    ACTOR_TITLE = ACTOR_DATE_DIGIT + 4,
#else
    ACTOR_TITLE,
#endif
    ACTOR_POWER,
    ACTOR_HELP,
    ACTOR_EDIT,
#ifdef PAPERWHITE2
    // Paper White 2: the left side's buttons: the trainer card, the Xtransceiver and the options
    ACTOR_TRAINER_CARD,
    ACTOR_XTRANSCEIVER,
    ACTOR_OPTIONS,
#endif
    ACTOR_RADAR,
    ACTOR_LOGO,
    ACTOR_NOTICE,
    ACTOR_MARKER,
    ACTOR_TOUCH = ACTOR_MARKER + MARKER_COUNT * 2,
    ACTOR_COUNT,
};

// How a marker shows: at rest, while the markers can be moved, and while it is being moved
enum {
    MARKER_NORMAL,
    MARKER_EDIT,
    MARKER_DRAG,
};

// What shows that a button was touched, before its event starts
enum {
    EFFECT_TOUCH,
    EFFECT_FLASH,
    EFFECT_BUTTON,
};

// The notice icon's states
enum {
    NOTICE_KEEP,
    NOTICE_NONE,
    NOTICE_LOG,
    NOTICE_NEW,
};

// The sleep callbacks' marks
enum {
    SLEEP_NONE,
    SLEEP_ASLEEP,
    SLEEP_WOKEN,
};

typedef struct {
    ClActor *actor;
    int x;
    int y;
} CGearSwTouchEffect;

// A blinking pattern: a counter for each lamp, up to max, which starts over if the pattern loops
typedef struct {
    u16 count[LAMP_COUNT];
    u16 max;
    u8 loop;
    u8 active;
} CGearSwPattern;

// The flash of palettes when a button is touched
typedef struct {
    u8 count;
    u32 paletteMask;
    PaletteFade *fade;
    TCBManager *tcbMgr;
} CGearSwFlash;

typedef void (*CGearSwStateFunc)(CGearSw *work);

struct CGearSw {
    CGearSwStateFunc state;
    u32 unk004;
    u16 heapId;
    FieldSubscreen *subscreen;
    GameSystem *gsys;
    GameData *gameData;
    CGearSettings *settings;
    ArcTool *arc;
    // The palette, the two character sets, and their two cell sets
    u32 objRes[5];
    ClActUnit *unit;
    ClActRenderer *renderer;
    CGearSwTouchEffect touchEffects[TOUCH_EFFECT_COUNT];
    ClActor *actors[ACTOR_COUNT];
    // The colors of the players that the beacons came from, by favorite color, and the one of none
    u16 beaconColors[17];
    u8 radarNotice;
    u8 logNotice;
    u8 newNotice;
    CGearSwCallback callback;
    void *callbackWork;
    TCBExManager *tcbExMgr;
    TCBManager *tcbMgr;
    TCB *vblankTcb;
    TCBEx *noticeTask;
    void *tcbMgrBuffer;
    PaletteFade *fade;
    // The panels still appearing
    u32 panelTasks;
    u32 touchAction;
    // The action the C-Gear is leaving for
    u32 action;
    CGearSwFlash flash;
    // The lamps' colors: unlit, as shown, and the pattern color each fades to
    u16 lampBaseColors[LAMP_COUNT];
    u16 lampColors[LAMP_COUNT];
    u16 lampTargets[LAMP_COUNT];
    u16 lampPalettes[LAMP_PALETTE_COUNT][5];
    u16 panelColors[PANEL_COUNT + 1][9];
    u16 skinColors[PANEL_COUNT + 1][16];
    // The marker that was touched
    u8 marker;
    u8 unk2b9;
    u8 buttonActor;
    u8 buttonAnim;
    u8 effect;
    CGearSwPattern patterns[PATTERN_COUNT];
    // The pattern each lamp blinks by
    u8 lampPatterns[LAMP_COUNT];
    u8 wirelessCycle;
    u8 unk2f4[2];
    u8 newBeacon;
    u8 sleep;
    u8 touchX;
    u8 touchY;
    u8 active;
    u8 panelSeq;
    u8 effectSeq;
    u8 wakeWait;
    u8 editing;
    u8 dragging;
    u8 skin;
    u8 markerPos[MARKER_COUNT];
#ifdef PAPERWHITE2
    // Paper White 2: each marker's label colors (10-12 of its palette), and whether its app can be opened now, which
    // CGearSw_UpdateUsable checks every USABLE_CHECK_FRAMES frames
    u16 labelColors[MARKER_COUNT][3];
    u8 markerUsable[MARKER_COUNT];
    u8 usableWait;
    // Paper White 2: a background picture to show in the next VBlank (CGearSw_LoadQueuedPicture), or none if NULL
    CGearPictureSave *queuedPicture;
    u8 pictureQueued;
    // Paper White 2: Home's art and the bars (paperwhite2/cgear_bars.h), the colours the palette fade starts from (the
    // C-Gear's, then the art's), the loading screen while another page loads, and whether Home shows yet
    CGearArtPiece *art;
    CGearBars *bars;
    u16 startColours[14 * 16];
    CGearSwap *swap;
    u8 visible;
    // Paper White 2: the X focus (paperwhite2/cgear_focus.h): whether Home is focused, the highlighted control (an
    // index of sFocusControls), whether the save button shows (where the field menu has Save), and the VBlank a side
    // button's fade began (CGearSw_ShowFocusFade)
    u8 focused;
    u8 highlight;
    u8 saveUsable;
    // Paper White 2: whether the Xtransceiver's button opens it now (CGearSw_UpdateUsable)
    u8 xtransceiverUsable;
    u32 focusStart;
    // Paper White 2: the berry page while it has the touch screen (paperwhite2/cgear_bars.h), else NULL
    CGearBerryPage *berry;
#endif
    u8 panels[PANEL_COUNT + 1];
    u8 gender;
    // Whether the game shows other players' beacons
    u8 beacons;
    u8 noticeShown;
    u8 unk30d;
    // The two reasons the C-Gear is dark: an event runs, or the wireless communication is off
    u8 eventDark;
    u8 commDark;
    u8 darkChanged;
    u8 darkWait;
    u8 lampsChanged;
    // Whether someone asks for the player, and whether it is a call
    u8 alert;
    u8 ringing;
    u8 intruded;
    u8 call;
    u8 alertChanged;
    u8 alertWait;
}; // size: 0x31c

// A panel fading in, or flashing
typedef struct {
    CGearSw *work;
    u8 appear;
    u8 panel;
    u8 color;
    u8 unk7;
    u8 delay;
    s8 fraction;
    s8 target;
    s8 step;
    u8 seq;
    u32 *counter;
} CGearSwPanelTask;

// The notice icon's glow
typedef struct {
    CGearSw *work;
    u8 unk4;
    u8 unk5;
    s8 fraction;
    s8 max;
    s8 step;
    u32 unkC;
} CGearSwNoticeTask;

typedef struct {
    CGearSw *work;
    u32 action;
} CGearSwEvent;

typedef struct {
    u8 anim;
    u8 x;
    u8 y;
    u8 bgPriority;
    u8 priority : 4;
    u8 res : 4;
} CGearSwActorData;

// A place a marker can be at, and the panel it is on
typedef struct {
    u8 x;
    u8 y;
    u8 panel;
} CGearSwMarkerPos;

static void CGearSw_SetState(CGearSw *work, CGearSwStateFunc state);
static BOOL CGearSw_IsIdle(CGearSw *work);
static void CGearSw_SetStateDebug(CGearSw *work, CGearSwStateFunc state, int line);
static void CGearSw_AddTouchEffect(CGearSw *work, int x, int y);
static CGearSwTouchEffect *CGearSw_GetFreeTouchEffect(CGearSw *work);
static BOOL CGearSw_UpdateTouchEffect(CGearSw *work);
static void CGearSw_ClearUnk2b9(CGearSw *work);
static void CGearSw_InitPatterns(CGearSw *work);
static void CGearSw_InitPatternsAtStartup(CGearSw *work);
static void CGearSw_TurnLampsOff(CGearSw *work);
static void CGearSw_SetLampPattern(CGearSw *work, int pattern, int lamp, BOOL init, BOOL alert);
#ifndef PAPERWHITE2
static BOOL CGearSw_IsCalled(CGearSw *work);
#endif
static void CGearSw_UpdatePatterns(CGearSw *work);
#ifndef PAPERWHITE2
static void CGearSw_SetAlert(CGearSw *work, BOOL alert, BOOL call);
#endif
static void CGearSw_UpdateLamps(CGearSw *work);
static void CGearSw_BlinkLampFast(CGearSw *work, int lamp, CGearSwPattern *pattern);
static void CGearSw_BlinkLampSlow(CGearSw *work, int lamp, CGearSwPattern *pattern);
static void CGearSw_BlinkLampTwice(CGearSw *work, int lamp, CGearSwPattern *pattern);
static void CGearSw_BlinkLampQuick(CGearSw *work, int lamp, CGearSwPattern *pattern);
static void CGearSw_LightLamp(CGearSw *work, int lamp, CGearSwPattern *pattern);
static void CGearSw_SetLampColor(CGearSw *work, int lamp, int fraction, int max);
static void CGearSw_ReadLampPalette(CGearSw *work, const u16 *colors, int palette);
static BOOL CGearSw_TryLampPattern(CGearSw *work, int lamp, int palette, int pattern, int wantPattern, int wantLamp);
static void CGearSwPattern_Init(CGearSwPattern *pattern, u16 max, u16 start, u8 loop);
static void CGearSwPattern_Update(CGearSwPattern *pattern);
static BOOL CGearSwPattern_IsFinished(CGearSwPattern *pattern, int lamp);
static void CGearSwPattern_Loop(CGearSwPattern *pattern, int lamp);
static void CGearSwPattern_Reset(CGearSwPattern *pattern, int lamp);
static u16 CGearSwPattern_GetCount(CGearSwPattern *pattern, int lamp);
static void CGearSwPattern_SetActive(CGearSwPattern *pattern, u8 active);
static BOOL CGearSw_IsScreenShown(CGearSw *work);
static void CGearSw_SetDark(CGearSw *work, BOOL dark);
#ifndef PAPERWHITE2
static void CGearSw_ShowAlert(CGearSw *work, BOOL alert);
#endif
static void CGearSw_StopFade(CGearSw *work);
static void CGearSw_LoadBG(CGearSw *work, int gender, int skin, BOOL palettes);
static void CGearSw_LoadObjRes(CGearSw *work, int gender);
static void CGearSw_LoadSkinChars(CGearSw *work);
static void CGearSw_InitBG(CGearSw *work);
static void CGearSw_SetSkinBlend(CGearSw *work);
static int CGearSw_GetTouchedButton(CGearSw *work);
static int CGearSw_GetTouchedColorButton(CGearSw *work);
static void CGearSw_DragMarker(CGearSw *work);
static void CGearSw_UpdateTouch(CGearSw *work);
static void CGearSw_SetEditing(CGearSw *work, BOOL editing);
static ClActor *CGearSw_AddActor(CGearSw *work, s16 x, s16 y, u8 anim, u8 bgPriority, u8 priority, u8 res);
static void CGearSw_SetMarkerMode(CGearSw *work, int marker, int mode);
static void CGearSw_GetMarkerPos(CGearSw *work, int marker, ClActorPos *pos);
static void CGearSw_SetMarkerPos(CGearSw *work, int marker, s16 x, s16 y);
static void CGearSw_SetMarkerVisible(CGearSw *work, int marker, BOOL visible);
static void CGearSw_SetActorPos(ClActor *actor, s16 x, s16 y);
static void CGearSw_SetActorAnim(ClActor *actor, u32 anim);
static void CGearSw_AddActors(CGearSw *work);
static void CGearSw_SetActorsVisible(CGearSw *work, BOOL visible);
static void CGearSw_HidePanels(CGearSw *work);
static void CGearSw_ShowPanels(CGearSw *work);
static BOOL CGearSw_FlashPanels(CGearSw *work);
static BOOL CGearSw_OpenPanels(CGearSw *work);
static void CGearSw_AddPanelTask(CGearSw *work, u8 appear, u8 panel, u8 color, u8 delay, u32 *counter);
static void CGearSw_PanelTask(TCBEx *task, void *data);
static void CGearSw_SetNoticeGlow(CGearSw *work, u8 fraction);
static void CGearSw_StartNoticeGlow(CGearSw *work);
static void CGearSw_StopNoticeGlow(CGearSw *work);
static void CGearSw_NoticeTask(TCBEx *task, void *data);
#ifndef PAPERWHITE2
static void CGearSw_UpdateBeacons(CGearSw *work);
#endif
static void CGearSw_LoadSkinColors(CGearSw *work, int color);
static void CGearSw_LoadMarkerColors(CGearSw *work, int marker, int color);
static void CGearSw_LoadPanelColors(CGearSw *work, u8 panel, u8 color);
static void CGearSw_BlendPanel(CGearSw *work, u8 panel, u8 fraction, u16 color);
static void CGearSw_SetPanelVisible(CGearSw *work, int panel, BOOL visible);
static void CGearSw_LoadColors(CGearSw *work);
static void CGearSw_BlendPanels(CGearSw *work);
static u8 CGearSw_GetMarkerPanel(CGearSw *work, int marker);
static void CGearSw_PlaceMarker(CGearSw *work, int marker, int pos);
static void CGearSw_PlaceMarkers(CGearSw *work);
static fx32 CGearSw_GetDistance(int x1, int y1, int x2, int y2);
static BOOL CGearSw_IsMarkerNear(CGearSw *work, int marker, int x, int y);
static u32 CGearSw_FindMarkerPos(CGearSw *work, int marker, u8 x, u8 y);
static void CGearSw_SetDragging(CGearSw *work, int marker, BOOL dragging);
static void CGearSw_InitGraphics(CGearSw *work, BOOL startup);
static void CGearSw_FreeObjects(CGearSw *work);
static void CGearSw_ExitGraphics(CGearSw *work);
#ifndef PAPERWHITE2
static u8 CGearSw_GetBatteryFrame(void);
#endif
static void CGearSw_UpdateClock(CGearSw *work);
static void CGearSw_UpdateMain(CGearSw *work);
static void CGearSw_StateMain(CGearSw *work);
static void CGearSw_StateOpen(CGearSw *work);
static void CGearSw_StateFlash(CGearSw *work);
static void CGearSw_StateWake(CGearSw *work);
static BOOL CGearSw_LoadSkin(CGearSw *work, GameSystem *gsys);
#ifdef PAPERWHITE2
static int CGearSw_GetPictureCount(CGearSw *work);
static void CGearSw_ShowPicture(CGearSw *work, int number);
static void CGearSw_FreeQueuedPicture(CGearSw *work);
static void CGearSw_LoadQueuedPicture(CGearSw *work);
#endif
#ifndef PAPERWHITE2
static void CGearSw_SleepCallback(void *data);
#endif
#ifdef PAPERWHITE2
static void CGearSw_ShowHighlight(CGearSw *work, BOOL shown);
static void CGearSw_SetHighlight(CGearSw *work, u32 highlight);
static void CGearSw_MoveHighlightTo(CGearSw *work, int touched);
static int CGearSw_GetKeyedButton(CGearSw *work);
static void CGearSw_UpdateFocus(CGearSw *work);
static void CGearSw_CreateBars(CGearSw *work);
static void CGearSw_LoadArtColours(CGearSw *work);
static void CGearSw_LoadRings(CGearSw *work);
static void CGearSw_Show(CGearSw *work);
static BOOL CGearSw_UpdateBerry(CGearSw *work);
#endif
#ifndef PAPERWHITE2
static void CGearSw_WakeCallback(void *data);
#endif
static void CGearSw_VBlankTask(TCB *tcb, void *data);
static void CGearSw_Init(CGearSw *work, CGearSettings *settings, FieldSubscreen *subscreen, GameSystem *gsys,
                         BOOL startup);
static void CGearSw_Exit(CGearSw *work);
static BOOL CGearSw_UpdateButtonAnim(CGearSw *work);
static BOOL CGearSw_UpdateButtonFlash(CGearSw *work);
static void CGearSw_StateLeave(CGearSw *work);
static void CGearSw_SetEventDark(CGearSw *work);
#ifndef PAPERWHITE2
static void CGearSw_SetCommDark(CGearSw *work);
#endif
#ifndef PAPERWHITE2
static void CGearSw_ClearCommDark(CGearSw *work);
#endif
static void CGearSw_ClearEventDark(CGearSw *work);
static void CGearSw_UpdateDark(CGearSw *work);
static void CGearSw_ApplyDark(CGearSw *work);
static BOOL CGearSw_IsDark(CGearSw *work);
static BOOL CGearSw_IsDarkOrChanging(CGearSw *work);
#ifndef PAPERWHITE2
static void CGearSw_UpdateAlert(CGearSw *work);
#endif
static void CGearSwFlash_Init(CGearSw *work, CGearSwFlash *flash);
static void CGearSwFlash_Exit(CGearSwFlash *flash);
static void CGearSwFlash_Start(CGearSwFlash *flash, u32 paletteMask);
static BOOL CGearSwFlash_Update(CGearSwFlash *flash);
static GameEvent *CGearSw_CreateEvent(CGearSw *work, u32 action);
static GameEventReturnCode CGearSw_EventMain(GameEvent *event, u32 *state, void *data);
static void CGearSw_StartTouchEffect(CGearSw *work);
static void CGearSw_FreeTouchEffects(CGearSw *work);
static BOOL CGearSw_AreTouchEffectsFinished(CGearSw *work);
static void CGearSw_StateRefused(CGearSw *work);
static void CGearSw_SetActive(CGearSw *work, BOOL active);
#ifndef PAPERWHITE2
static void CGearSw_UpdateIntrudeAlert(CGearSw *work, u32 state);
#endif
#ifndef PAPERWHITE2
static void CGearSw_UpdateCallAlert(CGearSw *work, u32 state);
#endif
static void CGearSw_SetNotice(CGearSw *work, int notice);
#ifndef PAPERWHITE2
static void CGearSw_UpdateNotices(CGearSw *work);
#endif

// The order of these tables, and that the actors' tables come after the function that sets the BGs up, is what gives
// the ROM's order of the data: MWCC sorts a file's objects by size, and the sort is not stable

static const u16 sPatternLengths[PATTERN_COUNT] = { 23, 160, 80, 40, 16 };

static const u8 sPatternStarts[PATTERN_COUNT] = { 0, 12, 3, 0, 0 };

static const u8 sPatternLoops[PATTERN_COUNT] = { TRUE, TRUE, TRUE, TRUE, FALSE };

// The color the screen fades to while it is dark, by the player's gender
static const u16 sDarkColors[2] = { 0x0441, 0x0423 };

// The wireless states that the wireless lamp shows in turn, and the lamp palette of each
static const u32 sWirelessBits[3] = { 0x20, 0x10, 0 };

static const u32 sWirelessPalettes[3] = { 0, 1, 4 };

static const u8 sBlinkFractions[] = {
    0, 4, 8, 10, 14, 18, 20, 22, 24, 26, 28, 30, 31, 31, 31, 31, 31, 30, 28, 26, 24, 22, 20, 18, 14, 10, 8, 4, 0,
};

static const u8 sDoubleBlinkFractions[] = {
    0,  3,  7,  11, 18, 23, 27, 31, 31, 31, 31, 31, 29, 27, 26, 25, 24,
    26, 27, 29, 31, 31, 31, 31, 31, 29, 28, 27, 23, 15, 7,  3,  0,
};

static const u8 sLightFractions[] = { 0, 4, 8, 10, 14, 18, 20, 22, 24, 26, 28, 30, 31 };

// The actors that stop animating while the screen is dark
static const u8 sDarkActors[] = {
    ACTOR_EDIT,
    ACTOR_MARKER + 1,
    ACTOR_MARKER + 3,
    ACTOR_MARKER + 5,
    ACTOR_NOTICE,
    ACTOR_RADAR,
#ifdef PAPERWHITE2
    // Paper White 2: the green and purple markers' lamps
    ACTOR_MARKER + 7,
    ACTOR_MARKER + 9,
#endif
};

#ifdef PAPERWHITE2
// Paper White 2: the buttons up the sides, each centred on the circle line under it (the rings' outer circle, its
// middle at x 127.5, y 95.5, radius 112: at y 96 x 15.5 and 239.5, at y 70 and 121 x 18.4 and 236.6, measured on the
// screen): up the right side options, help and edit, up the left save (power), the Xtransceiver and the trainer
// card, the left's places the right's mirrored (x' = 255 - x)
#define SIDE_BUTTON_LOW_Y 121
#define SIDE_BUTTON_MIDDLE_Y 96
#define SIDE_BUTTON_HIGH_Y 70
#define SIDE_BUTTON_RIGHT_X 236
#define SIDE_BUTTON_RIGHT_MIDDLE_X 240
#define SIDE_BUTTON_LEFT_X (255 - SIDE_BUTTON_RIGHT_X)
#define SIDE_BUTTON_LEFT_MIDDLE_X (255 - SIDE_BUTTON_RIGHT_MIDDLE_X)
#define SIDE_BUTTON_RADIUS 10
// The user's icons of the trainer card, the Xtransceiver (the follower's switch's place until 2026-12-07) and the
// options, on the right buttons' circle, each with its pressed animation (the same icon in the pressed palette):
// 18.nanr's animations 38-43, 17.ncer's cells 69-74
#define ANIM_TRAINER_CARD_BUTTON 38
#define ANIM_TRAINER_CARD_BUTTON_PRESSED 39
#define ANIM_XTRANSCEIVER_BUTTON 40
#define ANIM_XTRANSCEIVER_BUTTON_PRESSED 41
#define ANIM_OPTIONS_BUTTON 42
#define ANIM_OPTIONS_BUTTON_PRESSED 43
// The status bar's three touch areas in the edit mode, inside the bezel (y 0-23): the time (toggles 24 and 12 hours),
// the status icons (cycle the markers' shapes, as the title strip did) and the date (toggles the letters' colour,
// white or the theme's highlight); each reaches the bezel's inner edge or the icons
#define STATUS_BAR_TOP 0
#define STATUS_BAR_BOTTOM 23
#define TIME_TOUCH_LEFT 24
#define TIME_TOUCH_RIGHT 78
#define CONDITIONS_TOUCH_LEFT 79
#define CONDITIONS_TOUCH_RIGHT 176
#define DATE_TOUCH_LEFT 177
#define DATE_TOUCH_RIGHT 231
#endif

// clang-format off
#ifdef PAPERWHITE2
// Paper White 2: the clock's circles' places are the status bar's time and date (each toggles a setting of the status
// bar while editing, CGearSw_GetTouchedButton); the power (save) button at the left side's bottom, then help and edit
// up the right side; the survey and the log are gone, so their places are skipped; the title strip's place is the
// status bar's icons, inside the bezel (they cycle the markers' shapes while editing); then the trainer card and the
// Xtransceiver up the left side and the options at the right side's bottom
static const TouchRect sCGearSwButtonRects[] = {
    { STATUS_BAR_TOP, STATUS_BAR_BOTTOM, TIME_TOUCH_LEFT, TIME_TOUCH_RIGHT },
    { STATUS_BAR_TOP, STATUS_BAR_BOTTOM, DATE_TOUCH_LEFT, DATE_TOUCH_RIGHT },
    { TOUCH_RECT_CIRCLE, SIDE_BUTTON_LEFT_X, SIDE_BUTTON_LOW_Y, SIDE_BUTTON_RADIUS },
    { TOUCH_RECT_CIRCLE, SIDE_BUTTON_RIGHT_MIDDLE_X, SIDE_BUTTON_MIDDLE_Y, SIDE_BUTTON_RADIUS },
    { TOUCH_RECT_CIRCLE, SIDE_BUTTON_RIGHT_X, SIDE_BUTTON_HIGH_Y, SIDE_BUTTON_RADIUS },
    { TOUCH_RECT_SKIP, 0, 0, 0 },
    { TOUCH_RECT_SKIP, 0, 0, 0 },
    { STATUS_BAR_TOP, STATUS_BAR_BOTTOM, CONDITIONS_TOUCH_LEFT, CONDITIONS_TOUCH_RIGHT },
    { TOUCH_RECT_CIRCLE, SIDE_BUTTON_LEFT_X, SIDE_BUTTON_HIGH_Y, SIDE_BUTTON_RADIUS },
    { TOUCH_RECT_CIRCLE, SIDE_BUTTON_LEFT_MIDDLE_X, SIDE_BUTTON_MIDDLE_Y, SIDE_BUTTON_RADIUS },
    { TOUCH_RECT_CIRCLE, SIDE_BUTTON_RIGHT_X, SIDE_BUTTON_LOW_Y, SIDE_BUTTON_RADIUS },
};
#else
static const TouchRect sCGearSwButtonRects[8] = {
    { TOUCH_RECT_CIRCLE, 48, 22, 16 },   { TOUCH_RECT_CIRCLE, 208, 22, 16 },  { TOUCH_RECT_CIRCLE, 200, 180, 10 },
    { TOUCH_RECT_CIRCLE, 215, 163, 10 }, { TOUCH_RECT_CIRCLE, 228, 144, 10 }, { TOUCH_RECT_CIRCLE, 35, 160, 15 },
    { 84, 108, 84, 172 },                { 10, 26, 102, 154 },
};
#endif

// clang-format on

// The color buttons, each after the gap that precedes it
static const TouchRect sColorButtonRects[] = {
    { TOUCH_RECT_CIRCLE, 128, 96, 28 },  { TOUCH_RECT_CIRCLE, 128, 96, 36 },  { TOUCH_RECT_CIRCLE, 128, 96, 44 },
    { TOUCH_RECT_CIRCLE, 128, 96, 52 },  { TOUCH_RECT_CIRCLE, 128, 96, 64 },  { TOUCH_RECT_CIRCLE, 128, 96, 72 },
    { TOUCH_RECT_CIRCLE, 128, 96, 84 },  { TOUCH_RECT_CIRCLE, 128, 96, 92 },  { TOUCH_RECT_CIRCLE, 128, 96, 108 },
    { TOUCH_RECT_CIRCLE, 128, 96, 116 }, { TOUCH_RECT_CIRCLE, 128, 96, 136 }, { TOUCH_RECT_CIRCLE, 128, 96, 160 },
    { TOUCH_RECT_END, 0, 0, 0 },
};

// What touching each marker starts
#ifdef PAPERWHITE2
// Paper White 2: red, yellow, blue, green and purple (green the Medal Box since 2026-12-05, the DexNav before)
static const u8 sMarkerActions[MARKER_COUNT] = { ACTION_POKEDEX, ACTION_BAG, ACTION_PARTY, ACTION_MEDAL_BOX,
                                                 ACTION_MAP };

// The app each action opens
static s32 CGearSw_GetActionApp(u32 action) {
    switch (action) {
    case ACTION_POKEDEX:
        return FIELD_APP_POKEDEX;
    case ACTION_BAG:
        return FIELD_APP_BAG;
    case ACTION_PARTY:
        return FIELD_APP_POKELIST;
    case ACTION_MEDAL_BOX:
        return FIELD_APP_MEDALBOX;
    case ACTION_SAVE:
        return FIELD_APP_SAVE;
    case ACTION_TRAINER_CARD:
        return FIELD_APP_TRAINER_CARD;
    case ACTION_OPTIONS:
        return FIELD_APP_CONFIG;
    case ACTION_XTRANSCEIVER:
        return FIELD_APP_XTRANSCEIVER;
    }
    return FIELD_APP_TOWNMAP;
}

// Each marker's animations of 18.nanr: its base, its lamp while editing and its touch, the last two markers' added
// after the original's
static const u8 sMarkerBaseAnims[MARKER_COUNT] = { 22, 23, 24, 32, 33 };
static const u8 sMarkerEditAnims[MARKER_COUNT] = { 25, 26, 27, 34, 35 };
static const u8 sMarkerTouchAnims[MARKER_COUNT] = { 28, 29, 30, 36, 37 };
// Each marker's palette row, whose color 13 is its lamp
static const u8 sMarkerPalettes[MARKER_COUNT] = { 2, 3, 4, 7, 8 };
// Each lamp's palette of 13.pal while nothing is going on: a slow blink in its own color, dark
static const u8 sIdleLampPalettes[LAMP_COUNT] = { 6, 8, 7, 11, 12 };

// What the X focus's highlight moves between (paperwhite2/cgear_focus.h), by their touch areas: the markers, then the
// buttons up the left side from the top (the trainer card, the Xtransceiver, save) and up the right side (edit, the
// background pictures, the options)
static const u8 sFocusControls[] = {
    TOUCH_MARKER,       TOUCH_MARKER + 1, TOUCH_MARKER + 2, TOUCH_MARKER + 3, TOUCH_MARKER + 4, TOUCH_TRAINER_CARD,
    TOUCH_XTRANSCEIVER, TOUCH_POWER,      TOUCH_EDIT,       TOUCH_HELP,       TOUCH_OPTIONS,
};
#define FOCUS_CONTROL_COUNT NELEMS(sFocusControls)
// The side buttons' columns in sFocusControls, three buttons each, and the edit button
#define FOCUS_LEFT_COLUMN MARKER_COUNT
#define FOCUS_RIGHT_COLUMN (MARKER_COUNT + 3)
#define FOCUS_COLUMN_SIZE 3
#define FOCUS_EDIT FOCUS_RIGHT_COLUMN
// A highlighted side button's look: an OBJ row of its own (Home's palette fade has rows 0-13, so 14 and 15 are free),
// which each VBlank fades from its pressed colours (row 1) towards its normal ones (row 0) and back, FOCUS_FADE_FRAMES
// VBlanks a cycle, by the square of a triangle, so that it is near the pressed colours most of the cycle
#define FOCUS_OBJ_ROW 14
#define FOCUS_FADE_FRAMES 64
// The Xtransceiver's button while the player can't open it (not had yet, or not here): the other free OBJ row, which
// each VBlank fills with the faded normal row darkened by DIMMED_SIXTEENTHS (so it follows Home's own fades)
#define DIMMED_OBJ_ROW 15
#define DIMMED_SIXTEENTHS 8
#else
static const u8 sMarkerActions[MARKER_COUNT] = { ACTION_IRC, ACTION_TVT, ACTION_GSYNC };
#endif

static void CGearSw_SetState(CGearSw *work, CGearSwStateFunc state) {
    work->state = state;
    work->wakeWait = 0;
    work->panelSeq = 0;
}

static BOOL CGearSw_IsIdle(CGearSw *work) {
    if (work->sleep == SLEEP_NONE && work->state == CGearSw_StateMain) {
        return TRUE;
    }
    return FALSE;
}

// The line is the caller's, which a debug build would print
static void CGearSw_SetStateDebug(CGearSw *work, CGearSwStateFunc state, int line) {
    CGearSw_SetState(work, state);
}

static void CGearSw_AddTouchEffect(CGearSw *work, int x, int y) {
    CGearSwTouchEffect *effect = CGearSw_GetFreeTouchEffect(work);

    effect->x = x;
    effect->y = y;
    if (effect->actor != NULL) {
#ifdef PAPERWHITE2
        CGearSw_SetActorAnim(effect->actor, sMarkerTouchAnims[work->marker]);
#else
        CGearSw_SetActorAnim(effect->actor, work->marker + 28);
#endif
        CGearSw_SetActorPos(effect->actor, x, y);
    } else {
#ifdef PAPERWHITE2
        // Paper White 2: BG priority 3, under the picture (now priority 2) and over the rings, as before
        effect->actor = CGearSw_AddActor(work, x, y, sMarkerTouchAnims[work->marker], 3, 3, 0);
#else
        effect->actor = CGearSw_AddActor(work, x, y, work->marker + 28, 2, 3, 0);
#endif
        ClActor_SetVisible(effect->actor, TRUE);
        ClActor_SetDrawAnim(effect->actor, TRUE);
    }
}

// A touch effect that isn't in use, or the one that has played the longest
static CGearSwTouchEffect *CGearSw_GetFreeTouchEffect(CGearSw *work) {
    int i;
    int oldestFrame = -1;
    fx32 oldestTime = -1;
    int oldest = 0;

    for (i = 0; i < TOUCH_EFFECT_COUNT; i++) {
        int frame;
        fx32 time;

        if (work->touchEffects[i].actor == NULL) {
            return &work->touchEffects[i];
        }
        frame = ClActor_GetAnimFrame(work->touchEffects[i].actor);
        time = ClActor_GetAnimTime(work->touchEffects[i].actor);
        if (frame > oldestFrame || (frame == oldestFrame && time > oldestTime)) {
            oldestFrame = frame;
            oldestTime = time;
            oldest = i;
        }
    }
    return &work->touchEffects[oldest];
}

static BOOL CGearSw_UpdateTouchEffect(CGearSw *work) {
    switch (work->effectSeq) {
    case 0:
        CGearSw_SetActorPos(work->actors[ACTOR_TOUCH], work->touchX, work->touchY);
#ifdef PAPERWHITE2
        CGearSw_SetActorAnim(work->actors[ACTOR_TOUCH], sMarkerTouchAnims[work->marker]);
#else
        CGearSw_SetActorAnim(work->actors[ACTOR_TOUCH], work->marker + 28);
#endif
        ClActor_SetVisible(work->actors[ACTOR_TOUCH], TRUE);
        work->effectSeq++;
        break;
    case 1:
        if (!ClActor_IsAnimActive(work->actors[ACTOR_TOUCH])) {
            ClActor_SetVisible(work->actors[ACTOR_TOUCH], FALSE);
            work->effectSeq = 0;
            return TRUE;
        }
        break;
    default:
        return TRUE;
    }
    return FALSE;
}

static void CGearSw_ClearUnk2b9(CGearSw *work) {
    work->unk2b9 = 0;
}

static void CGearSw_InitPatterns(CGearSw *work) {
    int i;
    int lamp;

    for (i = 0; i < PATTERN_COUNT; i++) {
        CGearSwPattern_Init(&work->patterns[i], sPatternLengths[i], sPatternStarts[i], sPatternLoops[i]);
        if (i == 0) {
            CGearSwPattern_SetActive(&work->patterns[i], FALSE);
        }
    }
    for (i = 0; i < PATTERN_COUNT; i++) {
        for (lamp = 0; lamp < LAMP_COUNT; lamp++) {
            CGearSw_SetLampPattern(work, i, lamp, FALSE, FALSE);
        }
    }
}

static void CGearSw_InitPatternsAtStartup(CGearSw *work) {
    int i;
    int lamp;

    for (i = 0; i < PATTERN_COUNT; i++) {
        CGearSwPattern_Init(&work->patterns[i], sPatternLengths[i], sPatternStarts[i], sPatternLoops[i]);
        if (i != 0) {
            CGearSwPattern_SetActive(&work->patterns[i], FALSE);
        }
    }
    for (i = 0; i < PATTERN_COUNT; i++) {
        for (lamp = 0; lamp < LAMP_COUNT; lamp++) {
            CGearSw_SetLampPattern(work, i, lamp, TRUE, work->alert);
        }
    }
}

static void CGearSw_TurnLampsOff(CGearSw *work) {
    int lamp;

    for (lamp = 0; lamp < LAMP_COUNT; lamp++) {
        CGearSw_SetLampColor(work, lamp, 0, 31);
    }
}

// Picks what each lamp shows, for the lamp of a pattern that has run out: the pattern and color are only taken if
// they are for this lamp and pattern
static void CGearSw_SetLampPattern(CGearSw *work, int pattern, int lamp, BOOL init, BOOL alert) {
    GameCommSys *comm = GSYS_GetGameCommSystem(work->gsys);
    u32 busy;
    BOOL idle;
    u32 intrude;
    int light;
    int fast;
    int i;
    int twice;
    int slow;
    u32 bits;

    busy = 0;
    idle = TRUE;
    slow = 1;
    light = 4;
    fast = 3;
    twice = 2;
    if (init) {
        fast = 0;
        twice = 0;
        slow = 0;
        light = 0;
    }
#ifdef PAPERWHITE2
    // Paper White 2: without communication, each lamp blinks slowly in its own dark color
    for (i = 0; i < LAMP_COUNT; i++) {
        CGearSw_TryLampPattern(work, i, sIdleLampPalettes[i], slow, pattern, lamp);
    }
    return;
#endif
    bits = WihDwc_GetStatus(GameData_GetWifiList(work->gameData));
    intrude = Intrude_GetAlertState(comm);
    if (alert) {
        if (intrude == 3) {
            CGearSw_TryLampPattern(work, 1, 3, fast, pattern, lamp);
        } else if (bits & 8) {
            busy |= 2;
            CGearSw_TryLampPattern(work, 1, 2, fast, pattern, lamp);
        }
    }
    if (busy == 0) {
        idle = FALSE;
        if (bits & 2) {
            busy |= 1;
        }
        if (bits & 0x3c) {
            busy |= 2;
        }
        if (bits & 0x3c0) {
            busy |= 4;
        }
        if (bits & 0x40) {
            CGearSw_TryLampPattern(work, 2, 3, twice, pattern, lamp);
        } else if (bits & 0x100) {
            CGearSw_TryLampPattern(work, 2, 0, twice, pattern, lamp);
        } else if (bits & 0x80) {
            CGearSw_TryLampPattern(work, 2, 1, twice, pattern, lamp);
        } else if (bits & 0x200) {
            CGearSw_TryLampPattern(work, 2, 0, twice, pattern, lamp);
        }
        if (intrude != 0) {
            if (intrude != 3) {
                CGearSw_TryLampPattern(work, 1, 3, twice, pattern, lamp);
            }
        } else {
            for (i = 0; i < 3; i++) {
                work->wirelessCycle = (work->wirelessCycle + 1) % 3;
                if ((sWirelessBits[work->wirelessCycle] & bits) || (work->wirelessCycle == 2 && work->newBeacon)) {
                    if (CGearSw_TryLampPattern(work, 1, sWirelessPalettes[work->wirelessCycle], twice, pattern, lamp)) {
                        if (work->wirelessCycle == 2) {
                            work->newBeacon = FALSE;
                        }
                        break;
                    }
                }
            }
            if (i == 3) {
                CGearSw_TryLampPattern(work, 1, 8, slow, pattern, lamp);
            }
        }
    }
    if (!idle) {
        CGearSw_TryLampPattern(work, 0, 6, slow, pattern, lamp);
        if (!(busy & 4)) {
            CGearSw_TryLampPattern(work, 2, 7, slow, pattern, lamp);
        }
        if (!(busy & 2)) {
            CGearSw_TryLampPattern(work, 1, 8, slow, pattern, lamp);
        }
    } else {
        CGearSw_TryLampPattern(work, 0, 5, light, pattern, lamp);
        CGearSw_TryLampPattern(work, 2, 5, light, pattern, lamp);
    }
}

#ifndef PAPERWHITE2
static BOOL CGearSw_IsCalled(CGearSw *work) {
    if (work->call == TRUE && work->alert == TRUE) {
        return TRUE;
    }
    return FALSE;
}
#endif

static void CGearSw_UpdatePatterns(CGearSw *work) {
    int i;
    BOOL restart = FALSE;
    int lamp;

    for (i = 0; i < PATTERN_COUNT; i++) {
        CGearSwPattern_Update(&work->patterns[i]);
        for (lamp = 0; lamp < LAMP_COUNT; lamp++) {
            if (CGearSwPattern_IsFinished(&work->patterns[i], lamp) || work->lampsChanged) {
                CGearSw_SetLampPattern(work, i, lamp, FALSE, work->alert);
                if (i == 0) {
                    restart = TRUE;
                }
                if (CGearSwPattern_IsFinished(&work->patterns[i], lamp)) {
                    CGearSwPattern_Loop(&work->patterns[i], lamp);
                }
            }
        }
    }
    if (restart) {
        for (i = 0; i < PATTERN_COUNT; i++) {
            if (i != 0) {
                CGearSwPattern_SetActive(&work->patterns[i], TRUE);
                for (lamp = 0; lamp < LAMP_COUNT; lamp++) {
                    CGearSw_SetLampPattern(work, i, lamp, FALSE, work->alert);
                }
            } else {
                CGearSwPattern_SetActive(&work->patterns[i], FALSE);
            }
        }
    }
    work->lampsChanged = FALSE;
}

#ifndef PAPERWHITE2
static void CGearSw_SetAlert(CGearSw *work, BOOL alert, BOOL call) {
    int i;
    int lamp;

    CGearSw_TurnLampsOff(work);
    for (i = 0; i < PATTERN_COUNT; i++) {
        for (lamp = 0; lamp < LAMP_COUNT; lamp++) {
            CGearSwPattern_Reset(&work->patterns[i], lamp);
        }
    }
    work->alert = alert;
    work->lampsChanged = TRUE;
    work->alertChanged = TRUE;
    work->alertWait = 0;
    work->call = call;
}
#endif

static void CGearSw_UpdateLamps(CGearSw *work) {
    int lamp;

    for (lamp = 0; lamp < LAMP_COUNT; lamp++) {
        switch (work->lampPatterns[lamp]) {
        case 3:
            CGearSw_BlinkLampFast(work, lamp, &work->patterns[work->lampPatterns[lamp]]);
            break;
        case 1:
            CGearSw_BlinkLampSlow(work, lamp, &work->patterns[work->lampPatterns[lamp]]);
            break;
        case 2:
            CGearSw_BlinkLampTwice(work, lamp, &work->patterns[work->lampPatterns[lamp]]);
            break;
        case 0:
            CGearSw_BlinkLampQuick(work, lamp, &work->patterns[work->lampPatterns[lamp]]);
            break;
        case 4:
            CGearSw_LightLamp(work, lamp, &work->patterns[work->lampPatterns[lamp]]);
            break;
        }
    }
}

// Each of these takes the place in its table first and then the fraction there, in one variable: MWCC then loads the
// fraction before it sets the call's arguments up
static void CGearSw_BlinkLampFast(CGearSw *work, int lamp, CGearSwPattern *pattern) {
    u16 count = CGearSwPattern_GetCount(pattern, lamp);
    int fraction;

    if (count <= 36 && count >= 4) {
        count -= 4;
        fraction = (NELEMS(sBlinkFractions) - 1) * (count % 8) / 8;
        fraction = sBlinkFractions[fraction];
        CGearSw_SetLampColor(work, lamp, fraction, 31);
    }
}

static void CGearSw_BlinkLampSlow(CGearSw *work, int lamp, CGearSwPattern *pattern) {
    u16 count = CGearSwPattern_GetCount(pattern, lamp);
    int fraction;

    if (count <= 112 && count >= 12) {
        count -= 12;
        fraction = (NELEMS(sBlinkFractions) - 1) * count / 100;
        fraction = sBlinkFractions[fraction];
        CGearSw_SetLampColor(work, lamp, fraction, 31);
    }
}

static void CGearSw_BlinkLampTwice(CGearSw *work, int lamp, CGearSwPattern *pattern) {
    u16 count = CGearSwPattern_GetCount(pattern, lamp);
    int fraction;

    if (count <= 78 && count >= 8) {
        count -= 8;
        fraction = (NELEMS(sDoubleBlinkFractions) - 1) * count / 70;
        fraction = sDoubleBlinkFractions[fraction];
        CGearSw_SetLampColor(work, lamp, fraction, 31);
    }
}

static void CGearSw_BlinkLampQuick(CGearSw *work, int lamp, CGearSwPattern *pattern) {
    u16 count = CGearSwPattern_GetCount(pattern, lamp);
    int fraction;

    if (count <= 20) {
        fraction = (NELEMS(sBlinkFractions) - 1) * (count % 10) / 10;
        fraction = sBlinkFractions[fraction];
        CGearSw_SetLampColor(work, lamp, fraction, 31);
    }
}

static void CGearSw_LightLamp(CGearSw *work, int lamp, CGearSwPattern *pattern) {
    u16 count = CGearSwPattern_GetCount(pattern, lamp);
    int fraction;

    if (count <= 15) {
        fraction = (NELEMS(sLightFractions) - 1) * count / 15;
        fraction = sLightFractions[fraction];
        CGearSw_SetLampColor(work, lamp, fraction, 31);
    }
}

// Shows a lamp in the color that is fraction/max of the way from its unlit color to its pattern's
static void CGearSw_SetLampColor(CGearSw *work, int lamp, int fraction, int max) {
    int i;

#ifdef PAPERWHITE2
    // Paper White 2: the lamp of a marker that can't be used stays unlit
    if (!work->markerUsable[lamp]) {
        fraction = 0;
    }
#endif
    work->lampColors[lamp] = 0;
    for (i = 0; i < 3; i++) {
        int shift = i * 5;
        int from = (work->lampBaseColors[lamp] >> shift) & 0x1f;
        int to = (work->lampPalettes[work->lampTargets[lamp]][0] >> shift) & 0x1f;
        int diff = to - from;

        work->lampColors[lamp] |= ((from + diff * fraction / max) & 0x1f) << shift;
    }
#ifdef PAPERWHITE2
    PaletteFade_LoadData(work->fade, &work->lampColors[lamp], PALFADE_BUFFER_SUB_OBJ, sMarkerPalettes[lamp] * 16 + 13,
                         2);
#else
    PaletteFade_LoadData(work->fade, &work->lampColors[lamp], PALFADE_BUFFER_SUB_OBJ, (lamp + 2) * 16 + 13, 2);
#endif
}

static void CGearSw_ReadLampPalette(CGearSw *work, const u16 *colors, int palette) {
    int i;

    for (i = 0; i < 5; i++) {
        work->lampPalettes[palette][i] = colors[palette * 16 + i];
    }
}

static BOOL CGearSw_TryLampPattern(CGearSw *work, int lamp, int palette, int pattern, int wantPattern, int wantLamp) {
    if (pattern == wantPattern && lamp == wantLamp) {
        work->lampTargets[lamp] = palette;
        work->lampPatterns[lamp] = pattern;
        return TRUE;
    }
    return FALSE;
}

static void CGearSwPattern_Init(CGearSwPattern *pattern, u16 max, u16 start, u8 loop) {
    pattern->count[1] = 0;
    pattern->count[2] = start;
    pattern->count[0] = start * 2;
#ifdef PAPERWHITE2
    // Paper White 2: the added lamps start between the others
    pattern->count[3] = start / 2;
    pattern->count[4] = start * 3 / 2;
#endif
    pattern->max = max;
    pattern->loop = loop;
    pattern->active = TRUE;
}

static void CGearSwPattern_Update(CGearSwPattern *pattern) {
    int lamp;

    if (pattern->active) {
        for (lamp = 0; lamp < LAMP_COUNT; lamp++) {
            if (pattern->count[lamp] < pattern->max) {
                pattern->count[lamp]++;
            }
        }
    }
}

static BOOL CGearSwPattern_IsFinished(CGearSwPattern *pattern, int lamp) {
    if (pattern->count[lamp] >= pattern->max) {
        return TRUE;
    }
    return FALSE;
}

static void CGearSwPattern_Loop(CGearSwPattern *pattern, int lamp) {
    if (pattern->loop) {
        pattern->count[lamp] = 0;
    }
}

static void CGearSwPattern_Reset(CGearSwPattern *pattern, int lamp) {
    pattern->count[lamp] = 0;
}

static u16 CGearSwPattern_GetCount(CGearSwPattern *pattern, int lamp) {
    return pattern->count[lamp];
}

static void CGearSwPattern_SetActive(CGearSwPattern *pattern, u8 active) {
    pattern->active = active;
}

static BOOL CGearSw_IsScreenShown(CGearSw *work) {
    if (!GFL_WipeIsFinished()) {
        return FALSE;
    }
    if (GXS_GetMasterBrightness() != 0) {
        return FALSE;
    }
    if (!Field_GetSeasonBannerOverdrawFlag(GSYS_GetField(work->gsys))) {
        return TRUE;
    }
    return FALSE;
}

static void CGearSw_SetDark(CGearSw *work, BOOL dark) {
    u32 fraction = dark ? 8 : 0;
    u32 i = 0;
    BOOL animate = TRUE;

    if (dark) {
        animate = FALSE;
    }
    for (; i < NELEMS(sDarkActors); i++) {
        ClActor_SetAutoAnim(work->actors[sDarkActors[i]], animate);
    }
    PaletteFade_BlendPalettes(work->fade, PALFADE_BUFFER_SUB_OBJ, 0x3fff, fraction, sDarkColors[work->gender]);
#ifdef PAPERWHITE2
    // Paper White 2: the art's rows and the merged rings' (rows 1 to 12)
    PaletteFade_BlendPalettes(work->fade, PALFADE_BUFFER_SUB_BG, 0x1ffe, fraction, sDarkColors[work->gender]);
#else
    PaletteFade_BlendPalettes(work->fade, PALFADE_BUFFER_SUB_BG, 0x3e, fraction, sDarkColors[work->gender]);
#endif
}

#ifndef PAPERWHITE2
// Shows the buttons that can't be used while the player is called as dark
static void CGearSw_ShowAlert(CGearSw *work, BOOL alert) {
    u32 fraction;

    if (alert) {
        fraction = 8;
        CGearSw_SetActorAnim(work->actors[ACTOR_RADAR], 14);
        ClActor_SetPalette(work->actors[ACTOR_NOTICE], 1, 0);
        ClActor_SetAutoAnim(work->actors[ACTOR_NOTICE], FALSE);
    } else {
        fraction = 0;
        if (work->radarNotice) {
            CGearSw_SetActorAnim(work->actors[ACTOR_RADAR], 15);
        } else {
            CGearSw_SetActorAnim(work->actors[ACTOR_RADAR], 12);
        }
        ClActor_SetPalette(work->actors[ACTOR_NOTICE], 0, 0);
        ClActor_SetAutoAnim(work->actors[ACTOR_NOTICE], TRUE);
    }
    PaletteFade_BlendPalettes(work->fade, PALFADE_BUFFER_SUB_OBJ, 0x20, fraction, sDarkColors[work->gender]);
}
#endif

static void CGearSw_StopFade(CGearSw *work) {
    PaletteFade_RequestStop(work->fade);
}

static void CGearSw_LoadBG(CGearSw *work, int gender, int skin, BOOL palettes) {
    NNSG2dPaletteData *palette;
    void *file;
    u16 *colors;
    int i;

    if (palettes) {
#ifdef PAPERWHITE2
        // Paper White 2: the colours go to the palette fade, which shows them in the VBlank that shows Home
        // (CGearSw_Show): until then the page before's loading screen and Home's art stay as they are
        file = GFL_G2DIOReadNCLRArc(work->arc, gender + 4, &palette, HEAPID_TAIL(work->heapId));
        MI_CpuCopy16(palette->pRawData, work->startColours, sizeof(work->startColours));
        GFL_HeapFree(file);
#else
        GFL_G2DIOLoadArcNCLRDefault(work->arc, gender + 4, 4, 0, 0x1c0, HEAPID_TAIL(work->heapId));
#endif

        file = GFL_G2DIOReadNCLRArc(work->arc, gender + 14, &palette, HEAPID_TAIL(work->heapId));
        colors = palette->pRawData;
        for (i = 0; i < LAMP_COUNT; i++) {
#ifdef PAPERWHITE2
            work->lampBaseColors[i] = colors[sMarkerPalettes[i] * 16 + 13];
            MI_CpuCopy16(&colors[sMarkerPalettes[i] * 16 + 10], work->labelColors[i], sizeof(work->labelColors[i]));
#else
            work->lampBaseColors[i] = colors[(i + 2) * 16 + 13];
#endif
        }
        GFL_HeapFree(file);

        file = GFL_G2DIOReadNCLRArc(work->arc, 13, &palette, HEAPID_TAIL(work->heapId));
        for (i = 0; i < LAMP_PALETTE_COUNT; i++) {
            CGearSw_ReadLampPalette(work, palette->pRawData, i);
        }
        GFL_HeapFree(file);

        // Six color schemes for each gender
        file = GFL_G2DIOReadNCLRArc(work->arc, 6, &palette, HEAPID_TAIL(work->heapId));
        colors = palette->pRawData;
        for (i = 0; i < PANEL_COUNT + 1; i++) {
            MI_CpuCopy8(&colors[(i + gender * 6) * 16], work->panelColors[i], sizeof(work->panelColors[i]));
        }
        GFL_HeapFree(file);

        file = GFL_G2DIOReadNCLRArc(work->arc, 7, &palette, HEAPID_TAIL(work->heapId));
        colors = palette->pRawData;
        for (i = 0; i < PANEL_COUNT + 1; i++) {
            MI_CpuCopy8(&colors[(i + gender * 6) * 16], work->skinColors[i], sizeof(work->skinColors[i]));
        }
        GFL_HeapFree(file);
    }
#ifdef PAPERWHITE2
    // Paper White 2: only the characters the screens use, which end where Home's art begins (the page before put it
    // there for its loading screen); the screens into their buffers, sent in the VBlank that shows Home, and the
    // picture's characters with the picture (CGearSw_LoadQueuedPicture)
    // Paper White 2: of the C-Gear's characters only the bezel's; the rings and the vignette are one layer, merged by
    // the build (CGearSw_LoadRings)
    GFL_BGSysLoadArcNCGRStatic(work->arc, 8, 4, 0, CGEAR_BEZEL_TILES * CGEAR_TILE_SIZE, FALSE,
                               HEAPID_TAIL(HEAPID_FIELD_MENU));
    GFL_G2DIOLoadNSCRAsync(work->arc, 9, 4, 0, 0, 0x800, FALSE, HEAPID_TAIL(HEAPID_FIELD_MENU));
    CGearSw_LoadRings(work);
#else
    GFL_BGSysLoadArcNCGRStatic(work->arc, 8, 4, 0, 0, FALSE, HEAPID_TAIL(HEAPID_FIELD_MENU));
    GFL_BGSysClearChar(5);
    loadBGScrToVramByFileNoReserveNegAlign(work->arc, 9, 4, 0, 0x800, FALSE, HEAPID_TAIL(HEAPID_FIELD_MENU));
    if (work->beacons) {
        loadBGScrToVramByFileNoReserveNegAlign(work->arc, 11, 6, 0, 0x800, FALSE, HEAPID_TAIL(HEAPID_FIELD_MENU));
    } else {
        loadBGScrToVramByFileNoReserveNegAlign(work->arc, 10, 6, 0, 0x800, FALSE, HEAPID_TAIL(HEAPID_FIELD_MENU));
    }
    loadBGScrToVramByFileNoReserveNegAlign(work->arc, 12, 7, 0, 0x800, FALSE, HEAPID_TAIL(HEAPID_FIELD_MENU));
#endif
}

static void CGearSw_LoadObjRes(CGearSw *work, int gender) {
    NNSG2dPaletteData *palette;
    void *file;

    work->objRes[0] = ClActSys_LoadPltt(work->arc, work->gender + 14, 1, 0, work->heapId);
    work->objRes[1] = ClActSys_LoadChars(work->arc, 16, FALSE, 1, work->heapId);
    work->objRes[2] =
        ClActSys_LoadChars(work->arc, work->gender * SKIN_COUNT + work->skin + 19, FALSE, 1, work->heapId);
    work->objRes[3] = ClActSys_LoadCellAnims(work->arc, 17, 18, work->heapId);
    work->objRes[4] = ClActSys_LoadCellAnims(work->arc, 29, 30, work->heapId);

    file = GFL_G2DIOReadNCLRArc(work->arc, 13, &palette, work->heapId);
    MIi_CpuCopy16(&((u16 *)palette->pRawData)[9 * 16], work->beaconColors, sizeof(work->beaconColors));
    GFL_HeapFree(file);

    GFL_NetMoveIcon(200, 10);
    GFL_NetSetIconScreen(FALSE, work->heapId);
}

static void CGearSw_LoadSkinChars(CGearSw *work) {
    NNSG2dCharacterData *character;
    void *file =
        GFL_ArcToolReadHeapNew(work->arc, work->gender * SKIN_COUNT + work->skin + 19, HEAPID_TAIL(work->heapId));

    NNS_G2dGetUnpackedCharacterData(file, &character);
    ClActSys_ReplaceCharData(work->objRes[2], character);
    GFL_HeapFree(file);
}

static void CGearSw_InitBG(CGearSw *work) {
    int bg;

#ifndef PAPERWHITE2
    // Paper White 2: the BGs show from the VBlank that shows Home (CGearSw_Show), with their screens: until then the
    // bezel and the page before's loading screen stay on the screen
    for (bg = 4; bg <= 7; bg++) {
        GFL_BGSysSetBGEnabled(bg, FALSE);
    }
#endif
    {
        BGSetup setup = {
            0,
            0,
            0x800,
            0,
            BGRES_256x256,
            GX_BG_COLORMODE_16,
            GX_BG_SCRBASE(0x6000),
            GX_BG_CHARBASE(0x00000),
            0x4000,
            GX_BG_EXTPLTT_01,
            0,
            GX_BG_AREAOVER_XLU,
            FALSE,
        };

        GFL_BGSysCreateBG(7, &setup, BGMODE_TEXT);
#ifdef PAPERWHITE2
        GFL_BGSysSetBGPriority(7, 3);
#else
        GFL_BGSysSetBGEnabled(7, TRUE);
        GFL_BGSysSetBGPriority(7, 3);
        GFL_BGSysFillScrArea(7, 0, 0, 0, 32, 32, BGSYS_FILL_TILE_PALETTE);
        GFL_BGSysLoadScr(7);
#endif
    }
    {
        BGSetup setup = {
            0,
            0,
            0x800,
            0,
            BGRES_256x256,
            GX_BG_COLORMODE_16,
            GX_BG_SCRBASE(0x6800),
            GX_BG_CHARBASE(0x00000),
            0x4000,
            GX_BG_EXTPLTT_01,
            0,
            GX_BG_AREAOVER_XLU,
            FALSE,
        };

        GFL_BGSysCreateBG(6, &setup, BGMODE_TEXT);
#ifdef PAPERWHITE2
        // Paper White 2: Home's art, above the picture, which shows through its clear pixels
        GFL_BGSysSetBGPriority(6, CGEAR_ART_PRIORITY);
#else
        GFL_BGSysSetBGEnabled(6, TRUE);
        GFL_BGSysSetBGPriority(6, 2);
        GFL_BGSysFillScrArea(6, 0, 0, 0, 32, 32, BGSYS_FILL_TILE_PALETTE);
        GFL_BGSysLoadScr(6);
#endif
    }
    {
        BGSetup setup = {
            0,
            0,
            0x800,
            0,
            BGRES_256x256,
            GX_BG_COLORMODE_16,
            GX_BG_SCRBASE(0x7000),
            GX_BG_CHARBASE(0x00000),
            0x4000,
            GX_BG_EXTPLTT_01,
            0,
            GX_BG_AREAOVER_XLU,
            FALSE,
        };

        GFL_BGSysCreateBG(4, &setup, BGMODE_TEXT);
#ifdef PAPERWHITE2
        GFL_BGSysSetBGPriority(4, 0);
#else
        GFL_BGSysSetBGEnabled(4, TRUE);
        GFL_BGSysSetBGPriority(4, 0);
        GFL_BGSysFillScrArea(4, 0, 0, 0, 32, 32, BGSYS_FILL_TILE_PALETTE);
        GFL_BGSysLoadScr(4);
#endif
    }
    {
        // The skin's
        BGSetup setup = {
            0,
            0,
            0x800,
            0,
            BGRES_256x256,
            GX_BG_COLORMODE_16,
            GX_BG_SCRBASE(0x7800),
            GX_BG_CHARBASE(0x04000),
            0x2000,
            GX_BG_EXTPLTT_01,
            0,
            GX_BG_AREAOVER_XLU,
            FALSE,
        };

        GFL_BGSysCreateBG(5, &setup, BGMODE_TEXT);
#ifdef PAPERWHITE2
        // Paper White 2: the picture under the art, over the merged rings
        GFL_BGSysSetBGPriority(5, 2);
#else
        GFL_BGSysSetBGEnabled(5, TRUE);
        GFL_BGSysSetBGPriority(5, 1);
        GFL_BGSysFillScrArea(5, 0, 0, 0, 32, 32, BGSYS_FILL_TILE_PALETTE);
        GFL_BGSysLoadScr(5);
#endif
    }
    G2S_BlendNone();
    GXS_SetVisibleWnd(0);
}

static void CGearSw_SetSkinBlend(CGearSw *work) {
    G2x_SetBlendAlpha_(REG_DB_BLDCNT_ADDR, GX_PLANEMASK_BG1,
                       GX_PLANEMASK_BG1 | GX_PLANEMASK_BG2 | GX_PLANEMASK_BG3 | GX_PLANEMASK_OBJ, 21, 10);
}

// The markers and the buttons. Without the beacons only the Xtransceiver's marker can be touched
static int CGearSw_GetTouchedButton(CGearSw *work) {
    TouchRect rects[MARKER_COUNT + NELEMS(sCGearSwButtonRects) + 1];
    ClActorPos pos;
    int i;
    int touched;

    for (i = 0; i < MARKER_COUNT; i++) {
        TouchRect *rect = &rects[i];

        CGearSw_GetMarkerPos(work, i, &pos);
        rect->top = TOUCH_RECT_CIRCLE;
        rect->bottom = pos.x;
        rect->left = pos.y;
        rect->right = 20;
    }
    MI_CpuCopy8(sCGearSwButtonRects, &rects[MARKER_COUNT], sizeof(sCGearSwButtonRects));
    rects[MARKER_COUNT + NELEMS(sCGearSwButtonRects)].top = TOUCH_RECT_END;
    touched = GFL_HIDGetTouchPressedRect(rects);
#ifdef PAPERWHITE2
    // Paper White 2: every button works, whatever the beacons; the status bar's time, icons and date work only while
    // editing (elsewhere they do nothing, and while editing a ring behind them isn't recoloured)
    if ((touched == TOUCH_SKIN || touched == TOUCH_CLOCK_LEFT || touched == TOUCH_CLOCK_RIGHT) && !work->editing) {
        touched = TOUCH_RECT_NONE;
    }
    // Paper White 2: the save button is hidden where the field menu has no Save
    if (touched == TOUCH_POWER && !work->saveUsable) {
        touched = TOUCH_RECT_NONE;
    }
#else
    if (touched == TOUCH_RECT_NONE || (!work->beacons && touched != TOUCH_POWER)) {
        touched = TOUCH_RECT_NONE;
    }
#endif
    return touched;
}

static int CGearSw_GetTouchedColorButton(CGearSw *work) {
    int touched;

    if (!work->beacons || !work->editing) {
        return TOUCH_RECT_NONE;
    }
    touched = GFL_HIDGetTouchPressedRect(sColorButtonRects);
    if (touched == TOUCH_RECT_NONE || touched % 2 == 0) {
        return TOUCH_RECT_NONE;
    }
    return touched / 2 + TOUCH_COLOR;
}

static void CGearSw_DragMarker(CGearSw *work) {
    u32 x;
    u32 y;

    if (!GFL_HIDGetTouchHeldPoint(&x, &y)) {
        u32 pos = CGearSw_FindMarkerPos(work, work->marker, work->touchX, work->touchY);

        if (pos != 0xff) {
            work->markerPos[work->marker] = pos;
            CGearSettings_SetColor(work->settings, work->marker, pos);
        }
        CGearSw_PlaceMarker(work, work->marker, work->markerPos[work->marker]);
        CGearSw_SetDragging(work, work->marker, FALSE);
    } else {
        work->touchX = x;
        work->touchY = y;
        CGearSw_SetMarkerPos(work, work->marker, x, y);
    }
}

static void CGearSw_UpdateTouch(CGearSw *work) {
    ClActorPos pos;
    int touched;

    if (CGearSw_IsDark(work) || work->touchAction != ACTION_NONE) {
        return;
    }
    if (work->dragging) {
        CGearSw_DragMarker(work);
        return;
    }
#ifdef PAPERWHITE2
    // Paper White 2: a page's tab, or L or R for the tab left or right of Home's, shows that page
    // (paperwhite2/cgear_pages.h)
    touched = CGearBars_GetTouchedPage();
    if (touched < 0) {
        touched = CGearBars_GetKeyedPage(CGEAR_PAGE_HOME, work->focused);
    }
    if (touched > CGEAR_PAGE_HOME && !work->editing && work->visible && FieldSubscreen_IsReady(work->subscreen)) {
        GFL_SndSEPlay(SEQ_SE_MSCL_07);
        work->settings->page = touched;
        // Home's art makes room for the next page's: nothing draws on it any more
        GFL_HeapFree(work->art);
        work->art = NULL;
        work->swap =
            CGearSwap_Create(work->arc, touched, work->skinColors[work->panels[PANEL_COUNT]], work->bars, work->heapId);
        return;
    }
    // Paper White 2: A presses the X focus's highlight as a touch would (paperwhite2/cgear_focus.h)
    touched = CGearSw_GetKeyedButton(work);
    if (touched == TOUCH_RECT_NONE) {
        if (!GFL_HIDIsTouchPressed()) {
            return;
        }
        touched = CGearSw_GetTouchedButton(work);
    }
#else
    if (!GFL_HIDIsTouchPressed()) {
        return;
    }
    touched = CGearSw_GetTouchedButton(work);
#endif
    if (touched == TOUCH_RECT_NONE) {
        touched = CGearSw_GetTouchedColorButton(work);
    }
    if (touched == TOUCH_RECT_NONE) {
        return;
    }
#ifdef PAPERWHITE2
    // Paper White 2: the survey and the log are gone
    if (touched == TOUCH_RADAR || touched == TOUCH_LOG) {
        return;
    }
    CGearSw_MoveHighlightTo(work, touched);
#endif
    GCTX_HIDSetUsingTouch(TRUE);
    switch (touched) {
    case TOUCH_MARKER:
    case TOUCH_MARKER + 1:
    case TOUCH_MARKER + 2:
#ifdef PAPERWHITE2
    case TOUCH_MARKER + 3:
    case TOUCH_MARKER + 4:
#endif
        CGearSw_GetMarkerPos(work, touched, &pos);
        work->touchX = pos.x;
        work->touchY = pos.y;
        work->marker = touched;
        if (work->editing) {
            CGearSw_SetDragging(work, touched, TRUE);
        } else {
            work->touchAction = sMarkerActions[touched];
        }
        break;
    case TOUCH_EDIT:
        GFL_SndSEPlay(SEQ_SE_MSCL_07);
        work->editing ^= TRUE;
        CGearSw_SetEditing(work, work->editing);
        break;
    case TOUCH_HELP:
#ifdef PAPERWHITE2
        // Paper White 2: the help button cycles the background pictures, and none
        GFL_SndSEPlay(SEQ_SE_MSCL_07);
        {
            int picture = (CGearSettings_GetPicture(work->settings) + 1) % (CGearSw_GetPictureCount(work) + 1);

            CGearSettings_SetPicture(work->settings, picture);
            CGearSw_ShowPicture(work, picture);
        }
#else
        work->touchAction = ACTION_HELP;
#endif
        break;
    case TOUCH_LOG:
        work->touchAction = ACTION_LOG;
        break;
    case TOUCH_RADAR:
        work->touchAction = ACTION_RADAR;
        break;
    case TOUCH_POWER:
#ifdef PAPERWHITE2
        work->touchAction = ACTION_SAVE;
#else
        work->touchAction = ACTION_POWER_OFF;
#endif
        break;
#ifdef PAPERWHITE2
    case TOUCH_TRAINER_CARD:
        work->touchAction = ACTION_TRAINER_CARD;
        break;
    case TOUCH_XTRANSCEIVER:
        work->touchAction = ACTION_XTRANSCEIVER;
        break;
    case TOUCH_OPTIONS:
        work->touchAction = ACTION_OPTIONS;
        break;
    case TOUCH_CLOCK_LEFT:
        // Paper White 2: the time toggles 24 and 12 hours, the date white and highlighted letters, on every page (the
        // bars print them again in their next update)
        GFL_SndSEPlay(SEQ_SE_MSCL_07);
        work->settings->statusBar ^= CGEAR_STATUS_BAR_12_HOUR;
        break;
    case TOUCH_CLOCK_RIGHT:
        GFL_SndSEPlay(SEQ_SE_MSCL_07);
        work->settings->statusBar ^= CGEAR_STATUS_BAR_HIGHLIGHT;
        break;
#endif
    case TOUCH_SKIN:
        GFL_SndSEPlay(SEQ_SE_MSCL_07);
        work->skin++;
        work->skin %= SKIN_COUNT;
        CGearSettings_SetSkin(work->settings, work->skin);
        CGearSw_LoadSkinChars(work);
        break;
    case TOUCH_COLOR:
    case TOUCH_COLOR + 1:
    case TOUCH_COLOR + 2:
    case TOUCH_COLOR + 3:
    case TOUCH_COLOR + 4:
    case TOUCH_COLOR + 5: {
        u8 panel = touched - TOUCH_COLOR;

        GFL_SndSEPlay(SEQ_SE_MSCL_07);
        work->panels[panel]++;
        work->panels[panel] %= 6;
        CGearSettings_SetPanel(work->settings, panel, work->panels[panel]);
        if (panel == PANEL_COUNT) {
            CGearSw_LoadSkinColors(work, work->panels[panel]);
        } else {
            CGearSw_LoadPanelColors(work, panel, work->panels[panel]);
        }
        break;
    }
    }
}

static void CGearSw_SetEditing(CGearSw *work, BOOL editing) {
    int mode;
    int i;

    if (editing) {
        CGearSw_SetActorAnim(work->actors[ACTOR_EDIT], 11);
        mode = MARKER_EDIT;
    } else {
        CGearSw_SetActorAnim(work->actors[ACTOR_EDIT], 10);
        mode = MARKER_NORMAL;
    }
    for (i = 0; i < MARKER_COUNT; i++) {
        CGearSw_SetMarkerMode(work, i, mode);
    }
}

// How far each digit of the clock is from the one before
static const u8 sClockDigitSteps[4] = { 0, 6, 9, 6 };

// The actors from ACTOR_CLOCK on
// clang-format off
static const CGearSwActorData sActorData[ACTOR_COUNT - ACTOR_CLOCK] = {
#ifdef PAPERWHITE2
    // Paper White 2: the battery under the clock's digits, in front of its circle (its cells no longer have a circle
    // of their own), and the right-hand circle drawn by the clock's colonless frame
    { 1, 48, 22, 1, 2, 0 },   { 5, 48, 22, 1, 1, 0 },   { 1, 208, 22, 1, 2, 0 },
    { 0, 201, 13, 1, 1, 0 },  { 0, 207, 13, 1, 1, 0 },  { 0, 201, 23, 1, 1, 0 },  { 0, 207, 23, 1, 1, 0 },
    { 21, 128, 10, 1, 1, 0 },
    // Paper White 2: the buttons up the sides of the circle, under the status bar: save (power) at the left side's
    // bottom, help and edit up the right side; the trainer card and the Xtransceiver up the left side and the
    // options at the right side's bottom
    { 6, SIDE_BUTTON_LEFT_X, SIDE_BUTTON_LOW_Y, 1, 1, 0 },
    { 8, SIDE_BUTTON_RIGHT_MIDDLE_X, SIDE_BUTTON_MIDDLE_Y, 1, 1, 0 },
    { 10, SIDE_BUTTON_RIGHT_X, SIDE_BUTTON_HIGH_Y, 1, 1, 0 },
    { ANIM_TRAINER_CARD_BUTTON, SIDE_BUTTON_LEFT_X, SIDE_BUTTON_HIGH_Y, 1, 1, 0 },
    { ANIM_XTRANSCEIVER_BUTTON, SIDE_BUTTON_LEFT_MIDDLE_X, SIDE_BUTTON_MIDDLE_Y, 1, 1, 0 },
    { ANIM_OPTIONS_BUTTON, SIDE_BUTTON_RIGHT_X, SIDE_BUTTON_LOW_Y, 1, 1, 0 },
    { 12, 35, 160, 1, 1, 0 }, { 3, 128, 96, 1, 7, 0 },
#else
    { 1, 48, 22, 1, 2, 0 },   { 5, 208, 22, 1, 2, 0 },  { 21, 128, 10, 1, 1, 0 }, { 6, 200, 180, 1, 1, 0 },
    { 8, 215, 163, 1, 1, 0 }, { 10, 228, 144, 1, 1, 0 }, { 12, 35, 160, 1, 1, 0 }, { 3, 128, 96, 1, 7, 0 },
#endif
    { 16, 128, 86, 1, 7, 0 }, { 0, 68, 60, 1, 5, 1 },   { 22, 68, 60, 1, 6, 0 },  { 1, 128, 164, 1, 5, 1 },
    { 23, 128, 164, 1, 6, 0 }, { 2, 188, 60, 1, 5, 1 },  { 24, 188, 60, 1, 6, 0 },
#ifdef PAPERWHITE2
    // Paper White 2: the green and purple markers
    { 3, 68, 132, 1, 5, 1 },  { 32, 68, 132, 1, 6, 0 }, { 4, 188, 132, 1, 5, 1 }, { 33, 188, 132, 1, 6, 0 },
#endif
    { 28, 68, 60, 1, 3, 0 },
};

// clang-format on

static const CGearSwMarkerPos sMarkerPositions[MARKER_POS_COUNT] = {
    { 16, 96, 4 },
    { 40, 96, 3 },
    { 60, 96, 2 },
    { 196, 96, 2 },
    { 216, 96, 3 },
    { 240, 96, 4 },
    { 128, 64, 0 },
    { 128, 128, 0 },
    { 128, 144, 1 },
    { 128, 164, 2 },
    { 128, 184, 3 },
    { 52, 52, 3 },
    { 68, 60, 2 },
    { 88, 72, 1 },
    { 168, 120, 1 },
    { 188, 132, 2 },
    { 204, 140, 3 },
    { 52, 140, 3 },
    { 68, 132, 2 },
    { 88, 120, 1 },
    { 168, 72, 1 },
    { 188, 60, 2 },
    { 204, 52, 3 },
    { 84, 20, 3 },
    { 96, 36, 2 },
    { 104, 56, 1 },
    { 112, 68, 0 },
    { 144, 124, 0 },
    { 152, 136, 1 },
    { 160, 156, 2 },
    { 172, 172, 3 },
    { 84, 172, 3 },
    { 96, 156, 2 },
    { 104, 136, 1 },
    { 112, 124, 0 },
    { 144, 68, 0 },
    { 152, 56, 1 },
    { 160, 36, 2 },
    { 172, 20, 3 },
    { 128, 48, 1 },
    { 32, 40, 4 },
    { 224, 40, 4 },
#ifdef PAPERWHITE2
    // Paper White 2: the middle, the two inner rings at its sides, and the outer ring at the bottom left
    { 128, 96, 0 },
    { 96, 96, 0 },
    { 160, 96, 0 },
    { 80, 96, 1 },
    { 176, 96, 1 },
    { 32, 152, 4 },
#endif
};

static const ClActSurfaceSetup sSurfaceSetup = { 0, 0, 256, 192, 1, 2 };

#ifndef PAPERWHITE2
// The battery icon's frame, by the DSi's battery level
static u8 sBatteryFrames[8] = { 0, 0, 1, 1, 2, 3 };
#endif

static ClActor *CGearSw_AddActor(CGearSw *work, s16 x, s16 y, u8 anim, u8 bgPriority, u8 priority, u8 res) {
    ClActorSetup setup;
    ClActor *actor;

    setup.x = x;
    setup.y = y;
    setup.sequence = anim;
    setup.priority = priority;
    setup.bgPriority = bgPriority;
    actor = ClActor_Create(work->unit, work->objRes[1 + res], work->objRes[0], work->objRes[3 + res], &setup, 0,
                           work->heapId);
    ClActor_SetVisible(actor, FALSE);
    ClActor_SetAutoAnim(actor, TRUE);
    ClActor_SetDrawAnim(actor, FALSE);
    return actor;
}

// A marker is two actors, its base and its lamp
static void CGearSw_SetMarkerMode(CGearSw *work, int marker, int mode) {
    int actor = ACTOR_MARKER + marker * 2;

    switch (mode) {
    case MARKER_NORMAL:
        CGearSw_SetActorAnim(work->actors[actor], marker);
        ClActor_SetVisible(work->actors[actor], TRUE);
#ifdef PAPERWHITE2
        CGearSw_SetActorAnim(work->actors[actor + 1], sMarkerBaseAnims[marker]);
#else
        CGearSw_SetActorAnim(work->actors[actor + 1], marker + 22);
#endif
        ClActor_SetPriority(work->actors[actor + 1], 6);
        ClActor_SetDrawAnim(work->actors[actor + 1], FALSE);
        ClActor_SetVisible(work->actors[actor + 1], TRUE);
        break;
    case MARKER_EDIT:
        CGearSw_SetActorAnim(work->actors[actor], marker);
        ClActor_SetVisible(work->actors[actor], TRUE);
#ifdef PAPERWHITE2
        CGearSw_SetActorAnim(work->actors[actor + 1], sMarkerEditAnims[marker]);
#else
        CGearSw_SetActorAnim(work->actors[actor + 1], marker + 25);
#endif
        ClActor_SetPriority(work->actors[actor + 1], 6);
        ClActor_SetDrawAnim(work->actors[actor + 1], TRUE);
        ClActor_SetVisible(work->actors[actor + 1], TRUE);
        break;
    case MARKER_DRAG:
        ClActor_SetVisible(work->actors[actor], FALSE);
#ifdef PAPERWHITE2
        CGearSw_SetActorAnim(work->actors[actor + 1], sMarkerEditAnims[marker]);
#else
        CGearSw_SetActorAnim(work->actors[actor + 1], marker + 25);
#endif
        ClActor_SetPriority(work->actors[actor + 1], 0);
        ClActor_SetDrawAnim(work->actors[actor + 1], TRUE);
        ClActor_SetVisible(work->actors[actor + 1], TRUE);
        break;
    }
}

static void CGearSw_GetMarkerPos(CGearSw *work, int marker, ClActorPos *pos) {
    ClActor_GetSurfacePos(work->actors[ACTOR_MARKER + marker * 2], pos, 0);
}

static void CGearSw_SetMarkerPos(CGearSw *work, int marker, s16 x, s16 y) {
    int i;

    for (i = 0; i < 2; i++) {
        CGearSw_SetActorPos(work->actors[ACTOR_MARKER + marker * 2 + i], x, y);
    }
}

static void CGearSw_SetMarkerVisible(CGearSw *work, int marker, BOOL visible) {
    int i;

    for (i = 0; i < 2; i++) {
        ClActor_SetVisible(work->actors[ACTOR_MARKER + marker * 2 + i], visible);
    }
}

static void CGearSw_SetActorPos(ClActor *actor, s16 x, s16 y) {
    ClActorPos pos;

    pos.x = x;
    pos.y = y;
    ClActor_SetSurfacePos(actor, &pos, 0);
}

static void CGearSw_SetActorAnim(ClActor *actor, u32 anim) {
    ClActor_SetSequence(actor, anim);
    ClActor_RestartAnim(actor);
}

static void CGearSw_AddActors(CGearSw *work) {
    int i;
    int x;

#ifndef PAPERWHITE2
    // Paper White 2: the OBJs show from the VBlank that shows Home (CGearSw_Show)
    GFL_BGSysSetBGEnabledB(GX_PLANEMASK_OBJ, TRUE);
#endif
    x = 33;
    for (i = 0; i < 4; i++) {
        x += sClockDigitSteps[i];
        work->actors[ACTOR_CLOCK_DIGIT + i] = CGearSw_AddActor(work, x, 18, 0, 1, 1, 0);
        ClActor_SetAutoAnim(work->actors[ACTOR_CLOCK_DIGIT + i], FALSE);
    }
    for (i = 0; i < ACTOR_COUNT - ACTOR_CLOCK; i++) {
        work->actors[ACTOR_CLOCK + i] =
            CGearSw_AddActor(work, sActorData[i].x, sActorData[i].y, sActorData[i].anim, sActorData[i].bgPriority,
                             sActorData[i].priority, sActorData[i].res);
    }
    ClActor_SetAutoAnim(work->actors[ACTOR_CLOCK], FALSE);
#ifdef PAPERWHITE2
    // Paper White 2: the clock's frame without the colon is the bare circle, and the date's digits are set by the
    // clock's update
    ClActor_SetAutoAnim(work->actors[ACTOR_RIGHT_CIRCLE], FALSE);
    ClActor_SetAnimFrame(work->actors[ACTOR_RIGHT_CIRCLE], 1);
    for (i = 0; i < 4; i++) {
        ClActor_SetAutoAnim(work->actors[ACTOR_DATE_DIGIT + i], FALSE);
    }
    // Paper White 2: no survey button and no log in the middle. They are kept off the screen rather than hidden,
    // since the original shows and hides them in many places
    CGearSw_SetActorPos(work->actors[ACTOR_RADAR], -128, 160);
    CGearSw_SetActorPos(work->actors[ACTOR_LOGO], -128, 96);
    CGearSw_SetActorPos(work->actors[ACTOR_NOTICE], -128, 86);
    // Paper White 2: no clock, date or battery circles, and no title strip: the status bar shows the time and date
    for (i = ACTOR_CLOCK_DIGIT; i <= ACTOR_TITLE; i++) {
        CGearSw_SetActorPos(work->actors[i], -128, 22);
    }
#endif
    if (OS_IsRunOnTwl()) {
        CGearSw_SetActorAnim(work->actors[ACTOR_BATTERY], 4);
    }
    ClActor_SetDrawAnim(work->actors[ACTOR_TOUCH], TRUE);
    CGearSw_UpdateClock(work);
}

static void CGearSw_SetActorsVisible(CGearSw *work, BOOL visible) {
    int i;

    for (i = 0; i < TOUCH_EFFECT_COUNT; i++) {
        if (work->touchEffects[i].actor != NULL) {
            ClActor_SetVisible(work->touchEffects[i].actor, visible);
        }
    }
    for (i = 0; i < ACTOR_TOUCH; i++) {
        if (work->actors[i] != NULL) {
            // Without the beacons only the clock, the battery and the power button show
            if (i > ACTOR_POWER) {
                if (work->beacons || !visible) {
                    ClActor_SetVisible(work->actors[i], visible);
                }
            } else {
                ClActor_SetVisible(work->actors[i], visible);
            }
        }
    }
    if (!work->noticeShown) {
        ClActor_SetVisible(work->actors[ACTOR_NOTICE], FALSE);
    }
#ifdef PAPERWHITE2
    // Paper White 2: the save button is hidden where the field menu has no Save (CGearSw_UpdateUsable)
    if (!work->saveUsable) {
        ClActor_SetVisible(work->actors[ACTOR_POWER], FALSE);
    }
#endif
    if (visible == TRUE) {
        CGearSw_UpdateClock(work);
    }
}

static void CGearSw_HidePanels(CGearSw *work) {
    CGearSw_BlendPanels(work);
    CGearSw_TurnLampsOff(work);
    CGearSw_SetActorsVisible(work, FALSE);
}

static void CGearSw_ShowPanels(CGearSw *work) {
    CGearSw_SetNotice(work, NOTICE_NONE);
    GFL_TCBExMgrFreeTasks(work->tcbExMgr);
    CGearSw_SetActorsVisible(work, TRUE);
    CGearSw_LoadColors(work);
}

// The panels flash one after the other, once the screen shows
static BOOL CGearSw_FlashPanels(CGearSw *work) {
    int i;

    switch (work->panelSeq) {
    case 0:
        CGearSw_HidePanels(work);
        work->panelSeq++;
        break;
    case 1:
        if (CGearSw_IsScreenShown(work)) {
            work->panelTasks = 0;
            for (i = 0; i < PANEL_COUNT; i++) {
                CGearSw_AddPanelTask(work, FALSE, i, work->panels[i], i * 3, &work->panelTasks);
            }
            work->panelSeq++;
        }
        break;
    case 2:
        if (work->panelTasks == 0) {
            return TRUE;
        }
        break;
    }
    return FALSE;
}

// The panels appear from the outermost in
static BOOL CGearSw_OpenPanels(CGearSw *work) {
    int i;

    switch (work->panelSeq) {
    case 0:
        work->panelTasks = 0;
        for (i = PANEL_COUNT - 1; i >= 0; i--) {
            CGearSw_AddPanelTask(work, TRUE, i, work->panels[i], (PANEL_COUNT - 1 - i) * 3, &work->panelTasks);
        }
        work->panelSeq++;
        break;
    case 1:
        if (work->panelTasks == 0) {
            CGearSw_ShowPanels(work);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

static void CGearSw_AddPanelTask(CGearSw *work, u8 appear, u8 panel, u8 color, u8 delay, u32 *counter) {
    CGearSwPanelTask *task =
        GFL_TCBExGetData(GFL_TCBExMgrAddTask(work->tcbExMgr, CGearSw_PanelTask, sizeof(CGearSwPanelTask), 0));

    MI_CpuFill8(task, 0, sizeof(CGearSwPanelTask));
    task->work = work;
    task->appear = appear;
    task->panel = panel;
    task->color = color;
    task->delay = delay;
    task->fraction = -16;
    task->target = 0;
    task->step = 2;
    CGearSw_LoadPanelColors(work, panel, color);
    CGearSw_BlendPanel(work, panel, 16, sDarkColors[work->gender]);
    if (counter != NULL) {
        task->counter = counter;
        (*task->counter)++;
    }
}

static void CGearSw_PanelTask(TCBEx *task, void *data) {
    CGearSwPanelTask *panelTask = data;
    CGearSw *work = panelTask->work;
    u16 colors[2];
    int fraction;
    int alpha;
    int index;

    colors[0] = 0x7fff;
    colors[1] = sDarkColors[work->gender];
    switch (panelTask->seq) {
    case 0:
        if (panelTask->delay-- == 0) {
            panelTask->seq++;
        }
        break;
    case 1:
        panelTask->fraction += panelTask->step;
        fraction = panelTask->fraction;
        alpha = fraction < 0 ? -fraction : fraction;
        index = fraction > 0 ? 0 : 1;
        CGearSw_BlendPanel(work, panelTask->panel, alpha, colors[index]);
        if (panelTask->fraction == panelTask->target) {
            if (!panelTask->appear) {
                panelTask->step = -2;
                panelTask->target = -16;
            } else {
                panelTask->step = 0;
                panelTask->target = 0;
                CGearSw_SetPanelVisible(work, panelTask->panel, TRUE);
            }
            panelTask->seq++;
        }
        break;
    case 2:
        panelTask->fraction += panelTask->step;
        fraction = panelTask->fraction;
        alpha = fraction < 0 ? -fraction : fraction;
        index = fraction > 0 ? 0 : 1;
        CGearSw_BlendPanel(work, panelTask->panel, alpha, colors[index]);
        if (panelTask->fraction != panelTask->target) {
            break;
        }
        // fallthrough
    default:
        if (panelTask->counter != NULL) {
            (*panelTask->counter)--;
        }
        GFL_TCBExRequestEnd(task);
        break;
    }
}

static void CGearSw_SetNoticeGlow(CGearSw *work, u8 fraction) {
#ifdef PAPERWHITE2
    // Paper White 2: the first panel's colours in its merged row (CGearSw_LoadRings)
    PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_BG, HOME_PANEL_COLOUR(0), 3, fraction, 0x7fff);
#else
    PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_BG, 17, 3, fraction, 0x7fff);
#endif
}

static void CGearSw_StartNoticeGlow(CGearSw *work) {
    TCBEx *task;
    CGearSwNoticeTask *noticeTask;

    if (work->noticeTask != NULL) {
        work->newNotice = TRUE;
        return;
    }
    task = GFL_TCBExMgrAddTask(work->tcbExMgr, CGearSw_NoticeTask, sizeof(CGearSwNoticeTask), 0);
    noticeTask = GFL_TCBExGetData(task);
    MI_CpuFill8(noticeTask, 0, sizeof(CGearSwNoticeTask));
    noticeTask->work = work;
    noticeTask->unk5 = 2;
    noticeTask->fraction = 0;
    noticeTask->max = 10;
    noticeTask->step = 1;
    work->noticeTask = task;
    work->newNotice = TRUE;
}

static void CGearSw_StopNoticeGlow(CGearSw *work) {
    if (work->noticeTask == NULL) {
        work->newNotice = FALSE;
        return;
    }
    CGearSw_SetNoticeGlow(work, 0);
    GFL_TCBExRequestEnd(work->noticeTask);
    work->noticeTask = NULL;
    work->newNotice = FALSE;
}

static void CGearSw_NoticeTask(TCBEx *task, void *data) {
    CGearSwNoticeTask *noticeTask = data;
    CGearSw *work = noticeTask->work;

    if (!CGearSw_IsDarkOrChanging(work)) {
        noticeTask->fraction += noticeTask->step;
        CGearSw_SetNoticeGlow(work, noticeTask->fraction);
        if (noticeTask->fraction == 0 || noticeTask->fraction == noticeTask->max) {
            noticeTask->step *= -1;
        }
    }
}

#ifndef PAPERWHITE2
// Shows the favorite colors of the players the last beacons came from
static void CGearSw_UpdateBeacons(CGearSw *work) {
    int beaconNo;
    int shown = 0;
    int index;
    int i;

    if (!work->beacons) {
        return;
    }
    if (CGearSw_IsCalled(work)) {
        return;
    }
    beaconNo = GameBeaconSys_GetReceiveCount();
    if (!work->newBeacon) {
        index = 0;
        if (GameBeaconSys_GetNextNew(&index) != 30) {
            work->newBeacon = TRUE;
        }
    }
    beaconNo--;
    for (i = 0; i < 30; i++) {
        if (shown >= BEACON_COUNT) {
            break;
        }
        if (beaconNo < 0) {
            PaletteFade_LoadData(work->fade, &work->beaconColors[16], PALFADE_BUFFER_SUB_OBJ, 0x51 + shown, 2);
            shown++;
        } else {
            GameBeacon *beacon = GameBeaconSys_GetRecent(beaconNo);

            if (beacon != NULL) {
                PaletteFade_LoadData(work->fade, &work->beaconColors[GameBeacon_GetFavoriteColor(beacon)],
                                     PALFADE_BUFFER_SUB_OBJ, 0x51 + shown, 2);
                if (!work->noticeShown) {
                    work->noticeShown = TRUE;
                    ClActor_SetVisible(work->actors[ACTOR_NOTICE], TRUE);
                }
                shown++;
            }
            beaconNo--;
        }
    }
}
#endif

static void CGearSw_LoadSkinColors(CGearSw *work, int color) {
    PaletteFade_LoadData(work->fade, work->skinColors[color], PALFADE_BUFFER_SUB_BG, 0,
                         sizeof(work->skinColors[color]));
#ifdef PAPERWHITE2
    // Paper White 2: the art's theme colours follow the bezel's (paperwhite2/cgear_bars.h)
    if (work->art != NULL) {
        u16 theme[CGEAR_THEME_COUNT];
        int i;

        CGearTheme_Read(work->skinColors[color], theme);
        for (i = 0; i < work->art->paletteCount; i++) {
            PaletteFade_LoadData(work->fade, theme, PALFADE_BUFFER_SUB_BG, (CGEAR_ROW_ART + i) * 16 + CGEAR_THEME_FIRST,
                                 sizeof(theme));
        }
    }
#endif
}

static void CGearSw_LoadMarkerColors(CGearSw *work, int marker, int color) {
    u16 *colors = work->panelColors[color];

#ifdef PAPERWHITE2
    PaletteFade_LoadData(work->fade, &colors[3], PALFADE_BUFFER_SUB_OBJ, sMarkerPalettes[marker] * 16 + 1, 6);
#else
    PaletteFade_LoadData(work->fade, &colors[3], PALFADE_BUFFER_SUB_OBJ, marker * 16 + 0x21, 6);
#endif
}

static void CGearSw_LoadPanelColors(CGearSw *work, u8 panel, u8 color) {
    u16 *colors = work->panelColors[color];
    int i;

#ifdef PAPERWHITE2
    // Paper White 2: in the panel's merged row; with the C-Gear off its rings keep the off screen's grey
    // (CGearSw_LoadRings), as the off screen's own row did
    if (work->beacons) {
        PaletteFade_LoadData(work->fade, colors, PALFADE_BUFFER_SUB_BG, HOME_PANEL_COLOUR(panel), 6);
    }
#else
    PaletteFade_LoadData(work->fade, colors, PALFADE_BUFFER_SUB_BG, panel * 3 + 0x11, 6);
#endif
    for (i = 0; i < MARKER_COUNT; i++) {
        if (panel == CGearSw_GetMarkerPanel(work, i)) {
            CGearSw_LoadMarkerColors(work, i, color);
        }
    }
    switch (panel) {
    case 2:
        PaletteFade_LoadData(work->fade, &colors[3], PALFADE_BUFFER_SUB_OBJ, 4, 6);
        PaletteFade_LoadData(work->fade, &colors[6], PALFADE_BUFFER_SUB_OBJ, 0x14, 6);
        break;
    case 4:
        PaletteFade_LoadData(work->fade, &colors[3], PALFADE_BUFFER_SUB_OBJ, 1, 6);
        PaletteFade_LoadData(work->fade, &colors[6], PALFADE_BUFFER_SUB_OBJ, 0x11, 6);
        break;
    }
}

static void CGearSw_BlendPanel(CGearSw *work, u8 panel, u8 fraction, u16 color) {
    int i;

#ifdef PAPERWHITE2
    // Paper White 2: the panel's colours in its merged row (CGearSw_LoadRings)
    PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_BG, HOME_PANEL_COLOUR(panel), 3, fraction, color);
#else
    PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_BG, panel * 3 + ((1 - work->beacons) * 16 + 0x11), 3,
                            fraction, color);
#endif
    for (i = 0; i < MARKER_COUNT; i++) {
        if (panel == CGearSw_GetMarkerPanel(work, i)) {
#ifdef PAPERWHITE2
            // Paper White 2: the marker's own row (sMarkerPalettes), the green and purple ones' 7 and 8 too (audit
            // 2026-12-20)
            PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ, sMarkerPalettes[i] * 16 + 1, 3, fraction,
                                    color);
#else
            // BUG: the panel's row, not the marker's (CGearSw_LoadMarkerColors): a marker on panel 0 or 1 blends
            // another marker's row, and one on panel 3 or 4 rows 5 or 6
#ifdef BUGFIX
            PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ, i * 16 + 0x21, 3, fraction, color);
#else
            PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ, panel * 16 + 0x21, 3, fraction, color);
#endif
#endif
        }
    }
    switch (panel) {
    case 2:
        PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ, 4, 3, fraction, color);
        PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ, 0x14, 3, fraction, color);
        break;
    case 4:
        PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ, 1, 3, fraction, color);
        PaletteFade_BlendBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ, 0x11, 3, fraction, color);
        break;
    }
}

// Shows what is on a panel
static void CGearSw_SetPanelVisible(CGearSw *work, int panel, BOOL visible) {
    int i;

    if (work->beacons) {
        for (i = 0; i < MARKER_COUNT; i++) {
            if (panel == CGearSw_GetMarkerPanel(work, i)) {
                CGearSw_SetMarkerVisible(work, i, visible);
            }
        }
    }
    switch (panel) {
    case 0:
        if (work->beacons) {
            ClActor_SetVisible(work->actors[ACTOR_LOGO], visible);
            if (work->noticeShown) {
                ClActor_SetVisible(work->actors[ACTOR_NOTICE], visible);
            }
        }
        break;
    case 2:
        ClActor_SetVisible(work->actors[ACTOR_TITLE], visible);
        break;
    case 4:
        for (i = 0; i <= ACTOR_RADAR; i++) {
            if (i == ACTOR_TITLE) {
                continue;
            }
            if (!work->beacons && i > ACTOR_POWER) {
                continue;
            }
#ifdef PAPERWHITE2
            // Paper White 2: the save button stays hidden where the field menu has no Save (CGearSw_SetActorsVisible;
            // audit 2026-12-20)
            if (i == ACTOR_POWER && !work->saveUsable) {
                continue;
            }
#endif
            ClActor_SetVisible(work->actors[i], visible);
        }
        break;
    }
}

static void CGearSw_LoadColors(CGearSw *work) {
    int i;

    for (i = 0; i < PANEL_COUNT + 1; i++) {
        work->panels[i] = CGearSettings_GetPanel(work->settings, (u8)i);
        if (i < PANEL_COUNT) {
            CGearSw_LoadPanelColors(work, i, work->panels[i]);
        } else {
            CGearSw_LoadSkinColors(work, work->panels[i]);
        }
    }
}

static void CGearSw_BlendPanels(CGearSw *work) {
    int i;

    CGearSw_LoadColors(work);
    for (i = 0; i < PANEL_COUNT; i++) {
        CGearSw_BlendPanel(work, i, 16, sDarkColors[work->gender]);
    }
}

static u8 CGearSw_GetMarkerPanel(CGearSw *work, int marker) {
    return sMarkerPositions[work->markerPos[marker]].panel;
}

static void CGearSw_PlaceMarker(CGearSw *work, int marker, int pos) {
    const CGearSwMarkerPos *data;

    work->markerPos[marker] = pos;
    data = &sMarkerPositions[pos];
    CGearSw_SetMarkerPos(work, marker, data->x, data->y);
    CGearSw_LoadMarkerColors(work, marker, work->panels[data->panel]);
}

#ifdef PAPERWHITE2
// Paper White 2: the green and purple markers' first places, below the red and the yellow, and the blue's in the
// middle, its original place being under the tab bar
static const u8 sDefaultMarkerPos[MARKER_COUNT] = { 12, 21, 42, 18, 15 };

// Paper White 2: the places a marker can't take: under the status bar or the tab bar, or at the buttons up the sides
#define MARKER_TOP_MIN 36
#define MARKER_BOTTOM_MAX 156
#define MARKER_LEFT_MIN 24
#define MARKER_RIGHT_MAX 232

static BOOL CGearSw_IsPlaceCovered(u32 pos) {
    const CGearSwMarkerPos *place = &sMarkerPositions[pos];

    return place->y < MARKER_TOP_MIN || place->y > MARKER_BOTTOM_MAX || place->x < MARKER_LEFT_MIN ||
           place->x > MARKER_RIGHT_MAX;
}

// A marker without a place yet takes its default, or the first place that no marker placed before it is near
static u8 CGearSw_GetFreeMarkerPos(CGearSw *work, int marker) {
    int pos = sDefaultMarkerPos[marker];
    int tries;
    int i;

    for (tries = 0; tries < MARKER_POS_COUNT; tries++) {
        if (CGearSw_IsPlaceCovered(pos)) {
            pos = tries;
            continue;
        }
        for (i = 0; i < marker; i++) {
            const CGearSwMarkerPos *other = &sMarkerPositions[work->markerPos[i]];

            if (CGearSw_GetDistance(other->x, other->y, sMarkerPositions[pos].x, sMarkerPositions[pos].y) <=
                FX32_CONST(40)) {
                break;
            }
        }
        if (i == marker) {
            break;
        }
        pos = tries;
    }
    return pos;
}
#endif

static void CGearSw_PlaceMarkers(CGearSw *work) {
    int i;

    for (i = 0; i < MARKER_COUNT; i++) {
        work->markerPos[i] = CGearSettings_GetColor(work->settings, i);
#ifdef PAPERWHITE2
        // A marker with no place yet, or under the bars or the buttons since the pages came, takes a free one
        if (work->markerPos[i] >= MARKER_POS_COUNT || CGearSw_IsPlaceCovered(work->markerPos[i])) {
            work->markerPos[i] = CGearSw_GetFreeMarkerPos(work, i);
            CGearSettings_SetColor(work->settings, i, work->markerPos[i]);
        }
#endif
        CGearSw_PlaceMarker(work, i, work->markerPos[i]);
    }
}

static fx32 CGearSw_GetDistance(int x1, int y1, int x2, int y2) {
    VecFx32 a;
    VecFx32 b;

    a.x = FX32_CONST(x1);
    a.y = FX32_CONST(y1);
    a.z = 0;
    b.x = FX32_CONST(x2);
    b.y = FX32_CONST(y2);
    b.z = 0;
    return VEC_Distance(&a, &b);
}

// Whether another marker is too close to a point for this one to be there
static BOOL CGearSw_IsMarkerNear(CGearSw *work, int marker, int x, int y) {
    ClActorPos pos;
    int i;

    for (i = 0; i < MARKER_COUNT; i++) {
        if (i == marker) {
            continue;
        }
        CGearSw_GetMarkerPos(work, i, &pos);
        if (CGearSw_GetDistance(pos.x, pos.y, x, y) <= FX32_CONST(40)) {
            return TRUE;
        }
    }
    return FALSE;
}

// The free place nearest to a point, or 0xff if none is near
static u32 CGearSw_FindMarkerPos(CGearSw *work, int marker, u8 x, u8 y) {
    fx32 nearestDistance = 0x7fffffff;
    int nearest;
    u32 i;

    for (i = 0; i < MARKER_POS_COUNT; i++) {
        const CGearSwMarkerPos *pos = &sMarkerPositions[i];

#ifdef PAPERWHITE2
        if (CGearSw_IsPlaceCovered(i)) {
            continue;
        }
#endif
        if (!CGearSw_IsMarkerNear(work, marker, pos->x, pos->y)) {
            fx32 distance = CGearSw_GetDistance(pos->x, pos->y, x, y);

            if (distance < nearestDistance) {
                nearestDistance = distance;
                nearest = i;
            }
        }
    }
    if (nearestDistance > FX32_CONST(32)) {
        return 0xff;
    }
    return (u8)nearest;
}

static void CGearSw_SetDragging(CGearSw *work, int marker, BOOL dragging) {
    int i;

    work->dragging = dragging;
    if (dragging) {
        for (i = 0; i < MARKER_COUNT; i++) {
            if (marker == i) {
                CGearSw_SetMarkerMode(work, i, MARKER_DRAG);
            } else {
                CGearSw_SetMarkerMode(work, i, MARKER_NORMAL);
            }
        }
    } else {
        for (i = 0; i < MARKER_COUNT; i++) {
            CGearSw_SetMarkerMode(work, i, MARKER_EDIT);
        }
    }
}

static void CGearSw_InitGraphics(CGearSw *work, BOOL startup) {
    int i;

    work->gender = getTrainerGender(GetGameDataPlayerInfo(work->gameData)) & 1;
    work->skin = CGearSettings_GetSkin(work->settings);
    for (i = 0; i < PANEL_COUNT + 1; i++) {
        work->panels[i] = CGearSettings_GetPanel(work->settings, (u8)i);
    }
#ifdef PAPERWHITE2
    // Paper White 2: room for the actors Home makes (its own, the touch effects and the status icons: 39), not 84 (228
    // bytes each), so that a page change from Home, which reads the next page's art while Home is still up, keeps
    // the touch screen's heap clear of its end (design/cgear.md, "The page changes' heap")
    work->unit = ClActUnit_Create(ACTOR_COUNT + TOUCH_EFFECT_COUNT + CGEAR_STATUS_ICON_COUNT, 0, work->heapId);
#else
    work->unit = ClActUnit_Create(84, 0, work->heapId);
#endif
    work->renderer = ClActRenderer_Create(&sSurfaceSetup, 1, work->heapId);
    ClActUnit_SetRenderer(work->unit, work->renderer);
    ClActUnit_SetVisibleAnimOnly(work->unit, TRUE);
    CGearSw_LoadBG(work, work->gender, work->skin, TRUE);
    CGearSw_LoadObjRes(work, work->gender);
    CGearSw_AddActors(work);
    if (startup) {
        CGearSw_SetActorsVisible(work, FALSE);
    } else {
        CGearSw_SetActorsVisible(work, TRUE);
    }
}

static void CGearSw_FreeObjects(CGearSw *work) {
    int i;

    CGearSw_ShowPanels(work);
    for (i = 0; i < ACTOR_COUNT; i++) {
        if (work->actors[i] != NULL) {
            ClActor_Delete(work->actors[i]);
            work->actors[i] = NULL;
        }
    }
    for (i = 0; i < TOUCH_EFFECT_COUNT; i++) {
        if (work->touchEffects[i].actor != NULL) {
            ClActor_Delete(work->touchEffects[i].actor);
            work->touchEffects[i].actor = NULL;
        }
    }
    ClActSys_FreeCellAnims(work->objRes[4]);
    ClActSys_FreeCellAnims(work->objRes[3]);
    ClActSys_FreeChars(work->objRes[2]);
    ClActSys_FreeChars(work->objRes[1]);
    ClActSys_FreePltt(work->objRes[0]);
}

static void CGearSw_ExitGraphics(CGearSw *work) {
    CGearSw_FreeObjects(work);
    ClActRenderer_Delete(work->renderer);
    ClActUnit_Delete(work->unit);
#ifdef PAPERWHITE2
    // Paper White 2: changing pages, the bezel and the loading screen stay on the screen for the next page
    if (!FieldSubscreen_IsCGearPageChange(work->subscreen)) {
        GFL_BGSysSetBGEnabled(7, FALSE);
        GFL_BGSysSetBGEnabled(6, FALSE);
        GFL_BGSysSetBGEnabled(5, FALSE);
        GFL_BGSysSetBGEnabled(4, FALSE);
    }
#else
    GFL_BGSysSetBGEnabled(7, FALSE);
    GFL_BGSysSetBGEnabled(6, FALSE);
    GFL_BGSysSetBGEnabled(5, FALSE);
    GFL_BGSysSetBGEnabled(4, FALSE);
#endif
    GFL_BGSysReleaseBG(5);
    GFL_BGSysReleaseBG(4);
    GFL_BGSysReleaseBG(6);
    GFL_BGSysReleaseBG(7);
}

#ifndef PAPERWHITE2
static u8 CGearSw_GetBatteryFrame(void) {
    return sBatteryFrames[GCTX_HIDGetBatteryLevel()];
}
#endif

static void CGearSw_UpdateClock(CGearSw *work) {
#ifdef PAPERWHITE2
    // Paper White 2: nothing: the time, the date and the battery are the status bar's (paperwhite2_cgear_bars.c,
    // the battery's dots from the same level and table), and the clock's, the date's and the battery's actors are kept
    // off the screen (CGearSw_InitGraphics)
#else
    RTCTime time;
    ClActor *actor;
    int frame;

    RTC_GetCachedTime(&time);
    frame = time.hour / 12 + 1;
    if (frame != ClActor_GetSequence(work->actors[ACTOR_CLOCK])) {
        CGearSw_SetActorAnim(work->actors[ACTOR_CLOCK], frame);
    }
    actor = work->actors[ACTOR_CLOCK_DIGIT];
    frame = time.hour / 10;
    if (frame != ClActor_GetAnimFrame(actor)) {
        ClActor_SetAnimFrame(actor, frame);
    }
    actor = work->actors[ACTOR_CLOCK_DIGIT + 1];
    frame = time.hour % 10;
    if (frame != ClActor_GetAnimFrame(actor)) {
        ClActor_SetAnimFrame(actor, frame);
    }
    // The colon blinks
    frame = time.second & 1;
    actor = work->actors[ACTOR_CLOCK];
    if (frame != ClActor_GetAnimFrame(actor)) {
        ClActor_SetAnimFrame(actor, frame);
    }
    actor = work->actors[ACTOR_CLOCK_DIGIT + 2];
    frame = time.minute / 10;
    if (frame != ClActor_GetAnimFrame(actor)) {
        ClActor_SetAnimFrame(actor, frame);
    }
    actor = work->actors[ACTOR_CLOCK_DIGIT + 3];
    frame = time.minute % 10;
    if (frame != ClActor_GetAnimFrame(actor)) {
        ClActor_SetAnimFrame(actor, frame);
    }
    actor = work->actors[ACTOR_BATTERY];
    if (OS_IsRunOnTwl()) {
        frame = CGearSw_GetBatteryFrame();
        if (frame != ClActor_GetAnimFrame(actor)) {
            ClActor_SetAnimFrame(actor, frame);
        }
    } else {
        frame = GCTX_HIDGetBatteryLevel() == 5 ? 1 : 0;
        if (frame != ClActor_GetAnimFrame(actor)) {
            ClActor_SetAnimFrame(actor, frame);
        }
    }
#endif
}

#ifdef PAPERWHITE2
#define USABLE_CHECK_FRAMES 30

// Paper White 2: a marker whose app can't be opened now (not had yet, or not here) shows dimmed, its label's light and
// middle colors one step darker and its lamp unlit; the power button likewise
static void CGearSw_UpdateUsable(CGearSw *work, BOOL force) {
    int i;
    BOOL usable;

    // Not while the screen darkens, whose palettes this would light
    if (!force && (++work->usableWait < USABLE_CHECK_FRAMES || CGearSw_IsDarkOrChanging(work))) {
        return;
    }
    work->usableWait = 0;
    for (i = 0; i < MARKER_COUNT; i++) {
        BOOL usable = PaperWhite2_CGearEvent_CanOpen(work->gsys, CGearSw_GetActionApp(sMarkerActions[i])) != FALSE;

        if (force || usable != work->markerUsable[i]) {
            work->markerUsable[i] = usable;
            PaletteFade_LoadData(work->fade, &work->labelColors[i][usable ? 0 : 1], PALFADE_BUFFER_SUB_OBJ,
                                 sMarkerPalettes[i] * 16 + 10, 4);
            CGearSw_SetLampColor(work, i, 0, 31);
        }
    }
    // The power button, which saves, hidden where the field menu has no Save (the field menu's own check,
    // FieldMenu_HasItem), shown again where it has
    usable = PaperWhite2_CGearEvent_CanOpen(work->gsys, FIELD_APP_SAVE) != FALSE;
    if (usable != work->saveUsable) {
        ClActor_SetVisible(work->actors[ACTOR_POWER], usable);
        work->saveUsable = usable;
    }
    // The Xtransceiver's button, dimmed while it can't be opened (DIMMED_OBJ_ROW), as a marker's
    usable = PaperWhite2_CGearEvent_CanOpen(work->gsys, FIELD_APP_XTRANSCEIVER) != FALSE;
    if (force || usable != work->xtransceiverUsable) {
        work->xtransceiverUsable = usable;
        if (!work->focused || sFocusControls[work->highlight] != TOUCH_XTRANSCEIVER) {
            ClActor_SetPalette(work->actors[ACTOR_XTRANSCEIVER], usable ? 0 : DIMMED_OBJ_ROW, !usable);
        }
    }
}

// The X focus (paperwhite2/cgear_focus.h)

// The actor of a side button's touch area
static ClActor *CGearSw_GetButtonActor(CGearSw *work, u32 touch) {
    if (touch <= TOUCH_EDIT) {
        return work->actors[ACTOR_POWER + touch - TOUCH_POWER];
    }
    return work->actors[ACTOR_TRAINER_CARD + touch - TOUCH_TRAINER_CARD];
}

// Shows the highlight on its control, or the control without it: a marker with the rings it has while editing (all
// have them then), a side button pulsing between its normal and pressed palettes (CGearSw_UpdateFocus), from the
// normal one
static void CGearSw_ShowHighlight(CGearSw *work, BOOL shown) {
    u32 touch = sFocusControls[work->highlight];

    if (touch < MARKER_COUNT) {
        if (!work->editing) {
            CGearSw_SetMarkerMode(work, touch, shown ? MARKER_EDIT : MARKER_NORMAL);
        }
    } else {
        // Its own row from the VBlank that shows it, which the same VBlank fills with the pressed colours; without it,
        // its normal colours or the dimmed Xtransceiver's
        u32 row = shown ? FOCUS_OBJ_ROW : 0;

        if (!shown && touch == TOUCH_XTRANSCEIVER && !work->xtransceiverUsable) {
            row = DIMMED_OBJ_ROW;
        }
        ClActor_SetPalette(CGearSw_GetButtonActor(work, touch), row, row != 0);
    }
    work->focusStart = OS_GetVBlankCount();
}

// Moves the highlight, which the next focus starts from
static void CGearSw_SetHighlight(CGearSw *work, u32 highlight) {
    CGearSw_ShowHighlight(work, FALSE);
    work->highlight = highlight;
    PaperWhite2_CGearFocus_SetHighlight(CGEAR_PAGE_HOME, highlight);
    CGearSw_ShowHighlight(work, TRUE);
}

// Moves the highlight the D-pad's way: from a marker to the nearest control that way, where the markers are now; from a
// side button up and down its column, and toward the rings to the nearest marker that way
static void CGearSw_MoveHighlight(CGearSw *work, u32 dir) {
    CGearFocusPoint points[FOCUS_CONTROL_COUNT];
    ClActorPos pos;
    u32 column = work->highlight < FOCUS_RIGHT_COLUMN ? FOCUS_LEFT_COLUMN : FOCUS_RIGHT_COLUMN;
    int i;
    int next;

    for (i = 0; i < FOCUS_CONTROL_COUNT; i++) {
        u32 touch = sFocusControls[i];

        if (i < MARKER_COUNT) {
            CGearSw_GetMarkerPos(work, i, &pos);
            points[i].x = pos.x;
            points[i].y = pos.y;
            points[i].enabled = TRUE;
        } else {
            // A circle's touch area has its middle in its bottom and left
            const TouchRect *rect = &sCGearSwButtonRects[touch - TOUCH_CLOCK_LEFT];

            points[i].x = rect->bottom;
            points[i].y = rect->left;
            points[i].enabled = touch != TOUCH_POWER || work->saveUsable;
        }
        if (work->highlight >= MARKER_COUNT) {
            if (dir == DIR_UP || dir == DIR_DOWN) {
                if (i < column || i >= column + FOCUS_COLUMN_SIZE) {
                    points[i].enabled = FALSE;
                }
            } else if (i >= MARKER_COUNT) {
                points[i].enabled = FALSE;
            }
        }
    }
    next = PaperWhite2_CGearFocus_FindNearest(points, FOCUS_CONTROL_COUNT, work->highlight, dir);
    if (next >= 0) {
        GFL_SndSEPlay(SEQ_SE_SELECT1);
        CGearSw_SetHighlight(work, next);
    }
}

// A touch or A moves the highlight to what it pressed; while editing the highlight stays on the edit button
static void CGearSw_MoveHighlightTo(CGearSw *work, int touched) {
    u32 i;

    if (!work->focused) {
        return;
    }
    if (touched == TOUCH_EDIT || work->editing) {
        if (work->highlight != FOCUS_EDIT) {
            CGearSw_SetHighlight(work, FOCUS_EDIT);
        }
        return;
    }
    for (i = 0; i < FOCUS_CONTROL_COUNT; i++) {
        if (sFocusControls[i] == touched && i != work->highlight) {
            CGearSw_SetHighlight(work, i);
            return;
        }
    }
}

// The keys while focused: the touch area that A presses, the highlight's, or TOUCH_RECT_NONE. B leaves the edit mode
// (as the edit button) or ends the focus, START saves (as the save button, where it shows), and the D-pad moves the
// highlight but while editing
static int CGearSw_GetKeyedButton(CGearSw *work) {
    u32 keys = GCTX_HIDGetPressedKeys();
    int dir;

    if (!work->focused) {
        return TOUCH_RECT_NONE;
    }
    if (keys & PAD_BUTTON_A) {
        return sFocusControls[work->highlight];
    }
    if (keys & PAD_BUTTON_B) {
        if (work->editing) {
            return TOUCH_EDIT;
        }
        FieldSubscreen_SetCGearFocus(work->subscreen, CGEAR_FOCUS_ENDING);
        return TOUCH_RECT_NONE;
    }
    if (keys & PAD_BUTTON_START) {
        return work->saveUsable ? TOUCH_POWER : TOUCH_RECT_NONE;
    }
    dir = PaperWhite2_CGearFocus_GetDirection();
    if (dir >= 0 && !work->editing) {
        CGearSw_MoveHighlight(work, dir);
    }
    return TOUCH_RECT_NONE;
}

// Follows the field's touch screen's focus: the highlight shows when it starts (where the last focus left it, on the
// first marker before any, on the edit button while editing) and goes when it ends, as does the edit mode; a
// highlighted side button keeps its own row (a press's animation may have set another)
static void CGearSw_UpdateFocus(CGearSw *work) {
    BOOL focused = FieldSubscreen_IsCGearFocused(work->subscreen);
    u32 touch;

    if (focused == work->focused) {
        touch = sFocusControls[work->highlight];
        if (focused && touch >= MARKER_COUNT) {
            ClActor_SetPalette(CGearSw_GetButtonActor(work, touch), FOCUS_OBJ_ROW, TRUE);
        }
        return;
    }
    work->focused = focused;
    if (!focused) {
        CGearSw_ShowHighlight(work, FALSE);
        if (work->editing) {
            work->editing = FALSE;
            CGearSw_SetEditing(work, FALSE);
        }
        return;
    }
    work->highlight = PaperWhite2_CGearFocus_GetHighlight(CGEAR_PAGE_HOME);
    if (work->editing) {
        work->highlight = FOCUS_EDIT;
    } else if (sFocusControls[work->highlight] == TOUCH_POWER && !work->saveUsable) {
        work->highlight = 0;
    }
    CGearSw_ShowHighlight(work, TRUE);
}

// In each VBlank while a side button is highlighted: its row, from its pressed colours in the first VBlank towards its
// normal ones and back (FOCUS_FADE_FRAMES)
static void CGearSw_ShowFocusFade(CGearSw *work) {
    const u16 *rows = PaletteFade_GetFadedBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ);
    u16 *dest = (u16 *)HW_DB_OBJ_PLTT + FOCUS_OBJ_ROW * 16;
    s32 half = FOCUS_FADE_FRAMES / 2;
    s32 part = (OS_GetVBlankCount() - work->focusStart) % FOCUS_FADE_FRAMES;
    u32 i;

    if (!work->focused || sFocusControls[work->highlight] < MARKER_COUNT) {
        return;
    }
    if (part > half) {
        part = FOCUS_FADE_FRAMES - part;
    }
    // Each colour its own blend (BlendColors' sixteenths) from the pressed row's towards the normal row's
    part = part * part * 16 / (half * half);
    for (i = 0; i < 16; i++) {
        BlendColors(&rows[16 + i], &dest[i], 1, part, rows[i]);
    }
}
#endif

static void CGearSw_UpdateMain(CGearSw *work) {
#ifdef PAPERWHITE2
    CGearSw_UpdateUsable(work, FALSE);
    CGearSw_UpdateFocus(work);
#endif
    CGearSw_UpdateTouch(work);
    CGearSw_UpdateDark(work);
#ifdef PAPERWHITE2
    // Paper White 2: no calls, intrusions or beacons; the bars' clock, date and conditions
    CGearBars_Update(work->bars);
#else
    CGearSw_UpdateAlert(work);
#endif
    CGearSw_UpdateClock(work);
    if (!CGearSw_IsDark(work)) {
        if (work->beacons) {
            CGearSw_UpdatePatterns(work);
            CGearSw_UpdateLamps(work);
#ifndef PAPERWHITE2
            CGearSw_UpdateBeacons(work);
#endif
        }
    } else {
        work->touchAction = ACTION_NONE;
    }
}

static void CGearSw_StateMain(CGearSw *work) {
    if (work->callback != NULL) {
        work->callback(work->callbackWork);
    }
    work->callback = NULL;
    work->callbackWork = NULL;
    if (CGearSw_IsScreenShown(work)) {
        CGearSw_UpdateMain(work);
    }
}

static void CGearSw_StateOpen(CGearSw *work) {
    if (!CGearSw_OpenPanels(work)) {
        if (work->callback != NULL) {
            work->callback(work->callbackWork);
        }
        work->callback = NULL;
        work->callbackWork = NULL;
    } else {
        CGearSw_InitPatternsAtStartup(work);
        CGearSw_SetStateDebug(work, CGearSw_StateMain, 3934);
    }
}

static void CGearSw_StateFlash(CGearSw *work) {
    if (CGearSw_FlashPanels(work)) {
        CGearSw_SetStateDebug(work, CGearSw_StateOpen, 3947);
    }
}

static void CGearSw_StateWake(CGearSw *work) {
    work->wakeWait++;
    if (work->wakeWait >= 16) {
        work->wakeWait = 0;
        CGearSw_SetStateDebug(work, CGearSw_StateOpen, 3962);
    }
}

// Shows the downloaded skin, if its extra save block is the one the settings have the CRC of
#ifdef PAPERWHITE2
// Paper White 2: the hack's background pictures, members of the C-Gear's archive after the original's, each a
// downloaded skin's picture (CGearPictureSave), packed from res/paperwhite2/cgear_pictures/ by
// tools/paperwhite2/cgear_pictures.py
#define PICTURE_FIRST_MEMBER (CGEAR_ART_MEMBER + 1)
static int CGearSw_GetPictureCount(CGearSw *work) {
    return GFL_ArcToolGetDataMax(work->arc) - PICTURE_FIRST_MEMBER;
}

// Shows a picture as a downloaded skin shows, or none for 0. While the C-Gear shows (once it has its palette fade),
// the picture changes in the next VBlank, from CGearSw_VBlankTask: loaded at once, its characters, palette, screen and
// blend each landed mid-frame, so the new characters showed over the old screen for some lines and the picture came
// in torn for a frame
static void CGearSw_ShowPicture(CGearSw *work, int number) {
    CGearPictureSave *picture = NULL;

    CGearSw_FreeQueuedPicture(work);
    if (number != 0 && number <= CGearSw_GetPictureCount(work) &&
        GFL_HeapGetFreeSize(HEAPID_FIELD_MENU) >= sizeof(CGearPictureSave) + 0x400) {
        picture =
            GFL_HeapAllocate(HEAPID_TAIL(HEAPID_FIELD_MENU), sizeof(CGearPictureSave), FALSE, "c_gear_sw.c", __LINE__);
        GFL_ArcToolRead(work->arc, PICTURE_FIRST_MEMBER + number - 1, picture);
    }
    work->queuedPicture = picture;
    work->pictureQueued = TRUE;
}

static void CGearSw_FreeQueuedPicture(CGearSw *work) {
    if (work->queuedPicture != NULL) {
        GFL_HeapFree(work->queuedPicture);
        work->queuedPicture = NULL;
    }
    work->pictureQueued = FALSE;
}

static void CGearSw_LoadQueuedPicture(CGearSw *work) {
    CGearPictureSave *picture = work->queuedPicture;

    if (!work->pictureQueued) {
        return;
    }
    if (picture == NULL) {
        GFL_BGSysClearChar(5);
        GFL_BGSysClearScr(5);
        // The picture's blend off again, as the C-Gear starts
        G2S_BlendNone();
    } else {
        GFL_BGSysLoadChar(5, picture, 0x1fe0, 0);
        // The palette fade's buffer holds the screen's colors once the C-Gear runs, and CGearSw_VBlankTask sends it
        // after this
        if (work->fade != NULL) {
            PaletteFade_LoadData(work->fade, &picture->chars[0x1fe0], PALFADE_BUFFER_SUB_BG, 13 * 16, 0x20);
        } else {
            GFL_BGSysUploadStdPalette(5, &picture->chars[0x1fe0], 0x20, 13 * 0x20);
        }
        GFL_BGSysBufferScrDefault(5, picture->unk2000, sizeof(picture->unk2000));
        GFL_BGSysSetScrPaletteNo(5, 0, 0, 32, 24, 13);
        GFL_BGSysLoadScr(5);
        CGearSw_SetSkinBlend(work);
    }
    CGearSw_FreeQueuedPicture(work);
}
#endif

static BOOL CGearSw_LoadSkin(CGearSw *work, GameSystem *gsys) {
    BOOL loaded = FALSE;
    CGearPictureSave *picture = GFL_HeapAllocate(HEAPID_FIELD_MENU, 0x2800, FALSE, "c_gear_sw.c", 3980);
    SaveControl *save = GameData_GetSaveControl(work->gameData);

    if (SaveControl_LoadExtraBlock(save, 4, HEAPID_FIELD_MENU, picture, 0x2800) == 1) {
        u16 crc = getCRC16(picture, sizeof(CGearPictureSave));

        if (crc == CGearSettings_GetSkinCrc(CGearSettings_GetFromSave(save))) {
            if (CGearPictureSave_IsValid(picture)) {
                loaded = TRUE;
                GFL_BGSysLoadChar(5, picture, 0x1fe0, 0);
                GFL_BGSysUploadStdPalette(5, &picture->chars[0x1fe0], 0x20, 13 * 0x20);
                GFL_BGSysBufferScrDefault(5, picture->unk2000, sizeof(picture->unk2000));
                GFL_BGSysSetScrPaletteNo(5, 0, 0, 32, 24, 13);
                GFL_BGSysLoadScr(5);
                CGearSw_SetSkinBlend(work);
            }
        }
    }
    freeIntermediateSaveExtraBlksAfterLoad2(save, 4);
    GFL_HeapFree(picture);
    return loaded;
}

#ifdef PAPERWHITE2
// Paper White 2: Home's art (paperwhite2/cgear_bars.h), under the bezel, on a BG of its own above the picture, which
// shows through its clear pixels, over the rings and the vignette merged into one layer (CGearSw_LoadRings). The clock
// and the date are drawn into the art; the status icons are OBJs, above it, in OBJ rows 10 to 13
#define HOME_ICON_ROW 10
#define HOME_SCREEN_CELLS (32 * 24)

static void CGearSw_CreateBars(CGearSw *work) {
    CGearBarsSetup setup;

    work->art = CGearArt_Read(work->arc, CGEAR_ART_HOME, work->heapId);
    CGearArt_LoadTiles(work->art, CGEAR_BG_ART, CGEAR_HOME_ART_FIRST_CHAR);
    CGearArt_Put(work->art, CGEAR_BG_ART, CGEAR_HOME_ART_FIRST_CHAR, CGEAR_ROW_ART, 0, 0, 0, 0, work->art->width,
                 work->art->height);
    MI_CpuFill8(&setup, 0, sizeof(CGearBarsSetup));
    setup.gameData = work->gameData;
    setup.font = MsgBGPrinter_GetFont(Field_GetMsgBGSys(GSYS_GetField(work->gsys)));
    setup.art = work->art;
    setup.firstChar = CGEAR_HOME_ART_FIRST_CHAR + CGEAR_HOME_ART_TILES_MAX;
    setup.iconsOnObj = TRUE;
    setup.iconRow = HOME_ICON_ROW;
    setup.unit = work->unit;
    setup.palette = work->objRes[0];
    work->bars = CGearBars_Create(&setup, work->heapId);
}

// The art's colours, with the theme's, into the palette fade's rows
static void CGearSw_LoadArtColours(CGearSw *work) {
    u16 colours[CGEAR_ART_PALETTES_MAX * 16];
    u16 theme[CGEAR_THEME_COUNT];

    CGearTheme_Read(work->skinColors[CGearSettings_GetPanel(work->settings, PANEL_COUNT)], theme);
    CGearArt_GetColours(work->art, colours, theme);
    PaletteFade_LoadData(work->fade, colours, PALFADE_BUFFER_SUB_BG, CGEAR_ROW_ART * 16,
                         work->art->paletteCount * 0x20);
}

// The off screen's colours, the five panels' grey (row 2 of the C-Gear's palette)
#define RINGS_OFF_ROW 2

// The rings and the vignette as one layer on the vignette's BG, merged by the build
// (tools/paperwhite2/cgear_pages_rings.py): in each cell the ring's pixel where it has one, in its panel's colours 1-3,
// and the vignette's elsewhere, each panel's cells in a palette of their own. Its characters follow the bezel's, in
// the C-Gear's sheet's place (153 on, 161 off), and its five palettes go in rows 8-12 of the C-Gear's colours, the
// panels' given by CGearSw_LoadPanelColors with the C-Gear on, the off screen's grey off. The art's BG's buffer is
// left clear for the art
static void CGearSw_LoadRings(CGearSw *work) {
    CGearArtPiece *rings =
        CGearArt_Read(work->arc, work->beacons ? CGEAR_ART_RINGS_ON : CGEAR_ART_RINGS_OFF, HEAPID_TAIL(work->heapId));
    int panel;

    MI_CpuCopy16(rings->colours, &work->startColours[HOME_ROW_RINGS * 16], PANEL_COUNT * CGEAR_PALETTE_SIZE);
    if (!work->beacons) {
        for (panel = 0; panel < PANEL_COUNT; panel++) {
            MI_CpuCopy16(&work->startColours[RINGS_OFF_ROW * 16 + 1 + panel * 3],
                         &work->startColours[HOME_PANEL_COLOUR(panel)], 3 * sizeof(u16));
        }
    }
    CGearArt_LoadTiles(rings, CGEAR_BG_BACK, HOME_RINGS_FIRST_CHAR);
    GFL_BGSysFillScrArea(CGEAR_BG_ART, 0, 0, 0, 32, 32, 0);
    GFL_BGSysFillScrArea(CGEAR_BG_BACK, 0, 0, 0, 32, 32, 0);
    CGearArt_Put(rings, CGEAR_BG_BACK, HOME_RINGS_FIRST_CHAR, HOME_ROW_RINGS, 0, 0, 0, 0, rings->width, rings->height);
    GFL_HeapFree(rings);
}

// Shows Home, in the first VBlank after it loaded: its BGs and OBJs; the palette fade's colours, the picture and the
// screens queued while it loaded follow in the same VBlank (CGearSw_VBlankTask). Until then the bezel and the page
// before's loading screen stay as they were
static void CGearSw_Show(CGearSw *work) {
    GFL_BGSysSetBGPriority(CGEAR_BG_ART, CGEAR_ART_PRIORITY);
    GFL_BGSysSetEnabledBGsB(GX_PLANEMASK_BG0 | GX_PLANEMASK_BG1 | GX_PLANEMASK_BG2 | GX_PLANEMASK_BG3 |
                            GX_PLANEMASK_OBJ);
    GFL_BGSysQueueScrLoad(4);
    GFL_BGSysQueueScrLoad(6);
    GFL_BGSysQueueScrLoad(7);
    work->visible = TRUE;
}

#endif
#ifndef PAPERWHITE2
static void CGearSw_SleepCallback(void *data) {
    CGearSw *work = data;

    CGearSw_SetNotice(work, NOTICE_NONE);
    GFL_TCBExMgrFreeTasks(work->tcbExMgr);
    CGearSw_StopFade(work);
    if (work->tcbMgr != NULL) {
        GFL_TCBMgrUpdate(work->tcbMgr);
    }
    CGearSw_HidePanels(work);
    work->sleep = SLEEP_ASLEEP;
}
#endif

#ifndef PAPERWHITE2
static void CGearSw_WakeCallback(void *data) {
    CGearSw *work = data;

    work->sleep = SLEEP_WOKEN;
}
#endif

#ifdef PAPERWHITE2
// Paper White 2: the berry page (paperwhite2/cgear_bars.h) while the interaction menu asks for it, once Home shows:
// Home lends it the characters its hidden BGs show, the merged rings' and the C-Gear's sheet's place before the art and
// the picture's, and its art's colours as lit (the palette fade darkens them while an event runs). TRUE while it has
// the touch screen
static BOOL CGearSw_UpdateBerry(CGearSw *work) {
    CGearBerryHost host;

    if (work->berry == NULL && (!work->visible || !PaperWhite2_CGearBerry_GetRequest()->shown)) {
        return FALSE;
    }
    host.gsys = work->gsys;
    host.bars = work->bars;
    host.arc = work->arc;
    host.art = work->art;
    host.artFirstChar = CGEAR_HOME_ART_FIRST_CHAR;
    host.chars[0][0] = HOME_RINGS_FIRST_CHAR;
    host.chars[0][1] = CGEAR_HOME_ART_FIRST_CHAR;
    host.chars[1][0] = HOME_PICTURE_FIRST_CHAR;
    host.chars[1][1] = CGEAR_SWAP_FIRST_CHAR;
    host.artColours = PaletteFade_GetUnfadedBuffer(work->fade, PALFADE_BUFFER_SUB_BG) + CGEAR_ROW_ART * 16;
    return CGearBerryPage_Update(&work->berry, &host);
}
#endif

static void CGearSw_VBlankTask(TCB *tcb, void *data) {
    CGearSw *work = data;

#ifdef PAPERWHITE2
    // Paper White 2: while another page loads, its loading screen's colours stay (CGearSwap), and while the berry page
    // shows its colours (the palette fade's rows) stay until it gives Home's back
    if (work->swap != NULL || work->berry != NULL) {
        return;
    }
    // Paper White 2: Home shows in the first VBlank after it loaded
    if (!work->visible) {
        CGearSw_Show(work);
    }
    // Paper White 2: a new background picture, in the same VBlank as its palette
    CGearSw_LoadQueuedPicture(work);
#endif
    if (work->fade != NULL) {
        PaletteFade_Transfer(work->fade);
#ifdef PAPERWHITE2
        // Paper White 2: the X focus's highlighted side button, and the Xtransceiver's dimmed
        CGearSw_ShowFocusFade(work);
        if (!work->xtransceiverUsable) {
            BlendColors(PaletteFade_GetFadedBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ),
                        (u16 *)HW_DB_OBJ_PLTT + DIMMED_OBJ_ROW * 16, 16, DIMMED_SIXTEENTHS, GX_RGB(0, 0, 0));
        }
#endif
    }
}

static void CGearSw_Init(CGearSw *work, CGearSettings *settings, FieldSubscreen *subscreen, GameSystem *gsys,
                         BOOL startup) {
    GameCommSys *comm;
    BOOL active;

    work->heapId = HEAPID_FIELD_MENU;
    work->settings = settings;
    work->subscreen = subscreen;
    work->gsys = gsys;
    work->gameData = GSYS_GetGameData(gsys);
    work->active = TRUE;
    work->beacons = GSYS_IsCGearOn(work->gsys);
    work->unk30d = TRUE;
    work->touchAction = ACTION_NONE;
    work->action = ACTION_NONE;
    work->arc = GFL_ArcSysCreateFileHandle(ARCID_C_GEAR, work->heapId);
    work->tcbExMgr = GFL_TCBExMgrCreate(work->heapId, work->heapId, 16, 0x80);
    work->tcbMgrBuffer = GFL_HeapAllocate(work->heapId, GFL_TCBMgrCalcAllocSize(4), TRUE, "c_gear_sw.c", 4088);
    work->tcbMgr = GFL_TCBMgrCreate(4, work->tcbMgrBuffer);
    if (startup) {
        CGearSw_SetStateDebug(work, CGearSw_StateFlash, 4092);
    } else {
        CGearSw_InitPatterns(work);
        CGearSw_SetStateDebug(work, CGearSw_StateMain, 4095);
    }
    CGearSw_InitBG(work);
#ifdef PAPERWHITE2
    // Paper White 2: whether the save button shows, before the actors are shown (CGearSw_SetActorsVisible)
    work->saveUsable = PaperWhite2_CGearEvent_CanOpen(gsys, FIELD_APP_SAVE) != FALSE;
#endif
    CGearSw_InitGraphics(work, startup);
#ifdef PAPERWHITE2
    // Paper White 2: the hack's background picture in place of a downloaded one
    CGearSw_ShowPicture(work, CGearSettings_GetPicture(work->settings));
    // Paper White 2: the status and tab bars, before the palette fade takes the palettes
    CGearSw_CreateBars(work);
#else
    if (CGearSettings_GetSkinValid(work->settings)) {
        CGearSw_LoadSkin(work, gsys);
    }
#endif
    work->fade = PaletteFade_Create(HEAPID_FIELD_MENU);
    active = TRUE;
    PaletteFade_SetTransferAll(work->fade, TRUE);
    PaletteFade_AllocBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ, 0x1c0, HEAPID_FIELD_MENU);
    PaletteFade_AllocBuffer(work->fade, PALFADE_BUFFER_SUB_BG, 0x1c0, HEAPID_FIELD_MENU);
    PaletteFade_LoadFromVRAM(work->fade, PALFADE_VRAM_SUB_OBJ, 0, 0x1c0);
#ifdef PAPERWHITE2
    // Paper White 2: the C-Gear's colours and the art's, which the first VBlank shows (CGearSw_LoadBG)
    PaletteFade_LoadData(work->fade, work->startColours, PALFADE_BUFFER_SUB_BG, 0, sizeof(work->startColours));
    CGearSw_LoadArtColours(work);
#else
    PaletteFade_LoadFromVRAM(work->fade, PALFADE_VRAM_SUB_BG, 0, 0x1c0);
#endif
    CGearSw_PlaceMarkers(work);
    CGearSw_LoadColors(work);
#ifdef PAPERWHITE2
    CGearSw_UpdateUsable(work, TRUE);
#else
    PaletteFade_Transfer(work->fade);
#endif
    work->vblankTcb = GFL_VBlankTCBAdd(CGearSw_VBlankTask, work, 1);
#ifndef PAPERWHITE2
    // Paper White 2: the sleep callbacks only stopped the beacons' notice and the panels
    GCTX_HIDSetSleepCallback(CGearSw_SleepCallback, work);
    GCTX_HIDSetWakeCallback(CGearSw_WakeCallback, work);
#endif
    CGearSwFlash_Init(work, &work->flash);
#ifndef PAPERWHITE2
    CGearSw_UpdateBeacons(work);
#endif
    CGearSw_UpdateClock(work);
    if (!startup) {
        if (GSYS_GetEventRunningFlag(gsys)) {
            active = FALSE;
        }
        CGearSw_SetActive(work, active);
        CGearSw_ApplyDark(work);
    } else {
        CGearSw_StateFlash(work);
    }
    comm = GSYS_GetGameCommSystem(gsys);
    if (comm != NULL && Intrude_GetVisitProgress(comm) == 2) {
        Intrude_SetCompleted(comm);
    }
}

static void CGearSw_Exit(CGearSw *work) {
    GameCommSys *comm = GSYS_GetGameCommSystem(work->gsys);

    if (comm != NULL && Intrude_GetVisitProgress(comm) == 2) {
        Intrude_SetCompleted(comm);
    }
    CGearSw_StopNoticeGlow(work);
    CGearSwFlash_Exit(&work->flash);
    GCTX_HIDSetSleepCallback(NULL, NULL);
    GCTX_HIDSetWakeCallback(NULL, NULL);
    GFL_NetResetIconPos();
    GFL_NetSetIconScreen(FALSE, work->heapId);
    GFL_TCBRemove(work->vblankTcb);
#ifdef PAPERWHITE2
    // Paper White 2: a picture still waiting for the VBlank
    CGearSw_FreeQueuedPicture(work);
    if (work->swap != NULL) {
        CGearSwap_Free(work->swap);
    }
    if (work->berry != NULL) {
        CGearBerryPage_Free(work->berry);
    }
    CGearBars_Free(work->bars);
    if (work->art != NULL) {
        GFL_HeapFree(work->art);
    }
#endif
    GFL_TCBMgrDelete(work->tcbMgr);
    GFL_HeapFree(work->tcbMgrBuffer);
    GFL_TCBExMgrFreeTasks(work->tcbExMgr);
    GFL_TCBExMgrFree(work->tcbExMgr);
    PaletteFade_FreeBuffer(work->fade, PALFADE_BUFFER_SUB_OBJ);
    PaletteFade_FreeBuffer(work->fade, PALFADE_BUFFER_SUB_BG);
    PaletteFade_Free(work->fade);
    if (work->action != ACTION_TVT) {
        FieldSnd_StopRingtone(GameData_GetFieldSoundSystem(work->gameData));
    }
    GFL_ArcToolFree(work->arc);
    CGearSw_ExitGraphics(work);
#ifdef PAPERWHITE2
    // Paper White 2: changing pages, the loading screen has no blend already
    if (!FieldSubscreen_IsCGearPageChange(work->subscreen)) {
        G2S_BlendNone();
    }
#else
    G2S_BlendNone();
#endif
    MI_CpuFill8(work, 0, sizeof(CGearSw));
}

CGearSw *CGearSw_Create(CGearSettings *settings, FieldSubscreen *subscreen, GameSystem *gsys, BOOL startup) {
    CGearSw *work = GFL_HeapAllocate(HEAPID_FIELD_MENU, sizeof(CGearSw), TRUE, "c_gear_sw.c", 4234);

    CGearSw_Init(work, settings, subscreen, gsys, startup);
    return work;
}

CGearSw *CGearSw_CreateWithCallback(CGearSettings *settings, FieldSubscreen *subscreen, GameSystem *gsys,
                                    CGearSwCallback callback, void *callbackWork, BOOL startup) {
    CGearSw *work = CGearSw_Create(settings, subscreen, gsys, startup);

    work->callback = callback;
    work->callbackWork = callbackWork;
    if (startup) {
        CGearSw_SetStateDebug(work, CGearSw_StateFlash, 4259);
        work->unk30d = FALSE;
    } else {
        if (work->callback != NULL) {
            work->callback(work->callbackWork);
        }
        work->callback = NULL;
        work->callbackWork = NULL;
    }
    return work;
}

void CGearSw_Update(CGearSw *work, BOOL active) {
#ifdef PAPERWHITE2
    // Paper White 2: leaving for another page, nothing changes once the loading screen is asked for, and once it shows
    // the field's touch screen changes the page
    if (work->swap != NULL) {
        if (CGearSwap_IsShown(work->swap) && FieldSubscreen_IsReady(work->subscreen)) {
            FieldSubscreen_ChangeCGearPage(work->subscreen);
        }
        return;
    }
    // Paper White 2: the berry page while the interaction menu asks for it: Home stops (no touches, keys, animations or
    // darkening) until it is given back as it was
    if (CGearSw_UpdateBerry(work)) {
        return;
    }
#endif
    if (work->sleep == SLEEP_ASLEEP) {
        return;
    }
    CGearSw_SetActive(work, active);
#ifndef PAPERWHITE2
    // Paper White 2: no intrusions, Xtransceiver calls or beacons' notices
    if (!CGearSw_IsDark(work)) {
        u32 intrude = Intrude_GetAlertState(GSYS_GetGameCommSystem(work->gsys));

        CGearSw_UpdateIntrudeAlert(work, intrude);
        CGearSw_UpdateCallAlert(work, intrude);
        CGearSw_UpdateNotices(work);
    }
#endif
    if (work->sleep == SLEEP_WOKEN) {
        work->sleep = SLEEP_NONE;
        if (!CGearSw_IsDark(work)) {
            CGearSw_SetStateDebug(work, CGearSw_StateWake, 4310);
        } else {
            CGearSw_ShowPanels(work);
            CGearSw_SetDark(work, CGearSw_IsDark(work));
            CGearSw_InitPatterns(work);
            CGearSw_SetStateDebug(work, CGearSw_StateMain, 4325);
        }
    }
    if (work->state != NULL) {
        work->state(work);
    }
    if (work->tcbExMgr != NULL) {
        GFL_TCBExMgrUpdate(work->tcbExMgr);
    }
    if (work->tcbMgr != NULL) {
        GFL_TCBMgrUpdate(work->tcbMgr);
    }
}

void CGearSw_Draw(CGearSw *work) {
}

void CGearSw_Free(CGearSw *work) {
    CGearSw_Exit(work);
    GFL_HeapFree(work);
}

BOOL CGearSw_Reload(CGearSw *work) {
    CGearSettings *settings = work->settings;
    FieldSubscreen *subscreen = work->subscreen;
    GameSystem *gsys = work->gsys;

    if (work->state == CGearSw_StateMain) {
        Wipe_SetScreenCovered(1, 0);
        CGearSw_Exit(work);
        CGearSw_Init(work, settings, subscreen, gsys, FALSE);
        killBrightnessEitherEngine(1);
        return TRUE;
    }
    return FALSE;
}

GameEvent *CGearSw_CheckEvent(CGearSw *work, BOOL enabled, FieldSubscreen *subscreen) {
    GameEvent *event = NULL;
    Field *field;

    GSYS_GetGameCommSystem(work->gsys);
    field = GSYS_GetField(work->gsys);
    if (!enabled || field == NULL) {
        return NULL;
    }
    switch (work->touchAction) {
#ifndef PAPERWHITE2
    // Paper White 2: no marker starts these any more
    case ACTION_IRC:
    case ACTION_GSYNC:
        if (!CGearSw_IsCalled(work)) {
            GFL_SndSEPlay(SEQ_SE_DECIDE3);
            event = CGearSw_CreateEvent(work, work->touchAction);
        } else {
            // The lamps are busy with the call
            GFL_SndSEPlay(SEQ_SE_SYS_100);
            CGearSw_StartTouchEffect(work);
            CGearSw_SetStateDebug(work, CGearSw_StateRefused, 4425);
        }
        break;
#endif
    case ACTION_TVT:
        GFL_SndSEPlay(SEQ_SE_DECIDE3);
        event = CGearSw_CreateEvent(work, work->touchAction);
        break;
#ifdef PAPERWHITE2
    case ACTION_POKEDEX:
    case ACTION_BAG:
    case ACTION_PARTY:
    case ACTION_MEDAL_BOX:
    case ACTION_MAP:
        if (PaperWhite2_CGearEvent_CanOpen(work->gsys, CGearSw_GetActionApp(work->touchAction))) {
            GFL_SndSEPlay(SEQ_SE_DECIDE3);
            event = CGearSw_CreateEvent(work, work->touchAction);
        } else {
            // Not had yet, as a refused touch of the original
            GFL_SndSEPlay(SEQ_SE_SYS_100);
            CGearSw_StartTouchEffect(work);
            CGearSw_SetStateDebug(work, CGearSw_StateRefused, 4425);
        }
        break;
    case ACTION_SAVE:
    case ACTION_TRAINER_CARD:
    case ACTION_OPTIONS:
    case ACTION_XTRANSCEIVER:
        if (PaperWhite2_CGearEvent_CanOpen(work->gsys, CGearSw_GetActionApp(work->touchAction))) {
            GFL_SndSEPlay(SEQ_SE_MSCL_07);
            event = CGearSw_CreateEvent(work, work->touchAction);
        } else {
            GFL_SndSEPlay(SEQ_SE_SYS_100);
        }
        break;
#endif
    case ACTION_HELP:
    case ACTION_POWER_OFF:
        GFL_SndSEPlay(SEQ_SE_MSCL_07);
        event = CGearSw_CreateEvent(work, work->touchAction);
        break;
#ifndef PAPERWHITE2
    // Paper White 2: the log and the survey are gone
    case ACTION_LOG:
    case ACTION_RADAR:
        if (!CGearSw_IsCalled(work)) {
            GFL_SndSEPlay(SEQ_SE_MSCL_07);
            event = CGearSw_CreateEvent(work, work->touchAction);
        } else {
            GFL_SndSEPlay(SEQ_SE_SYS_100);
        }
        break;
#endif
    }
    if (event != NULL) {
#ifdef PAPERWHITE2
        // Paper White 2: the event ends the X focus; the pressed button's own effect shows. Saving keeps the top screen
        // dimmed (paperwhite2/cgear_focus.h)
        if (work->focused) {
            CGearSw_ShowHighlight(work, FALSE);
            if (work->touchAction == ACTION_SAVE) {
                PaperWhite2_CGearFocus_KeepBackdrop();
            }
        }
#endif
        work->action = work->touchAction;
        CGearSw_SetStateDebug(work, CGearSw_StateLeave, 4455);
    }
    work->touchAction = ACTION_NONE;
    return event;
}

#ifndef PAPERWHITE2
BOOL CGearSw_IsStartingTvt(CGearSw *work) {
    if (work == NULL) {
        return FALSE;
    }
    if (work->action == ACTION_TVT) {
        return TRUE;
    }
    return FALSE;
}
#endif

#ifndef PAPERWHITE2
void CGearSw_StopRinging(CGearSw *work) {
    if (work != NULL) {
        work->ringing = FALSE;
        CGearSw_SetAlert(work, FALSE, FALSE);
    }
}
#endif

static BOOL CGearSw_UpdateButtonAnim(CGearSw *work) {
    switch (work->effectSeq) {
    case 0:
        CGearSw_SetActorAnim(work->actors[work->buttonActor], work->buttonAnim);
        ClActor_SetAutoAnim(work->actors[work->buttonActor], TRUE);
        ClActor_SetAutoAnim(work->actors[work->buttonActor + 1], TRUE);
        work->effectSeq++;
        break;
    case 1:
        ClActor_SetAutoAnim(work->actors[work->buttonActor], TRUE);
        ClActor_SetAutoAnim(work->actors[work->buttonActor + 1], TRUE);
        if (!ClActor_IsAnimActive(work->actors[work->buttonActor])) {
            work->effectSeq = 0;
            return TRUE;
        }
        break;
    default:
        return TRUE;
    }
    return FALSE;
}

static BOOL CGearSw_UpdateButtonFlash(CGearSw *work) {
    switch (work->effectSeq) {
    case 0:
        if (work->buttonActor == ACTOR_EDIT) {
            CGearSwFlash_Start(&work->flash, 1 << 5);
        }
        work->effectSeq++;
        break;
    case 1:
        if (CGearSwFlash_Update(&work->flash)) {
            work->effectSeq = 0;
            return TRUE;
        }
        break;
    default:
        return TRUE;
    }
    return FALSE;
}

static void CGearSw_StateLeave(CGearSw *work) {
}

static void CGearSw_SetEventDark(CGearSw *work) {
    if (!work->eventDark) {
        work->eventDark = TRUE;
        work->darkChanged = TRUE;
        work->darkWait = 0;
    }
}

#ifndef PAPERWHITE2
static void CGearSw_SetCommDark(CGearSw *work) {
    if (!work->commDark) {
        work->commDark = TRUE;
        work->darkChanged = TRUE;
        work->darkWait = 0;
    }
}
#endif

#ifndef PAPERWHITE2
static void CGearSw_ClearCommDark(CGearSw *work) {
    if (work->commDark) {
        work->commDark = FALSE;
        work->darkChanged = TRUE;
        work->darkWait = 0;
    }
}
#endif

static void CGearSw_ClearEventDark(CGearSw *work) {
    if (work->eventDark == TRUE) {
        work->eventDark = FALSE;
        work->darkChanged = TRUE;
        work->darkWait = 0;
    }
}

static void CGearSw_UpdateDark(CGearSw *work) {
    if (work->darkChanged) {
        work->darkWait++;
        if (work->darkWait >= 8) {
            CGearSw_SetDark(work, CGearSw_IsDark(work));
            work->darkChanged = FALSE;
        }
    }
}

static void CGearSw_ApplyDark(CGearSw *work) {
    if (work->darkChanged) {
        CGearSw_SetDark(work, CGearSw_IsDark(work));
        work->darkChanged = FALSE;
    }
}

static BOOL CGearSw_IsDark(CGearSw *work) {
    if (work->eventDark) {
        return TRUE;
    }
    if (work->commDark) {
        return TRUE;
    }
    return FALSE;
}

static BOOL CGearSw_IsDarkOrChanging(CGearSw *work) {
    if (CGearSw_IsDark(work)) {
        return TRUE;
    }
    return work->darkChanged;
}

#ifndef PAPERWHITE2
static void CGearSw_UpdateAlert(CGearSw *work) {
    if (!CGearSw_IsDark(work) && work->alertChanged) {
        work->alertWait++;
        if (work->alertWait >= 8) {
            if (CGearSw_IsCalled(work)) {
                CGearSw_ShowAlert(work, TRUE);
            } else {
                CGearSw_ShowAlert(work, FALSE);
            }
            work->alertChanged = FALSE;
        }
    }
}
#endif

static void CGearSwFlash_Init(CGearSw *work, CGearSwFlash *flash) {
    flash->fade = work->fade;
    flash->tcbMgr = work->tcbMgr;
}

static void CGearSwFlash_Exit(CGearSwFlash *flash) {
}

static void CGearSwFlash_Start(CGearSwFlash *flash, u32 paletteMask) {
    flash->count = 0;
    flash->paletteMask = paletteMask;
}

static BOOL CGearSwFlash_Update(CGearSwFlash *flash) {
    u8 count = flash->count;

    if (count >= 12) {
        return TRUE;
    }
    flash->count++;
    PaletteFade_BlendPalettes(flash->fade, PALFADE_BUFFER_SUB_OBJ, flash->paletteMask, (count / 2) % 2 * 9, 0);
    return FALSE;
}

static GameEvent *CGearSw_CreateEvent(CGearSw *work, u32 action) {
    GameEvent *event = GameEvent_Create(work->gsys, NULL, CGearSw_EventMain, sizeof(CGearSwEvent));
    CGearSwEvent *data = GameEvent_GetData(event);

    data->work = work;
    work->effectSeq = 0;
    data->action = action;
    switch (action) {
    case ACTION_IRC:
    case ACTION_TVT:
    case ACTION_GSYNC:
#ifdef PAPERWHITE2
    case ACTION_POKEDEX:
    case ACTION_BAG:
    case ACTION_PARTY:
    case ACTION_MEDAL_BOX:
    case ACTION_MAP:
#endif
        work->effect = EFFECT_TOUCH;
        CGearSw_ClearUnk2b9(data->work);
        break;
    case ACTION_LOG:
        work->effect = EFFECT_FLASH;
        work->buttonActor = ACTOR_EDIT;
        break;
    case ACTION_RADAR:
        work->effect = EFFECT_BUTTON;
        work->buttonActor = ACTOR_RADAR;
        work->buttonAnim = 13;
        break;
    case ACTION_HELP:
        work->effect = EFFECT_BUTTON;
        work->buttonActor = ACTOR_HELP;
        work->buttonAnim = 9;
        break;
    case ACTION_POWER_OFF:
#ifdef PAPERWHITE2
    case ACTION_SAVE:
#endif
        work->effect = EFFECT_BUTTON;
        work->buttonActor = ACTOR_POWER;
        work->buttonAnim = 7;
        break;
#ifdef PAPERWHITE2
    case ACTION_TRAINER_CARD:
    case ACTION_OPTIONS:
        work->effect = EFFECT_BUTTON;
        work->buttonActor = action == ACTION_TRAINER_CARD ? ACTOR_TRAINER_CARD : ACTOR_OPTIONS;
        work->buttonAnim =
            action == ACTION_TRAINER_CARD ? ANIM_TRAINER_CARD_BUTTON_PRESSED : ANIM_OPTIONS_BUTTON_PRESSED;
        break;
    case ACTION_XTRANSCEIVER:
        work->effect = EFFECT_BUTTON;
        work->buttonActor = ACTOR_XTRANSCEIVER;
        work->buttonAnim = ANIM_XTRANSCEIVER_BUTTON_PRESSED;
        break;
#endif
    }
    return event;
}

// Plays the touched button's effect, then becomes the event of what it starts
static GameEventReturnCode CGearSw_EventMain(GameEvent *event, u32 *state, void *data) {
    CGearSwEvent *eventData = data;
    CGearSw *work = eventData->work;
    Field *field = GSYS_GetField(work->gsys);
    GameEvent *next;
    BOOL finished;

    switch (eventData->work->effect) {
    case EFFECT_TOUCH:
        finished = CGearSw_UpdateTouchEffect(eventData->work);
        break;
    case EFFECT_FLASH:
        finished = CGearSw_UpdateButtonFlash(eventData->work);
        break;
    case EFFECT_BUTTON:
        finished = CGearSw_UpdateButtonAnim(eventData->work);
        break;
    default:
        finished = TRUE;
        break;
    }
    if (!finished) {
        return 0;
    }
    switch (eventData->action) {
    case ACTION_GSYNC:
        next = GameEvent_CreateOverlayDelegate(work->gsys, OVERLAY_ID(0), EventGameSync_CreateFromArgs, field);
        break;
#ifndef PAPERWHITE2
    // Paper White 2: no IR marker (sMarkerActions), so the IR menu's event is gone (design/wireless-shells.md, the
    // final pass)
    case ACTION_IRC:
        next = CallIRC(work->gsys, field, NULL, TRUE);
        break;
#endif
    case ACTION_TVT:
        next = GameEvent_CreateOverlayDelegate(work->gsys, OVERLAY_ID(17), EventCommTvt_Create, NULL);
        break;
    case ACTION_RADAR:
        next = GameEvent_CreateOverlayDelegate(work->gsys, OVERLAY_ID(18), (GameEventProvider)EventResearchRadar_Create,
                                               field);
        break;
    case ACTION_LOG:
        GameBeaconSys_ClearNotice(1);
        GameData_SetCGearPowerRequest(work->gameData, 1);
        next = EventFieldMenuReturn_Create(work->gsys, field, 4);
        break;
    case ACTION_HELP: {
        CGHelpParam *param = GFL_HeapAllocate(HEAPID_GAMEEVENT, sizeof(CGHelpParam), TRUE, "c_gear_sw.c", 4957);

        param->playerInfo = GetGameDataPlayerInfo(work->gameData);
        param->gsys = work->gsys;
        next = EventFieldSubprocessTransition_CreateWithCallback(work->gsys, field, OVERLAY_ID(200),
                                                                 &CG_HELP_PROC_FUNCTIONS, param, NULL, param);
        break;
    }
    case ACTION_POWER_OFF:
        next = EventCGearShutdown_Create(work->gsys);
        break;
#ifdef PAPERWHITE2
    case ACTION_POKEDEX:
    case ACTION_BAG:
    case ACTION_PARTY:
    case ACTION_MEDAL_BOX:
    case ACTION_MAP:
    case ACTION_SAVE:
    case ACTION_TRAINER_CARD:
    case ACTION_OPTIONS:
    case ACTION_XTRANSCEIVER:
        next = PaperWhite2_CGearEvent_Create(work->gsys, field, CGearSw_GetActionApp(eventData->action));
        break;
#endif
    }
    GameEvent_Replace(event, next);
    return 0;
}

static void CGearSw_StartTouchEffect(CGearSw *work) {
    work->unk2b9 = 0;
    CGearSw_AddTouchEffect(work, work->touchX, work->touchY);
}

static void CGearSw_FreeTouchEffects(CGearSw *work) {
    int i;

    for (i = 0; i < TOUCH_EFFECT_COUNT; i++) {
        if (work->touchEffects[i].actor != NULL) {
            ClActor_Delete(work->touchEffects[i].actor);
            work->touchEffects[i].actor = NULL;
        }
    }
}

static BOOL CGearSw_AreTouchEffectsFinished(CGearSw *work) {
    BOOL finished = TRUE;
    int i;

    for (i = 0; i < TOUCH_EFFECT_COUNT; i++) {
        if (work->touchEffects[i].actor != NULL && ClActor_IsAnimActive(work->touchEffects[i].actor)) {
            finished = FALSE;
            break;
        }
    }
    return finished;
}

static void CGearSw_StateRefused(CGearSw *work) {
    CGearSw_UpdateMain(work);
    if (CGearSw_AreTouchEffectsFinished(work)) {
        CGearSw_FreeTouchEffects(work);
        CGearSw_SetStateDebug(work, CGearSw_StateMain, 5045);
    }
}

static void CGearSw_SetActive(CGearSw *work, BOOL active) {
#ifndef PAPERWHITE2
    // Paper White 2: never dark for the connection (CGearSw_SetCommDark)
    if (!GFL_NetIsInitialized() && work->beacons) {
        CGearSw_SetCommDark(work);
    } else {
        CGearSw_ClearCommDark(work);
    }
#endif
    if (work->active != active) {
        if (!active) {
            CGearSw_SetEventDark(work);
        } else {
            CGearSw_ClearEventDark(work);
        }
        work->active = active;
    }
}

#ifndef PAPERWHITE2
static void CGearSw_UpdateIntrudeAlert(CGearSw *work, u32 state) {
    if (state == 3) {
        if (!work->intruded) {
            CGearSw_SetAlert(work, TRUE, FALSE);
            work->intruded = TRUE;
        }
    } else if (work->intruded == TRUE) {
        CGearSw_SetAlert(work, FALSE, FALSE);
        work->intruded = FALSE;
    }
}
#endif

#ifndef PAPERWHITE2
// Rings while the Xtransceiver is called
static void CGearSw_UpdateCallAlert(CGearSw *work, u32 state) {
    if (state == 0) {
        u32 bits = WihDwc_GetStatus(GameData_GetWifiList(work->gameData));
        FieldSound *fieldSound = GameData_GetFieldSoundSystem(work->gameData);

        if (bits & 8) {
            if (!work->ringing) {
                work->ringing = TRUE;
                CGearSw_SetAlert(work, TRUE, TRUE);
            }
            FieldSnd_RingRingtone(fieldSound);
        } else if (!(bits & 8)) {
            if (work->ringing) {
                FieldSnd_StopRingtone(fieldSound);
                work->ringing = FALSE;
                CGearSw_SetAlert(work, FALSE, FALSE);
            }
        }
    }
}
#endif

static void CGearSw_SetNotice(CGearSw *work, int notice) {
    switch (notice) {
    case NOTICE_KEEP:
        break;
    case NOTICE_NONE:
        CGearSw_StopNoticeGlow(work);
        work->logNotice = FALSE;
        CGearSw_SetActorAnim(work->actors[ACTOR_NOTICE], 16);
        break;
    case NOTICE_LOG:
        CGearSw_StopNoticeGlow(work);
        work->logNotice = TRUE;
        CGearSw_SetActorAnim(work->actors[ACTOR_NOTICE], 20);
        break;
    case NOTICE_NEW:
        CGearSw_StartNoticeGlow(work);
        work->logNotice = FALSE;
        CGearSw_SetActorAnim(work->actors[ACTOR_NOTICE], 18);
        break;
    }
}

#ifndef PAPERWHITE2
static void CGearSw_UpdateNotices(CGearSw *work) {
    if (!CGearSw_IsIdle(work)) {
        return;
    }
    if (GameBeaconSys_CheckNotice(0)) {
        if (!work->radarNotice) {
            CGearSw_SetActorAnim(work->actors[ACTOR_RADAR], 15);
            work->radarNotice = TRUE;
        }
    } else if (work->radarNotice) {
        CGearSw_SetActorAnim(work->actors[ACTOR_RADAR], 12);
        work->radarNotice = FALSE;
    }
    if (GameBeaconSys_CheckNotice(2)) {
        if (!work->newNotice) {
            CGearSw_SetNotice(work, NOTICE_NEW);
        }
    } else if (GameBeaconSys_CheckNotice(1)) {
        if (!work->logNotice) {
            CGearSw_SetNotice(work, NOTICE_LOG);
        }
    } else if (work->logNotice || work->newNotice) {
        CGearSw_SetNotice(work, NOTICE_NONE);
    }
}
#endif
