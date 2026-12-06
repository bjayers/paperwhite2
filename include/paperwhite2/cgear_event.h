#ifndef PAPERWHITE2_CGEAR_EVENT_H
#define PAPERWHITE2_CGEAR_EVENT_H

#include "types.h"
#include "struct_decls.h"

// Paper White 2: what the C-Gear's markers open (src/ov079/c_gear_sw.c), each one of the field's apps
// (FIELD_PROC_LINK_LIST) as the Y button's shortcuts open them, in src/paperwhite2/ov012/paperwhite2_cgear_event.c

// Whether the player can open the app now: the Pokédex (and a species' page) once it is had, the party (and a
// summary) once there is a Pokémon, the bag but in the Black Tower and White Treehollow, the Medal Box once it is
// had, the map with the Town Map, saving where the field menu has Save, and the trainer card and the options always
BOOL PaperWhite2_CGearEvent_CanOpen(GameSystem *gsys, s32 appId);
// Opens the app and then does what it chose, as the field menu does: a field move, an item's event, or the field
GameEvent *PaperWhite2_CGearEvent_Create(GameSystem *gsys, Field *field, s32 appId);
// The same with the app's param (FieldAppCallInput's appParam): the C-Gear's pages open a party Pokémon's summary
// and a species' Pokédex page
GameEvent *PaperWhite2_CGearEvent_CreateWithParam(GameSystem *gsys, Field *field, s32 appId, s32 appParam);

// The C-Gear's Repel messages (res/field/scripts/global_10130.s): the player used the item 0x8000, and a Repel's
// effect still lasting
#define SCRID_CGEAR_REPEL_USED 10146
#define SCRID_CGEAR_REPEL_LINGERS 10147
// The C-Gear's Party page's messages (the same file): one of Global10130_Text_CGearParty* with a party slot, an item
// and a number (ScriptWork_SetParams' four), and a field move that can't be used with someone, with the move
#define SCRID_CGEAR_PARTY_MESSAGE 10148
#define SCRID_CGEAR_PARTY_WITH_SOMEONE 10149

#endif // PAPERWHITE2_CGEAR_EVENT_H
