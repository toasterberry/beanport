#include <windows.h>

#include "divide.h"

/* The original's divisions by zero give 0 and leave 0, this processor stops at them: takes over from there,
 * behind the instruction. */
LONG WINAPI divide_fault(EXCEPTION_POINTERS *info)
{
    CONTEXT *context = info->ContextRecord;
    DWORD code = info->ExceptionRecord->ExceptionCode;
    const unsigned char *at = (const unsigned char *)context->Rip;
    DWORD64 kept = 0;
    int mode;
    int rm;

    if (code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_INT_OVERFLOW)
        return EXCEPTION_CONTINUE_SEARCH;

    if (*at == 0x66)
    {
        kept = ~(DWORD64)0xFFFF;
        at++;
    }
    if ((*at & 0xF0) == 0x40)
        at++;
    if (*at++ != 0xF7 || (*at >> 3 & 6) != 6)
        return EXCEPTION_CONTINUE_SEARCH;

    mode = *at >> 6;
    rm = *at++ & 7;
    if (mode != 3)
    {
        if (rm == 4 && (*at++ & 7) == 5 && mode == 0)
            at += 4;
        if (mode == 1)
            at += 1;
        else if (mode == 2 || rm == 5)
            at += 4;
    }

    context->Rip = (DWORD64)at;
    context->Rax = code == EXCEPTION_INT_OVERFLOW ? context->Rax : context->Rax & kept;
    context->Rdx &= kept;
    return EXCEPTION_CONTINUE_EXECUTION;
}
