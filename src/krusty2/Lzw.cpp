// Lzw.cpp
//
// The LZW decoder for compressed images: variable-width codes, read through
// a bit string, into a dictionary kept in banks.

#include "Lzw.h"

#include "DebugAlloc.h"
#include "GR_BitString.h"

// Three floats, for the constants below.
//! codegen: a constructor, so each constant is built in a temporary and copied -> LZW.md#the-vector-constants
struct LzwConstVec3 {
    float x, y, z;
    LzwConstVec3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
};
// The zero vector and the three unit axes. Nothing in this file reads them.
//! codegen: unused; these four give retail's initializers -> LZW.md#the-vector-constants
static const LzwConstVec3 kVec3Zero = LzwConstVec3(0.0f, 0.0f, 0.0f);
static const LzwConstVec3 kVec3XAxis = LzwConstVec3(1.0f, 0.0f, 0.0f);
static const LzwConstVec3 kVec3YAxis = LzwConstVec3(0.0f, 1.0f, 0.0f);
static const LzwConstVec3 kVec3ZAxis = LzwConstVec3(0.0f, 0.0f, 1.0f);

// The decoder's constants: the dictionary size and the special codes.
#define LZW_TABLE_SIZE    35023                       // entries
#define LZW_TABLE_BANKS   ((LZW_TABLE_SIZE >> 8) + 1) // 137 banks of 256
#define LZW_END_OF_STREAM 256
#define LZW_BUMP_CODE     257
#define LZW_FLUSH_CODE    258
#define LZW_FIRST_CODE    259
#define LZW_UNUSED        -1

// One dictionary entry; a bank holds 256. The decoder reads parentCode and
// character; the reset marks codeValue unused (an encoder's code value; no
// encoder is linked).
struct LzwDictionaryEntry {
    int codeValue;
    unsigned int parentCode;
    char character;
};

#define LZW_DICT(i) g_lzwDictionary[(i) >> 8][(i) & 0xff]

unsigned int g_lzwNextCode;
char g_lzwDecodeStack[LZW_TABLE_SIZE];
unsigned int g_lzwNextBumpCode;
int g_lzwCodeBits;
LzwDictionaryEntry* g_lzwDictionary[LZW_TABLE_BANKS];

// Marks every entry unused and restarts at 9-bit codes.
void LzwResetTable()
{
    unsigned int i;

    for (i = 0; i < LZW_TABLE_SIZE; i++)
        LZW_DICT(i).codeValue = LZW_UNUSED;
    g_lzwNextCode = LZW_FIRST_CODE;
    g_lzwCodeBits = 9;
    g_lzwNextBumpCode = 511;
}

// Allocates the banks still missing. On failure it frees the
// banks before the failing one and returns 0.
int LzwAllocateBanks()
{
    int i;

    for (i = 0; i < LZW_TABLE_BANKS; i++) {
        if (g_lzwDictionary[i] == 0) {
            g_lzwDictionary[i] = (LzwDictionaryEntry*)DebugCalloc(
                256, sizeof(LzwDictionaryEntry), __FILE__, 96);
            if (g_lzwDictionary[i] == 0) {
                for (int j = 0; j < i; j++) {
                    DebugFree(g_lzwDictionary[j], __FILE__, 104);
                    g_lzwDictionary[j] = 0;
                }
                return 0;
            }
        }
    }
    return 1;
}

// Pushes the string for `code` onto the decode stack (last character first)
// and returns the new depth.
//! codegen: inline, expanded at both call sites -> LZW.md#lzwdecodestring
inline unsigned int LzwDecodeString(unsigned int count, unsigned int code)
{
    while (code > 255) {
        g_lzwDecodeStack[count++] = LZW_DICT(code).character;
        code = LZW_DICT(code).parentCode;
    }
    g_lzwDecodeStack[count++] = (char)code;
    return count;
}

// The decode loop. The leading 32-bit word is read and dropped;
// a flush code restarts the dictionary, a bump code widens the codes, and a
// code not yet in the dictionary (the KwKwK case) decodes as the previous
// string plus its own first character.
//! codegen: writes through a cursor of its own, not `output` -> LZW.md#expandlzw
void ExpandLzw(unsigned char* output, const void* input, int size)
{
    unsigned int newCode;
    unsigned int oldCode;
    int character;
    unsigned int count;
    unsigned char* dst = output;

    GR_BitString bits(input, size * 8, 0);
    bits.ReadBits(32);
    if (!LzwAllocateBanks())
        return;
    for (;;) {
        LzwResetTable();
        oldCode = bits.ReadBits(g_lzwCodeBits);
        if (oldCode == LZW_END_OF_STREAM)
            return;
        character = oldCode;
        *dst++ = (unsigned char)oldCode;
        for (;;) {
            newCode = bits.ReadBits(g_lzwCodeBits);
            if (newCode == LZW_END_OF_STREAM)
                return;
            if (newCode == LZW_FLUSH_CODE)
                break;
            if (newCode == LZW_BUMP_CODE) {
                g_lzwCodeBits++;
                continue;
            }
            if (newCode >= g_lzwNextCode) {
                g_lzwDecodeStack[0] = (char)character;
                count = LzwDecodeString(1, oldCode);
            } else {
                count = LzwDecodeString(0, newCode);
            }
            character = g_lzwDecodeStack[count - 1];
            while (count > 0)
                *dst++ = g_lzwDecodeStack[--count];
            LZW_DICT(g_lzwNextCode).parentCode = oldCode;
            LZW_DICT(g_lzwNextCode).character = (char)character;
            g_lzwNextCode++;
            oldCode = newCode;
        }
    }
}
