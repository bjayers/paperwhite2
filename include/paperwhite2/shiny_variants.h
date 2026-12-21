#ifndef PAPERWHITE2_SHINY_VARIANTS_H
#define PAPERWHITE2_SHINY_VARIANTS_H

#include "types.h"
#include "struct_decls.h"

// Paper White 2: alternate shiny palettes, up to SHINY_VARIANTS_MAX shinies a battle group: its shiny.pal and
// shiny_2.pal on (src/paperwhite2/main/paperwhite2_shiny_variants.c, docs/paperwhite2/design/shiny-palettes.md). A
// shiny individual shows one of them for life, picked by weight from its PID's second byte, which palette variation
// also reads and nothing in game rewrites; its battle sprite, icons and overworld sprite all show the same one. The
// weights are res/pokemon/<group>/shiny_variants.json's, which tools/paperwhite2/shiny_variants.py writes into
// paperwhite2/shiny_variants_config.h; the alternates' colours are a member of the icon archive
// (ICON_BATTLE_VARIANTS_MEMBER) and of the field actors' model table (FOLLOWING_PALETTES_FILE)

// A Pokémon's shiny variant, as the icon and actor palette functions take it: not shiny, shiny.pal, then shiny_2.pal
// and on to the last
#define SHINY_VARIANT_NONE 0
#define SHINY_VARIANT_FIRST 1
#define SHINY_VARIANT_FIRST_ALTERNATE 2
#define SHINY_VARIANTS_MAX 4
// The alternates a group has at most, after shiny.pal
#define SHINY_VARIANT_ALTERNATES (SHINY_VARIANTS_MAX - 1)

// The variant (SHINY_VARIANT_FIRST to count) a shiny individual's PID picks, by the limits between its count variants
// (count - 1 of them): the PID's second byte mixed, then counted against the limits (shiny_variants.py has the formula)
u32 PaperWhite2_PickShinyVariant(u32 personality, u32 count, const u8 *limits);
// How many shinies the species' form has: 1 unless its battle group has alternates
u32 PaperWhite2_GetShinyVariantCount(u32 species, u32 form);
// The variant that a shiny individual of the species' form shows
u32 PaperWhite2_GetShinyVariant(u32 species, u32 form, u32 personality);
// A Pokémon's variant: SHINY_VARIANT_NONE unless it is shiny and not an egg
u32 PaperWhite2_GetShinyVariantOfPkm(BoxPkm *pkm);
// For a palette just read from the battle sprites' archive (member paletteFile of GetPokemonGraphicsARCID's): where it
// is a shiny palette whose group has alternates and the individual's PID picks one, its 16 colours are replaced by the
// alternate's. TRUE where they were
BOOL PaperWhite2_ApplyShinyVariant(u16 *colours, u32 paletteFile, u32 personality);

#endif // PAPERWHITE2_SHINY_VARIANTS_H
