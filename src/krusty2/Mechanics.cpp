// Mechanics.cpp
//
// The quaternion helpers the rigid body uses: normalising a quaternion, and
// turning one into a rotation matrix and back.

#include <math.h>
#include "MatrixUtil.h"

// The file's own copy of the vector constants (zero and the three axes), as
// MatrixUtil.cpp has them; nothing here reads them.
static const Vector3 kVec3Zero = Vector3(0.0f, 0.0f, 0.0f);
static const Vector3 kVec3XAxis = Vector3(1.0f, 0.0f, 0.0f);
static const Vector3 kVec3YAxis = Vector3(0.0f, 1.0f, 0.0f);
static const Vector3 kVec3ZAxis = Vector3(0.0f, 0.0f, 1.0f);

// The quaternion, scalar part first.
#include "Quat.h"

extern Quat g_QuatIdentity;   // the fallback for a zero quaternion (zero, despite the name)

// q / |q|, or the shared fallback for a zero quaternion.
Quat QuatNormalize(const Quat& q)
{
    Quat result;
    float lengthSq = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;
    if (lengthSq == 0.0) {
        result = g_QuatIdentity;
    } else {
        float scale = 1.0f / (float)sqrt(lengthSq);
        result.w = q.w * scale;
        result.x = q.x * scale;
        result.y = q.y * scale;
        result.z = q.z * scale;
    }
    return result;
}

// The rotation matrix of q (row vectors, D3D layout), scaled by
// 2 / |q|^2 so that q need not be normalized.
Matrix4 QuatToMatrix(const Quat& q)
{
    Matrix4 m;
    float lengthSq = q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z;
    float s = lengthSq > 0.0f ? 2.0f / lengthSq : 0.0f;
    float xs = q.x * s;
    float ys = q.y * s;
    float zs = q.z * s;
    float wx = q.w * xs;
    float wy = q.w * ys;
    float wz = q.w * zs;
    float xy = q.x * ys;
    float xz = q.x * zs;
    float yz = q.y * zs;
    float xx = q.x * xs;
    float yy = q.y * ys;
    float zz = q.z * zs;

    m(0, 0) = 1.0f - (yy + zz);
    m(0, 1) = xy + wz;
    m(0, 2) = xz - wy;
    m(0, 3) = 0.0f;
    m(1, 0) = xy - wz;
    m(1, 1) = 1.0f - (xx + zz);
    m(1, 2) = yz + wx;
    m(1, 3) = 0.0f;
    m(2, 0) = xz + wy;
    m(2, 1) = yz - wx;
    m(2, 2) = 1.0f - (xx + yy);
    m(2, 3) = 0.0f;
    m(3, 0) = 0.0f;
    m(3, 1) = 0.0f;
    m(3, 2) = 0.0f;
    m(3, 3) = 1.0f;
    return m;
}

// The unit quaternion of the rotation in m's upper 3x3, from
// the largest of the four squared components.
Quat QuatFromMatrix(const Matrix4& m)
{
    Quat q;
    float s;
    float ww = (m(0, 0) + m(1, 1) + m(2, 2) + 1.0f) * 0.25f;
    float xx = (m(0, 0) + 1.0f - m(1, 1) - m(2, 2)) * 0.25f;
    float yy = (1.0f - m(0, 0) + m(1, 1) - m(2, 2)) * 0.25f;
    float zz = (1.0f - m(0, 0) - m(1, 1) + m(2, 2)) * 0.25f;

    if (ww > xx && ww > yy && ww > zz) {
        q.w = (float)sqrt(ww);
        s = 0.25f / q.w;
        q.x = (m(1, 2) - m(2, 1)) * s;
        q.y = (m(2, 0) - m(0, 2)) * s;
        q.z = (m(0, 1) - m(1, 0)) * s;
    } else if (xx > yy && xx > zz) {
        q.x = (float)sqrt(xx);
        s = 0.25f / q.x;
        q.w = (m(1, 2) - m(2, 1)) * s;
        q.y = (m(1, 0) + m(0, 1)) * s;
        q.z = (m(2, 0) + m(0, 2)) * s;
    } else if (yy > zz) {
        q.y = (float)sqrt(yy);
        s = 0.25f / q.y;
        q.w = (m(2, 0) - m(0, 2)) * s;
        q.x = (m(1, 0) + m(0, 1)) * s;
        q.z = (m(2, 1) + m(1, 2)) * s;
    } else {
        q.z = (float)sqrt(zz);
        s = 0.25f / q.z;
        q.w = (m(0, 1) - m(1, 0)) * s;
        q.x = (m(2, 0) + m(0, 2)) * s;
        q.y = (m(2, 1) + m(1, 2)) * s;
    }
    return q;
}
