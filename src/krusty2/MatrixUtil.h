// MatrixUtil.h
//
// The matrix and vector helpers in the style of the DirectX sample code: the
// triangle and plane helpers, the projection, view and rotation matrices the
// cameras and shadows build, and the point transforms.
#ifndef MATRIX_UTIL_H
#define MATRIX_UTIL_H

// The 4x4 matrix: D3DMATRIX's layout (m[row][column]) and its D3D_OVERLOADS
// members.
#include "Matrix4.h"

// A float triple with D3DVECTOR's constructors and d3dvec.inl's index
// accessor.
//! codegen: kept; as Vec3 it changes VehicleCamera::LookAtTargetPoint, DrawCurrentLod and VisualCue::Tick -> NAMING.md#vector-folds
struct Vector3 {
    Vector3() {}
    Vector3(float x_, float y_, float z_) { x = x_; y = y_; z = z_; }
    float x;
    float y;
    float z;

    float& operator[](int i) { return (&x)[i]; }
    const float& operator[](int i) const { return (&x)[i]; }
    Vector3 operator*(float scale) const { return Vector3(x * scale, y * scale, z * scale); }
    Vector3& operator+=(const Vector3& other)
    {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }
};

inline Vector3 operator*(float scale, const Vector3& v)
{
    return Vector3(scale * v.x, scale * v.y, scale * v.z);
}

// Reflects `v` about the plane with normal `n` and normalizes the
// result into `out`.
void ReflectAndNormalize(const Vector3* v, const Vector3* n, Vector3* out);
// Unit normal of the triangle a, b, c and, when `offset` is
// given, the plane offset -(normal . a).
void TriangleNormal(const Vector3* a, const Vector3* b, const Vector3* c, Vector3* normal, float* offset);
// Where the line through `from` and `to` meets the plane of the
// triangle a, b, c.
void LinePlaneIntersection(const Vector3* from, const Vector3* to, const Vector3* a, const Vector3* b,
                           const Vector3* c, Vector3* out);
Matrix4 ZeroMatrix();
Matrix4 IdentityMatrix();
// Perspective projection; fov in radians, aspect scales row 1.
Matrix4 ProjectionMatrix(float nearPlane, float farPlane, float fov, float aspect);
// View matrix for a camera at `from` looking along `direction`,
// rolled by `roll` radians about the view axis.
Matrix4 ViewMatrix(Vector3 from, Vector3 direction, Vector3 up, float roll);
Matrix4 RotateZMatrix(float radians);
Matrix4 MatrixMult(Matrix4 a, Matrix4 b);
// Inverse of the upper 3x3 of `m` (ZeroMatrix when singular); the
// fourth row and column of the result are left unset.
Matrix4 MatrixInverse(Matrix4 m);
// Transforms `count` points by `matrix` with the perspective
// divide; `sourceStride` 0 means `targetStride`.
void ProjectPoints(void* target, const void* source, const Matrix4* matrix, int count,
                   int targetStride, int sourceStride);

#endif
