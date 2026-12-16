#include "types.h"
#include "paperwhite2/berry_flavours_config.h"
#include "paperwhite2/interact.h"
#include "paperwhite2/interact_actions.h"
#include "paperwhite2/interact_config.h"

// Paper White 2: the Pokémon interaction menu's data and the area's memory (include/paperwhite2/interact.h)

// The actors remembered at once: more than an area's Pokémon NPCs. Past it, the oldest entry is reused
#define MEMORY_COUNT 32
#define NO_ZONE 0xffff

typedef struct {
    u16 actorId;
    s8 mood;
    u8 marks;
} InteractMemory;

static const u8 sStrengths[PAPERWHITE2_BERRY_COUNT][INTERACT_FLAVOR_COUNT] = PAPERWHITE2_BERRY_FLAVOURS;
// The berries outside Cheri to Rowap, the hack's own (the Roseli Berry)
static const u16 sExtraItems[PAPERWHITE2_BERRY_EXTRA_COUNT] = PAPERWHITE2_BERRY_EXTRA_ITEMS;
static const u8 sExtraStrengths[PAPERWHITE2_BERRY_EXTRA_COUNT][INTERACT_FLAVOR_COUNT] =
    PAPERWHITE2_BERRY_EXTRA_FLAVOURS;

typedef struct {
    u16 species;
    u8 liked;
    u8 disliked;
    u16 favourite;
} SpeciesFlavours;

static const SpeciesFlavours sSpeciesFlavours[PAPERWHITE2_SPECIES_FLAVOUR_COUNT] = PAPERWHITE2_SPECIES_FLAVOURS;

static const s8 sTierMoods[] = {
    PAPERWHITE2_INTERACT_MOOD_FAVOURITE, PAPERWHITE2_INTERACT_MOOD_LOVES,    PAPERWHITE2_INTERACT_MOOD_LIKES,
    PAPERWHITE2_INTERACT_MOOD_NEUTRAL,   PAPERWHITE2_INTERACT_MOOD_DISLIKES, PAPERWHITE2_INTERACT_MOOD_HATES,
};

static InteractMemory sMemory[MEMORY_COUNT];
static u32 sMemoryCount;
static u32 sMemoryNext;
static u16 sZone = NO_ZONE;
static u16 sLastBerry;

const u8 *PaperWhite2_Berry_GetStrengths(u32 item) {
    u32 i;

    if (item >= PAPERWHITE2_BERRY_FIRST && item < PAPERWHITE2_BERRY_FIRST + PAPERWHITE2_BERRY_COUNT) {
        return sStrengths[item - PAPERWHITE2_BERRY_FIRST];
    }
    for (i = 0; i < PAPERWHITE2_BERRY_EXTRA_COUNT; i++) {
        if (sExtraItems[i] == item) {
            return sExtraStrengths[i];
        }
    }
    return NULL;
}

static const SpeciesFlavours *GetSpeciesFlavours(u32 species) {
    u32 i;

    for (i = 0; i < PAPERWHITE2_SPECIES_FLAVOUR_COUNT; i++) {
        if (sSpeciesFlavours[i].species == species) {
            return &sSpeciesFlavours[i];
        }
    }
    return NULL;
}

u32 PaperWhite2_Interact_BerryReaction(u32 species, u32 item, s32 *score) {
    const SpeciesFlavours *flavours = GetSpeciesFlavours(species);
    const u8 *strengths = PaperWhite2_Berry_GetStrengths(item);
    u32 i;

    *score = 0;
    if (flavours == NULL || strengths == NULL) {
        return INTERACT_REACTION_NEUTRAL;
    }
    for (i = 0; i < INTERACT_FLAVOR_COUNT; i++) {
        if (flavours->liked & (1 << i)) {
            *score += strengths[i];
        }
        if (flavours->disliked & (1 << i)) {
            *score -= strengths[i];
        }
    }
    if (flavours->favourite != 0 && flavours->favourite == item) {
        return INTERACT_REACTION_FAVOURITE;
    }
    if (*score >= PAPERWHITE2_INTERACT_TIER_LOVES) {
        return INTERACT_REACTION_LOVES;
    }
    if (*score >= PAPERWHITE2_INTERACT_TIER_LIKES) {
        return INTERACT_REACTION_LIKES;
    }
    if (*score <= PAPERWHITE2_INTERACT_TIER_HATES) {
        return INTERACT_REACTION_HATES;
    }
    if (*score <= PAPERWHITE2_INTERACT_TIER_DISLIKES) {
        return INTERACT_REACTION_DISLIKES;
    }
    return INTERACT_REACTION_NEUTRAL;
}

s32 PaperWhite2_Interact_TierMood(u32 tier) {
    return tier < NELEMS(sTierMoods) ? sTierMoods[tier] : 0;
}

void PaperWhite2_Interact_OnZoneChange(u32 zoneId) {
    if (zoneId == sZone) {
        return;
    }
    sZone = zoneId;
    sMemoryCount = 0;
    sMemoryNext = 0;
}

static InteractMemory *FindMemory(u32 actorId) {
    u32 i;

    for (i = 0; i < sMemoryCount; i++) {
        if (sMemory[i].actorId == actorId) {
            return &sMemory[i];
        }
    }
    return NULL;
}

// An actor's entry, made (or the oldest reused) when it has none
static InteractMemory *GetMemory(u32 actorId) {
    InteractMemory *memory = FindMemory(actorId);

    if (memory != NULL) {
        return memory;
    }
    if (sMemoryCount < MEMORY_COUNT) {
        memory = &sMemory[sMemoryCount++];
    } else {
        memory = &sMemory[sMemoryNext];
        sMemoryNext = (sMemoryNext + 1) % MEMORY_COUNT;
    }
    memory->actorId = actorId;
    memory->mood = 0;
    memory->marks = 0;
    return memory;
}

s32 PaperWhite2_Interact_GetMood(u32 actorId) {
    InteractMemory *memory = FindMemory(actorId);

    return memory != NULL ? memory->mood : 0;
}

s32 PaperWhite2_Interact_AddMood(u32 actorId, s32 amount) {
    InteractMemory *memory = GetMemory(actorId);
    s32 mood = memory->mood + amount;

    if (mood < PAPERWHITE2_INTERACT_MOOD_LEAST) {
        mood = PAPERWHITE2_INTERACT_MOOD_LEAST;
    } else if (mood > PAPERWHITE2_INTERACT_MOOD_MOST) {
        mood = PAPERWHITE2_INTERACT_MOOD_MOST;
    }
    memory->mood = mood;
    return mood;
}

u32 PaperWhite2_Interact_GetMarks(u32 actorId) {
    InteractMemory *memory = FindMemory(actorId);

    return memory != NULL ? memory->marks : 0;
}

void PaperWhite2_Interact_SetMarks(u32 actorId, u32 marks) {
    GetMemory(actorId)->marks = marks;
}

BOOL PaperWhite2_Interact_IsGone(u32 zoneId, u32 actorId) {
    InteractMemory *memory;

    if (zoneId != sZone) {
        return FALSE;
    }
    memory = FindMemory(actorId);
    return memory != NULL && (memory->marks & INTERACT_MARK_GONE);
}

u32 PaperWhite2_Interact_GetLastBerry(void) {
    return sLastBerry;
}

void PaperWhite2_Interact_SetLastBerry(u32 item) {
    sLastBerry = item;
}
