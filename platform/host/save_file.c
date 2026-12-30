#include <stdio.h>
#include <string.h>

#include "platform/system.h"
#include "save_file.h"

#define SRM_EEPROM 0x20000 /* behind the place for other kinds of memory */
#define BLOCK_SIZE 8
#define WAIT       20 /* frames */

static u32 sWait;
static const char sMagic[] = "MALRPG"; /* at the start of the EEPROM */

static bool has_magic(const u8 *data, bool isReversed)
{
    int i;

    for (i = 0; sMagic[i] != 0; i++)
        if (data[isReversed ? BLOCK_SIZE - 1 - i : i] != (u8)sMagic[i])
            return false;
    return true;
}

static void reverse(u8 *data)
{
    int i;

    for (i = 0; i < EEPROM_SIZE; i++)
        if (i % BLOCK_SIZE < BLOCK_SIZE / 2)
        {
            int other = i ^ (BLOCK_SIZE - 1);
            u8 byte = data[i];

            data[i] = data[other];
            data[other] = byte;
        }
}

bool save_file_read(const char *path, u8 *data)
{
    static const long places[] = {0, SRM_EEPROM};
    FILE *file = fopen(path, "rb");
    int i;

    memset(data, 0xFF, EEPROM_SIZE);
    if (file == NULL)
        return false;

    for (i = 0; i < 2; i++)
    {
        if (fseek(file, places[i], SEEK_SET) != 0 || fread(data, 1, EEPROM_SIZE, file) != EEPROM_SIZE)
            break;
        if (has_magic(data, true) || has_magic(data, false))
        {
            if (!has_magic(data, true))
                reverse(data);
            fclose(file);
            return true;
        }
    }

    memset(data, 0xFF, EEPROM_SIZE);
    fclose(file);
    return false;
}

bool save_file_write(FILE *file, const char *path, const u8 *data)
{
    size_t length = strlen(path);
    int i;

    if (length > 4 && strcmp(path + length - 4, ".srm") == 0)
        for (i = 0; i < SRM_EEPROM; i++)
            if (putc(0xFF, file) == EOF)
                return false;
    return fwrite(data, 1, EEPROM_SIZE, file) == EEPROM_SIZE;
}

void save_file_changed(void)
{
    sWait = WAIT;
}

bool save_file_is_due(void)
{
    return sWait != 0 && --sWait == 0;
}

bool save_file_is_behind(void)
{
    return sWait != 0;
}
