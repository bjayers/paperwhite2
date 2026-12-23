#include "types.h"
#include "field/field_actor.h"
#include "field/field_actor_internal.h"
#include "gfl/arc.h"
#include "gfl/billboard_actor.h"
#include "gfl/g3d.h"
#include "nitro/gx.h"
#include "nitro/mi.h"
#include "nnsys/gfd.h"
#include "paperwhite2/actor_palettes.h"
#include "paperwhite2/following.h"
#include "paperwhite2/palette_variation.h"
#include "paperwhite2/shiny_variants.h"

// Paper White 2: field billboards with a palette of their own (paperwhite2/actor_palettes.h,
// docs/paperwhite2/design/palette-variation.md). The field's sprites share one material an object code, and so one
// palette: every wanderer of a species, and the follower, looked alike. A slot's billboard draws a copy of its material
// instead, the same texture VRAM with a 16-colour palette of its own, its sprite's colours varied by its PID. The
// sprite's colours are kept as its sheet loads (a trimmed sheet keeps no palette in main memory, and palette VRAM
// can't be read back): those of every follower sprite, and of the sprites the slots wait for. A slot whose sprite's
// colours aren't kept (loaded before it was wanted, its colours since replaced by others') reads them from the sheet's
// file in the archive, its palette only. A follower code's colours are its row's battle palette, normal or shiny, which
// the build writes into the model table (FOLLOWING_PALETTES_FILE, docs/paperwhite2/design/follower-palette-remap.md):
// the sheet's indices are the battle palette's, so a shiny follower or wanderer shows its normal row's sheet in the
// shiny colours, or in the alternate shiny palette its PID picks where its group has alternates
// (paperwhite2/shiny_variants.h). A walking Pokémon sheet's code (OBJ_CODE_POKEMON_*, a wanderer's walking sprite) has
// its group's pair in the same member, found by code, so that it shows shiny too

// The colours of a sprite's palette (a 16-colour texture's)
#define ACTOR_PALETTE_COLORS 16
// How many sprites' colours are kept, the oldest replaced first unless a slot shows it
#define ACTOR_PALETTE_CAPTURES 8
// A freed copy's palette VRAM's field frames held (PaperWhite2_ActorPalettes_Tick): the frame it went in, drawn without
// it, then one more for a frame that takes longer; and how many are held at once, two a slot
#define ACTOR_PALETTE_HOLD_FRAMES 3
#define ACTOR_PALETTE_HELD (2 * ACTOR_PALETTES)
// The kind of a G3D file's texture block, "TEX0"
#define ACTOR_PALETTE_TEX_BLOCK 0x30584554
// A texture dictionary's header's size and the index of its entries' offset in it (as u16s), where an entry's data
// starts after the entries' header, and how many bytes of a sprite's rows are read at once (a 32-pixel face whole)
#define ACTOR_SPRITE_DICT_HEADER_SIZE 8
#define ACTOR_SPRITE_DICT_OFS_ENTRY 3
#define ACTOR_SPRITE_ENTRY_DATA 4
#define ACTOR_SPRITE_ROWS_READ 512
// A texture's entry's size in the dictionary's data (its image parameters, then its extra ones), and the most rows of a
// face read (a 64-pixel sheet's)
#define ACTOR_SPRITE_ENTRY_SIZE 8
#define ACTOR_SPRITE_ROWS_MAX 64
// How many sprites' faces' rows are kept (PaperWhite2_ActorSprite_GetFaceRows), and the most faces of an entry
#define ACTOR_SPRITE_FACES_KEPT 16
#define ACTOR_SPRITE_FACES_MAX 4
// The overworld Pokémon's palettes' header: "FWCL", its version, the count of follower codes it covers, the count of
// pairs and the count of walking codes; then a u16 a follower code, the index of its pair of palettes (normal, then
// shiny) or ACTOR_PALETTE_NONE; a u16 a pair, the index of its alternates block or ACTOR_PALETTE_NONE; a walking code
// and the index of its pair (ActorPaletteWalking) each, in code order; the pairs; the alternates blocks, each the
// group's variant count and limits (ACTOR_PALETTE_VARIANTS_SIZE bytes) and then SHINY_VARIANT_ALTERNATES palettes
// (tools/paperwhite2/overworld_palettes.py)
#define ACTOR_PALETTE_MAGIC 0x4c435746
#define ACTOR_PALETTE_VERSION 3
#define ACTOR_PALETTE_HEADER_SIZE 12
#define ACTOR_PALETTE_NONE 0xffff
#define ACTOR_PALETTE_VARIANTS_SIZE 4

typedef struct {
    u16 objCode;
    u16 pair;
} ActorPaletteWalking;

// The member's counts, as its header gives them
typedef struct {
    u32 length;
    u32 codes;
    u32 pairs;
    u32 walking;
} ActorPaletteMember;

typedef struct {
    u16 objCode;
    u16 count;
    u32 age;
    u16 colors[ACTOR_PALETTE_COLORS];
} CapturedPalette;

typedef struct {
    // The individual: its sprite, species and PID (and shininess, below), and whether it changed since its colours
    // were made
    u16 objCode;
    u8 changed;
    // Whether it has its copy: the billboard of sys it's on, the shared material it copies and the copy
    u8 bound;
    BillboardActorSys *sys;
    u16 billboard;
    u16 source;
    u16 material;
    // Whether its sprite's colours were neither kept nor could be read from its file: it stays on the shared material
    // and isn't read again until its sprite changes
    u8 unreadable;
    // Whether it is shiny: its colours are its code's battle shiny palette, or the alternate its PID picks
    u8 shiny;
    u32 species;
    u32 personality;
    // Its colours, which the VBlank's transfer reads (in main memory, not the stack)
    u16 colors[ACTOR_PALETTE_COLORS];
} ActorPalette;

// A sprite's faces' rows as they were read: its code and the faces asked for, whether they could be read, their height
// and each one's first and last drawn rows; and when it was last used, 0 for an empty entry
typedef struct {
    u16 objCode;
    u16 faces[ACTOR_SPRITE_FACES_MAX];
    u8 count;
    u8 readable;
    u8 height;
    u8 tops[ACTOR_SPRITE_FACES_MAX];
    u8 bottoms[ACTOR_SPRITE_FACES_MAX];
    u32 age;
} KeptFaceRows;

// A copy's palette VRAM freed, held until no frame on the screen draws with it (PaperWhite2_ActorPalettes_Tick): its
// key and its field frames left, 0 for an empty entry
typedef struct {
    NNSGfdPlttKey key;
    u32 framesLeft;
} HeldPalette;

static ActorPalette sSlots[ACTOR_PALETTES];
static CapturedPalette sCaptured[ACTOR_PALETTE_CAPTURES];
static HeldPalette sHeld[ACTOR_PALETTE_HELD];
static u32 sAge;
static KeptFaceRows sFaceRows[ACTOR_SPRITE_FACES_KEPT];
static u32 sFaceRowsAge;

static CapturedPalette *ActorPalettes_FindCaptured(u16 objCode) {
    u32 i;

    for (i = 0; i < ACTOR_PALETTE_CAPTURES; i++) {
        if (sCaptured[i].count != 0 && sCaptured[i].objCode == objCode) {
            return &sCaptured[i];
        }
    }
    return NULL;
}

static BOOL ActorPalettes_IsWanted(u16 objCode) {
    u32 i;

    for (i = 0; i < ACTOR_PALETTES; i++) {
        if (sSlots[i].objCode == objCode) {
            return TRUE;
        }
    }
    return FALSE;
}

// Whether a handle of sys is a billboard that's out
static BOOL ActorPalettes_IsOut(BillboardActorSys *sys, u16 billboard) {
    return billboard < sys->handleCount && sys->handles[billboard].actor != BILLBOARD_ACTOR_NONE;
}

// Keeps a sprite's colours, in its entry or a free one, or else the oldest that no slot shows
static void ActorPalettes_Keep(u16 objCode, const u16 *colors, u32 count) {
    CapturedPalette *entry = ActorPalettes_FindCaptured(objCode);
    u32 i;

    if (entry == NULL) {
        for (i = 0; i < ACTOR_PALETTE_CAPTURES; i++) {
            if (sCaptured[i].count == 0) {
                entry = &sCaptured[i];
                break;
            }
            if (!ActorPalettes_IsWanted(sCaptured[i].objCode) && (entry == NULL || sCaptured[i].age < entry->age)) {
                entry = &sCaptured[i];
            }
        }
        if (entry == NULL) {
            return;
        }
    }
    entry->objCode = objCode;
    entry->count = (u16)count;
    entry->age = ++sAge;
    MI_CpuCopy16(colors, entry->colors, count * sizeof(u16));
}

// Size bytes at an offset of a file of the archive whose data starts at start (GFL_ArcToolGetDataOfs): one card read,
// where GFL_ArcToolReadRange reads the file's entry in the archive's table first each time
static void ActorPalettes_ReadAt(ArcTool *arc, u32 start, u32 offset, u32 size, void *dest) {
    GFL_ArcToolSeek(arc, start + offset);
    GFL_ArcToolReadRaw(arc, size, dest);
}

// A sprite's sheet's file in the field actors' archive, where its data starts, and its texture block's offset and
// header: the file's header, then the block's offset and header. Its config is read unless known is given. FALSE where
// the file isn't a texture
static BOOL ActorPalettes_ReadTexBlock(MMSys *actorSystem, u16 objCode, const FieldActorConfig *known, u32 *fileId,
                                       u32 *start, u32 *length, u32 *blockOfs, NNSG3dResTex *tex) {
    ArcTool *arc = GetMMSysDataArcHandle(actorSystem);
    FieldActorConfig config;
    NNSG3dResFileHeader header;
    u32 offset;

    if (known != NULL) {
        config = *known;
    } else {
        GetNPCMdlInfoForOBJCODE(actorSystem, objCode, &config);
    }
    *fileId = GetNPCMdlInfoG2DRscGroup(&config)->res1;
    if (config.uid != objCode || *fileId >= GFL_ArcToolGetDataMax(arc)) {
        return FALSE;
    }
    *length = GFL_ArcToolGetDataLength(arc, *fileId);
    if (*length < sizeof(header)) {
        return FALSE;
    }
    *start = GFL_ArcToolGetDataOfs(arc, *fileId);
    ActorPalettes_ReadAt(arc, *start, 0, sizeof(header), &header);
    // The texture block is a texture file's only one, and a model file's second (as NNS_G3dGetTex finds it); the
    // blocks' offsets follow the header
    if (header.dataBlocks == 0 || (header.dataBlocks == 1 && header.signature != NNS_G3D_SIGNATURE_BTX0)) {
        return FALSE;
    }
    offset = header.headerSize + (header.dataBlocks == 1 ? 0 : sizeof(u32));
    if (offset + sizeof(*blockOfs) > *length) {
        return FALSE;
    }
    ActorPalettes_ReadAt(arc, *start, offset, sizeof(*blockOfs), blockOfs);
    if (*blockOfs >= *length || *length - *blockOfs < sizeof(*tex)) {
        return FALSE;
    }
    ActorPalettes_ReadAt(arc, *start, *blockOfs, sizeof(*tex), tex);
    return tex->header.kind == ACTOR_PALETTE_TEX_BLOCK;
}

// The colours of a sprite whose load wasn't seen, read from its sheet's file in the field actors' archive and kept as a
// capture's: the file's header, its texture block's offset and header, then the palette, 124 bytes of reads in all and
// never the sheet. FALSE where the file isn't a texture with a palette
static BOOL ActorPalettes_ReadFromArchive(MMSys *actorSystem, u16 objCode) {
    NNSG3dResTex tex;
    u16 colors[ACTOR_PALETTE_COLORS];
    u32 fileId;
    u32 start;
    u32 length;
    u32 blockOfs;
    u32 count;

    if (!ActorPalettes_ReadTexBlock(actorSystem, objCode, NULL, &fileId, &start, &length, &blockOfs, &tex)) {
        return FALSE;
    }
    // The palette's size is in units of 8 bytes, 4 colours
    count = tex.plttInfo.sizePltt * 4;
    if (count > ACTOR_PALETTE_COLORS) {
        count = ACTOR_PALETTE_COLORS;
    }
    if (count == 0 || tex.plttInfo.ofsPlttData >= length - blockOfs ||
        length - blockOfs - tex.plttInfo.ofsPlttData < count * sizeof(u16)) {
        return FALSE;
    }
    ActorPalettes_ReadAt(GetMMSysDataArcHandle(actorSystem), start, blockOfs + tex.plttInfo.ofsPlttData,
                         count * sizeof(u16), colors);
    ActorPalettes_Keep(objCode, colors, count);
    return TRUE;
}

// PaperWhite2_ActorSprite_GetFaceRows from the sheet's file: each face's texture's entry and its rows, a face that is
// the same texture as one before it taken from that one's
static BOOL ActorSprite_ReadFaceRows(MMSys *actorSystem, const FieldActorConfig *config, const u16 *faces, u32 count,
                                     u8 *tops, u8 *bottoms, u32 *height) {
    ArcTool *arc = GetMMSysDataArcHandle(actorSystem);
    NNSG3dResTex tex;
    u16 dictHeader[ACTOR_SPRITE_DICT_HEADER_SIZE / sizeof(u16)];
    u32 entries;
    u32 param;
    u8 rows[ACTOR_SPRITE_ROWS_READ];
    u32 fileId;
    u32 start;
    u32 length;
    u32 blockOfs;
    u8 heights[ACTOR_SPRITE_FACES_MAX];
    u32 face;
    u32 row;
    u32 i;

    if (!ActorPalettes_ReadTexBlock(actorSystem, config->uid, config, &fileId, &start, &length, &blockOfs, &tex) ||
        tex.texInfo.ofsDict >= length - blockOfs || length - blockOfs - tex.texInfo.ofsDict < sizeof(dictHeader)) {
        return FALSE;
    }
    // The texture dictionary's header, then its entries' data (the entries' header comes first): each texture's image
    // parameters, its offset in units of 8 bytes and its size, as GX_TexImageParam packs them, a face a texture.
    // (The header's first u16 holds its revision, then its count of entries)
    ActorPalettes_ReadAt(arc, start, blockOfs + tex.texInfo.ofsDict, sizeof(dictHeader), dictHeader);
    if (dictHeader[0] >> 8 == 0) {
        return FALSE;
    }
    entries = blockOfs + tex.texInfo.ofsDict + dictHeader[ACTOR_SPRITE_DICT_OFS_ENTRY] + ACTOR_SPRITE_ENTRY_DATA;
    for (face = 0; face < count; face++) {
        // (a face past the entries reads the first)
        u32 entry = entries + (faces[face] < (u32)(dictHeader[0] >> 8) ? faces[face] : 0) * ACTOR_SPRITE_ENTRY_SIZE;
        u32 image;
        u32 rowSize;
        u32 rowCount;
        BOOL found = FALSE;

        // (the same texture as a face before it: its rows, and the height, are that one's)
        for (i = 0; i < face && face < ACTOR_SPRITE_FACES_MAX; i++) {
            if (entries + (faces[i] < (u32)(dictHeader[0] >> 8) ? faces[i] : 0) * ACTOR_SPRITE_ENTRY_SIZE == entry) {
                break;
            }
        }
        if (i < face && face < ACTOR_SPRITE_FACES_MAX) {
            tops[face] = tops[i];
            bottoms[face] = bottoms[i];
            *height = heights[i];
            heights[face] = heights[i];
            continue;
        }
        if (entry > length || length - entry < sizeof(param)) {
            return FALSE;
        }
        ActorPalettes_ReadAt(arc, start, entry, sizeof(param), &param);
        if (((param >> 26) & 7) != GX_TEXFMT_PLTT16) {
            return FALSE;
        }
        image = blockOfs + tex.texInfo.ofsTex + ((param & 0xffff) << 3);
        // (4 bits a pixel)
        rowSize = (8 << ((param >> 20) & 7)) / 2;
        rowCount = 8 << ((param >> 23) & 7);
        if (rowSize > sizeof(rows) || rowCount > ACTOR_SPRITE_ROWS_MAX || image > length ||
            length - image < rowSize * rowCount) {
            return FALSE;
        }
        *height = rowCount;
        if (face < ACTOR_SPRITE_FACES_MAX) {
            heights[face] = (u8)rowCount;
        }
        // Its rows a few at a time, for the first and last with a pixel drawn (colour 0 is transparent); a face with
        // nothing drawn counts as drawn whole
        tops[face] = 0;
        bottoms[face] = (u8)(rowCount - 1);
        for (row = 0; row < rowCount; row += sizeof(rows) / rowSize) {
            u32 read = sizeof(rows) / rowSize;

            if (read > rowCount - row) {
                read = rowCount - row;
            }
            ActorPalettes_ReadAt(arc, start, image + row * rowSize, read * rowSize, rows);
            for (i = 0; i < read * rowSize; i++) {
                if (rows[i] != 0) {
                    if (!found) {
                        tops[face] = (u8)(row + i / rowSize);
                        found = TRUE;
                    }
                    bottoms[face] = (u8)(row + i / rowSize);
                }
            }
        }
    }
    return TRUE;
}

BOOL PaperWhite2_ActorSprite_GetFaceRows(MMSys *actorSystem, const FieldActorConfig *config, const u16 *faces,
                                         u32 count, u8 *tops, u8 *bottoms, u32 *height) {
    KeptFaceRows *entry = &sFaceRows[0];
    u32 i;
    u32 face;

    if (count > ACTOR_SPRITE_FACES_MAX) {
        return ActorSprite_ReadFaceRows(actorSystem, config, faces, count, tops, bottoms, height);
    }
    for (i = 0; i < ACTOR_SPRITE_FACES_KEPT; i++) {
        KeptFaceRows *kept = &sFaceRows[i];

        if (kept->age != 0 && kept->objCode == config->uid && kept->count == count) {
            for (face = 0; face < count && kept->faces[face] == faces[face]; face++) {
            }
            if (face == count) {
                kept->age = ++sFaceRowsAge;
                if (!kept->readable) {
                    return FALSE;
                }
                *height = kept->height;
                MI_CpuCopy8(kept->tops, tops, count);
                MI_CpuCopy8(kept->bottoms, bottoms, count);
                return TRUE;
            }
        }
        // (an empty entry, or else the one used longest ago)
        if (kept->age < entry->age) {
            entry = kept;
        }
    }
    entry->objCode = config->uid;
    entry->count = (u8)count;
    MI_CpuCopy16(faces, entry->faces, count * sizeof(u16));
    entry->readable =
        (u8)ActorSprite_ReadFaceRows(actorSystem, config, faces, count, entry->tops, entry->bottoms, height);
    entry->age = ++sFaceRowsAge;
    if (!entry->readable) {
        return FALSE;
    }
    entry->height = (u8)*height;
    MI_CpuCopy8(entry->tops, tops, count);
    MI_CpuCopy8(entry->bottoms, bottoms, count);
    return TRUE;
}

// The overworld Pokémon's palettes' member's counts. FALSE where it isn't there
static BOOL ActorPalettes_ReadMember(ArcTool *arc, ActorPaletteMember *member) {
    u32 header[ACTOR_PALETTE_HEADER_SIZE / sizeof(u32)];

    if (arc == NULL || GFL_ArcToolGetDataMax(arc) <= FOLLOWING_PALETTES_FILE) {
        return FALSE;
    }
    member->length = GFL_ArcToolGetDataLength(arc, FOLLOWING_PALETTES_FILE);
    if (member->length < sizeof(header)) {
        return FALSE;
    }
    GFL_ArcToolReadRange(arc, FOLLOWING_PALETTES_FILE, 0, sizeof(header), header);
    member->codes = header[1] >> 16;
    member->pairs = header[2] & 0xffff;
    member->walking = header[2] >> 16;
    return header[0] == ACTOR_PALETTE_MAGIC && (header[1] & 0xffff) == ACTOR_PALETTE_VERSION &&
           member->length >= sizeof(header) + (member->codes + member->pairs) * sizeof(u16) +
                                 member->walking * sizeof(ActorPaletteWalking);
}

// The index of a code's pair of palettes, ACTOR_PALETTE_NONE where it has none (its sheet keeps its own colours): a
// follower code's from its row, a walking code's found in their list by halves
static u32 ActorPalettes_FindPair(ArcTool *arc, const ActorPaletteMember *member, u16 objCode) {
    u32 walkingStart = ACTOR_PALETTE_HEADER_SIZE + (member->codes + member->pairs) * sizeof(u16);
    ActorPaletteWalking entry;
    u32 low = 0;
    u32 high = member->walking;
    u16 index;

    if (objCode >= FOLLOWING_CODE_BASE && objCode - FOLLOWING_CODE_BASE < member->codes) {
        GFL_ArcToolReadRange(arc, FOLLOWING_PALETTES_FILE,
                             ACTOR_PALETTE_HEADER_SIZE + (objCode - FOLLOWING_CODE_BASE) * sizeof(u16), sizeof(index),
                             &index);
        return index < member->pairs ? index : ACTOR_PALETTE_NONE;
    }
    while (low < high) {
        u32 middle = (low + high) / 2;

        GFL_ArcToolReadRange(arc, FOLLOWING_PALETTES_FILE, walkingStart + middle * sizeof(entry), sizeof(entry),
                             &entry);
        if (entry.objCode == objCode) {
            return entry.pair < member->pairs ? entry.pair : ACTOR_PALETTE_NONE;
        }
        if (entry.objCode < objCode) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return ACTOR_PALETTE_NONE;
}

// A code's colours from the overworld Pokémon's palettes, its battle group's normal or shiny palette, or the alternate
// shiny palette its PID picks. FALSE where the code has none (its sheet keeps its own colours) or the member isn't
// there
static BOOL ActorPalettes_ReadGenerated(MMSys *actorSystem, ActorPalette *slot) {
    ArcTool *arc = actorSystem->actorConfigArc;
    ActorPaletteMember member;
    u8 variants[ACTOR_PALETTE_VARIANTS_SIZE];
    u32 pairsStart;
    u32 offset;
    u32 variant;
    u32 index;
    u16 alternates;

    if (!ActorPalettes_ReadMember(arc, &member)) {
        return FALSE;
    }
    index = ActorPalettes_FindPair(arc, &member, slot->objCode);
    if (index == ACTOR_PALETTE_NONE) {
        return FALSE;
    }
    // After the codes', the pairs' and the walking codes' indices, the pairs, each the normal palette, then the shiny
    // one
    pairsStart = ACTOR_PALETTE_HEADER_SIZE + (member.codes + member.pairs) * sizeof(u16) +
                 member.walking * sizeof(ActorPaletteWalking);
    offset = pairsStart + (index * 2 + (slot->shiny ? 1 : 0)) * sizeof(slot->colors);
    if (slot->shiny) {
        GFL_ArcToolReadRange(arc, FOLLOWING_PALETTES_FILE,
                             ACTOR_PALETTE_HEADER_SIZE + (member.codes + index) * sizeof(u16), sizeof(alternates),
                             &alternates);
        if (alternates != ACTOR_PALETTE_NONE) {
            // Then the alternates blocks, after the pairs: the group's variants, and its alternates' palettes
            u32 block = pairsStart + member.pairs * 2 * sizeof(slot->colors) +
                        alternates * (sizeof(variants) + SHINY_VARIANT_ALTERNATES * sizeof(slot->colors));

            if (block <= member.length && member.length - block >= sizeof(variants)) {
                GFL_ArcToolReadRange(arc, FOLLOWING_PALETTES_FILE, block, sizeof(variants), variants);
                variant = PaperWhite2_PickShinyVariant(slot->personality, variants[0], &variants[1]);
                if (variant >= SHINY_VARIANT_FIRST_ALTERNATE && variant <= SHINY_VARIANTS_MAX) {
                    offset =
                        block + sizeof(variants) + (variant - SHINY_VARIANT_FIRST_ALTERNATE) * sizeof(slot->colors);
                }
            }
        }
    }
    if (offset > member.length || member.length - offset < sizeof(slot->colors)) {
        return FALSE;
    }
    GFL_ArcToolReadRange(arc, FOLLOWING_PALETTES_FILE, offset, sizeof(slot->colors), slot->colors);
    return TRUE;
}

BOOL PaperWhite2_ActorPalettes_HasBattleColors(MMSys *actorSystem, u16 objCode) {
    ArcTool *arc = actorSystem->actorConfigArc;
    ActorPaletteMember member;

    return ActorPalettes_ReadMember(arc, &member) &&
           ActorPalettes_FindPair(arc, &member, objCode) != ACTOR_PALETTE_NONE;
}

// The slot's unvaried colours: its code's battle palette, else its sprite's colours as kept, else read from its file
// (once a sprite). FALSE where there are none
static BOOL ActorPalettes_LoadBase(ActorPalette *slot, MMSys *actorSystem) {
    const CapturedPalette *captured;

    MI_CpuClear16(slot->colors, sizeof(slot->colors));
    if (ActorPalettes_ReadGenerated(actorSystem, slot)) {
        return TRUE;
    }
    captured = ActorPalettes_FindCaptured(slot->objCode);
    if (captured == NULL && !slot->unreadable && ActorPalettes_ReadFromArchive(actorSystem, slot->objCode)) {
        captured = ActorPalettes_FindCaptured(slot->objCode);
    }
    if (captured == NULL) {
        slot->unreadable = TRUE;
        return FALSE;
    }
    MI_CpuCopy16(captured->colors, slot->colors, captured->count * sizeof(u16));
    return TRUE;
}

// The slot's colours varied by its PID and sent to its palette
static void ActorPalettes_Upload(ActorPalette *slot) {
    u32 plttAddr;

    PaperWhite2_VaryPalette(slot->colors, ACTOR_PALETTE_COLORS, slot->species, slot->personality);
    BillboardActorScene_GetMaterialPlttAddr(slot->sys->scene, slot->material, &plttAddr);
    if (slot->sys->transfer != NULL) {
        slot->sys->transfer(TRUE, plttAddr, slot->colors, sizeof(slot->colors));
    }
    slot->changed = FALSE;
}

// A copy's palette VRAM held from now (PaperWhite2_ActorPalettes_Tick); where every entry holds one, the one nearest
// its end is freed now for it
static void ActorPalettes_Hold(NNSGfdPlttKey key) {
    HeldPalette *entry = &sHeld[0];
    u32 i;

    for (i = 0; i < ACTOR_PALETTE_HELD; i++) {
        if (sHeld[i].framesLeft < entry->framesLeft) {
            entry = &sHeld[i];
        }
    }
    if (entry->framesLeft != 0) {
        NNS_GfdFreePlttVram(entry->key);
    }
    entry->key = key;
    entry->framesLeft = ACTOR_PALETTE_HOLD_FRAMES;
}

// The slot's copy freed (its palette VRAM held), and its billboard, if still on it, put back on the shared material
static void ActorPalettes_Unbind(ActorPalette *slot) {
    BillboardActorScene *scene;

    if (!slot->bound) {
        return;
    }
    scene = slot->sys->scene;
    if (ActorPalettes_IsOut(slot->sys, slot->billboard)) {
        u32 actor = slot->sys->handles[slot->billboard].actor;
        u16 material;

        BillboardActorScene_GetActorMaterial(scene, actor, &material);
        if (material == slot->material) {
            BillboardActorScene_SetActorMaterial(scene, actor, &slot->source);
        }
    }
    ActorPalettes_Hold(PaperWhite2_BillboardActorScene_FreeMaterialOwnPltt(scene, slot->material));
    slot->bound = FALSE;
}

// The slot's copy of the billboard's material, with its palette
static BOOL ActorPalettes_MakeCopy(ActorPalette *slot, MMSys *actorSystem, BillboardActorSys *sys, u16 billboard,
                                   u16 source) {
    BillboardActorScene *scene = sys->scene;
    NNSGfdPlttKey key;
    u32 material;

    if (source >= scene->setup.materialCount || scene->materials[source].texFormat != GX_TEXFMT_PLTT16) {
        return FALSE;
    }
    if (!ActorPalettes_LoadBase(slot, actorSystem)) {
        return FALSE;
    }
    key = NNS_GfdAllocPlttVram(sizeof(slot->colors), FALSE, 0);
    if (key == NNS_GFD_ALLOC_ERROR_PLTTKEY) {
        return FALSE;
    }
    material = PaperWhite2_BillboardActorScene_AddMaterialOwnPltt(scene, source, key);
    if (material == BILLBOARD_ACTOR_MATERIAL_NONE) {
        NNS_GfdFreePlttVram(key);
        return FALSE;
    }
    slot->sys = sys;
    slot->billboard = billboard;
    slot->source = source;
    slot->material = (u16)material;
    slot->bound = TRUE;
    ActorPalettes_Upload(slot);
    return TRUE;
}

void PaperWhite2_ActorPalettes_Set(u32 slot, u16 objCode, u32 species, u32 personality, BOOL shiny) {
    ActorPalette *palette = &sSlots[slot];

    if (palette->objCode == objCode && palette->species == species && palette->personality == personality &&
        palette->shiny == shiny) {
        return;
    }
    // Another sprite is another material: the copy is made again on it
    if (palette->objCode != objCode) {
        ActorPalettes_Unbind(palette);
        palette->unreadable = FALSE;
    }
    palette->objCode = objCode;
    palette->species = species;
    palette->personality = personality;
    palette->shiny = (u8)shiny;
    palette->changed = TRUE;
}

void PaperWhite2_ActorPalettes_Bind(u32 slot, MMSys *actorSystem, u16 billboard) {
    ActorPalette *palette = &sSlots[slot];
    BillboardActorSys *sys = FieldBillboardActor_GetBillboardActorSys(FldActSys_GetFieldBillboardActor(actorSystem));
    u16 source;
    u32 actor;
    u16 material;

    if (palette->bound && palette->sys != sys) {
        // (another field's, freed with it)
        palette->bound = FALSE;
    }
    if (palette->objCode == 0 || billboard == BILLBOARD_ACTOR_NONE || !ActorPalettes_IsOut(sys, billboard)) {
        ActorPalettes_Unbind(palette);
        return;
    }
    source = BillboardActorSys_GetTexMatMaterial(sys, sys->handles[billboard].texMat);
    if (palette->bound && (palette->billboard != billboard || palette->source != source)) {
        ActorPalettes_Unbind(palette);
    }
    if (!palette->bound) {
        if (!ActorPalettes_MakeCopy(palette, actorSystem, sys, billboard, source)) {
            ActorPalettes_Unbind(palette);
            return;
        }
    } else if (palette->changed) {
        if (!ActorPalettes_LoadBase(palette, actorSystem)) {
            ActorPalettes_Unbind(palette);
            return;
        }
        ActorPalettes_Upload(palette);
    }
    // On the copy, unless something else than its shared material was put on the billboard
    actor = sys->handles[billboard].actor;
    BillboardActorScene_GetActorMaterial(sys->scene, actor, &material);
    if (material == source) {
        BillboardActorScene_SetActorMaterial(sys->scene, actor, &palette->material);
    }
}

void PaperWhite2_ActorPalettes_Release(u32 slot) {
    ActorPalette *palette = &sSlots[slot];

    ActorPalettes_Unbind(palette);
    palette->objCode = 0;
    palette->changed = FALSE;
    palette->unreadable = FALSE;
}

void PaperWhite2_ActorPalettes_ReleaseAll(BillboardActorSys *sys) {
    u32 i;

    for (i = 0; i < ACTOR_PALETTES; i++) {
        if (sSlots[i].bound && sSlots[i].sys == sys) {
            ActorPalettes_Unbind(&sSlots[i]);
        }
    }
    // (the field's screen is gone)
    for (i = 0; i < ACTOR_PALETTE_HELD; i++) {
        if (sHeld[i].framesLeft != 0) {
            NNS_GfdFreePlttVram(sHeld[i].key);
            sHeld[i].framesLeft = 0;
        }
    }
}

void PaperWhite2_ActorPalettes_Tick(void) {
    u32 i;

    for (i = 0; i < ACTOR_PALETTE_HELD; i++) {
        if (sHeld[i].framesLeft != 0 && --sHeld[i].framesLeft == 0) {
            NNS_GfdFreePlttVram(sHeld[i].key);
        }
    }
}

void PaperWhite2_ActorPalettes_Capture(u16 objCode, G3DResource *resource) {
    NNSG3dResTex *tex;
    u32 count;

    if (objCode == 0 || (objCode < FOLLOWING_CODE_BASE && !ActorPalettes_IsWanted(objCode))) {
        return;
    }
    tex = GFL_G3DResGetTexData(resource);
    // The palette's size is in units of 8 bytes, 4 colours
    count = tex->plttInfo.sizePltt * 4;
    if (count > ACTOR_PALETTE_COLORS) {
        count = ACTOR_PALETTE_COLORS;
    }
    if (count != 0) {
        ActorPalettes_Keep(objCode, GFL_G3DResGetTexPaletteData(resource), count);
    }
}
