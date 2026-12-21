#include "types.h"
#include "app/pokedex_detail.h"
#include "app/pokedex_info.h"
#include "app/ui/ui_scene.h"
#include "constants/abilities.h"
#include "constants/arc.h"
#include "constants/items.h"
#include "constants/language.h"
#include "constants/pokemon.h"
#include "constants/sound.h"
#include "constants/species.h"
#include "constants/text_banks.h"
#include "gfl/arc.h"
#include "gfl/bg_sys.h"
#include "gfl/bmp.h"
#include "gfl/clact.h"
#include "gfl/heap.h"
#include "gfl/key.h"
#include "gfl/msg.h"
#include "gfl/overlay.h"
#include "gfl/sound.h"
#include "gfl/std.h"
#include "gfl/str.h"
#include "gfl/tcb.h"
#include "gfl/touchpanel.h"
#include "gfl/ui.h"
#include "nitro/fx.h"
#include "nitro/gx.h"
#include "paperwhite2/habitat_dex.h"
#include "paperwhite2/pokedex_info.h"
#include "pml/personal.h"
#include "pml/poke_graphic.h"
#include "save/pokedex_savedata.h"
#include "system/app_taskmenu.h"
#include "system/game_data.h"
#include "system/gf_font.h"
#include "system/mcss.h"
#include "system/printsys.h"
#include "system/wordset.h"
#include "text/system/pokedex_data.h"

// Paper White 2: the Pokédex detail screen's info page (docs/paperwhite2/design/pokedex.md, step 2). The detail screen
// shows the main engine on the top screen while this page runs (pokedex_detail.c), so the top has the 3D: the
// Pokémon's entry from overlay 296, as the original's bottom screen showed it, with the battle's animated sprite (MCSS,
// on BG 0) where the still one was. The bottom screen, the sub engine's, has the sub-pages Stats, Data, Moves, Evo and
// Matchups (paperwhite2_pokedex_info_panels.c), and, on Stats, the buttons Flavour, Turn, Cry, Form, Shiny and
// Abilities in the menus' style. A button that can't do anything for the Pokémon is hidden, and the others close up
// from the top. Flavour shows the other games' entries of the species in turn in place of this game's, with a tab
// naming the game (paperwhite2_pokedex_info_flavour.c), and Select the entry in the Pokédex's other languages, as the
// original's Language did. Abilities shows the species' abilities in turn in the entry's text window, in place of its
// description, and on Data that window shows the species' wild held items. On Matchups, a button for each of the
// species' abilities picks the one whose effect the type chart shows. Moves lists a set of the Pokémon's moves, with a
// panel of the cursor's move over the top screen (paperwhite2_pokedex_move_panel.c). Evo shows the Pokémon's family,
// and touching one of it opens its page. Left and Right step through the sub-pages, L and R through the sub-pages and
// Moves' sets in one ring; the touch bar's Left and Right (to Area, Cry and Forms, still there by touch) are the page's
// while it runs, and on Moves its Up and Down and, while the panel is open, its B

// Where the sprite stands on the top screen, in pixels, in the entry's left panel, where the original's still sprite
// had its 96 by 96 frame centered at 50, 72: its middle at SPRITE_X, and its visible pixels' middle at y 72, its feet
// as far below that as SPRITE_MIDDLES_FILE says. That is the frame's center and the middle of the panel's track,
// between its dashed rows (y 45-46 and 97-98); the grey stripe around them (y 33 to 100) is deeper above, so its own
// middle, 67, looked high
#define SPRITE_X 50
#define SPRITE_MIDDLE_Y 72
// ARCID_POKEDEX_GRA's member that tools/paperwhite2/pokedex_sprites.py makes (after Evo's, pokedex_evo.py): a u8 for
// each member of the battle sprites' archive, for a sprite's characters how far above its feet its visible pixels'
// middle is on its first frame
#define SPRITE_MIDDLES_FILE 161
// The size of a pixel at the sprites' depth: the detail screen's camera (pokedex_detail_graphic.c), 70 units away with
// a 40 degree field of view, shows 2 * 70 * tan(20 degrees) units in the screen's 192 pixels
#define SPRITE_PIXEL_SIZE FX32_CONST(0.2654)
#define SCREEN_CENTER_X 128
#define SCREEN_CENTER_Y 96
// The sprites at once: the shown one, and its next while that loads, each in its own place in the texture VRAM
#define SPRITE_CAPACITY 2

// The buttons' column on the bottom screen, in tiles, on POKEDEX_INFO_BUTTON_BG: the shown buttons from the top, in
// BUTTON_* order with no gaps
#define BUTTON_X 22
#define BUTTON_Y 3
#define BUTTON_WIDTH 9
#define BUTTON_HEIGHT 3
#define BUTTON_PITCH 3
// The text's colors in the buttons' palettes, as the menus' YES and NO have them
#define BUTTON_TEXT_COLOR PRINT_COLOR(14, 15, 3)

// The page's text in the entry's text window (PokedexInfo_BeginOtherText), in its pixels: its lines where the
// description's are, and the held items' rates ending (their last column the one before) as far in from the window's
// right as the lines start from its left. An ability's name is in the gold, which of the species' abilities it is in a
// lighter grey than the entry's labels' with a dark shadow (on the dark panel), the rest in the entry's white
#define TOP_TEXT_X 2
#define TOP_TEXT_Y 5
#define TOP_TEXT_LINE_PITCH 16
#define TOP_TEXT_GOLD PRINT_COLOR(POKEDEX_INFO_TEXT_GOLD, POKEDEX_INFO_TEXT_SHADOW, 0)
#define TOP_TEXT_WHITE PRINT_COLOR(POKEDEX_INFO_TEXT_WHITE, POKEDEX_INFO_TEXT_SHADOW, 0)
#define TOP_TEXT_GREY PRINT_COLOR(POKEDEX_INFO_TEXT_LIGHT_GREY, POKEDEX_INFO_TEXT_DARK_SHADOW, 0)
// The wild held items, as the field gives them (FieldEncount_SetRandomHeldItem, enc_pokeset.c's HELD_ITEM_RATES): the
// first 50% and the second 5% of the time, the third 1% in dark grass only (its rate says so), and a first that is
// also the second always
#define HELD_ITEM_COUNT 3
#define HELD_ITEM_DARK_GRASS 2
#define HELD_ITEM_ALWAYS 100

// Matchups' ability buttons, in tiles: a row along the bottom of the sub-page above the touch bar, side by side and
// centered on ABILITY_BUTTON_CENTER_X, as many as the species has abilities. A name wider than the button's text area
// (its width less 16 pixels of frame) in font 0 is in font 1
#define ABILITY_BUTTON_CENTER_X 16
#define ABILITY_BUTTON_Y 18
#define ABILITY_BUTTON_WIDTH 10
#define ABILITY_BUTTON_HEIGHT 3
#define ABILITY_BUTTON_TEXT_WIDTH (ABILITY_BUTTON_WIDTH * 8 - 16)
// The two abilities and the hidden one
#define ABILITY_MAX 3

// The entry's languages other than the game's, as PokedexInfo numbers them, and the game's own after them
#define LANGUAGE_COUNT 6
#define LANGUAGE_GAME LANGUAGE_COUNT

// Seen with any sex, or in either color
#define SEX_ANY (GENDER_UNKNOWN + 1)
#define RARE_ANY 2

enum {
    SEQ_INIT,
    SEQ_FADE_IN,
    SEQ_WAIT_FADE_IN,
    SEQ_MAIN,
    SEQ_WAIT_FADE_OUT,
    SEQ_WAIT_HEADBAR,
    SEQ_EXIT,
};

// How the page ends
enum {
    EXIT_NONE,
    EXIT_PAGE,
    EXIT_SCREEN,
};

// The buttons, top to bottom
enum {
    BUTTON_FLAVOUR,
    BUTTON_TURN,
    BUTTON_CRY,
    BUTTON_FORM,
    BUTTON_SHINY,
    BUTTON_ABILITIES,
    BUTTON_COUNT,
};
#define BUTTON_NONE BUTTON_COUNT

typedef struct {
    PokedexInfo *entry;
    PokedexDetailBlend *blendMain;
    PokedexDetailBlend *blendSub;
    int exit;
    BOOL inputEnabled;
    // Font 0, and the categories, heights and weights, for the entry
    Font *font;
    MsgData *msgData[3];
    PokedexInfoPanels *panels;
    u32 subpage;
    AppTaskMenuRes *buttonRes;
    // The same buttons with font 1's text
    AppTaskMenuRes *smallButtonRes;
    // The shown sub-page's buttons: Stats' by BUTTON_*, Matchups' by ability
    AppTaskMenuWin *buttons[BUTTON_COUNT];
    // The button flashing after a touch, or BUTTON_NONE
    u32 pushed;
    MCSSSystem *mcssSys;
    // The shown sprite, and the next one (another form, color or side, another Pokémon) while its characters and
    // palette load, after which it replaces the shown one in the same frame
    MCSS *mcss;
    MCSS *nextMcss;
    // The next sprite's SPRITE_MIDDLES_FILE entry, read by the file system, so in the heap
    u8 spriteMiddle;
    void *tcbBuffer;
    TCBManager *tcbMgr;
    // What the page shows: the Pokémon, its form, sex and color, Spinda's spots, whether it has been caught, its back
    // or its front, and the entry's language
    u16 species;
    u16 form;
    u16 sex;
    u16 rare;
    u32 personality;
    BOOL caught;
    BOOL back;
    u32 language;
    // The shown form's distinct abilities, the hidden one once caught, and the one Matchups shows, by its place
    u16 abilities[ABILITY_MAX];
    u32 abilityCount;
    u32 chosenAbility;
    // The ability that the top screen's text window shows on Stats, by its place in sAbilityParams, or ABILITY_MAX for
    // the description, and whether the window shows the page's text (an ability, the held items or another game's
    // entry)
    u32 shownAbility;
    BOOL otherText;
    // The other games' entries of the species, the one shown in place of the description (from 1), or 0 for this
    // game's own, and whether the window shows it, which shows its tab
    PokedexInfoFlavour *flavour;
    u32 flavourEntry;
    BOOL flavourShown;
    // Moves' set, which it keeps when another sub-page shows, and the top screen's panel of its moves
    PokedexInfoMoves moves;
    PokedexMovePanel *movePanel;
    // Whether Moves shows the panel: on as Moves is entered, by A and by a touch on a row, off by B
    BOOL movePanelOn;
    // The shown Pokémon's entry, under the open panel or Area's map, is changed only as they close
    BOOL entryStale;
    // A touch held on the scroll bar scrolls the list, and the panel shows the cursor's move as it lets go
    BOOL draggingKnob;
} PokedexInfoPageWork;

static void PokedexInfoPage_LoadPokemon(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                        PokedexDetailCommon *common);
static void PokedexInfoPage_ChangePokemon(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                          PokedexDetailCommon *common);
static void PokedexInfoPage_CheckInput(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                       PokedexDetailCommon *common);
static void PokedexInfoPage_SetSubpage(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                       PokedexDetailCommon *common, u32 subpage);
static void PokedexInfoPage_ShowSubpage(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                        PokedexDetailCommon *common);
static void PokedexInfoPage_ShowPanels(PokedexInfoPageWork *wk);
static void PokedexInfoPage_Step(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk, PokedexDetailCommon *common,
                                 BOOL forward);
static void PokedexInfoPage_Cycle(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk, PokedexDetailCommon *common,
                                  BOOL forward);
static void PokedexInfoPage_SetMoveSet(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                       PokedexDetailCommon *common, u32 set);
static BOOL PokedexInfoPage_CheckMovesInput(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                            PokedexDetailCommon *common);
static BOOL PokedexInfoPage_CheckKnobDrag(PokedexInfoPageWork *wk, PokedexDetailCommon *common);
static BOOL PokedexInfoPage_CheckEvoInput(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                          PokedexDetailCommon *common);
static void PokedexInfoPage_ShowMove(PokedexInfoPageWork *wk, PokedexDetailCommon *common);
static void PokedexInfoPage_UpdateMovePanel(PokedexInfoPageWork *wk, PokedexDetailCommon *common);
static void PokedexInfoPage_CloseMovePanel(PokedexInfoPageWork *wk);
static void PokedexInfoPage_ShowAreaMap(PokedexInfoPageWork *wk, PokedexDetailCommon *common);
static void PokedexInfoPage_CloseAreaMap(PokedexInfoPageWork *wk, BOOL now);
static BOOL PokedexInfoPage_IsEntryHidden(PokedexInfoPageWork *wk);
static void PokedexInfoPage_TakeTouchbarKeys(PokedexInfoPageWork *wk, PokedexDetailCommon *common);
static void PokedexInfoPage_LoadAbilities(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk);
static void PokedexInfoPage_CreateMCSS(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk);
static void PokedexInfoPage_FreeMCSS(PokedexInfoPageWork *wk);
static void PokedexInfoPage_AddSprite(PokedexInfoPageWork *wk);
static void PokedexInfoPage_SwapSprite(PokedexInfoPageWork *wk);
static void PokedexInfoPage_RemoveSprites(PokedexInfoPageWork *wk);
static void PokedexInfoPage_ResetButtons(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                         PokedexDetailCommon *common);
static void PokedexInfoPage_CreateStatsButtons(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                               PokedexDetailCommon *common);
static void PokedexInfoPage_CreateAbilityButtons(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk);
static void PokedexInfoPage_PrintButtons(PokedexDetailCommon *common);
static void PokedexInfoPage_FreeButtons(PokedexInfoPageWork *wk, PokedexDetailCommon *common);
static void PokedexInfoPage_EndPush(PokedexInfoPageWork *wk, PokedexDetailCommon *common);
static void PokedexInfoPage_UpdateButtons(PokedexInfoPageWork *wk, PokedexDetailCommon *common);
static BOOL PokedexInfoPage_CheckButtons(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                         PokedexDetailCommon *common);
static BOOL PokedexInfoPage_GetButtonPlace(PokedexInfoPageWork *wk, u32 button, u32 *x, u32 *y, u32 *width,
                                           u32 *height);
static void PokedexInfoPage_PressButton(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                        PokedexDetailCommon *common, u32 button);
static BOOL PokedexInfoPage_IsButtonUsable(PokedexInfoPageWork *wk, PokedexDetailCommon *common, u32 button);
static BOOL PokedexInfoPage_HasSeenForm(PokeDexSave *pokedex, u16 species, u32 form, u32 sex, u32 rare);
static BOOL PokedexInfoPage_FindLook(PokeDexSave *pokedex, u16 species, u32 form, BOOL female, u32 *sex);
static u32 PokedexInfoPage_CountSeenLooks(PokeDexSave *pokedex, u16 species);
static void PokedexInfoPage_NextForm(PokeDexSave *pokedex, PokedexInfoPageWork *wk);
static BOOL PokedexInfoPage_HasLanguage(PokeDexSave *pokedex, u16 species, u32 language);
static BOOL PokedexInfoPage_HasOtherLanguage(PokeDexSave *pokedex, u16 species);
static void PokedexInfoPage_NextLanguage(PokedexDetailInfoParam *param, PokeDexSave *pokedex, PokedexInfoPageWork *wk);
static void PokedexInfoPage_DrawFlavour(PokedexInfoPageWork *wk);
static void PokedexInfoPage_NextShownAbility(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk);
static void PokedexInfoPage_ShowTopText(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk);
static void PokedexInfoPage_EndOtherText(PokedexInfoPageWork *wk);
static void PokedexInfoPage_DrawAbility(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk, GFLBitmap *bitmap);
static void PokedexInfoPage_DrawHeldItems(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk, GFLBitmap *bitmap);
static void PokedexInfoPage_DrawItemLine(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk, GFLBitmap *bitmap,
                                         MsgData *names, u32 line, u32 item, u32 rate, BOOL darkGrass);
static void PokedexInfoPage_DrawRight(PokedexInfoPageWork *wk, GFLBitmap *bitmap, const StrBuf *text, u32 y, u16 color);
static void PokedexInfoPage_DrawCentered(PokedexInfoPageWork *wk, GFLBitmap *bitmap, u32 messageId, u32 line);

// The language codes of PokedexInfo's languages: Japanese, French, German, Italian, Spanish and Korean
static const u8 sLanguageCodes[LANGUAGE_COUNT] = {
    LANGUAGE_JAPANESE, LANGUAGE_FRENCH, LANGUAGE_GERMAN, LANGUAGE_ITALIAN, LANGUAGE_SPANISH, LANGUAGE_KOREAN,
};

// The personal data's abilities, the hidden one last
static const u8 sAbilityParams[ABILITY_MAX] = {
    PERSONAL_ABILITY_1,
    PERSONAL_ABILITY_2,
    PERSONAL_ABILITY_HIDDEN,
};

static const u16 sButtonLabels[BUTTON_COUNT] = {
    PokedexData_Text_Flavour, PokedexData_Text_Turn,  PokedexData_Text_Cry,
    PokedexData_Text_Form,    PokedexData_Text_Shiny, PokedexData_Text_Abilities,
};

// Which of the species' abilities the top screen shows, by its place in sAbilityParams
static const u16 sAbilitySlotLabels[ABILITY_MAX] = {
    PokedexData_Text_AbilitySlot1,
    PokedexData_Text_AbilitySlot2,
    PokedexData_Text_AbilitySlotHidden,
};

// The held items' rates, by their place in the personal data
static const u8 sHeldItemRates[HELD_ITEM_COUNT] = { 50, 5, 1 };

BOOL PokedexInfoPage_Init(PokedexDetailProcSys *sys, int *seq, void *param_, void *work, PokedexDetailCommon *common) {
    PokedexDetailInfoParam *param = param_;
    PokedexInfoPageWork *wk;

    GFL_OvlLoad(OVERLAY_APP_UI);
    GFL_OvlLoad(OVERLAY_POKEDEX_INFO);
    wk = PokedexDetailProcSys_AllocWork(sys, sizeof(PokedexInfoPageWork), param->heapId);
    MI_CpuFill8(wk, 0, sizeof(PokedexInfoPageWork));
    wk->pushed = BUTTON_NONE;
    wk->language = LANGUAGE_GAME;
    wk->shownAbility = ABILITY_MAX;
    wk->blendMain = PokedexDetailBlend_Create(param->heapId);
    wk->blendSub = PokedexDetailBlend_Create(param->heapId);
    PokedexDetailBlend_InitPlanes(wk->blendMain);
    PokedexDetailBlend_InitPlanes(wk->blendSub);
    // The entry's text shares BG 1 with the head bar, so BG 1 fades with the page on the top screen, the bar with it,
    // and the OBJs too (the type icons, the footprint, Area's glows and box)
    wk->blendMain->plane1 |= GX_BLEND_PLANEMASK_BG1 | GX_BLEND_PLANEMASK_OBJ;
    // with no second targets, as BG 0's 3D (the sprite) takes no brightness over a second target: the hardware
    // blends a 3D pixel over one by its alpha whatever BLDCNT's effect, so with the original's second targets the
    // sprite stayed whole as the rest faded. A translucent OBJ (the type icons) faded only by blending over a second
    // target; with none it takes the brightness as a first target, so OBJ is one
    wk->blendMain->plane2 = GX_BLEND_PLANEMASK_NONE;
    PokedexDetailBlend_SetOut(0, wk->blendMain);
    PokedexDetailBlend_SetOut(1, wk->blendSub);
    wk->exit = EXIT_NONE;
    wk->inputEnabled = TRUE;
    return TRUE;
}

BOOL PokedexInfoPage_Exit(PokedexDetailProcSys *sys, int *seq, void *param_, void *work, PokedexDetailCommon *common) {
    PokedexInfoPageWork *wk = work;

    PokedexInfoPage_FreeButtons(wk, common);
    PokedexInfoFlavour_Free(wk->flavour);
    AppTaskMenuRes_Free(wk->smallButtonRes);
    AppTaskMenuRes_Free(wk->buttonRes);
    // The panel and Area's map have the entry's text until they close, as the page's end closes them
    PokedexInfoPage_CloseMovePanel(wk);
    PokedexInfoPage_CloseAreaMap(wk, TRUE);
    PokedexMovePanel_Free(wk->movePanel);
    PokedexInfoPanels_Free(wk->panels);
    PokedexInfo_Free(wk->entry);
    GFL_FontFree(wk->font);
    GFL_MsgDataFree(wk->msgData[2]);
    GFL_MsgDataFree(wk->msgData[1]);
    GFL_MsgDataFree(wk->msgData[0]);
    PokedexDetailBlend_Free(wk->blendSub);
    PokedexDetailBlend_Free(wk->blendMain);
    // The other pages have the touch bar's keys
    PokedexDetailTouchbar_SetDisabledKeys(PokedexDetailCommon_GetTouchbar(common), 0);
    PokedexDetailProcSys_FreeWork(sys);
    GFL_OvlUnload(OVERLAY_POKEDEX_INFO);
    GFL_OvlUnload(OVERLAY_APP_UI);
    return TRUE;
}

BOOL PokedexInfoPage_Main(PokedexDetailProcSys *sys, int *seq, void *param_, void *work, PokedexDetailCommon *common) {
    PokedexDetailInfoParam *param = param_;
    PokedexInfoPageWork *wk = work;
    PokedexDetailGraphic *graphic = PokedexDetailCommon_GetGraphic(common);
    PokedexDetailTouchbar *touchbar = PokedexDetailCommon_GetTouchbar(common);
    PokedexDetailHeadbar *headbar = PokedexDetailCommon_GetHeadbar(common);

    switch (*seq) {
    case SEQ_INIT: {
        PokeDexSave *pokedex = GameData_GetPokedex(PokedexDetailCommon_GetGameData(common));
        BOOL national;
        u8 bg;

        *seq = SEQ_FADE_IN;
        wk->font = GFL_FontCreate(ARCID_FONT, 0, 1, FALSE, param->heapId);
        wk->msgData[0] = GFL_MsgSysLoadData(TRUE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_SPECIES_CATEGORIES, param->heapId);
        wk->msgData[1] = GFL_MsgSysLoadData(TRUE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_POKEDEX_HEIGHTS, param->heapId);
        wk->msgData[2] = GFL_MsgSysLoadData(TRUE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_POKEDEX_WEIGHTS, param->heapId);
        for (bg = 0; bg <= 7; bg++) {
            if (bg != 1 && bg != 5) {
                GFL_BGSysMoveBG(bg, BG_MOVE_SET_X, 0);
                GFL_BGSysMoveBG(bg, BG_MOVE_SET_Y, 0);
                GFL_BGSysClearBG(bg);
            }
        }

        if (PokedexDetailTouchbar_GetState(touchbar) != POKEDEX_DETAIL_TOUCHBAR_SHOWN) {
            PokedexDetailTouchbar_SetType(touchbar, POKEDEX_DETAIL_TOUCHBAR_GENERAL, POKEDEX_DETAIL_PAGE_INFO - 1,
                                          PokedexDetailCommon_GetCount(common) > 1 ? TRUE : FALSE);
            PokedexDetailTouchbar_Appear(touchbar, 0);
        } else {
            PokedexDetailTouchbar_SetPage(touchbar, POKEDEX_DETAIL_PAGE_INFO - 1);
        }
        PokedexDetailTouchbar_SetActive(touchbar, FALSE);
        PokedexInfoPage_TakeTouchbarKeys(wk, common);
        PokedexDetailTouchbar_SetCheck(
            touchbar, GameData_IsShortcutRegistered(PokedexDetailCommon_GetGameData(common), SHORTCUT_POKEDEX_INFO));
        // The entry moves BG 1 into place at once, so the bar is shown with it rather than sliding in, and both fade
        // in with the page
        if (PokedexDetailHeadbar_GetState(headbar) != POKEDEX_DETAIL_TOUCHBAR_SHOWN) {
            PokedexDetailHeadbar_SetTitle(headbar, 0);
            PokedexDetailHeadbar_Appear(headbar);
        }

        GX_SetGraphicsMode(GX_DISPMODE_GRAPHICS, GX_BGMODE_0, GX_BG0_AS_3D);
        PokedexDetailGraphic_Create3D(graphic, param->heapId);
        PokedexInfoPage_CreateMCSS(param, wk);

        switch (PokeDex_GetMode(pokedex)) {
        case 0:
        default:
            national = FALSE;
            break;
        case 1:
            national = TRUE;
            break;
        case 2:
            national = PokeDex_IsNationalObtained(pokedex);
            break;
        }
        PokedexInfoPage_LoadPokemon(param, wk, common);
        wk->entry = PokedexInfo_Create(param->heapId, wk->species, wk->form, wk->sex, wk->rare, wk->personality,
                                       national, wk->caught, 2, 0, 1, PokedexDetailGraphic_GetClActUnit(graphic),
                                       wk->font, PokedexDetailCommon_GetPrintQueue(common), wk->msgData[0],
                                       wk->msgData[1], wk->msgData[2]);
        GFL_BGSysSetBGEnabled(2, TRUE);
        GFL_BGSysSetBGEnabled(3, TRUE);
        PokedexInfoPage_AddSprite(wk);

        wk->panels = PokedexInfoPanels_Create(param->heapId, wk->font, PokedexDetailGraphic_GetClActUnit(graphic),
                                              &wk->moves, PokedexDetailCommon_GetGameData(common));
        wk->movePanel =
            PokedexMovePanel_Create(param->heapId, wk->font, PokedexDetailGraphic_GetClActUnit(graphic), wk->blendMain);
        wk->buttonRes = AppTaskMenuRes_Create(POKEDEX_INFO_BUTTON_BG, POKEDEX_INFO_BUTTON_PALETTE, wk->font,
                                              PokedexDetailCommon_GetPrintQueue(common), param->heapId);
        wk->smallButtonRes = AppTaskMenuRes_Create(POKEDEX_INFO_BUTTON_BG, POKEDEX_INFO_BUTTON_PALETTE,
                                                   PokedexInfoPanels_GetSmallFont(wk->panels),
                                                   PokedexDetailCommon_GetPrintQueue(common), param->heapId);
        wk->flavour = PokedexInfoFlavour_Create(param->heapId, PokedexInfoPanels_GetSmallFont(wk->panels),
                                                PokedexDetailGraphic_GetClActUnit(graphic));
        PokedexInfoFlavour_LoadSpecies(wk->flavour, wk->species);
        GFL_BGSysSetBGPriority(POKEDEX_INFO_BUTTON_BG, POKEDEX_INFO_ART_PRIORITY);
        GFL_BGSysSetBGEnabled(POKEDEX_INFO_BUTTON_BG, TRUE);
        // Area after the Habitat List's Pokémon, else Stats
        wk->subpage = PaperWhite2_HabitatDex_TakeInfoArea() ? POKEDEX_INFO_SUBPAGE_AREA : POKEDEX_INFO_SUBPAGE_STATS;
        PokedexInfoPage_ShowSubpage(param, wk, common);
        break;
    }
    case SEQ_FADE_IN:
        // The fade waits for the sprite, which loads in the VBlanks after it is added, so it shows with the rest
        if (wk->mcss == NULL) {
            break;
        }
        *seq = SEQ_WAIT_FADE_IN;
        PokedexDetailBlend_StartIn(wk->blendMain);
        PokedexDetailBlend_StartIn(wk->blendSub);
        break;
    case SEQ_WAIT_FADE_IN:
        if (!PokedexDetailBlend_IsActive(wk->blendMain) &&
            PokedexDetailTouchbar_GetState(touchbar) == POKEDEX_DETAIL_TOUCHBAR_SHOWN &&
            PokedexDetailHeadbar_GetState(headbar) == POKEDEX_DETAIL_TOUCHBAR_SHOWN) {
            PokedexDetailTouchbar_Unlock(touchbar);
            PokedexDetailTouchbar_SetActive(touchbar, TRUE);
            *seq = SEQ_MAIN;
        }
        break;
    case SEQ_MAIN:
        // The previous Pokémon's type icons and footprint, once hidden on screen, go before this frame's input can load
        // (a sub-page's OBJs: Area's map, Evo's icons)
        PokedexInfo_FreeHiddenSlots(wk->entry);
        // Keys that the page gave back go back to the bar only now, after the frame that the page took them in, so
        // that the bar doesn't also see the key that closed the move panel
        PokedexInfoPage_TakeTouchbarKeys(wk, common);
        if (wk->exit != EXIT_NONE) {
            PokedexInfoPage_CloseMovePanel(wk);
            *seq = SEQ_WAIT_FADE_OUT;
            PokedexDetailBlend_StartOut(wk->blendMain);
            PokedexDetailBlend_StartOut(wk->blendSub);
            if (wk->exit == EXIT_SCREEN) {
                PokedexDetailTouchbar_Disappear(touchbar, 0);
            }
        } else {
            if (!PokedexDetailTouchbar_IsArrowTriggered(touchbar) && wk->inputEnabled && wk->pushed == BUTTON_NONE) {
                PokedexInfoPage_CheckInput(param, wk, common);
            }
            // Area's shaking rows and its glow, which the page's fades don't share the blending with
            PokedexInfoPanels_UpdateArea(wk->panels);
        }
        break;
    case SEQ_WAIT_FADE_OUT:
        // The head bar slides out once the screen is dark, so the entry's text on its BG isn't seen moving with it
        if (!PokedexDetailBlend_IsActive(wk->blendMain) && !PokedexDetailBlend_IsActive(wk->blendSub)) {
            PokedexDetailHeadbar_Disappear(headbar);
            *seq = SEQ_WAIT_HEADBAR;
        }
        break;
    case SEQ_WAIT_HEADBAR:
        if (PokedexDetailHeadbar_GetState(headbar) == POKEDEX_DETAIL_TOUCHBAR_HIDDEN &&
            (wk->exit != EXIT_SCREEN || PokedexDetailTouchbar_GetState(touchbar) == POKEDEX_DETAIL_TOUCHBAR_HIDDEN)) {
            *seq = SEQ_EXIT;
        }
        break;
    case SEQ_EXIT:
        // Area's map gives BGs 2 and 3 and the entry's text back, the screen dark. The other pages expect BG 0 in 2D
        PokedexInfoPage_CloseAreaMap(wk, TRUE);
        PokedexInfoPage_FreeMCSS(wk);
        PokedexDetailGraphic_Free3D(graphic);
        GX_SetGraphicsMode(GX_DISPMODE_GRAPHICS, GX_BGMODE_0, GX_BG0_AS_2D);
        return TRUE;
    }

    if (*seq >= SEQ_WAIT_FADE_IN) {
        PokedexInfo_Update(wk->entry);
        PokedexInfoPanels_Update(wk->panels);
        PokedexInfoPage_UpdateButtons(wk, common);
        // The tab of the entry the window shows, or of the form while the window has the caught species'
        // description, which lands in the VBlank that the entry's text does
        PokedexInfoFlavour_ShowTab(wk->flavour,
                                   wk->flavourShown && !PokedexInfoPage_IsEntryHidden(wk) ? wk->flavourEntry : 0,
                                   wk->caught && !wk->otherText && !PokedexInfoPage_IsEntryHidden(wk), wk->form);
    }
    if (wk->mcssSys != NULL) {
        GFL_TCBMgrUpdate(wk->tcbMgr);
        MCSSSys_Update(wk->mcssSys);
        PokedexInfoPage_SwapSprite(wk);
    }
    PokedexDetailBlend_Update(wk->blendMain, wk->blendSub);
    return FALSE;
}

// As the original page: input waits while the touch bar's icons play their animations, and Up and Down change the
// Pokémon as their icons are pushed
void PokedexInfoPage_Command(PokedexDetailProcSys *sys, int *seq, void *param, void *work, PokedexDetailCommon *common,
                             int command) {
    PokedexInfoPageWork *wk = work;

    if (wk != NULL) {
        PokedexDetailTouchbar *touchbar = PokedexDetailCommon_GetTouchbar(common);
        BOOL unlock = FALSE;

        switch (command) {
        case POKEDEX_DETAIL_CMD_CLOSE_TOUCH:
        case POKEDEX_DETAIL_CMD_RETURN_TOUCH:
        case POKEDEX_DETAIL_CMD_CUR_D_TOUCH:
        case POKEDEX_DETAIL_CMD_CUR_U_TOUCH:
        case POKEDEX_DETAIL_CMD_CHECK_TOUCH:
        case POKEDEX_DETAIL_CMD_MAP_TOUCH:
        case POKEDEX_DETAIL_CMD_VOICE_TOUCH:
        case POKEDEX_DETAIL_CMD_FORM_TOUCH:
            wk->inputEnabled = FALSE;
            break;
        }
        switch (command) {
        case POKEDEX_DETAIL_CMD_CLOSE:
        case POKEDEX_DETAIL_CMD_RETURN:
        case POKEDEX_DETAIL_CMD_CUR_D:
        case POKEDEX_DETAIL_CMD_CUR_U:
        case POKEDEX_DETAIL_CMD_CHECK:
        case POKEDEX_DETAIL_CMD_MAP:
        case POKEDEX_DETAIL_CMD_VOICE:
        case POKEDEX_DETAIL_CMD_FORM:
            unlock = TRUE;
            wk->inputEnabled = TRUE;
            break;
        }

        switch (command) {
        // A party's list can have a species twice, each its own Pokémon, so the place in the list says whether the
        // Pokémon changed
        case POKEDEX_DETAIL_CMD_CUR_D_TOUCH: {
            u16 index = *common->index;

            PokedexDetailCommon_GoNext(common);
            if (index != *common->index && wk->entry != NULL) {
                PokedexInfoPage_ChangePokemon(param, wk, common);
            }
            break;
        }
        case POKEDEX_DETAIL_CMD_CUR_U_TOUCH: {
            u16 index = *common->index;

            PokedexDetailCommon_GoPrev(common);
            if (index != *common->index && wk->entry != NULL) {
                PokedexInfoPage_ChangePokemon(param, wk, common);
            }
            break;
        }
        }

        switch (command) {
        case POKEDEX_DETAIL_CMD_NONE:
            break;
        case POKEDEX_DETAIL_CMD_CLOSE:
        case POKEDEX_DETAIL_CMD_RETURN:
            wk->exit = EXIT_SCREEN;
            break;
        case POKEDEX_DETAIL_CMD_MAP:
        case POKEDEX_DETAIL_CMD_VOICE:
        case POKEDEX_DETAIL_CMD_FORM:
            wk->exit = EXIT_PAGE;
            break;
        case POKEDEX_DETAIL_CMD_CUR_D:
        case POKEDEX_DETAIL_CMD_CUR_U:
            PokedexDetailTouchbar_Unlock(touchbar);
            break;
        case POKEDEX_DETAIL_CMD_CHECK:
            GameData_SetKeyItemRegistration(PokedexDetailCommon_GetGameData(common), SHORTCUT_POKEDEX_INFO,
                                            PokedexDetailTouchbar_GetCheck(touchbar));
            PokedexDetailTouchbar_Unlock(touchbar);
            break;
        default:
            if (unlock) {
                PokedexDetailTouchbar_Unlock(touchbar);
            }
            break;
        }
    }
}

void PokedexInfoPage_Draw(PokedexDetailProcSys *sys, int *seq, void *param, void *work, PokedexDetailCommon *common) {
    PokedexInfoPageWork *wk = work;

    if (wk != NULL && wk->mcssSys != NULL) {
        MCSSSys_Draw(wk->mcssSys);
    }
}

// The Pokémon the list is at, as the Pokédex shows it, or a party Pokémon as it is (paperwhite2/pokedex_shortcut.h),
// from the front, with this game's entry. The entry stays in its language if the Pokédex has the Pokémon's entry in it
static void PokedexInfoPage_LoadPokemon(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                        PokedexDetailCommon *common) {
    PokeDexSave *pokedex = GameData_GetPokedex(PokedexDetailCommon_GetGameData(common));
    u32 sex;
    u32 rare;
    u32 form;

    wk->species = PokedexDetailCommon_GetSpecies(common);
    if (common->pokemon != NULL) {
        const PokedexDetailPokemon *pokemon = &common->pokemon[*common->index];

        wk->sex = pokemon->sex;
        wk->rare = pokemon->rare;
        wk->form = pokemon->form;
        wk->personality = pokemon->personality;
        wk->caught = TRUE;
    } else {
        PokeDex_GetShownSexRareForm(pokedex, wk->species, &sex, &rare, &form, param->heapId);
        wk->sex = sex;
        wk->rare = rare;
        wk->form = form;
        wk->personality = 0;
        if (wk->species == SPECIES_SPINDA) {
            wk->personality = PokeDex_GetSpindaPersonality(pokedex, 0);
        }
        wk->caught = PokeDex_IsCaught(pokedex, wk->species);
    }
    wk->back = FALSE;
    wk->chosenAbility = 0;
    wk->shownAbility = ABILITY_MAX;
    wk->flavourEntry = 0;
    wk->flavourShown = FALSE;
    if (!PokedexInfoPage_HasLanguage(pokedex, wk->species, wk->language)) {
        wk->language = LANGUAGE_GAME;
    }
}

// The move panel stays open on Moves, on the new Pokémon's first move, over the entry, which changes as it closes. The
// top screen's text window goes back to the description, but on Data, where it shows the new Pokémon's held items
static void PokedexInfoPage_ChangePokemon(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                          PokedexDetailCommon *common) {
    PokedexInfoPage_LoadPokemon(param, wk, common);
    PokedexInfoFlavour_LoadSpecies(wk->flavour, wk->species);
    if (PokedexInfoPage_IsEntryHidden(wk)) {
        wk->entryStale = TRUE;
    } else {
        if (wk->subpage != POKEDEX_INFO_SUBPAGE_DATA) {
            PokedexInfoPage_EndOtherText(wk);
        }
        PokedexInfo_SetPokemonInLanguage(wk->entry, wk->species, wk->form, wk->sex, wk->rare, wk->personality,
                                         wk->caught, wk->language);
    }
    PokedexInfoPage_AddSprite(wk);
    PokedexInfoPage_ShowSubpage(param, wk, common);
}

// Touching a sub-page's tab switches to it, Moves takes its own touches and keys, and on Stats and Matchups touching a
// button pushes it; Left and Right step through the sub-pages, L and R through the sub-pages and Moves' sets, and
// Select through the languages the Pokédex has the entry in
static void PokedexInfoPage_CheckInput(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                       PokedexDetailCommon *common) {
    u32 typed = GCTX_HIDGetTypedKeys();
    u32 touched = PokedexInfoPanels_GetTouchedSubpage();

    if (touched != POKEDEX_INFO_SUBPAGE_COUNT) {
        if (touched != wk->subpage) {
            GCTX_HIDSetUsingTouch(TRUE);
            PokedexInfoPage_SetSubpage(param, wk, common, touched);
        }
    } else if (wk->subpage == POKEDEX_INFO_SUBPAGE_MOVES && PokedexInfoPage_CheckMovesInput(param, wk, common)) {
        return;
    } else if (wk->subpage == POKEDEX_INFO_SUBPAGE_EVO && PokedexInfoPage_CheckEvoInput(param, wk, common)) {
        return;
    } else if (PokedexInfoPage_CheckButtons(param, wk, common)) {
        GCTX_HIDSetUsingTouch(TRUE);
    } else if (typed & (PAD_BUTTON_L | PAD_BUTTON_R)) {
        GCTX_HIDSetUsingTouch(FALSE);
        PokedexInfoPage_Cycle(param, wk, common, (typed & PAD_BUTTON_R) ? TRUE : FALSE);
    } else if (typed & PAD_KEY_RIGHT) {
        GCTX_HIDSetUsingTouch(FALSE);
        PokedexInfoPage_Step(param, wk, common, TRUE);
    } else if (typed & PAD_KEY_LEFT) {
        GCTX_HIDSetUsingTouch(FALSE);
        PokedexInfoPage_Step(param, wk, common, FALSE);
    } else if (typed & PAD_BUTTON_SELECT) {
        PokeDexSave *pokedex = GameData_GetPokedex(PokedexDetailCommon_GetGameData(common));

        if (PokedexInfoPage_HasOtherLanguage(pokedex, wk->species) && !PokedexInfoPage_IsEntryHidden(wk)) {
            GCTX_HIDSetUsingTouch(FALSE);
            PokedexInfoPage_NextLanguage(param, pokedex, wk);
        }
    }
}

// The next or the previous of the sub-pages, wrapping round: Stats, Data, Moves (in the set it showed last), Evo,
// Matchups
static void PokedexInfoPage_Step(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk, PokedexDetailCommon *common,
                                 BOOL forward) {
    u32 subpage;

    if (forward) {
        subpage = (wk->subpage + 1) % POKEDEX_INFO_SUBPAGE_COUNT;
    } else {
        subpage = (wk->subpage + POKEDEX_INFO_SUBPAGE_COUNT - 1) % POKEDEX_INFO_SUBPAGE_COUNT;
    }
    PokedexInfoPage_SetSubpage(param, wk, common, subpage);
}

// L and R: the next or the previous of the sub-pages and Moves' sets in one ring, wrapping round: Stats, Data, Moves'
// Level Up, TM/HM, Tutor and Egg, Evo, Matchups. Moves is entered at its first set going forward, at its last going
// back
static void PokedexInfoPage_Cycle(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk, PokedexDetailCommon *common,
                                  BOOL forward) {
    u32 subpage;

    if (wk->subpage == POKEDEX_INFO_SUBPAGE_MOVES) {
        if (forward && wk->moves.set + 1 < POKEDEX_INFO_MOVES_SET_COUNT) {
            PokedexInfoPage_SetMoveSet(param, wk, common, wk->moves.set + 1);
            return;
        }
        if (!forward && wk->moves.set != 0) {
            PokedexInfoPage_SetMoveSet(param, wk, common, wk->moves.set - 1);
            return;
        }
    }
    if (forward) {
        subpage = (wk->subpage + 1) % POKEDEX_INFO_SUBPAGE_COUNT;
    } else {
        subpage = (wk->subpage + POKEDEX_INFO_SUBPAGE_COUNT - 1) % POKEDEX_INFO_SUBPAGE_COUNT;
    }
    if (subpage == POKEDEX_INFO_SUBPAGE_MOVES) {
        wk->moves.set = forward ? POKEDEX_INFO_MOVES_LEVEL_UP : POKEDEX_INFO_MOVES_SET_COUNT - 1;
    }
    PokedexInfoPage_SetSubpage(param, wk, common, subpage);
}

// Entering Moves turns its move panel on, and takes the touch bar's Up and Down at once, before the bar sees them this
// frame; leaving it closes the panel. The top screen's text window goes back to the description, or on Data shows the
// held items
static void PokedexInfoPage_SetSubpage(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                       PokedexDetailCommon *common, u32 subpage) {
    wk->subpage = subpage;
    wk->shownAbility = ABILITY_MAX;
    if (subpage == POKEDEX_INFO_SUBPAGE_MOVES) {
        wk->movePanelOn = TRUE;
        PokedexInfoPage_TakeTouchbarKeys(wk, common);
    }
    PokedexInfoPage_ShowSubpage(param, wk, common);
    GFL_SndSEPlay(SEQ_SE_SELECT1);
}

// Moves' set, its cursor on its first move, which the move panel shows if it is on
static void PokedexInfoPage_SetMoveSet(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                       PokedexDetailCommon *common, u32 set) {
    wk->moves.set = set;
    PokedexInfoPage_ShowSubpage(param, wk, common);
    GFL_SndSEPlay(SEQ_SE_SELECT1);
}

// Draws the sub-page of the shown Pokémon and form, with its buttons; Moves loads its set again, its cursor at the top,
// and the move panel shows its first move or closes, before the top screen's text window shows what the sub-page has
// there, as a closing panel gives the window back. Area's map closes before the move panel opens, and opens after it
// closes, as each takes the entry's text. The entry's text is printed at once, so that the next VBlank shows it with
// the rest
static void PokedexInfoPage_ShowSubpage(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                        PokedexDetailCommon *common) {
    wk->draggingKnob = FALSE;
    if (wk->subpage == POKEDEX_INFO_SUBPAGE_MOVES) {
        PokedexInfoMoves_Load(&wk->moves, wk->moves.set, wk->species, wk->form, param->heapId);
    }
    PokedexInfoPage_LoadAbilities(param, wk);
    PokedexInfoPage_ShowPanels(wk);
    PokedexInfoPage_ResetButtons(param, wk, common);
    if (wk->subpage != POKEDEX_INFO_SUBPAGE_AREA) {
        PokedexInfoPage_CloseAreaMap(wk, FALSE);
    }
    PokedexInfoPage_UpdateMovePanel(wk, common);
    if (wk->subpage == POKEDEX_INFO_SUBPAGE_AREA) {
        PokedexInfoPage_ShowAreaMap(wk, common);
    }
    PokedexInfoPage_ShowTopText(param, wk);
    PokedexInfo_PrintQueued(wk->entry);
}

// Area shows its map over the entry, with the shown Pokémon's places and its box
static void PokedexInfoPage_ShowAreaMap(PokedexInfoPageWork *wk, PokedexDetailCommon *common) {
    PokedexInfoArea *area = PokedexInfoPanels_GetArea(wk->panels);

    if (PokedexInfoArea_IsMapOpen(area)) {
        PokedexInfoArea_ShowPlaces(area);
    } else {
        PokedexInfoArea_OpenMap(area, wk->entry,
                                PokedexDetailGraphic_GetClActUnit(PokedexDetailCommon_GetGraphic(common)),
                                PokedexDetailCommon_GetGameData(common), wk->blendMain);
    }
    PokedexInfoArea_ShowPokemon(area, wk->species, wk->form, wk->sex);
}

// Leaving Area gives the entry back, of the Pokémon shown now if it changed meanwhile, which the VBlank that puts the
// entry's panels back shows (its label and windows go to VRAM in that VBlank, PokedexInfo_VBlankTask). It was printed
// a frame later, as its label's characters on BG 2, loaded at once then, would have shown on the map: the frames
// between showed the entry of the Pokémon before. Now while the screen is dark, at the page's end
static void PokedexInfoPage_CloseAreaMap(PokedexInfoPageWork *wk, BOOL now) {
    PokedexInfoArea *area = PokedexInfoPanels_GetArea(wk->panels);

    if (!PokedexInfoArea_IsMapOpen(area)) {
        return;
    }
    PokedexInfoArea_CloseMap(area, wk->entry, wk->language, now);
    if (wk->entryStale) {
        wk->entryStale = FALSE;
        PokedexInfo_SetPokemonInLanguage(wk->entry, wk->species, wk->form, wk->sex, wk->rare, wk->personality,
                                         wk->caught, wk->language);
    }
    PokedexInfoPage_DrawFlavour(wk);
}

// Whether the entry's text is freed, by the move panel or Area's map, so that it is printed only as they close
static BOOL PokedexInfoPage_IsEntryHidden(PokedexInfoPageWork *wk) {
    return PokedexMovePanel_IsOpen(wk->movePanel) || PokedexInfoArea_IsMapOpen(PokedexInfoPanels_GetArea(wk->panels));
}

// On Moves: touching a set's name shows that set; a touch on the scroll bar scrolls the list while it is held; touching
// a row puts the cursor on it and opens the move panel with its move, as A does with the cursor's; B closes the panel;
// Up and Down move the cursor, stopping at the list's ends, and show its move in the panel while it is open. Until the
// species is caught there is no list, so only the sets' names are touched (Up and Down are the touch bar's then).
// TRUE if one of them was used
static BOOL PokedexInfoPage_CheckMovesInput(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                            PokedexDetailCommon *common) {
    u32 pressed = GCTX_HIDGetPressedKeys();
    u32 typed = GCTX_HIDGetTypedKeys();
    u32 set = PokedexInfoPanels_GetTouchedMoveSet();
    u32 row = PokedexInfoPanels_GetTouchedMoveRow();
    BOOL open = PokedexMovePanel_IsOpen(wk->movePanel);

    if (wk->caught && PokedexInfoPage_CheckKnobDrag(wk, common)) {
        return TRUE;
    }
    if (set != POKEDEX_INFO_MOVES_SET_COUNT) {
        if (set != wk->moves.set) {
            GCTX_HIDSetUsingTouch(TRUE);
            PokedexInfoPage_SetMoveSet(param, wk, common, set);
        }
        return TRUE;
    }
    if (!wk->caught) {
        return FALSE;
    }
    if (row != POKEDEX_INFO_MOVE_ROWS) {
        if (PokedexInfoMoves_SelectRow(&wk->moves, row)) {
            GCTX_HIDSetUsingTouch(TRUE);
            wk->movePanelOn = TRUE;
            PokedexInfoPanels_ShowMoves(wk->panels);
            PokedexInfoPage_ShowMove(wk, common);
            GFL_SndSEPlay(SEQ_SE_DECIDE1);
        }
        return TRUE;
    }
    if ((pressed & PAD_BUTTON_B) && open) {
        GCTX_HIDSetUsingTouch(FALSE);
        wk->movePanelOn = FALSE;
        PokedexInfoPage_CloseMovePanel(wk);
        GFL_SndSEPlay(SEQ_SE_CANCEL1);
        return TRUE;
    }
    if ((pressed & PAD_BUTTON_A) && !open && wk->moves.count != 0) {
        GCTX_HIDSetUsingTouch(FALSE);
        wk->movePanelOn = TRUE;
        PokedexInfoPage_ShowMove(wk, common);
        GFL_SndSEPlay(SEQ_SE_DECIDE1);
        return TRUE;
    }
    if (typed & (PAD_KEY_UP | PAD_KEY_DOWN)) {
        GCTX_HIDSetUsingTouch(FALSE);
        if (PokedexInfoMoves_MoveCursor(&wk->moves, (typed & PAD_KEY_UP) ? -1 : 1)) {
            PokedexInfoPanels_ShowMoves(wk->panels);
            if (open) {
                PokedexInfoPage_ShowMove(wk, common);
            }
            GFL_SndSEPlay(SEQ_SE_SELECT1);
        }
        return TRUE;
    }
    return FALSE;
}

// A touch on the scroll bar's track, of a list longer than its rows, starts a drag: while it is held, the list scrolls
// to the place on the track that it is at, as the Pokédex's list does (FrameList's bar), the cursor staying on its
// row; as it lets go, the open panel shows the cursor's move. TRUE while it lasts
static BOOL PokedexInfoPage_CheckKnobDrag(PokedexInfoPageWork *wk, PokedexDetailCommon *common) {
    u32 scroll;

    if (!wk->draggingKnob) {
        if (wk->moves.count <= POKEDEX_INFO_MOVE_ROWS || !PokedexInfoPanels_IsMoveTrackTouched()) {
            return FALSE;
        }
        GCTX_HIDSetUsingTouch(TRUE);
        wk->draggingKnob = TRUE;
        GFL_SndSEPlay(SEQ_SE_SELECT1);
    }
    if (PokedexInfoPanels_GetHeldMoveScroll(wk->panels, &scroll)) {
        if (PokedexInfoMoves_SetScroll(&wk->moves, scroll)) {
            PokedexInfoPanels_ShowMoves(wk->panels);
        }
        return TRUE;
    }
    wk->draggingKnob = FALSE;
    if (PokedexMovePanel_IsOpen(wk->movePanel)) {
        PokedexInfoPage_ShowMove(wk, common);
    }
    return TRUE;
}

// On Evo, touching a species of the family, by its icon or its row, shows its page, as the touch bar's arrows change
// the Pokémon, if it has been seen and is in the list that the detail screen pages through (a search's list may leave
// it out); otherwise it beeps. TRUE if a species was touched
static BOOL PokedexInfoPage_CheckEvoInput(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                          PokedexDetailCommon *common) {
    PokeDexSave *pokedex = GameData_GetPokedex(PokedexDetailCommon_GetGameData(common));
    u16 species = PokedexInfoPanels_GetTouchedEvoSpecies(wk->panels);
    u32 i;

    if (species == SPECIES_NONE) {
        return FALSE;
    }
    GCTX_HIDSetUsingTouch(TRUE);
    if (species == wk->species) {
        return TRUE;
    }
    if (PokeDex_IsSeen(pokedex, species)) {
        for (i = 0; i < common->count; i++) {
            if (common->list[i] == species) {
                *common->index = i;
                PokedexInfoPage_ChangePokemon(param, wk, common);
                GFL_SndSEPlay(SEQ_SE_DECIDE1);
                return TRUE;
            }
        }
    }
    GFL_SndSEPlay(SEQ_SE_BEEP);
    return TRUE;
}

// Opens the move panel with the cursor's move, or shows it there, and takes the touch bar's B at once, which closes it
static void PokedexInfoPage_ShowMove(PokedexInfoPageWork *wk, PokedexDetailCommon *common) {
    PokedexMovePanel_Show(wk->movePanel, wk->entry, wk->moves.moves[wk->moves.cursor].move);
    PokedexInfoPage_TakeTouchbarKeys(wk, common);
}

// On Moves the panel shows the cursor's move while it is on and the set has moves, once the species is caught;
// otherwise it is closed
static void PokedexInfoPage_UpdateMovePanel(PokedexInfoPageWork *wk, PokedexDetailCommon *common) {
    if (wk->subpage == POKEDEX_INFO_SUBPAGE_MOVES && wk->caught && wk->movePanelOn && wk->moves.count != 0) {
        PokedexInfoPage_ShowMove(wk, common);
    } else {
        PokedexInfoPage_CloseMovePanel(wk);
    }
}

// The entry is printed again as the panel closes, of the Pokémon shown now if it changed while the panel was open, all
// of it at once, so that the next VBlank shows it whole in the panel's place
static void PokedexInfoPage_CloseMovePanel(PokedexInfoPageWork *wk) {
    if (!PokedexMovePanel_IsOpen(wk->movePanel)) {
        return;
    }
    PokedexMovePanel_Close(wk->movePanel, wk->entry, wk->language);
    if (wk->entryStale) {
        wk->entryStale = FALSE;
        PokedexInfo_SetPokemonInLanguage(wk->entry, wk->species, wk->form, wk->sex, wk->rare, wk->personality,
                                         wk->caught, wk->language);
    }
    PokedexInfo_PrintQueued(wk->entry);
    PokedexInfoPage_DrawFlavour(wk);
}

// The touch bar's keys that the page takes: Left and Right always, as they step through the sub-pages; Up and Down
// on Moves once the species is caught, which move its cursor (the Pokémon changes there by the bar's arrows,
// touched); B while the move panel is open, which closes it
static void PokedexInfoPage_TakeTouchbarKeys(PokedexInfoPageWork *wk, PokedexDetailCommon *common) {
    u32 keys = PAD_KEY_LEFT | PAD_KEY_RIGHT;

    if (wk->subpage == POKEDEX_INFO_SUBPAGE_MOVES && wk->caught) {
        keys |= PAD_KEY_UP | PAD_KEY_DOWN;
    }
    if (wk->movePanel != NULL && PokedexMovePanel_IsOpen(wk->movePanel)) {
        keys |= PAD_BUTTON_B;
    }
    PokedexDetailTouchbar_SetDisabledKeys(PokedexDetailCommon_GetTouchbar(common), keys);
}

// Draws the sub-page's panels, Matchups with the chosen ability
static void PokedexInfoPage_ShowPanels(PokedexInfoPageWork *wk) {
    PokedexInfoPanels_Show(wk->panels, wk->subpage, wk->species, wk->form, wk->sex, wk->caught,
                           wk->abilityCount != 0 ? wk->abilities[wk->chosenAbility] : ABILITY_NONE);
}

// Matchups' choices of the shown form's abilities, of its first and second, and its hidden one once the species is
// caught: "Default" (ABILITY_NONE) first, for all of them that don't change the chart, if it has any, then each that
// does, once. Most have Default only
static void PokedexInfoPage_LoadAbilities(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk) {
    PersonalData *personal = PML_PersonalLoad(wk->species, wk->form, param->heapId);
    u32 count = wk->caught ? ABILITY_MAX : ABILITY_MAX - 1;
    u32 i;
    u32 j;

    wk->abilityCount = 0;
    for (i = 0; i < count; i++) {
        u32 ability = PML_PersonalGetParam(personal, sAbilityParams[i]);

        if (ability != ABILITY_NONE && !PokedexInfoPanels_IsMatchupAbility(ability)) {
            wk->abilities[wk->abilityCount++] = ABILITY_NONE;
            break;
        }
    }
    for (i = 0; i < count; i++) {
        u32 ability = PML_PersonalGetParam(personal, sAbilityParams[i]);
        BOOL listed = !PokedexInfoPanels_IsMatchupAbility(ability);

        for (j = 0; j < wk->abilityCount; j++) {
            if (wk->abilities[j] == ability) {
                listed = TRUE;
            }
        }
        if (!listed) {
            wk->abilities[wk->abilityCount++] = ability;
        }
    }
    PML_PersonalFree(personal);
    // A species with no ability at all still has the chart's choice
    if (wk->abilityCount == 0) {
        wk->abilities[wk->abilityCount++] = ABILITY_NONE;
    }
    if (wk->chosenAbility >= wk->abilityCount) {
        wk->chosenAbility = 0;
    }
}

static void PokedexInfoPage_CreateMCSS(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk) {
    wk->mcssSys = MCSSSys_Create(SPRITE_CAPACITY, param->heapId);
    MCSSSys_SetTexBase(wk->mcssSys, 0);
    MCSSSys_EnableOrtho(wk->mcssSys);
    MCSSSys_OpenArc(wk->mcssSys, GetPokemonGraphicsARCID());
    wk->tcbBuffer = GFL_HeapAllocate(param->heapId, GFL_TCBMgrCalcAllocSize(SPRITE_CAPACITY), FALSE,
                                     "paperwhite2_pokedex_info.c", __LINE__);
    wk->tcbMgr = GFL_TCBMgrCreate(SPRITE_CAPACITY, wk->tcbBuffer);
    MCSSSys_SetTCBManager(wk->mcssSys, wk->tcbMgr);
}

static void PokedexInfoPage_FreeMCSS(PokedexInfoPageWork *wk) {
    PokedexInfoPage_RemoveSprites(wk);
    MCSSSys_CloseArc(wk->mcssSys);
    MCSSSys_Free(wk->mcssSys);
    wk->mcssSys = NULL;
    GFL_TCBMgrDelete(wk->tcbMgr);
    GFL_HeapFree(wk->tcbBuffer);
}

// The shown Pokémon's sprite, front or back, its animation looping, as the forms page adds its sprites
// (PokedexDetailForm_AddMCSS) at a scale of one pixel to a pixel. It is the next sprite until it is loaded: the shown
// one stays drawn meanwhile, and a next one not yet shown is replaced. Its characters and palette load in the VBlank,
// as the forms page loads a sprite while the screen shows (PokedexDetailForm_LoadTurnedSprites: no TCB manager for the
// add, so MCSS_LoadTask runs as a VBlank task and only before the 3D starts drawing, lines 192 to 200), into the place
// in the texture VRAM that the shown sprite doesn't use
static void PokedexInfoPage_AddSprite(PokedexInfoPageWork *wk) {
    VecFx32 scale = { FX32_ONE * 16, FX32_ONE * 16, FX32_ONE };
    VecFx32 offset;
    MCSSLoadInfo info;
    MCSS *mcss;

    if (wk->nextMcss != NULL) {
        MCSSSys_Remove(wk->mcssSys, wk->nextMcss);
        wk->nextMcss = NULL;
    }
    if (wk->species == SPECIES_SPINDA) {
        MCSSSys_SetSpindaLoadCallback(wk->mcssSys, wk->personality);
    }
    SetupPokemonLoaderFSTool(wk->species, wk->form, wk->sex, wk->rare, FALSE, &info, wk->back);
    GFL_ArcSysReadRange(&wk->spriteMiddle, ARCID_POKEDEX_GRA, SPRITE_MIDDLES_FILE, info.character, sizeof(u8));
    MCSSSys_SetTCBManager(wk->mcssSys, NULL);
    mcss = MCSSSys_Add(wk->mcssSys, (SPRITE_X - SCREEN_CENTER_X) * SPRITE_PIXEL_SIZE,
                       (SCREEN_CENTER_Y - (SPRITE_MIDDLE_Y + wk->spriteMiddle)) * SPRITE_PIXEL_SIZE, 0, &info);
    MCSSSys_SetTCBManager(wk->mcssSys, wk->tcbMgr);
    MCSS_SetNoShadow(mcss, 1);
    // The front mirrored by a negative width (as the trade's sprites, Poketrade3D_AddPokemonMcss), so that it faces
    // into the page, right, as the original page's flat sprite does, except for a species whose sprite is never
    // mirrored (PokedexInfo's sprite actor); the back already faces right
    if (!wk->back && !PML_PersonalGetParamSingle(wk->species, wk->form, PERSONAL_NO_FLIP)) {
        scale.x = -scale.x;
    }
    MCSS_SetScale(mcss, &scale);
    MCSS_SetLoopAnimation(mcss);
    // Centered on its frame, as the forms page's sprites (PokedexDetailForm_SetShadow); mirrored, the frame is on the
    // other side of the sprite's origin
    offset.x = -MCSS_GetOffsetX(mcss) * (FX32_ONE / 4);
    if (scale.x < 0) {
        offset.x = -offset.x;
    }
    offset.y = 0;
    offset.z = 0;
    MCSS_SetPositionOffset(mcss, &offset);
    wk->nextMcss = mcss;
}

// Once the next sprite is loaded, it replaces the shown one, which is removed in the frame that first draws the new
// one, so that the screen shows one or the other, whole
static void PokedexInfoPage_SwapSprite(PokedexInfoPageWork *wk) {
    if (wk->nextMcss == NULL || !MCSS_IsLoaded(wk->nextMcss)) {
        return;
    }
    if (wk->mcss != NULL) {
        MCSS_Hide(wk->mcss);
        MCSSSys_Remove(wk->mcssSys, wk->mcss);
    }
    wk->mcss = wk->nextMcss;
    wk->nextMcss = NULL;
}

static void PokedexInfoPage_RemoveSprites(PokedexInfoPageWork *wk) {
    if (wk->nextMcss != NULL) {
        MCSSSys_Remove(wk->mcssSys, wk->nextMcss);
        wk->nextMcss = NULL;
    }
    if (wk->mcss != NULL) {
        MCSS_Hide(wk->mcss);
        MCSSSys_Remove(wk->mcssSys, wk->mcss);
        wk->mcss = NULL;
    }
}

// Makes the buttons of the shown sub-page again: on Stats, those that can do something for the Pokémon. The new buttons
// are made, printed and loaded before the old ones are freed, so that their characters don't go where the old ones'
// are: the old buttons' screen shows until the next VBlank loads the art's with the new buttons', and loading the new
// characters over the old ones showed those garbled for that frame. The art's screen replaces the old buttons'
static void PokedexInfoPage_ResetButtons(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                         PokedexDetailCommon *common) {
    AppTaskMenuWin *oldButtons[BUTTON_COUNT];
    u32 i;

    PokedexInfoPage_PrintButtons(common);
    for (i = 0; i < BUTTON_COUNT; i++) {
        oldButtons[i] = wk->buttons[i];
        wk->buttons[i] = NULL;
    }
    // The art first, as it replaces the buttons' BG's screen
    PokedexInfoPanels_LoadArt(wk->panels, wk->subpage);
    if (wk->subpage == POKEDEX_INFO_SUBPAGE_MATCHUPS) {
        PokedexInfoPage_CreateAbilityButtons(param, wk);
    } else if (wk->subpage == POKEDEX_INFO_SUBPAGE_STATS) {
        PokedexInfoPage_CreateStatsButtons(param, wk, common);
    }
    PokedexInfoPage_PrintButtons(common);
    for (i = 0; i < BUTTON_COUNT; i++) {
        if (wk->buttons[i] != NULL) {
            AppTaskMenuWin_Update(wk->buttons[i]);
        }
        if (oldButtons[i] != NULL) {
            AppTaskMenuWin_FreeKeepScreen(oldButtons[i]);
        }
    }
    PokedexInfoPage_EndPush(wk, common);
}

// Stats' buttons, in order, so that each one's place counts the shown ones above it (PokedexInfoPage_GetButtonPlace)
static void PokedexInfoPage_CreateStatsButtons(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                               PokedexDetailCommon *common) {
    u32 i;

    for (i = 0; i < BUTTON_COUNT; i++) {
        if (PokedexInfoPage_IsButtonUsable(wk, common, i)) {
            AppTaskMenuItem item;
            u32 x;
            u32 y;
            u32 width;
            u32 height;

            PokedexInfoPage_GetButtonPlace(wk, i, &x, &y, &width, &height);
            item.str = PokedexInfoPanels_LoadMessage(wk->panels, sButtonLabels[i]);
            item.color = BUTTON_TEXT_COLOR;
            item.type = 0;
            wk->buttons[i] =
                AppTaskMenuWin_CreateEx(wk->buttonRes, &item, x, y, width, height, FALSE, TRUE, param->heapId);
            GFL_StrBufFree(item.str);
        }
    }
}

// Matchups' buttons, one for each choice with its ability's name or "Default", the chosen one shown as the menus show
// their cursor's
static void PokedexInfoPage_CreateAbilityButtons(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk) {
    MsgData *names = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_ABILITY_NAMES, param->heapId);
    u32 i;

    for (i = 0; i < wk->abilityCount; i++) {
        AppTaskMenuItem item;
        AppTaskMenuRes *res = wk->buttonRes;
        u32 x;
        u32 y;
        u32 width;
        u32 height;

        PokedexInfoPage_GetButtonPlace(wk, i, &x, &y, &width, &height);
        item.str = wk->abilities[i] == ABILITY_NONE
                       ? PokedexInfoPanels_LoadMessage(wk->panels, PokedexData_Text_DefaultAbility)
                       : GFL_MsgDataLoadStrbufNew(names, wk->abilities[i]);
        item.color = BUTTON_TEXT_COLOR;
        item.type = 0;
        // Centering a text wider than the button would place it past the button's end (AppTaskMenuWin_CreateCore)
        if (GFL_FontGetBlockWidth(item.str, wk->font, 0) > ABILITY_BUTTON_TEXT_WIDTH) {
            res = wk->smallButtonRes;
        }
        wk->buttons[i] = AppTaskMenuWin_CreateEx(res, &item, x, y, width, height, FALSE, TRUE, param->heapId);
        GFL_StrBufFree(item.str);
        if (i == wk->chosenAbility) {
            AppTaskMenuWin_SetActive(wk->buttons[i], TRUE);
        }
    }
    GFL_MsgDataFree(names);
}

// Prints the queued text, the buttons' with it
static void PokedexInfoPage_PrintButtons(PokedexDetailCommon *common) {
    PrintQueue *queue = PokedexDetailCommon_GetPrintQueue(common);

    while (!PrintQueue_IsEmpty(queue)) {
        PrintQueue_Main(queue);
    }
}

// Frees the buttons once their text is printed, and ends a push
static void PokedexInfoPage_FreeButtons(PokedexInfoPageWork *wk, PokedexDetailCommon *common) {
    u32 i;

    PokedexInfoPage_PrintButtons(common);
    for (i = 0; i < BUTTON_COUNT; i++) {
        if (wk->buttons[i] != NULL) {
            AppTaskMenuWin_Free(wk->buttons[i]);
            wk->buttons[i] = NULL;
        }
    }
    GFL_BGSysQueueScrLoad(POKEDEX_INFO_BUTTON_BG);
    PokedexInfoPage_EndPush(wk, common);
}

static void PokedexInfoPage_EndPush(PokedexInfoPageWork *wk, PokedexDetailCommon *common) {
    if (wk->pushed != BUTTON_NONE) {
        wk->pushed = BUTTON_NONE;
        PokedexDetailTouchbar_SetActive(PokedexDetailCommon_GetTouchbar(common), TRUE);
    }
}

// Shows the buttons as their text is printed, and ends a push once the button has flashed
static void PokedexInfoPage_UpdateButtons(PokedexInfoPageWork *wk, PokedexDetailCommon *common) {
    u32 i;

    for (i = 0; i < BUTTON_COUNT; i++) {
        if (wk->buttons[i] != NULL) {
            AppTaskMenuWin_Update(wk->buttons[i]);
        }
    }
    if (wk->pushed != BUTTON_NONE && AppTaskMenuWin_IsFlashFinished(wk->buttons[wk->pushed])) {
        AppTaskMenuWin_ResetFlash(wk->buttons[wk->pushed]);
        // A chosen ability stays shown as chosen
        AppTaskMenuWin_SetActive(wk->buttons[wk->pushed], wk->subpage == POKEDEX_INFO_SUBPAGE_MATCHUPS);
        wk->pushed = BUTTON_NONE;
        PokedexDetailTouchbar_SetActive(PokedexDetailCommon_GetTouchbar(common), TRUE);
    }
}

// Pushes the button touched this frame, which flashes while the touch bar waits. Its own check isn't used, as it
// takes a button's bottom from its width (AppTaskMenuWin_IsTouched), and the buttons show as much higher than their
// tiles as the sub-page lifts their BG
static BOOL PokedexInfoPage_CheckButtons(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                         PokedexDetailCommon *common) {
    u32 touchX;
    u32 touchY;
    u32 i;

    if (!GFL_HIDGetTouchPressedPoint(&touchX, &touchY)) {
        return FALSE;
    }
    // The touch in the tiles' places, below where the lifted buttons show
    touchY += PokedexInfoPanels_GetLift(wk->subpage);
    for (i = 0; i < BUTTON_COUNT; i++) {
        u32 x;
        u32 y;
        u32 width;
        u32 height;

        if (wk->buttons[i] != NULL && PokedexInfoPage_GetButtonPlace(wk, i, &x, &y, &width, &height) &&
            touchX >= x * 8 && touchX < (x + width) * 8 && touchY >= y * 8 && touchY < (y + height) * 8) {
            // The chosen ability is chosen already
            if (wk->subpage == POKEDEX_INFO_SUBPAGE_MATCHUPS && i == wk->chosenAbility) {
                return FALSE;
            }
            wk->pushed = i;
            AppTaskMenuWin_SetFlashing(wk->buttons[i], TRUE);
            PokedexDetailTouchbar_SetActive(PokedexDetailCommon_GetTouchbar(common), FALSE);
            PokedexInfoPage_PressButton(param, wk, common, i);
            return TRUE;
        }
    }
    return FALSE;
}

// Where the shown sub-page's button is, in tiles: Stats' in their column, below the shown ones before it, Matchups' in
// their row. FALSE on a sub-page without buttons
static BOOL PokedexInfoPage_GetButtonPlace(PokedexInfoPageWork *wk, u32 button, u32 *x, u32 *y, u32 *width,
                                           u32 *height) {
    u32 slot;
    u32 i;

    switch (wk->subpage) {
    case POKEDEX_INFO_SUBPAGE_STATS:
        slot = 0;
        for (i = 0; i < button; i++) {
            if (wk->buttons[i] != NULL) {
                slot++;
            }
        }
        *x = BUTTON_X;
        *y = BUTTON_Y + slot * BUTTON_PITCH;
        *width = BUTTON_WIDTH;
        *height = BUTTON_HEIGHT;
        return TRUE;
    case POKEDEX_INFO_SUBPAGE_MATCHUPS:
        *x = ABILITY_BUTTON_CENTER_X - wk->abilityCount * ABILITY_BUTTON_WIDTH / 2 + button * ABILITY_BUTTON_WIDTH;
        *y = ABILITY_BUTTON_Y;
        *width = ABILITY_BUTTON_WIDTH;
        *height = ABILITY_BUTTON_HEIGHT;
        return TRUE;
    }
    return FALSE;
}

static void PokedexInfoPage_PressButton(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk,
                                        PokedexDetailCommon *common, u32 button) {
    PokeDexSave *pokedex = GameData_GetPokedex(PokedexDetailCommon_GetGameData(common));

    // On Matchups, the touched ability is chosen, and the chart shows it
    if (wk->subpage == POKEDEX_INFO_SUBPAGE_MATCHUPS) {
        AppTaskMenuWin_SetActive(wk->buttons[wk->chosenAbility], FALSE);
        wk->chosenAbility = button;
        PokedexInfoPage_ShowPanels(wk);
        GFL_SndSEPlay(SEQ_SE_SELECT3);
        return;
    }
    switch (button) {
    case BUTTON_CRY:
        // As the cry page plays it (pokedex_detail_voice.c)
        PokeVoice_Play(wk->species, wk->form, 64, 0, 0, 0, 0, NULL);
        return;
    case BUTTON_TURN:
        wk->back = !wk->back;
        break;
    case BUTTON_FORM:
        PokedexInfoPage_NextForm(pokedex, wk);
        // The new form's entry, with its description
        wk->shownAbility = ABILITY_MAX;
        PokedexInfoPage_EndOtherText(wk);
        PokedexInfo_SetPokemonInLanguage(wk->entry, wk->species, wk->form, wk->sex, wk->rare, wk->personality,
                                         wk->caught, wk->language);
        PokedexInfo_PrintQueued(wk->entry);
        // The species' other entry stays over it
        PokedexInfoPage_DrawFlavour(wk);
        // A new form's abilities start from its first again
        wk->chosenAbility = 0;
        PokedexInfoPage_LoadAbilities(param, wk);
        PokedexInfoPage_ShowPanels(wk);
        break;
    case BUTTON_SHINY:
        wk->rare = !wk->rare;
        break;
    case BUTTON_FLAVOUR:
        // The next of the other games' entries, this game's own after the last, in this game's language, in place of
        // an ability if one showed
        wk->flavourEntry = (wk->flavourEntry + 1) % (PokedexInfoFlavour_GetCount(wk->flavour) + 1);
        wk->shownAbility = ABILITY_MAX;
        if (wk->language != LANGUAGE_GAME) {
            wk->language = LANGUAGE_GAME;
            PokedexInfoPage_EndOtherText(wk);
            PokedexInfo_SetLanguage(wk->entry, wk->language);
            PokedexInfo_PrintQueued(wk->entry);
        }
        PokedexInfoPage_ShowTopText(param, wk);
        PokedexInfo_PrintQueued(wk->entry);
        GFL_SndSEPlay(SEQ_SE_SELECT3);
        return;
    case BUTTON_ABILITIES:
        PokedexInfoPage_NextShownAbility(param, wk);
        PokedexInfoPage_ShowTopText(param, wk);
        GFL_SndSEPlay(SEQ_SE_SELECT3);
        return;
    }
    PokedexInfoPage_AddSprite(wk);
    GFL_SndSEPlay(SEQ_SE_SELECT3);
}

// Flavour once the species is caught (the entry shows only then) if another game's entry differs from this game's;
// Abilities once it is caught; Cry and Turn always; Form once two looks (forms, or a male's and a female's that
// differ) have been seen, and Shiny once a shiny one has
static BOOL PokedexInfoPage_IsButtonUsable(PokedexInfoPageWork *wk, PokedexDetailCommon *common, u32 button) {
    PokeDexSave *pokedex = GameData_GetPokedex(PokedexDetailCommon_GetGameData(common));
    u32 i;

    switch (button) {
    case BUTTON_FLAVOUR:
        return wk->caught && PokedexInfoFlavour_GetCount(wk->flavour) != 0;
    case BUTTON_ABILITIES:
        return wk->caught;
    case BUTTON_FORM:
        return PokedexInfoPage_CountSeenLooks(pokedex, wk->species) >= 2;
    case BUTTON_SHINY:
        for (i = 0; i < getNumberOfForms(wk->species); i++) {
            if (PokedexInfoPage_HasSeenForm(pokedex, wk->species, i, SEX_ANY, TRUE)) {
                return TRUE;
            }
        }
        return FALSE;
    }
    return TRUE;
}

// Whether the Pokédex has seen the form in the sex and color, or in any with SEX_ANY and RARE_ANY
static BOOL PokedexInfoPage_HasSeenForm(PokeDexSave *pokedex, u16 species, u32 form, u32 sex, u32 rare) {
    u32 i;
    u32 j;

    for (i = GENDER_MALE; i <= GENDER_UNKNOWN; i++) {
        for (j = FALSE; j <= TRUE; j++) {
            if ((sex == SEX_ANY || sex == i) && (rare == RARE_ANY || rare == j) &&
                PokeDex_HasSeenVariant(pokedex, species, i, j, form)) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

// Whether the Pokédex has seen the form's female look (its own sprite: Frillish's, Unfezant's) or its male one (the
// male's sprite, which a female without a sprite of its own and a genderless one share), in any color. The male look
// keeps *sex if it has been seen in it, else it is set to the first sex seen
static BOOL PokedexInfoPage_FindLook(PokeDexSave *pokedex, u16 species, u32 form, BOOL female, u32 *sex) {
    u32 i;

    if (female) {
        if (PokedexInfoPage_HasSeenForm(pokedex, species, form, GENDER_FEMALE, RARE_ANY) &&
            PokedexInfo_HasSexDifference(species, form)) {
            *sex = GENDER_FEMALE;
            return TRUE;
        }
        return FALSE;
    }
    for (i = 0; i <= GENDER_UNKNOWN + 1; i++) {
        // The shown sex first, then each
        u32 tried = i == 0 ? *sex : i - 1;

        if (PokedexInfoPage_HasSeenForm(pokedex, species, form, tried, RARE_ANY) &&
            (tried != GENDER_FEMALE || !PokedexInfo_HasSexDifference(species, form))) {
            *sex = tried;
            return TRUE;
        }
    }
    return FALSE;
}

// The forms' looks seen, a male and a female look each, as the forms page lists the forms and sexes seen
// (PokedexDetailForm_GatherEntries), but sexes only where they look different
static u32 PokedexInfoPage_CountSeenLooks(PokeDexSave *pokedex, u16 species) {
    u32 count = 0;
    u32 i;
    u32 sex;

    for (i = 0; i < getNumberOfForms(species) * 2; i++) {
        sex = GENDER_MALE;
        if (PokedexInfoPage_FindLook(pokedex, species, i / 2, i % 2, &sex)) {
            count++;
        }
    }
    return count;
}

// The next look seen: the shown form's female look after its male one, then the next form's. The color stays as Shiny
// set it
static void PokedexInfoPage_NextForm(PokeDexSave *pokedex, PokedexInfoPageWork *wk) {
    u32 count = getNumberOfForms(wk->species) * 2;
    u32 shown = wk->form * 2 + (wk->sex == GENDER_FEMALE && PokedexInfo_HasSexDifference(wk->species, wk->form));
    u32 i;

    for (i = 1; i < count; i++) {
        u32 look = (shown + i) % count;
        u32 sex = wk->sex;

        if (PokedexInfoPage_FindLook(pokedex, wk->species, look / 2, look % 2, &sex)) {
            wk->form = look / 2;
            wk->sex = sex;
            return;
        }
    }
}

// Whether the Pokédex has the species' entry in a language as PokedexInfo numbers them; it always has the game's
static BOOL PokedexInfoPage_HasLanguage(PokeDexSave *pokedex, u16 species, u32 language) {
    if (language == LANGUAGE_GAME) {
        return TRUE;
    }
    return PokeDex_HasLanguage(pokedex, species, sLanguageCodes[language]);
}

// Whether the Pokédex has the species' entry in a language other than the game's
static BOOL PokedexInfoPage_HasOtherLanguage(PokeDexSave *pokedex, u16 species) {
    u32 i;

    for (i = 0; i < LANGUAGE_COUNT; i++) {
        if (PokedexInfoPage_HasLanguage(pokedex, species, i)) {
            return TRUE;
        }
    }
    return FALSE;
}

// Select, as the original page's Language button: the next language the Pokédex has the entry in, the game's own after
// the others, with the description in place of an ability or another game's entry, but on Data, whose held items stay
static void PokedexInfoPage_NextLanguage(PokedexDetailInfoParam *param, PokeDexSave *pokedex, PokedexInfoPageWork *wk) {
    u32 i;

    for (i = 1; i <= LANGUAGE_COUNT; i++) {
        u32 language = (wk->language + i) % (LANGUAGE_COUNT + 1);

        if (PokedexInfoPage_HasLanguage(pokedex, wk->species, language)) {
            wk->language = language;
            break;
        }
    }
    wk->shownAbility = ABILITY_MAX;
    wk->flavourEntry = 0;
    PokedexInfoPage_EndOtherText(wk);
    PokedexInfo_SetLanguage(wk->entry, wk->language);
    PokedexInfoPage_ShowTopText(param, wk);
    PokedexInfo_PrintQueued(wk->entry);
    GFL_SndSEPlay(SEQ_SE_SELECT3);
}

// The next of the shown form's abilities that the top screen shows, after the shown one, or the description after the
// last: the first, the second if it is another, then the hidden one if it is another, or, until the species is caught,
// if it has one at all
static void PokedexInfoPage_NextShownAbility(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk) {
    PersonalData *personal = PML_PersonalLoad(wk->species, wk->form, param->heapId);
    u32 first = PML_PersonalGetParam(personal, sAbilityParams[0]);
    u32 second = PML_PersonalGetParam(personal, sAbilityParams[1]);
    u32 i = wk->shownAbility == ABILITY_MAX ? 0 : wk->shownAbility + 1;

    for (; i < ABILITY_MAX; i++) {
        u32 ability = PML_PersonalGetParam(personal, sAbilityParams[i]);

        if (ability == ABILITY_NONE || (i == 1 && ability == first) ||
            (i == 2 && wk->caught && (ability == first || ability == second))) {
            continue;
        }
        break;
    }
    PML_PersonalFree(personal);
    wk->shownAbility = i;
}

// The top screen's text window: on Data the species' held items, on Stats the ability that Abilities shows, else the
// other game's entry that Flavour shows, or the entry's description, printed again in the entry's language if the
// page's text was there. Never while the move panel or Area's map has freed the entry's windows
static void PokedexInfoPage_ShowTopText(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk) {
    if (PokedexInfoPage_IsEntryHidden(wk)) {
        return;
    }
    if (wk->subpage == POKEDEX_INFO_SUBPAGE_DATA) {
        PokedexInfoPage_DrawHeldItems(param, wk, PokedexInfo_BeginOtherText(wk->entry));
        wk->otherText = TRUE;
        wk->flavourShown = FALSE;
    } else if (wk->shownAbility != ABILITY_MAX) {
        PokedexInfoPage_DrawAbility(param, wk, PokedexInfo_BeginOtherText(wk->entry));
        wk->otherText = TRUE;
        wk->flavourShown = FALSE;
    } else if (wk->flavourEntry != 0) {
        PokedexInfoPage_DrawFlavour(wk);
    } else if (wk->otherText) {
        PokedexInfoPage_EndOtherText(wk);
        PokedexInfo_SetLanguage(wk->entry, wk->language);
    }
}

// The entry's next print has its description again
static void PokedexInfoPage_EndOtherText(PokedexInfoPageWork *wk) {
    PokedexInfo_EndOtherText(wk->entry);
    wk->otherText = FALSE;
    wk->flavourShown = FALSE;
}

// The other game's entry that Flavour shows, in place of the description where it would show (as the entry's text is
// printed again after the move panel or Area's map, or for another form), drawn as PokedexInfo prints the description
static void PokedexInfoPage_DrawFlavour(PokedexInfoPageWork *wk) {
    if (wk->flavourEntry == 0 || wk->subpage == POKEDEX_INFO_SUBPAGE_DATA || wk->shownAbility != ABILITY_MAX ||
        PokedexInfoPage_IsEntryHidden(wk)) {
        return;
    }
    PokedexInfoFlavour_DrawEntry(wk->flavour, wk->flavourEntry, PokedexInfo_BeginOtherText(wk->entry), wk->font,
                                 TOP_TEXT_X, TOP_TEXT_Y, TOP_TEXT_WHITE);
    wk->otherText = TRUE;
    wk->flavourShown = TRUE;
}

// The shown ability's name in gold on the first line, with which of the species' abilities it is right-aligned there,
// and its description, two lines, on the others; the hidden one until the species is caught only says that it is
// undiscovered, on the second line
static void PokedexInfoPage_DrawAbility(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk, GFLBitmap *bitmap) {
    PersonalData *personal = PML_PersonalLoad(wk->species, wk->form, param->heapId);
    u32 ability = PML_PersonalGetParam(personal, sAbilityParams[wk->shownAbility]);
    MsgData *msgData;
    StrBuf *text;

    PML_PersonalFree(personal);
    if (sAbilityParams[wk->shownAbility] == PERSONAL_ABILITY_HIDDEN && !wk->caught) {
        PokedexInfoPage_DrawCentered(wk, bitmap, PokedexData_Text_HiddenAbilityUndiscovered, 1);
        return;
    }
    msgData = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_ABILITY_NAMES, param->heapId);
    text = GFL_MsgDataLoadStrbufNew(msgData, ability);
    GFL_TextRendererDrawToBitmapEx(bitmap, TOP_TEXT_X, TOP_TEXT_Y, text, wk->font, TOP_TEXT_GOLD);
    GFL_StrBufFree(text);
    GFL_MsgDataFree(msgData);
    text = PokedexInfoPanels_LoadMessage(wk->panels, sAbilitySlotLabels[wk->shownAbility]);
    PokedexInfoPage_DrawRight(wk, bitmap, text, TOP_TEXT_Y, TOP_TEXT_GREY);
    GFL_StrBufFree(text);
    msgData = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_ABILITY_DESCRIPTIONS, param->heapId);
    text = GFL_MsgDataLoadStrbufNew(msgData, ability);
    GFL_TextRendererDrawToBitmapEx(bitmap, TOP_TEXT_X, TOP_TEXT_Y + TOP_TEXT_LINE_PITCH, text, wk->font,
                                   TOP_TEXT_WHITE);
    GFL_StrBufFree(text);
    GFL_MsgDataFree(msgData);
}

// The species' wild held items, one a line, each with its rate, once it is caught (Data shows "?" until then), or
// that it has none: a first item that is also the second is the only one, always held
static void PokedexInfoPage_DrawHeldItems(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk, GFLBitmap *bitmap) {
    PersonalData *personal;
    MsgData *names;
    u16 items[HELD_ITEM_COUNT];
    u32 lines = 0;
    u32 i;

    if (!wk->caught) {
        PokedexInfoPage_DrawCentered(wk, bitmap, PokedexData_Text_Unknown, 1);
        return;
    }
    personal = PML_PersonalLoad(wk->species, wk->form, param->heapId);
    for (i = 0; i < HELD_ITEM_COUNT; i++) {
        items[i] = PML_PersonalGetParam(personal, PERSONAL_ITEM_1 + i);
    }
    PML_PersonalFree(personal);
    names = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_ITEM_NAMES, param->heapId);
    if (items[0] == items[1]) {
        if (items[0] != ITEM_NONE) {
            PokedexInfoPage_DrawItemLine(param, wk, bitmap, names, lines++, items[0], HELD_ITEM_ALWAYS, FALSE);
        }
    } else {
        for (i = 0; i < HELD_ITEM_COUNT; i++) {
            if (items[i] != ITEM_NONE) {
                PokedexInfoPage_DrawItemLine(param, wk, bitmap, names, lines++, items[i], sHeldItemRates[i],
                                             i == HELD_ITEM_DARK_GRASS);
            }
        }
    }
    GFL_MsgDataFree(names);
    if (lines == 0) {
        PokedexInfoPage_DrawCentered(wk, bitmap, PokedexData_Text_NoHeldItems, 1);
    }
}

// An item's name on a line, from its start, and its rate, ending TOP_TEXT_X from the window's right; the dark grass
// item's rate says that it is held only there
static void PokedexInfoPage_DrawItemLine(PokedexDetailInfoParam *param, PokedexInfoPageWork *wk, GFLBitmap *bitmap,
                                         MsgData *names, u32 line, u32 item, u32 rate, BOOL darkGrass) {
    WordSet *wordSet = GFL_WordSetSystemCreateDefault(param->heapId);
    StrBuf *format = PokedexInfoPanels_LoadMessage(wk->panels, darkGrass ? PokedexData_Text_ItemRateDarkGrass
                                                                         : PokedexData_Text_ItemRate);
    StrBuf *text = GFL_StrBufCreate(0x20, param->heapId);
    StrBuf *name = GFL_MsgDataLoadStrbufNew(names, item);
    u32 y = TOP_TEXT_Y + line * TOP_TEXT_LINE_PITCH;

    GFL_TextRendererDrawToBitmapEx(bitmap, TOP_TEXT_X, y, name, wk->font, TOP_TEXT_WHITE);
    WordSetNumber(wordSet, 0, rate, 3, NUM_PAD_NONE, TRUE);
    GFL_WordSetFormatStrbuf(wordSet, text, format);
    PokedexInfoPage_DrawRight(wk, bitmap, text, y, TOP_TEXT_WHITE);
    GFL_StrBufFree(name);
    GFL_StrBufFree(text);
    GFL_StrBufFree(format);
    GFL_WordSetSystemFree(wordSet);
}

// A text right-aligned on a line, ending TOP_TEXT_X from the window's right
static void PokedexInfoPage_DrawRight(PokedexInfoPageWork *wk, GFLBitmap *bitmap, const StrBuf *text, u32 y,
                                      u16 color) {
    GFL_TextRendererDrawToBitmapEx(bitmap,
                                   GFL_BitmapGetWidth(bitmap) - TOP_TEXT_X - GFL_FontGetBlockWidth(text, wk->font, 0),
                                   y, text, wk->font, color);
}

// A message of the page's bank in white, centered across the window on a line
static void PokedexInfoPage_DrawCentered(PokedexInfoPageWork *wk, GFLBitmap *bitmap, u32 messageId, u32 line) {
    StrBuf *text = PokedexInfoPanels_LoadMessage(wk->panels, messageId);

    GFL_TextRendererDrawToBitmapEx(bitmap, (GFL_BitmapGetWidth(bitmap) - GFL_FontGetBlockWidth(text, wk->font, 0)) / 2,
                                   TOP_TEXT_Y + line * TOP_TEXT_LINE_PITCH, text, wk->font, TOP_TEXT_WHITE);
    GFL_StrBufFree(text);
}
