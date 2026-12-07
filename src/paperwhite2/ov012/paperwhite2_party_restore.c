#include "types.h"
#include "constants/bag.h"
#include "constants/pokemon.h"
#include "gfl/arc.h"
#include "gfl/heap.h"
#include "paperwhite2/party_restore.h"
#include "pml/item.h"
#include "pml/poke_party.h"
#include "save/bag.h"

// Paper White 2: RESTORE (paperwhite2/party_restore.h; docs/paperwhite2/items.md, "RESTORE"): a Pokémon healed with
// the bag's medicine, chosen one item at a time, each used as the party screen uses it (status_rcv.c's
// StatusRcv_UseItem, for an item that changes only HP and the status condition)

// The pockets searched, medicines first
static const u8 sPockets[] = { BAG_POCKET_MEDICINE, BAG_POCKET_BERRIES };
#define MEDICINE_MAX (BAG_MEDICINE_MAX + BAG_BERRIES_MAX)
// Each status condition's (PKM_PARAM_STATUS: constants/battle.h's CONDITION_NONE to CONDITION_POISON) cure among a
// medicine's cures, a bit each from ITEM_PARAM_SLEEP_HEAL (bit 0) to ITEM_PARAM_PARALYSIS_HEAL (bit 4), as
// StatusRcv_CanUseItem pairs them
static const u8 sStatusCures[] = { 0, 1 << 4, 1 << 0, 1 << 3, 1 << 2, 1 << 1 };
// A medicine's HP (ITEM_PARAM_HP_RESTORE_AMOUNT) that is a share of the most HP: all, half or a quarter
#define HP_AMOUNT_ALL 255
#define HP_AMOUNT_HALF 254
#define HP_AMOUNT_QUARTER 253
// The choice's order: a berry after every medicine, then (for HP) a medicine that doesn't cover the HP lacking after
// every one that does, or (for a status condition) one that cures more than it after those for it alone; then the
// least HP that covers (or the most that doesn't), then the price
#define KEY_BERRY (1u << 31)
#define KEY_SECOND (1u << 30)
#define KEY_AMOUNT_SHIFT 14
#define KEY_AMOUNT_MAX 0xffff
#define KEY_PRICE_MAX ((1 << KEY_AMOUNT_SHIFT) - 1)

typedef struct {
    u16 item;
    u16 count;
    u16 price;
    u8 berry;
    // The status conditions it cures (the bits above), and its HP (a revive's too)
    u8 cures;
    u8 amount;
    u8 revive;
} RestoreMedicine;

BOOL PaperWhite2_PartyRestore_IsNeeded(PartyPkm *pkm) {
    return !PokeParty_GetParam(pkm, PKM_PARAM_IS_EGG, NULL) &&
           (PokeParty_GetParam(pkm, PKM_PARAM_HP, NULL) < PokeParty_GetParam(pkm, PKM_PARAM_MAX_HP, NULL) ||
            PokeParty_GetParam(pkm, PKM_PARAM_STATUS, NULL) != 0);
}

// Whether an item used on a Pokémon does more than heal its HP, revive it or cure its status condition: guards, levels,
// evolution, stat stages, PP, EVs or friendship (the herbs, Sweet Heart, Rare Candy)
static BOOL PartyRestore_HasOtherEffects(ItemData *data) {
    u32 param;

    for (param = ITEM_PARAM_GUARD_SPEC; param <= ITEM_PARAM_FRIENDSHIP_3; param++) {
        if (param != ITEM_PARAM_REVIVE && param != ITEM_PARAM_HP_RESTORE && param != ITEM_PARAM_HP_RESTORE_AMOUNT &&
            PML_ItemGetParam(data, param) != 0) {
            return TRUE;
        }
    }
    return FALSE;
}

// The bag's medicines and berries RESTORE may use, outside the Free Space; their number
static u32 PartyRestore_Collect(BagSave *bag, RestoreMedicine *list, HeapID heapId) {
    ArcTool *arc = PML_ItemArcHandleCreate(heapId);
    u32 count = 0;
    u32 pocket, slot, max, param;

    for (pocket = 0; pocket < NELEMS(sPockets); pocket++) {
        BagItem *items = BagSave_GetPocketItems(bag, sPockets[pocket], &max);

        for (slot = 0; slot < max; slot++) {
            RestoreMedicine *entry = &list[count];
            ItemData *data;

            if (items[slot].item == 0 || items[slot].count == 0 || BagSave_IsItemFreeSpaceBit(bag, items[slot].item)) {
                continue;
            }
            data = PML_ItemArcHandleReadFile(arc, items[slot].item, heapId);
            if (PML_ItemGetParam(data, ITEM_PARAM_WORK_TYPE) == ITEM_WORK_PARAMS &&
                !PartyRestore_HasOtherEffects(data)) {
                entry->item = items[slot].item;
                entry->count = items[slot].count;
                entry->price = PML_ItemGetParam(data, ITEM_PARAM_PRICE);
                entry->berry = sPockets[pocket] == BAG_POCKET_BERRIES;
                entry->cures = 0;
                for (param = ITEM_PARAM_SLEEP_HEAL; param <= ITEM_PARAM_PARALYSIS_HEAL; param++) {
                    if (PML_ItemGetParam(data, param) != 0) {
                        entry->cures |= 1 << (param - ITEM_PARAM_SLEEP_HEAL);
                    }
                }
                entry->revive = PML_ItemGetParam(data, ITEM_PARAM_REVIVE);
                entry->amount = 0;
                if (entry->revive || PML_ItemGetParam(data, ITEM_PARAM_HP_RESTORE)) {
                    entry->amount = PML_ItemGetParam(data, ITEM_PARAM_HP_RESTORE_AMOUNT);
                }
                if (entry->cures != 0 || entry->amount != 0) {
                    count++;
                }
            }
            GFL_HeapFree(data);
        }
    }
    GFL_ArcToolFree(arc);
    return count;
}

// The HP a medicine gives back to a Pokémon of maxHp, as StatusRcv_RestoreHp counts it
static u32 PartyRestore_GetAmount(const RestoreMedicine *entry, u32 maxHp) {
    if (entry->amount == 0) {
        return 0;
    }
    if (maxHp == 1) {
        return 1;
    }
    switch (entry->amount) {
    case HP_AMOUNT_ALL:
        return maxHp;
    case HP_AMOUNT_HALF:
        return maxHp / 2;
    case HP_AMOUNT_QUARTER:
        return maxHp / 4;
    }
    return entry->amount;
}

// The medicine to use next, NULL for none: with cure (a status condition's bit) the one for it, else for a fainted
// Pokémon the revive that gives back the least, else for one lacking HP the one that covers it with the least, or the
// most there is
static RestoreMedicine *PartyRestore_Choose(RestoreMedicine *list, u32 count, u32 hp, u32 maxHp, u32 cure) {
    RestoreMedicine *best = NULL;
    u32 bestKey = 0xffffffff;
    u32 i;

    for (i = 0; i < count; i++) {
        RestoreMedicine *entry = &list[i];
        u32 amount = PartyRestore_GetAmount(entry, maxHp);
        u32 key;

        if (entry->count == 0) {
            continue;
        }
        if (cure != 0) {
            if (!(entry->cures & cure) || entry->amount != 0) {
                continue;
            }
            key = entry->cures != cure ? KEY_SECOND : 0;
        } else if (hp == 0) {
            if (!entry->revive) {
                continue;
            }
            key = amount << KEY_AMOUNT_SHIFT;
        } else {
            if (entry->revive || amount == 0) {
                continue;
            }
            key = amount >= maxHp - hp ? amount << KEY_AMOUNT_SHIFT
                                       : KEY_SECOND | (KEY_AMOUNT_MAX - amount) << KEY_AMOUNT_SHIFT;
        }
        key |= (entry->berry ? KEY_BERRY : 0) | (entry->price < KEY_PRICE_MAX ? entry->price : KEY_PRICE_MAX);
        if (key < bestKey) {
            bestKey = key;
            best = entry;
        }
    }
    return best;
}

BOOL PaperWhite2_PartyRestore_Use(PartyPkm *pkm, BagSave *bag, HeapID heapId) {
    RestoreMedicine *list;
    u32 count;
    BOOL used = FALSE;

    if (!PaperWhite2_PartyRestore_IsNeeded(pkm)) {
        return FALSE;
    }
    list = GFL_HeapAllocate(heapId, sizeof(RestoreMedicine) * MEDICINE_MAX, FALSE, "paperwhite2_party_restore.c",
                            __LINE__);
    count = PartyRestore_Collect(bag, list, heapId);
    for (;;) {
        u32 hp = PokeParty_GetParam(pkm, PKM_PARAM_HP, NULL);
        u32 maxHp = PokeParty_GetParam(pkm, PKM_PARAM_MAX_HP, NULL);
        u32 status = PokeParty_GetParam(pkm, PKM_PARAM_STATUS, NULL);
        RestoreMedicine *entry = NULL;

        // Its HP first (a revive for a fainted one), then its status condition
        if (hp < maxHp) {
            entry = PartyRestore_Choose(list, count, hp, maxHp, 0);
        }
        if (entry == NULL && hp != 0 && status != 0 && status < NELEMS(sStatusCures)) {
            entry = PartyRestore_Choose(list, count, hp, maxHp, sStatusCures[status]);
        }
        if (entry == NULL) {
            break;
        }
        if (entry->amount != 0) {
            hp += PartyRestore_GetAmount(entry, maxHp);
            PokeParty_SetParam(pkm, PKM_PARAM_HP, hp < maxHp ? hp : maxHp);
        }
        // As the party screen: any cure ends the status condition
        if (entry->cures != 0) {
            PokeParty_SetParam(pkm, PKM_PARAM_STATUS, 0);
        }
        BagSave_SubItem(bag, entry->item, 1, heapId);
        entry->count--;
        used = TRUE;
    }
    GFL_HeapFree(list);
    return used;
}
