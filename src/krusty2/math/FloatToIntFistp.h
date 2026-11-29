// FloatToIntFistp.h -- EXPERIMENT (docs/INLINE_ASM_FLOATTOINT.md): retail's inline-asm
// float-to-int helper, reconstructed from its expansions.  The name, the parameter order and
// the header are provisional (no symbol, string or other evidence names any of them); the
// instruction shape is from the bytes.
//
// Confirmed (retail bytes): 83 expansions in 25 functions of
//   fld  dword ptr [ebp+t]       ; the float argument's frame home
//   mov  eax, dword ptr [ebp+o]  ; the destination pointer, also frame-homed
//   fistp dword ptr [eax]
// always through eax and always in a function with an ebp frame.  In 74 of them the float
// was stored to [ebp+t] by the instruction just before (fstp dword ptr [ebp+t]); in the other
// 9 other instructions sit between (a scheduled pointer store, or an earlier home).  The store rounds the argument to binary32, then FISTP
// rounds it to int under the current x87 control word (round-to-nearest-even by default;
// out-of-range values and NaNs store 0x80000000).  No out-of-line copy exists in retail.
// Inferred: an inline function whose body is this three-instruction asm block; VC6 SP3 /O2
// expands it to exactly these sequences (it homes both inlined parameters in the frame
// because the asm block names them, and the asm block gives the caller its ebp frame).
#ifndef MCM2_FLOAT_TO_INT_FISTP_H
#define MCM2_FLOAT_TO_INT_FISTP_H

inline void FloatToIntFistp(int* out, float value)
{
    __asm fld value
    __asm mov eax, out
    __asm fistp dword ptr [eax]
}

#endif
