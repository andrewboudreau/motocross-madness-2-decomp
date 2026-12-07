// ShadowFill.cpp -- the shadow-map triangle fill: the edge constructor 0x00461d60 and
// the rasteriser 0x00461e60 that ProjectedShadow.h declares.
//
// Evidence:
//  * Confirmed (bytes): both follow FileStream's code (0x00460d10..0x00461d57) and run to
//    0x004624c4 with the fill's three jump tables. There is no __FILE__ literal and no
//    RTTI, so this file name is ours and provisional (docs/FILESTREAM.md).
//  * Confirmed (bytes): 0x00461d60 holds two copies of one floor-division block
//    (`cmp esi, 0`, `xor edx, edx` before `idiv`), the inline-asm FloorDivMod below
//    (docs/INLINE_ASM.md). 0x00461e60 is compiled C: an esp frame, `test` zero checks
//    and switch jump tables.
//  * Strong inference: the code follows Chris Hecker's integer-DDA triangle filler
//    ("Perspective Texture Mapping", Game Developer, 1995-96; recalled, not checked
//    against the published listing). The edge holds his fields in his order and is
//    built by a constructor; the fill sorts the corners with his MiddleForCompare /
//    BottomForCompare codes, picks MiddleIsLeft and runs his two `while (Height--)`
//    loops. A 16-bit span fill takes the place of DrawScanLine.
//  * Names are ours (tier 3).
#include "shadow/ProjectedShadow.h"

// One edge of the triangle, stepped a row at a time with an integer error term
// (0x1c bytes, three on the fill's stack).
struct ShadowEdge {
    int x;              // +0x00
    int xStep;          // +0x04 floor(dx / dy)
    int numerator;      // +0x08 dx mod dy
    int denominator;    // +0x0c dy
    int errorTerm;      // +0x10
    int y;              // +0x14 first row
    int height;         // +0x18 rows

    ShadowEdge(const int* points, int top, int bottom);
    void Step();
};

// Floor division with a non-negative remainder (`divisor` > 0). Inline
// assembly in the original (docs/INLINE_ASM.md).
static inline void FloorDivMod(int dividend, int divisor, int* quotient, int* remainder)
{
    __asm {
        mov esi, dividend
        mov edi, divisor
        cmp esi, 0
        jl negative
        mov eax, esi
        xor edx, edx
        idiv edi
        mov ecx, quotient
        mov [ecx], eax
        mov eax, remainder
        mov [eax], edx
        jmp done
    negative:
        mov eax, esi
        xor edx, edx
        neg eax
        idiv edi
        mov ecx, quotient
        neg eax
        mov [ecx], eax
        mov ebx, remainder
        cmp edx, 0
        je exact
        dec dword ptr [ecx]             ; round the quotient down
        sub edi, edx                    ; and make the remainder positive
        mov [ebx], edi
        jmp done
    exact:
        mov [ebx], edx
    done:
    }
}

// 0x00461d60 (thiscall, ret 0xc). Exact (251/251). A constructor: retail copies
// `this` to eax on entry and returns it. The initial numerator is a named local;
// passed to FloorDivMod as an expression, VC6 forms &errorTerm before the products
// (223/251).
ShadowEdge::ShadowEdge(const int* points, int top, int bottom)
{
    y = points[top * 2 + 1];
    height = points[bottom * 2 + 1] - y;
    if (height) {
        int dy = points[bottom * 2 + 1] - points[top * 2 + 1];
        int dx = points[bottom * 2] - points[top * 2];
        int initialNumerator = dx * y - dx * points[top * 2 + 1] + dy * points[top * 2] - 1 + dy;
        FloorDivMod(initialNumerator, dy, &x, &errorTerm);
        FloorDivMod(dx, dy, &xStep, &numerator);
        denominator = dy;
    }
}

// Inline in retail: every row of 0x00461e60 steps its two edges in place.
inline void ShadowEdge::Step()
{
    x += xStep;
    y++;
    height--;
    errorTerm += numerator;
    if (errorTerm >= denominator) {
        x++;
        errorTerm -= denominator;
    }
}

// Fills `count` 16-bit cells (inline at each of retail's three spans): one cell to
// reach a 4-byte boundary, the cells in pairs as dwords of the doubled value `pair`,
// then the odd last cell.  The pairs go in blocks of sixteen; each block switches on
// the index of its last pair (15 or more: the whole block) and stores from the top
// down, the jump-table dispatch retail has at every span.
static inline void FillSpan(short* cell, int count, unsigned long pair, short value)
{
    if (count <= 0)
        return;
    if ((unsigned long)cell & 2) {
        *cell++ = value;
        count--;
    }
    int pairs = count >> 1;
    if (pairs > 0) {
        unsigned long* block = (unsigned long*)cell;
        int last = pairs - 1;
        unsigned blocks = (unsigned)(pairs + 15) >> 4;
        do {
            switch (last) {
            default: block[15] = pair;
            case 14: block[14] = pair;
            case 13: block[13] = pair;
            case 12: block[12] = pair;
            case 11: block[11] = pair;
            case 10: block[10] = pair;
            case 9: block[9] = pair;
            case 8: block[8] = pair;
            case 7: block[7] = pair;
            case 6: block[6] = pair;
            case 5: block[5] = pair;
            case 4: block[4] = pair;
            case 3: block[3] = pair;
            case 2: block[2] = pair;
            case 1: block[1] = pair;
            case 0: block[0] = pair;
            }
            last -= 16;
            block += 16;
        } while (--blocks);
    }
    if (count & 1)
        cell[count - 1] = value;
}

// 0x00461e60: rasterises the triangle `points` (three {x, y}) into the
// (1 << shift)-wide buffer with the top-left fill convention; with `plotVertices`
// the three corners are written first. A single-row triangle fills [min x, max x].
// Returns 1 (retail sets eax at both exits); no caller reads it.
// Near miss: strict 653/1636 with the three jump tables, 345/446 instructions
// aligned. The sort, the corner plot, the edges and the loops agree; inside the
// three inlined span fills VC6 gives the cell pointer, the pair count and the last
// index other registers than retail, and the inlined edge steps follow. The doubled
// value `pair` is computed after the y loads: before them it takes eax from y1
// (627/1636).
int ShadowFillTriangle(int shift, short* buffer, short value, int* points, int plotVertices)
{
    int top, middle, bottom, middleForCompare, bottomForCompare;
    int y0 = points[1], y1 = points[3], y2 = points[5];
    unsigned long pair = ((unsigned long)(unsigned short)value << 16) | (unsigned short)value;

    if (y0 < y1) {
        if (y2 < y0) {
            top = 2; middle = 0; bottom = 1;
            middleForCompare = 0; bottomForCompare = 1;
        } else {
            top = 0;
            if (y1 < y2) {
                middle = 1; bottom = 2;
                middleForCompare = 1; bottomForCompare = 2;
            } else {
                middle = 2; bottom = 1;
                middleForCompare = 2; bottomForCompare = 1;
            }
        }
    } else {
        if (y2 < y1) {
            top = 2; middle = 1; bottom = 0;
            middleForCompare = 1; bottomForCompare = 0;
        } else {
            top = 1;
            if (y0 < y2) {
                middle = 0; bottom = 2;
                middleForCompare = 3; bottomForCompare = 2;
            } else {
                middle = 2; bottom = 0;
                middleForCompare = 2; bottomForCompare = 3;
            }
        }
    }

    int minX = points[0] < points[2] ? points[0] : points[2];
    int maxX = points[0] > points[2] ? points[0] : points[2];
    if (minX >= points[4])
        minX = points[4];
    if (maxX <= points[4])
        maxX = points[4];

    if (points[bottom * 2 + 1] == points[top * 2 + 1]) {
        FillSpan(buffer + (points[bottom * 2 + 1] << shift) + minX, maxX - minX + 1, pair, value);
        return 1;
    }

    if (plotVertices) {
        buffer[(points[1] << shift) + points[0]] = value;
        buffer[(points[3] << shift) + points[2]] = value;
        buffer[(points[5] << shift) + points[4]] = value;
    }

    int rowWidth = 1 << shift;
    ShadowEdge topToBottom(points, top, bottom);
    ShadowEdge topToMiddle(points, top, middle);
    ShadowEdge middleToBottom(points, middle, bottom);
    ShadowEdge* left;
    ShadowEdge* right;
    int middleIsLeft;
    if (bottomForCompare > middleForCompare) {
        middleIsLeft = 0;
        left = &topToBottom;
        right = &topToMiddle;
    } else {
        middleIsLeft = 1;
        left = &topToMiddle;
        right = &topToBottom;
    }

    short* row = buffer + (left->y << shift);
    int height = topToMiddle.height;
    while (height--) {
        FillSpan(row + left->x, right->x - left->x + 1, pair, value);
        topToMiddle.Step();
        topToBottom.Step();
        row += rowWidth;
    }

    height = middleToBottom.height;
    if (middleIsLeft) {
        left = &middleToBottom;
        right = &topToBottom;
    } else {
        left = &topToBottom;
        right = &middleToBottom;
    }
    while (height--) {
        FillSpan(row + left->x, right->x - left->x + 1, pair, value);
        middleToBottom.Step();
        topToBottom.Step();
        row += rowWidth;
    }
    return 1;
}
