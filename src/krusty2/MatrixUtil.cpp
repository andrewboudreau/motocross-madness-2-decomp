// MatrixUtil.cpp
//
// The matrix and vector helpers: reflecting and normalising vectors, triangle
// normals and line-plane intersections, the zero, identity, projection, view
// and rotation matrices, products and inverses, and the point transforms the
// shadows and models use.
#include <math.h>

#include "MatrixUtil.h"

// The vector constants Math3D.h gives the files that include it (zero and the
// three axes), here as Vector3s.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// As FastMath.h declares it.
float FastInvSqrt(float x);

// Normalizes `v` in place; the zero vector stays zero.
//! codegen: the squared length summed z first, the inner squares bracketed -> MATRIX_UTIL.md#normalizevector
inline void NormalizeVector(Vector3* v)
{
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

// The dot product, through the index accessor.
//! codegen: through the index accessor, summed z + (x + y) -> MATRIX_UTIL.md#dotproduct
inline float DotProduct(const Vector3& a, const Vector3& b)
{
    return a[2] * b[2] + (a[0] * b[0] + a[1] * b[1]);
}

inline Vector3 operator-(const Vector3& a, const Vector3& b)
{
    return Vector3(a.x - b.x, a.y - b.y, a.z - b.z);
}

// out = normalize(v - 2 (v . n) n).
void ReflectAndNormalize(const Vector3* v, const Vector3* n, Vector3* out)
{
    float d = v->z * n->z + (v->x * n->x + v->y * n->y);
    Vector3 twice(n->x + n->x, n->y + n->y, n->z + n->z);
    Vector3 s = twice * d;
    *out = Vector3(v->x - s.x, v->y - s.y, v->z - s.z);
    NormalizeVector(out);
}

// normal = normalize((b - a) x (c - a)); offset = -(normal . a).
//! codegen: c - a first, four of the cross product's six products bracketed -> MATRIX_UTIL.md#trianglenormal
void TriangleNormal(const Vector3* a, const Vector3* b, const Vector3* c, Vector3* normal, float* offset)
{
    Vector3 e2 = *c - *a;
    Vector3 e1 = *b - *a;
    *normal = Vector3((e1.y * e2.z) - e1.z * e2.y, (e1.z * e2.x) - e1.x * e2.z, (e1.x * e2.y) - (e1.y * e2.x));
    NormalizeVector(normal);
    if (offset) {
        *offset = -DotProduct(*normal, *a);
    }
}

// The triangle's plane (normal, offset) from TriangleNormal, then
// from + (to - from) * t with t = -(normal . from + offset) / (normal . direction).
void LinePlaneIntersection(const Vector3* from, const Vector3* to, const Vector3* a, const Vector3* b,
                           const Vector3* c, Vector3* out)
{
    Vector3 normal;
    float offset;
    TriangleNormal(a, b, c, &normal, &offset);
    Vector3 direction = *to - *from;
    float t = -((DotProduct(normal, *from) + offset) / DotProduct(normal, direction));
    Vector3 step = direction * t;
    *out = Vector3(step.x + from->x, step.y + from->y, step.z + from->z);
}

Matrix4 ZeroMatrix()
{
    Matrix4 result;
    for (int row = 0; row < 4; row++) {
        for (int column = 0; column < 4; column++)
            result.m[row][column] = 0.0f;
    }
    return result;
}

Matrix4 IdentityMatrix()
{
    Matrix4 result;
    for (int row = 0; row < 4; row++) {
        for (int column = 0; column < 4; column++)
            result.m[row][column] = (row == column) ? 1.0f : 0.0f;
    }
    return result;
}

// cot(fov / 2) on the diagonal (row 1 scaled by aspect),
// Q = 1 / (1 - near / far) in [2][2], -Q * near in [3][2] and 1 in [2][3].
Matrix4 ProjectionMatrix(float nearPlane, float farPlane, float fov, float aspect)
{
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

// Math3D.h's out-of-line dot product and v * scale, declared without that
// header.
struct Vec3;
float Vec3DotCall(const Vec3* a, const Vec3* b);
Vec3* Vec3ScaleCall(Vec3* out, const Vec3* v, float scale);

// v scaled to unit length (unchanged when it already is) through the
// out-of-line dot product and scale.
static inline Vector3 NormalizeCall(const Vector3& v)
{
    float squared = Vec3DotCall(reinterpret_cast<const Vec3*>(&v), reinterpret_cast<const Vec3*>(&v));
    if (squared == 1.0f)
        return v;
    float scale = FastInvSqrt(squared);
    Vector3 result;
    return *reinterpret_cast<Vector3*>(Vec3ScaleCall(reinterpret_cast<Vec3*>(&result),
        reinterpret_cast<const Vec3*>(&v), scale));
}

// The dot product, through the members.
//! codegen: summed z + (x + (y)), for the view matrix's last row -> MATRIX_UTIL.md#viewmatrix
static inline float DotMembers(const Vector3& a, const Vector3& b)
{
    return a.z * b.z + (a.x * b.x + (a.y * b.y));
}

// Rows 0-2 hold right = up x direction, the normalised up and
// direction as columns, row 3 the negated dot products with `from`; a
// nonzero roll then rotates the view about its z axis.
//! codegen: the cross product stored member by member, every product bracketed -> MATRIX_UTIL.md#viewmatrix
Matrix4 ViewMatrix(Vector3 from, Vector3 direction, Vector3 up, float roll)
{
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

Matrix4 RotateZMatrix(float radians)
{
    float cosine = (float)cos(radians);
    float sine = (float)sin(radians);
    Matrix4 result = IdentityMatrix();
    result.m[0][0] = cosine;
    result.m[1][1] = cosine;
    result.m[0][1] = -sine;
    result.m[1][0] = sine;
    return result;
}

// result(i, j) = sum over k of a(k, j) * b(i, k), i.e. b * a.
//! codegen: the elements read through the matrix's call accessor -> MATRIX_UTIL.md#matrixmult
Matrix4 MatrixMult(Matrix4 a, Matrix4 b)
{
    Matrix4 result = ZeroMatrix();
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            for (int k = 0; k < 4; k++)
                result(i, j) += a(k, j) * b(i, k);
        }
    }
    return result;
}

// Inverse of the upper 3x3 by cofactors, in the d3dmath.cpp
// D3DMath_MatrixInvert shape (inverse * cofactor); the fourth row and column of
// the result are left unset.
//! codegen: the cofactors written out where they are used, not named -> MATRIX_UTIL.md#matrixinverse
Matrix4 MatrixInverse(Matrix4 m)
{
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

// `count` points transformed by `matrix` with the perspective
// divide; a zero `sourceStride` means `targetStride`.
//! nonmatching -> MATRIX_UTIL.md#projectpoints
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

// Transforms `count` points by `matrix` (p' = p * M, translation
// row 3), writing through `target` and reading `source` (D3DIMSoulTree.h
// declares it; its callers pass a fresh count * 12 byte buffer first and the
// vertex array second). A zero `sourceStride` means `targetStride`; strides
// are in bytes. The loop is in assembly: it walks both arrays from their ends
// with offsets that count up to zero, and keeps the three sums live at once.
// It stops when the source offset reaches zero, so zero strides on both sides
// transform one point; each sum is ((x*m0 + y*m1) + z*m2) + t, and all three
// results are computed before the first store, so an in-place transform reads
// the old point.
//! asm -> compiler/INLINE_ASM.md#transformpoints-0x004a1b00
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
