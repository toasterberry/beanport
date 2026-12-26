#ifndef GUARD_STRUCT_LANG_TEXT_H
#define GUARD_STRUCT_LANG_TEXT_H

#include "global.h"
#include "struct/sys.h"

/* A text in each of the five languages (index: gSys.lang) */
struct LangText
{
    u8 *text[5];
};

extern const u8 gText[];

/* The text of a language from a list that lies in the ROM, such as those of the scripts */
#ifdef PORT
#define ROM_TEXT(list, lang) ((u8 *)(uptr)((const u32 *)(list))[lang])
#else
#define ROM_TEXT(list, lang) (list)[lang]
#endif

/* The text of a language at gText + off; LANG_TEXT: of the language that is chosen (needs struct/sys.h) */
#ifdef PORT
#define TEXT_IN(lang, off) ROM_TEXT(gText + (off), lang)
#else
#define TEXT_IN(lang, off) (((const struct LangText *)(gText + (off)))->text[lang])
#endif
#define LANG_TEXT(off)     TEXT_IN(gSys.lang, off)

#endif /* GUARD_STRUCT_LANG_TEXT_H */
