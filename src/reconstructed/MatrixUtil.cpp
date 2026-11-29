#include <math.h>

#include "MatrixUtil.h"

// Free matrix helpers in retail address order. Names are provisional and
// describe the decoded behavior; see MatrixUtil.h. The unit is
// 0x004a10e0..0x004a1d0b: the vector helpers, the matrix helpers, then this
// file's vector set, which 0x004a10e0 and 0x004a11e0 read (strong inference).

// The four vector constants that open about 73 retail files (see
// src/krusty2/math/Math3D.h): 0x00685040, 0x00685050, 0x00685060 and
// 0x00685030, initialised by 0x004a1bd0..0x004a1d0b (.CRT$XCU 175-178).
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// 0x00460c00 (src/krusty2/math/FastMath.h).
float FastInvSqrt(float x);

// Normalizes `v` in place; the zero vector stays zero. The squared length is
// summed as z^2 + ((x^2) + (y^2)): the natural x + y + z order swaps the x87
// loads in 0x004a10e0 and 0x004a11e0, and 0x004a11e0's offset dot loads
// `normal` first only with the inner squares parenthesised
// (docs/VC6_OPERAND_ORDER.md section 3).
inline void NormalizeVector(Vector3* v) {
    float lengthSquared = v->z * v->z + ((v->x * v->x) + (v->y * v->y));
    if (lengthSquared == 0.0f) {
        *v = kVec3Zero;
    } else {
        float scale = FastInvSqrt(lengthSquared);
        v->x *= scale;
        v->y *= scale;
        v->z *= scale;
    }
}

// Dot product through the d3dvec.inl index accessor, summed as
// z + (x + y). Both the accessor and the association are needed for
// 0x004a1300's fld/fmul operand order (0x004a10e0 writes its dot inline).
inline float DotProduct(const Vector3& a, const Vector3& b) {
    return a[2] * b[2] + (a[0] * b[0] + a[1] * b[1]);
}

inline Vector3 operator-(const Vector3& a, const Vector3& b) {
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

// 0x004a10e0: out = normalize(v - 2 (v . n) n).
void ReflectAndNormalize(const Vector3* v, const Vector3* n, Vector3* out) {
    float d = v->z * n->z + (v->x * n->x + v->y * n->y);
    Vector3 twice(n->x + n->x, n->y + n->y, n->z + n->z);
    Vector3 s = twice * d;
    *out = Vector3(v->x - s.x, v->y - s.y, v->z - s.z);
    NormalizeVector(out);
}

// 0x004a11e0: normal = normalize((b - a) x (c - a)); offset = -(normal . a).
// c - a stays on the x87 stack while b - a is spilled; the cross product is
// built by the Vector3 constructor with parenthesised products. Which
// products carry the parentheses is a tie-break: every form with four
// parenthesised products matches, three or five do not (probe of all 64
// forms; docs/VC6_OPERAND_ORDER.md section 3).
void TriangleNormal(const Vector3* a, const Vector3* b, const Vector3* c, Vector3* normal, float* offset) {
    Vector3 e2 = *c - *a;
    Vector3 e1 = *b - *a;
    *normal = Vector3((e1.y * e2.z) - e1.z * e2.y, (e1.z * e2.x) - e1.x * e2.z, (e1.x * e2.y) - (e1.y * e2.x));
    NormalizeVector(normal);
    if (offset) {
        *offset = -DotProduct(*normal, *a);
    }
}

// 0x004a1300: the triangle's plane (normal, offset) from TriangleNormal, then
// from + (to - from) * t with t = -(normal . from + offset) / (normal . direction).
void LinePlaneIntersection(const Vector3* from, const Vector3* to, const Vector3* a, const Vector3* b,
                           const Vector3* c, Vector3* out) {
    Vector3 normal;
    float offset;
    TriangleNormal(a, b, c, &normal, &offset);
    Vector3 direction = *to - *from;
    float t = -((DotProduct(normal, *from) + offset) / DotProduct(normal, direction));
    Vector3 step = direction * t;
    *out = Vector3(step.x + from->x, step.y + from->y, step.z + from->z);
}

// 0x004a13e0
Matrix4 ZeroMatrix() {
    Matrix4 result;
    for (int row = 0; row < 4; row++) {
        for (int column = 0; column < 4; column++)
            result.m[row][column] = 0.0f;
    }
    return result;
}

// 0x004a1410
Matrix4 IdentityMatrix() {
    Matrix4 result;
    for (int row = 0; row < 4; row++) {
        for (int column = 0; column < 4; column++)
            result.m[row][column] = (row == column) ? 1.0f : 0.0f;
    }
    return result;
}

// 0x004a1460: cot(fov / 2) on the diagonal (row 1 scaled by aspect),
// Q = 1 / (1 - near / far) in [2][2], -Q * near in [3][2] and 1 in [2][3].
Matrix4 ProjectionMatrix(float nearPlane, float farPlane, float fov, float aspect) {
    float c = (float)cos(fov * 0.5);
    float s = (float)sin(fov * 0.5);
    float cotangent = c / s;
    float q = 1.0f / (1.0f - nearPlane / farPlane);
    Matrix4 result = ZeroMatrix();
    result.m[0][0] = cotangent;
    result.m[1][1] = cotangent * aspect;
    result.m[2][2] = q;
    result.m[3][2] = -q * nearPlane;
    result.m[2][3] = 1.0f;
    return result;
}

// 0x0040ae30 (cdecl): out-of-line dot product.
struct Vec3;
float Vec3DotCall(const Vec3* a, const Vec3* b);
// 0x005015b0 (cdecl): out-of-line v * scale.
Vec3* Vec3ScaleCall(Vec3* out, const Vec3* v, float scale);

// v scaled to unit length (unchanged when it already is) through the
// out-of-line dot product and scale.
static inline Vector3 NormalizeCall(const Vector3& v) {
    float squared = Vec3DotCall(reinterpret_cast<const Vec3*>(&v), reinterpret_cast<const Vec3*>(&v));
    if (squared == 1.0f)
        return v;
    float scale = FastInvSqrt(squared);
    Vector3 result;
    return *reinterpret_cast<Vector3*>(Vec3ScaleCall(reinterpret_cast<Vec3*>(&result),
        reinterpret_cast<const Vec3*>(&v), scale));
}

// Dot product through the members, summed as z + (x + (y)): ViewMatrix's
// row-3 dots load y before x only with the y product parenthesised, and
// the index-accessor DotProduct in that form breaks 0x004a1300
// (docs/VC6_OPERAND_ORDER.md section 3).
static inline float DotMembers(const Vector3& a, const Vector3& b) {
    return a.z * b.z + (a.x * b.x + (a.y * b.y));
}

// 0x004a1500: rows 0-2 hold right = up x direction, the normalised up and
// direction as columns, row 3 the negated dot products with `from`; a
// nonzero roll then rotates the view about its z axis. The cross product is
// stored member by member with both products of each component
// parenthesised, which places retail's integer column copies between the
// x87 instructions.
Matrix4 ViewMatrix(Vector3 from, Vector3 direction, Vector3 up, float roll) {
    Matrix4 view = IdentityMatrix();
    up = NormalizeCall(up);
    direction = NormalizeCall(direction);
    Vector3 right;
    right.x = (up.y * direction.z) - (up.z * direction.y);
    right.y = (up.z * direction.x) - (up.x * direction.z);
    right.z = (up.x * direction.y) - (up.y * direction.x);
    view(0, 0) = right.x;
    view(1, 0) = right.y;
    view(2, 0) = right.z;
    view(0, 1) = up.x;
    view(1, 1) = up.y;
    view(2, 1) = up.z;
    view(0, 2) = direction.x;
    view(1, 2) = direction.y;
    view(2, 2) = direction.z;
    view(3, 0) = -DotMembers(right, from);
    view(3, 1) = -DotMembers(up, from);
    view(3, 2) = -DotMembers(direction, from);
    if (roll != 0.0f)
        view = MatrixMult(RotateZMatrix(-roll), view);
    return view;
}

// 0x004a17f0
Matrix4 RotateZMatrix(float radians) {
    float cosine = (float)cos(radians);
    float sine = (float)sin(radians);
    Matrix4 result = IdentityMatrix();
    result.m[0][0] = cosine;
    result.m[1][1] = cosine;
    result.m[0][1] = -sine;
    result.m[1][0] = sine;
    return result;
}

// 0x004a1860: result(i, j) = sum over k of a(k, j) * b(i, k), i.e. b * a.
Matrix4 MatrixMult(Matrix4 a, Matrix4 b) {
    Matrix4 result = ZeroMatrix();
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            for (int k = 0; k < 4; k++)
                result(i, j) += a(k, j) * b(i, k);
        }
    }
    return result;
}

// 0x004a18e0: inverse of the upper 3x3 by cofactors, in the d3dmath.cpp
// D3DMath_MatrixInvert shape (inverse * cofactor, the first-column cofactors
// repeated from the determinant and shared by the compiler). Named cofactor
// locals keep c11 in a register and swap the determinant's fld/fmul; the
// fourth row and column of the result are left unset.
Matrix4 MatrixInverse(Matrix4 m) {
    Matrix4 result;
    float determinant = m.m[0][0] * (m.m[1][1] * m.m[2][2] - m.m[2][1] * m.m[1][2])
                        - m.m[0][1] * (m.m[2][2] * m.m[1][0] - m.m[1][2] * m.m[2][0])
                        + m.m[0][2] * (m.m[2][1] * m.m[1][0] - m.m[1][1] * m.m[2][0]);
    if (determinant != 0.0f) {
        float inverse = 1.0f / determinant;
        result.m[0][0] = inverse * (m.m[1][1] * m.m[2][2] - m.m[2][1] * m.m[1][2]);
        result.m[0][1] = -inverse * (m.m[2][2] * m.m[0][1] - m.m[2][1] * m.m[0][2]);
        result.m[0][2] = inverse * (m.m[1][2] * m.m[0][1] - m.m[1][1] * m.m[0][2]);
        result.m[1][0] = -inverse * (m.m[2][2] * m.m[1][0] - m.m[1][2] * m.m[2][0]);
        result.m[1][1] = inverse * (m.m[0][0] * m.m[2][2] - m.m[2][0] * m.m[0][2]);
        result.m[1][2] = -inverse * (m.m[0][0] * m.m[1][2] - m.m[1][0] * m.m[0][2]);
        result.m[2][0] = inverse * (m.m[2][1] * m.m[1][0] - m.m[1][1] * m.m[2][0]);
        result.m[2][1] = -inverse * (m.m[0][0] * m.m[2][1] - m.m[0][1] * m.m[2][0]);
        result.m[2][2] = inverse * (m.m[0][0] * m.m[1][1] - m.m[0][1] * m.m[1][0]);
    } else {
        result = ZeroMatrix();
    }
    return result;
}

// 0x004a1a50: `count` points transformed by `matrix` with the perspective
// divide; a zero `sourceStride` means `targetStride`.
// Not exact (171 of 175 bytes: only the z term of the last row loads the
// point before the matrix element; docs/MATRIX_UTIL.md lists the forms tried).
void ProjectPoints(void* target, const void* source, const Matrix4* matrix, int count,
                   int targetStride, int sourceStride)
{
    const Vector3* srcPoint = (const Vector3*)source;
    Vector3* dstPoint = (Vector3*)target;
    if (!sourceStride)
        sourceStride = targetStride;
    while (count > 0) {
        float w = 1.0f / (srcPoint->x * matrix->m[0][3] + srcPoint->y * matrix->m[1][3]
                          + srcPoint->z * matrix->m[2][3] + matrix->m[3][3]);
        dstPoint->x = (srcPoint->x * matrix->m[0][0] + srcPoint->y * matrix->m[1][0]
                       + srcPoint->z * matrix->m[2][0] + matrix->m[3][0]) * w;
        dstPoint->y = (srcPoint->x * matrix->m[0][1] + srcPoint->y * matrix->m[1][1]
                       + srcPoint->z * matrix->m[2][1] + matrix->m[3][1]) * w;
        dstPoint->z = (srcPoint->x * matrix->m[0][2] + srcPoint->y * matrix->m[1][2]
                       + srcPoint->z * matrix->m[2][2] + matrix->m[3][2]) * w;
        srcPoint = (const Vector3*)((const char*)srcPoint + sourceStride);
        dstPoint = (Vector3*)((char*)dstPoint + targetStride);
        count--;
    }
}

// 0x004a1b00: transforms `count` points by `matrix` (p' = p * M, translation
// row 3), writing through `target` and reading `source` (D3DIMSoulTree.h
// declares it; its callers pass a fresh count * 12 byte buffer first and the
// vertex array second). A zero `sourceStride` means `targetStride`; strides
// are in bytes.
// The loop is inline assembly in the original (docs/INLINE_ASM.md): both
// pointers are biased to the end of their arrays and indexed by a negated
// offset that counts up to zero (`cmp edx, 0`), and the three sums stay live
// at once with fxch pairing, a schedule VC6 does not emit from C. The two
// early tests and the matrix copy are compiled C (the copy reuses the
// matrix argument's slot). As in retail, the loop is a do-while that stops
// when the source offset reaches zero (zero strides on both sides transform
// one point); each sum is ((x*m0 + y*m1) + z*m2) + t, and all three results
// are computed before the first store, so an in-place transform reads the
// old point. Checked differentially (tools/emu_cases/transform_points.py).
void TransformPoints(void* target, const void* source, const Matrix4* matrix, int count,
                     int targetStride, int sourceStride)
{
    if (count == 0)
        return;
    if (sourceStride == 0)
        sourceStride = targetStride;
    const Matrix4* m = matrix;
    __asm {
        mov edx, count
        mov ecx, count
        mov esi, source
        mov ebx, target
        mov edi, m
        imul edx, sourceStride          ; source bytes; esi = its end
        imul ecx, targetStride          ; target bytes; ebx = its end
        add esi, edx
        add ebx, ecx
        neg edx                         ; offsets count up to zero
        neg ecx
    nextPoint:
        fld dword ptr [esi+edx]         ; x * m[0][0]
        fmul dword ptr [edi]
        fld dword ptr [esi+edx+4]       ; y * m[1][0]
        fmul dword ptr [edi+0x10]
        fld dword ptr [esi+edx+8]       ; z * m[2][0]
        fmul dword ptr [edi+0x20]
        fxch st(1)
        faddp st(2), st
        fld dword ptr [esi+edx]         ; x * m[0][1]
        fmul dword ptr [edi+4]
        fxch st(1)
        faddp st(2), st
        fld dword ptr [esi+edx+4]       ; y * m[1][1]
        fmul dword ptr [edi+0x14]
        fld dword ptr [esi+edx+8]       ; z * m[2][1]
        fmul dword ptr [edi+0x24]
        fxch st(1)
        faddp st(2), st
        fld dword ptr [esi+edx]         ; x * m[0][2]
        fmul dword ptr [edi+8]
        fxch st(1)
        faddp st(2), st
        fld dword ptr [esi+edx+4]       ; y * m[1][2]
        fmul dword ptr [edi+0x18]
        fld dword ptr [esi+edx+8]       ; z * m[2][2]
        fmul dword ptr [edi+0x28]
        fxch st(1)
        faddp st(2), st
        fxch st(3)
        fadd dword ptr [edi+0x30]       ; + m[3][0]
        fxch st(1)
        faddp st(3), st
        fxch st(1)
        fadd dword ptr [edi+0x34]       ; + m[3][1]
        fxch st(2)
        fadd dword ptr [edi+0x38]       ; + m[3][2]
        fxch st(1)
        fstp dword ptr [ebx+ecx]
        fxch st(1)
        fstp dword ptr [ebx+ecx+4]
        fstp dword ptr [ebx+ecx+8]
        add ecx, targetStride
        add edx, sourceStride
        cmp edx, 0
        jne nextPoint
    }
}
