/* The heaps: blocks with a tag, taken and given back like by new and delete. */

#include "global.h"
#include "agb/libagbsyscall.h"
#include "system/heap.h"
#include "system/main.h"

extern const u8 gHeapTagBootFree[];

/* Header in front of every heap block; the blocks of a pool form a doubly linked list in address
   order. size counts the header; bit 0 (HEAP_BLOCK_FREE) is set while the block is free. tag names
   the block's owner (4 chars, not terminated). */
struct HeapBlock
{
    struct HeapBlock *prev;
    struct HeapBlock *next;
    u32 size;
    u8 tag[4];
};

#define HEAP_BLOCK_FREE 1

#ifdef PORT
/* Larger than on the GBA: the pointers in the blocks are, too. */
#define IWRAM_HEAP_SIZE 0x20000
#define EWRAM_HEAP_SIZE 0x100000

static struct HeapBlock sHeaps[2][EWRAM_HEAP_SIZE / sizeof(struct HeapBlock) + 1] ALIGNED(32);

#define end       sHeaps[0][0]
#define gHeapBase sHeaps[1][0]
#else
extern struct HeapBlock gHeapBase;
extern u8 gHeapInitTags[];
extern struct HeapBlock end;

#define EWRAM_HEAP_SIZE 0x3F378          /* what is left of EWRAM behind gHeapBase */
#endif

#define HEAP_FREE_TAG   gHeapTagBootFree /* tag of a free block */

/* Makes both heaps one free block each: heap 0 in IWRAM, heap 1 in EWRAM. Between heap 0 and the other stacks
   there is room for the stack of the unpack task. */
void init_heaps(void)
{
#ifdef PORT
    static const u32 sizes[2] = {IWRAM_HEAP_SIZE, EWRAM_HEAP_SIZE};
    s32 pool;
    s32 k;

    for (pool = 0; pool < 2; pool++)
    {
        struct HeapBlock *heap = sHeaps[pool];

        CpuFill32(0, heap, EWRAM_HEAP_SIZE);
        heap->size = sizes[pool] | HEAP_BLOCK_FREE;
        for (k = 0; k < 4; k++)
            heap->tag[k] = HEAP_FREE_TAG[k];
    }
#else
    u32 fill;
    struct HeapBlock *heap;
    const u32 *top;
    u32 start;
    s32 k;

    fill = 0;
    heap = &end;
    top = &gUnpackStackTop;
    start = (uptr)heap + UNPACK_STACK_SIZE;
    cpu_set(&fill, heap, CPU_SET_SRC_FIXED | CPU_SET_32BIT | ((*top - start) / 4 & 0x1FFFFF));
    heap->prev = NULL;
    heap->next = NULL;
    heap->size = (*top - start) | HEAP_BLOCK_FREE;

    for (k = 0; k < 4; k++)
        heap->tag[k] = HEAP_FREE_TAG[k];

    CpuFillFrom(fill, 0, &gHeapBase, EWRAM_HEAP_SIZE);
    gHeapBase.prev = NULL;
    gHeapBase.next = NULL;
    gHeapBase.size = EWRAM_HEAP_SIZE | HEAP_BLOCK_FREE;

    for (k = 0; k < 4; k++)
        gHeapInitTags[k] = HEAP_FREE_TAG[k];
#endif
}

/* Frees a block and merges it with free neighbours. */
void heap_free(void *p)
{
    struct HeapBlock *blk;
    struct HeapBlock *prev;
    struct HeapBlock *next;
    struct HeapBlock *after;
    s32 k;

    if (p == NULL)
        return;

    blk = (struct HeapBlock *)p - 1;
    prev = blk->prev;
    next = blk->next;
    blk->size = blk->size | HEAP_BLOCK_FREE;

    for (k = 0; k < 4; k++)
        blk->tag[k] = HEAP_FREE_TAG[k];

    if (next != NULL && (next->size & HEAP_BLOCK_FREE) != 0)
    {
        blk->size = blk->size + (next->size & ~1);
        after = next->next;
        blk->next = after;

        if (after != NULL)
            after->prev = blk;
    }

    if (prev != NULL && (prev->size & HEAP_BLOCK_FREE) != 0)
    {
        prev->size = prev->size + (blk->size & ~1);
        after = blk->next;
        prev->next = after;

        if (after != NULL)
            after->prev = prev;
    }
}

#define BLOCK_ABOVE(block, size) ((struct HeapBlock *)((u8 *)(block) + (size)))

/* Takes the first free block that is large enough from a heap (0: IWRAM, 1: EWRAM) and splits it if more than
   16 bytes would be left over. Returns NULL if nothing fits. */
void *heap_alloc_block(u32 pool, u32 size, const u8 *tag)
{
    struct HeapBlock *block;
    struct HeapBlock *rest;
    struct HeapBlock *next;
    u32 needed;
    u32 total;
    u32 blockSize;
    u32 left;
    s32 k;

    if (size == 0)
        return NULL;

    block = &gHeapBase;
    if (pool == 0)
        block = &end;

    size = (size + sizeof(void *) - 1) & ~(sizeof(void *) - 1);
    do
    {
        blockSize = block->size;
        if ((blockSize & HEAP_BLOCK_FREE) != 0)
        {
            needed = total = size + sizeof(struct HeapBlock);

            if (blockSize >= total)
            {
                blockSize &= ~HEAP_BLOCK_FREE;
                if (blockSize > size + 2 * sizeof(struct HeapBlock))
                {
                    /* split: the rest becomes a free block right after this one */
                    rest = BLOCK_ABOVE(block, total);
                    left = blockSize - sizeof(struct HeapBlock);
                    rest->size = (left - size) | HEAP_BLOCK_FREE;
                    rest->prev = block;
                    rest->next = next = block->next;

                    for (k = 0; k < 4; k++)
                        rest->tag[k] = HEAP_FREE_TAG[k];

                    if (next != NULL)
                        next->prev = rest;
                    block->size = needed;
                    block->next = rest;
                }
                else
                {
                    block->size = blockSize;
                }

                for (k = 0; k < 4; k++)
                    block->tag[k] = tag[k];

#ifdef PORT
                CpuFill32(0, block + 1, size); /* some of it is read before it is set */
#endif
                return block + 1;
            }
        }

        block = block->next;
    } while (block != NULL);

    return NULL;
}

void heap_delete_array(void *block)
{
    heap_free(block);
}

void heap_delete(void *block)
{
    heap_free(block);
}

/* The game's operator new[] with a heap and a tag; clear: filled with zeros. heap_new is the one for single
   objects. */
void *heap_new_array(u32 size, u32 pool, const u8 *tag, u8 clear)
{
    void *block;

    block = heap_alloc_block(pool, size, tag);

    if (clear != 0)
    {
        CpuFill32(0, block, size);
    }

    return block;
}

void *heap_new(u32 size, u32 pool, const u8 *tag, u8 clear)
{
    void *block;

    block = heap_alloc_block(pool, size, tag);

    if (clear != 0)
    {
        CpuFill32(0, block, size);
    }

    return block;
}
