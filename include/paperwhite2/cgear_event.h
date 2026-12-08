#ifndef PAPERWHITE2_CGEAR_EVENT_H
#define PAPERWHITE2_CGEAR_EVENT_H

#include "types.h"
#include "struct_decls.h"

// Paper White 2: what the C-Gear's markers open (src/ov079/c_gear_sw.c), each one of the field's apps
// (FIELD_PROC_LINK_LIST) as the Y button's shortcuts open them, in src/paperwhite2/ov012/paperwhite2_cgear_event.c

// Whether the player can open the app now: the field menu's (the Pokédex, the party, the bag, the trainer card, the
// options and saving) where the field menu has them here and now (FieldMenu_HasItem), a species' Pokédex page once the
// Pokédex is had, a summary once there is a Pokémon, the Medal Box once it is had, the map with the Town Map, and the
// Xtransceiver where its registered use would open it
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
