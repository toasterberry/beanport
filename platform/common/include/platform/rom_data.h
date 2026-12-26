#ifndef GUARD_PLATFORM_ROM_DATA_H
#define GUARD_PLATFORM_ROM_DATA_H

#include "gba/types.h"

/* The tables that tools/port/tables.py generates. Data without pointers is used where it lies in the ROM; the
 * rest is copied into the port's own layout when the game starts. A big-endian port with the GBA's pointer size
 * converts everything where it lies instead. */

enum RomTypeKind
{
    ROM_TYPE_RAW, /* without pointers, or unknown */
    ROM_TYPE_POINTER,
    ROM_TYPE_FUNCTION,
    ROM_TYPE_ADDRESS, /* a uptr */
    ROM_TYPE_ARRAY,
    ROM_TYPE_RECORD,
    ROM_TYPE_NUMBER /* only for big-endian ports */
};

struct RomType
{
    u8 kind;
    u32 size;     /* in the ROM */
    u32 portSize; /* in the copy */
    u32 of;       /* what a pointer or array is of; the first field of a record */
    u32 count;    /* elements or fields; for a pointer 1 if it is to data without pointers */
};

struct RomField
{
    u32 offset;
    u32 portOffset;
    u32 bytes; /* to copy as they are; 0: it has a type */
    u32 type;
    u32 bits; /* of a bitfield, whose offsets are in bits; the port's from the highest bit on */
};

struct RomSymbol
{
    u32 address;
    u32 size;
    u32 type;  /* of an element */
    u32 count; /* elements; 0 if a big-endian port has to find out */
    void *copy;
};

struct RamSymbol
{
    u32 address;
    u32 size;
    void *memory;
    u32 portSize;
};

struct RomFunction
{
    u32 address;
    void (*function)(void);
};

extern const struct RomType gRomTypes[];
extern const struct RomField gRomFields[];
extern const struct RomSymbol gRomSymbols[];
extern const struct RamSymbol gRamSymbols[];
extern const struct RomFunction gRomFunctions[];
extern const u32 gRomSymbolCount;
extern const u32 gRamSymbolCount;
extern const u32 gRomFunctionCount;

#define ROM_ADDRESS 0x08000000

struct RomLoadStats
{
    u32 copies;
    u32 copiedBytes;
    u32 missingFunctions;
    u32 oddPointers;
};

/* Copies the data with pointers. `rom` has to lie at ROM_ADDRESS. Returns FALSE if memory runs out. */
bool32 rom_data_load(const u8 *rom, u32 size, struct RomLoadStats *stats);

/* Turns the data at `rom`, which has to lie at ROM_ADDRESS, into the port's byte order. `original` is another copy
 * of the ROM, `work` is memory for the time of the call. Pixels, samples, scripts and other data without a type
 * stay as they are. */
bool32 rom_data_convert(u8 *rom, const u8 *original, u32 size, void *work, u32 workSize, struct RomLoadStats *stats);

/* The port's address for one of the GBA's */
void *gba_pointer(u32 address);

/* All but the one at `kept` */
void ram_variables_clear(const void *kept);

#endif /* GUARD_PLATFORM_ROM_DATA_H */
