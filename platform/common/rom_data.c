/* Makes the ROM's data usable: finds every table with pointers and copies it into the port's layout. */

#include "global.h"
#include "platform/hardware.h"
#include "platform/rom_data.h"
#include "struct/script.h"
#include "struct/task.h"

#define MARIO_BROS_START 0x08F50000
#define MARIO_BROS_END   0x08FDF73C
#define COPY_BUCKETS     0x4000
#define ARENA_SIZE       0x1800000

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

static void *resolve(u32 address, u32 from, u32 type, bool32 plain);

static u32 read_word(u32 address)
{
    const u8 *p = (const u8 *)(uptr)address;

    return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24;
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
        u32 value = read_word(address);
        void *function = rom_function(value);

        if (value >> 24 == 0x08 && function == NULL && find_symbol(value) == NULL)
            sStats->missingFunctions++;
        *(void **)memory = function;
        break;
    }
    case ROM_TYPE_POINTER:
        *(void **)memory = resolve(read_word(address), address, type->of, type->count);
        break;
    case ROM_TYPE_ADDRESS:
        *(uptr *)memory = (uptr)resolve(read_word(address), address, 0, FALSE);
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
