#include "types.h"
#include "constants/arc.h"
#include "constants/pokemon.h"
#include "gfl/arc.h"
#include "gfl/arc_util.h"
#include "gfl/heap.h"
#include "pml/personal.h"
#include "pml/poke_party.h"

// The species' data of the personal archives: this game's, and Black and White's. The file's name is the ROM's
// string; the functions' names are swan's

// Black and White's personal data
#define ARCID_PERSONAL_BW1 302

// The file of ARCID_PERSONAL that holds the regional Pokédex numbers, and the number of a species that has none
#define PERSONAL_FILE_REGIONAL_DEX 709
#define REGIONAL_DEX_NONE 999

static u16 PML_PersonalGetDatID(u16 species, u16 form);

#ifdef PAPERWHITE2
// Paper White 2: how many species' data PML_PersonalFetchBW2 keeps, and an entry: its species and form, when it was
// last used (0 for an empty one) and its data
#define PERSONAL_CACHE_ENTRIES 8

typedef struct {
    u16 species;
    u16 form;
    u32 age;
    PersonalData data;
} PersonalCacheEntry;
#endif

// The archives: this game's, then Black and White's
static ArcTool *g_PMLPersonalArcBW2[2];

void PML_PersonalArcInit(HeapID heapId) {
    if (g_PMLPersonalArcBW2[0] == NULL) {
        g_PMLPersonalArcBW2[0] = GFL_ArcSysCreateFileHandle(ARCID_PERSONAL, heapId);
        g_PMLPersonalArcBW2[1] = GFL_ArcSysCreateFileHandle(ARCID_PERSONAL_BW1, heapId);
    }
}

#ifdef PAPERWHITE2
// Paper White 2: the species' data last read kept, so that a species read again isn't read from the card (four reads:
// its form's file, then the file's offset and data). A wanderer's spawn (EventWildBattleCall_PickWanderer) reads the
// lead's and each candidate's, by turns, which missed PML_PersonalLoadBW2's single entry each time. The archive doesn't
// change while the game runs, so an entry is the same as a read; the copy goes to the caller's buffer, which it may
// change or free as before
static PersonalCacheEntry sPersonalCache[PERSONAL_CACHE_ENTRIES];
static u32 sPersonalCacheAge;
#endif

void PML_PersonalFetchBW2(u16 species, u16 form, PersonalData *dest) {
#ifdef PAPERWHITE2
    PersonalCacheEntry *entry = &sPersonalCache[0];
    u32 i;

    for (i = 0; i < PERSONAL_CACHE_ENTRIES; i++) {
        if (sPersonalCache[i].age != 0 && sPersonalCache[i].species == species && sPersonalCache[i].form == form) {
            sPersonalCache[i].age = ++sPersonalCacheAge;
            *dest = sPersonalCache[i].data;
            return;
        }
        // (an empty entry, or else the one used longest ago)
        if (sPersonalCache[i].age < entry->age) {
            entry = &sPersonalCache[i];
        }
    }
#endif
    {
        u16 file = PML_PersonalGetDatID(species, form);

        GFL_ArcToolSeek(g_PMLPersonalArcBW2[0], GFL_ArcToolGetDataOfs(g_PMLPersonalArcBW2[0], file));
        GFL_ArcToolReadRaw(g_PMLPersonalArcBW2[0], sizeof(PersonalData), dest);
    }
#ifdef PAPERWHITE2
    entry->species = species;
    entry->form = form;
    entry->age = ++sPersonalCacheAge;
    entry->data = *dest;
#endif
}

void PML_LearnsetLvUpLoad(u16 species, u16 form, LearnsetEntry *dest) {
    GFL_ArcSysRead(dest, ARCID_LEARNSETS, PML_PersonalGetDatID(species, form));
}

PersonalData *PML_PersonalLoad(u16 species, u16 form, HeapID heapId) {
    PersonalData *personal = GFL_HeapAllocate(heapId, sizeof(PersonalData), FALSE, "poke_personal.c", 124);

    PML_PersonalFetchBW2(species, form, personal);
    return personal;
}

void PML_PersonalFree(PersonalData *personal) {
    GFL_HeapFree(personal);
}

u32 PML_PersonalGetParam(PersonalData *data, u32 param) {
    switch (param) {
    case PERSONAL_BASE_HP:
        return data->hp;
    case PERSONAL_BASE_ATTACK:
        return data->attack;
    case PERSONAL_BASE_DEFENSE:
        return data->defense;
    case PERSONAL_BASE_SPEED:
        return data->speed;
    case PERSONAL_BASE_SP_ATTACK:
        return data->spAttack;
    case PERSONAL_BASE_SP_DEFENSE:
        return data->spDefense;
    case PERSONAL_TYPE_1:
        return data->type1;
    case PERSONAL_TYPE_2:
        return data->type2;
    case PERSONAL_CATCH_RATE:
        return data->catchRate;
    case PERSONAL_BASE_EXP:
        return data->baseExp;
    case PERSONAL_EV_HP:
        return data->evHP;
    case PERSONAL_EV_ATTACK:
        return data->evAttack;
    case PERSONAL_EV_DEFENSE:
        return data->evDefense;
    case PERSONAL_EV_SPEED:
        return data->evSpeed;
    case PERSONAL_EV_SP_ATTACK:
        return data->evSpAttack;
    case PERSONAL_EV_SP_DEFENSE:
        return data->evSpDefense;
    case PERSONAL_NO_BOUNCE:
        return data->noBounce;
    case PERSONAL_ITEM_1:
        return data->items[0];
    case PERSONAL_ITEM_2:
        return data->items[1];
    case PERSONAL_ITEM_3:
        return data->items[2];
    case PERSONAL_SEX_RATIO:
        return data->sexRatio;
    case PERSONAL_HATCH_CYCLES:
        return data->hatchCycles;
    case PERSONAL_FRIENDSHIP:
        return data->friendship;
    case PERSONAL_GROWTH_RATE:
        return data->growthRate;
    case PERSONAL_EGG_GROUP_1:
        return data->eggGroup1;
    case PERSONAL_EGG_GROUP_2:
        return data->eggGroup2;
    case PERSONAL_ABILITY_1:
        return data->abilities[0];
    case PERSONAL_ABILITY_2:
        return data->abilities[1];
    case PERSONAL_ABILITY_HIDDEN:
        return data->abilities[2];
    case PERSONAL_FLEE_RATE:
        return data->fleeRate;
    case PERSONAL_FORM_FILE:
        return data->formFile;
    case PERSONAL_FORM_SPRITE_OFFSET:
        return data->formSpriteOffset;
    case PERSONAL_FORM_COUNT:
        return data->formCount;
    case PERSONAL_COLOR:
        return data->color;
    case PERSONAL_NO_FLIP:
        return data->noFlip;
    case PERSONAL_PALETTE_FORMS:
        return data->paletteForms;
    case PERSONAL_STAGE:
        return data->stage;
    case PERSONAL_HEIGHT:
        return data->height;
    case PERSONAL_WEIGHT:
        return data->weight;
    case PERSONAL_MACHINES_1:
        return data->machines[0];
    case PERSONAL_MACHINES_2:
        return data->machines[1];
    case PERSONAL_MACHINES_3:
        return data->machines[2];
    case PERSONAL_MACHINES_4:
        return data->machines[3];
    case PERSONAL_TUTORS:
        return data->tutors[0];
    case PERSONAL_TUTOR_PAID_1:
        return data->tutors[1];
    case PERSONAL_TUTOR_PAID_2:
        return data->tutors[2];
    case PERSONAL_TUTOR_PAID_3:
        return data->tutors[3];
    case PERSONAL_TUTOR_PAID_4:
        return data->tutors[4];
    }
    return 0;
}

// Whether a sex ratio leaves one sex only: all male, all female, or none
BOOL isGenderlessOrSetGender(u32 genderRatio) {
    if (genderRatio == GENDER_RATIO_MALE_ONLY || genderRatio == GENDER_RATIO_FEMALE_ONLY ||
        genderRatio == GENDER_RATIO_GENDERLESS) {
        return TRUE;
    }
    return FALSE;
}

u16 *PML_PersonalLoadRegionalDexTable(HeapID heapId, u16 *count) {
    u32 size;
    u16 found = 0;
#ifdef PAPERWHITE2
    // Paper White 2: the table is the archive's last file, after the form records, which the hack's forms can add to
    // (tools/data/species_data.py), so it isn't always PERSONAL_FILE_REGIONAL_DEX
    u16 *table = GFL_ArcToolReadHeapNewLZGetLen(
        g_PMLPersonalArcBW2[0], GFL_ArcToolGetDataMax(g_PMLPersonalArcBW2[0]) - 1, FALSE, heapId, &size);
#else
    u16 *table =
        GFL_ArcToolReadHeapNewLZGetLen(g_PMLPersonalArcBW2[0], PERSONAL_FILE_REGIONAL_DEX, FALSE, heapId, &size);
#endif
    u16 entries = size / sizeof(u16);

    if (count != NULL) {
        u16 i;

        for (i = 0; i < entries; i++) {
            if (table[i] != REGIONAL_DEX_NONE) {
                found++;
            }
        }
        *count = found;
    }
    return table;
}

// The file of a species' form in the personal and learnset archives: an egg's is 0, and a form's follows the species'
static u16 PML_PersonalGetDatID(u16 species, u16 form) {
    PersonalData personal;

    if (species == SPECIES_EGG || species == SPECIES_EGG + 1) {
        return 0;
    }
    GFL_ArcToolSeek(g_PMLPersonalArcBW2[0], GFL_ArcToolGetDataOfs(g_PMLPersonalArcBW2[0], species));
    GFL_ArcToolReadRaw(g_PMLPersonalArcBW2[0], sizeof(PersonalData), &personal);
    if (personal.formFile == 0 || personal.formCount <= form || form == 0) {
        return species;
    }
    return personal.formFile + form - 1;
}

void PML_PersonalFetchBW1(u16 species, u16 form, PersonalData *dest) {
    u16 file = PML_PersonalGetDatID(species, form);

    GFL_ArcToolSeek(g_PMLPersonalArcBW2[1], GFL_ArcToolGetDataOfs(g_PMLPersonalArcBW2[1], file));
    GFL_ArcToolReadRaw(g_PMLPersonalArcBW2[1], sizeof(PersonalData), dest);
}
