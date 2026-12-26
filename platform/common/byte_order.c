/* The data of the ROM whose type in the game doesn't show that it is numbers: tile maps, palettes and archives.
 * Only for big-endian ports. */

#include "global.h"

#ifdef BIG_ENDIAN_PORT

#include "platform/rom_data.h"
#include "field/obj_defs.h"
#include "gfx/archive.h"
#include "menu/file_select.h"
#include "struct/area_entry.h"
#include "struct/cart_obj.h"
#include "struct/credits.h"
#include "struct/save_file.h"

#define PACKED_MAX 112

extern const u8 gBarrelBoardMap[];
extern const u8 gBarrelCellPalette[];
extern const u8 gBarrelCellPaletteBright[];
extern const u8 gBarrelHudMap[];
extern const u8 gBarrelPalettes[];
extern const u8 gBarrelPalettesBright[];
extern const u8 gBorderMap[];
extern const u8 gBorderPalettes[];
extern const u8 gBorderPalettesBright[];
extern const u8 gCartDarknessMap[];
extern const u8 gCartLevel0MapA[];
extern const u8 gCartLevel0MapB[];
extern const u8 gCartPaletteBright[];
extern const u8 gChuckolaFieldMap[];
extern const u8 gChuckolaFloorMap[];
extern const u8 gChuckolaPalettes[];
extern const u8 gChuckolaPalettesBright[];
extern const u8 gDeveloperLogoMap[];
extern const u8 gDeveloperLogoPalette[];
extern const u8 gGameOverObjPalette[];
extern const u8 gGameOverObjPaletteGbPlayer[];
extern const u8 gGbPlayerLogoPalette[];
extern const u8 gGbPlayerLogoTilemap[];
extern const u8 gMenuGfx[];
extern const u8 gNintendoLogoMap[];
extern const u8 gNintendoLogoPalette[];
extern const u8 gOptionsBgPalette[];
extern const u8 gOptionsBgPaletteGbPlayer[];
extern const u8 gOptionsMenuTilemap[];
extern const u8 gOptionsObjPalette[];
extern const u8 gOptionsObjPaletteGbPlayer[];
extern const u8 gOptionsSaveErrorTextPos[];
extern const u8 gPaletteGrayPink[];
extern const u8 gPaletteTestMap[];
extern const u8 gPaletteTestPalette[];
extern const u8 gRoom1C1TileMap[];
extern const u8 gStatBarPictureId[];
extern const u8 gStacheMap[];
extern const u8 gStachePalettes[];
extern const u8 gStachePalettesBright[];
extern const u8 gTextPalettes[];
extern const u8 gTitleCopyrightMap[];
extern const u8 gTitlePalette[];
extern const u8 gTitlePaletteGbPlayer[];
extern const u8 gTitlePromptSprites[];
extern const u8 gTitleSkyMap[];
extern const u8 gTitleSprites[];
extern u8 *gCreditsEndMaps[];
extern const u8 gCreditsScript[];
extern const u16 gCreditsSprites[];
extern vu8 *gCgbEnvelopeRegTable[4];
extern vu8 *gCgbLengthRegTable[4];
extern const u16 *const gMusicTable[];
extern u32 gWindowTileGraphics[][8];
extern const u16 *const gSoundTable[];

/* Mario Bros. */
extern const u32 gFieldAnimTiles[];
extern const u8 gBonusResultMap1[];
extern const u8 gBonusResultMap2[];
extern const u8 gBonusResultMap3[];
extern const u8 gBonusResultMap4[];
extern const u8 gFieldCastleMap[];
extern const u8 gFieldLavaMap[];
extern const u8 gFieldPipesMap[];
extern const u8 gFieldSnowMap[];
extern const u8 gTitleFrameMap[];
extern const u8 gTitleWallMap[];
extern const u8 mb_gTitleCopyrightMap[];

/* All battle effects; several symbols start in it. */
extern const s16 gEffectScriptTable[];
#define EFFECT_SCRIPTS_SIZE 0x602A

extern const u32 gBattleBgMetatileSets[];
extern const u32 gBattleBgPalettes[];
extern const u32 gBattleBgPalettesGbp[];
extern const u32 gMapChangeMetatileSets[];
extern const u32 gMapMetatileSets[];
extern const u32 gMapPalettes[];
extern const u32 gMapPalettesGbp[];
extern u32 gPitchTable[];
extern const u32 gToneTable[];
extern const u16 gToneProgramOffsets[];
extern const struct CartLevel gCartLevels[];
extern const struct CartLevel gOldCartLevels[];

/* Numbers of 16 bits */
static const u8 *const sNumbers[] = {
    gCreditsScript,
    gCartDarknessMap,
    gCartPaletteBright,
    gDeveloperLogoMap,
    gDeveloperLogoPalette,
    gGameOverObjPalette,
    gGameOverObjPaletteGbPlayer,
    gGbPlayerLogoPalette,
    gGbPlayerLogoTilemap,
    gNintendoLogoMap,
    gNintendoLogoPalette,
    gOptionsBgPalette,
    gOptionsBgPaletteGbPlayer,
    gOptionsMenuTilemap,
    gOptionsObjPalette,
    gOptionsObjPaletteGbPlayer,
    gOptionsSaveErrorTextPos,
    gPaletteGrayPink,
    gPaletteTestMap,
    gPaletteTestPalette,
    gRoom1C1TileMap,
    gStatBarPictureId,
    gTextPalettes,
    gTitleCopyrightMap,
    gTitlePalette,
    gTitlePaletteGbPlayer,
    gTitlePromptSprites,
    gTitleSkyMap,
    gTitleSprites,
};

/* Archives of them */
static const u32 *const sArchives[] = {
    gBattleBgMetatileSets, gBattleBgPalettes, gBattleBgPalettesGbp, gMapChangeMetatileSets,
    gMapMetatileSets,      gMapPalettes,      gMapPalettesGbp,
};

/* Packed data that has them */
static const u8 *sPacked[PACKED_MAX] = {
    gBarrelBoardMap,
    gBarrelCellPalette,
    gBarrelCellPaletteBright + 1,
    gBarrelHudMap,
    gBarrelPalettes,
    gBarrelPalettesBright,
    gBorderMap,
    gBorderPalettes,
    gBorderPalettesBright,
    gCartLevel0MapA,
    gCartLevel0MapB,
    gChuckolaFieldMap,
    gChuckolaFloorMap,
    gChuckolaPalettes,
    gChuckolaPalettesBright,
    gStacheMap,
    gStachePalettes,
    gStachePalettesBright,
    gBonusResultMap1,
    gBonusResultMap2,
    gBonusResultMap3,
    gBonusResultMap4,
    gFieldCastleMap,
    gFieldLavaMap,
    gFieldPipesMap,
    gFieldSnowMap,
    gTitleFrameMap,
    gTitleWallMap,
    mb_gTitleCopyrightMap,
};
static u32 sPackedCount;

static void swap_numbers(const void *data, u32 size)
{
    rom_data_swap((u32)(uptr)data, size / 2);
}

/* The places of bitfields differ, so a checksum has to be made again. A wrong one stays wrong. */
static void convert_sum(u8 *to, const u8 *from, u32 sumAt, u32 start, u32 end)
{
    u8 before = 0;
    u8 after = 0;
    u32 i;

    for (i = start; i < end; i++)
    {
        before += from[i];
        after += to[i];
    }
    to[sumAt] = from[sumAt] - before + after;
}

void save_convert(u8 *to, const u8 *from, bool32 toGba)
{
    extern const u32 gRomTypeOf_SaveFile;
    u32 opts = OFFSET_OF(struct SaveFile, opts);
    u32 i;

    rom_data_convert_image(to, from, gRomTypeOf_SaveFile, toGba);
    convert_sum(to, from, opts + OFFSET_OF(struct SaveOpts, sum), opts, opts + OFFSET_OF(struct SaveOpts, sum));
    for (i = 0; i < 3; i++)
    {
        u32 slot = OFFSET_OF(struct SaveFile, slots) + i * sizeof(struct SaveSlot);

        convert_sum(to, from, slot + OFFSET_OF(struct SaveSlot, sum), slot + OFFSET_OF(struct SaveSlot, data),
                    slot + OFFSET_OF(struct SaveSlot, tail));
    }
}

static u32 entry_count(const void *archive)
{
    return rom_data_read_word((u32)(uptr)archive) / 4;
}

static u8 *entry(const void *archive, u32 index)
{
    return (u8 *)(uptr)archive + rom_data_read_word((u32)(uptr)archive + index * 4);
}

/* Up to the next entry or the end of its symbol */
static u32 entry_size(const void *archive, u32 index)
{
    const u8 *start = entry(archive, index);
    u32 size = rom_data_symbol_size((u32)(uptr)start);
    u32 count = entry_count(archive);
    bool32 found = FALSE;
    u32 i;

    for (i = 0; i < count; i++)
    {
        const u8 *other = entry(archive, i);

        if (other > start && (!found || (u32)(other - start) < size))
        {
            size = other - start;
            found = TRUE;
        }
    }

    return size;
}

static void swap_offsets(const void *archive)
{
    u32 count = entry_count(archive);
    u32 i;

    for (i = 0; i < count; i++)
        ((u32 *)(uptr)archive)[i] = rom_data_read_word((u32)(uptr)archive + i * 4);
}

static void add_packed(const void *data)
{
    u32 i;

    for (i = 0; i < sPackedCount; i++)
        if (sPacked[i] == data)
            return;

    if (data != NULL && sPackedCount < PACKED_MAX)
        sPacked[sPackedCount++] = data;
}

static void add_cart_levels(const struct CartLevel *levels)
{
    u32 count = rom_data_symbol_size((u32)(uptr)levels) / sizeof(*levels);
    u32 i;

    for (i = 0; i < count; i++)
    {
        add_packed(levels[i].marioMap);
        add_packed(levels[i].luigiMap);
        add_packed(levels[i].mapBack);
    }
}

static void swap_menu_graphics(void)
{
    u32 i;

    swap_offsets(gMenuGfx);
    for (i = 0; i < entry_count(gMenuGfx); i++)
    {
        switch (i)
        {
        case MENU_GFX_PAUSE_PALETTES:
        case MENU_GFX_PAUSE_PALETTES_GBPLAYER:
        case MENU_GFX_SAVE_PALETTES:
        case MENU_GFX_SAVE_PALETTES_GBPLAYER:
        case MENU_GFX_SHOP_PALETTES:
        case MENU_GFX_SHOP_PALETTES_GBPLAYER:
            swap_numbers(entry(gMenuGfx, i), entry_size(gMenuGfx, i));
            break;
        default:
            if (i == MENU_GFX_LABELS_LANG + 5 ||
                (i > MENU_GFX_PAUSE_PALETTES_GBPLAYER && i < MENU_GFX_SAVE_BG) ||
                (i >= MENU_GFX_GAME_OVER_MAP && i < MENU_GFX_SHOP_BG) || i > MENU_GFX_SHOP_PALETTES_GBPLAYER)
                add_packed(entry(gMenuGfx, i));
            break;
        }
    }
}

static void swap_pictures(void)
{
    u32 i;

    swap_offsets(gBattlePictures);
    for (i = 0; i < entry_count(gBattlePictures); i++)
        if (i > 8 && i != 40)
            swap_numbers(entry(gBattlePictures, i), entry_size(gBattlePictures, i));

    swap_offsets(gPictureArchiveData);
    for (i = 0; i < entry_count(gPictureArchiveData); i++)
    {
        u32 size = entry_size(gPictureArchiveData, i);

        /* the others are packed tiles */
        if (size == BG_MAP_SIZE || (size == PALETTE_SIZE && i != 3 && i != 41))
            swap_numbers(entry(gPictureArchiveData, i), size);
    }
}

/* The pitches, the rate, the start of the loop and the length of each sample, and the number of the sample in
 * each tone */
static void swap_tones(void)
{
    u32 table = (u32)(uptr)gToneTable;
    u32 programs = (u32)(uptr)gToneProgramOffsets;
    u32 i;
    u32 k;

    for (i = 0; i < rom_data_symbol_size((u32)gPitchTable) / 4; i++)
        gPitchTable[i] = rom_data_read_word((u32)&gPitchTable[i]);

    for (i = 0; i < rom_data_symbol_size(table); i += 4)
    {
        u32 sample = table + rom_data_read_word(table + i);

        *(u32 *)(uptr)(table + i) = rom_data_read_word(table + i);
        for (k = 4; k < 16; k += 4)
            *(u32 *)(uptr)(sample + k) = rom_data_read_word(sample + k);
    }

    for (i = gToneProgramOffsets[0]; i < gToneProgramOffsets[gToneProgramOffsets[0] / 2 - 1]; i += 8)
        *(u16 *)(uptr)(programs + i + 2) = rom_data_read_word(programs + i) >> 16;
}

/* Undoes the conversion by type. */
static void keep_bytes(const void *data)
{
    u32 address = (u32)data;
    u32 i;

    for (i = 0; i < rom_data_symbol_size(address); i++)
        ((u8 *)data)[i] = rom_data_read_word(address + i);
}

/* The game reads these as numbers and as struct CreditsSpriteDef. */
static void swap_credits_sprites(void)
{
    struct CreditsSpriteDef *defs = (struct CreditsSpriteDef *)gCreditsSprites;
    u32 i;

    for (i = 0; i < rom_data_symbol_size((u32)gCreditsSprites) / sizeof(*defs); i++)
        defs[i].prio = rom_data_read_word((u32)&defs[i].prio);
}

/* These registers are halves of halfwords. */
static void swap_byte_registers(vu8 **registers)
{
    u32 i;

    for (i = 0; i < 4; i++)
        if (registers[i] != NULL)
            registers[i] = (vu8 *)((u32)registers[i] ^ 1);
}

/* A song begins with a mask of its tracks and the offset of each; the rest are bytes. */
static void swap_songs(const u16 *const *songs)
{
    u32 count = rom_data_symbol_size((u32)songs) / 4;
    u32 i;

    for (i = 0; i < count; i++)
        if (songs[i] != NULL)
            keep_bytes(songs[i]);

    for (i = 0; i < count; i++)
        if (songs[i] != NULL)
            rom_data_swap((u32)songs[i], 1 + __builtin_popcount(rom_data_read_word((u32)songs[i]) & 0xFFFF));
}

/* The sprites and palettes that each list of objects needs (room_objs_sprites, room_objs_palettes) */
static void swap_room_sprites(void)
{
    u32 i;

    for (i = 0; i < rom_data_symbol_size((u32)(uptr)gRoomObjLists) / 4; i++)
    {
        const u8 *header = gRoomObjLists[i];

        if (header != NULL)
        {
            swap_numbers(ROOM_OBJS_SPRITES(header), (header[0] & 0x3F) * 2);
            swap_numbers(ROOM_OBJS_PALETTES(header), (((header[1] << 2) | (header[0] >> 6)) & 0x1F) * 2);
        }
    }
}

void byte_order_convert(void)
{
    u32 i;
    u32 k;

    while (sPacked[sPackedCount] != NULL)
        sPackedCount++;

    for (i = 0; i < ARRAY_COUNT(sNumbers); i++)
        swap_numbers(sNumbers[i], rom_data_symbol_size((u32)(uptr)sNumbers[i]));

    for (i = 0; i < ARRAY_COUNT(sArchives); i++)
    {
        swap_offsets(sArchives[i]);
        for (k = 0; k < entry_count(sArchives[i]); k++)
            swap_numbers(entry(sArchives[i], k), entry_size(sArchives[i], k));
    }

    for (i = 0; i < rom_data_symbol_size((u32)(uptr)gCreditsEndMaps) / 4; i++)
        swap_numbers(gCreditsEndMaps[i], rom_data_symbol_size((u32)(uptr)gCreditsEndMaps[i]));

    swap_menu_graphics();
    swap_pictures();
    /* pixels that are declared as words */
    keep_bytes(gFieldAnimTiles);
    keep_bytes(gWindowTileGraphics);

    swap_credits_sprites();
    swap_tones();
    swap_byte_registers(gCgbEnvelopeRegTable);
    swap_byte_registers(gCgbLengthRegTable);
    swap_songs(gMusicTable);
    swap_songs(gSoundTable);
    swap_room_sprites();
    swap_numbers(gEffectScriptTable, EFFECT_SCRIPTS_SIZE);
    add_cart_levels(gCartLevels);
    add_cart_levels(gOldCartLevels);
}

void byte_order_unpacked(const void *packed, void *data, u32 size)
{
    u16 *numbers = data;
    u32 i;

    for (i = 0; i < sPackedCount; i++)
        if (sPacked[i] == packed)
            break;
    if (i == sPackedCount)
        return;

    for (i = 0; i < size / 2; i++)
        numbers[i] = numbers[i] << 8 | numbers[i] >> 8;
}

#endif
