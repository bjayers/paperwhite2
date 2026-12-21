#include "types.h"
#include "constants/arc.h"
#include "constants/pokemon.h"
#include "gfl/arc.h"
#include "paperwhite2/icon_palettes.h"
#include "paperwhite2/shiny_variants.h"
#include "paperwhite2/shiny_variants_config.h"
#include "pml/poke_graphic.h"
#include "pml/poke_party.h"

// Paper White 2: alternate shiny palettes (include/paperwhite2/shiny_variants.h,
// docs/paperwhite2/design/shiny-palettes.md)

// The pick's mixing of the PID's second byte, so that a variant doesn't always take one end of palette variation,
// which reads the same byte: both steps are bijections of the byte (tools/paperwhite2/shiny_variants.py)
#define SHINY_VARIANT_MIX_XOR 0x4a
#define SHINY_VARIANT_MIX_MULTIPLIER 157
#define SHINY_VARIANT_MIX_SHIFT 2

// A battle group with alternates: its shiny palette's member of the battle sprites' archive, how many shinies it has,
// the limits between them, and its first alternate among the battle alternates of ICON_BATTLE_VARIANTS_MEMBER
typedef struct {
    u16 paletteFile;
    u8 count;
    u8 limits[SHINY_VARIANT_ALTERNATES];
    u16 firstAlternate;
} ShinyVariantGroup;

// By paletteFile, ended by 0xffff, which no member reaches
static const ShinyVariantGroup sGroups[] = PAPERWHITE2_SHINY_VARIANT_TABLE;

static const ShinyVariantGroup *FindGroup(u32 paletteFile) {
    const ShinyVariantGroup *group = sGroups;

    while (group->paletteFile < paletteFile) {
        group++;
    }
    return group->paletteFile == paletteFile ? group : NULL;
}

// The group of a species' form, from its shiny palette's member as the sprites load it
static const ShinyVariantGroup *FindGroupOf(u32 species, u32 form) {
    return FindGroup(
        GetPokemonPaletteDataNo(GetPokemonGraphicsARCID(), species, form, GENDER_MALE, TRUE, POKEGRA_DIR_FRONT, FALSE));
}

u32 PaperWhite2_PickShinyVariant(u32 personality, u32 count, const u8 *limits) {
    u32 mixed = (((personality >> 8) & 0xff) ^ SHINY_VARIANT_MIX_XOR) * SHINY_VARIANT_MIX_MULTIPLIER & 0xff;
    u32 variant = SHINY_VARIANT_FIRST;
    u32 i;

    mixed ^= mixed >> SHINY_VARIANT_MIX_SHIFT;
    for (i = 0; i + 1 < count; i++) {
        if (limits[i] <= mixed) {
            variant++;
        }
    }
    return variant;
}

u32 PaperWhite2_GetShinyVariantCount(u32 species, u32 form) {
    const ShinyVariantGroup *group = FindGroupOf(species, form);

    return group != NULL ? group->count : 1;
}

u32 PaperWhite2_GetShinyVariant(u32 species, u32 form, u32 personality) {
    const ShinyVariantGroup *group = FindGroupOf(species, form);

    if (group == NULL) {
        return SHINY_VARIANT_FIRST;
    }
    return PaperWhite2_PickShinyVariant(personality, group->count, group->limits);
}

u32 PaperWhite2_GetShinyVariantOfPkm(BoxPkm *pkm) {
    BOOL wasEncrypted = PML_PkmDecrypt(pkm);
    u32 variant = SHINY_VARIANT_NONE;

    if (PML_PkmIsRare(pkm) && !PML_PkmGetParam(pkm, PKM_PARAM_IS_EGG, NULL)) {
        variant = PaperWhite2_GetShinyVariant(PML_PkmGetParam(pkm, PKM_PARAM_SPECIES, NULL),
                                              PML_PkmGetParam(pkm, PKM_PARAM_FORM, NULL),
                                              PML_PkmGetParam(pkm, PKM_PARAM_PID, NULL));
    }
    PML_PkmReEncrypt(pkm, wasEncrypted);
    return variant;
}

BOOL PaperWhite2_ApplyShinyVariant(u16 *colours, u32 paletteFile, u32 personality) {
    const ShinyVariantGroup *group = FindGroup(paletteFile);
    u32 variant;

    if (group == NULL) {
        return FALSE;
    }
    variant = PaperWhite2_PickShinyVariant(personality, group->count, group->limits);
    if (variant < SHINY_VARIANT_FIRST_ALTERNATE) {
        return FALSE;
    }
    GFL_ArcSysReadRange(colours, ARCID_POKEICON, ICON_BATTLE_VARIANTS_MEMBER,
                        ICON_VARIANTS_HEADER_SIZE + (group->firstAlternate + variant - SHINY_VARIANT_FIRST_ALTERNATE) *
                                                        ICON_BATTLE_COLOURS * sizeof(u16),
                        ICON_BATTLE_COLOURS * sizeof(u16));
    return TRUE;
}
