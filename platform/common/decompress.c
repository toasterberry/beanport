/* C version of system/decompress.s, which describes the format */

#include "global.h"
#include "platform/draw_routines.h"
#include "platform/rom_data.h"

void decompress(const void *packed, void *unpacked)
{
    const u8 *src = packed;
    u8 *dst = unpacked;

    src += 1 + (*src >> 6);

    for (;;)
    {
        u32 command = *src++;
        u32 count = (command & 0x1F) + 1;
        u8 value;

        if (command < 0x80)
        {
            const u8 *from;
            u32 low = *src++;

            if (command == 0x7F && low == 0xFF)
            {
#ifdef BIG_ENDIAN_PORT
                byte_order_unpacked(packed, unpacked, dst - (u8 *)unpacked);
#endif
                return;
            }

            from = dst - 0x400 + ((command & 3) << 8 | low);

            for (count = (command >> 2) + 2; count != 0; count--)
                *dst++ = *from++;

            continue;
        }

        switch (command & 0x60)
        {
        case 0x00:
            for (; count != 0; count--)
                *dst++ = *src++;
            break;
        case 0x20:
            for (; count != 0; count--)
            {
                *dst++ = 0;
                *dst++ = *src++;
            }
            break;
        case 0x40:
            value = *src++;

            for (count++; count != 0; count--)
                *dst++ = value;
            break;
        case 0x60:
            if (command == 0xFF)
                count = *src++ + 32;

            for (; count != 0; count--)
                *dst++ = 0;
            break;
        }
    }
}
