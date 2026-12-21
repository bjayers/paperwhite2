#define CGEAR_PAGES_PARTY

#include "types.h"
#include "constants/arc.h"
#include "constants/directions.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/pokemon.h"
#include "constants/sound.h"
#include "constants/species.h"
#include "constants/text_banks.h"
#include "field/app_call.h"
#include "field/field.h"
#include "field/field_script.h"
#include "field/field_script_event.h"
#include "field/hidden_event.h"
#include "field/player_action.h"
#include "field/player_state.h"
#include "field/zone.h"
#include "gfl/arc.h"
#include "gfl/bg_sys.h"
#include "gfl/clact.h"
#include "gfl/heap.h"
#include "gfl/key.h"
#include "gfl/msg.h"
#include "gfl/sound.h"
#include "gfl/str.h"
#include "gfl/touchpanel.h"
#include "nitro/fx.h"
#include "nitro/mi.h"
#include "nitro/os.h"
#include "nnsys/g2d.h"
#include "paperwhite2/cgear_event.h"
#include "paperwhite2/cgear_focus.h"
#include "paperwhite2/cgear_pages.h"
#include "paperwhite2/field_moves.h"
#include "paperwhite2/following_field.h"
#include "paperwhite2/icon_palettes.h"
#include "paperwhite2/party_restore.h"
#include "paperwhite2/prestige.h"
#include "paperwhite2/species.h"
#include "pml/item.h"
#include "pml/poke_party.h"
#include "save/bag.h"
#include "save/pokedex_savedata.h"
#include "system/app_menu_common.h"
#include "system/game_data.h"
#include "system/game_event.h"
#include "system/game_system.h"
#include "system/gf_font.h"
#include "system/hp_gauge.h"
#include "system/poke_icon.h"
#include "system/printsys.h"
#include "system/str_tool.h"
#include "system/wordset.h"
#include "text/script/global_10130.h"
#include "text/system/btl_main_11.h"
#include "text/system/dexnav.h"

// Paper White 2: the C-Gear's Party page, in overlay 85 (the Funfest mission view's, a shell) with its own copies of
// the pages' host and bars, under the names CGEAR_PAGES_PARTY gives them: a slot for each party Pokémon with its icon,
// its held item's mark, nickname, level, HP bar and HP. A slot with a Pokémon has a frame, party_slot.png, under the
// art; the nickname and HP are drawn into the art in its text colours, the HP bar and the level (the party list's bold
// digits, a prestige level in its gold and black, paperwhite2/prestige.h) over it on the bezel's BG in the game's
// colours; a Pokémon with a status condition (or fainted) shows the party list's badge for it in the level's place,
// as the party list does.
// Touching a Pokémon selects it (its frame in party_slot.png's selected colours) and opens its menu, the party screen's
// in the field (docs/paperwhite2/plugins.md, C-Gear, "Party's menu"). See include/paperwhite2/cgear_pages.h

#define SLOT_COUNT 6
#define SLOT_WIDTH_TILES 13
#define SLOT_HEIGHT_TILES 5
#define SLOT_HEIGHT (SLOT_HEIGHT_TILES * 8)
// Each slot's top left corner (pixels): two columns, three rows, 104 by 40 (party_slot.png's hexagon inside it, its
// rows 1-38), the right column SLOT_STAGGER lower than the left, as the party screen's plates (plist_plate.c's
// sPlatePos: the right column's a tile lower). Paper White 2: the whole block centred down between the user's bars of
// 2026-12-01 (the status bar's art to y 25, the tab bar's from y 169, so y 26-168), the hexagons' 126 rows from y 34
// (the left column's to 151, the right's from 42 to 159): 8 rows clear above them and 9 below (the middle is half a
// pixel off). The slots are SLOT_TOP_SHIFT under the 8 pixel grid in both columns (the stagger is a whole cell); the
// frames' BG is scrolled by it and everything else is placed to the pixel (the canvases below)
#define SLOT_TOP 33
#define SLOT_STAGGER 8
#define SLOT_TOP_SHIFT (SLOT_TOP % 8)
static const u8 sSlotX[SLOT_COUNT] = { 24, 128, 24, 128, 24, 128 };
static const u8 sSlotY[SLOT_COUNT] = {
    SLOT_TOP,
    SLOT_TOP + SLOT_STAGGER,
    SLOT_TOP + SLOT_HEIGHT,
    SLOT_TOP + SLOT_STAGGER + SLOT_HEIGHT,
    SLOT_TOP + SLOT_HEIGHT * 2,
    SLOT_TOP + SLOT_STAGGER + SLOT_HEIGHT * 2,
};
// The places in a slot (pixels from its corner), after the mockup in the small font: the nickname right of the icon,
// the HP bar under it, and the level under the icon with the HP right-aligned under the bar; each text's y is its
// box's, the small font CGEAR_FONT_DROP lower, its letters TEXT_HEIGHT rows from there. Over the art: the nickname from
// the slot's 41, 7 and the HP right-aligned 2 pixels short of the bar's right end. On the bezel's BG in the game's
// colours: the party screen's HP bar (Paper White 2, 2026-12-07: plist_plate.c's, the "HP" label 15 by 7 from the
// slot's 29, 16, the label's two characters from ARCID_APP_MENU_COMMON's HP bar, then the bar's outline 50 by 4 and in
// it the fill, 48 by 2: the colour's row and its darker row; the outline ends at 93, 4 pixels inside the hexagon's
// inner edge at its rows, the user's of 2026-12-07), and the level from 14, 27 (LEVEL_FONT_FILE's, below). Paper White
// 2, round 6 (2026-12-07, the user's): the level (or the badge in its place) and the HP numbers 2 pixels left of round
// 5's 16 and 94, which centres them in the slot as the user measured; the HP bar and its label stay. Each is drawn on a
// canvas of the cells its pixels cover at the slot's place: with SLOT_TOP_SHIFT 1 the name's are rows 1-2 from the
// slot's grid row (its top's), the HP bar's row 2, the line's and a prestige level's rows 3-4, so a slot's cells are
// within its own 5 rows
#define TEXT_HEIGHT 10
#define NAME_LEFT 41
#define NAME_TOP (5 + CGEAR_FONT_DROP)
#define LINE_LEFT 14
#define LINE_TOP (25 + CGEAR_FONT_DROP)
#define HP_LABEL_LEFT 29
#define HP_LABEL_TOP 16
#define HP_LABEL_HEIGHT 7
#define HP_LABEL_TILES 2
#define HP_LABEL_MAPPING 0
#define HP_BAR_LEFT (HP_LABEL_LEFT + 16)
#define HP_BAR_TOP (HP_LABEL_TOP + 3)
#define HP_BAR_WIDTH 48
#define HP_BAR_HEIGHT 2
#define HP_RIGHT (HP_BAR_LEFT + HP_BAR_WIDTH + 1)
// The HP numbers' right end, 2 pixels left of the bar's (round 6)
#define HP_TEXT_RIGHT (HP_RIGHT - 2)
// A canvas's first row and its rows (from the slot's grid row) for pixels from top, height rows, of a slot
#define CELL_ROW(top) ((SLOT_TOP_SHIFT + (top)) / 8)
#define CELL_ROWS(top, height) (CELL_ROW((top) + (height) - 1) - CELL_ROW(top) + 1)
#define NAME_COLUMN 5
#define NAME_WIDTH 8
#define NAME_ROW CELL_ROW(NAME_TOP)
#define NAME_HEIGHT CELL_ROWS(NAME_TOP, TEXT_HEIGHT)
#define LINE_COLUMN 2
#define LINE_WIDTH 10
#define LINE_ROW CELL_ROW(LINE_TOP)
#define LINE_HEIGHT CELL_ROWS(LINE_TOP, TEXT_HEIGHT)
#define HP_COLUMN (HP_LABEL_LEFT / 8)
#define HP_WIDTH ((HP_RIGHT - 1) / 8 - HP_COLUMN + 1)
#define HP_ROW CELL_ROW(HP_LABEL_TOP)
#define HP_HEIGHT CELL_ROWS(HP_LABEL_TOP, HP_LABEL_HEIGHT)
// The level's canvas, a column left of the HP numbers' for the level 2 pixels left of the cell (round 6), a column
// wider for a prestige level's three digits (14 to 49)
#define PRESTIGE_COLUMN 1
#define PRESTIGE_WIDTH 6
// The places in the canvases
#define NAME_X (NAME_LEFT - NAME_COLUMN * 8)
#define NAME_Y (SLOT_TOP_SHIFT + NAME_TOP - NAME_ROW * 8)
#define LEVEL_X (LINE_LEFT - PRESTIGE_COLUMN * 8)
#define LEVEL_Y (SLOT_TOP_SHIFT + LINE_TOP - LINE_ROW * 8)
#define HP_RIGHT_X (HP_TEXT_RIGHT - LINE_COLUMN * 8)
#define HP_LABEL_X (HP_LABEL_LEFT - HP_COLUMN * 8)
#define HP_LABEL_Y (SLOT_TOP_SHIFT + HP_LABEL_TOP - HP_ROW * 8)
#define HP_BAR_X (HP_BAR_LEFT - HP_COLUMN * 8)
#define HP_BAR_Y (SLOT_TOP_SHIFT + HP_BAR_TOP - HP_ROW * 8)
#define SLOT_CHARS                                                                                                     \
    (NAME_WIDTH * NAME_HEIGHT + LINE_WIDTH * LINE_HEIGHT + HP_WIDTH * HP_HEIGHT + PRESTIGE_WIDTH * LINE_HEIGHT)
// A status condition's badge (the party list's, ARCID_APP_MENU_COMMON's status icons: 32 by 8 each, in the order of
// AppMenuCommon_GetStatusIcon's values), in place of the level, drawn on the prestige level's canvas: from the slot's
// (14, 28), its 6 rows of art (y 28-33) on the level's letters (y 27-33), as low as can be. That canvas's palette row
// (CGEAR_PAGE_ROW_PARTY_CONDITIONS) is the badges' colours with a prestige level's two in their free entries 1 and 4,
// so that a badge and a level never need another row: the canvas's characters land at once, its screen in a VBlank,
// and with a row of their own a new badge showed in the game colours' row for the frames between (4 in py-desmume)
#define CONDITION_X (LINE_LEFT - PRESTIGE_COLUMN * 8)
#define CONDITION_Y (SLOT_TOP_SHIFT + 28 - LINE_ROW * 8)
#define CONDITION_WIDTH_TILES 4
#define CONDITION_SIZE (CONDITION_WIDTH_TILES * CGEAR_TILE_SIZE)
#define PRESTIGE_LETTER 1
#define PRESTIGE_SHADOW 4
// The level, as the party screen's plate prints it (2026-12-07, the user's): its "Lv" and bold digits, ARCID_FONT's
// LEVEL_FONT_FILE (the party list's small font, whose "L" is the "Lv" glyph), on the prestige level's canvas (the
// bezel's BG) in the game's colours, game_colours.png's white 1 and black 4 (CGEAR_PAGE_ROW_GAME), or a prestige
// level's gold and black, its two in the badges' row at the same indices (CGEAR_PAGE_ROW_PARTY_CONDITIONS)
#define LEVEL_FONT_FILE 3
// Paper White 2: the page's font's glyphs loaded with the page (GFL_FontPreloadGlyphs): the small font's ' ' to 'Z'
// (its glyphs 0 to 58), every letter of the menu's labels but POKéDEX's é, the digits and the HP's '/'. Read a glyph
// at a time, the labels' letters were a third of the time the menu took to open (2026-12-08). The lower case letters
// (to 'z', 90) would cost 896 bytes more of the page's heap, whose least (RESTORE with the menu open) is 9,656
#define PRELOADED_GLYPHS 59
#define LEVEL_COLOR PRINT_COLOR(PRESTIGE_LETTER, PRESTIGE_SHADOW, 0)
// The icon's center, from the slot's corner: its art centred there (CGearPage_CentreIcon)
#define ICON_CENTER_X 19
#define ICON_CENTER_Y 13
// The icons' and item marks' BG priority: under the bezel's BG (the HP bars, a prestige level, the menu's buttons);
// a dragged one is over every BG
#define ICON_BG_PRIORITY 1
#define DRAGGED_ICON_BG_PRIORITY 0

// An icon's two frames, 32 by 32 each; the shown frame changes every ICON_FRAME_TIME frames, as the party list's
#define ICON_FRAME_SIZE CGEAR_ICON_FRAME_SIZE
#define ICON_SIZE (ICON_FRAME_SIZE * 2)
#define ICON_FRAME_TIME 16
// How often the slots check the party for changes (HP lost to poison while walking)
#define REFRESH_FRAMES 30

// The held item's mark (the party list's: ARCID_APP_MENU_COMMON's item icon, sequence 0 an item and 1 mail), 10 right
// of and 6 below the icon's actor (the party list's plates put it 8 and 8 from the icon, plist_plate.c's 24, 16 and
// 32, 24; 2 right and 2 up since 2026-12-07, off the level's "Lv"), in front of the icon, in its own OBJ row; the sub
// screen's OBJs are mapped as the status icons' (32 KB)
#define ITEM_MARK_X 10
#define ITEM_MARK_Y 6
#define ITEM_MARK_OBJ_ROW 6
#define ITEM_MARK_MAPPING 0
#define ITEM_MARK_SEQUENCE_MAIL 1

// The menu's buttons (party_menu.png): a button is 8 by 2 cells, from the piece's cell (0, 0), pressed from (0, 2)
// (in the piece's second palette where the user drew it there: the next BG row). The buttons go in one column, edge to
// edge with no panel, over the other column's slots: a Pokémon on the left has its menu over the right column and one
// on the right over the left. The column is MENU_COLUMN_X_LEFT's or _RIGHT's cells across (x 56-119 or 136-199: a
// cell nearer the selected Pokémon's side than the other column's slots' centres, the user's choice of 2026-12-06)
// and centred down on the slots' block (y SLOT_TOP to SLOT_TOP + SLOT_STAGGER + 120, its middle 97: a pixel higher on
// the cells' grid), MENU_MIDDLE_ROW less a cell a button. Up to MENU_BUTTON_MAX buttons, the field moves' 7 and CANCEL
// (y 32-159); each button's label is a canvas of the cells its letters cover, the rest of the button the piece's own
// cells. The labels print in MENU_LABEL_LETTER and _SHADOW of the button's palette (party_menu.png leaves them out of
// its art), which take the page text's colours (the art's CGEAR_TEXT_LETTER and _SHADOW: white letters)
#define MENU_BUTTON_WIDTH 8
#define MENU_BUTTON_HEIGHT 2
#define MENU_BUTTON_MAX 8
#define MENU_PALETTES 2
#define MENU_FIELD_MOVES_MAX (MENU_BUTTON_MAX - 1)
#define MENU_COLUMN_X_LEFT 7
#define MENU_COLUMN_X_RIGHT 17
#define MENU_LABEL_LETTER 1
#define MENU_LABEL_SHADOW 3
#define MENU_LABEL_COLOR PRINT_COLOR(MENU_LABEL_LETTER, MENU_LABEL_SHADOW, 0)
#define MENU_MIDDLE_ROW 12
// The label's box in a button, the small font CGEAR_FONT_DROP lower (its letters TEXT_HEIGHT rows from there)
#define MENU_TEXT_Y ((MENU_BUTTON_HEIGHT * 8 - TEXT_HEIGHT) / 2 + CGEAR_FONT_DROP)
// How long a pressed button shows before its action
#define MENU_PRESS_FRAMES 8

// While a Pokémon's menu is open the other slots are faded: their icons' colours (written over their OBJ rows in the
// VBlank, CGearParty_VBlank, and back), their item marks' (the next OBJ row, a faded copy), and their text, HP bars,
// badges and frames, whose cells go to faded copies of their BG rows (paperwhite2/cgear_pages.h's
// CGEAR_PAGE_ROW_PARTY_FADED_*), made in the first VBlank that shows the page. Each faded colour is FADE_SIXTEENTHS of
// the colour's red, green and blue
#define FADE_SIXTEENTHS 8
#define ITEM_MARK_FADED_PALETTE 1
// The selected Pokémon's icon, as the party list's selected plate's (plist_plate.c: at 26, 19 for 24, 16, and every
// BOUNCE_FRAMES BOUNCE_HEIGHT higher for as long), unless it has a status condition or has fainted. The party list
// counts its frames at 60 a second and the field's touch screen updates at 30, so the bounce counts VBlanks
#define SELECTED_ICON_X 2
#define SELECTED_ICON_Y 3
#define BOUNCE_FRAMES 10
#define BOUNCE_HEIGHT 6
// The selected slot's frame, in its own BG row (CGEAR_PAGE_ROW_PANELS' next), written every VBlank from the slot's
// colours by party_slot.png's looks (CGearPartySlotLooks), as the party screen's selected plate (plist_sys.c's
// PokeList_UpdateGlow, counted in VBlanks as it counts its frames at 60 a second): on selecting, a flash that goes to
// the bright look in FLASH_PEAK VBlanks and back in as many (the plates' flashTimer of 12, its level up to 6 and down
// to 0), over a pulse between the two pulse states that goes on for as long, a sine of PULSE_ANGLE_STEP an angle a
// VBlank (64 VBlanks a cycle) from the first state (PULSE_START_ANGLE, where the sine is lowest, as the plates' glow
// held). Each colour is mixed channel by channel, so the steps between two looks are in-between colours
#define FLASH_PEAK 6
#define PULSE_START_ANGLE 0xc000
#define PULSE_ANGLE_STEP 0x400
// Dragging a Pokémon to another's place (CGearParty_UpdateDrag): a press that moves DRAG_DISTANCE pixels (across and
// down added) before it is released is a drag, else a tap. From the press its slot shows the bright flash look, steady
// (a tap's selection goes on from there to the pulse); while it is dragged its text, HP bar and badge are hidden (the
// Pokémon picked up out of its slot) and the slot under the stylus pulses in the menu's first row, which no button uses
// while no menu is open. 6 pixels since 2026-12-07 (4 before; the user's, for fingers on a real 3DS). Choosing the
// second Pokémon of SWITCH or of sharing HP looks the same (Paper White 2, 2026-12-07): the first steady in the flash
// look, the X focus's cursor pulsing in the drag's target row
#define DRAG_DISTANCE 6
#define DRAG_TARGET_ROW CGEAR_PAGE_ROW_PARTY_MENU

// The moves usable outside battle (plist_sys.c's sHMMoves), each at its kind: CheckAllowHMEvent's and CreateHMEvent's,
// the party screen's result less FIELD_MOVE_RESULT_FIRST; Milk Drink and Soft-Boiled share HP in the party
#define FIELD_MOVE_KINDS 13
#define FIELD_MOVE_KIND_FLY HM_EVENT_FLY
#define FIELD_MOVE_KIND_MILK_DRINK 11
#define FIELD_MOVE_KIND_SOFTBOILED 12
#define HM_COUNT 6
enum {
    HM_NOT_LISTED,
    HM_LEARNABLE,
    HM_CHOSEN,
};
static const u16 sFieldMoves[FIELD_MOVE_KINDS] = {
    MOVE_CUT, MOVE_SURF,        MOVE_WATERFALL, MOVE_STRENGTH, MOVE_FLY,        MOVE_FLASH,      MOVE_TELEPORT,
    MOVE_DIG, MOVE_SWEET_SCENT, MOVE_CHATTER,   MOVE_DIVE,     MOVE_MILK_DRINK, MOVE_SOFTBOILED,
};

// What the buttons do: the Pokémon's menu, in the party screen's order (plist_menu.c, with the hack's FIELD MOVES:
// SUMMARY, POKéDEX, FIELD MOVES, SWITCH, ITEM or MAIL; and the hack's RESTORE after POKéDEX and RECALL or FOLLOW after
// SWITCH), its field moves' (each move, then CANCEL back to the Pokémon's menu) and its item's (GIVE and TAKE, or for
// mail READ, then CANCEL back)
enum {
    MENU_SUMMARY,
    MENU_POKEDEX,
    MENU_RESTORE,
    MENU_FIELD_MOVES,
    MENU_SWITCH,
    MENU_RECALL,
    MENU_FOLLOW,
    MENU_ITEM,
    MENU_MAIL,
    MENU_MOVE,
    MENU_BACK,
    MENU_GIVE,
    MENU_TAKE,
    MENU_READ,
    MENU_ACTION_COUNT,
};
// Each one's label in the party screen's text (TEXT_BANK_BTL_MAIN_11); a move's is its name, RESTORE's, RECALL's and
// FOLLOW's the page's
// clang-format off
static const u16 sMenuLabels[MENU_ACTION_COUNT] = {
    BtlMain11_Text_Summary,
    BtlMain11_Text_Pokedex,
    Dexnav_Text_CGearPartyRestore,
    BtlMain11_Text_FieldMoves,
    BtlMain11_Text_Switch,
    Dexnav_Text_CGearPartyRecall,
    Dexnav_Text_CGearPartyFollow,
    BtlMain11_Text_Item,
    BtlMain11_Text_Mail,
    0,
    BtlMain11_Text_Cancel,
    BtlMain11_Text_Give,
    BtlMain11_Text_Take_2,
    BtlMain11_Text_Read,
};
// clang-format on

// What the page is doing: showing the slots, a Pokémon's menu, its field moves' or its item's open, or choosing the
// Pokémon to switch with or to share HP with
enum {
    PARTY_STATE_SLOTS,
    PARTY_STATE_MENU,
    PARTY_STATE_MOVES_MENU,
    PARTY_STATE_ITEM_MENU,
    PARTY_STATE_SWITCH,
    PARTY_STATE_SHARE,
};

// What CGEAR_REQUEST_PARTY's appParam asks the field for (CGearParty_CreateEvent): an action, the Pokémon's slot and
// the action's argument (a move's kind, the slot to share HP with, a message)
enum {
    PARTY_ACTION_GIVE,
    PARTY_ACTION_TAKE,
    PARTY_ACTION_READ,
    PARTY_ACTION_MOVE,
    PARTY_ACTION_SHARE,
    PARTY_ACTION_MESSAGE,
};
#define PARTY_REQUEST(action, slot, arg) ((action) | (slot) << 8 | (arg) << 16)
#define PARTY_REQUEST_ACTION(param) ((param) & 0xff)
#define PARTY_REQUEST_SLOT(param) ((param) >> 8 & 0xff)
#define PARTY_REQUEST_ARG(param) ((u32)(param) >> 16)

// A slot's texts: its nickname, its level and its HP
enum {
    SLOT_TEXT_NAME,
    SLOT_TEXT_LEVEL,
    SLOT_TEXT_HP,
    SLOT_TEXT_COUNT,
};
static const u16 sSlotTexts[SLOT_TEXT_COUNT] = { Dexnav_Text_Name, Dexnav_Text_CGearPartyLevel, Dexnav_Text_CGearHp };

typedef struct {
    u16 species;
    u16 hp;
    u16 maxHp;
    // The level shown (100 plus a prestige level), and whether it is a prestige level
    u16 level;
    u8 egg;
    u8 prestige;
    // The status condition's badge (APP_STATUS_ICON_*)
    u8 condition;
    // Paper White 2: the form, so that a change of form alone (the Griseous Orb taken) loads the icon again (audit
    // 2026-12-20)
    u8 form;
    u32 personality;
    // The held item, for its mark
    u16 item;
} CGearPartyShown;

// The level a slot shows and whether it is a prestige level, kept for the Exp., prestige value, species and form they
// were worked out for: each working out reads the species' growth rate and table from the ROM, twice a slot, which made
// the refresh three and a half frames of the field's (2026-12-07)
typedef struct {
    u32 exp;
    u32 prestigeValue;
    u16 species;
    u8 form;
    u8 valid;
    u16 level;
    u8 prestige;
} CGearPartyLevel;

// Paper White 2: the Pokémon whose icon a slot's icon characters and colours hold (CGearParty_LoadIcon), so that two
// slots whose Pokémon swapped places swap their icons in VRAM instead of reading both again (2026-12-08)
typedef struct {
    u32 personality;
    u16 species;
    u8 form;
    u8 egg;
} CGearPartyIconKey;

typedef struct {
    u8 action;
    u16 move;
} CGearPartyButton;

typedef struct {
    // party_menu.png, its colours (the button's and the pressed button's) and its tiles' first character (on the
    // bezel's BG). Paper White 2: loaded once the page shows and kept with the texts (CGearParty_LoadMenu); read at
    // each menu's opening, they were a sixth of its time (2026-12-08)
    CGearArtPiece *piece;
    MsgData *labels;
    MsgData *moveNames;
    StrBuf *label;
    // Paper White 2: the Pokémon's menu's labels (its actions, before MENU_MOVE), each read once (CGearParty_GetLabel),
    // and the next one to read while the page waits (2026-12-08)
    StrBuf *labelTexts[MENU_MOVE];
    u8 nextLabelText;
    u16 colours[MENU_PALETTES * CGEAR_PALETTE_SIZE / sizeof(u16)];
    u16 firstChar;
    // The labels' canvases' next character: after the page's, to the change's clock (CGEAR_SWAP_CLOCK_FIRST_CHAR),
    // then the loading screen's, which nothing else uses while the page shows, and round again: a menu shown in place
    // of another takes the characters after the last one's, which the screen still shows until the next VBlank
    // (written at once, while the cells change with the screen)
    u16 nextChar;
    // Whether a menu is open (its colours sent)
    u8 open;
    u8 count;
    // The column's place in cells, and its height (0 while no button shows)
    u8 x;
    u8 y;
    u8 height;
    CGearPartyButton buttons[MENU_BUTTON_MAX];
    // Each button's label's canvas, and last two for the pressed or highlighted button, the whole button's width,
    // used in turn (characters of their own, so that the button's cells change to it in one VBlank: the canvases'
    // characters are sent at once, their cells with the screen; in turn, so that a button the highlight leaves never
    // shows the next one's)
    CGearCanvas labelCanvases[MENU_BUTTON_MAX + 2];
    u8 hasLabel[MENU_BUTTON_MAX + 2];
    u8 pressedCanvas;
} CGearPartyMenu;

struct CGearParty {
    CGearPageContext *context;
    PokeParty *party;
    CGearCanvas names[SLOT_COUNT];
    CGearCanvas lines[SLOT_COUNT];
    CGearCanvas hpBars[SLOT_COUNT];
    CGearCanvas prestige[SLOT_COUNT];
    CGearPartyShown shown[SLOT_COUNT];
    CGearPartyLevel levels[SLOT_COUNT];
    ClActor *icons[SLOT_COUNT];
    ClActor *itemMarks[SLOT_COUNT];
    u32 iconChars;
    u32 iconCells;
    u32 itemChars;
    u32 itemCells;
    u32 itemPalette;
    // The status condition badges' file (their characters), and the prestige canvas's colours (sent from here: a
    // DMA can't read the stack)
    void *conditionFile;
    NNSG2dCharacterData *conditions;
    u16 prestigeColours[CGEAR_PALETTE_SIZE / sizeof(u16)];
    // The level's font (LEVEL_FONT_FILE)
    Font *levelFont;
    // Paper White 2: the slots' texts' formats (SLOT_TEXT_*), read once with the page: each slot drawn read all three
    // (2026-12-08)
    StrBuf *slotFormats[SLOT_TEXT_COUNT];
    // The HP bar's "HP" label, the party screen's characters
    u8 hpLabel[HP_LABEL_TILES * CGEAR_TILE_SIZE];
    u16 iconColours[SLOT_COUNT][ICON_BATTLE_COLOURS];
    CGearPartyIconKey iconKeys[SLOT_COUNT];
    CGearPartyMenu menu;
    u8 count;
    // The next slot whose icon to load and the next to draw, one a frame each so that no frame reads every icon or
    // prints every slot's text (the small font reads its letters from the file)
    u8 nextIcon;
    u8 nextDraw;
    u8 frame;
    u8 frameWait;
    u8 refreshWait;
    // The slots whose Pokémon changed, their icons hidden in the last update, to load in this one: never into the
    // characters or palette row of an icon on the screen
    u8 reloads;
    // PARTY_STATE_*, the selected Pokémon's slot, the button pressed (MENU_BUTTON_MAX for none) and the frames until
    // its action, and the VBlank its icon's bounce began
    u8 state;
    u8 selected;
    u8 pressed;
    u8 pressWait;
    u32 bounceStart;
    // The X focus (paperwhite2/cgear_focus.h): whether the page was focused in its last update; the slot hovered
    // (SLOT_COUNT for none), in the selected look without the menu: the focus's cursor on the slots, and the second
    // Pokémon of a switch or of sharing HP (in the drag's target look); the menu's highlighted button (MENU_BUTTON_MAX
    // for none), in the pressed look; and the action whose submenu is open, whose button is highlighted when the
    // submenu goes back
    u8 focused;
    u8 hovered;
    u8 highlight;
    u8 menuReturn;
    // party_slot.png's selected looks
    CGearPartySlotLooks looks;
    // The faded slots (a bit each), the slots whose icons' OBJ rows the next VBlank writes (faded or as they are), and
    // whether the faded BG rows are made (CGearParty_VBlank)
    u8 faded;
    u8 iconRows;
    u8 fadedRowsMade;
    // Paper White 2: the slots redrawn on the screen whose canvases' tiles the next VBlank sends, with the screens that
    // show them (CGearParty_DrawSlot)
    u8 tilesPending;
    // A press on a Pokémon (CGearParty_UpdateDrag): its slot (SLOT_COUNT for none), where it began, whether it has
    // become a drag and the slot under the stylus (SLOT_COUNT for none)
    u8 dragFrom;
    u8 dragX;
    u8 dragY;
    u8 dragging;
    u8 dragOver;
};

// ------------------------------------------------------------------------------------------------ Fading

// A colour faded: FADE_SIXTEENTHS of its red, green and blue
static u16 CGearParty_Fade(u16 colour) {
    u32 red = (colour & GX_RGB_R_MASK) >> GX_RGB_R_SHIFT;
    u32 green = (colour & GX_RGB_G_MASK) >> GX_RGB_G_SHIFT;
    u32 blue = (colour & GX_RGB_B_MASK) >> GX_RGB_B_SHIFT;

    return GX_RGB(red * FADE_SIXTEENTHS / 16, green * FADE_SIXTEENTHS / 16, blue * FADE_SIXTEENTHS / 16);
}

// A palette row's faded copy into another row, in palette RAM
static void CGearParty_FadeRow(u16 *palettes, u32 from, u32 to) {
    u32 i;

    for (i = 0; i < 16; i++) {
        palettes[to * 16 + i] = CGearParty_Fade(palettes[from * 16 + i]);
    }
}

// A colour part of the way from one to another, each channel to the nearest step below: part of whole
static u16 CGearParty_Mix(u16 from, u16 to, s32 part, s32 whole) {
    s32 red = (from & GX_RGB_R_MASK) >> GX_RGB_R_SHIFT;
    s32 green = (from & GX_RGB_G_MASK) >> GX_RGB_G_SHIFT;
    s32 blue = (from & GX_RGB_B_MASK) >> GX_RGB_B_SHIFT;

    red += (((to & GX_RGB_R_MASK) >> GX_RGB_R_SHIFT) - red) * part / whole;
    green += (((to & GX_RGB_G_MASK) >> GX_RGB_G_SHIFT) - green) * part / whole;
    blue += (((to & GX_RGB_B_MASK) >> GX_RGB_B_SHIFT) - blue) * part / whole;
    return GX_RGB(red, green, blue);
}

// A selected look's BG row (the selected slot's frame's, or a drag's), elapsed VBlanks after its selection: the
// pulse's colours with the flash's over them
static void CGearParty_ShowSelectedLook(CGearParty *party, u16 *bgRows, u32 elapsed, u32 row) {
    const u16 *slot = &bgRows[CGEAR_PAGE_ROW_PANELS * 16];
    u16 *selected = &bgRows[row * 16];
    const CGearPartySlotLooks *looks = &party->looks;
    s32 pulse = (FX_SinIdx((u16)(PULSE_START_ANGLE + elapsed * PULSE_ANGLE_STEP)) + FX32_ONE) / 2;
    s32 flash = 0;
    u32 i;

    if (elapsed <= FLASH_PEAK) {
        flash = elapsed;
    } else if (elapsed < FLASH_PEAK * 2) {
        flash = FLASH_PEAK * 2 - elapsed;
    }
    for (i = 0; i < 16; i++) {
        u16 colour = CGearParty_Mix(slot[looks->index[CGEAR_PARTY_LOOK_PULSE][i]],
                                    slot[looks->index[CGEAR_PARTY_LOOK_PULSE_OTHER][i]], pulse, FX32_ONE);

        selected[i] = CGearParty_Mix(colour, slot[looks->index[CGEAR_PARTY_LOOK_FLASH][i]], flash, FLASH_PEAK);
    }
}

// A slot's canvases' tiles sent
static void CGearParty_SendSlotTiles(CGearParty *party, u32 slot) {
    CGearCanvas_SendTiles(&party->names[slot]);
    CGearCanvas_SendTiles(&party->lines[slot]);
    CGearCanvas_SendTiles(&party->hpBars[slot]);
    CGearCanvas_SendTiles(&party->prestige[slot]);
}

void CGearParty_VBlank(CGearParty *party) {
    u16 *objRows = (u16 *)HW_DB_OBJ_PLTT;
    u32 rows = party->iconRows;
    u32 slot, i;

    // The faded rows, once the page's colours are all in (sent in the VBlank that showed it, before this one)
    if (!party->fadedRowsMade) {
        u16 *bgRows = (u16 *)HW_DB_BG_PLTT;

        CGearParty_FadeRow(bgRows, CGEAR_PAGE_ROW_PANELS, CGEAR_PAGE_ROW_PARTY_FADED_PANELS);
        CGearParty_FadeRow(bgRows, CGEAR_ROW_ART, CGEAR_PAGE_ROW_PARTY_FADED_ART);
        CGearParty_FadeRow(bgRows, CGEAR_PAGE_ROW_GAME, CGEAR_PAGE_ROW_PARTY_FADED_GAME);
        CGearParty_FadeRow(bgRows, CGEAR_PAGE_ROW_PARTY_CONDITIONS, CGEAR_PAGE_ROW_PARTY_FADED_CONDITIONS);
        CGearParty_FadeRow(objRows, ITEM_MARK_OBJ_ROW, ITEM_MARK_OBJ_ROW + ITEM_MARK_FADED_PALETTE);
        party->fadedRowsMade = TRUE;
    }
    if (party->dragFrom < SLOT_COUNT) {
        // A press on a Pokémon: its slot in the bright flash look (its peak) from its first frame; a drag's target
        // pulsing
        CGearParty_ShowSelectedLook(party, (u16 *)HW_DB_BG_PLTT, FLASH_PEAK, CGEAR_PAGE_ROW_PANELS + 1);
        if (party->dragging) {
            CGearParty_ShowSelectedLook(party, (u16 *)HW_DB_BG_PLTT,
                                        OS_GetVBlankCount() - party->bounceStart + FLASH_PEAK * 2, DRAG_TARGET_ROW);
        }
    } else if (party->state == PARTY_STATE_SWITCH || party->state == PARTY_STATE_SHARE) {
        // Paper White 2: the second Pokémon chosen as a drag's: the first steady in the flash look, the cursor pulsing
        // in the drag's target row. Both shared the selected row before, so each move of the cursor restarted the
        // row's flash on the first too, whenever its blink had it lit (2026-12-07)
        CGearParty_ShowSelectedLook(party, (u16 *)HW_DB_BG_PLTT, FLASH_PEAK, CGEAR_PAGE_ROW_PANELS + 1);
        if (party->hovered < SLOT_COUNT) {
            CGearParty_ShowSelectedLook(party, (u16 *)HW_DB_BG_PLTT,
                                        OS_GetVBlankCount() - party->bounceStart + FLASH_PEAK * 2, DRAG_TARGET_ROW);
        }
    } else if (party->state != PARTY_STATE_SLOTS || party->hovered < SLOT_COUNT) {
        CGearParty_ShowSelectedLook(party, (u16 *)HW_DB_BG_PLTT, OS_GetVBlankCount() - party->bounceStart,
                                    CGEAR_PAGE_ROW_PANELS + 1);
    }
    // Paper White 2: the redrawn slots' tiles, in the VBlank that sends their cells (the screens follow this task)
    for (slot = 0; slot < party->count; slot++) {
        if ((party->tilesPending >> slot) & 1) {
            CGearParty_SendSlotTiles(party, slot);
        }
    }
    party->tilesPending = 0;
    // The icons' rows that changed, faded or as they are, in the VBlank that sends the cells' rows and the OAM
    party->iconRows = 0;
    for (slot = 0; slot < party->count; slot++) {
        if ((rows >> slot) & 1) {
            for (i = 0; i < ICON_BATTLE_COLOURS; i++) {
                u16 colour = party->iconColours[slot][i];

                objRows[slot * 16 + i] = (party->faded >> slot) & 1 ? CGearParty_Fade(colour) : colour;
            }
        }
    }
}

// A canvas's cells' palette row
static void CGearParty_SetCanvasRow(CGearCanvas *canvas, u32 row) {
    GFL_BGSysSetScrPaletteNo(canvas->bg, canvas->x, canvas->y, canvas->width, canvas->height, row);
}

// A slot's frame's palette row: its colours, selected (its looks, CGEAR_PAGE_ROW_PANELS' next row) or faded
static void CGearParty_SetFrameRow(u32 slot, u32 row) {
    GFL_BGSysSetScrPaletteNo(CGEAR_BG_LAYER, sSlotX[slot] / 8, sSlotY[slot] / 8, SLOT_WIDTH_TILES, SLOT_HEIGHT_TILES,
                             row);
    CGearScreens_Queue(CGEAR_BG_LAYER);
}

static void CGearParty_SetSlotSelected(u32 slot, BOOL selected) {
    CGearParty_SetFrameRow(slot, CGEAR_PAGE_ROW_PANELS + (selected ? 1 : 0));
}

// A slot's text, HP bar and badge in their rows or the faded ones; the caller sends the screens
static void CGearParty_FadeSlotCells(CGearParty *party, u32 slot, BOOL faded) {
    CGearParty_SetCanvasRow(&party->names[slot], faded ? CGEAR_PAGE_ROW_PARTY_FADED_ART : CGEAR_ROW_ART);
    CGearParty_SetCanvasRow(&party->lines[slot], faded ? CGEAR_PAGE_ROW_PARTY_FADED_ART : CGEAR_ROW_ART);
    CGearParty_SetCanvasRow(&party->hpBars[slot], faded ? CGEAR_PAGE_ROW_PARTY_FADED_GAME : CGEAR_PAGE_ROW_GAME);
    CGearParty_SetCanvasRow(&party->prestige[slot], !faded ? party->prestige[slot].row
                                                    : party->prestige[slot].row == CGEAR_PAGE_ROW_GAME
                                                        ? CGEAR_PAGE_ROW_PARTY_FADED_GAME
                                                        : CGEAR_PAGE_ROW_PARTY_FADED_CONDITIONS);
}

// A slot's text, HP bar and badge shown, or hidden while its Pokémon is dragged (their cells blank, the clear
// character 0); the caller sends the screens
static void CGearParty_ShowSlotText(CGearParty *party, u32 slot, BOOL shown) {
    CGearCanvas *canvases[4];
    u32 i;

    canvases[0] = &party->names[slot];
    canvases[1] = &party->lines[slot];
    canvases[2] = &party->hpBars[slot];
    canvases[3] = &party->prestige[slot];
    for (i = 0; i < 4; i++) {
        CGearCanvas *canvas = canvases[i];

        if (shown) {
            CGearCanvas_PutCells(canvas);
        } else {
            GFL_BGSysFillScrArea(canvas->bg, 0, canvas->x, canvas->y, canvas->width, canvas->height, 0);
        }
    }
}

// Fades the slots of mask (a bit each) and brings the others back: their cells and frames in the next VBlank's
// screens, their icons' colours in the same VBlank (CGearParty_VBlank), their item marks' with the OAM
static void CGearParty_SetFaded(CGearParty *party, u32 mask) {
    u32 changed = party->faded ^ mask;
    u32 i;

    for (i = 0; i < party->count; i++) {
        BOOL faded = (mask >> i) & 1;

        CGearParty_FadeSlotCells(party, i, faded);
        if ((changed >> i) & 1) {
            CGearParty_SetFrameRow(i, faded ? CGEAR_PAGE_ROW_PARTY_FADED_PANELS : CGEAR_PAGE_ROW_PANELS);
        }
        ClActor_SetPalette(party->itemMarks[i], faded ? ITEM_MARK_FADED_PALETTE : 0, FALSE);
    }
    party->faded = mask;
    party->iconRows |= changed;
    CGearScreens_Queue(CGEAR_BG_ART);
    CGearScreens_Queue(CGEAR_BG_BEZEL);
}

// A slot's icon in its place, or selected: SELECTED_ICON_X and _Y off it, and bouncing
static void CGearParty_PlaceIcon(CGearParty *party, u32 slot, BOOL selected) {
    ClActorPos pos;

    pos.x = sSlotX[slot] + ICON_CENTER_X - CGEAR_ICON_SIZE / 2 + CGEAR_ICON_OBJ_LEFT;
    pos.y = sSlotY[slot] + ICON_CENTER_Y - CGEAR_ICON_SIZE / 2 + CGEAR_ICON_OBJ_TOP;
    if (selected) {
        CGearPartyShown *shown = &party->shown[slot];

        pos.x += SELECTED_ICON_X;
        pos.y += SELECTED_ICON_Y;
        if ((OS_GetVBlankCount() - party->bounceStart) / BOUNCE_FRAMES % 2 != 0 &&
            shown->condition == APP_STATUS_ICON_NONE && shown->hp != 0) {
            pos.y -= BOUNCE_HEIGHT;
        }
    }
    ClActor_SetSurfacePos(party->icons[slot], &pos, CLACT_SURFACE_SUB);
}

// The Pokémon a slot shows, as its icon's key
static void CGearParty_GetIconKey(CGearParty *party, u32 slot, CGearPartyIconKey *key) {
    key->personality = party->shown[slot].personality;
    key->species = party->shown[slot].species;
    key->form = party->levels[slot].form;
    key->egg = party->shown[slot].egg;
}

// Whether the icon characters of slot place hold the icon of slot's Pokémon
static BOOL CGearParty_HoldsIcon(CGearParty *party, u32 place, u32 slot) {
    CGearPartyIconKey key;

    CGearParty_GetIconKey(party, slot, &key);
    return MI_CpuComp8(&key, &party->iconKeys[place], sizeof(CGearPartyIconKey)) == 0;
}

// Swaps two places' count halfwords (VRAM takes no single bytes)
static void CGearParty_SwapHalfwords(void *place, void *other, u32 count) {
    u16 *a = place;
    u16 *b = other;
    u32 i;

    for (i = 0; i < count; i++) {
        u16 halfword = a[i];

        a[i] = b[i];
        b[i] = halfword;
    }
}

// Paper White 2: the slot to be loaded (in party->reloads) whose icon characters hold slot's Pokémon's icon while
// slot's hold its Pokémon's: the two Pokémon swapped places (SLOT_COUNT for none)
static u32 CGearParty_FindIconSwap(CGearParty *party, u32 slot) {
    u32 other;

    for (other = 0; other < party->count; other++) {
        if (other != slot && (party->reloads & 1 << other) && CGearParty_HoldsIcon(party, other, slot) &&
            CGearParty_HoldsIcon(party, slot, other)) {
            return other;
        }
    }
    return SLOT_COUNT;
}

// A slot's colours into its OBJ row, and its icon shown with them
static void CGearParty_ShowIcon(CGearParty *party, u32 slot) {
    NNSG2dImagePaletteProxy proxy;

    DC_FlushRange(party->iconColours[slot], sizeof(party->iconColours[slot]));
    GXS_LoadOBJPltt(party->iconColours[slot], slot * CGEAR_PALETTE_SIZE, CGEAR_PALETTE_SIZE);
    // A faded slot's faded in the VBlank that shows it
    party->iconRows |= party->faded & 1 << slot;
    ClActor_GetPlttProxy(party->icons[slot], &proxy);
    proxy.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] = slot * CGEAR_PALETTE_SIZE;
    ClActor_SetPlttProxy(party->icons[slot], &proxy);
    ClActor_SetPalette(party->icons[slot], 0, TRUE);
    ClActor_SetVisible(party->icons[slot], TRUE);
    ClActor_SetVisible(party->itemMarks[slot], party->shown[slot].item != 0);
}

// Paper White 2: two slots' icons swapped in VRAM, their colours with them, while both OBJs are hidden: the same
// characters and colours CGearParty_LoadIcon would read again, from the ROM (2026-12-08)
static void CGearParty_SwapIcons(CGearParty *party, u32 slot, u32 other) {
    u8 *chars = (u8 *)HW_DB_OBJ_VRAM + ClActSys_GetCharVramAddr(party->iconChars, TRUE);

    CGearParty_SwapHalfwords(&chars[slot * ICON_SIZE], &chars[other * ICON_SIZE], ICON_SIZE / sizeof(u16));
    CGearParty_SwapHalfwords(party->iconColours[slot], party->iconColours[other], ICON_BATTLE_COLOURS);
    CGearParty_SwapHalfwords(&party->iconKeys[slot], &party->iconKeys[other], sizeof(CGearPartyIconKey) / sizeof(u16));
    CGearParty_ShowIcon(party, slot);
    CGearParty_ShowIcon(party, other);
}

// The slot's icon, while its OBJ is hidden: its two frames, centred by their art, into its place of the icons'
// characters, its colours (normal or shiny) into the OBJ row of its slot. Paper White 2: two Pokémon that swapped
// places (both to be loaded) swap their icons instead (2026-12-08)
static void CGearParty_LoadIcon(CGearParty *party, u32 slot, PartyPkm *pkm) {
    u32 other = CGearParty_FindIconSwap(party, slot);
    BoxPkm *boxPkm;
    void *file;
    NNSG2dCharacterData *chars;

    if (other < SLOT_COUNT) {
        CGearParty_SwapIcons(party, slot, other);
        party->reloads &= ~(1 << other);
        return;
    }
    boxPkm = PokeParty_ToBoxPkm(pkm);
    file = GFL_ArcSysReadHeapNew(ARCID_POKEICON, PaperWhite2_GetIconBattleFileOfPkm(boxPkm), party->context->heapId);
    NNS_G2dGetUnpackedCharacterData(file, &chars);
    CGearPage_CentreIcon(chars->pRawData, 2, party->context->heapId);
    ClActSys_WriteCharData(party->iconChars, chars->pRawData, ICON_SIZE, slot * ICON_SIZE, CLACT_VRAM_SUB);
    GFL_HeapFree(file);
    PaperWhite2_ReadIconColoursOfPkm(party->iconColours[slot], boxPkm);
    CGearParty_GetIconKey(party, slot, &party->iconKeys[slot]);
    CGearParty_ShowIcon(party, slot);
}

// Points each icon at its frame
static void CGearParty_ShowFrame(CGearParty *party) {
    u32 i;

    for (i = 0; i < party->count; i++) {
        NNSG2dImageProxy proxy;

        ClActSys_GetCharProxy(party->iconChars, &proxy);
        proxy.vramLocation.baseAddrOfVram[NNS_G2D_VRAM_TYPE_2DSUB] += i * ICON_SIZE + party->frame * ICON_FRAME_SIZE;
        ClActor_SetImageProxy(party->icons[i], &proxy);
    }
}

// A slot's text with the words set
static const StrBuf *CGearParty_FormatSlotText(CGearParty *party, u32 text) {
    GFL_WordSetFormatStrbuf(party->context->wordSet, party->context->text, party->slotFormats[text]);
    return party->context->text;
}

// Draws a slot's text, HP bar and badge. Paper White 2: on the screen, their tiles go in the VBlank
// that sends their cells (CGearParty_VBlank): sent at once, the screen showed the new tiles in the old cells' rows
// until then, a swap of a Pokémon with a badge and one without a frame or two of a level in the badge's colours and of
// torn text (2026-12-08); else (behind the loading screen) at once
static void CGearParty_DrawSlot(CGearParty *party, u32 slot, PartyPkm *pkm, BOOL onScreen) {
    CGearPageContext *context = party->context;
    CGearCanvas *name = &party->names[slot];
    CGearCanvas *line = &party->lines[slot];
    CGearCanvas *hpBar = &party->hpBars[slot];
    CGearCanvas *prestige = &party->prestige[slot];
    CGearPartyShown *shown = &party->shown[slot];

    // The level's canvas in the game's row, a prestige level's or a badge's in the badges'
    prestige->row = shown->prestige || shown->condition != APP_STATUS_ICON_NONE ? CGEAR_PAGE_ROW_PARTY_CONDITIONS
                                                                                : CGEAR_PAGE_ROW_GAME;
    CGearCanvas_Clear(name);
    CGearCanvas_Clear(line);
    CGearCanvas_Clear(hpBar);
    CGearCanvas_Clear(prestige);
    loadPokemonNicknameToStrbuf(context->wordSet, 0, pkm);
    CGearCanvas_Print(name, context->font, CGearParty_FormatSlotText(party, SLOT_TEXT_NAME), NAME_X, NAME_Y,
                      CGEAR_TEXT_COLOR, FALSE);
    if (!shown->egg) {
        // As the party screen's plate: the gauge's fill and colour (above half green, above a fifth yellow, else red)
        u32 filled = shown->maxHp != 0 ? HPGauge_GetFill(shown->hp, shown->maxHp, HP_BAR_WIDTH) : 0;
        u32 colour = CGEAR_GAME_HP_FILLS + HPGauge_GetColor(shown->hp, shown->maxHp) * 2;

        // The outline under the label, whose "P" covers its first column's top
        CGearCanvas_Fill(hpBar, HP_BAR_X - 1, HP_BAR_Y - 1, HP_BAR_WIDTH + 2, HP_BAR_HEIGHT + 2, CGEAR_GAME_HP_OUTLINE);
        CGearCanvas_DrawImage(hpBar, party->hpLabel, HP_LABEL_TILES, 1, HP_LABEL_X, HP_LABEL_Y, CGEAR_PAGE_ROW_GAME,
                              context->heapId);
        CGearCanvas_Fill(hpBar, HP_BAR_X, HP_BAR_Y, HP_BAR_WIDTH, HP_BAR_HEIGHT, CGEAR_GAME_HP_EMPTY);
        CGearCanvas_Fill(hpBar, HP_BAR_X, HP_BAR_Y, filled, 1, colour);
        CGearCanvas_Fill(hpBar, HP_BAR_X, HP_BAR_Y + 1, filled, 1, colour + 1);
        WordSetNumber(context->wordSet, 0, shown->level, 3, NUM_PAD_NONE, TRUE);
        if (shown->condition != APP_STATUS_ICON_NONE) {
            CGearCanvas_DrawImage(prestige, (const u8 *)party->conditions->pRawData + shown->condition * CONDITION_SIZE,
                                  CONDITION_WIDTH_TILES, 1, CONDITION_X, CONDITION_Y, CGEAR_PAGE_ROW_PARTY_CONDITIONS,
                                  context->heapId);
        } else {
            CGearCanvas_Print(prestige, party->levelFont, CGearParty_FormatSlotText(party, SLOT_TEXT_LEVEL), LEVEL_X,
                              LEVEL_Y, LEVEL_COLOR, FALSE);
        }
        WordSetNumber(context->wordSet, 0, shown->hp, 3, NUM_PAD_NONE, TRUE);
        WordSetNumber(context->wordSet, 1, shown->maxHp, 3, NUM_PAD_NONE, TRUE);
        CGearCanvas_Print(line, context->font, CGearParty_FormatSlotText(party, SLOT_TEXT_HP), HP_RIGHT_X, LEVEL_Y,
                          CGEAR_TEXT_COLOR, TRUE);
    }
    CGearCanvas_PutCells(name);
    CGearCanvas_PutCells(line);
    CGearCanvas_PutCells(hpBar);
    CGearCanvas_PutCells(prestige);
    if (onScreen) {
        party->tilesPending |= 1 << slot;
    } else {
        CGearParty_SendSlotTiles(party, slot);
    }
    if ((party->faded >> slot) & 1) {
        CGearParty_FadeSlotCells(party, slot, TRUE);
    }
    // A dragged Pokémon's stay hidden
    if (party->dragging && party->dragFrom == slot) {
        CGearParty_ShowSlotText(party, slot, FALSE);
    }
    // The held item's mark, mail's for mail, shown with the icon
    ClActor_SetSequence(party->itemMarks[slot], PML_ItemIsMail(shown->item) ? ITEM_MARK_SEQUENCE_MAIL : 0);
    ClActor_SetVisible(party->itemMarks[slot], shown->item != 0 && slot < party->nextIcon);
}

// Reads what a slot shows; TRUE if it changed since it was drawn
static BOOL CGearParty_ReadSlot(CGearParty *party, u32 slot, PartyPkm *pkm) {
    CGearPartyShown now;
    CGearPartyLevel *level = &party->levels[slot];
    BOOL wasEncrypted;
    u32 exp;
    u32 prestigeValue;
    u32 form;

    // Cleared first, the padding too, since a slot is compared with what it showed byte by byte
    MI_CpuFill8(&now, 0, sizeof(CGearPartyShown));
    // Decrypted once for its reads, not once a read; its level worked out again only when it can have changed
    wasEncrypted = PokeParty_DecryptPkm(pkm);
    now.species = PokeParty_GetParam(pkm, PKM_PARAM_SPECIES, NULL);
    now.hp = PokeParty_GetParam(pkm, PKM_PARAM_HP, NULL);
    now.maxHp = PokeParty_GetParam(pkm, PKM_PARAM_MAX_HP, NULL);
    exp = PokeParty_GetParam(pkm, PKM_PARAM_EXP, NULL);
    prestigeValue = PokeParty_GetParam(pkm, PKM_PARAM_PRESTIGE, NULL);
    form = PokeParty_GetParam(pkm, PKM_PARAM_FORM, NULL);
    if (!level->valid || level->exp != exp || level->prestigeValue != prestigeValue || level->species != now.species ||
        level->form != form) {
        level->exp = exp;
        level->prestigeValue = prestigeValue;
        level->species = now.species;
        level->form = (u8)form;
        level->level = (u16)PaperWhite2_GetShownLevel(PokeParty_ToBoxPkm(pkm));
        level->prestige = (u8)PaperWhite2_HasPrestige(PokeParty_ToBoxPkm(pkm));
        level->valid = TRUE;
    }
    now.level = level->level;
    now.prestige = level->prestige;
    now.egg = PokeParty_GetParam(pkm, PKM_PARAM_IS_EGG, NULL);
    now.condition = AppMenuCommon_GetStatusIcon(pkm);
    now.form = (u8)form;
    now.personality = PokeParty_GetParam(pkm, PKM_PARAM_PID, NULL);
    now.item = PokeParty_GetParam(pkm, PKM_PARAM_ITEM, NULL);
    PokeParty_EncryptPkm(pkm, wasEncrypted);
    if (MI_CpuComp8(&now, &party->shown[slot], sizeof(CGearPartyShown)) == 0) {
        return FALSE;
    }
    party->shown[slot] = now;
    return TRUE;
}

void CGearParty_PutFrames(CGearPageContext *context, const CGearArtPiece *frame, u32 firstChar, u32 row) {
    u32 count = PokeParty_GetPkmCount(GameData_GetParty(context->gameData));
    u32 i;

    // The frames' cells on the 8 pixel grid, the BG scrolled down to the slots' place
    GFL_BGSysMoveBGReq(CGEAR_BG_LAYER, BG_MOVE_SET_Y, -SLOT_TOP_SHIFT);
    for (i = 0; i < count; i++) {
        CGearArt_Put(frame, CGEAR_BG_LAYER, firstChar, row, sSlotX[i] / 8, sSlotY[i] / 8, 0, 0, SLOT_WIDTH_TILES,
                     SLOT_HEIGHT_TILES);
    }
}

CGearParty *CGearParty_Create(CGearPageContext *context) {
    CGearParty *party =
        GFL_HeapAllocate(context->heapId, sizeof(CGearParty), TRUE, "paperwhite2_cgear_party.c", __LINE__);
    ArcTool *arc = GFL_ArcSysCreateFileHandle(ARCID_POKEICON, context->heapId);
    ClActorSetup setup;
    CGearArtPiece *gameColours;
    CGearPartySlotLooks *looks;
    NNSG2dPaletteData *palette;
    NNSG2dCharacterData *chars;
    void *file;
    u32 i;

    party->context = context;
    party->party = GameData_GetParty(context->gameData);
    party->count = PokeParty_GetPkmCount(party->party);
    party->pressed = MENU_BUTTON_MAX;
    party->hovered = SLOT_COUNT;
    party->highlight = MENU_BUTTON_MAX;
    party->dragFrom = SLOT_COUNT;
    party->dragOver = SLOT_COUNT;
    party->iconCells =
        ClActSys_LoadCellAnims(arc, PokeIcon_GetCellFile_Sub(), getOBJTileMapping_SubEng(), context->heapId);
    GFL_ArcToolFree(arc);
    party->iconChars = ClActSys_AllocChars(SLOT_COUNT * ICON_SIZE, CLACT_VRAM_SUB, context->heapId);
    arc = GFL_ArcSysCreateFileHandle(ARCID_APP_MENU_COMMON, context->heapId);
    party->conditionFile = GFL_ArcToolReadHeapNew(arc, AppMenuCommon_GetStatusIconCharFile(), context->heapId);
    party->levelFont = GFL_FontCreate(ARCID_FONT, LEVEL_FONT_FILE, 0, FALSE, context->heapId);
    GFL_FontPreloadGlyphs(context->font, PRELOADED_GLYPHS, context->heapId);
    for (i = 0; i < SLOT_TEXT_COUNT; i++) {
        party->slotFormats[i] = GFL_MsgDataLoadStrbufNew(context->msgData, sSlotTexts[i]);
    }
    NNS_G2dGetUnpackedCharacterData(party->conditionFile, &party->conditions);
    file = GFL_ArcToolReadHeapNew(arc, AppMenuCommon_GetHpBarCharFile(HP_LABEL_MAPPING), HEAPID_TAIL(context->heapId));
    NNS_G2dGetUnpackedCharacterData(file, &chars);
    MI_CpuCopy8(chars->pRawData, party->hpLabel, sizeof(party->hpLabel));
    GFL_HeapFree(file);
    file = GFL_ArcToolReadHeapNew(arc, AppMenuCommon_GetStatusIconPaletteFile(), HEAPID_TAIL(context->heapId));
    NNS_G2dGetUnpackedPaletteData(file, &palette);
    MI_CpuCopy16(palette->pRawData, party->prestigeColours, CGEAR_PALETTE_SIZE);
    GFL_HeapFree(file);
    party->itemChars =
        ClActSys_LoadChars(arc, AppMenuCommon_GetItemIconCharFile(), FALSE, CLACT_VRAM_SUB, context->heapId);
    party->itemCells = ClActSys_LoadCellAnims(arc, AppMenuCommon_GetItemIconCellFile(ITEM_MARK_MAPPING),
                                              AppMenuCommon_GetItemIconAnimFile(ITEM_MARK_MAPPING), context->heapId);
    party->itemPalette = ClActSys_LoadPlttRange(arc, AppMenuCommon_GetItemIconPaletteFile(), CLACT_VRAM_SUB,
                                                ITEM_MARK_OBJ_ROW * CGEAR_PALETTE_SIZE, 0, 1, context->heapId);
    GFL_ArcToolFree(arc);

    gameColours = CGearArt_Read(context->arc, CGEAR_ART_GAME_COLOURS, HEAPID_TAIL(context->heapId));
    GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, gameColours->colours, CGEAR_PALETTE_SIZE,
                              CGEAR_PAGE_ROW_GAME * CGEAR_PALETTE_SIZE);
    party->prestigeColours[PRESTIGE_LETTER] = gameColours->colours[CGEAR_GAME_PRESTIGE_LETTER];
    party->prestigeColours[PRESTIGE_SHADOW] = gameColours->colours[CGEAR_GAME_PRESTIGE_SHADOW];
    DC_FlushRange(party->prestigeColours, sizeof(party->prestigeColours));
    GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, party->prestigeColours, CGEAR_PALETTE_SIZE,
                              CGEAR_PAGE_ROW_PARTY_CONDITIONS * CGEAR_PALETTE_SIZE);
    GFL_HeapFree(gameColours);
    looks =
        (CGearPartySlotLooks *)CGearArt_Read(context->arc, CGEAR_ART_PARTY_SLOT_LOOKS, HEAPID_TAIL(context->heapId));
    party->looks = *looks;
    GFL_HeapFree(looks);
    MI_CpuFill8(&setup, 0, sizeof(ClActorSetup));
    setup.bgPriority = ICON_BG_PRIORITY;
    for (i = 0; i < party->count; i++) {
        PartyPkm *pkm = PokeParty_GetPkm(party->party, i);
        u32 x = sSlotX[i] / 8;
        u32 y = sSlotY[i] / 8;
        u32 slotChar = CGearPage_AllocChars(context, SLOT_CHARS);

        CGearCanvas_Init(&party->names[i], CGEAR_BG_ART, x + NAME_COLUMN, y + NAME_ROW, NAME_WIDTH, NAME_HEIGHT,
                         slotChar, CGEAR_ROW_ART, context->heapId);
        CGearCanvas_SetArt(&party->names[i], context->art, x + NAME_COLUMN, y + NAME_ROW, CGEAR_ROW_ART);
        slotChar += NAME_WIDTH * NAME_HEIGHT;
        CGearCanvas_Init(&party->lines[i], CGEAR_BG_ART, x + LINE_COLUMN, y + LINE_ROW, LINE_WIDTH, LINE_HEIGHT,
                         slotChar, CGEAR_ROW_ART, context->heapId);
        CGearCanvas_SetArt(&party->lines[i], context->art, x + LINE_COLUMN, y + LINE_ROW, CGEAR_ROW_ART);
        slotChar += LINE_WIDTH * LINE_HEIGHT;
        CGearCanvas_Init(&party->hpBars[i], CGEAR_BG_BEZEL, x + HP_COLUMN, y + HP_ROW, HP_WIDTH, HP_HEIGHT, slotChar,
                         CGEAR_PAGE_ROW_GAME, context->heapId);
        slotChar += HP_WIDTH * HP_HEIGHT;
        CGearCanvas_Init(&party->prestige[i], CGEAR_BG_BEZEL, x + PRESTIGE_COLUMN, y + LINE_ROW, PRESTIGE_WIDTH,
                         LINE_HEIGHT, slotChar, CGEAR_PAGE_ROW_PARTY_CONDITIONS, context->heapId);
        setup.x = sSlotX[i] + ICON_CENTER_X - CGEAR_ICON_SIZE / 2 + CGEAR_ICON_OBJ_LEFT;
        setup.y = sSlotY[i] + ICON_CENTER_Y - CGEAR_ICON_SIZE / 2 + CGEAR_ICON_OBJ_TOP;
        setup.priority = 1;
        party->icons[i] = ClActor_Create(context->unit, party->iconChars, context->palette, party->iconCells, &setup,
                                         CLACT_SURFACE_SUB, context->heapId);
        ClActor_SetAutoAnim(party->icons[i], FALSE);
        ClActor_SetVisible(party->icons[i], FALSE);
        setup.x += ITEM_MARK_X;
        setup.y += ITEM_MARK_Y;
        setup.priority = 0;
        party->itemMarks[i] = ClActor_Create(context->unit, party->itemChars, party->itemPalette, party->itemCells,
                                             &setup, CLACT_SURFACE_SUB, context->heapId);
        ClActor_SetAutoAnim(party->itemMarks[i], FALSE);
        ClActor_SetVisible(party->itemMarks[i], FALSE);
        CGearParty_ReadSlot(party, i, pkm);
    }
    CGearParty_ShowFrame(party);
    return party;
}

// Frees the menu's labels' canvases
static void CGearParty_FreeLabels(CGearPartyMenu *menu) {
    u32 i;

    for (i = 0; i < MENU_BUTTON_MAX + 2; i++) {
        if (menu->hasLabel[i]) {
            CGearCanvas_Free(&menu->labelCanvases[i]);
            menu->hasLabel[i] = FALSE;
        }
    }
}

// Frees what the menu holds while it is open: its labels' canvases, its piece and texts
static void CGearParty_FreeMenu(CGearPartyMenu *menu) {
    u32 i;

    CGearParty_FreeLabels(menu);
    if (menu->piece != NULL) {
        for (i = 0; i < MENU_MOVE; i++) {
            if (menu->labelTexts[i] != NULL) {
                GFL_StrBufFree(menu->labelTexts[i]);
            }
        }
        GFL_StrBufFree(menu->label);
        GFL_MsgDataFree(menu->moveNames);
        GFL_MsgDataFree(menu->labels);
        GFL_HeapFree(menu->piece);
        menu->piece = NULL;
    }
}

void CGearParty_Free(CGearParty *party) {
    u32 i;

    CGearParty_FreeMenu(&party->menu);
    for (i = 0; i < party->count; i++) {
        ClActor_Delete(party->itemMarks[i]);
        ClActor_Delete(party->icons[i]);
        CGearCanvas_Free(&party->prestige[i]);
        CGearCanvas_Free(&party->hpBars[i]);
        CGearCanvas_Free(&party->lines[i]);
        CGearCanvas_Free(&party->names[i]);
    }
    for (i = 0; i < SLOT_TEXT_COUNT; i++) {
        GFL_StrBufFree(party->slotFormats[i]);
    }
    GFL_FontFree(party->levelFont);
    GFL_HeapFree(party->conditionFile);
    ClActSys_FreePltt(party->itemPalette);
    ClActSys_FreeCellAnims(party->itemCells);
    ClActSys_FreeChars(party->itemChars);
    ClActSys_FreeChars(party->iconChars);
    ClActSys_FreeCellAnims(party->iconCells);
    GFL_HeapFree(party);
}

BOOL CGearParty_IsReady(CGearParty *party) {
    return party->nextDraw >= party->count;
}

BOOL CGearParty_IsBusy(CGearParty *party) {
    return party->state != PARTY_STATE_SLOTS || party->dragFrom < SLOT_COUNT;
}

BOOL CGearParty_HasCountChanged(CGearParty *party) {
    return PokeParty_GetPkmCount(party->party) != party->count;
}

// ------------------------------------------------------------------------------------------------ The menu

// A move's kind, FIELD_MOVE_KINDS for a move not used outside battle
static u32 CGearParty_GetMoveKind(u32 move) {
    u32 kind;

    for (kind = 0; kind < FIELD_MOVE_KINDS; kind++) {
        if (sFieldMoves[kind] == move) {
            break;
        }
    }
    return kind;
}

static BOOL CGearParty_Knows(PartyPkm *pkm, u32 move) {
    u32 slot;

    for (slot = 0; slot < 4; slot++) {
        if (PokeParty_GetParam(pkm, PKM_PARAM_MOVE1 + slot, NULL) == move) {
            return TRUE;
        }
    }
    return FALSE;
}

// Whether the Pokémon can use the HM's move by learning it (paperwhite2/field_moves.h) and doesn't know it
static BOOL CGearParty_CanLearnHM(PartyPkm *pkm, BagSave *bag, u32 hm) {
    u32 move = PML_ItemGetTMMoveID(ITEM_HM01 + hm);

    return CGearParty_GetMoveKind(move) < FIELD_MOVE_KINDS && PaperWhite2_FieldMoves_CanUseHM(pkm, bag, move) &&
           !CGearParty_Knows(pkm, move);
}

// Whether the Pokémon has a move for FIELD MOVES, as the party screen decides (PaperWhite2_PokeList_HasFieldMoves): a
// known move usable outside battle, or an HM's that it can learn
static BOOL CGearParty_HasFieldMoves(CGearParty *party, PartyPkm *pkm) {
    BagSave *bag = GameData_GetBag(party->context->gameData);
    u32 i;

    for (i = 0; i < 4; i++) {
        if (CGearParty_GetMoveKind(PokeParty_GetParam(pkm, PKM_PARAM_MOVE1 + i, NULL)) < FIELD_MOVE_KINDS) {
            return TRUE;
        }
    }
    for (i = 0; i < HM_COUNT; i++) {
        if (CGearParty_CanLearnHM(pkm, bag, i)) {
            return TRUE;
        }
    }
    return FALSE;
}

static void CGearParty_AddButton(CGearPartyMenu *menu, u32 action, u32 move) {
    menu->buttons[menu->count].action = action;
    menu->buttons[menu->count].move = move;
    menu->count++;
}

// The Pokémon's field moves, as the party screen's FIELD MOVES lists them: the moves it knows that can be used outside
// battle, then the HMs' moves it can use by learning them, in room buttons; when the HMs don't all fit, those usable
// where the player stands first (PaperWhite2_PokeList_AddLearnableHMs)
static void CGearParty_AddFieldMoves(CGearParty *party, PartyPkm *pkm, u32 room) {
    CGearPartyMenu *menu = &party->menu;
    BagSave *bag = GameData_GetBag(party->context->gameData);
    PlayerActionPossibilities action;
    // Each HM: HM_NOT_LISTED, HM_LEARNABLE, or HM_CHOSEN when they don't all fit
    u8 learnable[HM_COUNT];
    u32 count = 0;
    u32 wanted = HM_LEARNABLE;
    u32 slot, hm, pass;

    for (slot = 0; slot < 4; slot++) {
        u32 move = PokeParty_GetParam(pkm, PKM_PARAM_MOVE1 + slot, NULL);

        if (CGearParty_GetMoveKind(move) < FIELD_MOVE_KINDS && room != 0) {
            CGearParty_AddButton(menu, MENU_MOVE, move);
            room--;
        }
    }
    for (hm = 0; hm < HM_COUNT; hm++) {
        learnable[hm] = CGearParty_CanLearnHM(pkm, bag, hm) ? HM_LEARNABLE : HM_NOT_LISTED;
        count += learnable[hm] == HM_LEARNABLE;
    }
    if (count > room) {
        // The usable ones first, then the rest by number
        CalcPlayerActionPossibilities(GSYS_GetField(party->context->gsys), &action);
        count = 0;
        wanted = HM_CHOSEN;
        for (pass = 0; pass < 2; pass++) {
            for (hm = 0; hm < HM_COUNT; hm++) {
                if (learnable[hm] == HM_LEARNABLE && count < room &&
                    (pass != 0 ||
                     CheckAllowHMEvent(CGearParty_GetMoveKind(PML_ItemGetTMMoveID(ITEM_HM01 + hm)), &action) == 0)) {
                    learnable[hm] = HM_CHOSEN;
                    count++;
                }
            }
        }
    }
    for (hm = 0; hm < HM_COUNT; hm++) {
        if (learnable[hm] == wanted) {
            CGearParty_AddButton(menu, MENU_MOVE, PML_ItemGetTMMoveID(ITEM_HM01 + hm));
        }
    }
}

// The buttons for party->state: the Pokémon's menu as the party screen's in the field (SUMMARY, POKéDEX when the
// species is in the Pokédex, RESTORE when it lacks HP or has a status condition, FIELD MOVES when it has any, SWITCH,
// RECALL on the follower or FOLLOW on one that can follow (paperwhite2/following_field.h), ITEM or MAIL; an egg's
// SUMMARY and SWITCH), its field moves' or its item's, each of those two with CANCEL last
static void CGearParty_ListButtons(CGearParty *party) {
    CGearPartyMenu *menu = &party->menu;
    PartyPkm *pkm = PokeParty_GetPkm(party->party, party->selected);
    CGearPartyShown *shown = &party->shown[party->selected];
    BOOL mail = PML_ItemIsMail(PokeParty_GetParam(pkm, PKM_PARAM_ITEM, NULL));
    u32 follower;

    menu->count = 0;
    switch (party->state) {
    case PARTY_STATE_MOVES_MENU:
        CGearParty_AddFieldMoves(party, pkm, MENU_FIELD_MOVES_MAX);
        CGearParty_AddButton(menu, MENU_BACK, 0);
        break;
    case PARTY_STATE_ITEM_MENU:
        if (mail) {
            CGearParty_AddButton(menu, MENU_READ, 0);
        } else {
            CGearParty_AddButton(menu, MENU_GIVE, 0);
            CGearParty_AddButton(menu, MENU_TAKE, 0);
        }
        CGearParty_AddButton(menu, MENU_BACK, 0);
        break;
    default:
        CGearParty_AddButton(menu, MENU_SUMMARY, 0);
        if (!shown->egg && !PaperWhite2_IsNotInPokedex(shown->species)) {
            CGearParty_AddButton(menu, MENU_POKEDEX, 0);
        }
        if (PaperWhite2_PartyRestore_IsNeeded(pkm)) {
            CGearParty_AddButton(menu, MENU_RESTORE, 0);
        }
        if (!shown->egg && CGearParty_HasFieldMoves(party, pkm)) {
            CGearParty_AddButton(menu, MENU_FIELD_MOVES, 0);
        }
        CGearParty_AddButton(menu, MENU_SWITCH, 0);
        follower = PaperWhite2_FollowingGetPartyButton(party->context->gameData, party->selected);
        if (follower != FOLLOWING_PARTY_BUTTON_NONE) {
            CGearParty_AddButton(menu, follower == FOLLOWING_PARTY_BUTTON_RECALL ? MENU_RECALL : MENU_FOLLOW, 0);
        }
        if (!shown->egg) {
            CGearParty_AddButton(menu, mail ? MENU_MAIL : MENU_ITEM, 0);
        }
        break;
    }
}

// An action's label (not a move's): RESTORE's, RECALL's and FOLLOW's are the page's texts. Paper White 2: the
// Pokémon's menu's kept from their first read, the submenus' read each time into the menu's label
static const StrBuf *CGearParty_GetLabel(CGearParty *party, u32 action) {
    CGearPartyMenu *menu = &party->menu;
    MsgData *texts = action == MENU_RESTORE || action == MENU_RECALL || action == MENU_FOLLOW ? party->context->msgData
                                                                                              : menu->labels;

    if (action > MENU_MOVE) {
        GFL_MsgDataLoadStrbuf(texts, sMenuLabels[action], menu->label);
        return menu->label;
    }
    if (menu->labelTexts[action] == NULL) {
        menu->labelTexts[action] = GFL_MsgDataLoadStrbufNew(texts, sMenuLabels[action]);
    }
    return menu->labelTexts[action];
}

// A button, normal or pressed: the piece's cells, its label on a canvas of the cells under its letters
static void CGearParty_DrawButton(CGearParty *party, u32 button, BOOL pressed) {
    CGearPageContext *context = party->context;
    CGearPartyMenu *menu = &party->menu;
    CGearPartyButton *entry = &menu->buttons[button];
    u32 label = pressed ? MENU_BUTTON_MAX + (menu->pressedCanvas ^= 1) : button;
    CGearCanvas *canvas = &menu->labelCanvases[label];
    u32 srcY = pressed ? MENU_BUTTON_HEIGHT : 0;
    u32 y = menu->y + button * MENU_BUTTON_HEIGHT;
    const StrBuf *text = menu->label;
    u32 width, textX, first, cells;

    CGearArt_Put(menu->piece, CGEAR_BG_BEZEL, menu->firstChar, CGEAR_PAGE_ROW_PARTY_MENU, menu->x, y, 0, srcY,
                 MENU_BUTTON_WIDTH, MENU_BUTTON_HEIGHT);
    if (entry->action == MENU_MOVE) {
        GFL_MsgDataLoadStrbuf(menu->moveNames, entry->move, menu->label);
    } else {
        text = CGearParty_GetLabel(party, entry->action);
    }
    width = GFL_FontGetBlockWidth(text, context->font, 0);
    if (width > MENU_BUTTON_WIDTH * 8) {
        width = MENU_BUTTON_WIDTH * 8;
    }
    textX = (MENU_BUTTON_WIDTH * 8 - width) / 2;
    first = textX / 8;
    cells = (textX + width + 7) / 8 - first;
    if (pressed) {
        first = 0;
        cells = MENU_BUTTON_WIDTH;
        canvas->y = y;
    }
    if (!menu->hasLabel[label]) {
        // The labels' characters: up to the change's clock, then the loading screen's, then round from the first
        if (menu->nextChar + cells * MENU_BUTTON_HEIGHT > CGEAR_CHARS_MAX) {
            menu->nextChar = menu->firstChar + menu->piece->tileCount - 1;
        }
        // Paper White 2 (audit 2026-12-20): also a label that would start on the clock's characters
        if (menu->nextChar < CGEAR_LOADING_FIRST_CHAR &&
            menu->nextChar + cells * MENU_BUTTON_HEIGHT > CGEAR_SWAP_CLOCK_FIRST_CHAR) {
            menu->nextChar = CGEAR_LOADING_FIRST_CHAR;
        }
        CGearCanvas_Init(canvas, CGEAR_BG_BEZEL, menu->x + first, y, cells, MENU_BUTTON_HEIGHT, menu->nextChar,
                         CGEAR_PAGE_ROW_PARTY_MENU, context->heapId);
        menu->nextChar += cells * MENU_BUTTON_HEIGHT;
        menu->hasLabel[label] = TRUE;
    }
    // The label's cells in the button's row: the pressed button's are the piece's second palette's, the next row.
    // Paper White 2: the piece's cells copied in as the canvas's art, not drawn over it (a copy pixel by pixel, a
    // fifth of a button's time; 2026-12-08)
    CGearCanvas_SetArt(canvas, menu->piece, first, srcY, CGEAR_PAGE_ROW_PARTY_MENU);
    CGearCanvas_Clear(canvas);
    CGearCanvas_Print(canvas, context->font, text, textX - first * 8, MENU_TEXT_Y, MENU_LABEL_COLOR, FALSE);
    CGearCanvas_Flush(canvas);
}

// Frees the menu's labels and clears its buttons' cells; the slots' cells on the bezel's BG (HP bars, levels) come
// back, faded where their slots are
static void CGearParty_ClearMenu(CGearParty *party) {
    CGearPartyMenu *menu = &party->menu;
    u32 i;

    CGearParty_FreeLabels(menu);
    if (menu->height == 0) {
        return;
    }
    GFL_BGSysFillScrArea(CGEAR_BG_BEZEL, 0, menu->x, menu->y, MENU_BUTTON_WIDTH, menu->height, 0);
    for (i = 0; i < party->count; i++) {
        CGearCanvas_PutCells(&party->hpBars[i]);
        CGearCanvas_PutCells(&party->prestige[i]);
        if ((party->faded >> i) & 1) {
            CGearParty_FadeSlotCells(party, i, TRUE);
        }
    }
    menu->height = 0;
    CGearScreens_Queue(CGEAR_BG_BEZEL);
}

// The menu's highlighted button (MENU_BUTTON_MAX for none) in the pressed look, the one it leaves as it is
static void CGearParty_SetHighlight(CGearParty *party, u32 button) {
    if (party->highlight < MENU_BUTTON_MAX) {
        CGearParty_DrawButton(party, party->highlight, FALSE);
    }
    party->highlight = button;
    if (button < MENU_BUTTON_MAX) {
        CGearParty_DrawButton(party, button, TRUE);
    }
    CGearScreens_Queue(CGEAR_BG_BEZEL);
}

// The slot hovered (SLOT_COUNT for none): its frame in the selected look from a flash and its icon bouncing, without
// the menu; the one it leaves as it is. While a second Pokémon is chosen, its frame pulses in the drag's target row
// instead (CGearParty_VBlank)
static void CGearParty_Hover(CGearParty *party, u32 slot) {
    if (party->hovered < SLOT_COUNT) {
        CGearParty_SetSlotSelected(party->hovered, FALSE);
        CGearParty_PlaceIcon(party, party->hovered, FALSE);
    }
    party->hovered = slot;
    if (slot < SLOT_COUNT) {
        if (party->state == PARTY_STATE_SWITCH || party->state == PARTY_STATE_SHARE) {
            CGearParty_SetFrameRow(slot, DRAG_TARGET_ROW);
        } else {
            CGearParty_SetSlotSelected(slot, TRUE);
        }
        party->bounceStart = OS_GetVBlankCount();
    }
}

// Moves the hovered slot the D-pad's way, through the staggered columns by the slots' middles
// (paperwhite2/cgear_focus.h); while a second Pokémon is chosen, not onto the first
static void CGearParty_MoveHover(CGearParty *party) {
    CGearFocusPoint points[SLOT_COUNT];
    int dir = PaperWhite2_CGearFocus_GetDirection();
    int next;
    u32 i;

    if (dir < 0 || party->hovered >= SLOT_COUNT) {
        return;
    }
    for (i = 0; i < party->count; i++) {
        points[i].x = sSlotX[i] + SLOT_WIDTH_TILES * 4;
        points[i].y = sSlotY[i] + SLOT_HEIGHT / 2;
        points[i].enabled = party->state == PARTY_STATE_SLOTS || i != party->selected;
    }
    next = PaperWhite2_CGearFocus_FindNearest(points, party->count, party->hovered, dir);
    if (next >= 0) {
        GFL_SndSEPlay(SEQ_SE_SELECT1);
        CGearParty_Hover(party, next);
    }
}

// Paper White 2: the menu's piece, its tiles (in the characters after the page's, which nothing else uses) and colours,
// and its texts, kept for the page's life: loaded in the first update after the page's colours are in (the labels'
// take the art's text colours) or by a menu opened before
static void CGearParty_LoadMenu(CGearParty *party) {
    CGearPageContext *context = party->context;
    CGearPartyMenu *menu = &party->menu;
    u32 i;

    menu->piece = CGearArt_Read(context->arc, CGEAR_ART_PARTY_MENU, context->heapId);
    menu->firstChar = context->nextChar;
    CGearArt_LoadTiles(menu->piece, CGEAR_BG_BEZEL, menu->firstChar);
    CGearArt_GetColours(menu->piece, menu->colours, context->theme);
    for (i = 0; i < menu->piece->paletteCount; i++) {
        const u16 *art = (const u16 *)HW_DB_BG_PLTT + CGEAR_ROW_ART * 16;

        menu->colours[i * 16 + MENU_LABEL_LETTER] = art[CGEAR_TEXT_LETTER];
        menu->colours[i * 16 + MENU_LABEL_SHADOW] = art[CGEAR_TEXT_SHADOW];
    }
    DC_FlushRange(menu->colours, sizeof(menu->colours));
    menu->labels = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_BTL_MAIN_11, context->heapId);
    menu->moveNames = GFL_MsgSysLoadData(FALSE, ARCID_SYSTEM_MESSAGE, TEXT_BANK_MOVE_NAMES, context->heapId);
    menu->label = GFL_StrBufCreate(32, context->heapId);
}

// Shows the buttons of party->state for the selected Pokémon in one column over the other column's slots, centred
// down on the slots, and fades the other slots
static void CGearParty_ShowMenu(CGearParty *party) {
    CGearPartyMenu *menu = &party->menu;
    u32 i;

    CGearParty_ClearMenu(party);
    if (menu->piece == NULL) {
        CGearParty_LoadMenu(party);
    }
    // A menu opening: its colours over the row a drag's target pulsed in, its labels from their first character
    if (!menu->open) {
        GFL_BGSysUploadStdPalette(CGEAR_BG_BEZEL, menu->colours, menu->piece->paletteCount * CGEAR_PALETTE_SIZE,
                                  CGEAR_PAGE_ROW_PARTY_MENU * CGEAR_PALETTE_SIZE);
        menu->nextChar = menu->firstChar + menu->piece->tileCount - 1;
        menu->open = TRUE;
    }
    CGearParty_ListButtons(party);
    menu->x = sSlotX[party->selected] < sSlotX[1] ? MENU_COLUMN_X_RIGHT : MENU_COLUMN_X_LEFT;
    menu->y = MENU_MIDDLE_ROW - menu->count * MENU_BUTTON_HEIGHT / 2;
    menu->height = menu->count * MENU_BUTTON_HEIGHT;
    CGearParty_SetFaded(party, ((1 << party->count) - 1) & ~(1 << party->selected));
    for (i = 0; i < menu->count; i++) {
        CGearParty_DrawButton(party, i, FALSE);
    }
    CGearScreens_Queue(CGEAR_BG_BEZEL);
    // Focused, the highlight on the button of the submenu that went back, else the first
    party->highlight = MENU_BUTTON_MAX;
    if (party->focused) {
        for (i = menu->count - 1; i > 0 && menu->buttons[i].action != party->menuReturn; i--) {
        }
        CGearParty_SetHighlight(party, i);
    }
}

// Selects a Pokémon (the one selected before, if any, goes back) and opens its menu
static void CGearParty_Select(CGearParty *party, u32 slot) {
    if (party->state != PARTY_STATE_SLOTS) {
        CGearParty_PlaceIcon(party, party->selected, FALSE);
    }
    CGearParty_Hover(party, SLOT_COUNT);
    party->menuReturn = MENU_SUMMARY;
    party->selected = slot;
    party->state = PARTY_STATE_MENU;
    party->pressed = MENU_BUTTON_MAX;
    party->bounceStart = OS_GetVBlankCount();
    CGearParty_ShowMenu(party);
    CGearParty_SetSlotSelected(slot, TRUE);
}

// Closes the menu and ends the selection: every slot as it is
static void CGearParty_CloseMenu(CGearParty *party) {
    CGearPartyMenu *menu = &party->menu;

    if (party->state != PARTY_STATE_SLOTS) {
        CGearParty_SetSlotSelected(party->selected, FALSE);
        CGearParty_PlaceIcon(party, party->selected, FALSE);
    }
    party->state = PARTY_STATE_SLOTS;
    party->pressed = MENU_BUTTON_MAX;
    CGearParty_ClearMenu(party);
    menu->open = FALSE;
    CGearParty_SetFaded(party, 0);
    // Focused, back to hovering the Pokémon
    if (party->focused) {
        CGearParty_Hover(party, party->selected);
    }
}

// The slot at a point, TOUCH_RECT_NONE for none
static int CGearParty_GetSlotAt(CGearParty *party, u32 x, u32 y) {
    TouchRect rects[SLOT_COUNT + 1];
    u32 i;

    for (i = 0; i < party->count; i++) {
        rects[i].top = sSlotY[i];
        rects[i].bottom = sSlotY[i] + SLOT_HEIGHT - 1;
        rects[i].left = sSlotX[i];
        rects[i].right = sSlotX[i] + SLOT_WIDTH_TILES * 8 - 1;
    }
    rects[party->count].top = TOUCH_RECT_END;
    return GFL_HIDGetTouchRectAt(rects, x, y);
}

// The slot touched, TOUCH_RECT_NONE for none
static int CGearParty_GetTouchedSlot(CGearParty *party) {
    u32 x, y;

    if (!GFL_HIDGetTouchPressedPoint(&x, &y)) {
        return TOUCH_RECT_NONE;
    }
    return CGearParty_GetSlotAt(party, x, y);
}

// The button touched, MENU_BUTTON_MAX for a touch beside the buttons; -1 with no touch
static int CGearParty_GetTouchedButton(CGearPartyMenu *menu) {
    u32 x, y;

    if (!GFL_HIDGetTouchPressedPoint(&x, &y)) {
        return -1;
    }
    x /= 8;
    y /= 8;
    if (x < menu->x || x >= (u32)menu->x + MENU_BUTTON_WIDTH || y < menu->y || y >= (u32)menu->y + menu->height) {
        return MENU_BUTTON_MAX;
    }
    return (y - menu->y) / MENU_BUTTON_HEIGHT;
}

// The party screen's checks of a field move that the page can make (the rest need the field's action possibilities,
// CGearParty_CreateEvent): Milk Drink and Soft-Boiled outside the Union Room and the like (IsZoneNormal) and with more
// than a fifth of the user's HP; FALSE with the message's request when they fail
static BOOL CGearParty_CheckShare(CGearParty *party, CGearPageRequest *request) {
    CGearPartyShown *shown = &party->shown[party->selected];
    u32 message = 0;

    if (!IsZoneNormal(PlayerState_GetZoneID(GSYS_GetPlayerState(party->context->gsys)))) {
        message = Global10130_Text_CGearPartyCantUseHere;
    } else if (shown->hp <= shown->maxHp / 5) {
        message = Global10130_Text_CGearPartyNotEnoughHp;
    }
    if (message == 0) {
        return TRUE;
    }
    request->appId = CGEAR_REQUEST_PARTY;
    request->appParam = PARTY_REQUEST(PARTY_ACTION_MESSAGE, party->selected, message);
    return FALSE;
}

// Choosing the second Pokémon (SWITCH, or sharing HP): the buttons go, every slot as it is, and the selected one
// flashes
static void CGearParty_StartChoosing(CGearParty *party, u32 state) {
    CGearParty_ClearMenu(party);
    CGearParty_SetFaded(party, 0);
    CGearParty_PlaceIcon(party, party->selected, FALSE);
    party->state = state;
    // Focused, the cursor on another Pokémon
    if (party->focused && party->count > 1) {
        CGearParty_Hover(party, party->selected == 0 ? 1 : 0);
    }
}

// Does what the pressed button does; TRUE with a request for the field
static BOOL CGearParty_DoButton(CGearParty *party, CGearPartyButton *entry, CGearPageRequest *request) {
    u32 slot = party->selected;

    switch (entry->action) {
    case MENU_SUMMARY:
        request->appId = FIELD_APP_POKESTATUS;
        request->appParam = CGEAR_SUMMARY_SLOT_PARAM + slot;
        break;
    case MENU_POKEDEX:
        request->appId = FIELD_APP_POKEDEX_INFO;
        request->appParam = party->shown[slot].species;
        break;
    case MENU_RESTORE:
        // The bag's medicine, chosen and used at once (paperwhite2/party_restore.h), with the party screen's recovery
        // sound and no message (the slot shows it in the next update); without any that helps, the refusal's sound
        // and a message
        if (PaperWhite2_PartyRestore_Use(PokeParty_GetPkm(party->party, slot),
                                         GameData_GetBag(party->context->gameData), party->context->heapId)) {
            GFL_SndSEPlay(SEQ_SE_RECOVERY);
            party->refreshWait = REFRESH_FRAMES;
            CGearParty_CloseMenu(party);
            return FALSE;
        }
        GFL_SndSEPlay(SEQ_SE_SYS_100);
        request->appId = CGEAR_REQUEST_PARTY;
        request->appParam = PARTY_REQUEST(PARTY_ACTION_MESSAGE, slot, Global10130_Text_CGearPartyNoMedicine);
        break;
    case MENU_SWITCH:
        CGearParty_StartChoosing(party, PARTY_STATE_SWITCH);
        return FALSE;
    case MENU_RECALL:
        // Following off, as SELECT turns it off; FOLLOW, this Pokémon follows (on, if it was off), the follower's
        // update taking either (paperwhite2/following_field.h)
        PaperWhite2_FollowingRequestRecall();
        CGearParty_CloseMenu(party);
        return FALSE;
    case MENU_FOLLOW:
        PaperWhite2_FollowingRequestFollow(party->context->gameData, slot);
        CGearParty_CloseMenu(party);
        return FALSE;
    case MENU_FIELD_MOVES:
        party->menuReturn = MENU_FIELD_MOVES;
        party->state = PARTY_STATE_MOVES_MENU;
        CGearParty_ShowMenu(party);
        return FALSE;
    case MENU_ITEM:
    case MENU_MAIL:
        party->menuReturn = entry->action;
        party->state = PARTY_STATE_ITEM_MENU;
        CGearParty_ShowMenu(party);
        return FALSE;
    case MENU_BACK:
        party->state = PARTY_STATE_MENU;
        CGearParty_ShowMenu(party);
        return FALSE;
    case MENU_GIVE:
    case MENU_TAKE:
    case MENU_READ:
        // PARTY_ACTION_GIVE, _TAKE and _READ, in the buttons' order
        request->appId = CGEAR_REQUEST_PARTY;
        request->appParam = PARTY_REQUEST(PARTY_ACTION_GIVE + entry->action - MENU_GIVE, slot, 0);
        break;
    case MENU_MOVE: {
        u32 kind = CGearParty_GetMoveKind(entry->move);

        if (kind == FIELD_MOVE_KIND_MILK_DRINK || kind == FIELD_MOVE_KIND_SOFTBOILED) {
            // As the party screen: the Pokémon to share HP with is chosen next
            if (CGearParty_CheckShare(party, request)) {
                CGearParty_StartChoosing(party, PARTY_STATE_SHARE);
                return FALSE;
            }
            break;
        }
        request->appId = CGEAR_REQUEST_PARTY;
        request->appParam = PARTY_REQUEST(PARTY_ACTION_MOVE, slot, kind);
        break;
    }
    }
    CGearParty_CloseMenu(party);
    return TRUE;
}

// As the party screen's switch: the two Pokémon swap places, their held items with them, and the slots show it in the
// next update; with a new lead the follower switches to it
static void CGearParty_Swap(CGearParty *party, u32 slot, u32 other) {
    PokeParty_SwapPkms(party->party, slot, other, party->context->heapId);
    // Paper White 2: each level kept goes with its Pokémon, so the check that shows the swap works out neither again
    // (2026-12-08)
    CGearParty_SwapHalfwords(&party->levels[slot], &party->levels[other], sizeof(CGearPartyLevel) / sizeof(u16));
    GFL_SndSEPlay(SEQ_SE_SYS_03);
    party->refreshWait = REFRESH_FRAMES;
    // A new lead: the follower is recalled and the new lead's sent out
    if (slot == 0 || other == 0) {
        PaperWhite2_FollowingRequestLead();
    }
}

// The second Pokémon of a switch or of sharing HP touched (or the first again, which ends it)
static BOOL CGearParty_Choose(CGearParty *party, int touched, CGearPageRequest *request) {
    u32 slot = party->selected;
    u32 state = party->state;

    CGearParty_Hover(party, SLOT_COUNT);
    CGearParty_CloseMenu(party);
    if (touched == (int)slot || touched == TOUCH_RECT_NONE) {
        GFL_SndSEPlay(SEQ_SE_CANCEL1);
        return FALSE;
    }
    if (state == PARTY_STATE_SHARE) {
        request->appId = CGEAR_REQUEST_PARTY;
        request->appParam = PARTY_REQUEST(PARTY_ACTION_SHARE, slot, touched);
        return TRUE;
    }
    CGearParty_Swap(party, slot, touched);
    return FALSE;
}

// The menu and the choosing of a second Pokémon: TRUE with a request for the field
static BOOL CGearParty_UpdateMenu(CGearParty *party, CGearPageRequest *request) {
    CGearPartyMenu *menu = &party->menu;
    u32 keys = GCTX_HIDGetPressedKeys();
    int touched;

    if (party->state != PARTY_STATE_SWITCH && party->state != PARTY_STATE_SHARE) {
        // The selected icon bounces, as on the party screen
        CGearParty_PlaceIcon(party, party->selected, TRUE);
    }
    if (party->pressed != MENU_BUTTON_MAX) {
        if (--party->pressWait != 0) {
            return FALSE;
        }
        touched = party->pressed;
        party->pressed = MENU_BUTTON_MAX;
        return CGearParty_DoButton(party, &menu->buttons[touched], request);
    }
    if (party->state == PARTY_STATE_SWITCH || party->state == PARTY_STATE_SHARE) {
        touched = CGearParty_GetTouchedSlot(party);
        // Focused, the D-pad moves the cursor and A chooses its Pokémon
        if (party->focused) {
            CGearParty_MoveHover(party);
            if ((keys & PAD_BUTTON_A) && party->hovered < SLOT_COUNT) {
                touched = party->hovered;
            }
        }
        if (touched != TOUCH_RECT_NONE || GFL_HIDIsTouchPressed() || (keys & PAD_BUTTON_B)) {
            party->context->keysTaken = TRUE;
            return CGearParty_Choose(party, touched, request);
        }
        return FALSE;
    }
    // L and R: the menu of the Pokémon after or before, in the party's order (the column moves with it)
    if ((keys & (PAD_BUTTON_L | PAD_BUTTON_R)) && party->count > 1) {
        GFL_SndSEPlay(SEQ_SE_SELECT1);
        CGearParty_Select(party, (party->selected + (keys & PAD_BUTTON_R ? 1 : party->count - 1)) % party->count);
        return FALSE;
    }
    if (keys & PAD_BUTTON_B) {
        party->context->keysTaken = TRUE;
        // B: back to the Pokémon's menu from its field moves' or item's, else the selection ends
        GFL_SndSEPlay(SEQ_SE_CANCEL1);
        if (party->state != PARTY_STATE_MENU) {
            party->state = PARTY_STATE_MENU;
            CGearParty_ShowMenu(party);
        } else {
            CGearParty_CloseMenu(party);
        }
        return FALSE;
    }
    touched = CGearParty_GetTouchedButton(menu);
    // Focused, up and down move the highlight and A presses it
    if (party->focused) {
        int dir = PaperWhite2_CGearFocus_GetDirection();

        if ((dir == DIR_UP && party->highlight > 0) || (dir == DIR_DOWN && party->highlight + 1 < menu->count)) {
            GFL_SndSEPlay(SEQ_SE_SELECT1);
            CGearParty_SetHighlight(party, party->highlight + (dir == DIR_UP ? -1 : 1));
        }
        if (keys & PAD_BUTTON_A) {
            touched = party->highlight;
        }
    }
    if (touched == MENU_BUTTON_MAX) {
        // Beside the buttons: another Pokémon is selected, or the selected one or anything else ends the selection
        touched = CGearParty_GetTouchedSlot(party);
        if (touched == TOUCH_RECT_NONE || touched == party->selected) {
            GFL_SndSEPlay(SEQ_SE_CANCEL1);
            CGearParty_CloseMenu(party);
        } else {
            GFL_SndSEPlay(SEQ_SE_SELECT1);
            CGearParty_Select(party, touched);
        }
    } else if (touched >= 0) {
        GFL_SndSEPlay(SEQ_SE_DECIDE1);
        if (touched != party->highlight) {
            CGearParty_SetHighlight(party, touched);
        }
        party->pressed = touched;
        party->pressWait = MENU_PRESS_FRAMES;
    }
    return FALSE;
}

// A dragged slot's icon with its art centred at x, y and its BG priority, its item mark with it
static void CGearParty_PutDraggedIcon(CGearParty *party, u32 slot, int x, int y, u32 bgPriority) {
    ClActorPos pos;

    pos.x = x - CGEAR_ICON_SIZE / 2 + CGEAR_ICON_OBJ_LEFT;
    pos.y = y - CGEAR_ICON_SIZE / 2 + CGEAR_ICON_OBJ_TOP;
    ClActor_SetSurfacePos(party->icons[slot], &pos, CLACT_SURFACE_SUB);
    ClActor_SetBgPriority(party->icons[slot], bgPriority);
    pos.x += ITEM_MARK_X;
    pos.y += ITEM_MARK_Y;
    ClActor_SetSurfacePos(party->itemMarks[slot], &pos, CLACT_SURFACE_SUB);
    ClActor_SetBgPriority(party->itemMarks[slot], bgPriority);
}

// Ends a press on a Pokémon (released, swap, or ended by an event or the X focus); a drag's slots, text and icon go
// back as they were, and over another Pokémon the two swap. A press ended before it is a drag or a tap unselects its
// slot (a tap's selection is the caller's)
static void CGearParty_EndDrag(CGearParty *party, BOOL swap) {
    u32 from = party->dragFrom;
    u32 over = party->dragOver;

    if (from >= SLOT_COUNT) {
        return;
    }
    if (!party->dragging && !swap && from != party->hovered) {
        CGearParty_SetSlotSelected(from, FALSE);
    }
    if (party->dragging) {
        CGearParty_SetSlotSelected(from, FALSE);
        CGearParty_ShowSlotText(party, from, TRUE);
        CGearScreens_Queue(CGEAR_BG_ART);
        CGearScreens_Queue(CGEAR_BG_BEZEL);
        if (over < SLOT_COUNT) {
            CGearParty_SetFrameRow(over, CGEAR_PAGE_ROW_PANELS);
        }
        CGearParty_PutDraggedIcon(party, from, sSlotX[from] + ICON_CENTER_X, sSlotY[from] + ICON_CENTER_Y,
                                  ICON_BG_PRIORITY);
        if (swap && over < SLOT_COUNT) {
            CGearParty_Swap(party, from, over);
        } else if (swap) {
            GFL_SndSEPlay(SEQ_SE_CANCEL1);
        }
    }
    party->dragFrom = SLOT_COUNT;
    party->dragOver = SLOT_COUNT;
    party->dragging = FALSE;
}

// A touch on the slots, focused or not: a tap selects the Pokémon and opens its menu when it is released; a press that
// moves DRAG_DISTANCE pixels drags it (its slot in the bright flash look, the slot under the stylus pulsing, its icon
// and item mark under the stylus), and released over another Pokémon the two swap places, as SWITCH does; anywhere
// else it ends. Focused, the press takes the cursor away (the selected look's row is the press's), and a drag gives it
// back on the dragged Pokémon where it landed; a tap's menu takes it, and its close hovers the Pokémon
static void CGearParty_UpdateDrag(CGearParty *party, int touched) {
    u32 x, y;
    int over;
    u32 landed;
    BOOL dragged;

    if (touched != TOUCH_RECT_NONE) {
        // The slot in the bright flash look at once (CGearParty_VBlank), before a tap or a drag is known
        CGearParty_Hover(party, SLOT_COUNT);
        GFL_HIDGetTouchPressedPoint(&x, &y);
        party->dragFrom = touched;
        party->dragX = x;
        party->dragY = y;
        CGearParty_SetSlotSelected(touched, TRUE);
        return;
    }
    if (party->dragFrom >= SLOT_COUNT) {
        return;
    }
    if (!GFL_HIDGetTouchHeldPoint(&x, &y)) {
        // Released: a tap's Pokémon selected, a drag dropped
        dragged = party->dragging;
        landed = party->dragOver < SLOT_COUNT ? party->dragOver : party->dragFrom;
        if (!dragged) {
            // The selection's flash goes on from its peak, which the press showed
            GFL_SndSEPlay(SEQ_SE_SELECT1);
            CGearParty_Select(party, party->dragFrom);
            party->bounceStart = OS_GetVBlankCount() - FLASH_PEAK;
        }
        CGearParty_EndDrag(party, TRUE);
        if (dragged && party->focused) {
            CGearParty_Hover(party, landed);
        }
        return;
    }
    if (!party->dragging) {
        if ((x > party->dragX ? x - party->dragX : party->dragX - x) +
                (y > party->dragY ? y - party->dragY : party->dragY - y) <
            DRAG_DISTANCE) {
            return;
        }
        party->dragging = TRUE;
        party->bounceStart = OS_GetVBlankCount();
        CGearParty_ShowSlotText(party, party->dragFrom, FALSE);
        CGearScreens_Queue(CGEAR_BG_ART);
        CGearScreens_Queue(CGEAR_BG_BEZEL);
    }
    over = CGearParty_GetSlotAt(party, x, y);
    if (over == party->dragFrom || over == TOUCH_RECT_NONE) {
        over = SLOT_COUNT;
    }
    if (over != party->dragOver) {
        if (party->dragOver < SLOT_COUNT) {
            CGearParty_SetFrameRow(party->dragOver, CGEAR_PAGE_ROW_PANELS);
        }
        if (over < SLOT_COUNT) {
            CGearParty_SetFrameRow(over, DRAG_TARGET_ROW);
        }
        party->dragOver = over;
    }
    CGearParty_PutDraggedIcon(party, party->dragFrom, x, y, DRAGGED_ICON_BG_PRIORITY);
}

BOOL CGearParty_Update(CGearParty *party, BOOL active, CGearPageRequest *request) {
    int touched;
    u32 i;

    for (i = 0; i < party->count; i++) {
        if (party->reloads & 1 << i) {
            CGearParty_LoadIcon(party, i, PokeParty_GetPkm(party->party, i));
        }
    }
    party->reloads = 0;
    if (party->nextIcon < party->count) {
        CGearParty_LoadIcon(party, party->nextIcon, PokeParty_GetPkm(party->party, party->nextIcon));
        party->nextIcon++;
    }
    if (party->nextDraw < party->count) {
        CGearParty_DrawSlot(party, party->nextDraw, PokeParty_GetPkm(party->party, party->nextDraw), FALSE);
        party->nextDraw++;
        CGearScreens_Queue(CGEAR_BG_ART);
        CGearScreens_Queue(CGEAR_BG_BEZEL);
        return FALSE;
    }
    // Paper White 2: the menu's piece and texts once the page's colours are in, then the Pokémon's menu's labels one
    // an update while no menu is open (each a read of its text; 2026-12-08)
    if (party->menu.piece == NULL && party->fadedRowsMade) {
        CGearParty_LoadMenu(party);
    } else if (party->menu.piece != NULL && !party->menu.open && party->menu.nextLabelText < MENU_MOVE) {
        CGearParty_GetLabel(party, party->menu.nextLabelText);
        party->menu.nextLabelText++;
    }
    if (++party->frameWait >= ICON_FRAME_TIME) {
        party->frameWait = 0;
        party->frame ^= 1;
        CGearParty_ShowFrame(party);
    }
    // Paper White 2: no slot read again once the party's size changed, until the page starts again for it
    // (CGearPages_Update; audit 2026-12-20)
    if (++party->refreshWait >= REFRESH_FRAMES && !CGearParty_HasCountChanged(party)) {
        BOOL changed = FALSE;

        party->refreshWait = 0;
        for (i = 0; i < party->count; i++) {
            PartyPkm *pkm = PokeParty_GetPkm(party->party, i);
            u16 species = party->shown[i].species;
            u8 form = party->shown[i].form;
            u32 personality = party->shown[i].personality;

            if (CGearParty_ReadSlot(party, i, pkm)) {
                if (i < party->nextIcon && (species != party->shown[i].species || form != party->shown[i].form ||
                                            personality != party->shown[i].personality)) {
                    ClActor_SetVisible(party->icons[i], FALSE);
                    ClActor_SetVisible(party->itemMarks[i], FALSE);
                    party->reloads |= 1 << i;
                }
                CGearParty_DrawSlot(party, i, pkm, TRUE);
                changed = TRUE;
            }
        }
        if (changed) {
            // The buttons stay over the slots' cells on the bezel's BG
            if (party->menu.height != 0) {
                CGearParty_ShowMenu(party);
            }
            CGearScreens_Queue(CGEAR_BG_ART);
            CGearScreens_Queue(CGEAR_BG_BEZEL);
        }
    }
    // An event (the page's own request among them) or the X focus's start or end ends a drag
    if (!active || party->context->focused != party->focused) {
        CGearParty_EndDrag(party, FALSE);
    }
    // The X focus: its end (X among them) closes the menu and the cursor goes; its start hovers the first Pokémon, or
    // highlights the open menu's first button or puts the cursor on another Pokémon
    if (party->context->focused != party->focused) {
        party->focused = party->context->focused;
        if (!party->focused) {
            if (party->state != PARTY_STATE_SLOTS) {
                CGearParty_CloseMenu(party);
            }
            CGearParty_Hover(party, SLOT_COUNT);
        } else if (party->state == PARTY_STATE_SLOTS) {
            CGearParty_Hover(party, 0);
        } else if (party->state == PARTY_STATE_SWITCH || party->state == PARTY_STATE_SHARE) {
            CGearParty_Hover(party, party->selected == 0 ? 1 : 0);
        } else {
            CGearParty_SetHighlight(party, 0);
        }
    }
    if (party->hovered < SLOT_COUNT) {
        CGearParty_PlaceIcon(party, party->hovered, TRUE);
    }
    if (!active) {
        // An event (the page's own request among them) closes the menu
        if (party->state != PARTY_STATE_SLOTS) {
            CGearParty_CloseMenu(party);
        }
        return FALSE;
    }
    if (party->state != PARTY_STATE_SLOTS) {
        return CGearParty_UpdateMenu(party, request);
    }
    // Touches the same focused or not (Paper White 2, 2026-12-07, the user's: focused, a touch opened the menu at once,
    // so a drag couldn't start)
    touched = CGearParty_GetTouchedSlot(party);
    if (!party->focused || touched != TOUCH_RECT_NONE || party->dragFrom < SLOT_COUNT) {
        CGearParty_UpdateDrag(party, touched);
        return FALSE;
    }
    // Focused, the D-pad moves the cursor and A opens its Pokémon's menu
    CGearParty_MoveHover(party);
    if ((GCTX_HIDGetPressedKeys() & PAD_BUTTON_A) && party->hovered < SLOT_COUNT) {
        GFL_SndSEPlay(SEQ_SE_SELECT1);
        CGearParty_Select(party, party->hovered);
    }
    return FALSE;
}

// ------------------------------------------------------------------------------------------------ The field's part

// A message of the party screen's, in the field's message window (SCRID_CGEAR_PARTY_MESSAGE)
static GameEvent *CGearParty_CreateMessage(GameSystem *gsys, Field *field, u32 message, u32 slot, u32 item,
                                           u32 number) {
    GameEvent *event = EventScriptCall_Create(gsys, SCRID_CGEAR_PARTY_MESSAGE, NULL, Field_GetHeapID(field));

    ScriptWork_SetParams(EventScriptCall_GetWork(event), message, slot, item, number);
    return event;
}

// TAKE, as the party screen's: the held item into the bag ("Received the ... from ..."), unless the bag has 999 of it
// or no room; Arceus's plate, Genesect's drive and Giratina's Griseous Orb taken change their forms back
static GameEvent *CGearParty_Take(GameSystem *gsys, Field *field, u32 slot) {
    GameData *gameData = GSYS_GetGameData(gsys);
    BagSave *bag = GameData_GetBag(gameData);
    PartyPkm *pkm = PokeParty_GetPkm(GameData_GetParty(gameData), slot);
    u32 item = PokeParty_GetParam(pkm, PKM_PARAM_ITEM, NULL);
    u32 species = PokeParty_GetParam(pkm, PKM_PARAM_SPECIES, NULL);

    if (item == 0) {
        return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyNotHolding, slot, 0, 0);
    }
    if (BagSave_GetItemCountByID(bag, item, HEAPID_GAMEEVENT) == 999 ||
        !BagSave_AddItem(bag, item, 1, HEAPID_GAMEEVENT)) {
        return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyBagFull, slot, 0, 0);
    }
    PokeParty_SetParam(pkm, PKM_PARAM_ITEM, 0);
    if ((species == SPECIES_ARCEUS || species == SPECIES_GENESECT || species == SPECIES_GIRATINA) &&
        PokeParty_GetParam(pkm, PKM_PARAM_FORM, NULL) != 0) {
        PokeParty_ChangeForme(pkm, 0);
        addPkmToDex(GameData_GetPokedex(gameData), pkm);
    }
    return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyReceivedFrom, slot, item, 0);
}

// A field move, as the party screen uses it: Fly opens the Town Map to fly with this Pokémon, the others start their
// event where CheckAllowHMEvent allows them, else the party screen's message
static GameEvent *CGearParty_UseMove(GameSystem *gsys, Field *field, u32 slot, u32 kind) {
    PlayerActionPossibilities action;
    HiddenEventArgs args;
    GameEvent *event;

    CalcPlayerActionPossibilities(field, &action);
    switch (CheckAllowHMEvent(kind, &action)) {
    case 0:
        if (kind == FIELD_MOVE_KIND_FLY) {
            return PaperWhite2_CGearEvent_CreateWithParam(gsys, field, FIELD_APP_TOWNMAP,
                                                          PAPERWHITE2_TOWNMAP_FLY_PARAM + slot);
        }
        HiddenEventArgs_Set(&args, slot, kind, 0);
        return CreateHMEvent(kind, &args, &action);
    case 2:
        return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyNewBadge, slot, 0, 0);
    case 3:
        event = EventScriptCall_Create(gsys, SCRID_CGEAR_PARTY_WITH_SOMEONE, NULL, Field_GetHeapID(field));
        ScriptWork_SetParams(EventScriptCall_GetWork(event), sFieldMoves[kind], 0, 0, 0);
        return event;
    case 4:
        return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyAlreadySurfing, slot, 0, 0);
    }
    return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyCantUseHere, slot, 0, 0);
}

// Milk Drink or Soft-Boiled from user to target, as the party screen shares HP: a fifth of the user's most HP, no more
// than the target lacks; not on the user itself, a fainted Pokémon or one with all its HP
static GameEvent *CGearParty_ShareHp(GameSystem *gsys, Field *field, u32 user, u32 target) {
    PokeParty *party = GameData_GetParty(GSYS_GetGameData(gsys));
    PartyPkm *giver = PokeParty_GetPkm(party, user);
    PartyPkm *pkm = PokeParty_GetPkm(party, target);
    u32 hp = PokeParty_GetParam(pkm, PKM_PARAM_HP, NULL);
    u32 maxHp = PokeParty_GetParam(pkm, PKM_PARAM_MAX_HP, NULL);
    u32 amount = PokeParty_GetParam(giver, PKM_PARAM_MAX_HP, NULL) / 5;

    if (hp == 0 || hp == maxHp) {
        return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyCantUseOnPokemon, target, 0, 0);
    }
    if (hp + amount > maxHp) {
        amount = maxHp - hp;
    }
    PokeParty_SetParam(giver, PKM_PARAM_HP, PokeParty_GetParam(giver, PKM_PARAM_HP, NULL) - amount);
    PokeParty_SetParam(pkm, PKM_PARAM_HP, hp + amount);
    GFL_SndSEPlay(SEQ_SE_RECOVERY);
    return CGearParty_CreateMessage(gsys, field, Global10130_Text_CGearPartyHpRestored, target, 0, amount);
}

GameEvent *CGearParty_CreateEvent(GameSystem *gsys, Field *field, u32 param) {
    u32 slot = PARTY_REQUEST_SLOT(param);
    u32 arg = PARTY_REQUEST_ARG(param);

    switch (PARTY_REQUEST_ACTION(param)) {
    case PARTY_ACTION_GIVE:
        return PaperWhite2_CGearEvent_CreateWithParam(gsys, field, FIELD_APP_BAG, PAPERWHITE2_BAG_GIVE_PARAM + slot);
    case PARTY_ACTION_READ:
        return PaperWhite2_CGearEvent_CreateWithParam(gsys, field, FIELD_APP_MAIL, PAPERWHITE2_MAIL_READ_PARAM + slot);
    case PARTY_ACTION_TAKE:
        return CGearParty_Take(gsys, field, slot);
    case PARTY_ACTION_MOVE:
        return CGearParty_UseMove(gsys, field, slot, arg);
    case PARTY_ACTION_SHARE:
        return CGearParty_ShareHp(gsys, field, slot, arg);
    }
    return CGearParty_CreateMessage(gsys, field, arg, slot, 0, 0);
}
