#ifndef POKEBW2_PAPERWHITE2_PARTY_RESTORE_H
#define POKEBW2_PAPERWHITE2_PARTY_RESTORE_H

#include "types.h"
#include "gfl/heap.h"
#include "struct_decls.h"

// Paper White 2: RESTORE, the C-Gear Party menu's button that heals a Pokémon with the bag's medicine
// (src/paperwhite2/ov012/paperwhite2_party_restore.c, docs/paperwhite2/items.md, "RESTORE"). In overlay 12, which
// stays loaded under the field's apps, so the party screen offers it too (src/ov165/plist_sys.c).

// The party screen's menu item, after the hack's field moves' (paperwhite2/pokelist_field_moves.h)
#define POKELIST_MENU_RESTORE 34

// Whether RESTORE has anything to do: a Pokémon, not an egg, below its most HP (fainted too) or with a status condition
BOOL PaperWhite2_PartyRestore_IsNeeded(PartyPkm *pkm);

// Heals the Pokémon with the bag's medicine, chosen and used one at a time as the party screen uses each (its HP and
// status condition only): a fainted one's Revive (Max Revive only without one), the medicine that covers the HP it
// lacks with the least (else the most it can, again until it is full), the medicine for its status condition. Only
// items with no other effect (no friendship, EVs, PP or stats: the herbs and Sweet Heart are left out), medicines
// before berries, and none that are in the Free Space. TRUE if any item was used
BOOL PaperWhite2_PartyRestore_Use(PartyPkm *pkm, BagSave *bag, HeapID heapId);

#endif // POKEBW2_PAPERWHITE2_PARTY_RESTORE_H
