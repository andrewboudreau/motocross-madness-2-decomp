// FillTriangle.cpp
//
// Fills the triangles of a shadow map: an integer edge walker with an exact
// error term, as in Chris Hecker's texture mapper, and 16-bit span fills.
#include "ProjectedShadow.h"

// One edge of the triangle, stepped a row at a time with an integer error term.
struct ShadowEdge {
    int x;
    int xStep;          // floor(dx / dy)
    int numerator;      // dx mod dy
    int denominator;    // dy
    int errorTerm;
    int y;              // first row
    int height;         // rows

    ShadowEdge(const int* points, int top, int bottom);
    void Step();
};

// Floor division with a non-negative remainder (`divisor` > 0).
//! asm -> compiler/INLINE_ASM.md#shadowedgeshadowedge-0x00461d60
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

// Sets the edge up from corner `top` down to corner `bottom`: the first row,
// the row count and, for a nonzero height, the start x, its step per row and
// the error term.
//! codegen: the initial numerator in a named local -> FILLTRIANGLE.md#shadowedge-constructor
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

// Steps the edge down a row; the fill steps its two edges in place every row.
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

// Fills `count` 16-bit cells: one cell to reach a 4-byte boundary, the cells
// in pairs as dwords of the doubled value `pair`, then the odd last cell. The
// pairs go in blocks of sixteen; each block switches on the index of its last
// pair (15 or more: the whole block) and stores from the top down.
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

// Rasterises the triangle `points` (three {x, y}) into the
// (1 << shift)-wide buffer with the top-left fill convention; with `plotVertices`
// the three corners are written first. A single-row triangle fills [min x, max x].
// Returns 1; no caller reads it.
//! nonmatching -> FILLTRIANGLE.md#shadowfilltriangle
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
