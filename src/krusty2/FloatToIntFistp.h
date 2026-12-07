// FloatToIntFistp.h
//
// Float to int with fistp. The value is rounded to a float first, then to an
// int under the current x87 rounding mode (to nearest even by default, where a
// C cast truncates); out-of-range values and NaNs give 0x80000000.
#ifndef FLOAT_TO_INT_FISTP_H
#define FLOAT_TO_INT_FISTP_H

//! asm -> INLINE_ASM_FLOATTOINT.md#evidence
inline void FloatToIntFistp(float value, int* result)
{
    __asm fld value
    __asm mov eax, result
    __asm fistp dword ptr [eax]
}

#endif
