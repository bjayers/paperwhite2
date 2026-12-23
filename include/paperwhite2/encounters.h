#ifndef PAPERWHITE2_ENCOUNTERS_H
#define PAPERWHITE2_ENCOUNTERS_H

#include "types.h"
#include "field/enc_pokeset.h"
#include "field/encounter.h"
#include "gfl/arc.h"
#include "paperwhite2/conditions.h"
#include "struct_decls.h"

// Paper White 2: the wild encounters (docs/paperwhite2/encounters.md). Each species' habitats, from
// res/paperwhite2/encounters/, are packed by tools/paperwhite2/encounters.py into one member after the original tables
// of the wild encounters' archive (a/1/2/7): a block for each area (an original table, ENCOUNTERS_*), each a list of
// candidates. When the field loads a zone's table, the area's block is read here and its rates replace the table's;
// when an encounter's slots are prepared (src/ov036/enc_pokeset.c), the candidates that can appear now become them,
// weighted by their rarity tiers, so the lead's abilities, Repel, fishing and the rustling spots work as before. A
// zone without an area keeps its table. Where no Pokémon can appear, there is no encounter

// The member's magic, "PENC", and its version
#define ENCOUNTERS_MAGIC 0x434e4550
#define ENCOUNTERS_VERSION 5
// The runtime's limits, which the packer checks: the tiers, an area's block, the slots of one encounter (the
// candidates, the rustling spots' species and the outbreaks) and the outbreak entries
#define ENCOUNTERS_TIER_MAX 8
// The common and uncommon tiers: settings.json's first two, the largest shares (55% and 25%), which the packer
// numbers by the tiers' order (tools/paperwhite2/encounters.py), the rarer ones after; and no tier, for a slot that
// isn't one of the area's candidates
#define ENCOUNTERS_TIER_COMMON 0
#define ENCOUNTERS_TIER_UNCOMMON 1
#define ENCOUNTERS_TIER_NONE 0xff
#define ENCOUNTERS_BLOCK_MAX 0x1000
#define ENCOUNTERS_SLOT_MAX 64
#define ENCOUNTERS_OUTBREAK_MAX 128
// The species table's most entries (the packer's SPECIES_MAX)
#define ENCOUNTERS_SPECIES_MAX 1024
// The most species with their own wanderer sprites or water cut (the packer's SPRITES_MAX)
#define ENCOUNTERS_SPRITES_MAX 96
// A water cut's facing that takes the default (the packer's WATER_CUT_DEFAULT)
#define ENCOUNTERS_WATER_CUT_DEFAULT 0xff

// A species' wanderer settings, its byte in the species table (species/<species>.json's overworld block): where it's
// met (ENCOUNTERS_APPEARS_*), how it wanders (ENCOUNTERS_WANDERS_*, from ENCOUNTERS_WANDERS_SHIFT) and whether it
// floats over its grass (ENCOUNTERS_NO_GRASS)
#define ENCOUNTERS_APPEARS_MASK 0x3
#define ENCOUNTERS_APPEARS_BOTH 0
#define ENCOUNTERS_APPEARS_STEPS 1
#define ENCOUNTERS_APPEARS_OVERWORLD 2
#define ENCOUNTERS_WANDERS_SHIFT 2
#define ENCOUNTERS_WANDERS_MASK 0x3
#define ENCOUNTERS_WANDERS_RANDOM 0
#define ENCOUNTERS_WANDERS_AGGRESSIVE 1
#define ENCOUNTERS_WANDERS_PASSIVE 2
#define ENCOUNTERS_NO_GRASS 0x10
// How fast it runs off (from ENCOUNTERS_FLEE_SHIFT, species/<species>.json's overworld flee_speed, by default slow from
// ENCOUNTERS_FLEE_SLOW_WEIGHT and normal under it): a little faster than the player's bicycle, faster still, or a
// lumber of a tile or two before it sinks
#define ENCOUNTERS_FLEE_SHIFT 5
#define ENCOUNTERS_FLEE_MASK 0x3
#define ENCOUNTERS_FLEE_NORMAL 0
#define ENCOUNTERS_FLEE_FAST 1
#define ENCOUNTERS_FLEE_SLOW 2
// A species' ways of going and coming as a wanderer, its byte in the species table's second half (version 3;
// species/<species>.json's overworld leaves and arrives, each its default where it has none): a bit for each way it
// may go (ENCOUNTERS_LEAVES_*), and from ENCOUNTERS_ARRIVES_SHIFT a bit for each way it may come
// (ENCOUNTERS_ARRIVES_*); one of those set is picked at random each time
#define ENCOUNTERS_LEAVES_MASK 0xf
#define ENCOUNTERS_LEAVES_RUN 0
#define ENCOUNTERS_LEAVES_FLY 1
#define ENCOUNTERS_LEAVES_TELEPORT 2
#define ENCOUNTERS_LEAVES_BURROW 3
#define ENCOUNTERS_LEAVES_COUNT 4
#define ENCOUNTERS_ARRIVES_SHIFT 4
#define ENCOUNTERS_ARRIVES_MASK 0x7
#define ENCOUNTERS_ARRIVES_RISE 0
#define ENCOUNTERS_ARRIVES_LAND 1
#define ENCOUNTERS_ARRIVES_APPEAR 2
#define ENCOUNTERS_ARRIVES_COUNT 3
// A candidate's rule when it has no extra conditions
#define ENCOUNTERS_NO_RULE 0xffff
// The slot function index (enc_pokeset.c's ENCOUNT_SLOT_RANDOMIZE_FUNCS) of PaperWhite2_Encounters_PickSlot
#define ENCOUNTERS_SLOT_FUNC 4
// ENCOUNTERS_SLOT_MAX and the slots added to the candidates: the rustling spots' species and an outbreak's
#define ENCOUNTERS_SLOTS (ENCOUNTERS_SLOT_MAX + 2)
// The most wild Pokémon of one encounter: a triple battle's
#define ENCOUNTERS_WILD_MAX 3
// A built slot's candidate when it isn't one of the area's (the rustling spots' species, an outbreak's)
#define ENCOUNTERS_SLOT_SPECIAL 0xff

// What a species' minimum level is compared with
enum {
    ENCOUNTERS_GATE_PARTY,
    ENCOUNTERS_GATE_SCALED,
};

// The kinds of rustling spots, in the order of the header's fixed shares
enum {
    ENCOUNTERS_SPOTS_GRASS,
    ENCOUNTERS_SPOTS_DUST,
    ENCOUNTERS_SPOTS_SHADOW,
    ENCOUNTERS_SPOTS_COUNT,
};

// Where a built slot came from
enum {
    // The area's candidate for the method
    ENCOUNTERS_FROM_CANDIDATE,
    // The area's candidate of another method that the rustling spots draw from
    ENCOUNTERS_FROM_POOL,
    // Shaking grass's own species
    ENCOUNTERS_FROM_SPOTS,
    // The day's outbreak
    ENCOUNTERS_FROM_OUTBREAK,
};

// Who joins a double battle
enum {
    ENCOUNTERS_PARTNERS_FAMILY,
    ENCOUNTERS_PARTNERS_AREA,
};

typedef struct {
    u32 magic;
    u16 version;
    u16 areaCount;
    u16 outbreakCount;
    u8 outbreakIds;
    u8 tierCount;
    // Each tier's share in tenths of a percent
    u16 tierShares[ENCOUNTERS_TIER_MAX];
    u8 gate;
    u8 hiddenAbility;
    u8 outbreakShare;
    // A bit for each tier whose Pokémon the rustling spots draw from
    u8 rustlingTiers;
    // Shaking grass's own species and its levels
    u16 rustlingSpecies;
    u8 rustlingMin;
    u8 rustlingMax;
    // Each kind of spots' fixed share, in percent: the species for shaking grass, the game's items for the others
    u8 spotShares[ENCOUNTERS_SPOTS_COUNT];
    // A bit for each ENCTYPE_* whose Pokémon the rustling spots draw from
    u8 rustlingFrom;
    u32 outbreaks;
    u32 index;
    // The species table's offset and count (version 2), and how many species have their own wanderer sprites
    // (version 4: EncountersSprites after the table, at its two halves' end rounded up to 4 bytes)
    u32 species;
    u16 speciesCount;
    u16 spriteCount;
} EncountersHeader;

// A species' own wanderer sprites (version 4; species/<species>.json's overworld sprite and fly_sprite, object codes):
// its walking one, 0 for its follower sprite, and its flying one, 0 for none (it flies with its walking one); and
// (version 5, its water_cut) the pixels of its sprite's drawn rows the water cuts off it by facing (DIR_UP, DIR_DOWN,
// DIR_LEFT, DIR_RIGHT), ENCOUNTERS_WATER_CUT_DEFAULT for the default
typedef struct {
    u16 species;
    u16 sprite;
    u16 flySprite;
    u8 waterCut[4];
    u16 pad;
} EncountersSprites;

// One area of one outbreak; an outbreak of several areas has an entry for each, with the same id
typedef struct {
    u16 area;
    // The area's first zone, which the gates' bulletin board names
    u16 zone;
    u16 species;
    u8 id;
    u8 form;
    u8 methods;
    u8 seasons;
    u8 times;
    u8 minLevel;
    u8 maxLevel;
    u8 padding;
} EncountersOutbreak;

typedef struct {
    u32 offset;
    u32 size;
} EncountersIndexEntry;

// An area's block: its rates, its spots and its candidates, then the ConditionTable of their extra conditions
typedef struct {
    u8 rates[4][ENCTYPE_MAX];
    u8 spots;
    u8 padding;
    u16 count;
    // The table's offset in the block, 0 for none
    u16 table;
    u16 padding2;
} EncountersArea;

// A habitat in an area for one season or for all of its seasons. The bits follow ENCTYPE_*, SEASON_*, DAY_PERIOD_* and
// WEATHER_* (0 for any weather)
typedef struct {
    u16 species;
    // The family's base species, for family partners
    u16 family;
    u16 weather;
    u16 rule;
    u8 form;
    u8 tier;
    u8 methods;
    u8 seasons;
    u8 times;
    u8 minLevel;
    u8 maxLevel;
    u8 hiddenAbility;
    u8 single;
    u8 doubleChance;
    u8 triple;
    u8 partners;
} EncountersCandidate;

// What can appear by one method now: the slots with their weights, each one's candidate (an index into the area's, or
// ENCOUNTERS_SLOT_SPECIAL) and where it came from (ENCOUNTERS_FROM_*). pool is the count of slots besides the fixed
// ones, the area's Pokémon
typedef struct {
    WildEncSlot slots[ENCOUNTERS_SLOTS];
    u32 weights[ENCOUNTERS_SLOTS];
    u8 candidate[ENCOUNTERS_SLOTS];
    u8 from[ENCOUNTERS_SLOTS];
    u8 count;
    u8 pool;
} EncountersBuild;

// After EncData_Load of the field's table (EventData_LoadZoneEncData, src/ov012/eventdata_system.c): reads the
// zone's area into the block and gives encData the area's rates for the season. Without an area, the table stays as it
// was and the new data is off until the next zone
void PaperWhite2_Encounters_Load(ArcTool *arc, u16 zoneId, u8 season, EncData *encData);
// Whether the current zone's encounters come from the new data
BOOL PaperWhite2_Encounters_IsActive(void);
// Whether the new data has been read (the first zone with a table read its header)
BOOL PaperWhite2_Encounters_HasData(void);
// What can appear in the current area by a method (an ENCTYPE_*) under a context: spots is the rustling spot's kind for
// ENCTYPE_GRASS_SHAKING, outbreak the day's (PaperWhite2_Encounters_GetOutbreak, or -1), and rng the state that a
// rule's chance clause rolls with. It reads the loaded data and writes only build, so a viewer (the Dexnav) can call it
// with its own context and state without touching the next encounter. Returns the slot count
u8 PaperWhite2_Encounters_Build(const ConditionContext *ctx, u32 encType, u32 spots, s32 outbreak, u32 *rng,
                                EncountersBuild *build);
// The day's outbreak's id, or -1 for none
s32 PaperWhite2_Encounters_GetOutbreak(GameData *gameData, const ConditionContext *ctx);
// The member's header once read, or NULL
const EncountersHeader *PaperWhite2_Encounters_GetHeader(void);
// The current area's block, or NULL when the zone isn't on the new data; its number; and one of its candidates
const EncountersArea *PaperWhite2_Encounters_GetCurrentArea(void);
u16 PaperWhite2_Encounters_GetCurrentAreaId(void);
const EncountersCandidate *PaperWhite2_Encounters_GetCandidate(u32 index);
// The next encounter's context with the field's part (the exterior, the player's tile), which the field's overlay
// fills (PaperWhite2_EncountersField_SetContext, overlay 36) before it makes an encounter. Without it the encounter
// has the game's part only. The next PrepareSlots uses it once
void PaperWhite2_Encounters_SetFieldContext(const ConditionContext *ctx);
// Fills the next encounter's context, the field's part with it (overlay 36, paperwhite2_encounters_field.c)
void PaperWhite2_EncountersField_SetContext(Field *field);
// The field's context as it closes for an app (EventFieldAppCall_Callback), which the DexNav shows, and the saving of
// it from the field (overlay 36)
void PaperWhite2_Encounters_SaveViewContext(const ConditionContext *ctx);
const ConditionContext *PaperWhite2_Encounters_GetViewContext(void);
void PaperWhite2_EncountersField_SaveViewContext(Field *field);
// FieldEncount_PrepareActiveSlots's replacement: the candidates that can appear now by the manager's method become the
// slots, weighted; slotCount and slotFuncIndex are set. Returns the slot count, 0 for no encounter
u8 PaperWhite2_Encounters_PrepareSlots(EncountManager *manager, WildEncSlot *slots);
// ENCOUNT_SLOT_RANDOMIZE_FUNCS's weighted pick of the slots that PrepareSlots made (or of a partner's)
int PaperWhite2_Encounters_PickSlot(int count);
// A species' wanderer settings (ENCOUNTERS_APPEARS_* and the rest), 0 (the defaults) without the data; and whether the
// slots being made are a wanderer's, which leave out the species met by steps only, as a step's leave out those met as
// wanderers only
u8 PaperWhite2_Encounters_GetSpeciesOverworld(u16 species);
// A species' ways of going and coming as a wanderer (ENCOUNTERS_LEAVES_*, ENCOUNTERS_ARRIVES_*), 0 where the table has
// none
u8 PaperWhite2_Encounters_GetSpeciesStyles(u16 species);
// A species' own wanderer sprites, its walking one (0 for its follower sprite) and its flying one (0 for none); FALSE
// where it has neither
BOOL PaperWhite2_Encounters_GetSpeciesSprites(u16 species, u16 *sprite, u16 *flySprite);
// A species' water cut as a wanderer, in pixels by facing (ENCOUNTERS_WATER_CUT_DEFAULT for the default); FALSE (each
// facing the default) where it has none
BOOL PaperWhite2_Encounters_GetSpeciesWaterCut(u16 species, u8 *waterCut);
void PaperWhite2_Encounters_SetForWanderer(BOOL forWanderer);
// After FieldEncount_SetupFromData made a param from a slot: notes the slot and rolls its hidden ability
void PaperWhite2_Encounters_SetupParam(const WildEncSlot *slot, WildPkmParam *param);
// The tier of the candidate the last encounter's first Pokémon came from (PaperWhite2_Encounters_SetupParam), for a
// wanderer just picked; ENCOUNTERS_TIER_NONE for a rustling spot's or an outbreak's, or without the new data
u8 PaperWhite2_Encounters_GetPickedTier(void);
// After the first wild Pokémon is made: its battle styles may make it a double or a triple battle, with partners from
// its family or from the area. A double needs two of the party's Pokémon that can fight (able), a triple three, or it
// is a double. Sets the manager's doubleBattle and pokeCount
void PaperWhite2_Encounters_RollPartner(EncountManager *manager, u32 able);
// The next picks are the partner's, until EndPartner
void PaperWhite2_Encounters_BeginPartner(void);
void PaperWhite2_Encounters_EndPartner(void);
// Whether a dust cloud's or a bridge shadow's spot (ENCOUNTERS_SPOTS_*) gives an item rather than a battle: at its
// fixed share, or always when no Pokémon can appear there. Also sets the kind for the battle's slots
BOOL PaperWhite2_Encounters_SpotGivesItem(GameData *gameData, u32 spots);
// Sets the kind of the rustling spot whose battle is next (shaking grass gives its species)
void PaperWhite2_Encounters_SetSpots(u32 spots);
// The zone of the day's outbreak for the gates' bulletin board, or 0xffff for none (getSwarmLevelRangeFromData)
u16 PaperWhite2_Encounters_OutbreakZone(GameData *gameData);

#endif // PAPERWHITE2_ENCOUNTERS_H
