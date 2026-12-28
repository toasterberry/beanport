/* Makes the ROM's data usable: finds every table with pointers and copies it into the port's layout. */

#include "global.h"
#include "platform/hardware.h"
#include "platform/rom_data.h"
#include "struct/anim_set.h"
#include "struct/script.h"
#include "struct/task.h"

#define MARIO_BROS_START 0x08F50000
#define MARIO_BROS_END   0x08FDF73C
#define COPY_BUCKETS     0x4000
#ifdef BIG_ENDIAN_PORT
#define ARENA_SIZE 0x10 /* nothing is copied */
#else
#define ARENA_SIZE 0x1800000
#endif

extern struct TaskDesc gFieldScriptClass;
extern struct TaskDesc gSideScriptClass;

/* `count` elements of a type, copied from an address */
struct RomCopy
{
    u32 address;
    u32 type;
    u32 count;
    u8 *memory;
    struct RomCopy *nextInBucket;
    struct RomCopy *nextToDo;
};

uptr gRomStart;
uptr gRomEnd;

/* The copies are part of the program, because the scripts have only 32 bits for an address. */
static u8 sArena[ARENA_SIZE] ALIGNED(16);
static u32 sArenaUsed;

static struct RomCopy *sBuckets[COPY_BUCKETS];
static struct RomCopy *sToDo;
static struct RomLoadStats *sStats;
static bool32 sOutOfMemory;

/* What the data is read from: the ROM itself unless it is converted where it lies */
static const u8 *sOriginal = (const u8 *)ROM_ADDRESS;
static bool32 sInPlace;

static void *resolve(u32 address, u32 from, u32 type, bool32 plain);

u32 rom_data_read_word(u32 address)
{
    const u8 *p = sOriginal + (address - ROM_ADDRESS);

    return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24;
}

const void *rom_data_original(const void *data)
{
    return sOriginal + ((uptr)data - ROM_ADDRESS);
}

/* The last entry whose address is not above `address`; every table begins with its address. */
static const void *find_entry(const void *table, u32 count, u32 entrySize, u32 address)
{
    const u8 *entries = table;
    u32 low = 0;
    u32 high = count;

    while (low < high)
    {
        u32 middle = (low + high) / 2;

        if (*(const u32 *)(entries + middle * entrySize) <= address)
            low = middle + 1;
        else
            high = middle;
    }

    return low == 0 ? NULL : entries + (low - 1) * entrySize;
}

static const struct RomSymbol *find_symbol(u32 address)
{
    const struct RomSymbol *symbol = find_entry(gRomSymbols, gRomSymbolCount, sizeof(*symbol), address);

    return symbol != NULL && address - symbol->address < symbol->size ? symbol : NULL;
}

u32 rom_data_symbol_size(u32 address)
{
    const struct RomSymbol *symbol = find_symbol(address);

    return symbol != NULL ? symbol->address + symbol->size - address : 0;
}

/* Mario Bros. has other variables at the same addresses. */
static bool32 is_mario_bros(u32 address)
{
    return address >= MARIO_BROS_START && address < MARIO_BROS_END;
}

static void *ram_pointer(u32 address, bool32 marioBros)
{
    u32 i;
    u32 programs = 0;

    for (i = 0; i < gRamSymbolCount; i++)
    {
        const struct RamSymbol *symbol = &gRamSymbols[i];

        if (i != 0 && symbol->address < symbol[-1].address)
            programs++;
        if (programs == marioBros && address - symbol->address < symbol->size)
            return (u8 *)symbol->memory + (address - symbol->address);
    }

    return NULL;
}

static void *arena_alloc(u32 size)
{
    void *memory = sArena + sArenaUsed;

    size = ALIGN_UP(size, 16);
    if (size > ARENA_SIZE - sArenaUsed)
        return NULL;

    sArenaUsed += size;
    return memory;
}

static struct RomCopy *copy_of(u32 address, u32 type, u32 count, void *memory)
{
    struct RomCopy **bucket = &sBuckets[(address / 4 * 31 + type) % COPY_BUCKETS];
    struct RomCopy *copy;

    for (copy = *bucket; copy != NULL; copy = copy->nextInBucket)
        if (copy->address == address && copy->type == type)
            return copy;

    copy = arena_alloc(sizeof(*copy));
    if (copy != NULL && memory == NULL)
        memory = arena_alloc(count * gRomTypes[type].portSize);
    if (copy == NULL || memory == NULL)
    {
        sOutOfMemory = TRUE;
        return NULL;
    }

    copy->address = address;
    copy->type = type;
    copy->count = count;
    copy->memory = memory;
    copy->nextInBucket = *bucket;
    *bucket = copy;
    copy->nextToDo = sToDo;
    sToDo = copy;
    sStats->copies++;
    sStats->copiedBytes += count * gRomTypes[type].portSize;
    return copy;
}

/* The copy of the element of that type at `address`, with everything in front of and behind it in its table */
static void *copied(u32 address, u32 type)
{
    const struct RomSymbol *symbol = find_symbol(address);
    u32 size = gRomTypes[type].size;
    u32 start = address;
    u32 count = 1;
    struct RomCopy *copy;

    if (symbol != NULL && size != 0)
    {
        if ((address - symbol->address) % size == 0)
            start = symbol->address;
        count = (symbol->address + symbol->size - start) / size;
        if (count <= (address - start) / size)
            count = (address - start) / size + 1;
    }

    copy = copy_of(start, type, count, NULL);
    if (copy == NULL)
        return NULL;
    return copy->memory + (size != 0 ? (address - start) / size * gRomTypes[type].portSize : 0);
}

static void *rom_function(u32 address)
{
    const struct RomFunction *entry;

    address &= ~1;
    entry = find_entry(gRomFunctions, gRomFunctionCount, sizeof(*entry), address);
    return entry != NULL && entry->address == address ? (void *)entry->function : NULL;
}

/* What `address`, which was found at `from`, is in the port */
static void *resolve(u32 address, u32 from, u32 type, bool32 plain)
{
    const struct RomSymbol *symbol;
    void *place;

    switch (address >> 24)
    {
    case 0x02:
    case 0x03:
        place = ram_pointer(address, is_mario_bros(from));
        if (place != NULL)
            return place;
        if (address >> 24 == 0x02 && (address & 0xFFFFFF) < HW_EWRAM_SIZE)
            return gHwEwram + (address & 0xFFFFFF);
        if (address >> 24 == 0x03 && (address & 0xFFFFFF) < HW_IWRAM_SIZE)
            return gHwIwram + (address & 0xFFFFFF);
        break;
    case 0x04:
        if ((address & 0xFFFFFF) < HW_IO_SIZE)
            return gHwIo + (address & 0xFFFFFF);
        break;
    case 0x05:
        if ((address & 0xFFFFFF) < HW_PLTT_SIZE)
            return gHwPltt + (address & 0xFFFFFF);
        break;
    case 0x06:
        if ((address & 0xFFFFFF) < HW_VRAM_SIZE)
            return gHwVram + (address & 0xFFFFFF);
        break;
    case 0x07:
        if ((address & 0xFFFFFF) < HW_OAM_SIZE)
            return gHwOam + (address & 0xFFFFFF);
        break;
    case 0x08:
        if (sInPlace)
        {
            place = rom_function(address);
            return place != NULL ? place : (void *)(uptr)address;
        }
        if (type != 0)
            return copied(address, type);
        if (plain)
            break;

        symbol = find_symbol(address);
        if (symbol != NULL && symbol->type != 0)
            return copied(address, symbol->type);

        place = symbol == NULL ? rom_function(address) : NULL;
        if (place != NULL)
            return place;
        if (symbol == NULL)
            sStats->oddPointers++;
        break;
    }

    return (void *)(uptr)address;
}

static void convert(u8 *memory, u32 address, u32 number)
{
    const struct RomType *type = &gRomTypes[number];
    u32 i;
    u32 k;

    switch (type->kind)
    {
    case ROM_TYPE_FUNCTION:
    {
        u32 value = rom_data_read_word(address);
        void *function = rom_function(value);

        if (value >> 24 == 0x08 && function == NULL && find_symbol(value) == NULL)
            sStats->missingFunctions++;
        *(void **)memory = function;
        break;
    }
    case ROM_TYPE_POINTER:
        *(void **)memory = resolve(rom_data_read_word(address), address, type->of, type->count);
        break;
    case ROM_TYPE_ADDRESS:
        *(uptr *)memory = (uptr)resolve(rom_data_read_word(address), address, 0, FALSE);
        break;
    case ROM_TYPE_ARRAY:
        for (i = 0; i < type->count; i++)
            convert(memory + i * gRomTypes[type->of].portSize, address + i * gRomTypes[type->of].size, type->of);
        break;
    case ROM_TYPE_RECORD:
        for (i = 0; i < type->count; i++)
        {
            const struct RomField *field = &gRomFields[type->of + i];

            for (k = 0; k < field->bytes; k++)
                memory[field->portOffset + k] = ((const u8 *)(uptr)address)[field->offset + k];
            if (field->bytes == 0)
                convert(memory + field->portOffset, address + field->offset, field->type);
        }
        break;
    }
}

/* These classes get the task inside the object, and find the object at a distance that depends on the layout. */
static void fix_script_class(struct TaskDesc *klass)
{
    klass->info.thisOffset = -(s32)OFFSET_OF(struct FieldScript, task);
    klass->run.thisOffset = -(s32)OFFSET_OF(struct FieldScript, task);
}

/* Magikoopa makes a random enemy stronger: slot 1 + random(5), until there is one. Alone in slot 0 it went on for
 * ever. After a miss this looks whether slots 1 to 5 are empty, and only then takes slot 0. */
#define SPELL_MISS 0xCE0000 /* unused space in the ROM */

static const u8 sSpellMiss[] = {
    0x36, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x50, 0x00, 0x00, 0x00, 0x00, /* s0 = 5 */
    0x64, 0x40, 0x00, 0x83, 0x40, /* loop: t0 = is there an enemy in slot s0 */
    0x3F, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC0, 0xD0, 0x57, 0x29, 0x08, /* yes: pick again */
    0x36, 0x40, 0x10, 0x20, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x10, /* s0 -= 1 */
    0x3F, 0x10, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x00, 0xCE, 0x08, /* s0 != 0: loop */
    0x02, 0x00, 0xF7, 0x57, 0x29, 0x08, /* go on with slot 0 */
};

void rom_data_fix_scripts(u8 *rom)
{
    u32 i;

    for (i = 0; i < sizeof(sSpellMiss); i++)
        rom[SPELL_MISS + i] = sSpellMiss[i];

    /* where the script goes after a miss */
    rom[0x2957F3] = (u8)SPELL_MISS;
    rom[0x2957F4] = (u8)(SPELL_MISS >> 8);
    rom[0x2957F5] = SPELL_MISS >> 16;
}

bool32 rom_data_load(const u8 *rom, u32 size, struct RomLoadStats *stats)
{
    u32 i;

    if ((uptr)rom != ROM_ADDRESS)
        return FALSE;

    gRomStart = (uptr)rom;
    gRomEnd = (uptr)rom + size;
    sStats = stats;

    for (i = 0; i < gRomSymbolCount; i++)
    {
        const struct RomSymbol *symbol = &gRomSymbols[i];

        if (symbol->copy != NULL)
            copy_of(symbol->address, symbol->type, symbol->count, symbol->copy);
    }

    while (sToDo != NULL && !sOutOfMemory)
    {
        struct RomCopy *copy = sToDo;
        const struct RomType *type = &gRomTypes[copy->type];

        sToDo = copy->nextToDo;
        for (i = 0; i < copy->count; i++)
            convert(copy->memory + i * type->portSize, copy->address + i * type->size, copy->type);
    }

    fix_script_class(&gFieldScriptClass);
    fix_script_class(&gSideScriptClass);
    return !sOutOfMemory;
}

/* ==========================================================================
 * Conversion in place
 * ========================================================================== */

/* A table that something points to. Its end is often unknown: it goes on until the next thing that something
 * points to, and pointers end where a value cannot be one. */
struct RomTable
{
    u32 address;
    u32 type;
    u32 count;    /* 0: unknown */
    u32 pointers; /* elements that were followed */
    struct RomTable *nextInBucket;
};

static struct RomTable **sTableBuckets;
static struct RomTable *sTables;
static u32 sTableCount;
static u32 sTableMax;
static u8 *sStarts; /* a bit for every byte of the ROM: something points to it */
static u32 sRomSize;

static bool32 is_start(u32 address)
{
    u32 offset = address - ROM_ADDRESS;

    return offset < sRomSize && (sStarts[offset / 8] >> (offset % 8) & 1);
}

static void add_start(u32 address)
{
    u32 offset = address - ROM_ADDRESS;

    if (offset < sRomSize)
        sStarts[offset / 8] |= 1 << (offset % 8);
}

static bool32 has_pointers(u32 number)
{
    const struct RomType *type = &gRomTypes[number];
    u32 i;

    switch (type->kind)
    {
    case ROM_TYPE_POINTER:
    case ROM_TYPE_FUNCTION:
    case ROM_TYPE_ADDRESS:
        return TRUE;
    case ROM_TYPE_ARRAY:
        return has_pointers(type->of);
    case ROM_TYPE_RECORD:
        for (i = 0; i < type->count; i++)
        {
            const struct RomField *field = &gRomFields[type->of + i];

            if (field->bytes == 0 && field->bits == 0 && has_pointers(field->type))
                return TRUE;
        }
        break;
    }

    return FALSE;
}

static bool32 can_be_pointer(u32 value, bool32 toFunction)
{
    if (value == 0)
        return TRUE;
    if (toFunction)
        return rom_function(value) != NULL;

    switch (value >> 24)
    {
    case 0x02:
        return (value & 0xFFFFFF) < HW_EWRAM_SIZE;
    case 0x03:
        return (value & 0xFFFFFF) < HW_IWRAM_SIZE;
    case 0x04:
        return (value & 0xFFFFFF) < HW_IO_SIZE;
    case 0x05:
    case 0x06:
    case 0x08:
        return TRUE;
    }

    return FALSE;
}

/* Whether the pointers of the element at `address` can be some */
static bool32 can_be_element(u32 address, u32 number)
{
    const struct RomType *type = &gRomTypes[number];
    u32 i;

    switch (type->kind)
    {
    case ROM_TYPE_POINTER:
    case ROM_TYPE_FUNCTION:
        return can_be_pointer(rom_data_read_word(address), type->kind == ROM_TYPE_FUNCTION);
    case ROM_TYPE_ARRAY:
        for (i = 0; i < type->count && has_pointers(type->of); i++)
            if (!can_be_element(address + i * gRomTypes[type->of].size, type->of))
                return FALSE;
        break;
    case ROM_TYPE_RECORD:
        for (i = 0; i < type->count; i++)
        {
            const struct RomField *field = &gRomFields[type->of + i];

            if (field->bytes == 0 && field->bits == 0 && !can_be_element(address + field->offset, field->type))
                return FALSE;
        }
        break;
    }

    return TRUE;
}

static void add_table(u32 address, u32 type, u32 count)
{
    struct RomTable **bucket = &sTableBuckets[(address / 2 * 31 + type) % COPY_BUCKETS];
    struct RomTable *table;

    add_start(address);
    for (table = *bucket; table != NULL; table = table->nextInBucket)
        if (table->address == address && table->type == type)
            return;

    if (sTableCount == sTableMax)
    {
        sOutOfMemory = TRUE;
        return;
    }

    table = &sTables[sTableCount++];
    table->address = address;
    table->type = type;
    table->count = count;
    table->pointers = 0;
    table->nextInBucket = *bucket;
    *bucket = table;
}

static void follow_pointers(u32 address, u32 number)
{
    const struct RomType *type = &gRomTypes[number];
    u32 value;
    u32 i;

    switch (type->kind)
    {
    case ROM_TYPE_POINTER:
        value = rom_data_read_word(address);
        if (value - ROM_ADDRESS >= sRomSize)
            break;
        if (type->of != 0)
            add_table(value, type->of, 0);
        else
            add_start(value);
        break;
    case ROM_TYPE_ADDRESS:
        add_start(rom_data_read_word(address));
        break;
    case ROM_TYPE_ARRAY:
        for (i = 0; i < type->count && has_pointers(type->of); i++)
            follow_pointers(address + i * gRomTypes[type->of].size, type->of);
        break;
    case ROM_TYPE_RECORD:
        for (i = 0; i < type->count; i++)
        {
            const struct RomField *field = &gRomFields[type->of + i];

            if (field->bytes == 0 && field->bits == 0)
                follow_pointers(address + field->offset, field->type);
        }
        break;
    }
}

/* The end of the symbol at `address`, or of the space between two symbols */
static u32 end_of_symbol(u32 address)
{
    const struct RomSymbol *symbol = find_symbol(address);

    if (symbol != NULL)
        return symbol->address + symbol->size;

    symbol = find_entry(gRomSymbols, gRomSymbolCount, sizeof(*symbol), address);
    symbol = symbol != NULL ? symbol + 1 : gRomSymbols;
    return symbol < gRomSymbols + gRomSymbolCount ? symbol->address : ROM_ADDRESS + sRomSize;
}

static void find_pointers(struct RomTable *table)
{
    u32 size = gRomTypes[table->type].size;
    u32 end = end_of_symbol(table->address);
    u32 address = table->address;

    if (size == 0 || !has_pointers(table->type))
        return;

    while (table->count != 0 ? table->pointers < table->count
                             : address + size <= end && (table->pointers == 0 || !is_start(address)) &&
                                   can_be_element(address, table->type))
    {
        follow_pointers(address, table->type);
        address += size;
        table->pointers++;
    }
}

/* From an address to where the converted data goes */
static uptr sShift;
static bool32 sToGba;

static void convert_bitfield(u32 address, const struct RomField *field)
{
    u8 *memory = (u8 *)(address + sShift);
    const u8 *original = sOriginal + (address - ROM_ADDRESS);
    u32 i;

    for (i = 0; i < field->bits; i++)
    {
        u32 from = field->offset + i;
        u32 to = field->portOffset + field->bits - 1 - i;
        u32 mask = 0x80 >> (to % 8);
        bool32 set;

        if (sToGba)
        {
            set = original[to / 8] & mask;
            to = from;
            mask = 1 << (to % 8);
        }
        else
        {
            set = original[from / 8] >> (from % 8) & 1;
        }

        if (set)
            memory[to / 8] |= mask;
        else
            memory[to / 8] &= ~mask;
    }
}

static void convert_in_place(u32 address, u32 number)
{
    const struct RomType *type = &gRomTypes[number];
    u32 value;
    u32 i;

    switch (type->kind)
    {
    case ROM_TYPE_POINTER:
    case ROM_TYPE_FUNCTION:
        value = rom_data_read_word(address);
        if (can_be_pointer(value, type->kind == ROM_TYPE_FUNCTION))
            *(void **)(address + sShift) = resolve(value, address, 0, FALSE);
        break;
    case ROM_TYPE_ADDRESS:
        *(uptr *)(address + sShift) = (uptr)resolve(rom_data_read_word(address), address, 0, FALSE);
        break;
    case ROM_TYPE_NUMBER:
        for (i = 0; i < type->size; i++)
            ((u8 *)(address + sShift))[i] = sOriginal[address - ROM_ADDRESS + type->size - 1 - i];
        break;
    case ROM_TYPE_ARRAY:
        for (i = 0; i < type->count; i++)
            convert_in_place(address + i * gRomTypes[type->of].size, type->of);
        break;
    case ROM_TYPE_RECORD:
        for (i = 0; i < type->count; i++)
        {
            const struct RomField *field = &gRomFields[type->of + i];

            if (field->bits != 0)
                convert_bitfield(address, field);
            else if (field->bytes == 0)
                convert_in_place(address + field->offset, field->type);
        }
        break;
    }
}

void rom_data_convert_as(void *to, u32 address, u32 type)
{
    u32 i;

    sShift = (uptr)to - address;
    if (sShift != 0)
        for (i = 0; i < gRomTypes[type].size; i++)
            ((u8 *)to)[i] = sOriginal[address - ROM_ADDRESS + i];
    convert_in_place(address, type);
    sShift = 0;
}

void rom_data_convert_image(void *to, const void *from, u32 type, bool32 toGba)
{
    const u8 *original = sOriginal;

    sOriginal = from;
    sToGba = toGba;
    rom_data_convert_as(to, ROM_ADDRESS, type);
    sToGba = FALSE;
    sOriginal = original;
}

void rom_data_swap(u32 address, u32 count)
{
    u32 i;

    for (i = 0; i < count; i++, address += 2)
        *(u16 *)(uptr)address = rom_data_read_word(address);
}

static void convert_table(const struct RomTable *table)
{
    u32 size = gRomTypes[table->type].size;
    u32 count = table->count;
    u32 i;

    if (size == 0)
        return;

    if (count == 0)
    {
        u32 end = end_of_symbol(table->address);

        for (i = table->address + 1; i < end && !is_start(i); i++)
            ;
        count = (i - table->address) / size;
        if (count == 0)
            count = 1;
        if (table->pointers != 0 && count > table->pointers)
            count = table->pointers;
    }

    for (i = 0; i < count; i++)
        convert_in_place(table->address + i * size, table->type);
    sStats->copies++;
    sStats->copiedBytes += count * size;
}

/* Each begins with the offsets of its tiles, the first of which is also the length of that list. */
static void convert_tile_archives(void)
{
    const struct RomSymbol *archives = find_symbol((u32)(uptr)gTileArchives);
    u32 i;
    u32 k;

    for (i = 0; i < archives->size; i += 4)
    {
        u32 archive = rom_data_read_word(archives->address + i);

        for (k = 0; k < rom_data_read_word(archive); k += 4)
            *(u32 *)(uptr)(archive + k) = rom_data_read_word(archive + k);
    }
}

bool32 rom_data_convert(u8 *rom, const u8 *original, u32 size, void *work, u32 workSize, struct RomLoadStats *stats)
{
    u32 fixed = COPY_BUCKETS * sizeof(*sTableBuckets) + size / 8;
    u32 i;

    if ((uptr)rom != ROM_ADDRESS || workSize < fixed)
        return FALSE;

    for (i = 0; i < workSize / 4; i++)
        ((u32 *)work)[i] = 0;

    gRomStart = (uptr)rom;
    gRomEnd = (uptr)rom + size;
    sRomSize = size;
    sOriginal = original;
    sInPlace = TRUE;
    sStats = stats;
    sTableBuckets = work;
    sStarts = (u8 *)&sTableBuckets[COPY_BUCKETS];
    sTables = (struct RomTable *)(sStarts + size / 8);
    sTableMax = (workSize - fixed) / sizeof(*sTables);

    for (i = 0; i < gRomSymbolCount; i++)
        if (gRomSymbols[i].type != 0)
            add_table(gRomSymbols[i].address, gRomSymbols[i].type, gRomSymbols[i].count);
    for (i = 0; i < sTableCount; i++)
        find_pointers(&sTables[i]);
    /* those of the symbols, which come first, are the surest: they go last */
    for (i = sTableCount; i > 0; i--)
        convert_table(&sTables[i - 1]);
    convert_tile_archives();
#ifdef BIG_ENDIAN_PORT
    byte_order_convert();
#endif

    fix_script_class(&gFieldScriptClass);
    fix_script_class(&gSideScriptClass);
    return !sOutOfMemory;
}

void *gba_pointer(u32 address)
{
    return address >> 24 == 0x08 && rom_function(address) != NULL ? rom_function(address) : resolve(address, address, 0, FALSE);
}

void ram_variables_clear(const void *kept)
{
    u32 i;
    u32 k;

    for (i = 0; i < gRamSymbolCount; i++)
        for (k = 0; gRamSymbols[i].memory != kept && k < gRamSymbols[i].portSize; k++)
            ((u8 *)gRamSymbols[i].memory)[k] = 0;
}
