#include "types.h"
#include "constants/flags.h"
#include "field/zone.h"
#include "gfl/arc.h"
#include "gfl/random.h"
#include "nitro/mi.h"
#include "paperwhite2/conditions.h"
#include "paperwhite2/encounter_chain.h"
#include "paperwhite2/encounters.h"
#include "pml/personal.h"
#include "save/encounter.h"
#include "save/event_work.h"
#include "save/save_control.h"
#include "system/game_data.h"

// Paper White 2: the wild encounters' new data, in main, where the field's table loading (overlay 12) and the
// encounters (overlay 36) both reach it. See include/paperwhite2/encounters.h

// The event flag that starts the outbreaks, the game's swarms' (enc_pokeset.c's FLAG_SWARMS)
#define FLAG_OUTBREAKS EVENT_FLAG_0x0960
// A tier's member's weight is its tier's share times this, divided among the tier's members, so a member of a tier of
// 64 keeps its weight's precision
#define WEIGHT_SCALE 1024
// The key of the day's outbreak in Conditions_Hash
#define OUTBREAK_KEY 0x0b7ea4
// No rustling spot's battle is next
#define SPOTS_NONE 0xff

static EncountersHeader sHeader;
static BOOL sHeaderRead;
static EncountersOutbreak sOutbreaks[ENCOUNTERS_OUTBREAK_MAX];
static u32 sBlock[ENCOUNTERS_BLOCK_MAX / sizeof(u32)];
static BOOL sActive;
static u16 sArea;

// The encounter being made: the build its slots came from, where the slots are, the slot picked last, whether the
// picks are a partner's and their weights, the kind of the rustling spot whose battle is next, and the field's context
// for the next encounter (PaperWhite2_Encounters_SetFieldContext)
static EncountersBuild sBuild;
static const WildEncSlot *sSlots;
static u8 sPicked;
static BOOL sPartner;
static u32 sPartnerWeights[ENCOUNTERS_SLOTS];
static u8 sSpots = SPOTS_NONE;
static ConditionContext sFieldContext;
static BOOL sFieldContextSet;
// The field's context when it last closed for an app, for the DexNav
static ConditionContext sViewContext;

static const EncountersArea *GetArea(void) {
    return (const EncountersArea *)sBlock;
}

// Each species' wanderer settings and its ways of going and coming (the species table's two halves), and whether the
// slots being made are a wanderer's
static u8 sSpeciesOverworld[ENCOUNTERS_SPECIES_MAX];
static u8 sSpeciesStyles[ENCOUNTERS_SPECIES_MAX];
static BOOL sForWanderer;
// The species with their own wanderer sprites or water cut, and how many
static EncountersSprites sSpeciesSprites[ENCOUNTERS_SPRITES_MAX];
static u16 sSpriteCount;

u8 PaperWhite2_Encounters_GetSpeciesOverworld(u16 species) {
    return sHeaderRead && species < sHeader.speciesCount ? sSpeciesOverworld[species] : 0;
}

u8 PaperWhite2_Encounters_GetSpeciesStyles(u16 species) {
    return sHeaderRead && species < sHeader.speciesCount ? sSpeciesStyles[species] : 0;
}

// A species' row of its own wanderer sprites or water cut, NULL for none
static const EncountersSprites *Encounters_FindSprites(u16 species) {
    u32 i;

    for (i = 0; i < sSpriteCount; i++) {
        if (sSpeciesSprites[i].species == species) {
            return &sSpeciesSprites[i];
        }
    }
    return NULL;
}

BOOL PaperWhite2_Encounters_GetSpeciesSprites(u16 species, u16 *sprite, u16 *flySprite) {
    const EncountersSprites *row = Encounters_FindSprites(species);

    if (row == NULL || (row->sprite == 0 && row->flySprite == 0)) {
        return FALSE;
    }
    *sprite = row->sprite;
    *flySprite = row->flySprite;
    return TRUE;
}

BOOL PaperWhite2_Encounters_GetSpeciesWaterCut(u16 species, u8 *waterCut) {
    const EncountersSprites *row = Encounters_FindSprites(species);
    u32 i;

    for (i = 0; i < 4; i++) {
        waterCut[i] = row != NULL ? row->waterCut[i] : ENCOUNTERS_WATER_CUT_DEFAULT;
    }
    return row != NULL;
}

void PaperWhite2_Encounters_SetForWanderer(BOOL forWanderer) {
    sForWanderer = forWanderer;
}

static const EncountersCandidate *GetCandidates(void) {
    return (const EncountersCandidate *)(GetArea() + 1);
}

static const ConditionTable *GetTable(void) {
    const EncountersArea *area = GetArea();

    return area->table != 0 ? (const ConditionTable *)((const u8 *)sBlock + area->table) : NULL;
}

void PaperWhite2_Encounters_Load(ArcTool *arc, u16 zoneId, u8 season, EncData *encData) {
    u32 member = GFL_ArcToolGetDataMax(arc) - 1;
    u32 fileId = GetZoneEncID(zoneId);
    EncountersIndexEntry entry;
    u32 i;

    sActive = FALSE;
    if (!sHeaderRead) {
        GFL_ArcToolReadRange(arc, member, 0, sizeof(EncountersHeader), &sHeader);
        if (sHeader.magic != ENCOUNTERS_MAGIC || sHeader.version != ENCOUNTERS_VERSION ||
            sHeader.outbreakCount > ENCOUNTERS_OUTBREAK_MAX || sHeader.tierCount > ENCOUNTERS_TIER_MAX) {
            return;
        }
        GFL_ArcToolReadRange(arc, member, sHeader.outbreaks, sHeader.outbreakCount * sizeof(EncountersOutbreak),
                             sOutbreaks);
        if (sHeader.speciesCount > ENCOUNTERS_SPECIES_MAX || sHeader.spriteCount > ENCOUNTERS_SPRITES_MAX) {
            return;
        }
        GFL_ArcToolReadRange(arc, member, sHeader.species, sHeader.speciesCount, sSpeciesOverworld);
        GFL_ArcToolReadRange(arc, member, sHeader.species + sHeader.speciesCount, sHeader.speciesCount, sSpeciesStyles);
        // (after the two halves, rounded up to 4 bytes)
        GFL_ArcToolReadRange(arc, member, (sHeader.species + 2 * sHeader.speciesCount + 3) & ~3,
                             sHeader.spriteCount * sizeof(EncountersSprites), sSpeciesSprites);
        sSpriteCount = sHeader.spriteCount;
        sHeaderRead = TRUE;
    }
    if (fileId >= sHeader.areaCount) {
        return;
    }
    GFL_ArcToolReadRange(arc, member, sHeader.index + fileId * sizeof(EncountersIndexEntry), sizeof(entry), &entry);
    if (entry.size == 0 || entry.size > sizeof(sBlock)) {
        return;
    }
    GFL_ArcToolReadRange(arc, member, entry.offset, entry.size, sBlock);
    // The area's rates for the season replace the table's, and its data counts as loaded even where the table had none
    for (i = 0; i < ENCTYPE_MAX; i++) {
        encData->userData[i] = GetArea()->rates[season][i];
    }
    encData->fishingEnable = TRUE;
    sArea = fileId;
    sActive = TRUE;
}

BOOL PaperWhite2_Encounters_IsActive(void) {
    return sActive;
}

BOOL PaperWhite2_Encounters_HasData(void) {
    return sHeaderRead;
}

static u32 Clamp(u32 level, u32 min, u32 max) {
    if (level < min) {
        return min;
    }
    if (level > max) {
        return max;
    }
    return level;
}

s32 PaperWhite2_Encounters_GetOutbreak(GameData *gameData, const ConditionContext *ctx) {
    u8 location;

    if (!sHeaderRead || sHeader.outbreakIds == 0 ||
        !EventWork_FlagGet(GameData_GetEventWork(gameData), FLAG_OUTBREAKS)) {
        return -1;
    }
    location = EncountSave_GetSwarmLocation(SaveControl_GetEncountSave(GameData_GetSaveControl(gameData)));
    return Conditions_Hash(ctx->dayNumber + OUTBREAK_KEY, location) % sHeader.outbreakIds;
}

const EncountersHeader *PaperWhite2_Encounters_GetHeader(void) {
    return sHeaderRead ? &sHeader : NULL;
}

const EncountersArea *PaperWhite2_Encounters_GetCurrentArea(void) {
    return sActive ? GetArea() : NULL;
}

u16 PaperWhite2_Encounters_GetCurrentAreaId(void) {
    return sArea;
}

const EncountersCandidate *PaperWhite2_Encounters_GetCandidate(u32 index) {
    return sActive && index < GetArea()->count ? &GetCandidates()[index] : NULL;
}

// Whether a candidate can appear now by its own methods (own) or as one the rustling spots draw from (pooled)
static BOOL IsCandidateNow(const EncountersCandidate *c, const ConditionContext *ctx, u32 level, u32 encType,
                           BOOL *pooled) {
    BOOL own = (c->methods & (1 << encType)) != 0;
    u32 appears = PaperWhite2_Encounters_GetSpeciesOverworld(c->species) & ENCOUNTERS_APPEARS_MASK;

    // A wanderer's slots leave out the species met by steps only, and a step's those met as wanderers only
    if (appears == (sForWanderer ? ENCOUNTERS_APPEARS_STEPS : ENCOUNTERS_APPEARS_OVERWORLD)) {
        return FALSE;
    }

    *pooled = encType == ENCTYPE_GRASS_SHAKING && !own && (c->methods & sHeader.rustlingFrom) != 0 &&
              (sHeader.rustlingTiers & (1 << c->tier)) != 0;
    if (!own && !*pooled) {
        return FALSE;
    }
    if (!(c->seasons & (1 << ctx->season)) || !(c->times & (1 << ctx->period))) {
        return FALSE;
    }
    if (c->weather != 0 && (ctx->weather >= 16 || !(c->weather & (1 << ctx->weather)))) {
        return FALSE;
    }
    return level >= c->minLevel;
}

// The level the candidates' gates are checked against: the party's, or where the gate would leave the method with no
// candidate at all (a party below every species' minimum, as on Route 4 or in Desert Resort 2 early on), the lowest
// minimum of those it would have, so their lowest-gated Pokémon still appear, at their own minimum level
static u32 LevelForGate(const EncountersArea *area, const EncountersCandidate *candidates, const ConditionContext *ctx,
                        u32 level, u32 encType) {
    u32 lowest = 0xff;
    BOOL pooled;
    u32 i;

    for (i = 0; i < area->count; i++) {
        const EncountersCandidate *c = &candidates[i];

        if (!IsCandidateNow(c, ctx, 0xff, encType, &pooled) || pooled || c->tier >= sHeader.tierCount) {
            continue;
        }
        if (level >= c->minLevel) {
            return level;
        }
        if (c->minLevel < lowest) {
            lowest = c->minLevel;
        }
    }
    return lowest != 0xff ? lowest : level;
}

static BOOL HasSlot(const EncountersBuild *build, u16 species, u8 form) {
    u32 i;

    for (i = 0; i < build->count; i++) {
        if (build->slots[i].species == species && build->slots[i].form == form) {
            return TRUE;
        }
    }
    return FALSE;
}

// A slot that isn't one of the area's candidates (the rustling spots' species, an outbreak's), at a fixed share of the
// weights so far, or all of them when there are none
static void AddFixedSlot(EncountersBuild *build, u32 kind, u16 species, u8 form, u32 low, u32 high, u8 minLevel,
                         u8 maxLevel, u32 share, u32 total) {
    u32 i = build->count;

    build->slots[i].species = species;
    build->slots[i].form = form;
    build->slots[i].minLevel = Clamp(low, minLevel, maxLevel);
    build->slots[i].maxLevel = Clamp(high, minLevel, maxLevel);
    build->candidate[i] = ENCOUNTERS_SLOT_SPECIAL;
    build->from[i] = kind;
    build->weights[i] = share >= 100 || total == 0 ? WEIGHT_SCALE : total * share / (100 - share);
    build->count++;
}

u8 PaperWhite2_Encounters_Build(const ConditionContext *ctx, u32 encType, u32 spots, s32 outbreak, u32 *rng,
                                EncountersBuild *build) {
    const EncountersArea *area = GetArea();
    const EncountersCandidate *candidates = GetCandidates();
    const ConditionTable *table = GetTable();
    u32 tierCounts[ENCOUNTERS_TIER_MAX];
    u32 tierSum = 0;
    u32 total = 0;
    u32 level, low, high;
    u32 pass;
    u32 i;

    build->count = 0;
    build->pool = 0;
    if (!sActive || encType >= ENCTYPE_MAX) {
        return 0;
    }
    level = sHeader.gate == ENCOUNTERS_GATE_SCALED ? ctx->scaledLevel : ctx->partyLevel;
    low = Conditions_ScaledLevelMin(ctx->scaledLevel, ctx->wildSpread);
    high = Conditions_ScaledLevelMax(ctx->scaledLevel, ctx->wildSpread);
    level = LevelForGate(area, candidates, ctx, level, encType);
    MI_CpuClear32(tierCounts, sizeof(tierCounts));
    // The candidates of the method first, then for rustling spots the area's Pokémon they draw from that aren't
    // among them yet
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < area->count && build->count < ENCOUNTERS_SLOT_MAX; i++) {
            const EncountersCandidate *c = &candidates[i];
            BOOL pooled;
            u32 at;

            if (!IsCandidateNow(c, ctx, level, encType, &pooled) || pooled != (pass == 1) ||
                c->tier >= sHeader.tierCount) {
                continue;
            }
            // Shaking grass's species comes from its fixed share
            if (encType == ENCTYPE_GRASS_SHAKING && spots == ENCOUNTERS_SPOTS_GRASS &&
                c->species == sHeader.rustlingSpecies) {
                continue;
            }
            if (pooled && HasSlot(build, c->species, c->form)) {
                continue;
            }
            if (c->rule != ENCOUNTERS_NO_RULE && (table == NULL || !Conditions_MatchRule(table, c->rule, ctx, rng))) {
                continue;
            }
            at = build->count;
            build->slots[at].species = c->species;
            build->slots[at].form = c->form;
            build->slots[at].minLevel = Clamp(low, c->minLevel, c->maxLevel);
            build->slots[at].maxLevel = Clamp(high, c->minLevel, c->maxLevel);
            build->candidate[at] = i;
            build->from[at] = pooled ? ENCOUNTERS_FROM_POOL : ENCOUNTERS_FROM_CANDIDATE;
            tierCounts[c->tier]++;
            build->count++;
        }
    }
    // Each tier present takes its share, split evenly among its Pokémon; the tiers present make the whole
    for (i = 0; i < sHeader.tierCount; i++) {
        if (tierCounts[i] != 0) {
            tierSum += sHeader.tierShares[i];
        }
    }
    for (i = 0; i < build->count; i++) {
        u32 tier = candidates[build->candidate[i]].tier;

        build->weights[i] = tierSum != 0 ? sHeader.tierShares[tier] * WEIGHT_SCALE / tierCounts[tier] : 0;
        total += build->weights[i];
    }
    build->pool = build->count;
    // Shaking grass's species takes its fixed share, or every encounter where no other Pokémon can appear
    if (encType == ENCTYPE_GRASS_SHAKING && spots == ENCOUNTERS_SPOTS_GRASS && sHeader.rustlingSpecies != 0) {
        AddFixedSlot(build, ENCOUNTERS_FROM_SPOTS, sHeader.rustlingSpecies, 0, low, high, sHeader.rustlingMin,
                     sHeader.rustlingMax, build->pool != 0 ? sHeader.spotShares[ENCOUNTERS_SPOTS_GRASS] : 100, total);
        total += build->weights[build->count - 1];
    }
    // The day's outbreak here takes its share, the rest scaled down
    for (i = 0; outbreak >= 0 && i < sHeader.outbreakCount && build->count < ENCOUNTERS_SLOTS; i++) {
        const EncountersOutbreak *o = &sOutbreaks[i];

        if (o->id != outbreak || o->area != sArea || !(o->methods & (1 << encType)) ||
            !(o->seasons & (1 << ctx->season)) || !(o->times & (1 << ctx->period)) || level < o->minLevel) {
            continue;
        }
        AddFixedSlot(build, ENCOUNTERS_FROM_OUTBREAK, o->species, o->form, low, high, o->minLevel, o->maxLevel,
                     build->count != 0 ? sHeader.outbreakShare : 100, total);
        break;
    }
    return build->count;
}

void PaperWhite2_Encounters_SaveViewContext(const ConditionContext *ctx) {
    sViewContext = *ctx;
}

const ConditionContext *PaperWhite2_Encounters_GetViewContext(void) {
    return &sViewContext;
}

void PaperWhite2_Encounters_SetFieldContext(const ConditionContext *ctx) {
    sFieldContext = *ctx;
    sFieldContextSet = TRUE;
}

// The next encounter's context: the field's, which its overlay set with the player's tile, or else the game's alone
static void GetEncounterContext(GameData *gameData, ConditionContext *ctx) {
    if (sFieldContextSet) {
        *ctx = sFieldContext;
        return;
    }
    ConditionContext_Init(ctx);
    ConditionContext_FillGame(ctx, gameData);
}

u8 PaperWhite2_Encounters_PrepareSlots(EncountManager *manager, WildEncSlot *slots) {
    u32 spots = sSpots != SPOTS_NONE ? sSpots : GetArea()->spots;
    ConditionContext ctx;
    // A chance clause rolls anew for each encounter
    u32 rng = GFL_RandomLC(0);
    u32 i;

    sSpots = SPOTS_NONE;
    GetEncounterContext(manager->gameData, &ctx);
    sFieldContextSet = FALSE;
    PaperWhite2_Encounters_Build(&ctx, manager->encType, spots,
                                 PaperWhite2_Encounters_GetOutbreak(manager->gameData, &ctx), &rng, &sBuild);
    for (i = 0; i < sBuild.count; i++) {
        slots[i] = sBuild.slots[i];
    }
    sSlots = slots;
    sPartner = FALSE;
    manager->slotFuncIndex = ENCOUNTERS_SLOT_FUNC;
    manager->slotCount = sBuild.count;
    return sBuild.count;
}

static int PickWeighted(const u32 *weights, int count) {
    u32 total = 0;
    u32 roll;
    int i;

    for (i = 0; i < count; i++) {
        total += weights[i];
    }
    if (total == 0) {
        return 0;
    }
    roll = GFL_RandomLC(total);
    for (i = 0; i < count; i++) {
        if (roll < weights[i]) {
            return i;
        }
        roll -= weights[i];
    }
    return count - 1;
}

int PaperWhite2_Encounters_PickSlot(int count) {
    return PickWeighted(sPartner ? sPartnerWeights : sBuild.weights, count);
}

void PaperWhite2_Encounters_SetupParam(const WildEncSlot *slot, WildPkmParam *param) {
    u32 chance;

    if (sSlots == NULL || slot < sSlots || slot >= sSlots + sBuild.count) {
        return;
    }
    sPicked = slot - sSlots;
    chance = sBuild.candidate[sPicked] != ENCOUNTERS_SLOT_SPECIAL
                 ? GetCandidates()[sBuild.candidate[sPicked]].hiddenAbility
                 : sHeader.hiddenAbility;
    // The data's chance is in percent; the encounter chain adds tenths of a percent for its species, when the species
    // has a hidden ability (paperwhite2/encounter_chain.h)
    chance *= 10;
    if (PML_PersonalGetParamSingle(param->species, param->form, PERSONAL_ABILITY_HIDDEN) != 0) {
        chance += PaperWhite2_EncounterChain_GetHiddenBonus(param->species);
    }
    param->hiddenAbility = GFL_RandomLC(1000) < chance;
}

u8 PaperWhite2_Encounters_GetPickedTier(void) {
    if (!sActive || sSlots == NULL || sBuild.candidate[sPicked] == ENCOUNTERS_SLOT_SPECIAL) {
        return ENCOUNTERS_TIER_NONE;
    }
    return GetCandidates()[sBuild.candidate[sPicked]].tier;
}

void PaperWhite2_Encounters_RollPartner(EncountManager *manager, u32 able) {
    const EncountersCandidate *picked;
    u32 total = 0;
    u32 roll;
    u32 i;

    if (!sActive || sSlots == NULL || manager->doubleBattle || manager->isFishing || able < 2 ||
        sBuild.candidate[sPicked] == ENCOUNTERS_SLOT_SPECIAL) {
        return;
    }
    picked = &GetCandidates()[sBuild.candidate[sPicked]];
#ifdef PAPERWHITE2_DEBUG_MENU
    // The debug menu's Triple battles: three when three can fight (two when two can), the partners from the whole
    // area, whatever the first one's battle styles
    if (EventWork_FlagGet(GameData_GetEventWork(manager->gameData), EVENT_FLAG_DEBUG_FORCE_TRIPLE)) {
        for (i = 0; i < sBuild.count; i++) {
            sPartnerWeights[i] = sBuild.weights[i];
            total += sPartnerWeights[i];
        }
        if (total != 0) {
            manager->doubleBattle = TRUE;
            manager->pokeCount = able >= 3 ? 3 : 2;
        }
        return;
    }
#endif
    roll = GFL_RandomLC(100);
    if (roll < picked->single || picked->doubleChance + picked->triple == 0) {
        return;
    }
    for (i = 0; i < sBuild.count; i++) {
        BOOL family = sBuild.candidate[i] != ENCOUNTERS_SLOT_SPECIAL &&
                      GetCandidates()[sBuild.candidate[i]].family == picked->family;

        sPartnerWeights[i] = picked->partners == ENCOUNTERS_PARTNERS_AREA || family ? sBuild.weights[i] : 0;
        total += sPartnerWeights[i];
    }
    if (total == 0) {
        return;
    }
    manager->doubleBattle = TRUE;
    // A triple past the double's chance, when three can fight
    manager->pokeCount = picked->triple != 0 && able >= 3 && roll >= picked->single + picked->doubleChance ? 3 : 2;
}

void PaperWhite2_Encounters_BeginPartner(void) {
    sPartner = TRUE;
}

void PaperWhite2_Encounters_EndPartner(void) {
    sPartner = FALSE;
}

BOOL PaperWhite2_Encounters_SpotGivesItem(GameData *gameData, u32 spots) {
    EncountersBuild build;
    ConditionContext ctx;
    u32 rng = GFL_RandomLC(0);

    sSpots = spots;
    if (!sActive) {
        return FALSE;
    }
    GetEncounterContext(gameData, &ctx);
    PaperWhite2_Encounters_Build(&ctx, ENCTYPE_GRASS_SHAKING, spots, PaperWhite2_Encounters_GetOutbreak(gameData, &ctx),
                                 &rng, &build);
    return build.pool == 0 || GFL_RandomLC(100) < sHeader.spotShares[spots];
}

void PaperWhite2_Encounters_SetSpots(u32 spots) {
    sSpots = spots;
}

u16 PaperWhite2_Encounters_OutbreakZone(GameData *gameData) {
    ConditionContext ctx;
    s32 outbreak;
    u32 i;

    if (!sHeaderRead) {
        return 0xffff;
    }
    ConditionContext_Init(&ctx);
    ConditionContext_FillWorld(&ctx, gameData);
    outbreak = PaperWhite2_Encounters_GetOutbreak(gameData, &ctx);
    for (i = 0; outbreak >= 0 && i < sHeader.outbreakCount; i++) {
        if (sOutbreaks[i].id == outbreak) {
            return sOutbreaks[i].zone;
        }
    }
    return 0xffff;
}
