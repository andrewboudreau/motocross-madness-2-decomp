// Group5 bring-up definition (best-guess, link frontier). Not a strict match.
//
// 0x00461e60, the triangle rasteriser ProjectedShadow.h declares as
// ShadowFillTriangle, and its edge set-up 0x00461d60. Both are inline assembly
// in retail, after FileStream's code (0x00460d10..0x00461d57) with no
// __FILE__ or RTTI to name their unit, so they stay here. The two matrix
// forwarders this file also held are link aliases now (config/game_build.json):
// ShadowMatrixIdentity is IdentityMatrix 0x004a1410 and nothing calls
// ShadowMatrixMultiply.
#include "shadow/ProjectedShadow.h"

// 0x00461d60 (thiscall, ret 0xc): one edge of the triangle, stepped one row
// at a time with an integer error term (0x1c bytes). Near miss: masked 21/251,
// aligned 83/102 (was 3/243, 9/102 with a C FloorDivMod). Both inlined
// FloorDivMod blocks align; the compiled set-up keeps `this` in ecx where
// retail copies it to eax first, which shifts the registers of the products.
struct Group5ShadowEdge {
    int x;              // +0x00
    int xStep;          // +0x04 floor(dx / dy)
    int errorAdjUp;     // +0x08 dx mod dy
    int errorAdjDown;   // +0x0c dy
    int errorTerm;      // +0x10
    int y;              // +0x14 first row
    int count;          // +0x18 rows

    void SetUp(const int* points, int start, int end);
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

void Group5ShadowEdge::SetUp(const int* points, int start, int end)
{
    y = points[start * 2 + 1];
    count = points[end * 2 + 1] - y;
    if (!count)
        return;
    int startY = points[start * 2 + 1];
    int dy = points[end * 2 + 1] - startY;
    int startX = points[start * 2];
    int dx = points[end * 2] - startX;
    FloorDivMod((y - startY) * dx + (startX + 1) * dy - 1, dy, &x, &errorTerm);
    FloorDivMod(dx, dy, &xStep, &errorAdjUp);
    errorAdjDown = dy;
}

// Inline in retail: every row of 0x00461e60 steps its two edges in place.
inline void Group5ShadowEdge::Step()
{
    x += xStep;
    y++;
    count--;
    errorTerm += errorAdjUp;
    if (errorTerm >= errorAdjDown) {
        x++;
        errorTerm -= errorAdjDown;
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
// (1 << shift)-wide buffer, top-left fill convention; with `plotVertices` the
// three corners are written first. A single-row triangle fills [min x, max x].
// Retail returns 1 (eax), which the declared void signature drops; no caller
// reads it (TerrainShadow slot 30, D3DIMSoultreeShadow slot 30 and
// ProjectedShadow::RenderShadow all discard eax).
// Compared with retail instruction by instruction: the vertex sort, the edge
// set-up and step, the top-left rule and the span fill agree (433 instructions
// against 435).  linked_accuracy's larger count for this body comes from the
// span fill's Duff jump tables, which VC6 places inside the function and the
// tool decodes as instructions; it is not a code difference.  The masked
// score (0.866) is held by block placement: retail orders the edge-walk
// loop blocks differently, sets up the Duff count with `add r, 0xf`
// where VC6 emits `lea`, and returns 1.  An int return would rename the
// symbol that ProjectedShadow.h, three samples and the bindings use, so it
// stays void.
void ShadowFillTriangle(int shift, short* buffer, short value, int* points, int plotVertices)
{
    unsigned long pair = ((unsigned long)(unsigned short)value << 16) | (unsigned short)value;
    int y0 = points[1];
    int y1 = points[3];
    int y2 = points[5];
    int top, middle, bottom;
    // The middle and bottom vertices' positions in winding order after `top`.
    int middleOrder, bottomOrder;
    if (y0 < y1) {
        if (y2 < y0) {
            top = 2;
            middle = 0;
            bottom = 1;
            middleOrder = 0;
            bottomOrder = 1;
        } else {
            top = 0;
            if (y1 < y2) {
                middle = 1;
                bottom = 2;
            } else {
                middle = 2;
                bottom = 1;
            }
            middleOrder = middle;
            bottomOrder = bottom;
        }
    } else if (y2 < y1) {
        top = 2;
        middle = 1;
        bottom = 0;
        middleOrder = 1;
        bottomOrder = 0;
    } else {
        top = 1;
        if (y0 < y2) {
            bottom = 2;
            middle = 0;
            middleOrder = 3;
            bottomOrder = 2;
        } else {
            middle = 2;
            bottom = 0;
            middleOrder = 2;
            bottomOrder = 3;
        }
    }

    int minX = points[0] < points[2] ? points[0] : points[2];
    int maxX = points[0] > points[2] ? points[0] : points[2];
    if (minX >= points[4])
        minX = points[4];
    if (maxX <= points[4])
        maxX = points[4];

    if (points[bottom * 2 + 1] == points[top * 2 + 1]) {
        // Every vertex on one row.
        FillSpan(buffer + (points[bottom * 2 + 1] << shift) + minX, maxX - minX + 1, pair, value);
        return;
    }

    if (plotVertices) {
        buffer[(points[1] << shift) + points[0]] = value;
        buffer[(points[3] << shift) + points[2]] = value;
        buffer[(points[5] << shift) + points[4]] = value;
    }

    int rowWidth = 1 << shift;
    Group5ShadowEdge longEdge;
    Group5ShadowEdge upperEdge;
    Group5ShadowEdge lowerEdge;
    longEdge.SetUp(points, top, bottom);
    upperEdge.SetUp(points, top, middle);
    lowerEdge.SetUp(points, middle, bottom);

    // Which side the long edge is on follows the winding.
    int longOnRight;
    Group5ShadowEdge* left;
    Group5ShadowEdge* right;
    if (bottomOrder > middleOrder) {
        left = &longEdge;
        right = &upperEdge;
        longOnRight = 0;
    } else {
        left = &upperEdge;
        right = &longEdge;
        longOnRight = 1;
    }

    short* row = buffer + (left->y << shift);
    int rows;
    for (rows = upperEdge.count; rows; rows--) {
        FillSpan(row + left->x, right->x - left->x + 1, pair, value);
        upperEdge.Step();
        longEdge.Step();
        row += rowWidth;
    }

    if (longOnRight) {
        left = &lowerEdge;
        right = &longEdge;
    } else {
        left = &longEdge;
        right = &lowerEdge;
    }
    for (rows = lowerEdge.count; rows; rows--) {
        FillSpan(row + left->x, right->x - left->x + 1, pair, value);
        lowerEdge.Step();
        longEdge.Step();
        row += rowWidth;
    }
}
