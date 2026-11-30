#include "types.h"
#include "constants/flags.h"
#include "constants/items.h"
#include "constants/natures.h"
#include "constants/pokemon.h"
#include "constants/species.h"
#include "field/event_mapchange.h"
#include "field/field.h"
#include "field/field_actor.h"
#include "field/field_environment.h"
#include "field/field_event.h"
#include "field/field_internal.h"
#include "field/field_script.h"
#include "field/field_weather.h"
#include "field/player_state.h"
#include "field/scrcmd_pokemon.h"
#include "field/zone.h"
#include "gfl/heap.h"
#include "gfl/msg.h"
#include "gfl/random.h"
#include "gfl/str.h"
#include "nitro/fx.h"
#include "paperwhite2/conditions.h"
#include "paperwhite2/debug.h"
#include "paperwhite2/debug_actions.h"
#include "paperwhite2/debug_commands.h"
#include "paperwhite2/encounter_chain.h"
#include "paperwhite2/entralink_buffs.h"
#include "paperwhite2/entralink_progress.h"
#include "paperwhite2/entralink_ranks.h"
#include "paperwhite2/entralink_records.h"
#include "paperwhite2/flag_watch.h"
#include "paperwhite2/following_ambient.h"
#include "paperwhite2/following_data.h"
#include "paperwhite2/following_dialogue.h"
#include "paperwhite2/following_field.h"
#include "paperwhite2/following_render.h"
#include "paperwhite2/prestige.h"
#include "paperwhite2/roamer_actions.h"
#include "paperwhite2/roamers.h"
#include "paperwhite2/season.h"
#include "paperwhite2/shiny_candy.h"
#include "paperwhite2/spawns.h"
#include "paperwhite2/species.h"
#include "paperwhite2/terrain_groups.h"
#include "paperwhite2/vram_stats.h"
#include "paperwhite2/wanderers.h"
#include "pml/personal.h"
#include "pml/poke_party.h"
#include "save/bag.h"
#include "save/event_work.h"
#include "save/pokedex_savedata.h"
#include "save/save_control.h"
#include "system/game_data.h"
#include "system/game_event.h"
#include "system/game_system.h"
#include "system/rtc.h"
#include "system/season.h"
#include "system/vm.h"
#include "system/wordset.h"
#include "system/zone_weather.h"
#include "text/script/global_10200.h"

// Paper White 2: the field script command of the debug menu, Debug action, arg1, arg2, result, in overlay 12 beside the
// original's commands of the party (scrcmd_pokemon.c). See include/paperwhite2/debug_commands.h, and the actions in
// include/paperwhite2/debug_actions.h

#ifdef PAPERWHITE2_DEBUG_MENU
// An effort value's and an individual value's highest values: their fields are a byte and five bits
#define EV_MAX 255
#define IV_MAX 31
#define LEVEL_MAX 100
#define FRIENDSHIP_MAX 255
// The most money the save holds, and a count of one item
#define MONEY_MAX 9999999
#define ITEM_COUNT_MAX 999
#define NATURE_COUNT (NATURE_QUIRKY + 1)
// The event flags and work that the save holds (save/event_work.h), and a work's ID from the first
#define FLAG_MAX (EVENT_FLAG_SAVED_COUNT - 1)
#define EVENT_WORK_FIRST 0x4000
#define EVENT_WORK_LAST (EVENT_WORK_FIRST + EVENT_WORK_COUNT - 1)
// A number's word set slots: the number, its name and the step
#define NUMBER_WORD_VALUE 0
#define NUMBER_WORD_NAME 1
#define NUMBER_WORD_STEP 2
// The party actions' words: the target's species and slot (DEBUG_ACTION_PARTY_WORDS), then a value and a name
#define PARTY_WORD_SPECIES 0
#define PARTY_WORD_SLOT 1
#define PARTY_WORD_VALUE 2
#define PARTY_WORD_NAME 3
// The digits a number shows at most: the money's seven
#define NUMBER_DIGITS 7
// A string's end, and the length of a hex word: "0x", eight digits at most and the end; a flag's or a variable's ID
// has four, a seed eight
#define STR_END 0xffff
#define HEX_WORD_LENGTH 11
#define HEX_DIGITS 4
#define HEX_DIGITS_SEED 8
// The longest text of a word that the conditions' readout writes from ASCII (the word set's are 0x40 characters)
#define ASCII_WORD_LENGTH 40
// The lines of a page of the Entralink records' readout
#define RECORDS_PAGE_LINES 6
// The Follower entries' words
#define FOLLOWER_WORD_SPECIES 0
#define FOLLOWER_WORD_STEPS 1
#define FOLLOWER_WORD_TOTAL 2
#define FOLLOWER_WORD_ITEM 3
// The rules that one message of the readout shows
#define CONDITIONS_RULES_PER_PAGE 3
// The roamers that a page of their list shows, three words each (species, route, state), and the word of Freeze
// movement's state after the roamers' species (DEBUG_ACTION_ROAMERS_WORDS)
#define ROAMERS_PAGE_ROAMERS 4
#define ROAMERS_WORD_FROZEN ROAMERS_SAVE_SLOTS

// What a kind of number entry shows besides the number
enum {
    NUMBER_NAME_NONE,
    NUMBER_NAME_NATURE,
    NUMBER_NAME_SPECIES,
    NUMBER_NAME_ITEM,
    NUMBER_NAME_HEX,
    NUMBER_NAME_FLAG_HEX,
    NUMBER_NAME_PLACE,
    // A species, or Off for 0
    NUMBER_NAME_SPECIES_OR_OFF,
    // Off for 0
    NUMBER_NAME_OFF,
    // The species whose forms they are
    NUMBER_NAME_FORM_SPECIES,
    // An Entralink buff's title
    NUMBER_NAME_BUFF,
};

// The most a buff's level entry goes to (a blue's count; each card's own highest is the limit)
#define DEBUG_BUFF_LEVEL_MAX 20

// A kind of number entry: its range (a form's ends at its species' last form), its message and its name
typedef struct {
    u32 min;
    u32 max;
    u16 message;
    u8 name;
} DebugNumberKind;

// The number being entered, its kind, its step and its range's end, a form's species, and each kind's last number
typedef struct {
    u32 value;
    u32 step;
    u8 kind;
    u32 max;
    u16 formSpecies;
    u32 last[DEBUG_NUMBER_KIND_COUNT];
} DebugNumber;

static const DebugNumberKind sDebugNumberKinds[DEBUG_NUMBER_KIND_COUNT] = {
    { 1, LEVEL_MAX, Global10200_Text_DebugNumberLevel, NUMBER_NAME_NONE },
    { 0, NATURE_COUNT - 1, Global10200_Text_DebugNumberNature, NUMBER_NAME_NATURE },
    { 1, PAPERWHITE2_SPECIES_LAST, Global10200_Text_DebugNumberSpecies, NUMBER_NAME_SPECIES },
    { 1, ITEM_LAST, Global10200_Text_DebugNumberItem, NUMBER_NAME_ITEM },
    { 1, ITEM_COUNT_MAX, Global10200_Text_DebugNumberCount, NUMBER_NAME_NONE },
    { 1, FLAG_MAX, Global10200_Text_DebugNumberFlag, NUMBER_NAME_FLAG_HEX },
    { EVENT_WORK_FIRST, EVENT_WORK_LAST, Global10200_Text_DebugNumberVar, NUMBER_NAME_HEX },
    { 0, 0xffff, Global10200_Text_DebugNumberValue, NUMBER_NAME_HEX },
    { 0, MONEY_MAX, Global10200_Text_DebugNumberMoney, NUMBER_NAME_NONE },
    { 0, ZONE_MAX - 1, Global10200_Text_DebugNumberZone, NUMBER_NAME_PLACE },
    { 0, PAPERWHITE2_SPECIES_LAST, Global10200_Text_DebugNumberWildSpecies, NUMBER_NAME_SPECIES_OR_OFF },
    { 0, LEVEL_MAX, Global10200_Text_DebugNumberWildLevel, NUMBER_NAME_OFF },
    { 0, 0, Global10200_Text_DebugNumberForm, NUMBER_NAME_FORM_SPECIES },
    { 0, 0, Global10200_Text_DebugNumberWildForm, NUMBER_NAME_FORM_SPECIES },
    { 0, ENTRALINK_BUFF_COUNT - 1, Global10200_Text_DebugNumberBuff, NUMBER_NAME_BUFF },
    { 0, DEBUG_BUFF_LEVEL_MAX, Global10200_Text_DebugNumberBuffLevel, NUMBER_NAME_NONE },
};

// The DEBUG_STAT_* stats' names, the last for all six
static const u16 sDebugStatNames[DEBUG_STAT_ALL + 1] = {
    Global10200_Text_DebugStatHp,       Global10200_Text_DebugStatAttack,    Global10200_Text_DebugStatDefense,
    Global10200_Text_DebugStatSpAttack, Global10200_Text_DebugStatSpDefense, Global10200_Text_DebugStatSpeed,
    Global10200_Text_DebugStatAll,
};

// The DEBUG_STAT_* stats' parameters from PKM_PARAM_EV_HP or PKM_PARAM_IV_HP, whose order puts Speed fourth
static const u8 sDebugStatParams[DEBUG_STAT_ALL] = { 0, 1, 2, 4, 5, 3 };

static const u16 sDebugDayPeriodNames[DAY_PERIOD_COUNT] = {
    Global10200_Text_DebugPeriodMorning, Global10200_Text_DebugPeriodDay,       Global10200_Text_DebugPeriodEvening,
    Global10200_Text_DebugPeriodNight,   Global10200_Text_DebugPeriodLateNight,
};

// The season modes' names, whose locked ones from SEASON_MODE_SPRING are the seasons' names too
static const u16 sDebugSeasonModeNames[SEASON_MODE_COUNT] = {
    Global10200_Text_DebugModeMonthly, Global10200_Text_DebugModeSpring,   Global10200_Text_DebugModeSummer,
    Global10200_Text_DebugModeAutumn,  Global10200_Text_DebugModeWinter,   Global10200_Text_DebugModeWeekly,
    Global10200_Text_DebugModeDaily,   Global10200_Text_DebugModeRealTime, Global10200_Text_DebugModeChaos,
};

// The flag watch's checkpoints' names, by FLAG_WATCH_STAGE_*
static const u16 sDebugWatchStageNames[FLAG_WATCH_STAGE_COUNT] = {
    Global10200_Text_DebugWatchFrame,           Global10200_Text_DebugWatchEvents,
    Global10200_Text_DebugWatchProcesses,       Global10200_Text_DebugWatchCommand,
    Global10200_Text_DebugWatchZoneInit,        Global10200_Text_DebugWatchZoneLocalReset,
    Global10200_Text_DebugWatchZoneConditions,  Global10200_Text_DebugWatchZoneSpawns,
    Global10200_Text_DebugWatchZoneInitScripts,
};

static const u16 sDebugWeatherNames[WEATHER_MAX] = {
    Global10200_Text_DebugWeatherClear,
    Global10200_Text_DebugWeatherSnow,
    Global10200_Text_DebugWeatherRain,
    Global10200_Text_DebugWeatherSandstorm,
    Global10200_Text_DebugWeatherSnowstorm,
    Global10200_Text_DebugWeatherFlutter,
    Global10200_Text_DebugWeatherThunderstorm,
    Global10200_Text_DebugWeatherHeavyRain,
    Global10200_Text_DebugWeatherDiamondDust,
    Global10200_Text_DebugWeatherTint9,
    Global10200_Text_DebugWeatherTint10,
    Global10200_Text_DebugWeatherTint11,
    Global10200_Text_DebugWeatherSandstorm2,
    Global10200_Text_DebugWeatherTint13,
    Global10200_Text_DebugWeatherTint14,
    Global10200_Text_DebugWeatherCustomTint1,
    Global10200_Text_DebugWeatherCustomTint2,
    Global10200_Text_DebugWeatherCustomTint3,
    Global10200_Text_DebugWeatherCustomTint4,
    Global10200_Text_DebugWeatherCustomTint5,
    Global10200_Text_DebugWeatherCustomTint6,
    Global10200_Text_DebugWeatherCustomTint7,
    Global10200_Text_DebugWeatherCustomTint8,
    Global10200_Text_DebugWeatherCustomTint9,
    Global10200_Text_DebugWeatherCustomTint10,
    Global10200_Text_DebugWeatherCustomTint11,
    Global10200_Text_DebugWeatherCustomTint12,
    Global10200_Text_DebugWeatherHarshSun,
    Global10200_Text_DebugWeatherDryThunderstorm,
};

// The follower's shadow variants' names, by FOLLOWING_SHADOW_*
static const u16 sDebugShadowNames[FOLLOWING_SHADOW_VARIANT_COUNT] = {
    Global10200_Text_DebugShadowCurrent,       Global10200_Text_DebugShadowBack2,
    Global10200_Text_DebugShadowBack4,         Global10200_Text_DebugShadowSize80,
    Global10200_Text_DebugShadowSize65,        Global10200_Text_DebugShadowNoLift,
    Global10200_Text_DebugShadowLow,           Global10200_Text_DebugShadowScreenLift,
    Global10200_Text_DebugShadowCameraNear1,   Global10200_Text_DebugShadowCameraZBuffer,
    Global10200_Text_DebugShadowCameraBoth,    Global10200_Text_DebugShadowCameraScaledOffset,
    Global10200_Text_DebugShadowCenterNear16,  Global10200_Text_DebugShadowCenterNear32,
    Global10200_Text_DebugShadowCenterFix,     Global10200_Text_DebugShadowCamerasOff,
    Global10200_Text_DebugShadowNearerInW,     Global10200_Text_DebugShadowNearerInWFull,
    Global10200_Text_DebugShadowLowOvalNearer,
};

// The key items that Give key items adds: the tools and the forme items, which no story event checks for. The rest of
// the Key Items pocket is left out: the Light and Dark Stones, the Dragon Skull, the Grams, the Plasma Card, the
// Colress Machine, the Grubby Hanky and the Dropped Items, which events give and take back; the Medal Box and the Prop
// Case, which come with their features' setup; the Liberty Pass and the Xtransceivers; and the other games' items
// (the Poké Radar is the DexNav, and the Galactic Key the Version Key)
static const u16 sDebugKeyItems[] = {
    ITEM_BICYCLE,      ITEM_DOWSING_MCHN,          ITEM_SUPER_ROD,  ITEM_VS_RECORDER,  ITEM_GRACIDEA,
    ITEM_REVEAL_GLASS, ITEM_DNA_SPLICERS_FUSE,     ITEM_PERMIT,     ITEM_OVAL_CHARM,   ITEM_SHINY_CHARM,
    ITEM_EXP_SHARE,    ITEM_DNA_SPLICERS_SEPARATE, ITEM_POKE_RADAR, ITEM_GALACTIC_KEY,
};

// The conditions' status names, by CONDITION_STATUS_*, and the terrain groups' (paperwhite2/terrain_groups.h)
static const char *const sDebugStatusNames[] = { "OK", "poison", "sleep", "burn", "freeze", "paralysis" };
static const char *const sDebugTerrainNames[TERRAIN_GROUP_COUNT] = { TERRAIN_GROUP_NAMES };

// No original structure owns this state. It goes with overlay 12, which the field keeps loaded while a script runs
static DebugNumber sDebugNumber;
static u8 sDebugPartySlot;

static void DebugCommands_SetWordText(FieldScriptEnv *env, u32 index, u32 message);
static void DebugCommands_SetWordNumber(FieldScriptEnv *env, u32 index, s32 number);
static void DebugCommands_SetWordHex(FieldScriptEnv *env, u32 index, u32 number, u32 digits);
static void DebugCommands_SetWordAscii(FieldScriptEnv *env, u32 index, const char *text);
static void DebugCommands_SetWordTerrain(FieldScriptEnv *env, u32 index, u32 groups);
static void DebugCommands_SetWordOnOff(FieldScriptEnv *env, u32 index, BOOL on);
static PartyPkm *DebugCommands_GetTarget(FieldScriptEnv *env);
static void DebugCommands_SetStatWords(FieldScriptEnv *env, u32 stat, u32 value);
static u32 DebugCommands_NumberStart(FieldScriptEnv *env, u32 kind, u32 initial);
static void DebugCommands_ShowNumber(FieldScriptEnv *env);
static void DebugCommands_AdjustNumber(u32 change);
static u32 DebugCommands_GiveKeyItems(GameData *gameData, HeapID heapId);
static u32 DebugCommands_GetFormCount(u16 species);
static u32 DebugCommands_GivePokemon(FieldScriptEnv *env, u16 species, u16 form, u16 level);
static void DebugCommands_SetSeason(GameData *gameData, u16 season);
static void DebugCommands_SetWeather(GameSystem *gsys, u16 weather);
static void DebugCommands_SetMoney(GameData *gameData, u32 money);
static BOOL DebugCommands_HasFlySpot(u16 zoneId);
static BOOL DebugCommands_Warp(GameSystem *gsys, u16 zoneId);
static BOOL DebugCommands_Info(FieldScriptEnv *env);
static void DebugCommands_FillConditions(FieldScriptEnv *env, ConditionContext *ctx);
static void DebugCommands_SetWordRule(FieldScriptEnv *env, u32 index, const ConditionTable *table, s32 rule);
static BOOL DebugCommands_FollowerWords(FieldScriptEnv *env, Field *field);
static BOOL DebugCommands_FollowerRules(FieldScriptEnv *env, Field *field);
static void DebugCommands_MemoryWords(FieldScriptEnv *env, Field *field);
static void DebugCommands_WandererWords(FieldScriptEnv *env);
static void DebugCommands_ConditionsWorld(FieldScriptEnv *env);
static BOOL DebugCommands_ConditionsParty(FieldScriptEnv *env);
static u32 DebugCommands_ConditionsRules(FieldScriptEnv *env, u32 first);
static void DebugCommands_ConditionsPick(FieldScriptEnv *env);
static u32 DebugCommands_SpawnGroups(FieldScriptEnv *env, u32 first);
static u32 DebugCommands_FlagWatchEntry(FieldScriptEnv *env, u32 index);
static BOOL DebugCommands_RecordsPage(FieldScriptEnv *env, u32 page);
static BOOL DebugCommands_RoamersPage(FieldScriptEnv *env, u32 page);
static void DebugCommands_RefreshWeather(GameSystem *gsys);
static u32 DebugCommands_Run(FieldScriptEnv *env, u16 action, u16 arg1, u16 arg2, BOOL *wait);

BOOL Scrcmd_PaperWhite2_Debug(VM *vm, FieldScriptEnv *env) {
    u16 action = ScriptReadAny(vm, env);
    u16 arg1 = ScriptReadAny(vm, env);
    u16 arg2 = ScriptReadAny(vm, env);
    u16 *result = ScriptReadVar(vm, env);
    BOOL wait = FALSE;

    *result = DebugCommands_Run(env, action, arg1, arg2, &wait);
    return wait;
}

static u32 DebugCommands_Run(FieldScriptEnv *env, u16 action, u16 arg1, u16 arg2, BOOL *wait) {
    GameSystem *gsys = FieldScriptEnv_GetGameSystem(env);
    GameData *gameData = FieldScriptEnv_GetGameData(env);
    EventWork *eventWork = GameData_GetEventWork(gameData);
    PartyPkm *pkm = DebugCommands_GetTarget(env);
    u32 value;

    switch (action) {
    case DEBUG_ACTION_FLAG_WORD:
        DebugCommands_SetWordOnOff(env, arg1, EventWork_FlagGet(eventWork, arg2));
        return EventWork_FlagGet(eventWork, arg2);
    case DEBUG_ACTION_FLAG_TOGGLE:
        if (EventWork_FlagGet(eventWork, arg1)) {
            EventWork_FlagReset(eventWork, arg1);
            return FALSE;
        }
        EventWork_FlagSet(eventWork, arg1);
        return TRUE;
    case DEBUG_ACTION_PARTY_WORDS:
        if (pkm == NULL) {
            DebugCommands_SetWordText(env, PARTY_WORD_SPECIES, Global10200_Text_DebugNone);
            DebugCommands_SetWordNumber(env, PARTY_WORD_SLOT, 0);
            return FALSE;
        }
        WordSet_LoadSpeciesName(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), PARTY_WORD_SPECIES,
                                PokeParty_GetParam(pkm, PKM_PARAM_SPECIES, NULL));
        DebugCommands_SetWordNumber(env, PARTY_WORD_SLOT, sDebugPartySlot + 1);
        return TRUE;
    case DEBUG_ACTION_PARTY_NEXT:
        sDebugPartySlot++;
        if (sDebugPartySlot >= PokeParty_GetPkmCount(GameData_GetParty(gameData))) {
            sDebugPartySlot = 0;
        }
        return sDebugPartySlot;
    case DEBUG_ACTION_PARTY_HEAL:
        PokeParty_RecoverAll(GameData_GetParty(gameData));
        return TRUE;
    case DEBUG_ACTION_PARTY_ALL_LEVEL_100: {
        PokeParty *party = GameData_GetParty(gameData);
        s32 i;

        for (i = 0; i < PokeParty_GetPkmCount(party); i++) {
            PartyPkm *member = PokeParty_GetPkm(party, i);

            if (!PokeParty_GetParam(member, PKM_PARAM_IS_EGG, NULL)) {
                setLevel(member, PRESTIGE_LEVEL_START);
            }
        }
        return TRUE;
    }
    case DEBUG_ACTION_GIVE_POKEMON:
        return DebugCommands_GivePokemon(env, arg1, arg2, sDebugNumber.value);
    case DEBUG_ACTION_GIVE_ITEM:
        loadItemNameToStrbuf(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), 0, arg1);
        DebugCommands_SetWordNumber(env, PARTY_WORD_VALUE, sDebugNumber.value);
        return BagSave_AddItem(GameData_GetBag(gameData), arg1, sDebugNumber.value, FieldScriptEnv_GetHeapID(env));
    case DEBUG_ACTION_GIVE_KEY_ITEMS:
        value = DebugCommands_GiveKeyItems(gameData, FieldScriptEnv_GetHeapID(env));
        DebugCommands_SetWordNumber(env, 0, value);
        return value;
    case DEBUG_ACTION_WORLD_WORDS:
        value = PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_DAY_PERIOD);
        DebugCommands_SetWordText(
            env, 0, value == DEBUG_OVERRIDE_OFF ? Global10200_Text_DebugOff : sDebugDayPeriodNames[value]);
        value = PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_SAVED_SEASON_MODE);
        DebugCommands_SetWordText(env, 1,
                                  value == DEBUG_OVERRIDE_OFF
                                      ? Global10200_Text_DebugOff
                                      : sDebugSeasonModeNames[PaperWhite2_GetSeasonMode(gameData)]);
        value = PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_WEATHER);
        DebugCommands_SetWordText(env, 2,
                                  value == DEBUG_OVERRIDE_OFF ? Global10200_Text_DebugOff : sDebugWeatherNames[value]);
        return TRUE;
    case DEBUG_ACTION_SET_DAY_PERIOD:
        PaperWhite2_Debug_SetOverride(DEBUG_OVERRIDE_DAY_PERIOD, arg1 == 0 ? DEBUG_OVERRIDE_OFF : arg1 - 1);
        return TRUE;
    case DEBUG_ACTION_SET_SEASON:
        DebugCommands_SetSeason(gameData, arg1);
        return TRUE;
    case DEBUG_ACTION_SET_WEATHER:
        DebugCommands_SetWeather(gsys, arg1);
        return TRUE;
    case DEBUG_ACTION_FLAG_GET:
        DebugCommands_SetWordNumber(env, 0, sDebugNumber.value);
        DebugCommands_SetWordHex(env, 1, sDebugNumber.value, HEX_DIGITS);
        DebugCommands_SetWordOnOff(env, 2, EventWork_FlagGet(eventWork, sDebugNumber.value));
        return EventWork_FlagGet(eventWork, sDebugNumber.value);
    case DEBUG_ACTION_FLAG_SET:
        if (arg1) {
            EventWork_FlagSet(eventWork, sDebugNumber.value);
        } else {
            EventWork_FlagReset(eventWork, sDebugNumber.value);
        }
        return arg1;
    case DEBUG_ACTION_VAR_GET:
        value = *EventWork_GetWkPtr(eventWork, arg1);
        DebugCommands_SetWordNumber(env, 0, arg1);
        DebugCommands_SetWordHex(env, 1, arg1, HEX_DIGITS);
        DebugCommands_SetWordNumber(env, 2, value);
        return value;
    case DEBUG_ACTION_VAR_SET:
        *EventWork_GetWkPtr(eventWork, arg1) = sDebugNumber.value;
        return TRUE;
    case DEBUG_ACTION_ENCOUNTER_WORDS:
        value = PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_WILD_SPECIES);
        if (value == DEBUG_OVERRIDE_OFF) {
            DebugCommands_SetWordText(env, 2, Global10200_Text_DebugOff);
        } else {
            WordSet_LoadSpeciesName(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), 2, value);
        }
        value = PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_WILD_FORM);
        if (value == DEBUG_OVERRIDE_OFF) {
            DebugCommands_SetWordText(env, 6, Global10200_Text_DebugOff);
        } else {
            DebugCommands_SetWordNumber(env, 6, value);
        }
        value = PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_WILD_LEVEL);
        if (value == DEBUG_OVERRIDE_OFF) {
            DebugCommands_SetWordText(env, 3, Global10200_Text_DebugOff);
        } else {
            DebugCommands_SetWordNumber(env, 3, value);
        }
        value = PaperWhite2_EncounterChain_GetSpecies();
        if (value == 0) {
            DebugCommands_SetWordText(env, 8, Global10200_Text_DebugNone);
        } else {
            WordSet_LoadSpeciesName(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), 8, value);
        }
        DebugCommands_SetWordNumber(env, 9, PaperWhite2_EncounterChain_GetCount());
        return TRUE;
    case DEBUG_ACTION_SET_WILD_SPECIES:
        PaperWhite2_Debug_SetOverride(DEBUG_OVERRIDE_WILD_SPECIES,
                                      sDebugNumber.value == 0 ? DEBUG_OVERRIDE_OFF : sDebugNumber.value);
        // A new species starts at its first form
        PaperWhite2_Debug_SetOverride(DEBUG_OVERRIDE_WILD_FORM, DEBUG_OVERRIDE_OFF);
        return TRUE;
    case DEBUG_ACTION_SET_WILD_FORM:
        PaperWhite2_Debug_SetOverride(DEBUG_OVERRIDE_WILD_FORM, sDebugNumber.value);
        return TRUE;
    case DEBUG_ACTION_FOLLOWER_SHADOW_WORD:
        DebugCommands_SetWordText(env, arg1, sDebugShadowNames[FollowingRender_GetShadowVariant()]);
        return TRUE;
    case DEBUG_ACTION_FOLLOWER_SHADOW_NEXT:
        value = (FollowingRender_GetShadowVariant() + 1) % FOLLOWING_SHADOW_VARIANT_COUNT;
        PaperWhite2_Debug_SetOverride(DEBUG_OVERRIDE_FOLLOWER_SHADOW, value);
        // The camera-side variants change the camera's planes and buffering, set again here so they show at once
        FollowingRender_ApplyCamera(Field_GetCameraSystem(GSYS_GetField(gsys)));
        return value;
    case DEBUG_ACTION_FORM_COUNT:
        return DebugCommands_GetFormCount(arg1);
    case DEBUG_ACTION_SET_BUFF:
        EntralinkBuffs_SetLevel(arg1, pkm != NULL ? PokeParty_GetParam(pkm, PKM_PARAM_TYPE1, NULL) : 0, arg2);
        return TRUE;
    case DEBUG_ACTION_RECORDS_PAGE:
        return DebugCommands_RecordsPage(env, arg1);
    case DEBUG_ACTION_RECORDS_RESET:
        EntralinkRecords_Clear(gameData);
        return TRUE;
    case DEBUG_ACTION_ENTREE_RANK_WORDS: {
        EntralinkProgress *progress = EntralinkProgress_Get(GameData_GetSaveControl(gameData));

        DebugCommands_SetWordNumber(env, 0, EntralinkRanks_GetWhite(progress));
        DebugCommands_SetWordNumber(env, 1, EntralinkRanks_GetWhiteMax());
        DebugCommands_SetWordNumber(env, 2, EntralinkRanks_GetBlack(progress));
        DebugCommands_SetWordNumber(env, 3, EntralinkRanks_GetBlackMax());
        return TRUE;
    }
    case DEBUG_ACTION_ENTREE_RANK_RAISE:
        EntralinkRanks_DebugRaise(gameData, arg1);
        return TRUE;
    case DEBUG_ACTION_ENTREE_RANKS_RESET:
        EntralinkRanks_DebugReset(gameData);
        return TRUE;
    case DEBUG_ACTION_ROAMERS_RELEASE_ALL:
        // The script command's release, then the weather of the player's route if one came here
        value = Roamers_Release(gameData, ROAMERS_TARGET_ALL);
        DebugCommands_SetWordNumber(env, 0, value);
        DebugCommands_RefreshWeather(gsys);
        return value;
    case DEBUG_ACTION_ROAMERS_PAGE:
        return DebugCommands_RoamersPage(env, arg1);
    case DEBUG_ACTION_ROAMERS_WORDS:
        for (value = 0; value < ROAMERS_COUNT; value++) {
            WordSet_LoadSpeciesName(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), value,
                                    Roamers_GetData(value)->species);
        }
        DebugCommands_SetWordOnOff(env, ROAMERS_WORD_FROZEN, Roamers_GetSave(gameData)->frozen);
        return 0;
    case DEBUG_ACTION_ROAMER_BRING:
        if (arg1 >= ROAMERS_COUNT || !Roamers_DebugBringHere(gameData, arg1)) {
            return FALSE;
        }
        DebugCommands_RefreshWeather(gsys);
        return TRUE;
    case DEBUG_ACTION_ROAMER_HEAL:
        if (arg1 < ROAMERS_COUNT) {
            Roamers_DebugHeal(gameData, arg1);
        }
        return 0;
    case DEBUG_ACTION_ROAMERS_RESPAWN:
        value = Roamers_DebugRespawn(gameData);
        DebugCommands_SetWordNumber(env, 0, value);
        return value;
    case DEBUG_ACTION_ROAMERS_FREEZE:
        Roamers_GetSave(gameData)->frozen = !Roamers_GetSave(gameData)->frozen;
        return Roamers_GetSave(gameData)->frozen;
    case DEBUG_ACTION_ROAMERS_RESET:
        Roamers_DebugReset(gameData);
        DebugCommands_RefreshWeather(gsys);
        return 0;
    case DEBUG_ACTION_ROAMERS_EXPIRE:
        Roamers_DebugExpireTimers(gameData);
        return 0;
    case DEBUG_ACTION_CHAIN_ADD:
        value = PaperWhite2_EncounterChain_GetSpecies();
        if (value == 0) {
            value = PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_WILD_SPECIES);
            if (value == DEBUG_OVERRIDE_OFF) {
                value = PokeParty_GetParam(PokeParty_GetPkm(GameData_GetParty(gameData), 0), PKM_PARAM_SPECIES, NULL);
            }
        }
        PaperWhite2_EncounterChain_Set(value, arg1 == 0 ? 0 : PaperWhite2_EncounterChain_GetCount() + arg1);
        return TRUE;
    case DEBUG_ACTION_SET_WILD_LEVEL:
        PaperWhite2_Debug_SetOverride(DEBUG_OVERRIDE_WILD_LEVEL,
                                      sDebugNumber.value == 0 ? DEBUG_OVERRIDE_OFF : sDebugNumber.value);
        return TRUE;
    case DEBUG_ACTION_WARP_LAST_CENTER:
        GameEvent_ChainNext(GSYS_GetNowEvent(gsys), EventMapChangeTeleport_Create(gsys));
        *wait = TRUE;
        return TRUE;
    case DEBUG_ACTION_WARP_ZONE:
        DebugCommands_SetWordNumber(env, 0, sDebugNumber.value);
        if (arg1 == 0) {
            return DebugCommands_HasFlySpot(sDebugNumber.value);
        }
        *wait = DebugCommands_Warp(gsys, sDebugNumber.value);
        return *wait;
    case DEBUG_ACTION_WARP_ENTRALINK: {
        u16 zoneId = PlayerState_GetZoneID(GameData_GetPlayerState(gameData));

        if (GetZoneIsUnionRoom(zoneId) == TRUE || IsZone150Or151(zoneId) == TRUE) {
            return FALSE;
        }
        GameEvent_ChainNext(GSYS_GetNowEvent(gsys), func_ov033_021773e4(gsys, GSYS_GetField(gsys)));
        *wait = TRUE;
        return TRUE;
    }
    case DEBUG_ACTION_MONEY_SET:
        DebugCommands_SetMoney(gameData, sDebugNumber.value);
        DebugCommands_SetWordNumber(env, 0, sDebugNumber.value);
        return TRUE;
    case DEBUG_ACTION_MONEY_ADD_THOUSANDS:
        value = getCash(getTrainerCardDataBlkAddress(gameData)) + arg1 * 1000;
        if (value > MONEY_MAX) {
            value = MONEY_MAX;
        }
        DebugCommands_SetMoney(gameData, value);
        DebugCommands_SetWordNumber(env, 0, value);
        return TRUE;
    case DEBUG_ACTION_INFO:
        return DebugCommands_Info(env);
    case DEBUG_ACTION_NUMBER_BEGIN:
        sDebugNumber.kind = arg1;
        sDebugNumber.max = sDebugNumberKinds[arg1].max;
        if (arg1 == DEBUG_NUMBER_FORM || arg1 == DEBUG_NUMBER_WILD_FORM) {
            sDebugNumber.formSpecies =
                arg1 == DEBUG_NUMBER_FORM ? arg2 : PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_WILD_SPECIES);
            // No species forced: only form 0
            if (sDebugNumber.formSpecies == DEBUG_OVERRIDE_OFF) {
                sDebugNumber.formSpecies = SPECIES_NONE;
            }
            sDebugNumber.max = DebugCommands_GetFormCount(sDebugNumber.formSpecies) - 1;
        }
        sDebugNumber.value = DebugCommands_NumberStart(env, arg1, arg2);
        sDebugNumber.step = 1;
        return sDebugNumber.value;
    case DEBUG_ACTION_NUMBER_SHOW:
        DebugCommands_ShowNumber(env);
        return sDebugNumberKinds[sDebugNumber.kind].message;
    case DEBUG_ACTION_NUMBER_ADJUST:
        DebugCommands_AdjustNumber(arg1);
        return sDebugNumber.value;
    case DEBUG_ACTION_NUMBER_GET:
        sDebugNumber.last[sDebugNumber.kind] = sDebugNumber.value;
        return sDebugNumber.value;
    case DEBUG_ACTION_CONDITIONS_WORLD:
        DebugCommands_ConditionsWorld(env);
        return TRUE;
    case DEBUG_ACTION_CONDITIONS_PARTY:
        return DebugCommands_ConditionsParty(env);
    case DEBUG_ACTION_CONDITIONS_RULES:
        return DebugCommands_ConditionsRules(env, arg1);
    case DEBUG_ACTION_CONDITIONS_PICK:
        DebugCommands_ConditionsPick(env);
        return TRUE;
    case DEBUG_ACTION_FOLLOWER_WORDS:
        return DebugCommands_FollowerWords(env, GSYS_GetField(gsys));
    case DEBUG_ACTION_FOLLOWER_SET_STEPS:
        return FollowingDebug_SetSteps(GSYS_GetField(gsys), sDebugNumber.value);
    case DEBUG_ACTION_FOLLOWER_PICKUP:
        if (!DebugCommands_FollowerWords(env, GSYS_GetField(gsys))) {
            return FALSE;
        }
        value = FollowingDebug_ForcePickup(GSYS_GetField(gsys));
        if (value != ITEM_NONE) {
            loadItemNameToStrbuf(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), FOLLOWER_WORD_ITEM, value);
        }
        return value != ITEM_NONE;
    case DEBUG_ACTION_FOLLOWER_CLEAR_ITEM:
        return FollowingDebug_ClearItem(GSYS_GetField(gsys));
    case DEBUG_ACTION_FOLLOWER_RULES:
        return DebugCommands_FollowerRules(env, GSYS_GetField(gsys));
    case DEBUG_ACTION_MEMORY_WORDS:
        DebugCommands_MemoryWords(env, GSYS_GetField(gsys));
        return 0;
    case DEBUG_ACTION_WANDERER_WORDS:
        DebugCommands_WandererWords(env);
        return 0;
    case DEBUG_ACTION_SPAWN_GROUPS:
        return DebugCommands_SpawnGroups(env, arg1);
    case DEBUG_ACTION_FLAG_WATCH:
        PaperWhite2_FlagWatch_Start(gameData, sDebugNumber.value);
        DebugCommands_SetWordNumber(env, 0, sDebugNumber.value);
        return TRUE;
    case DEBUG_ACTION_FLAG_WATCH_ENTRY:
        return DebugCommands_FlagWatchEntry(env, arg1);
    case DEBUG_ACTION_POKEDEX_FILL: {
        PokeDexSave *pokedex = GameData_GetPokedex(gameData);

        PokeDex_PaperWhite2_FillAll(pokedex, GFL_RandomMT());
        DebugCommands_SetWordNumber(env, 0, PokeDex_GetSeenNoNational(pokedex));
        DebugCommands_SetWordNumber(env, 1, PokeDex_GetCaughtNoNational(pokedex));
        return TRUE;
    }
    case DEBUG_ACTION_POKEDEX_NATIONAL: {
        PokeDexSave *pokedex = GameData_GetPokedex(gameData);

        if (PokeDex_IsNationalObtained(pokedex)) {
            return FALSE;
        }
        PokeDex_SetNationalObtained(pokedex);
        PokeDex_EnableHabitatList(pokedex);
        return TRUE;
    }
    case DEBUG_ACTION_MEMORY_RESET_PEAKS:
        PaperWhite2_VramStats_ResetPeaks();
        FldBillboardActor_ResetCachePeaks(GSYS_GetField(gsys)->actorSystem);
        return 0;
    }
    // The actions on the target, which do nothing without one
    if (pkm == NULL) {
        return FALSE;
    }
    switch (action) {
    case DEBUG_ACTION_PARTY_SET_EV:
        if (arg1 >= DEBUG_STAT_ALL || arg2 > EV_MAX) {
            return FALSE;
        }
        PokeParty_SetParam(pkm, PKM_PARAM_EV_HP + sDebugStatParams[arg1], arg2);
        PokeParty_RecalcStats(pkm);
        DebugCommands_SetStatWords(env, arg1, arg2);
        return TRUE;
    case DEBUG_ACTION_PARTY_SET_IV:
        if (arg1 > DEBUG_STAT_ALL || arg2 > IV_MAX) {
            return FALSE;
        }
        for (value = 0; value < DEBUG_STAT_ALL; value++) {
            if (arg1 == DEBUG_STAT_ALL || arg1 == value) {
                PokeParty_SetParam(pkm, PKM_PARAM_IV_HP + sDebugStatParams[value], arg2);
            }
        }
        PokeParty_RecalcStats(pkm);
        DebugCommands_SetStatWords(env, arg1, arg2);
        return TRUE;
    case DEBUG_ACTION_PARTY_SET_LEVEL:
        // The experience of the level's start, then the stats; the moves aren't learned or forgotten
        setLevel(pkm, sDebugNumber.value);
        DebugCommands_SetWordNumber(env, PARTY_WORD_VALUE, sDebugNumber.value);
        return TRUE;
    case DEBUG_ACTION_PARTY_LEVEL_100:
        setLevel(pkm, PRESTIGE_LEVEL_START);
        return TRUE;
    case DEBUG_ACTION_PARTY_ADD_PRESTIGE:
        if (!PaperWhite2_AddPrestigeLevel(PokeParty_GetBoxPkm(pkm))) {
            return FALSE;
        }
        DebugCommands_SetWordNumber(env, PARTY_WORD_VALUE, PaperWhite2_GetShownLevel(PokeParty_GetBoxPkm(pkm)));
        return TRUE;
    case DEBUG_ACTION_PARTY_SET_NATURE:
        PokeParty_SetNature(pkm, sDebugNumber.value);
        PokeParty_RecalcStats(pkm);
        loadNatureToStrbuf(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), PARTY_WORD_NAME,
                           sDebugNumber.value);
        return TRUE;
    case DEBUG_ACTION_PARTY_MAKE_SHINY:
        if (PokeParty_GetParam(pkm, PKM_PARAM_IS_EGG, NULL)) {
            return DEBUG_SHINY_EGG;
        }
        if (PokeParty_IsRare(pkm)) {
            return DEBUG_SHINY_ALREADY;
        }
        // The setter decrypts the party data with the old PID, then encrypts it with the new one and sums it again
        PokeParty_SetParam(pkm, PKM_PARAM_PID,
                           PaperWhite2_MakeShinyPID(PokeParty_GetParam(pkm, PKM_PARAM_ID, NULL),
                                                    PokeParty_GetParam(pkm, PKM_PARAM_PID, NULL)));
        return DEBUG_SHINY_DONE;
    case DEBUG_ACTION_PARTY_SET_FRIENDSHIP:
        if (arg1 > FRIENDSHIP_MAX || PokeParty_GetParam(pkm, PKM_PARAM_IS_EGG, NULL)) {
            return FALSE;
        }
        PokeParty_SetParam(pkm, PKM_PARAM_HAPPINESS, arg1);
        DebugCommands_SetWordNumber(env, PARTY_WORD_VALUE, arg1);
        return TRUE;
    }
    return FALSE;
}

static void DebugCommands_SetWordText(FieldScriptEnv *env, u32 index, u32 message) {
    ScriptWork *work = FieldScriptEnv_GetScriptWork(env);
    StrBuf *strbuf = ScriptWork_GetAltStrBuf(work);

    GFL_MsgDataLoadStrbuf(GetFieldScriptMsgData(env), message, strbuf);
    GFL_WordSetSetStrbuf(ScriptWork_GetWordSet(work), index, strbuf, 0, 1, 2);
}

static void DebugCommands_SetWordNumber(FieldScriptEnv *env, u32 index, s32 number) {
    WordSetNumber(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), index, number, NUMBER_DIGITS, 0, TRUE);
}

// A number in hex, as the docs and the scripts write them: 0x and its digits
static void DebugCommands_SetWordHex(FieldScriptEnv *env, u32 index, u32 number, u32 digits) {
    u16 str[HEX_WORD_LENGTH];
    u32 digit;
    u32 i;

    str[0] = '0';
    str[1] = 'x';
    for (i = 0; i < digits; i++) {
        digit = (number >> ((digits - 1 - i) * 4)) & 0xf;
        str[2 + i] = digit < 10 ? '0' + digit : 'a' + digit - 10;
    }
    str[2 + digits] = STR_END;
    GFL_WordSetLoadStr(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), index, str);
}

// A text of the readout's own, in ASCII, which the game's characters share
static void DebugCommands_SetWordAscii(FieldScriptEnv *env, u32 index, const char *text) {
    u16 str[ASCII_WORD_LENGTH + 1];
    u32 i;

    for (i = 0; i < ASCII_WORD_LENGTH && text[i] != '\0'; i++) {
        str[i] = text[i];
    }
    str[i] = STR_END;
    GFL_WordSetLoadStr(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), index, str);
}

// The names of the terrain groups of a mask, joined by +, as far as the word holds them, or "none"
static void DebugCommands_SetWordTerrain(FieldScriptEnv *env, u32 index, u32 groups) {
    char text[ASCII_WORD_LENGTH + 1];
    const char *name;
    u32 length = 0;
    u32 group;

    for (group = 0; group < TERRAIN_GROUP_COUNT; group++) {
        if (!((groups >> group) & 1)) {
            continue;
        }
        if (length != 0 && length < ASCII_WORD_LENGTH) {
            text[length++] = '+';
        }
        for (name = sDebugTerrainNames[group]; *name != '\0' && length < ASCII_WORD_LENGTH; name++) {
            text[length++] = *name;
        }
    }
    text[length] = '\0';
    DebugCommands_SetWordAscii(env, index, length == 0 ? "none" : text);
}

static void DebugCommands_SetWordOnOff(FieldScriptEnv *env, u32 index, BOOL on) {
    DebugCommands_SetWordText(env, index, on ? Global10200_Text_DebugOn : Global10200_Text_DebugOff);
}

// The party's Pokémon that the Party menu changes, back to the first if the party shrank, or NULL for none
static PartyPkm *DebugCommands_GetTarget(FieldScriptEnv *env) {
    PokeParty *party = GameData_GetParty(FieldScriptEnv_GetGameData(env));
    PartyPkm *pkm;

    if (sDebugPartySlot >= PokeParty_GetPkmCount(party)) {
        sDebugPartySlot = 0;
    }
    if (CheckGetPartyPokemon(env, sDebugPartySlot, &pkm) == TRUE) {
        return pkm;
    }
    return NULL;
}

// The value and the stat's name of a confirmation of the EV and IV lists
static void DebugCommands_SetStatWords(FieldScriptEnv *env, u32 stat, u32 value) {
    DebugCommands_SetWordNumber(env, PARTY_WORD_VALUE, value);
    DebugCommands_SetWordText(env, PARTY_WORD_NAME, sDebugStatNames[stat]);
}

// The value a number entry starts at: the target's or the game's where the kind has one, initial for a variable's
// value, else the kind's last, within its range
static u32 DebugCommands_NumberStart(FieldScriptEnv *env, u32 kind, u32 initial) {
    GameData *gameData = FieldScriptEnv_GetGameData(env);
    PartyPkm *pkm = DebugCommands_GetTarget(env);
    u32 value = sDebugNumber.last[kind];

    switch (kind) {
    case DEBUG_NUMBER_LEVEL:
        if (pkm != NULL) {
            value = PokeParty_GetParam(pkm, PKM_PARAM_LEVEL, NULL);
        }
        break;
    case DEBUG_NUMBER_NATURE:
        if (pkm != NULL) {
            value = PokeParty_GetParam(pkm, PKM_PARAM_NATURE, NULL);
        }
        break;
    case DEBUG_NUMBER_VALUE:
        value = initial;
        break;
    case DEBUG_NUMBER_MONEY:
        value = getCash(getTrainerCardDataBlkAddress(gameData));
        break;
    case DEBUG_NUMBER_ZONE:
        value = PlayerState_GetZoneID(GameData_GetPlayerState(gameData));
        break;
    case DEBUG_NUMBER_WILD_SPECIES:
    case DEBUG_NUMBER_WILD_LEVEL:
        value = PaperWhite2_Debug_GetOverride(kind == DEBUG_NUMBER_WILD_SPECIES ? DEBUG_OVERRIDE_WILD_SPECIES
                                                                                : DEBUG_OVERRIDE_WILD_LEVEL);
        if (value == DEBUG_OVERRIDE_OFF) {
            value = 0;
        }
        break;
    case DEBUG_NUMBER_FORM:
        value = 0;
        break;
    case DEBUG_NUMBER_WILD_FORM:
        value = PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_WILD_FORM);
        if (value == DEBUG_OVERRIDE_OFF) {
            value = 0;
        }
        break;
    }
    if (value < sDebugNumberKinds[kind].min) {
        value = sDebugNumberKinds[kind].min;
    }
    if (value > sDebugNumber.max) {
        value = sDebugNumber.max;
    }
    return value;
}

static void DebugCommands_ShowNumber(FieldScriptEnv *env) {
    WordSet *wordSet = ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env));
    u32 value = sDebugNumber.value;
    EntralinkCard card;

    DebugCommands_SetWordNumber(env, NUMBER_WORD_VALUE, value);
    DebugCommands_SetWordNumber(env, NUMBER_WORD_STEP, sDebugNumber.step);
    switch (sDebugNumberKinds[sDebugNumber.kind].name) {
    case NUMBER_NAME_NATURE:
        loadNatureToStrbuf(wordSet, NUMBER_WORD_NAME, value);
        break;
    case NUMBER_NAME_SPECIES:
        WordSet_LoadSpeciesName(wordSet, NUMBER_WORD_NAME, value);
        break;
    case NUMBER_NAME_ITEM:
        loadItemNameToStrbuf(wordSet, NUMBER_WORD_NAME, value);
        break;
    case NUMBER_NAME_HEX:
        DebugCommands_SetWordHex(env, NUMBER_WORD_NAME, value, HEX_DIGITS);
        break;
    case NUMBER_NAME_FLAG_HEX:
        // The flag's state goes in the step's word's place after the hex, as the flag's message shows it
        DebugCommands_SetWordHex(env, NUMBER_WORD_NAME, value, HEX_DIGITS);
        DebugCommands_SetWordOnOff(env, NUMBER_WORD_STEP + 1,
                                   EventWork_FlagGet(GameData_GetEventWork(FieldScriptEnv_GetGameData(env)), value));
        break;
    case NUMBER_NAME_PLACE:
        loadLocationNameToStrbuf(wordSet, NUMBER_WORD_NAME, ZoneData_GetPlaceNameID(value));
        break;
    case NUMBER_NAME_SPECIES_OR_OFF:
        if (value != 0) {
            WordSet_LoadSpeciesName(wordSet, NUMBER_WORD_NAME, value);
            break;
        }
        DebugCommands_SetWordText(env, NUMBER_WORD_NAME, Global10200_Text_DebugOffParenthesized);
        break;
    case NUMBER_NAME_OFF:
        DebugCommands_SetWordText(env, NUMBER_WORD_NAME,
                                  value == 0 ? Global10200_Text_DebugOffParenthesized : Global10200_Text_DebugEmpty);
        break;
    case NUMBER_NAME_BUFF:
        card.kind = ENTRALINK_CARD_BUFF;
        card.id = value;
        card.type = 0;
        EntralinkBuffs_SetTitleWord(env, NUMBER_WORD_NAME, &card, 1);
        break;
    case NUMBER_NAME_FORM_SPECIES:
        // The species, and its last form in the step's word's place after it
        WordSet_LoadSpeciesName(wordSet, NUMBER_WORD_NAME, sDebugNumber.formSpecies);
        DebugCommands_SetWordNumber(env, NUMBER_WORD_STEP + 1, sDebugNumber.max);
        break;
    }
}

// Plus or minus the step stops at the range's end, and from the end goes round to the other; the step stays within
// the range's largest power of ten
static void DebugCommands_AdjustNumber(u32 change) {
    const DebugNumberKind *kind = &sDebugNumberKinds[sDebugNumber.kind];

    switch (change) {
    case DEBUG_NUMBER_STEP_PLUS:
        if (sDebugNumber.value == sDebugNumber.max) {
            sDebugNumber.value = kind->min;
        } else if (sDebugNumber.max - sDebugNumber.value < sDebugNumber.step) {
            sDebugNumber.value = sDebugNumber.max;
        } else {
            sDebugNumber.value += sDebugNumber.step;
        }
        break;
    case DEBUG_NUMBER_STEP_MINUS:
        if (sDebugNumber.value == kind->min) {
            sDebugNumber.value = sDebugNumber.max;
        } else if (sDebugNumber.value - kind->min < sDebugNumber.step) {
            sDebugNumber.value = kind->min;
        } else {
            sDebugNumber.value -= sDebugNumber.step;
        }
        break;
    case DEBUG_NUMBER_STEP_UP:
        if (sDebugNumber.step * 10 <= sDebugNumber.max - kind->min) {
            sDebugNumber.step *= 10;
        }
        break;
    case DEBUG_NUMBER_STEP_DOWN:
        if (sDebugNumber.step >= 10) {
            sDebugNumber.step /= 10;
        }
        break;
    }
}

static u32 DebugCommands_GiveKeyItems(GameData *gameData, HeapID heapId) {
    BagSave *bag = GameData_GetBag(gameData);
    u32 count = 0;
    u32 i;

    for (i = 0; i < NELEMS(sDebugKeyItems); i++) {
        if (!BagSave_CheckAmount(bag, sDebugKeyItems[i], 1, heapId) &&
            BagSave_AddItem(bag, sDebugKeyItems[i], 1, heapId)) {
            count++;
        }
    }
    return count;
}

// A species' forms, from its personal record: 1 for a species without forms and for none
static u32 DebugCommands_GetFormCount(u16 species) {
    u32 count;

    if (species == SPECIES_NONE) {
        return 1;
    }
    count = PML_PersonalGetParamSingle(species, 0, PERSONAL_FORM_COUNT);
    return count == 0 ? 1 : count;
}

// A Pokémon as PokePartyAdd makes one (scrcmd_pokemon.c): a random ability and sex, a Poké Ball, the met data of here
static u32 DebugCommands_GivePokemon(FieldScriptEnv *env, u16 species, u16 form, u16 level) {
    GameData *gameData = FieldScriptEnv_GetGameData(env);
    BoxPkmCreateParams params;

    WordSet_LoadSpeciesName(ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env)), 0, species);
    MI_CpuFill8(&params, 0, sizeof(BoxPkmCreateParams));
    params.heapId = FieldScriptEnv_GetHeapID(env);
    params.species = species;
    params.form = form;
    params.level = level;
    params.item = ITEM_NONE;
    params.ability = 2;
    params.sex = 2;
    params.param1C = 2;
    params.ball = ITEM_POKE_BALL;
    if (addPkmToParty(gameData, &params)) {
        return DEBUG_GIVE_PARTY;
    }
    if (GameData_AddBoxPkm(gameData, &params)) {
        return DEBUG_GIVE_BOX;
    }
    return DEBUG_GIVE_FULL;
}

// A season from 1 locks it and saves the mode it replaces, unless a lock already did; 0 sets the saved mode again
static void DebugCommands_SetSeason(GameData *gameData, u16 season) {
    u16 saved = PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_SAVED_SEASON_MODE);

    if (season == 0) {
        if (saved != DEBUG_OVERRIDE_OFF) {
            PaperWhite2_SetSeasonMode(gameData, saved);
            PaperWhite2_Debug_SetOverride(DEBUG_OVERRIDE_SAVED_SEASON_MODE, DEBUG_OVERRIDE_OFF);
        }
        return;
    }
    if (saved == DEBUG_OVERRIDE_OFF) {
        PaperWhite2_Debug_SetOverride(DEBUG_OVERRIDE_SAVED_SEASON_MODE, PaperWhite2_GetSeasonMode(gameData));
    }
    PaperWhite2_SetSeasonMode(gameData, SEASON_MODE_SPRING + season - 1);
}

// Sets the override, then the field's weather to the zone's with it, as FieldSetWeather does with the zone's own
static void DebugCommands_SetWeather(GameSystem *gsys, u16 weather) {
    Field *field = GSYS_GetField(gsys);
    u32 weatherId;

    PaperWhite2_Debug_SetOverride(DEBUG_OVERRIDE_WEATHER, weather == 0 ? DEBUG_OVERRIDE_OFF : weather - 1);
    weatherId = GetWeatherAll(gsys, Field_GetPlayerStateZoneID(field));
    FieldWeather_RequestChange(Field_GetWeatherSystem(field), weatherId);
    SetNowWeather(GSYS_GetGameData(gsys), weatherId);
}

static void DebugCommands_SetMoney(GameData *gameData, u32 money) {
    TrainerGameInfoSave *info = getTrainerCardDataBlkAddress(gameData);

    subCashFromTotal(info, getCash(info));
    addCashToTotal(info, money);
}

// The zone's fly spot, where Fly, Teleport and a blackout put the player (LoadZoneSpawnInfoCheckRail): a zone whose
// spot is 0, 0, 0 has none, and isn't warped to
static BOOL DebugCommands_HasFlySpot(u16 zoneId) {
    VecFx32 pos;

    if (IsZonesWithRailsArrayHasZoneID(zoneId)) {
        LoadZoneFlyPosRailCoords(zoneId, &pos);
    } else {
        LoadZoneFlyPosToVecFx32(zoneId, &pos);
    }
    return pos.x != 0 || pos.y != 0 || pos.z != 0;
}

// The warp to the zone's fly spot, as MapChangeFlyWarp makes it (Scrcmd_Mapchange_MapChangeFlyWarp), with a door's
// fades; FALSE for a zone without one. (A map change of Fly's, EventMapChange_CreateForFly, needs the screen faded out
// first, as Fly's event does)
static BOOL DebugCommands_Warp(GameSystem *gsys, u16 zoneId) {
    ZoneSpawnInfo spawn;

    if (!DebugCommands_HasFlySpot(zoneId)) {
        return FALSE;
    }
    LoadZoneSpawnInfoCheckRail(&spawn, zoneId);
    GameEvent_ChainNext(GSYS_GetNowEvent(gsys), EventMapChangeWarp_CreateGrid(gsys, GSYS_GetField(gsys), zoneId,
                                                                              &spawn.pos.vec, DIR_DOWN, FALSE));
    return TRUE;
}

// The Info message's words: 0 the zone, 1 its place name, 2 to 4 the position (x, y, z on a grid; the rail's line,
// front and side on rails), 5 the season mode, 6 the season, 7 the time of day, 8 the weather, 9 the follower
static BOOL DebugCommands_Info(FieldScriptEnv *env) {
    GameSystem *gsys = FieldScriptEnv_GetGameSystem(env);
    GameData *gameData = FieldScriptEnv_GetGameData(env);
    PlayerState *playerState = GameData_GetPlayerState(gameData);
    WordSet *wordSet = ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env));
    u16 zoneId = PlayerState_GetZoneID(playerState);
    u32 weather = GetNowWeather(gameData);
    u16 species = PaperWhite2_FollowingGetSpecies();
    BOOL rail = PlayerState_IsRail(playerState);
    RailPosition *railPos;
    s16 x;
    s16 y;
    s16 z;

    DebugCommands_SetWordNumber(env, 0, zoneId);
    loadLocationNameToStrbuf(wordSet, 1, ZoneData_GetPlaceNameID(zoneId));
    if (rail) {
        railPos = PlayerState_GetRailPos(playerState);
        DebugCommands_SetWordNumber(env, 2, railPos->componentId);
        DebugCommands_SetWordNumber(env, 3, railPos->posFront);
        DebugCommands_SetWordNumber(env, 4, railPos->posSide);
    } else {
        FieldPlayer_GetGPos(Field_GetPlayer(GSYS_GetField(gsys)), &x, &y, &z);
        DebugCommands_SetWordNumber(env, 2, x);
        DebugCommands_SetWordNumber(env, 3, y);
        DebugCommands_SetWordNumber(env, 4, z);
    }
    DebugCommands_SetWordText(env, 5, sDebugSeasonModeNames[PaperWhite2_GetSeasonMode(gameData)]);
    DebugCommands_SetWordText(env, 6, sDebugSeasonModeNames[SEASON_MODE_SPRING + GameData_GetSeason(gameData)]);
    DebugCommands_SetWordText(env, 7, sDebugDayPeriodNames[GetRealTimeDayPeriod(GameData_GetSeason(gameData))]);
    DebugCommands_SetWordText(env, 8, weather < WEATHER_MAX ? sDebugWeatherNames[weather] : Global10200_Text_DebugNone);
    if (species == 0) {
        DebugCommands_SetWordText(env, 9, Global10200_Text_DebugNone);
    } else {
        WordSet_LoadSpeciesName(wordSet, 9, species);
    }
    return rail;
}
// The context of the readout and of the samples: the world, the lead, the party and the field
static void DebugCommands_FillConditions(FieldScriptEnv *env, ConditionContext *ctx) {
    GameSystem *gsys = FieldScriptEnv_GetGameSystem(env);

    ConditionContext_Init(ctx);
    ConditionContext_FillGame(ctx, GSYS_GetGameData(gsys));
    if (GSYS_GetField(gsys) != NULL) {
        ConditionContext_FillField(ctx, GSYS_GetField(gsys));
    }
}

// A sample rule's name, its payload, or "none" for no rule
static void DebugCommands_SetWordRule(FieldScriptEnv *env, u32 index, const ConditionTable *table, s32 rule) {
    u32 size;
    const char *name;

    if (rule < 0) {
        DebugCommands_SetWordText(env, index, Global10200_Text_DebugNone);
        return;
    }
    name = Conditions_GetPayload(table, rule, &size);
    DebugCommands_SetWordAscii(env, index, size == 0 ? "?" : name);
}

static void DebugCommands_ConditionsWorld(FieldScriptEnv *env) {
    WordSet *wordSet = ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env));
    ConditionContext ctx;

    DebugCommands_FillConditions(env, &ctx);
    DebugCommands_SetWordText(env, 0, sDebugSeasonModeNames[SEASON_MODE_SPRING + ctx.season]);
    DebugCommands_SetWordText(env, 1, sDebugDayPeriodNames[ctx.period]);
    DebugCommands_SetWordText(env, 2,
                              ctx.weather < WEATHER_MAX ? sDebugWeatherNames[ctx.weather] : Global10200_Text_DebugNone);
    DebugCommands_SetWordNumber(env, 3, ctx.zone);
    loadLocationNameToStrbuf(wordSet, 4, ZoneData_GetPlaceNameID(ctx.zone));
    DebugCommands_SetWordNumber(env, 5, ctx.zoneParent);
    loadLocationNameToStrbuf(wordSet, 6, ZoneData_GetPlaceNameID(ctx.zoneParent));
    DebugCommands_SetWordAscii(env, 7, ctx.exterior ? "Outdoors" : "Indoors");
    DebugCommands_SetWordTerrain(env, 8, ctx.terrain);
    if (ctx.followerSpecies == 0) {
        DebugCommands_SetWordText(env, 9, Global10200_Text_DebugNone);
        DebugCommands_SetWordText(env, 10, Global10200_Text_DebugNone);
    } else {
        DebugCommands_SetWordTerrain(env, 9, ctx.followerTerrain);
        WordSet_LoadSpeciesName(wordSet, 10, ctx.followerSpecies);
    }
}

static BOOL DebugCommands_ConditionsParty(FieldScriptEnv *env) {
    WordSet *wordSet = ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env));
    ConditionContext ctx;

    DebugCommands_FillConditions(env, &ctx);
    DebugCommands_SetWordNumber(env, 5, ctx.partyLevel);
    DebugCommands_SetWordNumber(env, 6, ctx.scaledLevel);
    DebugCommands_SetWordNumber(env, 7, Conditions_ScaledLevelMin(ctx.scaledLevel, ctx.wildSpread));
    DebugCommands_SetWordNumber(env, 8, Conditions_ScaledLevelMax(ctx.scaledLevel, ctx.wildSpread));
    DebugCommands_SetWordNumber(env, 9, ctx.zoneLoadCounter);
    DebugCommands_SetWordHex(env, 10, ctx.loadSeed, HEX_DIGITS_SEED);
    DebugCommands_SetWordNumber(env, 11, ctx.dayNumber);
    DebugCommands_SetWordHex(env, 12, ctx.daySeed, HEX_DIGITS_SEED);
    if (!(ctx.filled & CONDITION_CONTEXT_SUBJECT)) {
        DebugCommands_SetWordText(env, 0, Global10200_Text_DebugNone);
        DebugCommands_SetWordNumber(env, 1, 0);
        DebugCommands_SetWordNumber(env, 2, 0);
        DebugCommands_SetWordAscii(env, 3, "-");
        DebugCommands_SetWordAscii(env, 4, "-");
        return FALSE;
    }
    WordSet_LoadSpeciesName(wordSet, 0, ctx.species);
    DebugCommands_SetWordNumber(env, 1, ctx.level);
    DebugCommands_SetWordNumber(env, 2, ctx.hpPercent);
    DebugCommands_SetWordAscii(env, 3, sDebugStatusNames[ctx.status]);
    loadNatureToStrbuf(wordSet, 4, ctx.nature);
    return TRUE;
}

static u32 DebugCommands_ConditionsRules(FieldScriptEnv *env, u32 first) {
    ConditionTable *table = Conditions_LoadTable(CONDITION_TABLE_MEMBER_DEBUG_SAMPLES, FieldScriptEnv_GetHeapID(env));
    ConditionContext ctx;
    u32 rng = GFL_RandomLC(0);
    u32 i;

    if (table == NULL) {
        return 0;
    }
    DebugCommands_FillConditions(env, &ctx);
    for (i = 0; i < CONDITIONS_RULES_PER_PAGE && first + i < table->ruleCount; i++) {
        DebugCommands_SetWordRule(env, i * 2, table, first + i);
        DebugCommands_SetWordText(env, i * 2 + 1,
                                  Conditions_MatchRule(table, first + i, &ctx, &rng) ? Global10200_Text_DebugMatch
                                                                                     : Global10200_Text_DebugNoMatch);
    }
    GFL_HeapFree(table);
    return i;
}

static void DebugCommands_ConditionsPick(FieldScriptEnv *env) {
    ConditionTable *table = Conditions_LoadTable(CONDITION_TABLE_MEMBER_DEBUG_SAMPLES, FieldScriptEnv_GetHeapID(env));
    ConditionContext ctx;
    u32 seed;
    u32 rng;

    DebugCommands_FillConditions(env, &ctx);
    seed = Conditions_Seed(&ctx, CONDITION_SEED_CHECK, 0);
    DebugCommands_SetWordHex(env, 1, seed, HEX_DIGITS_SEED);
    DebugCommands_SetWordHex(env, 4, Conditions_Seed(&ctx, CONDITION_SEED_LOAD, 1), HEX_DIGITS_SEED);
    if (table == NULL) {
        DebugCommands_SetWordRule(env, 0, NULL, -1);
        DebugCommands_SetWordRule(env, 2, NULL, -1);
        DebugCommands_SetWordRule(env, 3, NULL, -1);
        return;
    }
    rng = seed;
    DebugCommands_SetWordRule(env, 0, table, Conditions_Select(table, &ctx, table->share, &rng, NULL));
    // The load seed's pick twice, from the same start, so the same rule: a spawn's pick holds within a zone load
    rng = Conditions_Seed(&ctx, CONDITION_SEED_LOAD, 0);
    DebugCommands_SetWordRule(env, 2, table, Conditions_Select(table, &ctx, table->share, &rng, NULL));
    rng = Conditions_Seed(&ctx, CONDITION_SEED_LOAD, 0);
    DebugCommands_SetWordRule(env, 3, table, Conditions_Select(table, &ctx, table->share, &rng, NULL));
    GFL_HeapFree(table);
}

// The follower's species, its steps, its total steps and its waiting item, or "none"
static BOOL DebugCommands_FollowerWords(FieldScriptEnv *env, Field *field) {
    WordSet *wordSet = ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env));
    FollowingRecord record;
    u16 species;

    if (!FollowingDebug_GetRecord(field, &record, &species)) {
        return FALSE;
    }
    WordSet_LoadSpeciesName(wordSet, FOLLOWER_WORD_SPECIES, species);
    DebugCommands_SetWordNumber(env, FOLLOWER_WORD_STEPS, record.steps);
    DebugCommands_SetWordNumber(env, FOLLOWER_WORD_TOTAL, record.totalSteps);
    if (record.itemWaiting != ITEM_NONE) {
        loadItemNameToStrbuf(wordSet, FOLLOWER_WORD_ITEM, record.itemWaiting);
    } else {
        DebugCommands_SetWordText(env, FOLLOWER_WORD_ITEM, Global10200_Text_DebugNone);
    }
    return TRUE;
}

// The rules that would be chosen now: a rule's name, or "none"
// The wanderers' states' names, by WANDERER_* (idle says nothing)
static const char *const sDebugWandererStates[] = { "",          ", loading", ", rising", "",
                                                    ", walking", ", sinking", ", touched" };

// A number's digits after text, in ASCII; where it ends
static char *DebugCommands_AppendNumber(char *text, u32 number) {
    char digits[10];
    u32 count = 0;

    do {
        digits[count++] = (char)('0' + number % 10);
        number /= 10;
    } while (number != 0);
    while (count != 0) {
        *text++ = digits[--count];
    }
    *text = '\0';
    return text;
}

static char *DebugCommands_AppendText(char *text, const char *more) {
    while (*more != '\0') {
        *text++ = *more++;
    }
    *text = '\0';
    return text;
}

// The wanderers' words (DEBUG_ACTION_WANDERER_WORDS)
static void DebugCommands_WandererWords(FieldScriptEnv *env) {
    WordSet *wordSet = ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env));
    u32 count = 0;
    u32 i;

    for (i = 0; i < WANDERERS_MAX; i++) {
        WandererInfo info;
        char details[ASCII_WORD_LENGTH];
        char *end = details;

        details[0] = '\0';
        if (PaperWhite2_WanderersGetInfo(i, &info)) {
            count++;
            WordSet_LoadSpeciesName(wordSet, 1 + 2 * i, info.species);
            end = DebugCommands_AppendText(end, "Lv. ");
            end = DebugCommands_AppendNumber(end, info.level);
            if (info.shiny) {
                end = DebugCommands_AppendText(end, ", shiny");
            }
            DebugCommands_AppendText(end, sDebugWandererStates[info.state]);
        } else {
            DebugCommands_SetWordText(env, 1 + 2 * i, Global10200_Text_DebugNone);
        }
        DebugCommands_SetWordAscii(env, 2 + 2 * i, details);
    }
    DebugCommands_SetWordNumber(env, 0, count);
}

// The spawn groups' lines (DEBUG_ACTION_SPAWN_GROUPS): "Group 3: 2/4 can, picked 1", or "picked nobody"
static u32 DebugCommands_SpawnGroups(FieldScriptEnv *env, u32 first) {
    SpawnsGroupInfo infos[CONDITIONS_RULES_PER_PAGE];
    u32 count = Spawns_GetGroupInfo(FieldScriptEnv_GetGameSystem(env), FieldScriptEnv_GetHeapID(env), first, infos,
                                    CONDITIONS_RULES_PER_PAGE);
    u32 i;

    for (i = 0; i < count; i++) {
        char line[ASCII_WORD_LENGTH];
        char *end = DebugCommands_AppendText(line, "Group ");

        end = DebugCommands_AppendNumber(end, infos[i].group);
        end = DebugCommands_AppendText(end, ": ");
        end = DebugCommands_AppendNumber(end, infos[i].holding);
        end = DebugCommands_AppendText(end, "/");
        end = DebugCommands_AppendNumber(end, infos[i].members);
        end = DebugCommands_AppendText(end, " can, picked ");
        if (infos[i].picked == SPAWNS_GROUP_PICKED_NOBODY) {
            DebugCommands_AppendText(end, "nobody");
        } else {
            DebugCommands_AppendNumber(end, infos[i].picked);
        }
        DebugCommands_SetWordAscii(env, i, line);
    }
    return count;
}

// The record ids of a room bit list, as many as fit in the line after end
static void DebugCommands_AppendRoomBits(char *line, char *end, const u8 *bits) {
    u32 i;

    for (i = 0; i < ENTRALINK_RECORDS_ROOMS_MAX; i++) {
        if (!((bits[i / 8] >> (i % 8)) & 1)) {
            continue;
        }
        if (end - line > ASCII_WORD_LENGTH - 8) {
            DebugCommands_AppendText(end, "...");
            return;
        }
        end = DebugCommands_AppendNumber(end, i);
        end = DebugCommands_AppendText(end, " ");
    }
}

static u32 DebugCommands_CountRoomBits(const u8 *bits) {
    u32 count = 0;
    u32 i;

    for (i = 0; i < ENTRALINK_RECORDS_ROOMS_MAX; i++) {
        count += (bits[i / 8] >> (i % 8)) & 1;
    }
    return count;
}

// A species and form as "#species/form"
static char *DebugCommands_AppendSpecies(char *text, u32 species, u32 form) {
    text = DebugCommands_AppendText(text, "#");
    text = DebugCommands_AppendNumber(text, species);
    text = DebugCommands_AppendText(text, "/");
    return DebugCommands_AppendNumber(text, form);
}

// A card's ID by its key, or ENTRALINK_BUFF_NONE
static u32 DebugCommands_FindBuff(u32 key) {
    u32 buff;

    for (buff = 0; buff < ENTRALINK_BUFF_COUNT; buff++) {
        if (EntralinkBuffs_GetEntry(buff)->key == key) {
            return buff;
        }
    }
    return ENTRALINK_BUFF_NONE;
}

// A line of the records' readout: the run's records, the rooms, each boss beaten, the codex and each of its entries,
// the cards seen and taken and each card taken, and the hall of fame. FALSE past the last
static BOOL DebugCommands_RecordsLine(const EntralinkProgress *progress, u32 index, char *line) {
    const EntralinkRecords *records = &progress->records;
    const EntralinkRecordEntry *entry;
    const EntralinkHallMon *mon;
    char *end = line;
    u32 count;
    u32 seen = 0;
    u32 taken = 0;
    u32 i;

    *line = '\0';
    switch (index) {
    case 0:
        end = DebugCommands_AppendText(end, "Runs ");
        end = DebugCommands_AppendNumber(end, records->runsStarted);
        end = DebugCommands_AppendText(end, ", won ");
        DebugCommands_AppendNumber(end, progress->runsCompleted);
        return TRUE;
    case 1:
        end = DebugCommands_AppendText(end, "Win streak ");
        end = DebugCommands_AppendNumber(end, records->winStreak);
        end = DebugCommands_AppendText(end, ", best ");
        DebugCommands_AppendNumber(end, records->bestWinStreak);
        return TRUE;
    case 2:
        end = DebugCommands_AppendText(end, "Deepest: place ");
        end = DebugCommands_AppendNumber(end, records->deepestPlace);
        end = DebugCommands_AppendText(end, ", round ");
        DebugCommands_AppendNumber(end, records->deepestRound);
        return TRUE;
    case 3:
        end = DebugCommands_AppendText(end, "Shards earned ");
        DebugCommands_AppendNumber(end, records->shardsEarned);
        return TRUE;
    case 4:
        end = DebugCommands_AppendText(end, "Fewest turns of a win ");
        DebugCommands_AppendNumber(end, records->bestWinTurns);
        return TRUE;
    case 5:
        end = DebugCommands_AppendText(end, "Hit ");
        end = DebugCommands_AppendNumber(end, records->bestHit.damage);
        end = DebugCommands_AppendText(end, " ");
        end = DebugCommands_AppendSpecies(end, records->bestHit.species, records->bestHit.form);
        end = DebugCommands_AppendText(end, " move ");
        end = DebugCommands_AppendNumber(end, records->bestHit.move);
        DebugCommands_AppendText(end, records->bestHit.critical ? " crit" : "");
        return TRUE;
    case 6:
        end = DebugCommands_AppendText(end, "Rooms seen ");
        end = DebugCommands_AppendNumber(end, DebugCommands_CountRoomBits(records->roomsDiscovered));
        end = DebugCommands_AppendText(end, ", done ");
        DebugCommands_AppendNumber(end, DebugCommands_CountRoomBits(records->roomsBeaten));
        return TRUE;
    case 7:
        DebugCommands_AppendRoomBits(line, DebugCommands_AppendText(end, "Seen: "), records->roomsDiscovered);
        return TRUE;
    case 8:
        DebugCommands_AppendRoomBits(line, DebugCommands_AppendText(end, "Done: "), records->roomsBeaten);
        return TRUE;
    }
    index -= 9;
    for (i = 0; i < ENTRALINK_RECORDS_BOSSES_MAX; i++) {
        entry = &records->bosses[i];
        if (entry->key != 0 && index-- == 0) {
            end = DebugCommands_AppendText(end, "Boss room ");
            end = DebugCommands_AppendNumber(end, entry->key - 1);
            end = DebugCommands_AppendText(end, ": ");
            end = DebugCommands_AppendNumber(end, entry->count);
            end = DebugCommands_AppendText(end, "x, best ");
            end = DebugCommands_AppendNumber(end, records->bossBestTurns[i]);
            DebugCommands_AppendText(end, " turns");
            return TRUE;
        }
    }
    count = EntralinkRecords_GetCodexCount();
    if (index-- == 0) {
        end = DebugCommands_AppendText(end, "Codex: ");
        end = DebugCommands_AppendNumber(end, count);
        DebugCommands_AppendText(end, " species and forms");
        return TRUE;
    }
    for (i = 0; i < ENTRALINK_RECORDS_CODEX_MAX; i++) {
        entry = &records->codex[i];
        if (entry->key != 0 && index-- == 0) {
            end = DebugCommands_AppendSpecies(end, ENTRALINK_RECORDS_CODEX_SPECIES(entry->key),
                                              ENTRALINK_RECORDS_CODEX_FORM(entry->key));
            end = DebugCommands_AppendText(end, (entry->flags & ENTRALINK_RECORD_TAKEN) ? ": caught, " : ": met, ");
            end = DebugCommands_AppendNumber(end, entry->count);
            DebugCommands_AppendText(end, " beaten");
            return TRUE;
        }
    }
    for (i = 0; i < ENTRALINK_RECORDS_CARDS_MAX; i++) {
        seen += (records->cards[i].flags & ENTRALINK_RECORD_SEEN) != 0;
        taken += (records->cards[i].flags & ENTRALINK_RECORD_TAKEN) != 0;
    }
    if (index-- == 0) {
        end = DebugCommands_AppendText(end, "Cards seen ");
        end = DebugCommands_AppendNumber(end, seen);
        end = DebugCommands_AppendText(end, ", taken ");
        DebugCommands_AppendNumber(end, taken);
        return TRUE;
    }
    for (i = 0; i < ENTRALINK_RECORDS_CARDS_MAX; i++) {
        entry = &records->cards[i];
        if ((entry->flags & ENTRALINK_RECORD_TAKEN) && index-- == 0) {
            end = DebugCommands_AppendText(end, "Card ");
            end = DebugCommands_AppendNumber(end, DebugCommands_FindBuff(entry->key));
            end = DebugCommands_AppendText(end, " taken ");
            end = DebugCommands_AppendNumber(end, entry->count);
            DebugCommands_AppendText(end, "x");
            return TRUE;
        }
    }
    if (index-- == 0) {
        end = DebugCommands_AppendText(end, "Hall of fame: ");
        end = DebugCommands_AppendNumber(end, records->bestWinTurns);
        DebugCommands_AppendText(end, " turns");
        return TRUE;
    }
    for (i = 0; i < ENTRALINK_RECORDS_HALL_MONS; i++) {
        mon = &records->hallMons[i];
        if (mon->species != 0 && index-- == 0) {
            end = DebugCommands_AppendSpecies(end, mon->species, mon->form);
            end = DebugCommands_AppendText(end, mon->shiny ? " shiny, item " : ", item ");
            DebugCommands_AppendNumber(end, mon->item);
            return TRUE;
        }
    }
    if (index-- == 0) {
        end = DebugCommands_AppendText(end, "Golds:");
        for (i = 0; i < ENTRALINK_RECORDS_HALL_GOLDS; i++) {
            if (records->hallGolds[i].key != 0) {
                end = DebugCommands_AppendText(end, " ");
                end = DebugCommands_AppendNumber(end, DebugCommands_FindBuff(records->hallGolds[i].key));
                end = DebugCommands_AppendText(end, "/");
                end = DebugCommands_AppendNumber(end, records->hallGolds[i].rank);
            }
        }
        return TRUE;
    }
    return FALSE;
}

// A page of the records' readout in words 0 to RECORDS_PAGE_LINES - 1 (DEBUG_ACTION_RECORDS_PAGE); FALSE past the last
// The party's status condition by its bits (the sleep's turns, then poison, burn, freeze, paralysis, toxic)
static const char *DebugCommands_StatusName(u32 status) {
    if (status & 7) {
        return ", asleep";
    }
    if (status & 0x80) {
        return ", bad poison";
    }
    if (status & 8) {
        return ", poisoned";
    }
    if (status & 0x10) {
        return ", burned";
    }
    if (status & 0x20) {
        return ", frozen";
    }
    if (status & 0x40) {
        return ", paralyzed";
    }
    return "";
}

// The roamers' list (DEBUG_ACTION_ROAMERS_PAGE): for each roamer of the page, its species, its route's place name (or
// none) and its state in words 3n to 3n + 2: its HP (full, or what is left), status and minutes until it moves, or
// knocked out, caught, not released (at most 34 characters). The clocks are counted first, as a zone change counts them
static BOOL DebugCommands_RoamersPage(FieldScriptEnv *env, u32 page) {
    GameData *gameData = FieldScriptEnv_GetGameData(env);
    WordSet *wordSet = ScriptWork_GetWordSet(FieldScriptEnv_GetScriptWork(env));
    RoamersSave *save;
    u32 i;

    if (page * ROAMERS_PAGE_ROAMERS >= ROAMERS_COUNT) {
        return FALSE;
    }
    if (page == 0) {
        PaperWhite2_Roamers_OnZoneChange(gameData, PlayerState_GetZoneID(GameData_GetPlayerState(gameData)));
    }
    save = Roamers_GetSave(gameData);
    for (i = 0; i < ROAMERS_PAGE_ROAMERS; i++) {
        u32 slot = page * ROAMERS_PAGE_ROAMERS + i;
        const Roamer *roamer = &save->roamers[slot];
        char line[ASCII_WORD_LENGTH];
        char *end = line;

        line[0] = '\0';
        if (slot >= ROAMERS_COUNT) {
            DebugCommands_SetWordAscii(env, 3 * i, "");
            DebugCommands_SetWordAscii(env, 3 * i + 1, "");
            DebugCommands_SetWordAscii(env, 3 * i + 2, "");
            continue;
        }
        WordSet_LoadSpeciesName(wordSet, 3 * i, Roamers_GetData(slot)->species);
        if (roamer->state == ROAMER_STATE_ROAMING && roamer->zone != ROAMERS_ZONE_NONE) {
            loadLocationNameToStrbuf(wordSet, 3 * i + 1, ZoneData_GetPlaceNameID(roamer->zone));
        } else {
            DebugCommands_SetWordText(env, 3 * i + 1, Global10200_Text_DebugNone);
        }
        switch (roamer->state) {
        case ROAMER_STATE_UNRELEASED:
            DebugCommands_AppendText(end, "not released");
            break;
        case ROAMER_STATE_KNOCKED_OUT:
            DebugCommands_AppendText(end, "knocked out, back tomorrow");
            break;
        case ROAMER_STATE_CAUGHT:
            DebugCommands_AppendText(end, "caught");
            break;
        default:
            if (roamer->hp == ROAMERS_HP_FULL) {
                end = DebugCommands_AppendText(end, "HP full");
            } else {
                end = DebugCommands_AppendText(end, "HP ");
                end = DebugCommands_AppendNumber(end, roamer->hp);
            }
            end = DebugCommands_AppendText(end, DebugCommands_StatusName(roamer->status));
            end = DebugCommands_AppendText(end, ", ");
            end = DebugCommands_AppendNumber(end, (roamer->timer + 59) / 60);
            end = DebugCommands_AppendText(end, " min");
            if (roamer->flags & ROAMER_FLAG_SEEN) {
                DebugCommands_AppendText(end, ", seen");
            }
            break;
        }
        DebugCommands_SetWordAscii(env, 3 * i + 2, line);
    }
    return TRUE;
}

// The field's weather again, with the debug menu's weather override as it is, for a roamer that came or went
static void DebugCommands_RefreshWeather(GameSystem *gsys) {
    u32 weather = PaperWhite2_Debug_GetOverride(DEBUG_OVERRIDE_WEATHER);

    DebugCommands_SetWeather(gsys, weather == DEBUG_OVERRIDE_OFF ? 0 : weather + 1);
}

static BOOL DebugCommands_RecordsPage(FieldScriptEnv *env, u32 page) {
    const EntralinkProgress *progress = EntralinkProgress_Get(GameData_GetSaveControl(FieldScriptEnv_GetGameData(env)));
    char line[ASCII_WORD_LENGTH];
    BOOL any = FALSE;
    u32 i;

    for (i = 0; i < RECORDS_PAGE_LINES; i++) {
        if (DebugCommands_RecordsLine(progress, page * RECORDS_PAGE_LINES + i, line)) {
            any = TRUE;
        } else {
            line[0] = '\0';
        }
        DebugCommands_SetWordAscii(env, i, line);
    }
    return any;
}

// The Memory page's words (DEBUG_ACTION_MEMORY_WORDS)
static void DebugCommands_MemoryWords(FieldScriptEnv *env, Field *field) {
    FldBillboardCacheStats cache;
    VramStats vram;

    FldBillboardActor_GetCacheStats(field->actorSystem, &cache);
    PaperWhite2_VramStats_Get(&vram);
    DebugCommands_SetWordNumber(env, 0, cache.used);
    DebugCommands_SetWordNumber(env, 1, cache.count);
    DebugCommands_SetWordNumber(env, 2, cache.onDemand);
    DebugCommands_SetWordNumber(env, 3, vram.spritePeak);
    DebugCommands_SetWordNumber(env, 4, vram.spriteDropped);
    DebugCommands_SetWordNumber(env, 5, vram.texUsed / 1024);
    DebugCommands_SetWordNumber(env, 6, vram.texPeak / 1024);
    DebugCommands_SetWordNumber(env, 7, PaperWhite2_VramStats_LargestFreeTex() / 1024);
    DebugCommands_SetWordNumber(env, 8, vram.texFailed);
    DebugCommands_SetWordNumber(env, 9, vram.texTotal / 1024);
    DebugCommands_SetWordNumber(env, 10, vram.plttUsed);
    DebugCommands_SetWordNumber(env, 11, vram.plttPeak);
    DebugCommands_SetWordNumber(env, 12, PaperWhite2_VramStats_LargestFreePltt());
    DebugCommands_SetWordNumber(env, 13, vram.plttFailed);
    DebugCommands_SetWordNumber(env, 14, vram.plttTotal);
    DebugCommands_SetWordNumber(env, 15, cache.billboards);
    DebugCommands_SetWordNumber(env, 16, cache.billboardCount);
    DebugCommands_SetWordNumber(env, 17, cache.materials);
    DebugCommands_SetWordNumber(env, 18, cache.materialCount);
}

static BOOL DebugCommands_FollowerRules(FieldScriptEnv *env, Field *field) {
    static const u8 tables[] = { FOLLOWING_TABLE_AMBIENT, FOLLOWING_TABLE_PICKUP };
    const char *name;
    u32 priority;
    u32 matches;
    s32 rule;
    u32 i;

    rule = FollowingDebug_GetRule(field, FOLLOWING_TABLE_TALK, &name, &priority, &matches);
    if (rule == -2) {
        return FALSE;
    }
    if (rule < 0) {
        DebugCommands_SetWordText(env, 0, Global10200_Text_DebugNone);
    } else {
        DebugCommands_SetWordAscii(env, 0, name);
    }
    DebugCommands_SetWordNumber(env, 1, priority);
    DebugCommands_SetWordNumber(env, 2, matches);
    for (i = 0; i < NELEMS(tables); i++) {
        if (FollowingDebug_GetRule(field, tables[i], &name, &priority, &matches) < 0) {
            DebugCommands_SetWordText(env, 3 + i, Global10200_Text_DebugNone);
        } else {
            DebugCommands_SetWordAscii(env, 3 + i, name);
        }
    }
    return TRUE;
}

// The flag watch's change in words: which of how many (0, 1), the flag and its state (2, 3), the checkpoint, zone and
// frame (4 to 6), a command's script, command and offset (7 to 9), and the other flags and variables that changed
// with it (10 to 14). 0 where there's no such change, with the watched flag in word 0 and the count in word 1
static u32 DebugCommands_FlagWatchEntry(FieldScriptEnv *env, u32 index) {
    const FlagWatchEntry *entry = PaperWhite2_FlagWatch_GetEntry(index);

    if (entry == NULL) {
        DebugCommands_SetWordNumber(env, 0, PaperWhite2_FlagWatch_GetFlag());
        DebugCommands_SetWordNumber(env, 1, PaperWhite2_FlagWatch_GetCount());
        return 0;
    }
    DebugCommands_SetWordNumber(env, 0, index + 1);
    DebugCommands_SetWordNumber(env, 1, PaperWhite2_FlagWatch_GetCount());
    DebugCommands_SetWordNumber(env, 2, PaperWhite2_FlagWatch_GetFlag());
    DebugCommands_SetWordOnOff(env, 3, entry->on);
    DebugCommands_SetWordText(env, 4, sDebugWatchStageNames[entry->stage]);
    DebugCommands_SetWordNumber(env, 5, entry->zone);
    DebugCommands_SetWordNumber(env, 6, entry->frame);
    DebugCommands_SetWordNumber(env, 7, entry->script);
    DebugCommands_SetWordHex(env, 8, entry->command, HEX_DIGITS);
    DebugCommands_SetWordHex(env, 9, entry->offset, HEX_DIGITS);
    DebugCommands_SetWordNumber(env, 10, entry->otherFlags);
    DebugCommands_SetWordNumber(env, 11, entry->firstFlag);
    DebugCommands_SetWordNumber(env, 12, entry->lastFlag);
    DebugCommands_SetWordNumber(env, 13, entry->otherVars);
    DebugCommands_SetWordHex(env, 14, entry->firstVar, HEX_DIGITS);
    return entry->stage == FLAG_WATCH_STAGE_COMMAND && entry->script != FLAG_WATCH_NO_SCRIPT ? 2 : 1;
}
#endif
